struct TDpiTailObserver
{
	static constexpr UINT EndMessage = WM_APP + 0x7BD;
	UINT InputMessage = WM_KEYUP;
	unsigned Inputs = 0;
	std::array<WPARAM, 2> Order{};
	bool End = false;

	static LRESULT CALLBACK Message(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TDpiTailObserver*>(Data);
		if (M == S.InputMessage)
		{
			if (S.Inputs < S.Order.size())
				S.Order[S.Inputs] = W;
			++S.Inputs;
		}
		if (M == EndMessage)
		{
			S.End = true;
			return 0;
		}
		if (M == WM_NCDESTROY)
			CHECK(RemoveWindowSubclass(H, Message, Id));
		return DefSubclassProc(H, M, W, L);
	}

	void Install(HWND H)
	{
		CHECK(SetWindowSubclass(H, Message, 0x7BD, reinterpret_cast<DWORD_PTR>(this)));
	}

	void Queue(HWND H)
	{
		CHECK(PostMessageW(H, InputMessage, InputMessage == BM_CLICK ? 0 : VK_RIGHT, 0));
		CHECK(PostMessageW(H, InputMessage, InputMessage == BM_CLICK ? 0 : VK_LEFT, 0));
	}

	void Finish(TForm& Form, HWND H)
	{
		CHECK(PostMessageW(H, EndMessage, 0, 0));
		Detail::TFormTestAccess::WithPump(
			Form,
			+[](TForm& Root, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& S = *static_cast<TDpiTailObserver*>(Data);
				int Quit = 0;
				while (!S.End)
					CHECK(Detail::TFormTestAccess::PumpStep(Root, Pump, Quit));
			},
			this);
	}
};

void DpiControlEvents()
{
	TNativeFixtureLease<TDpiFixtureTag> F;
	auto& Form = *F.Host();
	const auto OriginalWidth = Form.GetMinWidth(), OriginalHeight = Form.GetMinHeight();
	Form.SetMinWidth(300);
	Form.SetMinHeight(190);
	auto& Panel = Form.Create<TPanel>();
	Panel.Parent = &Form;
	Panel.Align = TAlign::Client;
	auto& Child = Form.Create<TButton>();
	Child.Parent = &Panel;
	Child.Align = TAlign::Top;
	auto& Graphic = Form.Create<TPaintBox>();
	Graphic.Parent = &Panel;
	Graphic.Align = TAlign::Client;
	RealizeHost(Form, TDesktopPolicy::Hidden);
	const auto W = Form.GetHandle();
	const auto Dpi = *Form.GetWindowDpi();
	const auto Old = TDpi(Dpi.Value == 144 ? 96 : 144);
	const auto Width = [&]
	{
		RECT R{};
		CHECK(GetWindowRect(Child.GetHandle(), &R));
		return R.right - R.left;
	};
	const auto Expected = Width();
	const auto Original = MulDiv(Expected, Old.Value, Dpi.Value);
	CHECK(SetWindowPos(Child.GetHandle(), nullptr, 0, 0, Original, Child.GetNativeBounds()->Height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
	std::vector<TComponent*> After;
	unsigned Before = 0;
	Form.GetOnBeforeDpiChange().BindRuntime(Form,
		[&](TComponent& Sender, TDpi From, TDpi To)
		{
			CHECK(&Sender == &Form && From == Old && To == Dpi && Width() == Original && After.empty());
			++Before;
		});
	for (TControl* C : std::array<TControl*, 4>{ &Form, &Panel, &Child, &Graphic })
		C->GetOnDpiChanged().BindRuntime(Form,
			[&](TComponent& Sender, TDpi From, TDpi To)
			{
				CHECK(Before == 1 && From == Old && To == Dpi && Width() == Expected);
				After.push_back(&Sender);
				if (&Sender == &Child)
					Child.SetFont(TExplicitFont{ L"Segoe UI", 768, 400, false, false, false });
			});
	// The actual HWND DPI is the destination. Supply the previous monitor's
	// scale without changing the desktop or bypassing the native message path.
	Detail::TFormTestAccess::SetPreviousDpi(Form, Old);
	TDpiTailObserver End;
	End.Install(W);
	RECT Suggested{};
	CHECK(GetWindowRect(W, &Suggested));
	NativeSendMessage(W, WM_DPICHANGED, MAKELONG(Dpi.Value, Dpi.Value), reinterpret_cast<LPARAM>(&Suggested));
	End.Finish(Form, W);
	CHECK(Before == 1 && After.size() == 4 && After[2] == &Panel && After[3] == &Form);
	MINMAXINFO Tracking{};
	NativeSendMessage(W, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&Tracking));
	CHECK(Tracking.ptMinTrackSize.x == MulDiv(300, Dpi.Value, 96) && Tracking.ptMinTrackSize.y == MulDiv(190, Dpi.Value, 96));
	CHECK(std::ranges::count(After, &Child) == 1 && std::ranges::count(After, &Graphic) == 1);
	End.End = false;
	NativeSendMessage(W, WM_DPICHANGED, MAKELONG(Dpi.Value, Dpi.Value), reinterpret_cast<LPARAM>(&Suggested));
	End.Finish(Form, W);
	CHECK(Before == 1 && After.size() == 4);
	Form.SetMinWidth(OriginalWidth);
	Form.SetMinHeight(OriginalHeight);
}

void PendingPresentationFocus()
{
	using Access = Detail::TFormTestAccess;
	const auto Result = OnPrivateDesktop(
		[]
		{
			TUiContext Ui;
			TApplication App(Ui);
			const auto Original = App.GetColorMode();
			App.SetColorMode(TColorMode::Light);
			std::string Trace;
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& First = Form->Create<TTextEdit>();
			auto& Second = Form->Create<TTextEdit>();
			First.Parent = Form.get();
			Second.Parent = Form.get();
			Form->Show(SW_SHOWNORMAL);
			SetActiveWindow(Form->GetHandle());
			First.GetOnExit().BindRuntime(*Form,
				[&](TComponent&)
				{
					Trace += 'X';
				});
			Second.GetOnEnter().BindRuntime(*Form,
				[&](TComponent&)
				{
					Trace += 'E';
				});
			for (bool Property : { false, true })
			{
				const auto Exercise = [&](const auto& Change)
				{
					SetFocus(First.GetHandle());
					App.ProcessMessages();
					CHECK(Form->GetActiveControl().Get() == &First);
					Trace.clear();
					Change();
					CHECK(Access::PresentationSession(*Form).Roots.front().Pending);
					if (Property)
						Form->ActiveControl = TComponentRef<TWinControl>(Second);
					else
						SetFocus(Second.GetHandle());
					const auto CheckFocus = [&]
					{
						CHECK(GetFocus() == Second.GetHandle());
						CHECK(Form->GetActiveControl().Get() == &Second);
						CHECK(Trace == "XE");
					};
					CheckFocus();
					CHECK(Access::PresentationSession(*Form).Roots.front().Pending);
					App.ProcessMessages();
					CHECK(!Access::PresentationSession(*Form).Roots.front().Pending);
					CheckFocus();
				};
				Exercise(
					[&]
					{
						App.SetColorMode(Property ? TColorMode::Light : TColorMode::Dark);
					});
				Exercise(
					[&]
					{
						SendMessageW(Form->GetHandle(), WM_THEMECHANGED, 0, 0);
					});
				Exercise(
					[&]
					{
						Access::QueueProjectionAtCurrentDpi(*Form);
					});
			}

			// A page can open before the new colors and its first viewport layout arrive.
			SetFocus(First.GetHandle());
			App.SetColorMode(TColorMode::Dark);
			auto& Box = Form->Create<TScrollBox>();
			Box.SetGeometry(TChildGeometry{ { 0, 30 }, 180, 80 });
			auto& Entry = Box.Create<TTextEdit>();
			Entry.SetGeometry(TChildGeometry{ { 5, 400 }, 120, 23 });
			Entry.Parent = &Box;
			Box.Parent = Form.get();
			Box.Realize();
			Trace.clear();
			Entry.GetOnEnter().BindRuntime(*Form,
				[&](TComponent&)
				{
					Trace += 'E';
				});
			SetFocus(Entry.GetHandle());
			CHECK(!App.GetLastException());
			CHECK(GetFocus() == Entry.GetHandle() && Trace == "XE");
			CHECK(Box.GetScrollOffset().Y == 0);
			App.ProcessMessages();
			CHECK(!App.GetLastException());
			CHECK(GetFocus() == Entry.GetHandle() && Trace == "XE");
			CHECK(Box.GetScrollOffset().Y > 0);
			RECT Client{}, Bounds{};
			CHECK(GetClientRect(Box.GetHandle(), &Client));
			CHECK(GetWindowRect(Entry.GetHandle(), &Bounds));
			MapWindowPoints(nullptr, Box.GetHandle(), reinterpret_cast<POINT*>(&Bounds), 2);
			CHECK(Bounds.top >= 0 && Bounds.bottom <= Client.bottom);
			App.SetColorMode(Original);
			return 0;
		});
	CHECK(Result == 0);
}

void DpiInterruptedNotifications()
{
	using F = TPresentationChangeFlags;
	using Access = Detail::TFormTestAccess;
	enum class TCase
	{
		Alone,
		Held,
		Settings,
		Outdated,
		Repeated,
		Followed,
		Minimized,
		Maximized
	};

	const auto Exercise = [](TCase Case)
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Host = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& Form = *Host;
		Form.SetGeometry(TFormGeometry{ { 64, 64 }, { 380, 240 } });
		auto& Button = Form.Create<TDpiButton>();
		Button.Parent = &Form;
		Button.SetGeometry(TChildGeometry{ { 17, 23 }, 101, 31 });
		RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
		const auto W = Form.GetHandle();
		const auto Drain = [&]
		{
			MSG M{};
			const auto Id = Access::DpiCompletionMessageId();
			while (PeekMessageW(&M, W, Id, Id, PM_REMOVE))
				DispatchMessageW(&M);
		};
		Drain();
		const auto Original = Form.GetNativeBounds();
		const auto Child = Button.GetNativeBounds();
		const auto Actual = *Form.GetWindowDpi();
		const auto Old = TDpi(Actual.Value == 144 ? 96 : 144);
		const bool Settings = Case == TCase::Settings || Case == TCase::Outdated;
		const bool Restoring = Case == TCase::Minimized || Case == TCase::Maximized;
		const bool Changed = Restoring || Case == TCase::Outdated || Case == TCase::Followed || Case == TCase::Repeated;
		if (Restoring)
			ShowWindow(W, Case == TCase::Minimized ? SW_MINIMIZE : SW_MAXIMIZE);
		Drain();
		const auto Bounds = Form.GetNativeBounds();
		unsigned Before = 0, After = 0, Presentations = 0, Clicks = 0;
		const auto CheckDelivery = [&]
		{
			CHECK(Form.GetHandle() == W && IsWindow(W) && Form.IsApplicationReady());
			CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
			const auto Session = Access::PresentationSession(Form);
			CHECK(!Session.LayoutHolds && Session.Roots.size() == 1 && !Session.Roots.front().Pending && !Session.Roots.front().HeldNodes);
			CHECK(Before == unsigned(Changed) && After == Before);
		};
		Form.GetOnBeforeDpiChange().BindRuntime(Form,
			[&](TComponent&, TDpi From, TDpi To)
			{
				CHECK(From == Old && To == Actual);
				++Before;
				if (Case == TCase::Repeated)
					Access::SetPendingDpi(Form, Old);
			});
		Form.GetOnDpiChanged().BindRuntime(Form,
			[&](TComponent&, TDpi From, TDpi To)
			{
				CHECK(From == Old && To == Actual && Before == 1);
				++After;
			});
		Button.OnPresentation = [&](const TPresentationChange& Change)
		{
			++Presentations;
			CHECK(Change.Dpi == Actual);
			const auto Flags = F::Colors | F::Theme | F::Font;
			if (Settings)
				CHECK((Change.Flags & Flags) == Flags);
			if (Changed)
				CHECK((Change.Flags & F::Dpi) == F::Dpi);
			if (Case == TCase::Settings)
				CHECK(Change.Flags == Flags);
		};
		Button.GetOnClick().BindRuntime(Form,
			[&](TComponent&)
			{
				++Clicks;
			});
		if (Changed)
			Access::SetPreviousDpi(Form, Old);
		if (Case == TCase::Held)
			SendMessageW(Button.GetHandle(), WM_DPICHANGED_BEFOREPARENT, 0, 0);
		if (Settings)
			SendMessageW(W, WM_THEMECHANGED, 0, 0);
		if (Case == TCase::Outdated)
		{
			Access::SetPendingDpi(Form, Old);
			// A temporary native size while the held logical geometry is unchanged.
			CHECK(SetWindowPos(W, nullptr, 0, 0, 220, 170, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
		}
		if (Changed && !Restoring)
			CHECK(SetWindowPos(Button.GetHandle(), nullptr, 0, 0, 63, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
		RECT Suggested{ 110, 119, 330, 286 };
		if (Case != TCase::Outdated)
			for (int I = 0; I < (Case == TCase::Repeated ? 3 : 1); ++I)
				SendMessageW(W, WM_DPICHANGED, MAKELONG(Old.Value, Old.Value), reinterpret_cast<LPARAM>(&Suggested));
		if (Case == TCase::Held)
			SendMessageW(Button.GetHandle(), WM_DPICHANGED_AFTERPARENT, 0, 0);
		Drain();
		if (auto Failure = App.GetLastException())
			std::rethrow_exception(Failure);
		CheckDelivery();
		CHECK(Presentations == unsigned(Case != TCase::Alone));
		CHECK(Form.GetNativeBounds() == Bounds);
		if (Restoring)
		{
			CHECK(Case == TCase::Minimized ? IsIconic(W) : IsZoomed(W));
			ShowWindow(W, SW_RESTORE);
			CHECK(Form.GetNativeBounds() == Original);
		}
		CHECK(Button.GetNativeBounds() == Child);
		if (Case == TCase::Followed)
		{
			RECT Valid{};
			CHECK(GetWindowRect(W, &Valid));
			OffsetRect(&Valid, 5, 7);
			SendMessageW(W, WM_DPICHANGED, MAKELONG(Actual.Value, Actual.Value), reinterpret_cast<LPARAM>(&Valid));
			Drain();
			CheckDelivery();
			CHECK(Form.GetNativeBounds()->Left == Valid.left && Form.GetNativeBounds()->Top == Valid.top);
			CHECK(Presentations == 2);
		}
		SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
		CHECK(Clicks == 1);
	};
	const auto Result = OnPrivateDesktop(
		[&]
		{
			for (auto Case :
				{ TCase::Alone, TCase::Held, TCase::Settings, TCase::Outdated, TCase::Repeated, TCase::Followed, TCase::Minimized, TCase::Maximized })
			{
				Exercise(Case);
			}
			return 0;
		});
	CHECK(Result == 0);
}

void DpiMenuStatusGridProjection()
{
	TNativeFixtureLease<TDpiFixtureTag> F;
	auto& Form = *F.Host();
	auto& Actions = Form.Create<TActionList>();
	auto& Action = Actions.Add();
	Action.SetCaption(L"Command");
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Menu = Form.Create<TMainMenu>();
	auto& Item = Menu.AddItem(TMenuItemKind::Command);
	Item.SetAction(TComponentRef<TAction>(Action));
	Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	Bar.SetShowCaptions(true);
	Bar.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Metrics");
	auto& Status = Form.Create<TStatusBar>();
	Status.Parent = &Form;
	Status.SetPanels(std::array{ TStatusBarPanel{ L"Status", -1 } });
	auto& Pages = Form.Create<TPageControl>();
	Pages.Parent = &Form;
	Pages.SetGeometry(TChildGeometry{ { 0, 60 }, 300, 180 });
	auto& Active = Pages.AddPage(L"Active");
	Pages.SetActivePage(TComponentRef<TTabSheet>(Active));
	auto& Input = Form.Create<TDpiInputProbe>();
	Input.Parent = &Active;
	auto& Grid = Form.Create<TPropertyGrid>();
	Grid.Parent = &Form;
	Grid.SetGeometry(TChildGeometry{ { 310, 60 }, 300, 180 });
	Grid.SetPropertySort(TPropertySort::Unsorted);
	TPropertyGridRow Row;
	Row.Key = "value";
	Row.Name = L"Value";
	Row.Value = L"same";
	Row.Editor = TPropertyEditorKind::Text;
	Grid.SetRows(std::array{ Row });
	RealizeHost(Form, TDesktopPolicy::Hidden);
	CHECK(Grid.SelectRow("value") && Grid.BeginEdit());
	auto* Editor = dynamic_cast<TTextEdit*>(Grid.GetEditControl());
	CHECK(Editor);
	const auto EditorWindow = Editor->GetHandle();
	const auto BeforeText = std::wstring(Editor->GetText());
	const auto MenuId = Item.GetNativeCommandId();
	CHECK(MenuId);
	const auto MenuRoot = Menu.GetHandle();
	const auto MenuWindow = Form.GetHandle();
	const auto MenuEpoch = Detail::TCommandTestAccess::ObservePending(Form).Epoch;
	const auto Geometry = Form.GetGeometry();
	const auto InputGeneration = Detail::TFormTestAccess::NativeInputGeneration(Input);
	const auto Cancels = Input.Cancels;
	const auto StatusGeneration = Detail::TFormTestAccess::NativeInputGeneration(Status);
	const auto GridGeneration = Detail::TFormTestAccess::NativeInputGeneration(Grid);
	unsigned Executions = 0, Presentations = 0, Selections = 0;
	Input.OnPresentation = [&]
	{
		++Presentations;
	};
	Input.OnInput = [&]
	{
		CHECK(Presentations == 1);
	};
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Executions;
			CHECK(Presentations == 1);
		});
	Grid.GetOnSelectionChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Selections;
		});
	const auto Generation = Detail::TFormTestAccess::PresentationGeneration(Form);
	NativeSendMessage(Form.GetHandle(), WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
	CHECK(Detail::TFormTestAccess::PresentationGeneration(Form) == Generation);
	TDpiTailObserver End;
	End.Install(Input.GetHandle());
	CHECK(PostMessageW(Form.GetHandle(), WM_COMMAND, MenuId, 0));
	CHECK(PostMessageW(Input.GetHandle(), WM_CHAR, 'p', 0));
	CHECK(PostMessageW(EditorWindow, WM_CHAR, 'x', 0));
	NativeSendMessage(Form.GetHandle(), WM_FONTCHANGE, 0, 0);
	End.Finish(Form, Input.GetHandle());
	std::printf(
		"DPI_DISTINCT_PROJECTIONS menu_calls=%u presentations=%u page_characters=%u cancellations=%u grid_pending=%d editor_same=%d selection_callbacks=%u\n",
		Executions, Presentations, Input.Characters, Input.Cancels - Cancels, Grid.HasPendingEdit(), Grid.GetEditControl() == Editor, Selections);
	std::printf("DPI_MENU_DISPLAY_BOUNDARY id=%u/%u root=%p/%p hwnd=%p/%p epoch=%llu/%llu executions=%u\n", MenuId, Item.GetNativeCommandId(),
		MenuRoot, Menu.GetHandle(), MenuWindow, Form.GetHandle(), MenuEpoch, Detail::TCommandTestAccess::ObservePending(Form).Epoch, Executions);
	CHECK(
		MenuId == Item.GetNativeCommandId() && MenuWindow == Form.GetHandle() && MenuEpoch == Detail::TCommandTestAccess::ObservePending(Form).Epoch);
	CHECK(Executions == 1 && Presentations == 1 && Input.Characters == 1 && Input.Cancels == Cancels);
	CHECK(Detail::TFormTestAccess::NativeInputGeneration(Input) == InputGeneration &&
		Detail::TFormTestAccess::NativeInputGeneration(Status) == StatusGeneration &&
		Detail::TFormTestAccess::NativeInputGeneration(Grid) == GridGeneration);
	const auto Draft = Editor->GetEditText();
	std::printf("DPI_DISTINCT_IDENTITIES menu_id=%u/%u editor_hwnd=%p/%p authored_unchanged=%d draft_changed=%d draft_length=%zu\n", MenuId,
		Item.GetNativeCommandId(), EditorWindow, Editor->GetHandle(), Editor->GetText() == BeforeText, Draft != BeforeText, Draft.size());
	CHECK(Item.GetNativeCommandId() == MenuId);
	CHECK(Grid.HasPendingEdit() && Grid.GetEditControl() == Editor);
	CHECK(Editor->GetHandle() == EditorWindow);
	CHECK(Editor->GetText() == BeforeText);
	CHECK(Draft != BeforeText);
	CHECK(!Selections);
	CHECK(Form.GetGeometry() == Geometry && Status.GetPanels().GetCount() == 1 && Pages.GetActivePage().Get() == &Active);
#ifdef DCL_RUNTIME_INSTRUMENTED
	const auto CurrentDpi = *Status.GetWindowDpi();
	CHECK(Detail::TBarTestAccess::InstallStaleStatus(Status, TDpi(CurrentDpi.Value == 144 ? 96 : 144)) == CurrentDpi);
#endif
	Input.OnInput = {};
	Input.OnPresentation = {};
	Grid.GetOnSelectionChange().Clear();
	Grid.CancelEdit();
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts("DPI_DISTINCT_PROJECTIONS menu_identity=1 status_identity=1 grid_editor_identity=1 page_input=1 quiet_projection=1");
}

struct TDpiFontReentry
{
	TToolBar* Bar = nullptr;
	bool Authored = false, Done = false;
	std::uint64_t Before = 0, After = 0;
	HFONT Font = nullptr;
	std::exception_ptr Error;
	inline static TDpiFontReentry* Current = nullptr;

	static void Observe(const Detail::TToolbarFontObservation& V) noexcept
	{
		auto* S = Current;
		if (!S || S->Done || V.Window != S->Bar->GetHandle())
			return;
		S->Done = true;
		S->Font = V.Requested;
		try
		{
			S->Before = Detail::TFormTestAccess::NativeInputGeneration(*S->Bar);
			if (S->Authored)
				S->Bar->SetFont(TExplicitFont{ L"Segoe UI", 960, 500, false, false, false });
			else
				NativeSendMessage(V.Window, WM_SETFONT, reinterpret_cast<WPARAM>(V.Requested), TRUE);
			S->After = Detail::TFormTestAccess::NativeInputGeneration(*S->Bar);
		}
		catch (...)
		{
			S->Error = std::current_exception();
		}
	}
};

struct TDpiToolbarSourceMutation
{
	TAction* Action = nullptr;
	HWND Bar = nullptr;
	bool Done = false;
	Detail::TToolbarNativeStateObservation Before, After;
	std::exception_ptr Error;

	static LRESULT CALLBACK Message(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TDpiToolbarSourceMutation*>(Data);
		if (M == BCM_SETIMAGELIST && !S.Done)
		{
			S.Done = true;
			try
			{
				S.Before = Detail::TBarTestAccess::NativeState(S.Bar);
				S.Action->SetCaption(L"Changed source");
				S.After = Detail::TBarTestAccess::NativeState(S.Bar);
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
		if (M == WM_NCDESTROY)
			CHECK(RemoveWindowSubclass(H, Message, Id));
		return DefSubclassProc(H, M, W, L);
	}
};

struct TDpiSourceObserver
{
	HWND Window = nullptr;
	UINT Watched = 0;
	unsigned Calls = 0;
	bool Done = false;
	bool Changing = false;
	unsigned Changes = 0, ChangeLimit = 1;
	bool NonzeroImageOnly = false;
	bool RecordImageInstalls = false;
	std::array<int, 16> InstalledWidths{};
	unsigned Installs = 0;
	std::function<void()> Change;
	std::exception_ptr Error;
	HFONT OuterFont = nullptr, InnerFont = nullptr, ReturnedFont = nullptr;

	static HFONT NativeFont(HWND H)
	{
		const auto Procedure = reinterpret_cast<WNDPROC>(GetClassLongPtrW(H, GCLP_WNDPROC));
		return reinterpret_cast<HFONT>(CallWindowProcW(Procedure, H, WM_GETFONT, 0, 0));
	}

	static LRESULT CALLBACK Message(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TDpiSourceObserver*>(Data);
		const bool Outer = M == S.Watched && S.Change && !S.Changing && S.Changes < S.ChangeLimit && (!S.NonzeroImageOnly || L != 0);
		if (M == S.Watched)
			++S.Calls;
		if (Outer)
		{
			S.Done = true;
			++S.Changes;
			S.Changing = true;
			try
			{
				S.Change();
				if (M == WM_SETFONT)
				{
					S.OuterFont = reinterpret_cast<HFONT>(W);
					S.InnerFont = NativeFont(H);
				}
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
			S.Changing = false;
		}
		if (M == WM_NCDESTROY)
		{
			CHECK(RemoveWindowSubclass(H, Message, Id));
			S.Window = nullptr;
		}
		const auto Result = DefSubclassProc(H, M, W, L);
		if (S.RecordImageInstalls && M == S.Watched && IsWindow(H) && (M == BCM_SETIMAGELIST || (M == TB_SETIMAGELIST && L != 0)))
		{
			const auto Procedure = reinterpret_cast<WNDPROC>(GetClassLongPtrW(H, GCLP_WNDPROC));
			HIMAGELIST Image = nullptr;
			if (M == BCM_SETIMAGELIST)
			{
				BUTTON_IMAGELIST Value{};
				CHECK(CallWindowProcW(Procedure, H, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Value)));
				Image = Value.himl;
			}
			else
				Image = reinterpret_cast<HIMAGELIST>(CallWindowProcW(Procedure, H, TB_GETIMAGELIST, 0, 0));
			int Width = 0, Height = 0;
			CHECK(ImageList_GetIconSize(Image, &Width, &Height));
			CHECK(S.Installs < S.InstalledWidths.size());
			if (S.Installs < S.InstalledWidths.size())
				S.InstalledWidths[S.Installs++] = Width;
		}
		if (Outer && M == WM_SETFONT && IsWindow(H))
			S.ReturnedFont = NativeFont(H);
		return Result;
	}

	void Install(HWND H, UINT M)
	{
		Window = H;
		Watched = M;
		CHECK(SetWindowSubclass(H, Message, 0x7C0, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TDpiSourceObserver()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Message, 0x7C0));
	}
};

struct TDpiBorrowedImageObserver
{
	HWND Tree, List, Button, Bar;
	unsigned DestroyedWhileBorrowed = 0;
	inline static TDpiBorrowedImageObserver* Current = nullptr;

	static void Destroy(HIMAGELIST H)
	{
		auto& S = *Current;
		if (IsWindow(S.Tree) && reinterpret_cast<HIMAGELIST>(::SendMessageW(S.Tree, TVM_GETIMAGELIST, TVSIL_NORMAL, 0)) == H)
			++S.DestroyedWhileBorrowed;
		if (IsWindow(S.List) && reinterpret_cast<HIMAGELIST>(::SendMessageW(S.List, LVM_GETIMAGELIST, LVSIL_SMALL, 0)) == H)
			++S.DestroyedWhileBorrowed;
		if (IsWindow(S.Bar) && reinterpret_cast<HIMAGELIST>(::SendMessageW(S.Bar, TB_GETIMAGELIST, 0, 0)) == H)
			++S.DestroyedWhileBorrowed;
		if (IsWindow(S.Button))
		{
			BUTTON_IMAGELIST Value{};
			if (::SendMessageW(S.Button, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Value)) && Value.himl == H)
				++S.DestroyedWhileBorrowed;
		}
	}

	TDpiBorrowedImageObserver(HWND T, HWND L, HWND B = nullptr, HWND Toolbar = nullptr)
		: Tree(T)
		, List(L)
		, Button(B)
		, Bar(Toolbar)
	{
		Current = this;
		Detail::TBarTestAccess::BeforeImageDestroy(Destroy);
	}

	~TDpiBorrowedImageObserver()
	{
		Detail::TBarTestAccess::BeforeImageDestroy(nullptr);
		Current = nullptr;
	}
};

void DpiAuthoredSupersession()
{
	for (unsigned Kind = 0; Kind < 7; ++Kind)
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->Visible = false;
		auto& Images = Root->Create<TImageList>();
		Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
		auto& Actions = Root->Create<TActionList>();
		Actions.SetImages(TComponentRef<TImageList>(Images));
		auto& Action = Actions.Add();
		Action.SetCaption(L"Image");
		Action.SetImageIndex(0);
		Root->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Button = Root->Create<TButton>();
		Button.Parent = Root.get();
		Button.SetAction(TComponentRef<TAction>(Action));
		auto& Bar = Root->Create<TToolBar>();
		Bar.Parent = Root.get();
		Bar.SetImages(TComponentRef<TImageList>(Images));
		Bar.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Action));
		auto& Tree = Root->Create<TTreeView>();
		Tree.Parent = Root.get();
		Tree.SetImages(TComponentRef<TImageList>(Images));
		auto& Node = Tree.AddNode({}, L"Before");
		auto& List = Root->Create<TListView>();
		List.Parent = Root.get();
		List.SetSmallImages(TComponentRef<TImageList>(Images));
		auto& Edited = Root->Create<TButton>();
		Edited.Parent = Root.get();
		auto& Sibling = Root->Create<TButton>();
		Sibling.Parent = Root.get();
		Root->Realize();
		const auto RootWindow = Root->GetHandle(), ButtonWindow = Button.GetHandle();
		const auto TreeWindow = Tree.GetHandle(), ListWindow = List.GetHandle();
		TDpiBorrowedImageObserver Borrowed(TreeWindow, ListWindow);
		unsigned DeferredFailures = 0;
		App.GetOnDeferredFailure().BindRuntime(*Root,
			[&](std::exception_ptr, TDeferredFailureSource)
			{
				++DeferredFailures;
			});
		TDpiSourceObserver Observer, EditedFonts, SiblingFonts;
		EditedFonts.Install(Edited.GetHandle(), WM_SETFONT);
		SiblingFonts.Install(Sibling.GetHandle(), WM_SETFONT);
		Observer.Change = [&]
		{
			if (Kind == 0)
				Root->SetFont(TExplicitFont{ L"Segoe UI", 960, 500, false, false, false });
			if (Kind == 1)
				Edited.SetFont(TExplicitFont{ L"Segoe UI", 960, 500, false, false, false });
			if (Kind == 2 || Kind == 5 || Kind == 6)
				Images.SetDisplaySize({ 32, 32 });
			if (Kind == 3)
				Node.SetText(L"Changed");
			if (Kind == 4)
				List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Changed", 111 } }));
		};
		Observer.Install(Kind == 5 ? TreeWindow
				: Kind == 6        ? ListWindow
								   : ButtonWindow,
			Kind < 2        ? WM_SETFONT
				: Kind == 5 ? TVM_SETIMAGELIST
				: Kind == 6 ? LVM_SETIMAGELIST
							: BCM_SETIMAGELIST);
		Detail::TImageTestAccess::ForgetCachedViews(Images);
		Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(*Root);
		NativeSendMessage(ButtonWindow, BM_CLICK, 0, 0);
		if (Observer.Error)
			try
			{
				std::rethrow_exception(Observer.Error);
			}
			catch (const std::exception& E)
			{
				std::printf("DPI_SOURCE_EDIT_EXCEPTION kind=%u what=[%s]\n", Kind, E.what());
			}
		std::printf(
			"DPI_AUTHORED_SUPERSESSION kind=%u changed=%d root_same=%d button_same=%d tree_same=%d list_same=%d deferred=%u source_error=%d edited_font_sends=%u sibling_font_sends=%u outer_font=%p inner_font=%p returned_font=%p overwritten=%d\n",
			Kind, Observer.Done, Root->GetHandle() == RootWindow, Button.GetHandle() == ButtonWindow, Tree.GetHandle() == TreeWindow,
			List.GetHandle() == ListWindow, DeferredFailures, static_cast<bool>(Observer.Error), EditedFonts.Calls, SiblingFonts.Calls,
			Observer.OuterFont, Observer.InnerFont, Observer.ReturnedFont,
			Observer.InnerFont && Observer.ReturnedFont && Observer.InnerFont != Observer.ReturnedFont);
		CHECK(Observer.Done && !Observer.Error && Root->GetHandle() == RootWindow && !DeferredFailures && !App.GetLastException());
		CHECK(Button.GetHandle() == ButtonWindow && Tree.GetHandle() == TreeWindow && List.GetHandle() == ListWindow);
		if (Kind < 2)
			CHECK(EditedFonts.Calls == 1 && SiblingFonts.Calls == 1);
		if (Kind == 0)
		{
			const auto Final = TDpiSourceObserver::NativeFont(ButtonWindow);
			LOGFONTW Font{};
			CHECK(GetObjectW(Final, sizeof(Font), &Font) == sizeof(Font));
			std::printf("DPI_SOURCE_FINAL_FONT font=%p inner=%p height=%ld\n", Final, Observer.InnerFont, Font.lfHeight);
			const auto Ownership = Detail::TFormTestAccess::NativeFontOwnership(Button);
			CHECK(Ownership[0] == Ownership[1] && Final == Ownership[2] && Font.lfHeight == -MulDiv(15, Root->GetWindowDpi()->Value, 72));
		}
		std::printf("DPI_SOURCE_NATIVE_LEASE kind=%u destroyed_while_borrowed=%u\n", Kind, Borrowed.DestroyedWhileBorrowed);
		CHECK(!Borrowed.DestroyedWhileBorrowed);
		if (Root->HandleAllocated())
		{
			const auto TreeImages = reinterpret_cast<HIMAGELIST>(NativeSendMessage(TreeWindow, TVM_GETIMAGELIST, TVSIL_NORMAL, 0));
			const auto ListImages = reinterpret_cast<HIMAGELIST>(NativeSendMessage(ListWindow, LVM_GETIMAGELIST, LVSIL_SMALL, 0));
			int Width = 0, Height = 0;
			if (!Borrowed.DestroyedWhileBorrowed)
			{
				CHECK(ImageList_GetIconSize(TreeImages, &Width, &Height));
				if (Kind == 2 || Kind == 5 || Kind == 6)
					CHECK((TPixelSize{ Width, Height } == LogicalToPixels(TLogicalSize{ 32, 32 }, *Tree.GetWindowDpi())));
				CHECK(ImageList_GetIconSize(ListImages, &Width, &Height));
				if (Kind == 2 || Kind == 5 || Kind == 6)
					CHECK((TPixelSize{ Width, Height } == LogicalToPixels(TLogicalSize{ 32, 32 }, *List.GetWindowDpi())));
			}
			RemoveDpiPacket(*Root);
		}
		App.GetOnDeferredFailure().Clear();
	}
}

struct TDpiMeaningRetrieved
{
	inline static TDpiMeaningRetrieved* Current = nullptr;
	std::function<void()> Work;
	HWND Window;
	UINT Message;
	unsigned Calls = 0;

	static void Widget()
	{
		auto& S = *Current;
		++S.Calls;
		S.Work();
	}

	static void Bar(HWND W, UINT M)
	{
		auto& S = *Current;
		if (W == S.Window && M == S.Message && !S.Calls)
		{
			++S.Calls;
			S.Work();
		}
	}
};

void DpiRetrievedCommandMeaning()
{
	for (unsigned Family = 0; Family < 2; ++Family)
		for (unsigned Change = 0; Change < 3; ++Change)
		{
			TNativeFixtureLease<TDpiFixtureTag> F;
			auto& Form = *F.Host();
			auto& Actions = Form.Create<TActionList>();
			Form.SetActionList(TComponentRef<TActionList>(Actions));
			auto& Action = Actions.Add();
			Action.SetCaption(L"Before");
			auto& Button = Form.Create<TButton>();
			Button.Parent = &Form;
			Button.SetAction(TComponentRef<TAction>(Action));
			auto& Bar = Form.Create<TToolBar>();
			Bar.Parent = &Form;
			Bar.SetShowCaptions(true);
			auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
			Item.SetAction(TComponentRef<TAction>(Action));
			unsigned Executions = 0;
			Action.GetOnExecute().BindRuntime(Form,
				[&](TComponent&)
				{
					++Executions;
				});
			RealizeHost(Form, TDesktopPolicy::Hidden);
			Actions.Update();
			const auto Window = Family == 0 ? Button.GetHandle() : Bar.GetHandle();
			TDpiTailObserver Tail;
			Tail.InputMessage = Family == 0 ? BM_CLICK : WM_KEYUP;
			Tail.Install(Window);
			TDpiMeaningRetrieved Hook{ [&]
				{
					if (Change == 0)
						Action.SetCaption(L"Changed");
					else if (Change == 1)
					{
						Action.SetCaption(L"&Changed");
						Action.SetCaption(L"Before");
					}
					else
					{
						Action.SetEnabled(false);
						Action.SetEnabled(true);
					}
				},
				Window, Tail.InputMessage };
			TDpiMeaningRetrieved::Current = &Hook;
			if (Family == 0)
				Detail::TWidgetTestAccess::AfterRetrieve(TDpiMeaningRetrieved::Widget);
			else
				Detail::TBarTestAccess::Retrieved(TDpiMeaningRetrieved::Bar);
			const auto Before = Detail::TFormTestAccess::NativeInputGeneration(Family == 0 ? static_cast<TWinControl&>(Button) : Bar);
			Tail.Queue(Window);
			Tail.Finish(Form, Window);
			Detail::TWidgetTestAccess::AfterRetrieve(nullptr);
			Detail::TBarTestAccess::Retrieved(nullptr);
			TDpiMeaningRetrieved::Current = nullptr;
			CHECK(Hook.Calls == 1 && !Detail::TWidgetTestAccess::TakeRetrievedFailure() && !Detail::TBarTestAccess::TakeRetrievedFailure());
			CHECK(Tail.Inputs == (Change == 0 ? 2u : 0u) && Executions == (Family == 0 && Change == 0 ? 2u : 0u));
			CHECK(Change == 0 ? Detail::TFormTestAccess::NativeInputGeneration(Family == 0 ? static_cast<TWinControl&>(Button) : Bar) == Before
							  : Detail::TFormTestAccess::NativeInputGeneration(Family == 0 ? static_cast<TWinControl&>(Button) : Bar) > Before);
			CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		}
	std::puts("DPI_RETRIEVED_INPUT families=2 cases=6 display_preserved=1 mnemonic_enabled_aba_retired=1");
}

void DpiDisplayInputCompanions()
{
	unsigned Cases = 0;
	for (unsigned Family = 0; Family < 5; ++Family)
		for (unsigned Change = 0; Change < 4; ++Change)
			for (bool Pending : { false, true })
			{
				if (Family >= 2 && Change == 3)
					continue;
				TNativeFixtureLease<TDpiFixtureTag> F;
				auto& Form = *F.Host();
				auto& Images = Form.Create<TImageList>();
				auto& Replacement = Form.Create<TImageList>();
				for (auto* Source : { &Images, &Replacement })
					for (unsigned I = 0; I < 2; ++I)
						Source->AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
				auto& Actions = Form.Create<TActionList>();
				Actions.SetImages(TComponentRef<TImageList>(Images));
				auto& TriggerAction = Actions.Add();
				TriggerAction.SetImageIndex(0);
				auto& Action = Actions.Add();
				Action.SetCaption(L"Image command");
				Action.SetImageIndex(0);
				Form.SetActionList(TComponentRef<TActionList>(Actions));
				auto& Trigger = Form.Create<TButton>();
				Trigger.Parent = &Form;
				Trigger.SetAction(TComponentRef<TAction>(TriggerAction));
				auto& Button = Form.Create<TButton>();
				Button.Parent = &Form;
				Button.SetAction(TComponentRef<TAction>(Action));
				auto& Bar = Form.Create<TToolBar>();
				Bar.Parent = &Form;
				Bar.SetImages(TComponentRef<TImageList>(Images));
				auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
				Item.SetAction(TComponentRef<TAction>(Action));
				auto& Tree = Form.Create<TTreeView>();
				Tree.Parent = &Form;
				Tree.SetImages(TComponentRef<TImageList>(Images));
				auto& Node = Tree.AddNode({}, L"Stable node");
				Node.SetImageIndex(0);
				auto& List = Form.Create<TListView>();
				List.Parent = &Form;
				List.SetSmallImages(TComponentRef<TImageList>(Images));
				List.SetItems(TListItemCollection(std::array{ TListViewItem{ "stable", L"Stable row", "", 0 } }));
				auto& Status = Form.Create<TStatusBar>();
				Status.Parent = &Form;
				Status.SetPanels(std::array{ TStatusBarPanel{ L"Before", 100 }, TStatusBarPanel{ L"", -1 } });
				unsigned Executions = 0, Updates = 0;
				Action.GetOnExecute().BindRuntime(Form,
					[&](TComponent&)
					{
						++Executions;
					});
				Action.GetOnUpdate().BindRuntime(Form,
					[&](TComponent&)
					{
						++Updates;
					});
				RealizeHost(Form, TDesktopPolicy::Hidden);
				Actions.Update();
				auto& Target = Family == 0 ? static_cast<TWinControl&>(Button)
					: Family == 1          ? static_cast<TWinControl&>(Bar)
					: Family == 2          ? static_cast<TWinControl&>(Tree)
					: Family == 3          ? static_cast<TWinControl&>(List)
										   : static_cast<TWinControl&>(Status);
				const auto Window = Target.GetHandle(), RootWindow = Form.GetHandle();
				const auto NativeNode = NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0);
				const auto Meaning = Detail::TFormTestAccess::NativeInputGeneration(Target);
				TDpiTailObserver Tail;
				Tail.InputMessage = Family == 0 ? BM_CLICK : WM_KEYUP;
				Tail.Install(Window);
				Tail.Queue(Window);
				const auto Bind = [&](TComponent& Owner, const char* Name, const std::function<void()>& Direct)
				{
					if (Pending)
					{
						auto Edit = GetBuiltinFormComponents()->Describe(Owner).PrepareEdit(
							Owner, std::array{ TPropertyAssignment{ Name, TComponentRef<TComponent>(Replacement) } });
						Edit.Apply();
						CHECK(Edit.WasPublished());
					}
					else
						Direct();
				};
				TDpiSourceObserver Edit;
				Edit.Install(Trigger.GetHandle(), BCM_SETIMAGELIST);
				Edit.Change = [&]
				{
					const auto OldUpdates = Updates, OldExecutions = Executions;
					if (Family == 4)
					{
						if (Change == 0)
							Status.SetPanelText(0, L"Changed");
						else if (Change == 1)
							Status.SetPanelKind(0, TStatusBarPanelKind::Warning);
						else
							Status.SetPanelWidth(0, 120);
					}
					else if (Change == 0)
					{
						const TImageListEditValue Value{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), Images.GetImages(),
							{ 1, 0 } };
						const std::array Requests{ TImageListEditRequest{ TComponentRef<TImageList>(Images), Value } };
						auto Remap = PrepareImageListEdit(Requests);
						CHECK(Remap.HasChanges());
						Remap.Apply();
						CHECK(Remap.WasPublished());
					}
					else if (Change == 1)
					{
						if (Family == 0)
							Bind(Actions, "Images",
								[&]
								{
									Actions.SetImages(TComponentRef<TImageList>(Replacement));
								});
						if (Family == 1)
							Bind(Bar, "Images",
								[&]
								{
									Bar.SetImages(TComponentRef<TImageList>(Replacement));
								});
						if (Family == 2)
							Bind(Tree, "Images",
								[&]
								{
									Tree.SetImages(TComponentRef<TImageList>(Replacement));
								});
						if (Family == 3)
							Bind(List, "SmallImages",
								[&]
								{
									List.SetSmallImages(TComponentRef<TImageList>(Replacement));
								});
					}
					else if (Change == 2)
					{
						if (Family < 2)
							Action.SetImageIndex(1);
						if (Family == 2)
							Node.SetImageIndex(1);
						if (Family == 3)
							List.SetItems(TListItemCollection(std::array{ TListViewItem{ "stable", L"Stable row", "", 1 } }));
					}
					else
						Action.SetHint(L"Changed hint");
					CHECK(Updates == OldUpdates && Executions == OldExecutions);
				};
				if (Pending)
				{
					Detail::TImageTestAccess::ForgetCachedViews(Images);
					Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
					NativeSendMessage(Trigger.GetHandle(), BM_CLICK, 0, 0);
					if (Edit.Error)
						std::rethrow_exception(Edit.Error);
					CHECK(Edit.Done);
				}
				else
					Edit.Change();
				Tail.Finish(Form, Window);
				CHECK(Tail.Inputs == 2 && (Family == 0 || (Tail.Order[0] == VK_RIGHT && Tail.Order[1] == VK_LEFT)));
				CHECK(Executions == (Family == 0 ? 2u : 0u) && Target.GetHandle() == Window && Form.GetHandle() == RootWindow);
				CHECK(Detail::TFormTestAccess::NativeInputGeneration(Target) == Meaning);
				CHECK(NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0) == NativeNode && Node.GetText() == L"Stable node");
				CHECK(List.GetItems().Get(0).Key == "stable" && List.GetItems().Get(0).Text == L"Stable row" && Status.GetPanelCount() == 2);
				if (Family < 2 && Change < 3)
					CHECK(Action.GetImageIndex() == (Change == 0 || Change == 2 ? 1 : 0));
				if (Family == 2 && Change < 3)
					CHECK(Node.GetImageIndex() == std::optional<std::size_t>{ Change == 0 || Change == 2 ? 1u : 0u });
				if (Family == 3 && Change < 3)
					CHECK(List.GetItems().Get(0).ImageIndex == std::optional<std::size_t>{ Change == 0 || Change == 2 ? 1u : 0u });
				CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
				std::printf(
					"DPI_DISPLAY_INPUT family=%u change=%u pending_dpi=%d meaning_unchanged=1 inputs=%u order=%llu/%llu meaning=%llu/%llu handles=1 tree_node=1 no_setter_callback=1%c",
					Family, Change, Pending, Tail.Inputs, static_cast<unsigned long long>(Tail.Order[0]),
					static_cast<unsigned long long>(Tail.Order[1]), Meaning, Detail::TFormTestAccess::NativeInputGeneration(Target), 10);
				++Cases;
			}
	CHECK(Cases == 34);
	std::puts("DPI_DISPLAY_INPUT_COMPANIONS families=5 cases=34 source_remap=1 direct_prepared_binding=1 index=1 hint=1 status_same_slots=1");
}
