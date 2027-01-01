class TMenuBehavior final : public TForm
{
public:
	explicit TMenuBehavior(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Calls = 0;
	TComponentRef<TMenuItem> Item;
	TComponentRef<TMainMenu> Menu;

	void Click(TComponent& Sender)
	{
		CHECK(&Sender == Item.Get());
		++Calls;
	}

	void Opening(TComponent& Sender)
	{
		CHECK(&Sender == Menu.Get());
		++Calls;
	}
};

void MenuRadioGroups(TUiContext& Context)
{
	auto Document = MenuFixture::Document();
	for (auto& Node : Document.GetData().Nodes)
	{
		if (Node.Id == MenuFixture::Item)
		{
			Node.Properties.emplace_back("RadioItem", true);
			Node.Properties.emplace_back("Hint", std::string("Local help"));
		}
		if (Node.Id == MenuFixture::Separator)
			Node.Properties = { { "RadioItem", true }, { "Action", TDocumentReference(ActionFixture::Second) } };
		if (Node.Class == "TAction")
			Node.Properties.emplace_back("GroupIndex", std::int64_t{ 2 });
	}
	const auto Catalog = MenuFixture::Catalog();
	const auto Bytes = WriteForm(Document, Catalog);
	auto Loaded = LoadForm(Context, ReadForm(Bytes, Catalog));
	auto& Form = Loaded.GetRoot();
	auto& Menu = *Form.GetMainMenu().Get();
	auto& File = Menu.GetItem(0);
	auto& A = File.GetItem(0);
	auto& B = File.GetItem(1);
	auto& First = *A.GetAction().Get();
	auto& Second = *B.GetAction().Get();
	Form.Realize();
	CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
	CHECK(A.GetLocalHint() == L"Local help" && A.Hint == First.Hint);
	const auto CheckRow = [&](UINT Position, bool Radio, bool Checked)
	{
		MENUITEMINFOW Info{};
		Info.cbSize = sizeof(Info);
		Info.fMask = MIIM_FTYPE | MIIM_STATE;
		CHECK(GetMenuItemInfoW(GetSubMenu(Menu.GetHandle(), 0), Position, TRUE, &Info));
		CHECK(bool(Info.fType & MFT_RADIOCHECK) == Radio && bool(Info.fState & MFS_CHECKED) == Checked);
	};
	auto& Bar = Form.Create<TToolBar>();
	Bar.SetParent(&Form);
	auto& ButtonA = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
	auto& ButtonB = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
	ButtonA.SetAction(TComponentRef<TAction>(First));
	ButtonB.SetAction(TComponentRef<TAction>(Second));
	Bar.Realize();
	First.SetChecked(true);
	Second.SetChecked(true);
	CHECK(!First.GetChecked() && Second.GetChecked() && A.GetLocalChecked() && !B.GetLocalChecked());
	CheckRow(0, true, false);
	CheckRow(1, true, true);
	CHECK(!SendMessageW(Bar.GetHandle(), TB_ISBUTTONCHECKED, ButtonA.GetNativeCommandId(), 0));
	CHECK(SendMessageW(Bar.GetHandle(), TB_ISBUTTONCHECKED, ButtonB.GetNativeCommandId(), 0));
	Menu.Rebuild();
	CheckRow(1, true, true);
	A.SetAction({});
	CHECK(A.Hint == L"Local help");
	B.SetAction({});
	auto& Ordinary = File.AddItem(TMenuItemKind::Command);
	Ordinary.SetChecked(true);
	B.SetGroupIndex(1);
	B.SetChecked(true);
	CHECK(A.GetChecked() && B.GetChecked());
	B.SetGroupIndex(0);
	CHECK(!A.GetChecked() && Ordinary.GetChecked());
	A.SetRadioItem(false);
	A.SetChecked(true);
	CheckRow(0, false, true);
	A.SetRadioItem(true);
	CHECK(!B.GetChecked() && Ordinary.GetChecked());
	B.SetChecked(true);
	CheckRow(0, true, false);
	CheckRow(1, true, true);
	for (auto& Node : Document.GetData().Nodes)
		if (Node.Id == MenuFixture::Separator)
			Node.Properties.emplace_back("Checked", true);
	CHECK(Throws<TFormError>(
		[&]
		{
			WriteForm(Document, Catalog);
		}));
}

class TTitleBarForm final : public TForm
{
public:
	using TForm::TForm;
	unsigned Resizes = 0;

protected:
	void Resize(TPixelSize Size) override
	{
		TForm::Resize(Size);
		++Resizes;
	}
};

void FormTitleBar(TUiContext& Context)
{
	const auto Catalog = MenuFixture::Catalog();
	auto Document = MenuFixture::Document();
	CHECK(WriteForm(Document, Catalog).find("ShowTitleBar") == std::string::npos);
	for (auto& Node : Document.GetData().Nodes)
	{
		if (Node.Id == ActionFixture::Root)
		{
			Node.Properties.emplace_back("ShowTitleBar", false);
			Node.Properties.emplace_back("Caption", std::string("Performance"));
		}
	}
	const auto Bytes = WriteForm(Document, Catalog);
	const TTypedFormRuntimeAdapter<TTitleBarForm> Adapter;
	TFormLoadOptions Options;
	Options.Components = GetBuiltinFormComponents();
	Options.RuntimeAdapter = &Adapter;
	auto Loaded = LoadForm(Context, ReadForm(Bytes, Catalog), Options);
	auto& Form = dynamic_cast<TTitleBarForm&>(Loaded.GetRoot());
	CHECK(!Form.GetShowTitleBar() && WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
	auto& Panel = Form.Create<TPanel>();
	Panel.SetParent(&Form);
	Panel.SetAlign(TAlign::Client);
	Form.Realize();
	const auto Window = Form.GetHandle();
	const auto Menu = GetMenu(Window);
	const auto Style = [&]
	{
		return GetWindowLongPtrW(Form.GetHandle(), GWL_STYLE) & WS_OVERLAPPEDWINDOW;
	};
	CHECK(Menu && Style() == (WS_BORDER | WS_THICKFRAME));
	wchar_t Title[256]{};
	GetWindowTextW(Window, Title, static_cast<int>(std::size(Title)));
	CHECK(std::wstring_view(Title) == L"Performance");
	MONITORINFO Monitor{ sizeof(Monitor) };
	CHECK(GetMonitorInfoW(MonitorFromWindow(Window, MONITOR_DEFAULTTONEAREST), &Monitor));
	MINMAXINFO Limits{};
	SendMessageW(Window, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&Limits));
	RECT Max = Monitor.rcWork;
	CHECK(AdjustWindowRectExForDpi(&Max, static_cast<DWORD>(GetWindowLongPtrW(Window, GWL_STYLE)), FALSE,
		static_cast<DWORD>(GetWindowLongPtrW(Window, GWL_EXSTYLE)), GetDpiForWindow(Window)));
	CHECK(Limits.ptMaxPosition.x == Max.left - Monitor.rcMonitor.left && Limits.ptMaxPosition.y == Max.top - Monitor.rcMonitor.top);
	CHECK(Limits.ptMaxSize.x == Max.right - Max.left && Limits.ptMaxSize.y == Max.bottom - Max.top);
	RECT Outer{}, Full{}, Captioned{}, Current{};
	CHECK(GetWindowRect(Window, &Outer) && GetClientRect(Window, &Full));
	const auto Before = Form.Resizes;
	Form.SetShowTitleBar(true);
	CHECK(Form.Resizes == Before + 1);
	CHECK(Style() == WS_OVERLAPPEDWINDOW && Form.GetHandle() == Window && GetMenu(Window) == Menu);
	CHECK(GetWindowRect(Window, &Current) && EqualRect(&Current, &Outer));
	CHECK(GetClientRect(Window, &Captioned) && Captioned.right == Full.right && Captioned.bottom < Full.bottom);
	CHECK(Panel.GetNativeBounds()->Height == Captioned.bottom);
	CHECK(std::get<TFormGeometry>(Form.GetGeometry()).ClientSize ==
		PixelsToLogical(TPixelSize{ Captioned.right, Captioned.bottom }, *Form.GetWindowDpi()));
	Form.SetShowTitleBar(false);
	CHECK(Form.Resizes == Before + 2);
	CHECK(Form.GetHandle() == Window && Style() == (WS_BORDER | WS_THICKFRAME));
	CHECK(GetWindowRect(Window, &Current) && EqualRect(&Current, &Outer));
	CHECK(GetClientRect(Window, &Current) && EqualRect(&Current, &Full) && Panel.GetNativeBounds()->Height == Full.bottom);
	Form.RecreateHandle();
	CHECK(Style() == (WS_BORDER | WS_THICKFRAME) && GetMenu(Form.GetHandle()));
	CHECK(GetClientRect(Form.GetHandle(), &Current) && EqualRect(&Current, &Full));
}

void MenuLoading()
{
	TUiContext Context;
	TApplication App(Context);
	using Access = Detail::TCommandTestAccess;
	const auto Counts = Access::Counts();
	FormTitleBar(Context);
	MenuRadioGroups(Context);
	{
		auto Minimal = MenuFixture::Document();
		for (auto& N : Minimal.GetData().Nodes)
		{
			if (N.Id == ActionFixture::Root || N.Id == MenuFixture::Item)
				N.Properties.clear();
		}
		auto Result = LoadForm(Context, Minimal);
		const auto I = Result.GetReference<TMenuItem>(MenuFixture::Item);
		CHECK(I.Get()->GetKind() == TMenuItemKind::Command && !I.Get()->GetAction() && !Result.GetRoot().GetMainMenu() &&
			CaptureForm(Result).GetDocument() == Result.GetSource());
		TComponentPtr<TMainMenu> PreboundMenu;
		TManualAdapter Prebound;
		Prebound.Factory = [&](const TConstructionContext& Construction)
		{
			auto F = MakeComponent<TForm>(Construction);
			PreboundMenu = MakeComponent<TMainMenu>(Construction);
			F->SetMainMenu(TComponentRef<TMainMenu>(*PreboundMenu));
			return F;
		};
		TFormLoadOptions Bad;
		Bad.Components = Dcl::GetBuiltinFormComponents();
		Bad.RuntimeAdapter = &Prebound;
		try
		{
			LoadForm(Context, Minimal, Bad);
			CHECK(false);
		}
		catch (const TFormLoadError& E)
		{
			CHECK(E.GetDiagnostic().Phase == TFormLoadPhase::Composition);
		}
		CHECK(Prebound.Factories == 1 && Prebound.Resolvers == 0 && Prebound.Binders == 0 && !PreboundMenu->GetForm());
	}
	{
		auto Document = MenuFixture::Document();
		for (auto& N : Document.GetData().Nodes)
			if (N.Id == MenuFixture::Submenu)
				N.Properties.emplace_back("Default", true);
		auto Loaded = LoadForm(Context, Document);
		auto* Menu = Loaded.GetRoot().GetMainMenu().Get();
		Loaded.GetRoot().Realize();
		CHECK(GetMenuDefaultItem(Menu->GetHandle(), TRUE, GMDI_USEDISABLED) == 0);
		Menu->GetItem(1).SetDefault(true);
		CHECK(!Menu->GetItem(0).GetDefault() && GetMenuDefaultItem(Menu->GetHandle(), TRUE, GMDI_USEDISABLED) == 1);
		Menu->Rebuild();
		CHECK(GetMenuDefaultItem(Menu->GetHandle(), TRUE, GMDI_USEDISABLED) == 1);
		Menu->GetItem(1).SetDefault(false);
		CHECK(GetMenuDefaultItem(Menu->GetHandle(), TRUE, GMDI_USEDISABLED) == UINT(-1));
	}
	const TTypedFormRuntimeAdapter<TMenuBehavior> Adapter(
		+[](TMenuBehavior& F, THandlerTable<TMenuBehavior>& Table)
		{
			CHECK(F.IsLoading());
			Table.Register<&TMenuBehavior::Click>("Click");
			Table.Register<&TMenuBehavior::Opening>("Opening");
		},
		+[](TMenuBehavior& F, const TFormLookup& Lookup)
		{
			F.Item = Lookup.GetReference<TMenuItem>(MenuFixture::Item);
			F.Menu = Lookup.GetReference<TMainMenu>(MenuFixture::Menu);
			CHECK(F.IsLoading() && F.GetMainMenu().Get() == F.Menu.Get() &&
				F.Item.Get()->GetAction().Get() == Lookup.GetReference<TAction>(ActionFixture::First).Get());
			F.Menu.Get()->GetOnOpening().Invoke();
			F.Item.Get()->GetOnClick().Invoke();
			CHECK(F.Calls == 0);
		});
	TFormLoadOptions Options;
	Options.Components = Dcl::GetBuiltinFormComponents();
	Options.RuntimeAdapter = &Adapter;
	const auto Source = MenuFixture::Document(true);
	auto Loaded = LoadForm(Context, Source, Options);
	auto& Root = dynamic_cast<TMenuBehavior&>(Loaded.GetRoot());
	auto Item = Root.Item;
	auto Menu = Root.Menu;
	CHECK(Menu.Get()->GetForm().Get() == &Root && Menu.Get()->GetItemCount() == 2 && Menu.Get()->GetItem(0).GetKind() == TMenuItemKind::Submenu &&
		Menu.Get()->GetItem(0).GetItemCount() == 2);
	CHECK(Item.Get()->GetCaption() == L"Run" && Item.Get()->GetLocalCaption() == L"Local run" && Item.Get()->GetEnabled() &&
		!Item.Get()->GetLocalEnabled() && !Item.Get()->GetChecked() && Item.Get()->GetLocalChecked());
	CHECK(
		CaptureForm(Loaded).GetDocument() == Loaded.GetSource() && !Menu.Get()->GetHandle() && !Item.Get()->GetNativeCommandId() && Root.Calls == 0);
	Root.Realize();
	CHECK(GetMenu(Root.GetHandle()) == Menu.Get()->GetHandle() && Item.Get()->GetNativeCommandId() >= 0x8000);
	const auto Native = Menu.Get()->GetHandle();
	const auto Id = Item.Get()->GetNativeCommandId();
	const auto Submenu = GetSubMenu(Native, 0);
	const auto BoundIdentity = Item.Get()->GetAction().GetIdentity();
	const auto BeforeRefusal = Access::Counts();
	Access::Fail(Detail::TCommandFault::MenuCreate);
	const bool Refused = Throws<std::system_error>(
		[&]
		{
			Menu.Get()->Rebuild();
		});
	const bool SameDocument = CaptureForm(Loaded).GetDocument() == Loaded.GetSource();
	const auto AfterRefusal = Access::Counts();
	std::printf(
		"MENU_LOADING_REBUILD_REFUSAL refused=%d binding=%llu/%llu root=%p/%p attached=%p id=%u/%u document=%d calls=%u created=%llu/%llu destroyed=%llu/%llu%c",
		Refused, BoundIdentity, Item.Get()->GetAction().GetIdentity(), Native, Menu.Get()->GetHandle(), GetMenu(Root.GetHandle()), Id,
		Item.Get()->GetNativeCommandId(), SameDocument, Root.Calls, BeforeRefusal.MenusCreated, AfterRefusal.MenusCreated,
		BeforeRefusal.MenusDestroyed, AfterRefusal.MenusDestroyed, 10);
	CHECK(Refused && Item.Get()->GetAction().GetIdentity() == BoundIdentity && SameDocument && Root.Calls == 0);
	CHECK(AfterRefusal.MenusCreated == BeforeRefusal.MenusCreated && AfterRefusal.MenusDestroyed == BeforeRefusal.MenusDestroyed);
	CHECK(Item.Get()->GetAction().Get() != nullptr && Menu.Get()->GetHandle() == Native && GetMenu(Root.GetHandle()) == Native &&
		Item.Get()->GetNativeCommandId() == Id && CaptureForm(Loaded).GetDocument() == Loaded.GetSource());
	Item.Get()->SetLocalCaption(L"Latent changed");
	CHECK(Item.Get()->GetCaption() == L"Run" && Menu.Get()->GetHandle() == Native && Item.Get()->GetNativeCommandId() == Id);
	const auto BeforeClear = Access::Counts();
	Item.Get()->SetAction({});
	CHECK(Item.Get()->GetCaption() == L"Latent changed" && !Item.Get()->GetEnabled() && Item.Get()->GetChecked() &&
		GetMenu(Root.GetHandle()) == Menu.Get()->GetHandle());
	const auto AfterClear = Access::Counts();
	const auto Cleared = CaptureForm(Loaded).GetDocument();
	const auto CapturedItem = std::find_if(Cleared.GetData().Nodes.begin(), Cleared.GetData().Nodes.end(),
		[](const auto& N)
		{
			return N.Id == MenuFixture::Item;
		});
	CHECK(CapturedItem != Cleared.GetData().Nodes.end());
	const auto CapturedAction = std::find_if(CapturedItem->Properties.begin(), CapturedItem->Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Action";
		});
	const bool CapturedClear = CapturedAction == CapturedItem->Properties.end() || !std::get<TDocumentReference>(CapturedAction->Value).Id;
	std::printf(
		"MENU_LOADING_ACTION_CLEAR root=%p/%p submenu=%p/%p id=%u/%u action=%llu captured_clear=%d calls=%u created=%llu/%llu destroyed=%llu/%llu%c",
		Native, Menu.Get()->GetHandle(), Submenu, GetSubMenu(Menu.Get()->GetHandle(), 0), Id, Item.Get()->GetNativeCommandId(),
		Item.Get()->GetAction().GetIdentity(), CapturedClear, Root.Calls, BeforeClear.MenusCreated, AfterClear.MenusCreated,
		BeforeClear.MenusDestroyed, AfterClear.MenusDestroyed, 10);
	CHECK(Menu.Get()->GetHandle() == Native && GetSubMenu(Native, 0) == Submenu && Item.Get()->GetNativeCommandId() == Id &&
		!Item.Get()->GetAction().GetIdentity() && CapturedClear && Root.Calls == 0);
	CHECK(AfterClear.MenusCreated == BeforeClear.MenusCreated && AfterClear.MenusDestroyed == BeforeClear.MenusDestroyed);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Item.Get()->SetKind(TMenuItemKind::Submenu);
		}));
	Item.Get()->GetOnClick().Clear();
	Item.Get()->SetKind(TMenuItemKind::Submenu);
	CHECK(Item.Get()->GetKind() == TMenuItemKind::Submenu && Item.Get()->GetNativeCommandId() == 0);
	auto& Child = Item.Get()->AddItem(TMenuItemKind::Command);
	CHECK(Child.GetOwner() == Item.Get());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Item.Get()->SetKind(TMenuItemKind::Command);
		}));
	Item.Get()->Erase(Child);
	Item.Get()->SetLocalPresentation(TMenuItemKind::Separator, L"", true, false);
	Item.Get()->SetAction({});
	CHECK(Item.Get()->GetKind() == TMenuItemKind::Separator && Item.Get()->GetCaption().empty() && Item.Get()->GetEnabled() &&
		!Item.Get()->GetChecked());
	Item.Get()->SetLocalPresentation(TMenuItemKind::Command, L"Published", true, false);
	CHECK(Item.Get()->GetKind() == TMenuItemKind::Command && Item.Get()->GetLocalCaption() == L"Published" && Menu.Get()->GetHandle() &&
		GetMenu(Root.GetHandle()) == Menu.Get()->GetHandle());
	Item.Get()->SetLocalCaption(L"Recovered");
	CHECK(Item.Get()->GetLocalCaption() == L"Recovered" && Menu.Get()->GetHandle() && GetMenu(Root.GetHandle()) == Menu.Get()->GetHandle());
	Root.SetMainMenu({});
	CHECK(!GetMenu(Root.GetHandle()) && !Menu.Get()->GetForm());
	Root.SetActionList({});
	Root.SetMainMenu(Menu);
	CHECK(Root.GetMainMenu().Get() == Menu.Get());
	Root.SetMainMenu({});
	const auto ListRef = Loaded.GetReference<TActionList>(ActionFixture::List);
	const auto FirstAction = Loaded.GetReference<TAction>(ActionFixture::First);
	Root.SetActionList(ListRef);
	Item.Get()->SetAction(FirstAction);
	Root.SetMainMenu(Menu);
	const auto BeforeDisposalCalls = Root.Calls;
	const auto CheckExpiredCapture = [&](auto Clear)
	{
		const auto Deleted = CaptureForm(Loaded).GetDocument();
		Clear();
		CHECK(Deleted == CaptureForm(Loaded).GetDocument());
	};
	const auto RetainedRoot = Menu.Get()->GetHandle(), RetainedParent = GetSubMenu(RetainedRoot, 0);
	const auto RetainedId = Item.Get()->GetNativeCommandId();
	const auto RetainedCaption = std::wstring(FirstAction.Get()->GetCaption());
	const bool RetainedChecked = FirstAction.Get()->GetChecked();
	const auto BeforeRetirement = Access::Counts();
	const auto ActionIdentity = FirstAction.GetIdentity();
	ListRef.Get()->Erase(*FirstAction.Get());
	ListRef.Get()->Update();
	const auto AfterRetirement = Access::Counts();
	std::array<wchar_t, 128> RetainedText{};
	MENUITEMINFOW RetainedRow{};
	RetainedRow.cbSize = sizeof(RetainedRow);
	RetainedRow.fMask = MIIM_STATE;
	CHECK(GetMenuStringW(RetainedParent, 0, RetainedText.data(), static_cast<int>(RetainedText.size()), MF_BYPOSITION) > 0);
	CHECK(GetMenuItemInfoW(RetainedParent, 0, TRUE, &RetainedRow));
	std::printf(
		"MENU_LOADING_ACTION_RETIREMENT action=%llu/%llu expired=%d root=%p/%p attached=%p submenu=%p/%p id=%u/%u text=[%ls] state=%u calls=%u/%u created=%llu/%llu destroyed=%llu/%llu%c",
		ActionIdentity, Item.Get()->GetAction().GetIdentity(), !FirstAction, RetainedRoot, Menu.Get()->GetHandle(), GetMenu(Root.GetHandle()),
		RetainedParent, GetSubMenu(Menu.Get()->GetHandle(), 0), RetainedId, Item.Get()->GetNativeCommandId(), RetainedText.data(), RetainedRow.fState,
		BeforeDisposalCalls, Root.Calls, BeforeRetirement.MenusCreated, AfterRetirement.MenusCreated, BeforeRetirement.MenusDestroyed,
		AfterRetirement.MenusDestroyed, 10);
	CHECK(!FirstAction && Item.Get()->GetAction().GetIdentity() == ActionIdentity && Menu.Get()->GetHandle() == RetainedRoot &&
		GetMenu(Root.GetHandle()) == RetainedRoot);
	CHECK(GetSubMenu(RetainedRoot, 0) == RetainedParent && Item.Get()->GetNativeCommandId() == RetainedId &&
		std::wstring_view(RetainedText.data()) == RetainedCaption);
	CHECK((RetainedRow.fState & MFS_DISABLED) && static_cast<bool>(RetainedRow.fState & MFS_CHECKED) == RetainedChecked &&
		Root.Calls == BeforeDisposalCalls);
	CHECK(AfterRetirement.MenusCreated == BeforeRetirement.MenusCreated && AfterRetirement.MenusDestroyed == BeforeRetirement.MenusDestroyed);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Item.Get()->GetCaption();
		}));
	CheckExpiredCapture(
		[&]
		{
			Item.Get()->SetAction({});
		});
	CHECK(Menu.Get()->GetHandle() && GetMenu(Root.GetHandle()) == Menu.Get()->GetHandle());
	const auto MenuIdentity = Menu.GetIdentity();
	Root.Erase(*Menu.Get());
	CHECK(!Menu && Root.GetMainMenu().GetIdentity() == MenuIdentity && !GetMenu(Root.GetHandle()));
	CheckExpiredCapture(
		[&]
		{
			Root.SetMainMenu({});
		});
	const auto ListIdentity = ListRef.GetIdentity();
	Root.Erase(*ListRef.Get());
	CHECK(!ListRef && Root.GetActionList().GetIdentity() == ListIdentity);
	CheckExpiredCapture(
		[&]
		{
			Root.SetActionList({});
		});
	CHECK(Root.Calls == BeforeDisposalCalls);
	const auto DesignCounts = Access::Counts();
	Options.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Context, Source, Options);
	auto DMenu = Design.GetReference<TMainMenu>(MenuFixture::Menu);
	auto DItem = Design.GetReference<TMenuItem>(MenuFixture::Item);
	auto DList = Design.GetReference<TActionList>(ActionFixture::List);
	unsigned DesignCalls = 0;
	CHECK(DMenu.Get()->GetOnOpening().GetBindingKind() == TEventBindingKind::Empty &&
		DItem.Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
	DMenu.Get()->GetOnOpening().BindRuntime(Design.GetRoot(),
		[&](TComponent&)
		{
			++DesignCalls;
		});
	DItem.Get()->GetOnClick().BindRuntime(Design.GetRoot(),
		[&](TComponent&)
		{
			++DesignCalls;
		});
	const auto Inert = [&]
	{
		DMenu.Get()->Rebuild();
		DMenu.Get()->ReleaseHandle();
		DMenu.Get()->GetOnOpening().Invoke();
		DItem.Get()->GetOnClick().Invoke();
		CHECK(Access::Counts().MenusCreated == DesignCounts.MenusCreated && Access::Counts().TablesCreated == DesignCounts.TablesCreated);
		CHECK(!DMenu.Get()->GetHandle() && !DItem.Get()->GetNativeCommandId() && !DList.Get()->GetAcceleratorHandle() && DesignCalls == 0);
	};
	Inert();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Design.GetRoot().SetActionList({});
		}));
	CHECK(Design.GetRoot().GetActionList().Get() == DList.Get());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Root.SetMainMenu(DMenu);
		}));
	auto& Canvas = Root.Create<TDesignSurface>();
	Canvas.Parent = &Root;
	Canvas.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 200, 150 });
	Canvas.Realize();
	Canvas.Attach(Design.GetRoot());
	Canvas.RefreshView();
	Inert();
	CHECK(!GetMenu(Design.GetRoot().GetHandle()));
	Canvas.Detach();
	Inert();
	Design.GetRoot().SetMainMenu({});
	Design.GetRoot().SetActionList({});
	Inert();
	Design = {};
	Loaded = {};
	CHECK(!DMenu && !DItem && !Item && !Menu);
	const auto Final = Access::Counts();
	CHECK(Final.MenusCreated - Counts.MenusCreated == Final.MenusDestroyed - Counts.MenusDestroyed &&
		Final.TablesCreated - Counts.TablesCreated == Final.TablesDestroyed - Counts.TablesDestroyed && !App.GetLastException());
	if (!Failures)
		std::puts(
			"MENU_LOADING_CONTRACTS rebuild_preparation_refusal=1 clear_in_place=1 expired_action_retained_disabled=1 capture_validation=1 callbacks=0");
}
