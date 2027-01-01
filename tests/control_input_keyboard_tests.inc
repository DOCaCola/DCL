#define KEY_CHECK(E)                                                                                                                                 \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TKeyboardFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	TForm& Root = *Lease.Host();
	TPanel& Host = Root.Create<TPanel>();
	TInputCustomProbe& Target = Host.Create<TInputCustomProbe>();

	explicit TKeyboardFixture(std::string_view Error = {})
		: Lease(Error)
	{
		Root.SetKeyPreview(false);
		Host.Parent = &Root;
		Target.Parent = &Host;
	}

	~TKeyboardFixture()
	{
		Root.GetOnKeyDown().Clear();
		Root.GetOnKeyUp().Clear();
		Root.GetOnKeyPress().Clear();
		Root.SetKeyPreview(false);
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	void Clean()
	{
		KEY_CHECK(!GetCapture() && !Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

void ControlKeyboardMutation()
{
	TKeyboardFixture F;
	auto& C = F.Target;
	std::vector<std::string> Trace;
	unsigned RootDown = 0, TargetDown = 0;
	KEY_CHECK(!F.Root.GetKeyPreview());
	F.Root.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent& Sender, TKeyEventArgs& A)
		{
			KEY_CHECK(&Sender == &F.Root);
			++RootDown;
			Trace.emplace_back("form");
			A.Key = VK_F22;
		});
	C.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent& Sender, TKeyEventArgs& A)
		{
			KEY_CHECK(&Sender == &C);
			++TargetDown;
			Trace.emplace_back("target");
			KEY_CHECK(A.Key == (F.Root.GetKeyPreview() ? VK_F22 : VK_F23));
			A.Key = VK_F24;
		});
	F.Realize();
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(RootDown == 0 && TargetDown == 1 && (Trace == std::vector<std::string>{ "target" }));
	KEY_CHECK(C.NativeKeys.size() == 1 && C.NativeKeys.back().second == VK_F24);
	F.Root.SetKeyPreview(true);
	Trace.clear();
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(RootDown == 1 && TargetDown == 2 && (Trace == std::vector<std::string>{ "form", "target" }) && C.NativeKeys.size() == 2);
	F.Root.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			++RootDown;
			A.Key = 0;
		});
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(RootDown == 2 && TargetDown == 2 && C.NativeKeys.size() == 2);
	F.Root.SetKeyPreview(false);
	C.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			++TargetDown;
			A.Key = 0;
		});
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(TargetDown == 3 && C.NativeKeys.size() == 2);
	unsigned Ups = 0;
	C.GetOnKeyUp().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			++Ups;
			A.Key = VK_F21;
		});
	NativeSendMessage(C.GetHandle(), WM_KEYUP, VK_F23, 0);
	KEY_CHECK((Ups == 1 && C.NativeKeys.back() == std::pair{ TCustomInputKind::KeyUp, unsigned(VK_F21) }));
	unsigned Repeats = 0;
	C.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs&)
		{
			++Repeats;
		});
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_F23, 1);
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_F23, LPARAM{ 1 } << 30);
	KEY_CHECK(Repeats == 2 && C.NativeKeys.back().second == VK_F23);
	unsigned RootOnly = 0;
	F.Root.SetKeyPreview(true);
	F.Root.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			++RootOnly;
			A.Key = 0;
		});
	NativeSendMessage(F.Root.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(RootOnly == 1);
	F.Clean();
	std::puts(
		"CONTROL_KEYBOARD preview=false_target_only,true_form_then_target root_once=1 mutation=forwarded zero=consumes repeat=per_message up=independent");
}

void ControlKeyboardCharacters()
{
	TKeyboardFixture F;
	auto& Edit = F.Root.Create<TTextEdit>();
	Edit.Parent = &F.Root;
	std::vector<std::string> Trace;
	F.Root.SetKeyPreview(true);
	F.Root.GetOnKeyPress().BindRuntime(F.Root,
		[&](TComponent&, TKeyPressArgs& A)
		{
			Trace.emplace_back("form");
			A.Character = L'B';
		});
	Edit.GetOnKeyPress().BindRuntime(F.Root,
		[&](TComponent&, TKeyPressArgs& A)
		{
			Trace.emplace_back("target");
			KEY_CHECK(A.Character == L'B');
			A.Character = L'C';
		});
	F.Realize();
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'A', 0);
	KEY_CHECK(Edit.GetEditText() == L"C" && (Trace == std::vector<std::string>{ "form", "target" }));
	Trace.clear();
	F.Root.GetOnKeyPress().BindRuntime(F.Root,
		[&](TComponent&, TKeyPressArgs& A)
		{
			Trace.emplace_back("form");
			A.Character = 0;
		});
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'A', 0);
	KEY_CHECK(Edit.GetEditText() == L"C" && (Trace == std::vector<std::string>{ "form" }));
	F.Root.SetKeyPreview(false);
	std::vector<wchar_t> Units;
	Edit.GetOnKeyPress().BindRuntime(F.Root,
		[&](TComponent&, TKeyPressArgs& A)
		{
			Units.push_back(A.Character);
			A.Character = 0;
		});
	for (const auto Unit : { wchar_t(0xd83d), wchar_t(0xde00), L'Z' })
		NativeSendMessage(Edit.GetHandle(), Unit == L'Z' ? WM_SYSCHAR : WM_CHAR, Unit, 0);
	KEY_CHECK((Units == std::vector<wchar_t>{ wchar_t(0xd83d), wchar_t(0xde00), L'Z' }) && Edit.GetEditText() == L"C");
	bool Alt = false;
	F.Target.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			Alt = HasShiftState(A.Shift, TShiftState::Alt);
			A.Key = 0;
		});
	NativeSendMessage(F.Target.GetHandle(), WM_SYSKEYDOWN, VK_F23, LPARAM{ 1 } << 29);
	KEY_CHECK(Alt);
	TScopedKeyboardState Keyboard;
	auto State = ReadKeyboardTable();
	State[VK_SHIFT] = State[VK_CONTROL] = 0x80;
	Keyboard.Set(State);
	TShiftState Modifiers = TShiftState::None;
	F.Target.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			Modifiers = A.Shift;
			A.Key = 0;
		});
	NativeSendMessage(F.Target.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(HasShiftState(Modifiers, TShiftState::Control | TShiftState::Shift));
	Keyboard.Restore();
	unsigned ReadOnlyCalls = 0;
	Edit.SetReadOnly(true);
	Edit.GetOnKeyPress().BindRuntime(F.Root,
		[&](TComponent&, TKeyPressArgs&)
		{
			++ReadOnlyCalls;
		});
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'X', 0);
	KEY_CHECK(ReadOnlyCalls == 1 && Edit.GetEditText() == L"C");
	Edit.SetReadOnly(false);
	unsigned Accepts = 0, Cancels = 0;
	Edit.GetOnAccept().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Accepts;
		});
	Edit.GetOnCancel().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Cancels;
		});
	NativeSendMessage(Edit.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	NativeSendMessage(Edit.GetHandle(), WM_KEYUP, VK_RETURN, 0);
	NativeSendMessage(Edit.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	NativeSendMessage(Edit.GetHandle(), WM_KEYUP, VK_ESCAPE, 0);
	KEY_CHECK(Accepts == 1 && Cancels == 1);
	Edit.GetOnKeyDown().BindRuntime(F.Root,
		[](TComponent&, TKeyEventArgs& A)
		{
			A.Key = 0;
		});
	NativeSendMessage(Edit.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	NativeSendMessage(Edit.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	KEY_CHECK(Accepts == 1 && Cancels == 1);
	F.Clean();
	std::puts("CONTROL_CHARACTER preview_edits=visible native_text=C zero=no_default UTF16=borrowed_units SYSCHAR=once SYSKEY=alt_context");
}

void ControlKeyboardQueued()
{
	TKeyboardFixture F;
	unsigned Downs = 0, Characters = 0;
	F.Realize();
	F.Target.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			++Downs;
			A.Key = 0;
		});
	F.Target.GetOnKeyPress().BindRuntime(F.Root,
		[&](TComponent&, TKeyPressArgs& A)
		{
			++Characters;
			KEY_CHECK(A.Character == L'q');
		});
	KEY_CHECK(PostMessageW(F.Target.GetHandle(), WM_KEYDOWN, VK_F23, 0));
	KEY_CHECK(PostMessageW(F.Target.GetHandle(), WM_CHAR, L'q', 0));
	for (unsigned Attempt = 0; Characters == 0 && Attempt < 256; ++Attempt)
	{
		MSG Pending{};
		KEY_CHECK(PeekMessageW(&Pending, nullptr, 0, 0, PM_NOREMOVE));
		int Quit = 0;
		KEY_CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(F.Root, Quit));
	}
	KEY_CHECK(Downs == 1 && Characters == 1 && F.Target.NativeKeys.size() == 1 && F.Target.NativeKeys.back().first == TCustomInputKind::Character);
	NativeSendMessage(F.Target.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	MSG Pending{};
	KEY_CHECK(Downs == 2 && Characters == 1 && !PeekMessageW(&Pending, F.Target.GetHandle(), WM_CHAR, WM_CHAR, PM_NOREMOVE));
	F.Clean();
	std::puts("CONTROL_KEYBOARD_QUEUED ordinary_target_once=1 zero_keeps_independent_character=1 direct_does_not_translate=1 pump_order=unchanged");
}

class TDirectionalTabStop final : public TCustomControl
{
public:
	explicit TDirectionalTabStop(TConstructionKey Key)
		: TCustomControl(Key)
	{
		SetTabStop(true);
	}

	bool QueriedWithKey = false;
	bool ReverseEntry = false;
	unsigned Characters = 0;

protected:
	bool NativeMessage(UINT Message, WPARAM Key, LPARAM Param, LRESULT& Result) override
	{
		if (Message == WM_GETDLGCODE && Key == VK_TAB && Param)
		{
			const auto& Input = *reinterpret_cast<const MSG*>(Param);
			QueriedWithKey = Input.message == WM_KEYDOWN && Input.hwnd == GetHandle();
			Result = GetKeyState(VK_SHIFT) < 0 ? 0 : DLGC_WANTTAB;
			return true;
		}
		if (Message == WM_SETFOCUS)
			ReverseEntry = GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_TAB) < 0;
		if (Message == WM_CHAR && Key == VK_TAB)
			++Characters;
		return false;
	}
};

void ControlListHeaderTab()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			struct TTag
			{
			};
			TNativeFixtureLease<TTag> Lease;
			auto& Form = *Lease.Host();
			Form.Name = "MainForm";
			auto& List = Form.Create<TListView>();
			List.Name = "Details";
			List.Parent = &Form;
			List.SetStyle(TListViewStyle::Report);
			List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 100 }, TListViewColumn{ L"Status", 80 } }));
			List.HeaderTabStop = true;
			List.AccessibleView = TAccessibleViewMembership::Control;
			auto& Next = Form.Create<TButton>();
			Next.Name = "Next";
			Next.Parent = &Form;
			const auto Bytes = WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
			auto Loaded = LoadForm(Lease.Ui(), Bytes);
			const auto& Copy = dynamic_cast<TListView&>(*Loaded.GetRoot().FindComponent("Details"));
			KEY_CHECK(Copy.GetHeaderTabStop() && Copy.GetAccessibleView() == TAccessibleViewMembership::Control);
			RealizeHost(Form, TDesktopPolicy::Hidden);
			const HWND Header = ListView_GetHeader(List.GetHandle());
			KEY_CHECK(GetWindowLongPtrW(Header, GWL_STYLE) & WS_TABSTOP);
			int Clicked = -1, ContextColumn = -1;
			TPixelPoint Anchor{};
			List.GetOnColumnClick().BindRuntime(Form,
				[&](TComponent&, int Column)
				{
					Clicked = Column;
				});
			List.GetOnColumnRightClick().BindRuntime(Form,
				[&](TComponent&, int Column, TPixelPoint Point)
				{
					ContextColumn = Column;
					Anchor = Point;
				});
			TScopedKeyboardState Keyboard;
			auto Keys = ReadKeyboardTable();
			Keys[VK_CONTROL] = Keys[VK_MENU] = 0;
			const auto Key = [&](UINT VirtualKey, bool Shift = false)
			{
				const HWND From = GetFocus();
				Keys[VK_SHIFT] = Shift ? 0x80 : 0;
				Keyboard.Set(Keys);
				for (const auto Message : { WM_KEYDOWN, WM_KEYUP })
				{
					KEY_CHECK(PostMessageW(From, Message, VirtualKey, 1));
					MSG Queued{};
					while (PeekMessageW(&Queued, From, Message, Message, PM_NOREMOVE))
					{
						int Quit = 0;
						KEY_CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(Form, Quit));
					}
				}
			};
			SetFocus(List.GetHandle());
			Key(VK_TAB);
			KEY_CHECK(GetFocus() == Header && Header_GetFocusedItem(Header) == 0);
			Key(VK_RIGHT);
			KEY_CHECK(Header_GetFocusedItem(Header) == 1);
			{
				Microsoft::WRL::ComPtr<IRawElementProviderFragmentRoot> Root;
				Microsoft::WRL::ComPtr<IRawElementProviderFragment> Focused;
				Microsoft::WRL::ComPtr<IRawElementProviderSimple> Column;
				KEY_CHECK(NativeAccessibleRaw(List).As(&Root) == S_OK);
				KEY_CHECK(Root->GetFocus(&Focused) == S_OK && Focused && Focused.As(&Column) == S_OK);
				VARIANT Value{};
				KEY_CHECK(Column->GetPropertyValue(UIA_ControlTypePropertyId, &Value) == S_OK && Value.lVal == UIA_HeaderItemControlTypeId);
				KEY_CHECK(Column->GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &Value) == S_OK && Value.boolVal == VARIANT_TRUE);
			}
			Key(VK_RETURN);
			KEY_CHECK(Clicked == 1);
			Key(VK_APPS);
			RECT Item{};
			KEY_CHECK(Header_GetItemRect(Header, 1, &Item));
			POINT Point{ Item.left, Item.bottom };
			ClientToScreen(Header, &Point);
			KEY_CHECK(ContextColumn == 1 && Anchor.X == Point.x && Anchor.Y == Point.y);
			Key(VK_LEFT);
			Key(VK_SPACE);
			KEY_CHECK(Clicked == 0);
			Key(VK_F10, true);
			KEY_CHECK(ContextColumn == 0);
			Key(VK_TAB, true);
			KEY_CHECK(GetFocus() == List.GetHandle());
			Key(VK_TAB);
			Key(VK_TAB);
			KEY_CHECK(GetFocus() == Next.GetHandle());
			Key(VK_TAB, true);
			KEY_CHECK(GetFocus() == Header);
			List.HeaderTabStop = false;
			KEY_CHECK(GetFocus() == List.GetHandle() && !(GetWindowLongPtrW(Header, GWL_STYLE) & WS_TABSTOP));
			KEY_CHECK(!Lease.App().GetLastException());
			return 0;
		});
}

class TRuntimeEditorPanel final : public TPanel
{
public:
	explicit TRuntimeEditorPanel(TConstructionKey Key)
		: TPanel(Key)
		, Edit(Create<TTextEdit>())
	{
		Edit.Parent = this;
	}

	TTextEdit& Edit;
};

void FormInitialFocus()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			struct TTag
			{
			};
			TNativeFixtureLease<TTag> Lease;
			auto& Main = *Lease.Host();
			const auto AddStops = [](TForm& Form) -> TTextEdit&
			{
				auto& Default = Form.Create<TButton>();
				Default.Parent = &Form;
				Form.SetDefaultButton(TComponentRef<TButton>(Default));
				auto& Panel = Form.Create<TPanel>();
				Panel.Parent = &Form;
				Panel.TabOrder = 0;
				auto& Ineligible = Panel.Create<TButton>();
				Ineligible.Parent = &Panel;
				Ineligible.Enabled = false;
				auto& Edit = Panel.Create<TTextEdit>();
				Edit.Parent = &Panel;
				return Edit;
			};
			auto& First = AddStops(Main);
			Main.Show(SW_SHOWNORMAL);
			KEY_CHECK(GetActiveWindow() == Main.GetHandle() && GetFocus() == First.GetHandle());
			auto Empty = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
			Empty->Create<TLabel>().Parent = Empty.get();
			Empty->Show(SW_SHOWNORMAL);
			KEY_CHECK(GetActiveWindow() == Empty->GetHandle() && GetFocus() == Empty->GetHandle());
			SetActiveWindow(Main.GetHandle());
			KEY_CHECK(GetFocus() == First.GetHandle());
			auto& Saved = *Main.GetDefaultButton().Get();
			SetFocus(Saved.GetHandle());
			SetFocus(nullptr);
			SetActiveWindow(Empty->GetHandle());
			SetActiveWindow(Main.GetHandle());
			KEY_CHECK(GetFocus() == Saved.GetHandle());
			auto Dialog = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
			auto& ModalFirst = AddStops(*Dialog);
			bool Focused = false;
			KEY_CHECK(Lease.Ui().GetDispatcher().Queue(
				[&]
				{
					Focused = GetActiveWindow() == Dialog->GetHandle() && GetFocus() == ModalFirst.GetHandle();
					Dialog->FinishModal(TModalResult::Accepted);
				}));
			KEY_CHECK(Dialog->ShowModal(Main) == TModalResult::Accepted && Focused);
			KEY_CHECK(GetActiveWindow() == Main.GetHandle() && GetFocus() == Saved.GetHandle());
			KEY_CHECK(Lease.Ui().GetDispatcher().Queue(
				[&]
				{
					SetActiveWindow(Empty->GetHandle());
					Dialog->FinishModal(TModalResult::Cancelled);
				}));
			KEY_CHECK(Dialog->ShowModal(Main) == TModalResult::Cancelled && GetActiveWindow() == Empty->GetHandle());
			// Hiding or closing the active form activates the next window even though the private desktop thread never owns the foreground.
			Empty->Show(SW_HIDE);
			KEY_CHECK(GetActiveWindow() == Main.GetHandle() && GetFocus() == Saved.GetHandle());
			auto Tool = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
			Tool->SetWindowOwner(TComponentRef<TForm>(Main));
			AddStops(*Tool);
			Tool->Show(SW_SHOWNORMAL);
			KEY_CHECK(GetActiveWindow() == Tool->GetHandle());
			Tool.reset();
			KEY_CHECK(GetActiveWindow() == Main.GetHandle() && GetFocus() == Saved.GetHandle());
			// Minimizing clears the focus before the form deactivates; restoring returns to the remembered child.
			NativeSendMessage(Main.GetHandle(), WM_SYSCOMMAND, SC_MINIMIZE, 0);
			KEY_CHECK(IsIconic(Main.GetHandle()) && GetFocus() != Saved.GetHandle());
			NativeSendMessage(Main.GetHandle(), WM_SYSCOMMAND, SC_RESTORE, 0);
			KEY_CHECK(!IsIconic(Main.GetHandle()) && GetActiveWindow() == Main.GetHandle() && GetFocus() == Saved.GetHandle());
			SetFocus(nullptr);
			SetActiveWindow(Empty->GetHandle());
			SetActiveWindow(Main.GetHandle());
			KEY_CHECK(GetFocus() == Saved.GetHandle());
			// A hidden remembered child is not restored.
			SetActiveWindow(Empty->GetHandle());
			Saved.Visible = false;
			SetActiveWindow(Main.GetHandle());
			KEY_CHECK(GetFocus() == First.GetHandle());
			return 0;
		});
}

void ControlTabOrder()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			struct TTag
			{
			};
			TNativeFixtureLease<TTag> Lease;
			auto& Form = *Lease.Host();
			Form.Name = "MainForm";
			auto& Tabs = Form.Create<TTabControl>();
			Tabs.Name = "Tabs";
			Tabs.Parent = &Form;
			auto& Pages = Form.Create<TPageControl>();
			Pages.Name = "Pages";
			Pages.Parent = &Tabs;
			auto& Page = Pages.AddPage(L"Contents");
			Page.Name = "Contents";
			auto& List = Page.Create<TListView>();
			List.Name = "List";
			List.Parent = &Page;
			auto& Link = Form.Create<TLinkLabel>();
			Link.Name = "Link";
			Link.Caption = L"<a>Details</a>";
			Link.Parent = &Form;
			auto& Button = Form.Create<TButton>();
			Button.Name = "Done";
			Button.Parent = &Form;
			RealizeHost(Form, TDesktopPolicy::Hidden);
			TScopedKeyboardState Keyboard;
			auto Keys = ReadKeyboardTable();
			Keys[VK_CONTROL] = Keys[VK_MENU] = 0;
			Keys[VK_TAB] = 0x80;
			const auto Tab = [&](TWinControl& Expected, bool Reverse = false)
			{
				Keys[VK_SHIFT] = Reverse ? 0x80 : 0;
				Keyboard.Set(Keys);
				const auto From = GetFocus();
				KEY_CHECK(PostMessageW(From, WM_KEYDOWN, VK_TAB, 1));
				MSG Queued{};
				while (PeekMessageW(&Queued, From, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE))
				{
					int Quit = 0;
					KEY_CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(Form, Quit));
				}
				if (GetFocus() != Expected.GetHandle())
				{
					std::fprintf(stderr, "Tab from %p reverse=%d expected %.*s (%p), actual %p\n", From, Reverse,
						static_cast<int>(Expected.GetName().size()), Expected.GetName().data(), Expected.GetHandle(), GetFocus());
				}
				KEY_CHECK(GetFocus() == Expected.GetHandle());
				if (From != GetFocus())
					KEY_CHECK(!PeekMessageW(&Queued, From, WM_CHAR, WM_CHAR, PM_NOREMOVE));
			};
			SetFocus(Button.GetHandle());
			Tab(Tabs);
			Tab(Pages);
			Tab(List);
			Tab(Link);
			Tab(Button);
			Tab(Link, true);
			Tab(List, true);
			Tab(Pages, true);
			Tab(Tabs, true);
			Tab(Button, true);
			const auto Save = [&](TForm& Root)
			{
				return WriteForm(CaptureForm(Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
			};
			KEY_CHECK(Save(Form).find("\"TabOrder\"") == std::string::npos);
			const auto Stacking = GetWindow(Button.GetHandle(), GW_HWNDPREV);
			Button.TabOrder = -8;
			KEY_CHECK(Button.TabOrder == 0 && Tabs.TabOrder == 1 && Link.TabOrder == 2);
			KEY_CHECK(GetWindow(Button.GetHandle(), GW_HWNDPREV) == Stacking);
			Tab(Tabs);
			Tab(Button, true);
			const auto Bytes = Save(Form);
			auto Loaded = LoadForm(Lease.Ui(), Bytes);
			KEY_CHECK(dynamic_cast<TButton&>(*Loaded.GetRoot().FindComponent("Done")).TabOrder == 0);
			KEY_CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), GetBuiltinFormComponents()->GetCatalog()) == Bytes);
			const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
			const auto Doc = ReadForm(Bytes, Catalog);
			const auto& Nodes = Doc.GetData().Nodes;
			const auto ButtonId = std::ranges::find(Nodes, "Done", &TFormNode::Name)->Id;
			TEditingSession Editor(Doc, Catalog);
			auto Edit = Editor.BeginEdit("Move button to last tab stop");
			Edit.SetProperties(ButtonId, std::array{ TFormProperty("TabOrder", std::int64_t{ 100 }) });
			KEY_CHECK(Editor.Commit(std::move(Edit)));
			const auto Edited = WriteForm(Editor.GetSnapshot().GetDocument(), Catalog);
			KEY_CHECK(Edited.find("\"TabOrder\"") == std::string::npos);
			KEY_CHECK(Editor.Undo() && WriteForm(Editor.GetSnapshot().GetDocument(), Catalog) == Bytes);
			KEY_CHECK(Editor.Redo() && WriteForm(Editor.GetSnapshot().GetDocument(), Catalog) == Edited);
			auto& Directional = Form.Create<TDirectionalTabStop>();
			Directional.Parent = &Form;
			Directional.Realize();
			Tab(Directional, true);
			KEY_CHECK(Directional.ReverseEntry);
			Tab(Directional);
			KEY_CHECK(Directional.QueriedWithKey);
			MSG Queued{};
			int Quit = 0;
			while (PeekMessageW(&Queued, Directional.GetHandle(), WM_CHAR, WM_CHAR, PM_NOREMOVE))
				KEY_CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(Form, Quit));
			KEY_CHECK(Directional.Characters == 1);
			Tab(Link, true);

			Form.Show(SW_SHOWNOACTIVATE);
			auto& Panel = Form.Create<TRuntimeEditorPanel>();
			Panel.Align = TAlign::Client;
			Panel.Parent = &Form;
			KEY_CHECK(Panel.HandleAllocated() && Panel.Edit.HandleAllocated());
			KEY_CHECK(GetWindow(Form.GetHandle(), GW_CHILD) == Panel.GetHandle());
			RECT Client{};
			KEY_CHECK(GetClientRect(Form.GetHandle(), &Client));
			KEY_CHECK((Panel.GetNativeBounds() == TPixelBounds{ 0, 0, Client.right, Client.bottom }));
			SetFocus(Button.GetHandle());
			Tab(Panel.Edit, true);

			auto& Hidden = Form.Create<TRuntimeEditorPanel>();
			Hidden.Visible = false;
			Hidden.Parent = &Form;
			KEY_CHECK(!Hidden.HandleAllocated() && !Hidden.Edit.HandleAllocated());
			auto& Moved = Form.Create<TButton>();
			Moved.Parent = &Hidden;
			KEY_CHECK(!Moved.HandleAllocated());
			Moved.Parent = &Panel;
			KEY_CHECK(Moved.HandleAllocated() && GetParent(Moved.GetHandle()) == Panel.GetHandle());
			Hidden.Visible = true;
			KEY_CHECK(Hidden.HandleAllocated() && IsWindowVisible(Hidden.Edit.GetHandle()));
			auto& Nested = Panel.Create<TPanel>();
			Nested.Parent = &Panel;
			Panel.Visible = false;
			auto& Late = Form.Create<TButton>();
			Late.Parent = &Nested;
			KEY_CHECK(!Late.HandleAllocated());
			Panel.Visible = true;
			KEY_CHECK(IsWindowVisible(Late.GetHandle()));

			KEY_CHECK(!Lease.App().GetLastException());
			return 0;
		});
}

void ControlLabelMnemonics()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			struct TTag
			{
			};
			TNativeFixtureLease<TTag> Lease;
			auto& Form = *Lease.Host();
			Form.Name = "OptionsForm";
			auto& Options = Form.Create<TGroupBox>();
			Options.Name = "Options";
			Options.Parent = &Form;
			const auto AddLabel = [&](const char* Name, const wchar_t* Caption) -> TLabel&
			{
				auto& Label = Form.Create<TLabel>();
				Label.Name = Name;
				Label.Parent = &Options;
				Label.Caption = Caption;
				return Label;
			};
			const auto AddCombo = [&](const char* Name) -> TComboBox&
			{
				auto& Combo = Form.Create<TComboBox>();
				Combo.Name = Name;
				Combo.Parent = &Options;
				Combo.SetStyle(TComboBoxStyle::DropDownList);
				return Combo;
			};
			auto& DefaultPage = AddLabel("DefaultPageLabel", L"&Default start page:");
			auto& PageCombo = AddCombo("DefaultPageCombo");
			AddLabel("UpdateSpeedLabel", L"&Real time update speed:");
			auto& SpeedCombo = AddCombo("UpdateSpeedCombo");
			auto& Button = Form.Create<TButton>();
			Button.Name = "CancelButton";
			Button.Parent = &Form;
			RealizeHost(Form, TDesktopPolicy::Visible);
			SetFocus(Button.GetHandle());
			const auto Mnemonic = [&](wchar_t Letter, TWinControl& Expected)
			{
				const HWND From = GetFocus();
				KEY_CHECK(PostMessageW(From, WM_SYSCHAR, Letter, 1L << 29));
				MSG Character{};
				int Code = 0;
				while (PeekMessageW(&Character, From, WM_SYSCHAR, WM_SYSCHAR, PM_NOREMOVE))
					KEY_CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(Form, Code));
				KEY_CHECK(GetFocus() == Expected.GetHandle());
			};
			Mnemonic(L'd', PageCombo);
			Mnemonic(L'r', SpeedCombo);
			DefaultPage.FocusControl = TComponentRef<TWinControl>(Button);
			Mnemonic(L'd', Button);
			DefaultPage.ShowAccelChar = false;
			KEY_CHECK(GetWindowLongPtrW(DefaultPage.GetHandle(), GWL_STYLE) & SS_NOPREFIX);
			auto Raw = NativeAccessibleRaw(DefaultPage);
			VARIANT Name{};
			KEY_CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR &&
				std::wstring_view(Name.bstrVal) == DefaultPage.GetCaption());
			VariantClear(&Name);
			auto& Alternate = AddLabel("AlternateLabel", L"&Details");
			Alternate.FocusControl = TComponentRef<TWinControl>(PageCombo);
			Mnemonic(L'd', PageCombo);
			Alternate.Visible = false;
			DefaultPage.ShowAccelChar = true;
			KEY_CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR &&
				std::wstring_view(Name.bstrVal) == L"Default start page:");
			VariantClear(&Name);
			Mnemonic(L'd', Button);
			const auto Bytes = WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
			auto Loaded = LoadForm(Lease.Ui(), Bytes);
			auto& Reloaded = static_cast<TLabel&>(*Loaded.GetRoot().FindComponent("DefaultPageLabel"));
			KEY_CHECK(Reloaded.GetFocusControl().Get() == Loaded.GetRoot().FindComponent("CancelButton"));
			KEY_CHECK(!Lease.App().GetLastException());
			return 0;
		});
}

void ControlDialogKeys()
{
	TKeyboardFixture F;
	auto& List = F.Root.Create<TListBox>();
	List.Parent = &F.Root;
	auto& Button = F.Root.Create<TButton>();
	Button.Parent = &F.Root;
	unsigned Clicks = 0;
	Button.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Clicks;
		});
	std::vector<std::pair<unsigned, bool>> Keys;
	F.Root.SetKeyPreview(true);
	F.Root.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& Args)
		{
			Keys.emplace_back(Args.Key, HasShiftState(Args.Shift, TShiftState::Control));
		});
	F.Realize();
	TScopedKeyboardState Keyboard;
	auto State = ReadKeyboardTable();
	State[VK_SHIFT] = State[VK_MENU] = State[VK_CONTROL] = 0;
	const auto Key = [&](unsigned Code, bool Control = false)
	{
		State[VK_CONTROL] = Control ? 0x80 : 0;
		Keyboard.Set(State);
		const auto Window = List.GetHandle();
		KEY_CHECK(PostMessageW(Window, WM_KEYDOWN, Code, 1));
		MSG Queued{};
		while (PeekMessageW(&Queued, Window, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE))
		{
			int Quit = 0;
			KEY_CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(F.Root, Quit));
		}
	};
	SetFocus(List.GetHandle());
	Key(VK_ESCAPE);
	Key(VK_ESCAPE, true);
	Key(VK_RETURN);
	const std::vector<std::pair<unsigned, bool>> Expected{ { VK_ESCAPE, false }, { VK_ESCAPE, true }, { VK_RETURN, false } };
	KEY_CHECK(Keys == Expected);
	F.Root.ReleaseHandle();
	F.Root.SetCancelButton(TComponentRef<TButton>(Button));
	F.Root.SetDefaultButton(TComponentRef<TButton>(Button));
	F.Realize();
	SetFocus(List.GetHandle());
	Key(VK_ESCAPE);
	Key(VK_RETURN);
	KEY_CHECK(Clicks == 2 && Keys == Expected);
	SetFocus(List.GetHandle());
	KEY_CHECK(GetFocus() == List.GetHandle());
	Key(VK_TAB);
	KEY_CHECK(Keys == Expected && GetFocus() == Button.GetHandle());
	F.Clean();
}

void ControlKeyboardRetirement()
{
	for (unsigned Preview = 0; Preview < 2; ++Preview)
		for (unsigned Mutation = 0; Mutation < 8; ++Mutation)
		{
			TKeyboardFixture F;
			auto* C = &F.Target;
			const TComponentRef<TInputCustomProbe> Weak(*C);
			auto& Other = F.Root.Create<TPanel>();
			Other.Parent = &F.Root;
			unsigned TargetCalls = 0;
			bool Nested = false;
			F.Root.SetKeyPreview(Preview != 0);
			const auto Mutate = [&](TKeyEventArgs&)
			{
				if (Nested)
					return;
				Nested = true;
				switch (Mutation)
				{
					case 0:
						F.Host.Erase(*C);
						break;
					case 1:
						C->ReleaseHandle();
						C->Realize();
						break;
					case 2:
						F.Root.Erase(F.Host);
						break;
					case 3:
						C->Parent = &Other;
						break;
					case 4:
						C->Enabled = false;
						break;
					case 5:
						C->Visible = false;
						C->Visible = true;
						break;
					case 6:
						NativeSendMessage(C->GetHandle(), WM_KEYDOWN, VK_F24, 0);
						break;
					case 7:
						SetFocus(Other.GetHandle());
						KEY_CHECK(GetFocus() == Other.GetHandle());
						break;
				}
			};
			if (Preview)
			{
				F.Root.GetOnKeyDown().BindRuntime(F.Root,
					[&](TComponent&, TKeyEventArgs& A)
					{
						Mutate(A);
					});
				C->GetOnKeyDown().BindRuntime(F.Root,
					[&](TComponent&, TKeyEventArgs&)
					{
						++TargetCalls;
					});
			}
			else
				C->GetOnKeyDown().BindRuntime(F.Root,
					[&](TComponent&, TKeyEventArgs& A)
					{
						++TargetCalls;
						Mutate(A);
					});
			F.Realize();
			if (Mutation == 7)
			{
				SetFocus(C->GetHandle());
				KEY_CHECK(GetFocus() == C->GetHandle());
			}
			NativeSendMessage(C->GetHandle(), WM_KEYDOWN, VK_F23, 0);
			KEY_CHECK(Nested && TargetCalls == (Mutation == 6 ? (Preview ? 1u : 2u) : (Preview ? 0u : 1u)));
			if (Mutation == 0 || Mutation == 2)
				KEY_CHECK(!Weak);
			else if (Mutation == 6)
				KEY_CHECK(Weak.Get()->NativeKeys.size() == 1 && Weak.Get()->NativeKeys.back().second == VK_F24);
			else
				KEY_CHECK(Weak && Weak.Get()->NativeKeys.empty());
			F.Clean();
		}
	for (unsigned Phase = 0; Phase < 3; ++Phase)
	{
		TKeyboardFixture F("keyboard callback failure");
		F.Root.SetKeyPreview(true);
		unsigned Tail = 0;
		const auto Fail = []()
		{
			throw std::runtime_error("keyboard callback failure");
		};
		F.Target.GetOnKeyDown().BindRuntime(F.Root,
			[&](TComponent&, TKeyEventArgs&)
			{
				++Tail;
			});
		if (Phase == 0)
			F.Root.GetOnKeyDown().BindRuntime(F.Root,
				[&](TComponent&, TKeyEventArgs&)
				{
					Fail();
				});
		else if (Phase == 1)
			F.Target.GetOnKeyDown().BindRuntime(F.Root,
				[&](TComponent&, TKeyEventArgs&)
				{
					Fail();
				});
		else
			F.Target.GetOnKeyPress().BindRuntime(F.Root,
				[&](TComponent&, TKeyPressArgs&)
				{
					Fail();
				});
		F.Realize();
		NativeSendMessage(F.Target.GetHandle(), Phase == 2 ? WM_CHAR : WM_KEYDOWN, Phase == 2 ? L'a' : VK_F23, 0);
		KEY_CHECK(F.Lease.App().GetLastException() && Tail == 0 && F.Target.NativeKeys.empty() && !GetCapture());
	}
	std::puts("CONTROL_KEYBOARD_RETIREMENT preview_and_target=8_mutations weak_source=1 native_default_stale=0 callback_failures=3 capture=0");
}

void ControlKeyboardReceiver()
{
	TKeyboardFixture F;
	auto& Receiver = F.Root.Create<TComponent>();
	const TComponentRef<TComponent> Weak(Receiver);
	unsigned Calls = 0;
	F.Root.SetKeyPreview(true);
	F.Root.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs&)
		{
			F.Root.Erase(Receiver);
		});
	F.Target.GetOnKeyDown().BindRuntime(Receiver,
		[&](TComponent&, TKeyEventArgs&)
		{
			++Calls;
		});
	F.Realize();
	NativeSendMessage(F.Target.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(!Weak && Calls == 0 && F.Target.NativeKeys.size() == 1);
	F.Clean();
	unsigned Old = 0, Replacement = 0;
	F.Target.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs&)
		{
			++Old;
		});
	F.Root.GetOnKeyDown().BindRuntime(F.Root,
		[&](TComponent&, TKeyEventArgs& A)
		{
			A.Key = VK_F22;
			F.Target.GetOnKeyDown().BindRuntime(F.Root,
				[&](TComponent&, TKeyEventArgs& B)
				{
					KEY_CHECK(B.Key == VK_F22);
					++Replacement;
					B.Key = VK_F24;
				});
		});
	NativeSendMessage(F.Target.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	KEY_CHECK(Old == 0 && Replacement == 1 && F.Target.NativeKeys.size() == 2 && F.Target.NativeKeys.back().second == VK_F24);
	F.Clean();
	std::puts("CONTROL_KEYBOARD_RECEIVER expired_target_handler=0 live_source_default=1");
}

void ControlFocusTransitions()
{
	TKeyboardFixture F;
	auto& Other = F.Root.Create<TPanel>();
	Other.Parent = &F.Root;
	auto& Left = F.Host.Create<TTextEdit>();
	Left.Parent = &F.Host;
	auto& Right = F.Host.Create<TTextEdit>();
	Right.Parent = &F.Host;
	auto& Outside = Other.Create<TTextEdit>();
	Outside.Parent = &Other;
	auto& Combo = F.Root.Create<TComboBox>();
	Combo.Parent = &F.Root;
	std::vector<std::string> Trace;
	const auto Bind = [&](auto& C, std::string Name)
	{
		C.GetOnEnter().BindRuntime(F.Root,
			[&, Name](TComponent&)
			{
				Trace.push_back("enter:" + Name);
			});
		C.GetOnExit().BindRuntime(F.Root,
			[&, Name](TComponent&)
			{
				Trace.push_back("exit:" + Name);
			});
	};
	Bind(F.Host, "host");
	Bind(Other, "other");
	Bind(Left, "left");
	Bind(Right, "right");
	Bind(Outside, "outside");
	Bind(Combo, "combo");
	F.Realize();
	const auto Set = [](auto& C, HWND Old = nullptr)
	{
		NativeSendMessage(C.GetHandle(), WM_SETFOCUS, reinterpret_cast<WPARAM>(Old), 0);
	};
	const auto Kill = [](auto& C, HWND Next)
	{
		NativeSendMessage(C.GetHandle(), WM_KILLFOCUS, reinterpret_cast<WPARAM>(Next), 0);
	};
	Trace.clear();
	Set(Left);
	KEY_CHECK((Trace == std::vector<std::string>{ "enter:host", "enter:left" }));
	Trace.clear();
	NativeSendMessage(Left.GetHandle(), WM_CANCELMODE, 0, 0);
	KEY_CHECK(Trace.empty());
	Trace.clear();
	Kill(Left, Right.GetHandle());
	Set(Right, Left.GetHandle());
	KEY_CHECK((Trace == std::vector<std::string>{ "exit:left", "enter:right" }));
	Trace.clear();
	Kill(Right, Outside.GetHandle());
	Set(Outside, Right.GetHandle());
	KEY_CHECK((Trace == std::vector<std::string>{ "exit:right", "exit:host", "enter:other", "enter:outside" }));
	Trace.clear();
	Kill(Right, Left.GetHandle());
	KEY_CHECK(Trace.empty());
	Trace.clear();
	Kill(Outside, Combo.GetHandle());
	Set(Combo, Outside.GetHandle());
	KEY_CHECK((Trace == std::vector<std::string>{ "exit:outside", "exit:other", "enter:combo" }));
	COMBOBOXINFO Info{ sizeof(Info) };
	KEY_CHECK(GetComboBoxInfo(Combo.GetHandle(), &Info) && Info.hwndItem && Info.hwndList);
	Trace.clear();
	NativeSendMessage(Info.hwndItem, WM_SETFOCUS, reinterpret_cast<WPARAM>(Combo.GetHandle()), 0);
	NativeSendMessage(Info.hwndItem, WM_KILLFOCUS, reinterpret_cast<WPARAM>(Info.hwndList), 0);
	Set(Combo, Info.hwndItem);
	KEY_CHECK(Trace.empty());
	Trace.clear();
	Kill(Combo, nullptr);
	KEY_CHECK(Trace.empty());
	Set(Combo);
	KEY_CHECK(Trace.empty());
	KEY_CHECK(!TForm::StaticClass().FindEvent("OnEnter") && !TForm::StaticClass().FindEvent("OnExit"));
	F.Clean();
	std::puts(
		"CONTROL_FOCUS owner_path=synthetic_native_messages old=leaf_outward new=ancestors_inward common_prefix=excluded composite_parts=one logical_exit=once form_departure=remembered");
}

void ControlFocusReentry()
{
	{
		TKeyboardFixture F;
		auto& Left = F.Host.Create<TTextEdit>();
		Left.Parent = &F.Host;
		auto& Right = F.Root.Create<TTextEdit>();
		Right.Parent = &F.Root;
		auto& Replacement = F.Root.Create<TTextEdit>();
		Replacement.Parent = &F.Root;
		std::vector<std::string> Trace;
		F.Host.GetOnExit().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Trace.emplace_back("host-exit");
			});
		Right.GetOnEnter().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Trace.emplace_back("stale-enter");
			});
		Replacement.GetOnEnter().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Trace.emplace_back("replacement-enter");
			});
		Left.GetOnExit().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Trace.emplace_back("left-exit");
				NativeSendMessage(Replacement.GetHandle(), WM_SETFOCUS, 0, 0);
			});
		F.Realize();
		NativeSendMessage(Left.GetHandle(), WM_SETFOCUS, 0, 0);
		Trace.clear();
		NativeSendMessage(Left.GetHandle(), WM_KILLFOCUS, reinterpret_cast<WPARAM>(Right.GetHandle()), 0);
		KEY_CHECK((Trace == std::vector<std::string>{ "left-exit", "host-exit", "replacement-enter" }));
		F.Clean();
	}
	{
		TKeyboardFixture F;
		auto& Left = F.Host.Create<TTextEdit>();
		Left.Parent = &F.Host;
		auto& Right = F.Host.Create<TTextEdit>();
		Right.Parent = &F.Host;
		unsigned Exits = 0, Enters = 0;
		Left.GetOnExit().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Exits;
			});
		Right.GetOnEnter().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Enters;
			});
		F.Realize();
		NativeSendMessage(Left.GetHandle(), WM_SETFOCUS, 0, 0);
		F.Host.Erase(Left);
		NativeSendMessage(Right.GetHandle(), WM_SETFOCUS, 0, 0);
		KEY_CHECK(Exits == 0 && Enters == 1);
		F.Clean();
	}
	{
		TKeyboardFixture F("focus callback failure");
		unsigned Tail = 0;
		auto& Left = F.Host.Create<TTextEdit>();
		Left.Parent = &F.Host;
		auto& Sibling = F.Root.Create<TTextEdit>();
		Sibling.Parent = &F.Root;
		F.Host.GetOnExit().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Tail;
			});
		Left.GetOnExit().BindRuntime(F.Root,
			[](TComponent&)
			{
				throw std::runtime_error("focus callback failure");
			});
		F.Realize();
		NativeSendMessage(Left.GetHandle(), WM_SETFOCUS, 0, 0);
		NativeSendMessage(Left.GetHandle(), WM_KILLFOCUS, reinterpret_cast<WPARAM>(Sibling.GetHandle()), 0);
		KEY_CHECK(F.Lease.App().GetLastException() && Tail == 0 && !GetCapture());
	}
	std::puts("CONTROL_FOCUS_REENTRY replacement=owns_remainder retired_source_exit=0 callback_failure_tail=0");
}

void ControlFocusFormScope()
{
	TKeyboardFixture F;
	auto& Left = F.Host.Create<TTextEdit>();
	Left.Parent = &F.Host;
	auto& Right = F.Root.Create<TTextEdit>();
	Right.Parent = &F.Root;
	auto Second = MakeComponent<TForm>(TConstructionContext(F.Lease.Ui()));
	Second->Visible = false;
	auto& Remote = Second->Create<TTextEdit>();
	Remote.Parent = Second.get();
	auto& Other = Second->Create<TTextEdit>();
	Other.Parent = Second.get();
	std::vector<std::string> Trace;
	const auto Bind = [&](auto& C, TComponent& Receiver, std::string Name)
	{
		C.GetOnEnter().BindRuntime(Receiver,
			[&, Name](TComponent&)
			{
				Trace.push_back("enter:" + Name);
			});
		C.GetOnExit().BindRuntime(Receiver,
			[&, Name](TComponent&)
			{
				Trace.push_back("exit:" + Name);
			});
	};
	Bind(F.Host, F.Root, "host");
	Bind(Left, F.Root, "left");
	Bind(Right, F.Root, "right");
	Bind(Remote, *Second, "remote");
	Bind(Other, *Second, "other");
	F.Realize();
	RealizeHost(*Second, TDesktopPolicy::Hidden);
	const auto Set = [](auto& C, HWND Old = nullptr)
	{
		NativeSendMessage(C.GetHandle(), WM_SETFOCUS, reinterpret_cast<WPARAM>(Old), 0);
	};
	const auto Kill = [](auto& C, HWND Next)
	{
		NativeSendMessage(C.GetHandle(), WM_KILLFOCUS, reinterpret_cast<WPARAM>(Next), 0);
	};
	Trace.clear();
	Set(Left);
	KEY_CHECK((Trace == std::vector<std::string>{ "enter:host", "enter:left" }));
	Trace.clear();
	Kill(Left, nullptr);
	KEY_CHECK(Trace.empty());
	Set(Left);
	KEY_CHECK(Trace.empty());
	Kill(Left, GetDesktopWindow());
	KEY_CHECK(Trace.empty());
	Set(Left, GetDesktopWindow());
	KEY_CHECK(Trace.empty());
	Kill(Left, Remote.GetHandle());
	KEY_CHECK(Trace.empty());
	Set(Remote, Left.GetHandle());
	KEY_CHECK((Trace == std::vector<std::string>{ "enter:remote" }));
	Trace.clear();
	Kill(Remote, Left.GetHandle());
	KEY_CHECK(Trace.empty());
	Set(Left, Remote.GetHandle());
	KEY_CHECK(Trace.empty());
	Kill(Left, Other.GetHandle());
	Set(Other, Left.GetHandle());
	KEY_CHECK((Trace == std::vector<std::string>{ "exit:remote", "enter:other" }));
	Trace.clear();
	Kill(Other, Right.GetHandle());
	KEY_CHECK(Trace.empty());
	Set(Right, Other.GetHandle());
	KEY_CHECK((Trace == std::vector<std::string>{ "exit:left", "exit:host", "enter:right" }));
	F.Clean();
	std::puts(
		"CONTROL_FOCUS_FORM_SCOPE paths=per_form null_kill_events=0 foreign_kill_events=0 other_form_kill_events=0 same_leaf_return_events=0 remembered_transition=1");
}

void ControlInputKeyboardFocus()
{
	ControlKeyboardMutation();
	ControlKeyboardCharacters();
	ControlKeyboardQueued();
	ControlDialogKeys();
	FormInitialFocus();
	ControlTabOrder();
	ControlLabelMnemonics();
	ControlListHeaderTab();
	ControlKeyboardRetirement();
	ControlKeyboardReceiver();
	ControlFocusTransitions();
	ControlFocusReentry();
	ControlFocusFormScope();
}

#undef KEY_CHECK
