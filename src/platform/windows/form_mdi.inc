void TFormAccess::ValidateMDIMenus(TForm& Frame, TForm& Document)
{
	const auto* Menus = Frame.Session_->Menus;
	if (Menus && ((Frame.GetMainMenu() && Menus->FindMenu(Document, true)) || (Document.GetMainMenu() && Menus->FindMenu(Frame, false))))
		throw std::invalid_argument("An MDI document and its frame must use the same kind of main menu.");
}

template<class Item, class GetGroup>
std::vector<Item> MergeMenuGroups(std::vector<Item> Frame, const std::vector<Item>& Document, GetGroup Group)
{
	if (Document.empty())
		return Frame;
	std::array<bool, 256> Replaced{};
	for (const auto& I : Document)
		Replaced[Group(I)] = true;
	std::erase_if(Frame,
		[&](const auto& I)
		{
			return Replaced[Group(I)];
		});
	Frame.insert(Frame.end(), Document.begin(), Document.end());
	std::ranges::stable_sort(Frame, {}, Group);
	return Frame;
}

TForm* TFormAccess::MDIFrame(const TForm& Child)
{
	if (Child.Presentation_->DocumentFrame)
		return Child.Presentation_->DocumentFrame.Get();
	if (auto* Owner = Child.WindowOwner_.Get())
		return Owner->GetFormStyle() == TFormStyle::MDIForm ? Owner : nullptr;
	for (auto* P = Child.GetOwner(); P; P = P->GetOwner())
		if (P->GetClassIdentity().IsA(TForm::StaticIdentity()) && static_cast<TForm*>(P)->GetFormStyle() == TFormStyle::MDIForm)
			return static_cast<TForm*>(P);

	for (const auto& Ref : Child.Session_->Forms)
	{
		const auto Entry = Ref.lock();
		if (Entry && Entry->Window && Entry->Self && Entry->Self.Get()->GetFormStyle() == TFormStyle::MDIForm)
			return Entry->Self.Get();
	}
	return nullptr;
}

static LRESULT CALLBACK MDIClientProc(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR)
{
	if (Message == WM_ERASEBKGND && DarkModeEnabled())
	{
		RECT Client{};
		GetClientRect(Window, &Client);
		FillRect(reinterpret_cast<HDC>(W), &Client, SystemColorBrush(COLOR_APPWORKSPACE));
		return 1;
	}
	if (Message == WM_NCDESTROY)
		RemoveWindowSubclass(Window, MDIClientProc, Id);
	return DefSubclassProc(Window, Message, W, L);
}

void TFormAccess::SetMDIClient(TForm& Form)
{
	auto& Client = Form.Presentation_->MDIClient;
	if (Form.FormStyle_ != TFormStyle::MDIForm || Form.GetMode() != TCreationMode::Runtime || Client)
		return;
	CLIENTCREATESTRUCT Creation{ nullptr, 0x100 };
	Client = CreateWindowExW(WS_EX_CLIENTEDGE, L"MDICLIENT", nullptr,
		WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_VSCROLL | WS_HSCROLL | MDIS_ALLCHILDSTYLES, 0, 0, 0, 0, Form.Handle_, nullptr,
		GetModuleHandleW(nullptr), &Creation);
	if (!Client || !SetWindowSubclass(Client, MDIClientProc, 1, 0))
		NativeError("Create MDI client");
	ApplyWindowColorMode(Client);
	RECT Initial{};
	GetClientRect(Form.Handle_, &Initial);
	Form.AlignClientArea(Initial);
	RefreshMDIMenu(Form);
}

static int StateShowCommand(TWindowState State)
{
	switch (State)
	{
		case TWindowState::Minimized:
			return SW_MINIMIZE;
		case TWindowState::Maximized:
			return SW_SHOWMAXIMIZED;
		default:
			return SW_RESTORE;
	}
}

void TFormAccess::ProjectOption(TForm& Form, TAuthoredProperty Kind)
{
	if (!Form.Handle_)
		return;
	if (Form.GetMode() == TCreationMode::Design)
	{
		if (Kind == TAuthoredProperty::BorderStyle || Kind == TAuthoredProperty::BorderIcons)
			ProjectFrame(Form);
		return;
	}
	switch (Kind)
	{
		case TAuthoredProperty::FormStyle:
		{
			const bool Document = (GetWindowLongPtrW(Form.Handle_, GWL_EXSTYLE) & WS_EX_MDICHILD) != 0;
			if (Document != (Form.FormStyle_ == TFormStyle::MDIChild) ||
				(Form.Presentation_->MDIClient != nullptr) != (Form.FormStyle_ == TFormStyle::MDIForm))
			{
				Form.RecreateHandle();
			}
			else if (!SetWindowPos(Form.Handle_, Form.FormStyle_ == TFormStyle::StayOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
						 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
				NativeError("Change form stacking");
			break;
		}
		case TAuthoredProperty::WindowState:
			if (IsWindowVisible(Form.Handle_))
				ShowFormWindow(Form.Handle_, StateShowCommand(Form.WindowState_));
			break;
		case TAuthoredProperty::AlphaBlendValue:
		case TAuthoredProperty::TransparentColorValue:
			ProjectLayer(Form);
			break;
		case TAuthoredProperty::AlphaBlend:
		case TAuthoredProperty::TransparentColor:
		case TAuthoredProperty::BorderStyle:
		case TAuthoredProperty::BorderIcons:
		case TAuthoredProperty::ShowInTaskbar:
			ProjectFrame(Form);
			break;
		case TAuthoredProperty::ActiveControl:
			if (Form.Endpoint_->Activated)
			{
				const auto* Target = Form.Presentation_->InitialFocus.Get();
				const auto Window = Target ? Target->GetHandle() : nullptr;
				Form.Endpoint_->FocusSave = Window;
				Focus(Form, Window ? Window : Form.Handle_);
			}
			break;
		case TAuthoredProperty::WindowMenu:
			RefreshMDIMenu(Form);
			break;
		case TAuthoredProperty::Placement:
			if (Form.Placement_ == TFormPlacement::CenterScreen || Form.Placement_ == TFormPlacement::CenterOwner)
				ApplyPlacement(Form, *Form.GetNativeBounds());
			break;
		default:
			break;
	}
}

// A merged menu owns its headings. The source menus own their submenus and image leases.
struct TMDIMenu
{
	HMENU Root = CreateMenu();
	HMENU WindowList = nullptr;

	struct THeading
	{
		TComponentRef<TForm> Form;
		TMenuNativeMember Member;
		std::shared_ptr<TNativeMenu> Source;
		UINT Position;
	};

	std::vector<THeading> Headings;

	~TMDIMenu()
	{
		if (!Root)
			return;
		while (GetMenuItemCount(Root) > 0)
			if (!RemoveMenu(Root, 0, MF_BYPOSITION))
				FatalNativeCleanup();
		if (!DestroyMenu(Root))
			FatalNativeCleanup();
	}

	static std::vector<THeading> Read(TForm& Form, const std::shared_ptr<TMenuState>& Menu)
	{
		std::vector<THeading> Result;
		if (Menu && Menu->Native && !Menu->Native->Branches.empty())
		{
			const auto& Members = Menu->Native->Branches.front().Members;
			for (UINT I = 0; I < Members.size(); ++I)
				Result.push_back({ TComponentRef<TForm>(Form), Members[I], Menu->Native, I });
		}
		return Result;
	}

	static void NotifyByPosition(HMENU Menu)
	{
		MENUINFO Info{ sizeof(Info), MIM_STYLE };
		if (!GetMenuInfo(Menu, &Info))
			NativeError("Read document menu style");
		if (Info.dwStyle & MNS_NOTIFYBYPOS)
			return;
		Info.dwStyle |= MNS_NOTIFYBYPOS;
		if (!SetMenuInfo(Menu, &Info))
			NativeError("Set document menu command routing");
	}

	void Compose(TForm& Frame)
	{
		if (!Root)
			NativeError("Create document menu");
		NotifyByPosition(Root);
		for (const auto& H : Headings)
		{
			MENUITEMINFOW Info{ sizeof(Info) };
			Info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_STRING | MIIM_BITMAP | MIIM_CHECKMARKS | MIIM_DATA;
			if (!GetMenuItemInfoW(H.Source->Handle(), H.Position, TRUE, &Info))
				NativeError("Read document heading");
			std::wstring Caption(Info.cch + 1, L'\0');
			Info.dwTypeData = Caption.data();
			++Info.cch;
			if (!GetMenuItemInfoW(H.Source->Handle(), H.Position, TRUE, &Info))
				NativeError("Read document heading caption");
			Info.dwItemData = static_cast<ULONG_PTR>(&H - Headings.data() + 1);
			if (!InsertMenuItemW(Root, GetMenuItemCount(Root), TRUE, &Info))
				NativeError("Insert document heading");
			if (H.Member.Item.Get() == Frame.GetWindowMenu().Get())
				WindowList = Info.hSubMenu;
			if (Info.hSubMenu && H.Form.Get() != &Frame)
				for (const auto& Branch : H.Source->Branches)
					if (Branch.Parent)
						NotifyByPosition(Branch.Handle);
		}
	}
};

void TFormAccess::RemoveMDIMenu(TForm& Frame)
{
	if (!Frame.Presentation_->MergedMenu)
		return;
	SendMessageW(Frame.Presentation_->MDIClient, WM_MDISETMENU, 0, 0);
	SetMenu(Frame.Handle_, nullptr);
	Frame.Presentation_->MergedMenu.reset();
}

void TFormAccess::RefreshMDIMenu(TForm& Form, const TNativeMenu* Retiring)
{
	HWND Client = Form.Presentation_->MDIClient;
	if (!Client)
		return;
	if (auto* Bar = Form.Session_->Menus ? Form.Session_->Menus->FindMenu(Form, false) : nullptr; Bar && Bar->HandleAllocated())
		InvalidateRect(Bar->GetHandle(), nullptr, FALSE);
	if (Retiring &&
		(!Form.Presentation_->MergedMenu ||
			std::ranges::none_of(Form.Presentation_->MergedMenu->Headings,
				[&](const auto& H)
				{
					return H.Source.get() == Retiring;
				})))
		return;
	const auto Headings = [&](TForm& Source)
	{
		const auto Menu = Source.Commands_ ? Source.Commands_->Main : nullptr;
		return TMDIMenu::Read(Source, Menu && Menu->Native.get() != Retiring ? Menu : nullptr);
	};
	const auto Document = Form.GetActiveMDIChild();
	auto Entries = Headings(Form);
	if (Document && Document.Get()->Commands_)
		Entries = MergeMenuGroups(std::move(Entries), Headings(*Document.Get()),
			[](const TMDIMenu::THeading& H)
			{
				return H.Member.Item.Get()->GetGroupIndex();
			});
	if (Entries.empty())
	{
		RemoveMDIMenu(Form);
		return;
	}
	auto Built = std::make_shared<TMDIMenu>();
	Built->Headings = std::move(Entries);
	Built->Compose(Form);
	auto Previous = std::exchange(Form.Presentation_->MergedMenu, Built);
	SendMessageW(Client, WM_MDISETMENU, reinterpret_cast<WPARAM>(Built->Root), reinterpret_cast<LPARAM>(Built->WindowList));
	DrawMenuBar(Form.Handle_);
}

void TFormAccess::MDIMenuPublished(TForm& Source)
{
	if (Source.FormStyle_ == TFormStyle::MDIForm)
		RefreshMDIMenu(Source);
	else if (auto* Frame = Source.Presentation_->DocumentFrame.Get(); Frame && Frame->GetActiveMDIChild().Get() == &Source)
		RefreshMDIMenu(*Frame);
}

bool TFormAccess::MDICommand(TForm& Frame, HMENU Parent, UINT Position)
{
	const auto Menu = Frame.Presentation_->MergedMenu;
	if (!Menu)
		return false;
	MENUITEMINFOW Info{ sizeof(Info) };
	Info.fMask = MIIM_DATA | MIIM_ID;
	if (!GetMenuItemInfoW(Parent, Position, TRUE, &Info))
		return false;
	TForm* Source = nullptr;
	if (Parent == Menu->Root && Info.dwItemData && Info.dwItemData <= Menu->Headings.size())
		Source = Menu->Headings[Info.dwItemData - 1].Form.Get();
	else
	{
		for (const auto& Heading : Menu->Headings)
		{
			if (Heading.Member.Submenu)
			{
				const auto Branch = Heading.Source->Root->Find(Heading.Member.Submenu);
				if (Branch && Branch->Find(Parent))
				{
					Source = Heading.Form.Get();
					break;
				}
			}
		}
	}
	if (!Source)
		return false;
	return TCommandAccess::ExecuteMenu(TCommandAccess::CaptureMenu(*Source, static_cast<std::uint16_t>(Info.wID)));
}
