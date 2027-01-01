// Consolidated Stage 1 proof in the existing Bars requests boundary.
void PopupGateCheck(bool Value, const char* Expression, int Line)
{
	DclTests::Check(Value, Expression, Line);
	if (!Value)
		throw TScenarioFailure{};
}

#define I_CHECK(X) PopupGateCheck(static_cast<bool>(X), #X, __LINE__)

struct TPopupGateCleanup
{
	TComponentRef<TForm> Root;

	explicit TPopupGateCleanup(TForm& Value)
		: Root(Value)
	{
	}

	~TPopupGateCleanup() noexcept
	{
		if (Root)
			try
			{
				Root.Get()->SetContextMenu({});
				while (Root.Get()->GetComponentCount())
					Root.Get()->Erase(Root.Get()->GetComponent(Root.Get()->GetComponentCount() - 1));
			}
			catch (...)
			{
				std::terminate();
			}
	}
};

POINT PopupGateBottom(TWinControl& Control)
{
	RECT R{};
	I_CHECK(GetClientRect(Control.GetHandle(), &R));
	POINT P{ R.left, R.bottom };
	I_CHECK(ClientToScreen(Control.GetHandle(), &P));
	return P;
}

TControl* PopupGateRetrievedSource = nullptr;
unsigned PopupGateRetrievedCount = 0;

void PopupGateRetrieved()
{
	++PopupGateRetrievedCount;
	PopupGateRetrievedSource->SetContextMenu({});
}

struct TPopupQueueReceipt
{
	HWND Root, Source, Sibling;
	unsigned SiblingRequests = 0, RetiredRequests = 0;
	bool RootMatches = true, PointMatches = true;

	static LRESULT CALLBACK Procedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& Receipt = *reinterpret_cast<TPopupQueueReceipt*>(Data);
		if (M == WM_CONTEXTMENU)
		{
			const auto Source = reinterpret_cast<HWND>(W);
			if (Source == Receipt.Sibling)
			{
				++Receipt.SiblingRequests;
				Receipt.RootMatches = Receipt.RootMatches && Window == Receipt.Root;
				Receipt.PointMatches = Receipt.PointMatches && L == MAKELPARAM(23, 29);
			}
			else if (Source == Receipt.Source)
				++Receipt.RetiredRequests;
		}
		return DefSubclassProc(Window, M, W, L);
	}
};

void PopupRuntimeGate()
{
	TFixture F;
	TPopupGateCleanup Cleanup(*F.Form);
	auto& Drop = F.Item(TToolBarButtonStyle::DropDown);
	auto& Button = F.Form->Create<TButton>();
	Button.Parent = F.Form.get();
	Button.SetGeometry(Dcl::TChildGeometry{ { 12, 60 }, 120, 24 });
	auto& Sibling = F.Form->Create<TButton>();
	Sibling.Parent = F.Form.get();
	Sibling.SetGeometry(Dcl::TChildGeometry{ { 150, 60 }, 120, 24 });
	auto& Menu = F.Form->Create<TContextMenu>();
	auto& Command = Menu.AddItem(TMenuItemKind::Command);
	Command.SetAction(TComponentRef<TAction>(F.Action));
	auto& Local = F.Form->Create<TContextMenu>();
	auto& LocalItem = Local.AddItem(TMenuItemKind::Command);
	LocalItem.Caption = L"Local";
	unsigned LocalCalls = 0, Openings = 0;
	LocalItem.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++LocalCalls;
		});
	F.Realize();
	I_CHECK(!Button.GetContextMenu().GetIdentity() && !Drop.GetDropDownMenu().GetIdentity());
	I_CHECK((F.Button(0).fsStyle & BTNS_DROPDOWN) && (F.Button(0).fsState & TBSTATE_ENABLED));
	I_CHECK(NativeSendMessage(F.Toolbar.GetHandle(), TB_GETEXTENDEDSTYLE, 0, 0) & TBSTYLE_EX_DRAWDDARROWS);
	F.Click(0);
	I_CHECK(F.Calls == 1 && F.Attempts == 1);
	F.Click(0, true);
	I_CHECK(F.Calls == 1 && F.Attempts == 1 && !F.Form->GetNativePopupActive());
	Drop.SetAction({});
	Drop.SetLocalCaption(L"Local dropdown");
	Drop.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++LocalCalls;
		});
	F.Click(0);
	F.Click(0, true);
	I_CHECK(LocalCalls == 1 && F.Attempts == 1);
	auto DropPopup = Drop.StaticClass().PrepareEdit(Drop, std::array{ TPropertyAssignment{ "DropDownMenu", TComponentRef<TComponent>(Menu) } });
	I_CHECK(!Drop.GetDropDownMenu().GetIdentity());
	DropPopup.Apply();
	I_CHECK(DropPopup.WasPublished() && Drop.GetDropDownMenu().Get() == &Menu);
	auto ButtonPopup = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "ContextMenu", TComponentRef<TComponent>(Menu) } });
	I_CHECK(!Button.GetContextMenu().GetIdentity());
	ButtonPopup.Apply();
	I_CHECK(ButtonPopup.WasPublished() && Button.GetContextMenu().Get() == &Menu);
	Sibling.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	I_CHECK(Button.GetContextMenu().GetIdentity() == Sibling.GetContextMenu().GetIdentity());
	I_CHECK(Button.GetContextMenu().GetIdentity() == Drop.GetDropDownMenu().GetIdentity());
	auto Other = MakeComponent<TForm>(TConstructionContext(F.Ui));
	Other->Visible = false;
	auto& OtherList = Other->Create<TActionList>();
	Other->SetActionList(TComponentRef<TActionList>(OtherList));
	auto& OtherAction = OtherList.Add();
	const auto ButtonWindow = Button.GetHandle();
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Button.Parent = Other.get();
		}));
	I_CHECK(Button.GetParent() == F.Form.get() && Button.GetHandle() == ButtonWindow);
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Command.SetAction(TComponentRef<TAction>(OtherAction));
		}));
	I_CHECK(Command.GetAction().Get() == &F.Action);
	F.Form->SetActionList({});
	I_CHECK(!F.Form->GetActionList() && Command.GetAction().Get() == &F.Action);
	F.Form->SetActionList(TComponentRef<TActionList>(F.Actions));
	auto Pending = MakeComponent<TMenuItem>(TConstructionContext(F.Ui));
	Pending->SetAction(TComponentRef<TAction>(OtherAction));
	const auto Count = Menu.GetItemCount();
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Menu.Adopt(std::move(Pending));
		}));
	I_CHECK(Pending && !Pending->GetOwner() && Menu.GetItemCount() == Count);
	auto& OtherButton = Other->Create<TButton>();
	OtherButton.Parent = Other.get();
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			OtherButton.SetContextMenu(TComponentRef<TContextMenu>(Menu));
		}));
	I_CHECK(!OtherButton.GetContextMenu().GetIdentity());
	Other->SetActionList({});
	Other->SetBorderStyle(TFormBorderStyle::ToolWindow);
	Other->SetWindowOwner(TComponentRef<TForm>(*F.Form));
	Other->SetUseOwnerCommands(true);
	OtherButton.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Other->SetUseOwnerCommands(false);
		}));
	I_CHECK(Other->GetUseOwnerCommands() && OtherButton.GetContextMenu().Get() == &Menu);
	OtherButton.SetContextMenu({});
	Other->SetUseOwnerCommands(false);
	auto Unparented = MakeComponent<TButton>(TConstructionContext(F.Ui));
	Unparented->SetContextMenu(TComponentRef<TContextMenu>(Menu));
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Unparented->SetParent(Other.get());
		}));
	I_CHECK(!Unparented->GetParent());
	Unparented->SetParent(F.Form.get());
	Unparented->SetContextMenu({});
	Unparented->SetParent(nullptr);
	auto DesignMenu = MakeComponent<TContextMenu>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Button.SetContextMenu(TComponentRef<TContextMenu>(*DesignMenu));
		}));
	I_CHECK(Button.GetContextMenu().Get() == &Menu);
	Menu.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Openings;
			I_CHECK(F.Form->GetNativePopupActive());
			Button.SetContextMenu({});
		});
	const auto Point = PopupGateBottom(Button);
	NativeSendMessage(Button.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Button.GetHandle()), MAKELPARAM(Point.x, Point.y - 1));
	I_CHECK(Openings == 1 && !Button.GetContextMenu().GetIdentity() && !Menu.GetHandle());
	I_CHECK(F.Calls == 1 && LocalCalls == 1 && !F.Form->GetNativePopupActive() && !F.App.GetLastException());
	Menu.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Openings;
			Sibling.SetContextMenu({});
		});
	NativeSendMessage(F.Form->GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Sibling.GetHandle()), MAKELPARAM(Point.x, Point.y - 1));
	I_CHECK(Openings == 2 && !Sibling.GetContextMenu().GetIdentity());
	unsigned InheritedOpenings = 0;
	Local.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++InheritedOpenings;
			F.Form->SetContextMenu({});
		});
	F.Form->SetContextMenu(TComponentRef<TContextMenu>(Local));
	NativeSendMessage(F.Form->GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Button.GetHandle()), MAKELPARAM(Point.x, Point.y - 1));
	I_CHECK(Openings == 2 && InheritedOpenings == 1 && !F.Form->GetContextMenu().GetIdentity());
	// Resolve through logical parents, independently of component ownership.
	auto& Panel = F.Form->Create<TPanel>();
	Panel.Parent = F.Form.get();
	auto& Nested = F.Form->Create<TButton>();
	Nested.Parent = &Panel;
	F.Form->SetContextMenu(TComponentRef<TContextMenu>(Local));
	I_CHECK(Detail::TCommandTestAccess::ContextProvider(Nested).Get() == F.Form.get());
	Panel.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	I_CHECK(Detail::TCommandTestAccess::ContextProvider(Nested).Get() == &Panel);
	Nested.SetContextMenu(TComponentRef<TContextMenu>(Local));
	I_CHECK(Detail::TCommandTestAccess::ContextProvider(Nested).Get() == &Nested);
	Nested.SetContextMenu({});
	Nested.Parent = F.Form.get();
	I_CHECK(Detail::TCommandTestAccess::ContextProvider(Nested).Get() == F.Form.get());
	Nested.Parent = nullptr;
	I_CHECK(!Detail::TCommandTestAccess::ContextProvider(Nested));
	Nested.Parent = &Panel;
	Panel.SetContextMenu({});
	I_CHECK(Detail::TCommandTestAccess::ContextProvider(Nested).Get() == F.Form.get());
	F.Form->SetContextMenu({});
	F.Form->Erase(Nested);
	F.Form->Erase(Panel);
	Button.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	Sibling.SetContextMenu(TComponentRef<TContextMenu>(Local));
	const auto RootWindow = F.Form->GetHandle(), Source = Button.GetHandle(), OtherWindow = Sibling.GetHandle();
	TPopupQueueReceipt Receipt{ RootWindow, Source, OtherWindow };
	I_CHECK(SetWindowSubclass(RootWindow, TPopupQueueReceipt::Procedure, 0xD17, reinterpret_cast<DWORD_PTR>(&Receipt)));

	struct TQueueAssociation
	{
		HWND Window;

		void Close()
		{
			if (Window && IsWindow(Window) && !RemoveWindowSubclass(Window, TPopupQueueReceipt::Procedure, 0xD17))
				std::terminate();
			Window = nullptr;
		}

		~TQueueAssociation()
		{
			Close();
		}
	} QueueAssociation{ RootWindow };

	unsigned SiblingOpenings = 0, RetiredOpenings = 0;
	Local.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++SiblingOpenings;
			Sibling.SetContextMenu({});
		});
	Menu.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++RetiredOpenings;
			Button.SetContextMenu({});
		});
	I_CHECK(PostMessageW(RootWindow, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Source), MAKELPARAM(17, 19)));
	I_CHECK(PostMessageW(RootWindow, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(OtherWindow), MAKELPARAM(23, 29)));
	I_CHECK(PostMessageW(Source, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Source), MAKELPARAM(31, 37)));
	PostQuitMessage(713);
	Button.SetContextMenu({});
	const auto QuitCode = F.App.Run(*F.Form);
	const auto PopupActive = F.Form->GetNativePopupActive();
	const auto LastException = F.App.GetLastException();
	std::printf(
		"7I_QUEUE quit=%d sibling_requests=%u sibling_openings=%u retired_requests=%u retired_openings=%u root_matches=%d point_matches=%d popup_active=%d last_exception=%d root=%p sibling=%p coordinates=23,29\n",
		QuitCode, Receipt.SiblingRequests, SiblingOpenings, Receipt.RetiredRequests, RetiredOpenings, Receipt.RootMatches, Receipt.PointMatches,
		PopupActive, static_cast<bool>(LastException), RootWindow, OtherWindow);
	I_CHECK(QuitCode == 713);
	I_CHECK(Receipt.SiblingRequests == 1);
	I_CHECK(SiblingOpenings == 1);
	I_CHECK(Receipt.RetiredRequests == 0);
	I_CHECK(RetiredOpenings == 0);
	I_CHECK(Receipt.RootMatches);
	I_CHECK(Receipt.PointMatches);
	I_CHECK(!PopupActive);
	I_CHECK(!LastException);
	I_CHECK(Openings == 2 && !Button.GetContextMenu().GetIdentity() && !Sibling.GetContextMenu().GetIdentity());
	QueueAssociation.Close();
	F.Realize();
	const auto RetrievedSource = Button.GetHandle(), RetrievedRoot = F.Form->GetHandle(), RetrievedSibling = Sibling.GetHandle();
	I_CHECK(IsWindow(RetrievedRoot));
	I_CHECK(IsWindow(RetrievedSource));
	I_CHECK(IsWindow(RetrievedSibling));
	I_CHECK(GetParent(RetrievedSource) == RetrievedRoot);
	I_CHECK(GetParent(RetrievedSibling) == RetrievedRoot);
	const auto RetrievedPoint = PopupGateBottom(Button);
	F.Form->SetContextMenu(TComponentRef<TContextMenu>(Menu));
	Menu.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Openings;
			F.Form->SetContextMenu({});
		});
	PopupGateRetrievedSource = F.Form.get();
	PopupGateRetrievedCount = 0;
	Detail::TWidgetTestAccess::AfterRetrieve(PopupGateRetrieved);
	I_CHECK(
		PostMessageW(RetrievedSource, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(RetrievedSource), MAKELPARAM(RetrievedPoint.x, RetrievedPoint.y - 1)));
	I_CHECK(PostMessageW(RetrievedRoot, WM_CLOSE, 0, 0));
	I_CHECK(F.App.Run(*F.Form) == 0);
	Detail::TWidgetTestAccess::AfterRetrieve(nullptr);
	PopupGateRetrievedSource = nullptr;
	I_CHECK(PopupGateRetrievedCount == 1 && Openings == 2 && !Button.GetContextMenu().GetIdentity() && !F.Form->GetContextMenu().GetIdentity() &&
		!Menu.GetHandle() && !F.App.GetLastException());
	F.Realize();
	const auto TailRoot = F.Form->GetHandle(), TailSource = Button.GetHandle(), TailSibling = Sibling.GetHandle();
	I_CHECK(IsWindow(TailRoot));
	I_CHECK(IsWindow(TailSource));
	I_CHECK(IsWindow(TailSibling));
	I_CHECK(GetParent(TailSource) == TailRoot);
	I_CHECK(GetParent(TailSibling) == TailRoot);
	auto& Text = F.Form->Create<TTextEdit>();
	Text.Parent = F.Form.get();
	Text.SetGeometry(Dcl::TChildGeometry{ { 12, 100 }, 160, 24 });
	Text.Realize();
	Text.SetText(L"anchor");
	Text.SetSelection({ 2, 2 });
	const auto TextPoint = Detail::TCommandTestAccess::ContextAnchor(Text);
	RECT TextRect{};
	I_CHECK(GetWindowRect(Text.GetHandle(), &TextRect));
	I_CHECK(PtInRect(&TextRect, TextPoint));
	auto& Combo = F.Form->Create<TComboBox>();
	Combo.Parent = F.Form.get();
	Combo.SetGeometry(Dcl::TChildGeometry{ { 12, 135 }, 160, std::nullopt });
	Combo.Realize();
	unsigned ComboMeasureOpenings = 0, RootMeasureOpenings = 0;
	for (const auto Style : { TComboBoxStyle::DropDownList, TComboBoxStyle::DropDown })
	{
		Combo.SetStyle(Style);
		COMBOBOXINFO Parts{ sizeof(Parts) };
		I_CHECK(GetComboBoxInfo(Combo.GetHandle(), &Parts));
		const auto Field = Detail::TCommandTestAccess::ContextSource(Parts.hwndItem);
		const auto List = Detail::TCommandTestAccess::ContextSource(Parts.hwndList);
		const auto Parent = GetAncestor(Parts.hwndList, GA_PARENT);
		DWORD Process = 0;
		const auto Thread = GetWindowThreadProcessId(Parts.hwndList, &Process);
		std::printf(
			"7I_COMBO style=%s combo=%p field=%p list=%p list_parent=%p parent_is_combo=%d field_aliases_main=%d field_source=%p list_source=%p tid=%lu pid=%lu\n",
			Style == TComboBoxStyle::DropDownList ? "DropDownList" : "DropDown", Combo.GetHandle(), Parts.hwndItem, Parts.hwndList, Parent,
			Parent == Combo.GetHandle(), Parts.hwndItem == Combo.GetHandle(), Field.Get(), List.Get(), Thread, Process);
		I_CHECK(Field.Get() == &Combo);
		I_CHECK(Thread == GetCurrentThreadId());
		I_CHECK(Process == GetCurrentProcessId());
		if (Style == TComboBoxStyle::DropDown)
			I_CHECK(Parts.hwndItem != Combo.GetHandle());
		else
			I_CHECK(Parts.hwndItem == Combo.GetHandle());
		Menu.GetOnOpening().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++ComboMeasureOpenings;
				Combo.SetContextMenu({});
			});
		Local.GetOnOpening().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++RootMeasureOpenings;
				F.Form->SetContextMenu({});
			});

		POINT Screen{ 20, 40 };
		I_CHECK(ClientToScreen(F.Form->GetHandle(), &Screen));
		Combo.SetContextMenu(TComponentRef<TContextMenu>(Menu));
		F.Form->SetContextMenu(TComponentRef<TContextMenu>(Local));
		const auto ComboBefore = ComboMeasureOpenings, RootBefore = RootMeasureOpenings;
		NativeSendMessage(Parts.hwndList, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Parts.hwndList), MAKELPARAM(Screen.x, Screen.y));
		std::printf(
			"7I_COMBO_CONTEXT_CHECK style=%s ancestor_parent=%p parent_is_combo=%d list_source=%p combo_openings=%u root_openings=%u sent_message=1 physical_certified=0",
			Style == TComboBoxStyle::DropDownList ? "DropDownList" : "DropDown", Parent, Parent == Combo.GetHandle(), List.Get(),
			ComboMeasureOpenings - ComboBefore, RootMeasureOpenings - RootBefore);
		std::fputc(10, stdout);
		I_CHECK(Parent != Combo.GetHandle());
		I_CHECK(Parent == GetDesktopWindow());
		I_CHECK(!List.GetIdentity());
		I_CHECK(ComboMeasureOpenings == ComboBefore);
		I_CHECK(RootMeasureOpenings == RootBefore);

		I_CHECK(!F.Form->GetNativePopupActive());
		I_CHECK(!F.App.GetLastException());
		Combo.SetContextMenu({});
		F.Form->SetContextMenu({});
	}
	auto& Grid = F.Form->Create<TPropertyGrid>();
	Grid.Parent = F.Form.get();
	Grid.SetGeometry(Dcl::TChildGeometry{ { 200, 100 }, 240, 120 });
	Grid.Realize();
	Grid.SetPropertySort(TPropertySort::Unsorted);
	TPropertyGridRow GridRow;
	GridRow.Key = "Value";
	GridRow.Name = L"Value";
	GridRow.Value = L"text";
	Grid.SetRows(std::array{ GridRow });
	I_CHECK(Grid.BeginEdit());
	auto& GridText = dynamic_cast<TTextEdit&>(*Grid.GetEditControl());
	I_CHECK(Detail::TCommandTestAccess::ContextSource(GridText.GetHandle()).Get() == &Grid);
	const auto DefaultPoint = Detail::TCommandTestAccess::ContextAnchor(Button), Bottom = PopupGateBottom(Button);
	I_CHECK(DefaultPoint.x == Bottom.x && DefaultPoint.y == Bottom.y);
	Button.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	Menu.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Openings;
			F.Form->Erase(Button);
		});
	const auto DisposalSource = Button.GetHandle();
	const auto DisposalPoint = PopupGateBottom(Button);
	NativeSendMessage(DisposalSource, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(DisposalSource), MAKELPARAM(DisposalPoint.x, DisposalPoint.y - 1));
	I_CHECK(Openings == 3 && !IsWindow(DisposalSource) && !F.Form->GetNativePopupActive() && !F.App.GetLastException());
	const auto Before = F.Button(0);
	const auto DropId = Drop.GetNativeCommandId();
	Drop.SetDropDownMenu(Drop.GetDropDownMenu());
	I_CHECK(Drop.GetNativeCommandId() == DropId && F.Button(0).fsState == Before.fsState);
	F.Form->Erase(Menu);
	I_CHECK(!Drop.GetDropDownMenu() && Drop.GetDropDownMenu().GetIdentity());
	I_CHECK(!(F.Button(0).fsState & TBSTATE_ENABLED));
	F.Click(0);
	F.Click(0, true);
	I_CHECK(F.Calls == 1 && LocalCalls == 1 && F.Attempts == 1);
	Drop.SetDropDownMenu({});
	I_CHECK(F.Button(0).fsState & TBSTATE_ENABLED);
	F.Click(0);
	F.Click(0, true);
	I_CHECK(LocalCalls == 2 && F.Attempts == 1);
	std::printf(
		"7I_RUNTIME null_main=action_and_local arrow_attempts=0 sharing=1 root_refusals=1 delegated_root=1 forward_once=1 parent_inheritance=1 queued_retired=2 retrieved_retired=1 sibling=1 quit=713 composite_sources=1 hidden_anchor=1 expired_unavailable=1 callbacks=%u native_popup_entry=0\n",
		Openings);
}

class TPopupDesignReceiver final : public TForm
{
public:
	explicit TPopupDesignReceiver(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Calls = 0;

	void Opening(TComponent&)
	{
		++Calls;
	}
};

void PopupDesignGate()
{
	TFixture F;
	F.Realize();
	auto& Canvas = F.Form->Create<TDesignSurface>();
	Canvas.Parent = F.Form.get();
	Canvas.SetGeometry(Dcl::TChildGeometry{ { 10, 40 }, 300, 220 });
	Canvas.Realize();
	auto Root = MakeComponent<TPopupDesignReceiver>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	Root->Visible = false;
	auto& Menu = Root->Create<TContextMenu>();
	Menu.Name = "DesignPopup";
	auto& Command = Menu.AddItem(TMenuItemKind::Command);
	Command.Caption = L"";
	auto& Separator = Menu.AddItem(TMenuItemKind::Separator);
	auto& Submenu = Menu.AddItem(TMenuItemKind::Submenu);
	Submenu.Caption = L"Nested";
	Submenu.Enabled = false;
	Submenu.AddItem(TMenuItemKind::Command).Caption = L"Child";
	auto& Button = Root->Create<TButton>();
	Button.Parent = Root.get();
	Button.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	auto& Toolbar = Root->Create<TToolBar>();
	Toolbar.Parent = Root.get();
	auto& Drop = Toolbar.AddItem(TToolBarButtonStyle::DropDown);
	Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Menu));
	THandlerTable<TPopupDesignReceiver> Handlers(*Root);
	Handlers.Register<&TPopupDesignReceiver::Opening>("Opening");
	Menu.GetOnOpening().BindNamed(Handlers, "Opening");
	Command.GetOnClick().BindNamed(Handlers, "Opening");
	Drop.GetOnClick().BindNamed(Handlers, "Opening");
	Menu.Rebuild();
	Menu.ReleaseHandle();
	I_CHECK(!Menu.GetHandle() && !Command.GetNativeCommandId() && !Separator.GetNativeCommandId());
	I_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Menu.Popup(*F.Form, { 0, 0 });
		}));
	Button.Realize();
	NativeSendMessage(Button.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Button.GetHandle()), MAKELPARAM(11, 13));
	I_CHECK(!Menu.GetHandle() && !F.App.GetLastException());
	std::printf("7I_DESIGN_BEFORE_ATTACH root_allocated=%d button=%p toolbar=%p root=%p", Root->HandleAllocated(), Button.GetHandle(),
		Toolbar.GetHandle(), Root->GetHandle());
	std::fputc(10, stdout);
	Root->ReleaseHandle();
	I_CHECK(!Root->HandleAllocated());
	I_CHECK(!Button.GetHandle());
	I_CHECK(!Toolbar.GetHandle());
	Canvas.Attach(*Root);
	Canvas.RefreshView();
	NativeSendMessage(Button.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Button.GetHandle()), MAKELPARAM(17, 19));
	const auto Geometry = Detail::TDesignTestAccess::PreparePopupGeometry(Menu, Canvas, { 20, 25 });
	I_CHECK(Geometry.RowHeight > 0 && Geometry.Panels == 1 && Geometry.Cells == 3 && Geometry.ExactSources);
	I_CHECK(Geometry.Bounds.left >= 0 && Geometry.Bounds.top >= 0 && Geometry.Bounds.right <= 300 && Geometry.Bounds.bottom <= 220);
	Command.Caption = L"Visible row";
	Canvas.OpenContextMenu(TComponentRef<TContextMenu>(Menu), { 20, 25 }, TComponentRef<TMenuItem>(Submenu.GetItem(0)));
	const auto Plane = Detail::TDesignTestAccess::Plane(Canvas);
	RECT PlaneClient{};
	I_CHECK(Plane && GetClientRect(Plane, &PlaneClient));
	const auto PaintBefore = Detail::TDesignTestAccess::MenuCounts();
	TImageBitmap Painted(PlaneClient.right, PlaneClient.bottom);
	RenderOwnedWindow(Plane, Painted, PW_CLIENTONLY);
	const auto PaintAfter = Detail::TDesignTestAccess::MenuCounts();
	TImageBitmap ClientPaint(PlaneClient.right, PlaneClient.bottom);
	NativeSendMessage(Plane, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(ClientPaint.Dc), PRF_CLIENT);
	I_CHECK(GdiFlush());
	const auto Row = Detail::TDesignTestAccess::MenuCell(Canvas, Command), Arrow = Detail::TDesignTestAccess::MenuCell(Canvas, Submenu);
	const auto Height = Detail::TDesignTestAccess::MenuGeometry(Canvas).RowHeight;
	const auto Contrast = [&](RECT Area, COLORREF Fill)
	{
		for (LONG Y = Area.top; Y < Area.bottom; ++Y)
			for (LONG X = Area.left; X < Area.right; ++X)
				if (ClientPaint.Pixel(X, Y) != Fill)
					return true;
		return false;
	};
	const auto RowFill = Painted.Pixel(Row.right - Height, Row.top + 1), ArrowFill = Painted.Pixel(Arrow.left + Height, Arrow.top + 1);
	std::printf(
		"7I_POPUP_PIXEL_RECEIPT plane=%p visible=%d size=%ld,%ld row=%ld,%ld,%ld,%ld arrow=%ld,%ld,%ld,%ld height=%d row_fill=%06lx arrow_fill=%06lx themed_delta=%llu classic_delta=%llu caption=[%ls]%c",
		Plane, IsWindowVisible(Plane), PlaneClient.right, PlaneClient.bottom, Row.left, Row.top, Row.right, Row.bottom, Arrow.left, Arrow.top,
		Arrow.right, Arrow.bottom, Height, RowFill, ArrowFill, PaintAfter.ThemedPaints - PaintBefore.ThemedPaints,
		PaintAfter.ClassicPaints - PaintBefore.ClassicPaints, std::wstring(Command.GetCaption()).c_str(), 10);
	const auto ClientRowFill = ClientPaint.Pixel(Row.right - Height, Row.top + 1),
			   ClientArrowFill = ClientPaint.Pixel(Arrow.left + Height, Arrow.top + 1);
	std::printf("7I_POPUP_CLIENT_RECEIPT row_fill=%06lx arrow_fill=%06lx method=direct-WM_PRINTCLIENT hidden-PrintWindow=informational%c",
		ClientRowFill, ClientArrowFill, 10);
	I_CHECK(Contrast({ Row.left + 2 * Height, Row.top + 2, Row.right - Height, Row.bottom - 2 }, ClientRowFill));
	I_CHECK(Contrast({ Arrow.right - Height, Arrow.top + 2, Arrow.right - 3, Arrow.bottom - 2 }, ClientArrowFill));
	std::printf("7I_POPUP_PIXELS row_text_contrast=1 submenu_arrow_contrast=1 method=WM_PRINTCLIENT shared_paint=1%c", 10);
	Canvas.CloseContextMenu();
	for (unsigned I = 0; I < 24; ++I)
		Menu.AddItem(TMenuItemKind::Command).Caption = L"Scroll row";
	const auto Tall = Detail::TDesignTestAccess::PreparePopupGeometry(Menu, Canvas, { 280, 200 });
	I_CHECK(Tall.Panels == 1 && Tall.Cells < 27 && Tall.Cells > 0 && Tall.ExactSources);
	I_CHECK(Tall.Bounds.right <= 300 && Tall.Bounds.bottom <= 220);
	auto& Empty = Root->Create<TContextMenu>();
	const auto EmptyGeometry = Detail::TDesignTestAccess::PreparePopupGeometry(Empty, Canvas, { 10, 10 });
	I_CHECK(EmptyGeometry.Panels == 0 && EmptyGeometry.Cells == 0);
	TBBUTTON Native{};
	I_CHECK(NativeSendMessage(Toolbar.GetHandle(), TB_GETBUTTON, 0, reinterpret_cast<LPARAM>(&Native)));
	I_CHECK(Native.fsStyle & BTNS_DROPDOWN);
	const auto Cell = Dcl::Detail::PixelBoundsToRect(Toolbar.GetItemRect(0).value());
	NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Cell.right - 2, Cell.top + 2));
	NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Cell.right - 2, Cell.top + 2));
	I_CHECK(!Menu.GetHandle() && !Command.GetNativeCommandId() && !F.Form->GetNativePopupActive() && !F.App.GetLastException());
	I_CHECK(Root->Calls == 0 && Menu.GetOnOpening().GetBindingKind() == TEventBindingKind::Named);
	Canvas.Detach();
	std::printf("7I_DESIGN attached_and_unattached_inert=1 private_panel_rows=3 clipped_rows=%zu empty_panels=0 exact_sources=1 no_native_ids=1\n",
		Tall.Cells);
}

void PopupFormDirectDisposalGate()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->Visible = false;
	auto& Actions = Root->Create<TActionList>();
	auto& Action = Actions.Add();
	Action.SetCaption(L"Direct disposal action");
	Root->SetActionList(TComponentRef<TActionList>(Actions));
	auto& Main = Root->Create<TMainMenu>();
	Main.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Action));
	Root->SetMainMenu(TComponentRef<TMainMenu>(Main));
	auto& Popup = Root->Create<TContextMenu>();
	Popup.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Action));
	Root->SetContextMenu(TComponentRef<TContextMenu>(Popup));
	auto& Button = Root->Create<TButton>();
	Button.Parent = Root.get();
	Button.SetAction(TComponentRef<TAction>(Action));
	Button.SetContextMenu(TComponentRef<TContextMenu>(Popup));
	auto& Toolbar = Root->Create<TToolBar>();
	Toolbar.Parent = Root.get();
	auto& Drop = Toolbar.AddItem(TToolBarButtonStyle::DropDown);
	Drop.SetAction(TComponentRef<TAction>(Action));
	Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
	Root->Realize();
	const auto FormRef = TComponentRef<TForm>(*Root);
	const auto ActionRef = TComponentRef<TAction>(Action);
	const auto PopupRef = TComponentRef<TContextMenu>(Popup);
	const auto DropRef = TComponentRef<TToolBarButton>(Drop);
	const auto RootWindow = Root->GetHandle(), ButtonWindow = Button.GetHandle(), BarWindow = Toolbar.GetHandle();
	const auto Menu = Main.GetHandle();
	I_CHECK(RootWindow && ButtonWindow && BarWindow && Menu);
	I_CHECK(!IsWindowVisible(RootWindow));
	I_CHECK(Root->GetActionList().Get() == &Actions && Root->GetContextMenu().Get() == &Popup && Button.GetContextMenu().Get() == &Popup &&
		Drop.GetDropDownMenu().Get() == &Popup);
	Root.reset();
	I_CHECK(!FormRef && !ActionRef && !PopupRef && !DropRef);
	I_CHECK(!IsWindow(RootWindow) && !IsWindow(ButtonWindow) && !IsWindow(BarWindow) && !IsMenu(Menu));
	I_CHECK(!App.GetLastException());
	std::printf(
		"7I_DIRECT_DISPOSAL attached_actions=1 popup_consumers=3 dropdown=1 explicit_clears=0 refs_expired=1 handles_released=1 exception=0%c", 10);
}

void ContextMenuGate()
{
	const auto Commands = Detail::TCommandTestAccess::Counts();
	const auto Menus = Detail::TDesignTestAccess::MenuCounts();

	PopupRuntimeGate();
	PopupFormDirectDisposalGate();
	PopupDesignGate();
	const auto After = Detail::TCommandTestAccess::Counts();
	const auto DesignAfter = Detail::TDesignTestAccess::MenuCounts();
	I_CHECK(After.MenusCreated - Commands.MenusCreated == After.MenusDestroyed - Commands.MenusDestroyed);
	I_CHECK(After.TablesCreated - Commands.TablesCreated == After.TablesDestroyed - Commands.TablesDestroyed);
	I_CHECK(DesignAfter.FontsCreated - Menus.FontsCreated == DesignAfter.FontsDestroyed - Menus.FontsDestroyed);
	I_CHECK(DesignAfter.ThemesOpened - Menus.ThemesOpened == DesignAfter.ThemesClosed - Menus.ThemesClosed);

	std::printf("7I_RESOURCES menus=%llu/%llu fonts=%llu/%llu themes=%llu/%llu shows=0 popups=0 takes=0\n",
		After.MenusCreated - Commands.MenusCreated, After.MenusDestroyed - Commands.MenusDestroyed, DesignAfter.FontsCreated - Menus.FontsCreated,
		DesignAfter.FontsDestroyed - Menus.FontsDestroyed, DesignAfter.ThemesOpened - Menus.ThemesOpened,
		DesignAfter.ThemesClosed - Menus.ThemesClosed);
}

#undef I_CHECK
