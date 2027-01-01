struct TGhostProcessReceipt
{
	const char* Phase;
	std::array<HWND, 3> Windows{};
	std::array<std::array<char, 128>, 3> Names{};
	std::array<DWORD, 3> Owners{};
	DWORD QueueBits = 0;
	std::size_t LayoutQueue = 0;

	struct TSplit
	{
		HWND Window = nullptr, Ghost = nullptr;
		bool Active = false, Visible = false;
		std::size_t Queue = 0;
		std::array<char, 128> Name{};
	};

	std::array<TSplit, 32> Splitters{};
	std::size_t Count = 0;
};

TGhostProcessReceipt GhostProcessReceipt(const char* Phase, TWinControl* Root = nullptr)
{
	TGhostProcessReceipt R{};
	R.Phase = Phase;
	R.Windows = { GetFocus(), GetCapture(), GetActiveWindow() };
	R.QueueBits = GetQueueStatus(QS_POSTMESSAGE | QS_SENDMESSAGE | QS_TIMER | QS_PAINT);
	if (Root)
		R.LayoutQueue = Detail::TLayoutTestAccess::LayoutQueueLength(*Root);
	for (std::size_t I = 0; I < R.Windows.size(); ++I)
	{
		GetWindowThreadProcessId(R.Windows[I], &R.Owners[I]);
		const auto C = Detail::TCommandTestAccess::ContextSource(R.Windows[I]);
		if (C)
		{
			const auto N = C.Get()->GetName();
			std::copy_n(N.begin(), std::min(N.size(), R.Names[I].size() - 1), R.Names[I].begin());
		}
	}
	const auto Visit = +[](HWND W, LPARAM Data) -> BOOL
	{
		auto& Receipt = *reinterpret_cast<TGhostProcessReceipt*>(Data);
		const auto C = Detail::TCommandTestAccess::ContextSource(W);
		if (C)
			if (auto* Split = dynamic_cast<TSplitter*>(C.Get()); Split && Receipt.Count < Receipt.Splitters.size())
			{
				auto& S = Receipt.Splitters[Receipt.Count++];
				S.Window = W;
				S.Active = Split->GetIsResizing();
				const auto V = Detail::TLayoutTestAccess::Observe(*Split);
				S.Ghost = V.Ghost;
				S.Visible = V.Ghost && IsWindowVisible(V.Ghost);
				S.Queue = Detail::TLayoutTestAccess::LayoutQueueLength(*Split);
				const auto N = Split->GetName();
				std::copy_n(N.begin(), std::min(N.size(), S.Name.size() - 1), S.Name.begin());
			}
		return TRUE;
	};

	struct TVisit
	{
		TGhostProcessReceipt* Receipt;
		WNDENUMPROC Visit;
	};

	TVisit State{ &R, Visit };
	EnumThreadWindows(
		GetCurrentThreadId(),
		+[](HWND W, LPARAM Data) -> BOOL
		{
			auto& V = *reinterpret_cast<TVisit*>(Data);
			V.Visit(W, reinterpret_cast<LPARAM>(V.Receipt));
			EnumChildWindows(W, V.Visit, reinterpret_cast<LPARAM>(V.Receipt));
			return TRUE;
		},
		reinterpret_cast<LPARAM>(&State));
	return R;
}

void PrintGhostProcessReceipt(const TGhostProcessReceipt& R)
{
	std::printf(
		"GHOST_PROCESS phase=%s focus=%p focus_pid=%lu focus_component=%s capture=%p capture_pid=%lu capture_component=%s active=%p active_pid=%lu active_component=%s thread_queue_bits=%08lx layout_queue=%zu splitter_count=%zu\n",
		R.Phase, R.Windows[0], R.Owners[0], R.Names[0].data(), R.Windows[1], R.Owners[1], R.Names[1].data(), R.Windows[2], R.Owners[2],
		R.Names[2].data(), R.QueueBits, R.LayoutQueue, R.Count);
	for (std::size_t I = 0; I < R.Count; ++I)
	{
		const auto& S = R.Splitters[I];
		std::printf("GHOST_PROCESS_SPLITTER phase=%s component=%s window=%p active=%u ghost=%p ghost_visible=%u session_layout_queue=%zu\n", R.Phase,
			S.Name.data(), S.Window, S.Active, S.Ghost, S.Visible, S.Queue);
	}
}
enum class TLayoutProof
{
	Shell,
	VisibleToolbar
};

void Layout(TLayoutProof Proof)
{
	const auto ProcessStart = GhostProcessReceipt("scope_start_before_fixture");
	TFixture F(true);
	Access::Settle(*F.Shell);
	const auto LayoutStart = GhostProcessReceipt("scope_start_shell", F.Shell.get());
	F.Place();
	Access::Settle(*F.Shell);
	auto& S = *F.Shell;
	auto& Canvas = Access::Canvas(S);
	auto Document = F.Snapshot().GetDocument();
	auto History = F.Session().GetUndoCount();
	const auto Saved = Access::Path(S);
	const auto RowHeight = F.Control<TPropertyGrid>("PropertiesGrid").GetRowHeightPixels().value();
	const auto Size = [&](int W, int H)
	{
		auto Geometry = std::get<TFormGeometry>(S.GetGeometry());
		Geometry.DesktopPosition = { 30, 30 };
		Geometry.ClientSize = PixelsToLogical(TPixelSize{ W, H }, S.GetWindowDpi().value());
		S.SetGeometry(Geometry);
		Access::Settle(S);
		CHECK(!S.GetLayoutPending());
	};
	const auto Intact = [&]
	{
		CHECK(F.Snapshot().GetDocument() == Document && F.Session().GetUndoCount() == History && Access::Path(S) == Saved);
	};
	RECT Frame{};
	CHECK(AdjustWindowRectEx(&Frame, static_cast<DWORD>(GetWindowLongPtrW(S.GetHandle(), GWL_STYLE)), GetMenu(S.GetHandle()) != nullptr,
		static_cast<DWORD>(GetWindowLongPtrW(S.GetHandle(), GWL_EXSTYLE))));
	const SIZE MaximumClient{ GetSystemMetrics(SM_CXMAXTRACK) - (Frame.right - Frame.left),
		GetSystemMetrics(SM_CYMAXTRACK) - (Frame.bottom - Frame.top) };
	bool SizingSerialChecked = false;
	for (const auto P : std::array<POINT, 4>{ { { 960, 600 }, { 1120, 700 }, { 1280, 800 }, { 1600, 1000 } } })
	{
		if (P.x > MaximumClient.cx || P.y > MaximumClient.cy)
		{
			std::printf("LAYOUT_SIZE_NOT_COVERED %ldx%ld display max client %ldx%ld\n", P.x, P.y, MaximumClient.cx, MaximumClient.cy);
			continue;
		}
		const auto SerialBefore = Access::CommandSerial(S);
		Size(P.x, P.y);
		if (!SizingSerialChecked)
		{
			CHECK(Access::CommandSerial(S) == SerialBefore + 1);
			SizingSerialChecked = true;
		}
		RECT C{};
		GetClientRect(S.GetHandle(), &C);
		CHECK(C.right == P.x && C.bottom == P.y && S.GetLayoutStatus() == TLayoutStatus::Ready);
		NativeChromeInvariant(S);
		CHECK(F.Control<TPropertyGrid>("PropertiesGrid").GetRowHeightPixels().value() == RowHeight);
		Intact();
		if (Proof == TLayoutProof::VisibleToolbar)
			Windows::ValidateAccessibleToolbarPresentation(F.Control<TToolBar>("Toolbar"));
		else
			Windows::ValidateAccessibleStatusBarPresentation(F.Control<TStatusBar>("StatusBar"));
	}
	CHECK(SizingSerialChecked);
	if (Proof == TLayoutProof::VisibleToolbar)
	{
		CHECK(!F.App.GetLastException());
		return;
	}
	const auto Minimum = S.GetMinimumClientPixelSize().value();
	MINMAXINFO Tracking{};
	SendMessageW(S.GetHandle(), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&Tracking));
	RECT Converted{ 0, 0, Minimum.Width, Minimum.Height };
	CHECK(AdjustWindowRectEx(&Converted, static_cast<DWORD>(GetWindowLongPtrW(S.GetHandle(), GWL_STYLE)), GetMenu(S.GetHandle()) != nullptr,
		static_cast<DWORD>(GetWindowLongPtrW(S.GetHandle(), GWL_EXSTYLE))));
	CHECK(Tracking.ptMinTrackSize.x >= Converted.right - Converted.left && Tracking.ptMinTrackSize.y >= Converted.bottom - Converted.top);
	const auto Prior = Access::Tool(S, 0).GetNativeBounds().value();
	Size(Minimum.Width - 20, Minimum.Height - 20);
	RECT ActualClient{};
	GetClientRect(S.GetHandle(), &ActualClient);
	std::printf("LAYOUT_MINIMUM wanted=%dx%d actual=%ldx%ld minimum=%dx%d status=%d\n", Minimum.Width - 20, Minimum.Height - 20, ActualClient.right,
		ActualClient.bottom, Minimum.Width, Minimum.Height, static_cast<int>(S.GetLayoutStatus()));
	CHECK(S.GetLayoutStatus() == TLayoutStatus::Ready && ActualClient.right == Minimum.Width && ActualClient.bottom == Minimum.Height);
	CHECK(Access::Tool(S, 0).GetNativeBounds().value() != Prior);
	Intact();
	Size(1280, 800);
	const auto Restore = Access::LayoutRestorations(S);
	SendMessageW(S.GetHandle(), WM_ENTERSIZEMOVE, 0, 0);
	for (int I = 0; I < 6; ++I)
		Size(1280 + I * 10, 800 + I * 5);
	CHECK(Access::LayoutRestorations(S) == Restore);
	SendMessageW(S.GetHandle(), WM_EXITSIZEMOVE, 0, 0);
	Access::Settle(S);
	CHECK(Access::LayoutRestorations(S) == Restore + 1);
	Intact();
	F.Type("Caption", L"Retained pending inspector text");
	F.Commit();
	Document = F.Snapshot().GetDocument();
	History = F.Session().GetUndoCount();
	for (auto Key : { K::ToggleToolbox, K::ToggleComponents, K::ToggleInspector, K::ToggleTray, K::ToggleDescription })
	{
		F.Click(Key);
		Intact();
		F.Click(Key);
		Intact();
	}
	CHECK(F.Draft("Caption") == L"Retained pending inspector text");
	F.Cancel();
	{
		constexpr std::size_t I = 0;
		auto& Split = Access::DescriptionSplitter(S);
		auto& Pane = RequireComponent<TPanel>(S, "DescriptionPane");
		constexpr bool Vertical = false;
		const auto Before = Pane.GetNativeBounds().value();
		TGhostProcessReceipt DragStart{};
		DragStart = GhostProcessReceipt("drag_start", &S);
		SendMessageW(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
		const auto DragParentRevision = Detail::TLayoutTestAccess::Observe(*Split.GetParent()).Revision;
		SendMessageW(Split.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Vertical ? 22 : 2, Vertical ? 2 : 22));
		CHECK(Split.GetIsResizing() && Pane.GetNativeBounds().value() == Before);
		try
		{
			CheckGhostFramePixels(S.GetHandle(), Detail::TLayoutTestAccess::Observe(Split).Ghost);
		}
		catch (...)
		{
			PrintGhostProcessReceipt(ProcessStart);
			PrintGhostProcessReceipt(LayoutStart);
			PrintGhostProcessReceipt(DragStart);
			const auto Current = Detail::TLayoutTestAccess::Observe(*Split.GetParent());
			const auto Ghost = Detail::TLayoutTestAccess::Observe(Split).Ghost;
			std::printf(
				"GHOST_FAILURE direction=%zu active=%u ghost=%p visible=%u drag_parent_revision_receipt=%llu current_parent_revision=%llu parent_status=%u parent_pending=%u session_layout_queue=%zu\n",
				I, Split.GetIsResizing(), Ghost, IsWindowVisible(Ghost) != FALSE, DragParentRevision, Current.Revision,
				static_cast<unsigned>(Split.GetParent()->GetLayoutStatus()), Split.GetParent()->GetLayoutPending(),
				Detail::TLayoutTestAccess::LayoutQueueLength(Split));
			PrintGhostProcessReceipt(GhostProcessReceipt("pixel_failure", &S));
			throw;
		}
		SendMessageW(Split.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
		CHECK(!Split.GetIsResizing() && Pane.GetNativeBounds().value() == Before);
		SendMessageW(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
		const auto ReleaseSerial = Access::CommandSerial(S);
		SendMessageW(Split.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Vertical ? 12 : 2, Vertical ? 2 : 12));
		Access::Settle(S);
		CHECK(Access::CommandSerial(S) == ReleaseSerial + 1);
		CHECK(!Split.GetIsResizing());
		Intact();
		SendMessageW(Split.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
		Access::Settle(S);
		CHECK((Vertical ? Pane.GetNativeBounds().value().Width : Pane.GetNativeBounds().value().Height) > 0);
		Intact();
		SendMessageW(Split.GetHandle(), WM_KEYDOWN, VK_END, 0);
		Access::Settle(S);
		Intact();
		auto Geometry = std::get<Dcl::TChildGeometry>(Pane.GetGeometry());
		Geometry.Height = 96;
		Pane.SetGeometry(Geometry);
		S.Realign();
		Access::Settle(S);
	}
	Size(1280, 800);
	const auto Grip = [&]
	{
		const auto Shape = Access::Scene(S).Shape;
		for (std::size_t I = 0; I < Shape.GripCount; ++I)
			if (Shape.Grips[I].second == TGrip::SE)
			{
				const auto R = Shape.Grips[I].first;
				return POINT{ static_cast<LONG>((R.Left + R.Right) / 2), static_cast<LONG>((R.Top + R.Bottom) / 2) };
			}
		throw std::logic_error("Fresh scene has no SE grip.");
	};
	const auto Down = [&](POINT P)
	{
		const auto Plane = FindWindowExW(GetParent(Canvas.GetHandle()), nullptr, L"Dcl.Native.DesignAdornment", nullptr);
		CHECK(Plane);
		MapWindowPoints(Canvas.GetHandle(), Plane, &P, 1);
		SendMessageW(Plane, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.x, P.y));
	};
	auto P = Grip();
	Down(P);
	CHECK(Access::Active(S));
	SendMessageW(Canvas.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(P.x + 20, P.y + 10));
	Access::Origin(S, { 45, 65 });
	CHECK(!Access::Active(S));
	Intact();
	P = Grip();
	Down(P);
	CHECK(Access::Active(S));
	Size(1120, 700);
	CHECK(!Access::Active(S));
	Intact();
	Access::Origin(S, { 32, 48 });
	P = Grip();
	Down(P);
	CHECK(Access::Active(S));
	SendMessageW(Canvas.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(P.x + 10, P.y + 8));
	SendMessageW(Canvas.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(P.x + 10, P.y + 8));
	CHECK(F.Session().GetUndoCount() == History + 1 && !Access::Active(S));
	F.Click(K::Undo);
	Intact();
	MONITORINFO Monitor{ sizeof(Monitor) };
	CHECK(GetMonitorInfoW(MonitorFromWindow(S.GetHandle(), MONITOR_DEFAULTTONEAREST), &Monitor));
	RECT WindowRect{}, WindowClient{};
	GetWindowRect(S.GetHandle(), &WindowRect);
	GetClientRect(S.GetHandle(), &WindowClient);
	Size(Monitor.rcWork.right - Monitor.rcWork.left - (WindowRect.right - WindowRect.left - WindowClient.right),
		Monitor.rcWork.bottom - Monitor.rcWork.top - (WindowRect.bottom - WindowRect.top - WindowClient.bottom));
	CHECK(!IsZoomed(S.GetHandle()));
	NativeChromeInvariant(S);
	CHECK(F.Control<TPropertyGrid>("PropertiesGrid").GetRowHeightPixels().value() == RowHeight);
	Intact();
	SplitterVisibleProof(F);
	Intact();
	S.Show(SW_SHOWMINNOACTIVE);
	Access::Settle(S);
	CHECK(IsIconic(S.GetHandle()) && !Canvas.IsViewActive());
	Intact();
	// Native restore from minimized takes foreground on the validation desktop.
	// Geometry restoration is covered above; leave this host minimized until disposal.
	CHECK(!F.App.GetLastException());
}
