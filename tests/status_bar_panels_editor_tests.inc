using PanelAccess = Detail::TStatusBarPanelsDialogAccess;
std::function<void(TStatusBarPanelsDialog&)> PanelsActor;
bool PanelsContinuation = false;

void PanelsOpened(TStatusBarPanelsDialog& Dialog)
{
	TModalCompletion Completion(Dialog);
	PanelsContinuation = false;
	const auto Actor = PanelsActor;
	Actor(Dialog);
	if (PanelsContinuation)
		Completion.Dialog = {};
}

void PanelsEditorBehavior()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	Owner->Visible = false;
	Owner->Realize();
	auto Dialog = MakeComponent<TStatusBarPanelsDialog>(TConstructionContext(Ui));
	unsigned Accepted = 0;
	TStatusBarPanelsDialogOptions Options;
	Options.Value = TStatusBarPanelCollection{};
	Options.Current = []
	{
		return true;
	};
	Options.Accept = [&](const TStatusBarPanelCollection&)
	{
		++Accepted;
		return TStatusBarPanelsAcceptResult{};
	};
	PanelsActor = [&](TStatusBarPanelsDialog& D)
	{
		PANELS_CHECK(!IsWindowEnabled(Owner->GetHandle()) && !IsWindowVisible(D.GetHandle()) && D.GetWindowOwnerReference().Get() == Owner.get());
		PANELS_CHECK(PanelAccess::Toolbar(D).GetItemCount() == 4);
		auto& Report = PanelAccess::Grid(D);
		PANELS_CHECK(Report.GetShowColumnHeaders() && Header_GetItemCount(ListView_GetHeader(Report.GetHandle())) == 5);
		RECT HeaderBounds{};
		PANELS_CHECK(GetWindowRect(ListView_GetHeader(Report.GetHandle()), &HeaderBounds) && HeaderBounds.bottom > HeaderBounds.top);
		CommandGlyphOracle::CheckToolbar(PanelAccess::Toolbar(D),
			{ { 0, 0, "menu-add-item.ico" }, { 1, 1, "delete.ico" }, { 2, 2, "menu-move-up.ico" }, { 3, 3, "menu-move-down.ico" } });
		const auto Before = PanelAccess::Draft(D);
		PanelAccess::Remove(D);
		PANELS_CHECK(PanelAccess::Draft(D) == Before && !PanelAccess::Status(D).empty());
		PanelsTool(D, 0);
		PANELS_CHECK(
			PanelAccess::Draft(D).GetCount() == 2 && PanelAccess::Draft(D).GetPanel(0).Width == 0 && PanelAccess::Draft(D).GetPanel(1).Width == -1);
		PanelsText(PanelAccess::Text(D), L"Ready");
		DWORD Start = 0, End = 0;
		NativeSendMessage(PanelAccess::Text(D).GetHandle(), EM_GETSEL, reinterpret_cast<WPARAM>(&Start), reinterpret_cast<LPARAM>(&End));
		PANELS_CHECK(Start == 5 && End == 5);
		PanelsText(PanelAccess::Width(D), L"120");
		PanelsChoice(PanelAccess::Kind(D), 2);
		PANELS_CHECK(PanelAccess::Draft(D).GetPanel(0) == (TStatusBarPanel{ L"Ready", 120, TStatusBarPanelKind::Warning }));
		const auto Valid = PanelAccess::Draft(D);
		PanelsText(PanelAccess::Width(D), L"-1");
		PANELS_CHECK(PanelAccess::Draft(D) == Valid && !PanelAccess::Ok(D).GetEnabled());
		PANELS_CHECK(PanelAccess::Error(D) != nullptr);
		PanelsText(PanelAccess::Width(D), L"120");
		auto& Rows = PanelAccess::Grid(D);
		NativeSendMessage(Rows.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
		NativeSendMessage(Rows.GetHandle(), WM_KEYUP, VK_DOWN, 0);
		PANELS_CHECK(Rows.GetSelectedKey() == "1" && Rows.GetFocusedKey() == "1");
		PANELS_CHECK(
			PanelAccess::Stretch(D).GetCurrentIndex() == 1 && PanelAccess::Width(D).GetEditText().empty() && !PanelAccess::Width(D).GetEnabled());
		PanelAccess::Move(D, -1);
		PANELS_CHECK(PanelAccess::Draft(D) == Valid);
		PanelsChoice(PanelAccess::Stretch(D), 0);
		PANELS_CHECK(PanelAccess::Draft(D) == Valid && !PanelAccess::Ok(D).GetEnabled());
		PanelsText(PanelAccess::Width(D), L"80");
		PANELS_CHECK(PanelAccess::Draft(D).GetPanel(1).Width == 80);
		PanelsTool(D, 2);
		PANELS_CHECK(PanelAccess::Draft(D).GetPanel(0).Width == 80 && PanelAccess::Grid(D).GetSelectedKey() == "0");
		PanelsTool(D, 3);
		PANELS_CHECK(PanelAccess::Draft(D).GetPanel(1).Width == 80);
		PanelsChoice(PanelAccess::Stretch(D), 1);
		PANELS_CHECK(PanelAccess::Draft(D) == Valid && PanelAccess::Ok(D).GetEnabled());
		NativeSendMessage(PanelAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
	};
	PanelAccess::Opened(PanelsOpened);
	const auto Result = Dialog->Execute(*Owner, Options, SW_HIDE);
	PANELS_CHECK(Result.Result == TModalResult::Accepted && Result.Value && Result.Value->GetCount() == 2 && Accepted == 1 &&
		IsWindowEnabled(Owner->GetHandle()));
	Options.Value = Result.Value;
	PanelsActor = [&](TStatusBarPanelsDialog& D)
	{
		PanelsTool(D, 0);
		NativeSendMessage(PanelAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
	};
	PanelAccess::Opened(PanelsOpened);
	const auto Cancelled = Dialog->Execute(*Owner, Options, SW_HIDE);
	PANELS_CHECK(Cancelled.Result == TModalResult::Cancelled && !Cancelled.Value && Accepted == 1);
	bool Current = true;
	Options.Current = [&]
	{
		return Current;
	};
	PanelsActor = [&](TStatusBarPanelsDialog& D)
	{
		Current = false;
		NativeSendMessage(PanelAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
	};
	PanelAccess::Opened(PanelsOpened);
	PANELS_CHECK(Dialog->Execute(*Owner, Options, SW_HIDE).Result == TModalResult::Aborted && Accepted == 1);
	Options.Current = []
	{
		return true;
	};
	auto DisposedOwner = MakeComponent<TForm>(TConstructionContext(Ui));
	DisposedOwner->Visible = false;
	DisposedOwner->Realize();
	PanelsActor = [&](TStatusBarPanelsDialog&)
	{
		DisposedOwner.reset();
	};
	PanelAccess::Opened(PanelsOpened);
	const auto Disposed = Dialog->Execute(*DisposedOwner, Options, SW_HIDE);
	PANELS_CHECK(Disposed.Result == TModalResult::Aborted && !Disposed.Value && Accepted == 1);
	PanelsActor = [](TStatusBarPanelsDialog&)
	{
		PostQuitMessage(73201);
		PanelsContinuation = true;
	};
	PanelAccess::Opened(PanelsOpened);
	const auto Quit = Dialog->Execute(*Owner, Options, SW_HIDE);
	PANELS_CHECK(Quit.Result == TModalResult::Aborted && !Quit.Value && IsWindowEnabled(Owner->GetHandle()));
	PANELS_CHECK(App.Run(*Owner) == 73201 && Accepted == 1 && !App.GetLastException());
	PanelsActor = {};
	PanelAccess::Opened(nullptr);
	std::printf(
		"7J_PANELS_EDITOR actual_toolbar=1 fields=1 explicit_stretch=1 refusals_preserve_candidate=1 ok_cancel=1 stale=1 owner_lease=1 quit=73201\n");
}

void PanelsEditorGate()
{
	Run("Panels Editor fields, native toolbar, ownership and quit", PanelsEditorBehavior);
}
