LOGFONTW ActionBarFont(HWND Window)
{
	LOGFONTW Result{};
	const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
	CHECK(GetObjectW(Font, sizeof(Result), &Result) == sizeof(Result));
	return Result;
}

void CheckSystemMenuFont(HWND Window)
{
	NONCLIENTMETRICSW Metrics{ sizeof(Metrics) };
	CHECK(SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, GetDpiForWindow(Window)));
	const auto Font = ActionBarFont(Window);
	CHECK(std::wstring_view(Font.lfFaceName) == Metrics.lfMenuFont.lfFaceName && Font.lfHeight == Metrics.lfMenuFont.lfHeight &&
		Font.lfWeight == Metrics.lfMenuFont.lfWeight);
}

void CheckActionHover(TCustomActionBar& Bar, TActionClientItem& Item)
{
	const auto Window = Bar.GetHandle();
	const auto R = Bar.GetItemRect(Item);
	TPaintedMemoryDc Idle(R.right, R.bottom), Hot(R.right, R.bottom), After(R.right, R.bottom);
	const auto Render = [&](TPaintedMemoryDc& Image)
	{
		NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT);
	};
	Render(Idle);
	NativeSendMessage(Window, WM_MOUSEMOVE, 0, MAKELPARAM(R.left + 2, R.top + 2));
	CHECK(Bar.GetHotItem() == &Item);
	Render(Hot);
	CHECK(!Idle.Equals(Hot));
	NativeSendMessage(Window, WM_MOUSELEAVE, 0, 0);
	CHECK(!Bar.GetHotItem());
	Render(After);
	CHECK(Idle.Equals(After));
}

void CheckActionMenuPointer(
	TForm& Form, TActionMainMenuBar& Menu, TActionClientItem& Heading, TActionClientItem& Submenu, TActionClientItem& Command, const int& Executions)
{
	const HWND Root = Form.GetHandle();
	const HWND Bar = Menu.GetHandle();
	const auto ItemPoint = [](TCustomActionBar& View, TActionClientItem& Item)
	{
		const RECT R = View.GetItemRect(Item);
		return MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	};
	const auto PopupBar = [](HWND Window) -> TCustomActionBar&
	{
		auto* Control = reinterpret_cast<TWinControl*>(GetWindowLongPtrW(GetWindow(Window, GW_CHILD), GWLP_USERDATA));
		auto* View = dynamic_cast<TCustomActionBar*>(Control);
		if (!View)
			throw std::logic_error("Expected a dropdown action bar.");
		return *View;
	};
	const auto HeadingPoint = ItemPoint(Menu, Heading);
	const int Before = Executions;
	MSG Message{};
	{
		TActionPopupInput Input(Root,
			[&]() -> TActionClients&
			{
				return Heading;
			});
		Input.CloseFromInspection = true;
		Input.Inspect = [&](TActionClients&)
		{
			NativeSendMessage(Bar, WM_LBUTTONUP, 0, HeadingPoint);
			auto& Parent = PopupBar(Input.PopupWindow);
			CHECK(SendMessageW(Parent.GetHandle(), WM_GETFONT, 0, 0) == SendMessageW(Bar, WM_GETFONT, 0, 0));
			const auto Point = ItemPoint(Parent, Submenu);
			const auto ClickParent = [&]
			{
				NativeSendMessage(Parent.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
				NativeSendMessage(Parent.GetHandle(), WM_LBUTTONUP, 0, Point);
			};
			ClickParent();
			const HWND Sub = Input.LastPopupCreated;
			ClickParent();
			CHECK(Input.PopupCreations == 2 && Input.LastPopupCreated == Sub && IsWindow(Sub));
			PostMessageW(Bar, WM_LBUTTONDOWN, MK_LBUTTON, HeadingPoint);
			PostMessageW(Bar, WM_LBUTTONUP, 0, HeadingPoint);
			PostMessageW(Root, WM_CANCELMODE, 0, 0);
		};
		NativeSendMessage(Bar, WM_LBUTTONDOWN, MK_LBUTTON, HeadingPoint);
		Input.Check();
		CHECK(Input.Opened == 1 && Input.Destroyed == 1 && Input.PopupCreations == 2);
		CHECK(!PeekMessageW(&Message, Bar, WM_LBUTTONDOWN, WM_LBUTTONUP, PM_REMOVE));
		CHECK(PeekMessageW(&Message, Root, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE));
		CHECK(Executions == Before);
	}
	{
		TActionPopupInput Input(Root,
			[&]() -> TActionClients&
			{
				return Heading;
			});
		Input.CloseFromInspection = true;
		Input.Inspect = [&](TActionClients&)
		{
			auto& Parent = PopupBar(Input.PopupWindow);
			NativeSendMessage(Parent.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, ItemPoint(Parent, Submenu));
			NativeSendMessage(Parent.GetHandle(), WM_MOUSELEAVE, 0, 0);
			CHECK(Parent.GetHotItem() == &Submenu);
			auto& Child = PopupBar(Input.LastPopupCreated);
			CheckActionHover(Child, Command);
			const auto Point = ItemPoint(Child, Command);
			NativeSendMessage(Child.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, Point);
			NativeSendMessage(Child.GetHandle(), WM_LBUTTONUP, 0, Point);
			PostMessageW(Root, WM_CANCELMODE, 0, 0);
		};
		NativeSendMessage(Bar, WM_LBUTTONDOWN, MK_LBUTTON, HeadingPoint);
		Input.Check();
		CHECK(Input.PopupCreations == 2 && Executions == Before + 1);
		CHECK(PeekMessageW(&Message, Root, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE));
	}
}

void CheckActionMenuDeactivation(
	TForm& Form, TActionMainMenuBar& Menu, TActionClientItem& Heading, TPopupActionBar& Popup, const unsigned& Starts, const unsigned& Ends)
{
	const HWND Root = Form.GetHandle();
	auto Other = MakeComponent<TForm>(Form.GetConstructionContext());
	Other->Show(SW_SHOWNOACTIVATE);
	Form.Show(SW_SHOWNORMAL);
	SetActiveWindow(Root);
	CHECK(GetActiveWindow() == Root);

	CheckActionHover(Menu, Heading);
	const RECT R = Menu.GetItemRect(Heading);
	TPaintedMemoryDc Image(R.right, R.bottom);
	const auto Print = [&]
	{
		NativeSendMessage(Menu.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT);
	};
	const auto& Colors = *Menu.GetActionBar().Get()->GetManager()->GetColorMap().Get();
	const auto Environment = Detail::ReadNativeColorEnvironment();
	const auto ActiveInk = Detail::ProjectNativeColor(Colors.FontColor, TSystemColor::WindowText, Environment).Color;
	const auto InactiveInk = Detail::ProjectNativeColor(Colors.DisabledFontColor, TSystemColor::GrayText, Environment).Color;
	Print();
	// Sample the body of a letter. Menu mode also changes the mnemonic underline.
	POINT Letter{ -1, -1 };
	for (LONG Y = R.top; Y < R.bottom && Letter.x < 0; ++Y)
		for (LONG X = R.left; X < R.right; ++X)
			if (Image.Pixel(X, Y) == ActiveInk)
			{
				Letter = { X, Y };
				break;
			}
	if (Letter.x < 0)
		throw std::runtime_error("No heading text pixel for the active font color.");

	const unsigned Before = Ends;
	NativeSendMessage(Root, WM_KEYDOWN, VK_F10, 0);
	CHECK(Menu.GetHotItem() == &Heading);
	NativeSendMessage(Menu.GetHandle(), WM_MOUSELEAVE, 0, 0);
	CHECK(Menu.GetHotItem() == &Heading);
	SetActiveWindow(Other->GetHandle());
	CHECK(!Detail::TActionBandUI::IsMenuMode(Menu) && !Menu.GetHotItem() && Ends == Before + 1);
	Print();
	CHECK(Image.Pixel(Letter.x, Letter.y) == InactiveInk);
	SetActiveWindow(Root);
	Print();
	CHECK(Image.Pixel(Letter.x, Letter.y) == ActiveInk);

	{
		TActionPopupInput Input(Root,
			[&]() -> TActionClients&
			{
				return Heading;
			});
		Input.CloseFromInspection = true;
		Input.Inspect = [&](TActionClients&)
		{
			NativeSendMessage(Root, WM_KEYDOWN, VK_RIGHT, 0);
			SetActiveWindow(Other->GetHandle());
			// A broken loop can exit via this sentinel. A working loop leaves it in the queue.
			PostMessageW(Root, WM_CANCELMODE, 0, 0);
		};
		NativeSendMessage(Root, WM_SYSCHAR, L't', 0);
		Input.Check();
		MSG Sentinel{};
		CHECK(PeekMessageW(&Sentinel, Root, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE));
		CHECK(Input.PopupCreations == 2 && Input.Destroyed == 1 && !IsWindow(Input.LastPopupCreated));
		CHECK(!Detail::TActionBandUI::IsMenuMode(Menu) && !Menu.GetHotItem() && Ends == Before + 2 && Starts == Ends);
		BOOL Always = FALSE;
		CHECK(SystemParametersInfoW(SPI_GETKEYBOARDCUES, 0, &Always, 0));
		CHECK(Always || (SendMessageW(Menu.GetHandle(), WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL));
	}

	// With hidden windows, paint cannot wake GetMessage after it dispatches a sent deactivation.
	ShowWindow(Root, SW_HIDE);
	std::promise<void> Returned;
	auto Completion = Returned.get_future();
	std::jthread Sender;
	bool Rescued = false;
	{
		TActionPopupInput Input(Root,
			[&]() -> TActionClients&
			{
				return *Popup.GetActionBar().Get();
			});
		Input.CloseFromInspection = true;
		Input.Inspect = [&](TActionClients&)
		{
			CheckSystemMenuFont(GetWindow(Input.PopupWindow, GW_CHILD));
			Sender = std::jthread(
				[&]
				{
					SendMessageW(Root, WM_ACTIVATEAPP, FALSE, 0);
					if (Completion.wait_for(std::chrono::seconds(3)) != std::future_status::ready)
					{
						Rescued = true;
						PostMessageW(Root, WM_CANCELMODE, 0, 0);
					}
				});
			CHECK(MsgWaitForMultipleObjectsEx(0, nullptr, 3000, QS_SENDMESSAGE, MWMO_INPUTAVAILABLE) == WAIT_OBJECT_0);
		};
		CHECK(!Popup.Popup(Form, { 0, 0 }));
		Returned.set_value();
		if (Sender.joinable())
			Sender.join();
		Input.Check();
		CHECK(Input.Opened == 1 && Input.Destroyed == 1 && !Rescued);
		CHECK(Ends == Before + 3 && Starts == Ends);
	}
}

void ActionMenuModalFocus()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Navigation = Form.Create<TTreeView>();
	Navigation.Parent = &Form;
	Navigation.Align = TAlign::Left;
	Navigation.SetSelectedNode(TComponentRef<TTreeNode>(Navigation.AddNode({}, L"Date and time")));
	Navigation.AddNode({}, L"Ranges");
	auto& Pages = Form.Create<TPageControl>();
	Pages.Parent = &Form;
	Pages.Align = TAlign::Client;
	auto& Page = Pages.AddPage(L"Date and time");
	Page.Create<TDateTimePicker>().Parent = &Page;
	Page.Create<TMonthCalendar>().Parent = &Page;
	auto& Manager = Form.Create<TActionManager>();
	Form.SetActionList(TComponentRef<TActionList>(Manager));
	auto& About = Manager.Add();
	About.Caption = L"About";
	auto& Source = Manager.AddActionBar();
	auto& Help = Source.AddItem();
	Help.Caption = L"Help";
	Help.AddItem().Action = TComponentRef<TAction>(About);
	auto& Menu = Form.Create<TActionMainMenuBar>();
	Menu.Parent = &Form;
	Menu.ActionBar = TComponentRef<TActionBarItem>(Source);
	unsigned Returned = 0;
	About.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			auto& Dialog = Form.Create<TTaskDialog>();
			Dialog.Title = L"About";
			Dialog.GetOnShow().BindRuntime(Form,
				[&](TComponent&)
				{
					CHECK(PostMessageW(Dialog.GetHandle(), TDM_CLICK_BUTTON, IDOK, 0));
					const HWND Tree = Navigation.GetHandle();
					auto First = TreeView_GetRoot(Tree);
					auto Next = TreeView_GetSelection(Tree) == First ? TreeView_GetNextSibling(Tree, First) : First;
					CHECK(TreeView_SelectItem(Tree, Next) && TreeView_GetSelection(Tree) == Next);
				});
			CHECK(Dialog.Execute(Form) && Dialog.GetModalResult() == IDOK);
			Form.Erase(Dialog);
			++Returned;
		});
	Form.Show(SW_SHOWNORMAL);
	SetActiveWindow(Form.GetHandle());
	TAccessibilityEventClient Listener(Navigation.GetHandle());
	CHECK(Listener.Code == S_OK && UiaClientsAreListening());
	for (const auto Target : { Navigation.GetHandle(), Pages.GetHandle() })
	{
		SetFocus(Target);
		CHECK(GetFocus() == Target);
		TActionPopupInput Input(Form.GetHandle(),
			[&]() -> TActionClients&
			{
				return Help;
			});
		Input.Choose = L"About";
		const RECT R = Menu.GetItemRect(Help);
		if (Target == Navigation.GetHandle())
		{
			NativeSendMessage(Menu.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2));
		}
		else
		{
			auto Raw = NativeAccessibleRaw(Menu);
			Microsoft::WRL::ComPtr<IRawElementProviderFragment> Bar, Heading;
			Microsoft::WRL::ComPtr<IRawElementProviderSimple> Item;
			CHECK(
				SUCCEEDED(Raw.As(&Bar)) && Bar->Navigate(NavigateDirection_FirstChild, &Heading) == S_OK && Heading && SUCCEEDED(Heading.As(&Item)));
			auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Item.Get(), UIA_InvokePatternId);
			CHECK(Invoke->Invoke() == S_OK);
			DrainAccessibleSourceCommands();
		}
		Input.Check();
		CHECK(GetFocus() == Target && !Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
	CHECK(Returned == 2);
}

void CheckActionBarFace()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& App = Lease.App();
	auto& Manager = Form.Create<TActionManager>();
	auto& Map = Form.Create<TFlatLightColorMap>();
	Manager.ColorMap = TComponentRef<TActionBarColorMap>(Map);
	auto& Source = Manager.AddActionBar();
	auto& Heading = Source.AddItem();
	Heading.Caption = L"&File";
	Heading.AddItem().Caption = L"&Open";
	auto& Menu = Form.Create<TActionMainMenuBar>();
	Menu.Parent = &Form;
	Menu.ActionBar = TComponentRef<TActionBarItem>(Source);
	auto& Panel = Form.Create<TPanel>();
	Panel.Parent = &Form;
	Panel.ShowCaption = false;
	Form.Show(SW_SHOWNORMAL);
	SetActiveWindow(Form.GetHandle());
	const auto Surface = [](TWinControl& Control)
	{
		const auto Window = Control.GetHandle();
		RECT R{};
		GetClientRect(Window, &R);
		TPaintedMemoryDc Image(R.right, R.bottom);
		NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT | PRF_ERASEBKGND);
		return Image.Pixel(R.right - 6, R.bottom / 2);
	};
	const auto Before = App.GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		App.SetColorMode(Mode);
		App.ProcessMessages();
		CHECK(Surface(Panel) == SystemColor(COLOR_BTNFACE));
		CHECK(Surface(Menu) == Surface(Panel));
		const auto R = Menu.GetItemRect(Heading);
		const auto Window = Menu.GetHandle();
		NativeSendMessage(Window, WM_MOUSEMOVE, 0, MAKELPARAM(R.left + 2, R.top + 2));
		CHECK(Menu.GetHotItem() == &Heading);
		TPaintedMemoryDc Image(R.right, R.bottom);
		NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT);
		const auto Hot = Image.Pixel(R.left + 2, R.top + 2);
		CHECK(Hot != Surface(Panel));
		CHECK(Image.Pixel(R.left, R.top) == Hot && Image.Pixel(R.right - 1, R.bottom - 1) == Hot);
		NativeSendMessage(Window, WM_MOUSELEAVE, 0, 0);
	}
	Map.Color = TRgbColor{ 63, 117, 153 };
	CHECK(Surface(Menu) == RGB(63, 117, 153));
	App.SetColorMode(Before);
}

void ActionBands()
{
	CheckActionBarFace();
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "ActionForm";
	auto& Manager = Form.Create<TActionManager>();
	Manager.Name = "Commands";
	Form.SetActionList(TComponentRef<TActionList>(Manager));
	auto& Action = Manager.Add();
	Action.Name = "Run";
	Action.Caption = L"&Run";
	Action.Hint = L"Run|Run the selected task";
	auto& Colors = Form.Create<TTwilightColorMap>();
	Colors.Name = "Palette";
	Manager.ColorMap = TComponentRef<TActionBarColorMap>(Colors);
	auto& Source = Manager.AddActionBar();
	Source.Name = "MainBar";
	auto& Heading = Source.AddItem();
	Heading.Name = "Tools";
	Heading.Caption = L"&Tools";
	auto& Sub = Heading.AddItem();
	Sub.Name = "Tasks";
	Sub.Caption = L"&Tasks";
	auto& Leaf = Sub.AddItem();
	Leaf.Name = "RunTask";
	Leaf.Action = TComponentRef<TAction>(Action);
	auto& Quick = Source.AddItem();
	Quick.Name = "QuickRun";
	Quick.Action = TComponentRef<TAction>(Action);
	auto& Menu = Form.Create<TActionMainMenuBar>();
	Menu.Name = "MenuBar";
	Menu.Parent = &Form;
	Menu.ActionBar = TComponentRef<TActionBarItem>(Source);
	auto& Tools = Form.Create<TActionToolBar>();
	Tools.Name = "Toolbar";
	Tools.Parent = &Form;
	Tools.ActionBar = Menu.ActionBar;
	Tools.ShowHint = true;
	auto& Popup = Form.Create<TPopupActionBar>();
	Popup.Name = "ContextMenu";
	Popup.ActionBar = Menu.ActionBar;
	auto& Native = Form.Create<TMainMenu>();
	Native.Name = "NativeMenu";
	bool Conflict = false;
	try
	{
		Form.SetMainMenu(TComponentRef<TMainMenu>(Native));
	}
	catch (const std::invalid_argument&)
	{
		Conflict = true;
	}
	CHECK(Conflict && !Form.GetMainMenu());
	Form.Realize();
	CHECK(Menu.UseSystemFont);
	Form.SetFont(TExplicitFont{ L"Consolas", 13 * 64, 700 });
	CheckSystemMenuFont(Menu.GetHandle());
	const auto BeforeSettings = SendMessageW(Menu.GetHandle(), WM_GETFONT, 0, 0);
	NativeSendMessage(Form.GetHandle(), WM_SETTINGCHANGE, SPI_SETNONCLIENTMETRICS, 0);
	MSG Settings{};
	const UINT Completion = Detail::TFormTestAccess::DpiCompletionMessageId();
	CHECK(PeekMessageW(&Settings, Form.GetHandle(), Completion, Completion, PM_REMOVE));
	DispatchMessageW(&Settings);
	CHECK(SendMessageW(Menu.GetHandle(), WM_GETFONT, 0, 0) != BeforeSettings);
	CheckSystemMenuFont(Menu.GetHandle());
	Menu.UseSystemFont = false;
	CHECK(SendMessageW(Menu.GetHandle(), WM_GETFONT, 0, 0) == SendMessageW(Form.GetHandle(), WM_GETFONT, 0, 0));
	Menu.UseSystemFont = true;
	CheckSystemMenuFont(Menu.GetHandle());
	auto Raw = NativeAccessibleRaw(Menu);
	VARIANT Type{};
	CHECK(Raw->GetPropertyValue(UIA_ControlTypePropertyId, &Type) == S_OK && Type.lVal == UIA_MenuBarControlTypeId);
	VariantClear(&Type);
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment, FirstHeading;
	CHECK(SUCCEEDED(Raw.As(&Fragment)) && SUCCEEDED(Fragment->Navigate(NavigateDirection_FirstChild, &FirstHeading)) && FirstHeading);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> AccessibleHeading;
	CHECK(FirstHeading && SUCCEEDED(FirstHeading.As(&AccessibleHeading)) &&
		AccessibleHeading->GetPropertyValue(UIA_ControlTypePropertyId, &Type) == S_OK && Type.lVal == UIA_MenuItemControlTypeId);
	VariantClear(&Type);
	unsigned MenuStarts = 0, MenuEnds = 0;
	std::vector<std::wstring> MenuHints;
	Form.GetOnMenuStart().BindRuntime(Form,
		[&](TComponent&)
		{
			++MenuStarts;
		});
	Form.GetOnMenuComplete().BindRuntime(Form,
		[&](TComponent&)
		{
			++MenuEnds;
		});
	Lease.App().GetOnHint().BindRuntime(Form,
		[&](TComponent&)
		{
			MenuHints.emplace_back(Lease.App().Hint);
		});
	int Count = 0;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Count;
		});
	const HWND Window = Form.GetHandle();
	Action.SetShortcut(TShortcut{ 'R', true });
	CheckActionHover(Tools, Quick);
	NativeSendMessage(Tools.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
	NativeSendMessage(Tools.GetHandle(), WM_MOUSELEAVE, 0, 0);
	CHECK(Tools.GetHotItem() == &Heading);
	const auto RunRect = Tools.GetItemRect(Quick);
	NativeSendMessage(Tools.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(RunRect.left + 2, RunRect.top + 2));
	CHECK(Tools.GetHint() == L"Run (Ctrl+R)|Run the selected task");
	Lease.App().HintShortCuts = false;
	CHECK(Tools.GetHint() == L"Run|Run the selected task");
	Lease.App().HintShortCuts = true;
	NativeSendMessage(Tools.GetHandle(), WM_MOUSELEAVE, 0, 0);
	Action.SetShortcut(std::nullopt);
	NativeSendMessage(Window, WM_SYSKEYUP, VK_MENU, 0);
	CHECK(Menu.GetHotItem() == &Heading);
	NativeSendMessage(Window, WM_KEYDOWN, VK_RIGHT, 0);
	NativeSendMessage(Window, WM_KEYDOWN, VK_RETURN, 0);
	CHECK(Count == 1);
	NativeSendMessage(Window, WM_KEYDOWN, VK_F10, 0);
	NativeSendMessage(Window, WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(Menu.GetHotItem() == nullptr);
	PostMessageW(Window, WM_KEYDOWN, VK_RIGHT, 0);
	PostMessageW(Window, WM_KEYDOWN, VK_RETURN, 0);
	PostMessageW(Window, WM_CANCELMODE, 0, 0);
	NativeSendMessage(Window, WM_SYSCHAR, L't', 0);
	CHECK(Count == 2);
	MSG Cancel{};
	PeekMessageW(&Cancel, Window, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE);
	unsigned Openings = 0;
	std::vector<TPopupCloseReason> Closings;
	Popup.GetOnOpening().BindRuntime(Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Popup && Popup.GetPopupComponent().Get() == &Form && Popup.PopupPoint == TPixelPoint{});
			if (++Openings == 3)
				Popup.CancelOpening();
		});
	Popup.GetOnClose().BindRuntime(Form,
		[&](TComponent& Sender, TPopupCloseReason Reason)
		{
			CHECK(&Sender == &Popup && Popup.GetPopupComponent().Get() == &Form && Popup.PopupPoint == TPixelPoint{});
			CHECK(Count == (Closings.empty() ? 2 : 3));
			Closings.push_back(Reason);
		});
	// A popup opened from code has no hot item; Down selects the first item.
	for (auto Key : { VK_DOWN, VK_DOWN, VK_RETURN })
		PostMessageW(Window, WM_KEYDOWN, Key, 0);
	PostMessageW(Window, WM_CANCELMODE, 0, 0);
	MenuHints.clear();
	const auto BeforePopup = MenuStarts;
	CHECK(Popup.Popup(Form, { 0, 0 }) && Count == 3);
	CHECK(MenuStarts == BeforePopup + 1 && MenuEnds == MenuStarts);
	CHECK((MenuHints == std::vector<std::wstring>{ L"Run the selected task", L"" }));
	PeekMessageW(&Cancel, Window, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE);
	CHECK(!Popup.GetPopupComponent());
	PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(!Popup.Popup(Form, { 0, 0 }) && !Popup.GetPopupComponent());
	CHECK(!Popup.Popup(Form, { 0, 0 }) && !Popup.GetPopupComponent());
	CHECK((Openings == 3 && Count == 3 && Closings == std::vector{ TPopupCloseReason::Selection, TPopupCloseReason::Cancelled }));
	Popup.GetOnOpening().Clear();
	// A close handler can change the binding, but the new command was never selected.
	auto& Replacement = Manager.Add();
	Replacement.Caption = L"Replacement";
	bool Replaced = false;
	Replacement.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			Replaced = true;
		});
	Popup.GetOnClose().BindRuntime(Form,
		[&](TComponent&, TPopupCloseReason Reason)
		{
			CHECK(Reason == TPopupCloseReason::Selection);
			Quick.Action = TComponentRef<TAction>(Replacement);
		});
	for (auto Key : { VK_DOWN, VK_DOWN, VK_RETURN })
		PostMessageW(Window, WM_KEYDOWN, Key, 0);
	PostMessageW(Window, WM_CANCELMODE, 0, 0);
	CHECK(!Popup.Popup(Form, { 0, 0 }) && !Replaced && Quick.GetAction().Get() == &Replacement && Count == 3);
	PeekMessageW(&Cancel, Window, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE);
	Quick.Action = TComponentRef<TAction>(Action);
	Popup.GetOnClose().Clear();
	Manager.Erase(Replacement);
	const auto Schedule = Manager.PrioritySchedule;
	Manager.PrioritySchedule = TStringList(std::array<std::wstring_view, 1>{ L"0=0" });
	CHECK(!Manager.RecentlyUsed(Quick));
	const auto Uses = Quick.UsageCount;
	for (auto Key : { VK_DOWN, VK_RETURN, VK_DOWN, VK_RETURN })
		PostMessageW(Window, WM_KEYDOWN, Key, 0);
	PostMessageW(Window, WM_CANCELMODE, 0, 0);
	CHECK(Popup.Popup(Form, { 0, 0 }) && Quick.UsageCount == Uses + 1);
	PeekMessageW(&Cancel, Window, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE);
	Manager.PrioritySchedule = Schedule;
	Menu.SetFont(TExplicitFont{ L"Tahoma", 11 * 64, 700 });
	CHECK(!Menu.UseSystemFont && ActionBarFont(Menu.GetHandle()).lfWeight == 700);
	CheckActionMenuPointer(Form, Menu, Heading, Sub, Leaf, Count);
	CheckActionMenuDeactivation(Form, Menu, Heading, Popup, MenuStarts, MenuEnds);
	Action.Caption = L"Changed";
	Action.Enabled = false;
	CHECK(Leaf.EffectiveCaption() == L"Changed" && !Quick.CanExecute());
	Quick.ShowCaption = false;
	auto& External = Form.Create<TActionList>();
	External.Name = "External";
	auto& Other = Form.Create<TActionManager>();
	Other.Name = "ExternalManager";
	Other.ActionList = TComponentRef<TActionList>(External);
	auto& ExternalAction = External.Add();
	ExternalAction.Name = "Open";
	auto& ExternalBar = Other.AddActionBar();
	ExternalBar.Name = "ExternalBar";
	auto& ExternalClient = ExternalBar.AddItem();
	ExternalClient.Name = "ExternalClient";
	ExternalClient.Action = TComponentRef<TAction>(ExternalAction);
	auto& Images = Form.Create<TImageList>();
	Images.Name = "ClientImages";
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Ancillary)));
	Manager.Images = TComponentRef<TImageList>(Images);
	Leaf.ImageIndex = 1;
	const auto Assets = Images.GetImages();
	const TImageListEditRequest Reorder{ Manager.GetImages(),
		{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(),
			TImageCollection(std::array{ Assets.GetAsset(1), Assets.GetAsset(0) }), { 1, 0 } } };
	PrepareImageListEdit(std::span(&Reorder, 1)).Apply();
	CHECK(Leaf.ImageIndex == 0);
	Form.GetOnMenuStart().Clear();
	Form.GetOnMenuComplete().Clear();
	Lease.App().GetOnHint().Clear();
	Action.GetOnExecute().Clear();
	const auto Document = CaptureForm(Form).GetDocument();
	auto Conflicting = Document;
	auto& Nodes = Conflicting.GetData().Nodes;
	const auto NativeNode = std::ranges::find(Nodes, std::string("NativeMenu"), &TFormNode::Name);
	auto& Properties = std::ranges::find(Nodes, std::string("ActionForm"), &TFormNode::Name)->Properties;
	std::erase_if(Properties,
		[](const auto& Row)
		{
			return Row.Name == "MainMenu";
		});
	Properties.emplace_back("MainMenu", TDocumentReference(NativeNode->Id));
	bool Rejected = false;
	try
	{
		(void)LoadForm(Form.GetContext(), Conflicting);
	}
	catch (const std::exception& Error)
	{
		Rejected = std::string_view(Error.what()).find("MainMenu") != std::string_view::npos;
	}
	CHECK(Rejected);
	const auto Text = WriteForm(Document, GetBuiltinFormComponents()->GetCatalog());
	auto Loaded = LoadForm(Form.GetContext(), Text);
	auto& Restored = static_cast<TActionManager&>(*Loaded.GetRoot().FindComponent("Commands"));
	CHECK(Restored.GetActionBar(0).GetItem(0).GetItem(0).GetItem(0).EffectiveCaption() == L"Changed");
	CHECK(CaptureForm(Loaded).GetDocument() == Document);
	auto& LoadedBar = static_cast<TActionMainMenuBar&>(*Loaded.GetRoot().FindComponent("MenuBar"));
	CHECK(!LoadedBar.UseSystemFont && LoadedBar.GetFont() == Menu.GetFont());
	LoadedBar.UseSystemFont = true;
	const auto DefaultText = WriteForm(CaptureForm(Loaded).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	CHECK(DefaultText.find("UseSystemFont") == std::string::npos);
}

void CustomizeActions()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Host";
	auto& M = Form.Create<TActionManager>();
	M.Name = "Commands";
	auto& A = M.Add();
	A.Name = "Open";
	A.Caption = L"Open";
	A.Category = L"File";
	auto& Left = M.AddActionBar();
	Left.Name = "Primary";
	auto& Right = M.AddActionBar();
	Right.Name = "Secondary";
	auto MakeBar = [&](std::string_view Name, TActionBarItem& Model) -> TActionToolBar&
	{
		auto& B = Form.Create<TActionToolBar>();
		B.Name = Name;
		B.Parent = &Form;
		B.ActionBar = TComponentRef<TActionBarItem>(Model);
		return B;
	};
	auto& First = MakeBar("First", Left);
	auto& Second = MakeBar("Second", Right);
	auto& MenuRoot = M.AddActionBar();
	MenuRoot.Name = "Menu";
	auto& Heading = MenuRoot.AddItem();
	Heading.Name = "FileMenu";
	Heading.Caption = L"File";
	auto& Original = Heading.AddItem();
	Original.Name = "Original";
	Original.Action = TComponentRef<TAction>(A);
	auto& Menu = MakeBar("MenuView", MenuRoot);
	auto& Dialog = Form.Create<TCustomizeDlg>();
	Dialog.Name = "Customize";
	Dialog.ActionManager = TComponentRef<TActionManager>(M);
	const auto File = std::filesystem::temp_directory_path() / (L"DclActionBars-" + std::to_wstring(GetCurrentProcessId()) + L".json");

	struct TCleanup
	{
		std::filesystem::path File;

		~TCleanup()
		{
			std::error_code E;
			std::filesystem::remove(File, E);
		}
	} Cleanup{ File };

	M.FileName = File.native();
	Form.Realize();
	const auto Authored = CaptureForm(Form).GetDocument();
	int Shown = 0, Closed = 0;
	Dialog.GetOnShow().BindRuntime(Form,
		[&](TComponent&)
		{
			++Shown;
		});
	Dialog.GetOnClose().BindRuntime(Form,
		[&](TComponent&)
		{
			++Closed;
		});
	Dialog.Show();
	auto& W = *Dialog.GetWindow();
	CHECK(Shown == 1 && !IsWindowVisible(W.GetHandle()) && GetWindow(W.GetHandle(), GW_OWNER) == Form.GetHandle());
	auto& Pages = static_cast<TPageControl&>(*W.FindComponent("Pages"));
	Pages.SetActivePage(TComponentRef<TTabSheet>(Pages.GetPage(1)));
	auto& List = static_cast<TListBox&>(*W.FindComponent("Actions"));
	auto Drag = [&](TWinControl& From, TWinControl& To, POINT P)
	{
		MapWindowPoints(To.GetHandle(), From.GetHandle(), &P, 1);
		const auto End = MAKELPARAM(P.x, P.y);
		NativeSendMessage(From.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
		NativeSendMessage(From.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, End);
		NativeSendMessage(From.GetHandle(), WM_LBUTTONUP, 0, End);
	};
	Drag(List, First, { 4, 4 });
	CHECK(M.GetDisplayedBar(0).GetComponentCount() == 1 && Left.GetComponentCount() == 0);
	Drag(First, Second, { 4, 4 });
	CHECK(M.GetDisplayedBar(0).GetComponentCount() == 0 && M.GetDisplayedBar(1).GetComponentCount() == 1);
	// The item's context menu opens without a hot item; Down selects its first option.
	PostMessageW(Form.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
	PostMessageW(Form.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	PostMessageW(Form.GetHandle(), WM_CANCELMODE, 0, 0);
	NativeSendMessage(Second.GetHandle(), WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(4, 4));
	NativeSendMessage(Second.GetHandle(), WM_RBUTTONUP, 0, MAKELPARAM(4, 4));
	const auto Header = Menu.GetItemRect(M.GetDisplayedBar(2).GetItem(0));
	POINT Hover{ Header.left + 4, Header.top + 4 };
	POINT Inside{ Header.left + 4, Header.bottom + 6 };
	MapWindowPoints(Menu.GetHandle(), List.GetHandle(), &Hover, 1);
	MapWindowPoints(Menu.GetHandle(), List.GetHandle(), &Inside, 1);
	NativeSendMessage(List.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
	NativeSendMessage(List.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Hover.x, Hover.y));
	NativeSendMessage(List.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Inside.x, Inside.y));
	NativeSendMessage(List.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Inside.x, Inside.y));
	CHECK(M.GetDisplayedBar(2).GetItem(0).GetComponentCount() == 2 && Heading.GetComponentCount() == 1);
	auto& Customized = M.GetDisplayedBar(1).GetItem(0);
	A.GetOnExecute().BindRuntime(Form, [](TComponent&) {});
	CHECK(Customized.Execute() && Customized.UsageCount == 1);
	A.GetOnExecute().Clear();
	auto Loaded = LoadForm(Form.GetContext(), Authored);
	auto& Restored = static_cast<TActionManager&>(*Loaded.GetRoot().FindComponent("Commands"));
	auto& Item = Restored.GetDisplayedBar(1).GetItem(0);
	CHECK(Item.UsageCount == 1 && Item.LastSession == Customized.LastSession);
	CHECK(Item.ShowCaption && !Item.ShowGlyph && Item.Action.Get()->GetName() == "Open");
	CHECK(CaptureForm(Loaded).GetDocument() == Authored);
	Drag(Second, Form, { 30, 90 });
	CHECK(M.GetDisplayedBar(1).GetComponentCount() == 0);
	A.Name = "Renamed";
	Restored.SaveToFile(File);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			M.LoadFromFile(File);
		}));
	CHECK(M.GetDisplayedBar(1).GetComponentCount() == 0 && M.GetDisplayedBar(2).GetItem(0).GetComponentCount() == 2);
	A.Name = "Open";
	Restored.ResetActionBar(1);
	CHECK(Restored.GetDisplayedBar(1).GetComponentCount() == 0);
	NativeSendMessage(W.GetHandle(), WM_CLOSE, 0, 0);
	CHECK(Closed == 1 && !Dialog.GetWindow());
}
