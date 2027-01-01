class TThemeProjectionProbe final : public TCustomControl
{
public:
	explicit TThemeProjectionProbe(TConstructionKey Key)
		: TCustomControl(Key, TConstructionModes::RuntimeAndDesign)
	{
		Invalidate();
		CHECK(Declarations == 0 && States == 0 && !HandleAllocated());
	}

	std::wstring ThemeClass = L"REBAR";
	int Part = RP_SPLITTER, State = SPLITS_NORMAL;
	mutable unsigned Declarations = 0, States = 0, WithoutWindow = 0;
	unsigned Paints = 0, Changes = 0;
	COLORREF Text = 0, Background = 0;
	TPresentationChangeFlags LastFlags = TPresentationChangeFlags::None;
	mutable std::function<void()> OnState;

protected:
	std::optional<TThemeElement> GetThemeElement() const override
	{
		++Declarations;
		if (!HandleAllocated())
			++WithoutWindow;
		if (Part == 0)
			return {};
		return TThemeElement{ ThemeClass, Part };
	}

	int GetThemeState() const override
	{
		++States;
		if (auto Call = std::exchange(OnState, {}))
			Call();
		return State;
	}

	void Paint(HDC Dc, const RECT&) override
	{
		++Paints;
		Text = ::GetTextColor(Dc);
		Background = GetBkColor(Dc);
	}

	void PresentationChanged(const TPresentationChange& Change) override
	{
		++Changes;
		LastFlags = Change.Flags;
	}
};

void CompleteThemeNotification(TForm& Root)
{
	const auto Message = Detail::TFormTestAccess::DpiCompletionMessageId();
	MSG Pending{};
	CHECK(PeekMessageW(&Pending, Root.GetHandle(), Message, Message, PM_REMOVE));
	if (Pending.message != Message)
		throw TScenarioFailure{};
	DispatchMessageW(&Pending);
}

struct TThemeProjectionFixtureTag
{
};

thread_local HWND ThemeFontTraceTarget = nullptr;
thread_local std::array<Detail::TToolbarFontObservation, 8> ThemeFontTrace{};
thread_local unsigned ThemeFontTraceCount = 0;
thread_local bool ThemeFontTraceOverflow = false;

void RecordThemeFont(const Detail::TToolbarFontObservation& Value) noexcept
{
	if (Value.Window != ThemeFontTraceTarget)
		return;
	if (ThemeFontTraceCount < ThemeFontTrace.size())
		ThemeFontTrace[ThemeFontTraceCount++] = Value;
	else
		ThemeFontTraceOverflow = true;
}

void NativeCustomThemes()
{
	using namespace Detail;
	TNativeFixtureLease<TThemeProjectionFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	const auto ThemeBefore = NativeThemeCounts();
	const auto ColorBefore = NativeColorCounts();
	{
		auto& Probe = Root.Create<TThemeProjectionProbe>();
		Probe.Parent = &Root;
		Probe.SetGeometry(TChildGeometry{ { 10, 10 }, 64, 48 });
		auto& Grid = Root.Create<TPropertyGrid>();
		Grid.Parent = &Root;
		Grid.SetPropertySort(TPropertySort::Unsorted);
		Grid.SetGeometry(TChildGeometry{ { 100, 10 }, 200, 150 });
		auto& Splitter = Root.Create<TSplitter>();
		Splitter.Parent = &Root;
		auto& Tools = Root.Create<TToolBar>();
		Tools.Parent = &Root;
		Tools.SetShowCaptions(true);
		Tools.SetFont(TExplicitFont{ L"Segoe UI", 576, 400, false, false, false });
		Tools.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Projection");
		auto& APanel = Root.Create<TPanel>();
		APanel.Parent = &Root;
		APanel.SetGeometry(TChildGeometry{ { 0, 0 }, 50, 100 });
		APanel.Align = TAlign::Left;
		RealizeHost(Root, TDesktopPolicy::Hidden);
		auto Original = TNativeThemeTestAccess::View(Probe);
		CHECK(Original && Probe.WithoutWindow > 0 && TNativeThemeTestAccess::Current(Probe, Original));
		const auto Enabled = ReadNativeThemeEnvironment().Enabled;
		CHECK(static_cast<bool>(Original->Theme) == Enabled);
		CHECK(Original->Dpi == Probe.GetWindowDpi() && Original->Declaration.Element->Part == RP_SPLITTER);
		CHECK(TNativeThemeTestAccess::View(Grid)->Background->GetProjection().Color == GetSysColor(COLOR_WINDOW));
		const auto Print = [&](TCustomControl& C, TImageBitmap& Image)
		{
			NativeSendMessage(C.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
			CHECK(GdiFlush());
		};
		TImageBitmap Image(64, 48);
		const auto Text = GetTextColor(Image.Dc), Background = GetBkColor(Image.Dc);
		const auto Brush = GetCurrentObject(Image.Dc, OBJ_BRUSH);
		const auto Declarations = Probe.Declarations;
		Print(Probe, Image);
		CHECK(Probe.Declarations == Declarations && Probe.Paints == 1 && Probe.States == (Enabled ? 1u : 0u));
		CHECK(Probe.Text == GetSysColor(COLOR_BTNTEXT) && Probe.Background == GetSysColor(COLOR_BTNFACE));
		CHECK(GetTextColor(Image.Dc) == Text && GetBkColor(Image.Dc) == Background && GetCurrentObject(Image.Dc, OBJ_BRUSH) == Brush);
		if (Enabled)
		{
			Probe.Part = INT_MAX;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Probe.Invalidate();
				}));
			CHECK(TNativeThemeTestAccess::View(Probe) == Original);
			Probe.Part = RP_SPLITTERVERT;
			Probe.Invalidate();
			CHECK(TNativeThemeTestAccess::View(Probe)->Declaration.Element->Part == RP_SPLITTERVERT);
			CHECK(TNativeThemeTestAccess::View(Probe)->Theme == Original->Theme);
			Probe.OnState = [&]
			{
				Probe.Part = RP_SPLITTER;
				Probe.Invalidate();
			};
			const auto Painted = Probe.Paints;
			Print(Probe, Image);
			CHECK(Probe.Paints == Painted && !Probe.OnState);
			Print(Probe, Image);
			CHECK(Probe.Paints == Painted + 1);
		}
		Splitter.Align = TAlign::Top;
		CHECK(TNativeThemeTestAccess::View(Splitter)->Declaration.Element->Part == RP_SPLITTER);
		Splitter.Align = TAlign::Left;
		CHECK(TNativeThemeTestAccess::View(Splitter)->Declaration.Element->Part == RP_SPLITTERVERT);
		auto Retired = TNativeThemeTestAccess::View(Probe);
		Probe.ReleaseHandle();
		CHECK(!Retired->Paint->Current && !TNativeThemeTestAccess::Current(Probe, Retired));
		Probe.Realize();
		CHECK(TNativeThemeTestAccess::Current(Probe, TNativeThemeTestAccess::View(Probe)));
		CHECK(TNativeThemeTestAccess::View(Probe)->Paint != Retired->Paint);
		// Repeated per-window broadcasts retarget one pending cohort per root.
		auto Other = MakeComponent<TForm>(TConstructionContext(Fixture.Ui()));
		Other->Visible = false;
		auto& Peer = Other->Create<TThemeProjectionProbe>();
		Peer.Parent = Other.get();
		auto& BPanel = Other->Create<TPanel>();
		BPanel.Parent = Other.get();
		BPanel.SetGeometry(TChildGeometry{ { 0, 0 }, 40, 100 });
		BPanel.Align = TAlign::Left;
		Other->Realize();
		const auto PeerView = TNativeThemeTestAccess::View(Peer);
		const auto BeforeSettings = TNativeThemeTestAccess::View(Probe);
		const auto DeclarationCount = Probe.Declarations;
		NativeSendMessage(Root.GetHandle(), WM_THEMECHANGED, 0, 0);
		const auto PendingGeneration = TFormTestAccess::PresentationGeneration(Root);
		NativeSendMessage(Other->GetHandle(), WM_THEMECHANGED, 0, 0);
		CHECK(TFormTestAccess::PresentationGeneration(Root) == PendingGeneration && Probe.Declarations == DeclarationCount);
		const auto Opens = NativeThemeCounts().Opened;
		const auto Paints = Probe.Paints;
		Print(Probe, Image);
		CHECK(Probe.Paints == Paints + 1 && NativeThemeCounts().Opened == Opens && TNativeThemeTestAccess::Current(Probe, BeforeSettings));
		CompleteThemeNotification(Root);
		const auto BBefore = BPanel.GetNativeBounds()->Width;
		APanel.SetGeometry(TChildGeometry{ { 0, 0 }, 68, 100 });
		BPanel.SetGeometry(TChildGeometry{ { 0, 0 }, 71, 100 });
		const auto AAssigned = APanel.GetNativeBounds()->Width;
		const auto BWhilePending = BPanel.GetNativeBounds()->Width;
		CHECK(AAssigned == NativeLength(APanel, 68) && BWhilePending == BBefore && Root.GetLayoutPending() == false && Other->GetLayoutPending());
		const auto AuthoredFont = Tools.GetFont();
		const auto AuthoredGeometry = Tools.GetGeometry();
		const auto Small = reinterpret_cast<HFONT>(NativeSendMessage(Tools.GetHandle(), WM_GETFONT, 0, 0));
		LOGFONTW LargeDescription{};
		CHECK(GetObjectW(Small, sizeof(LargeDescription), &LargeDescription) == sizeof(LargeDescription));
		LargeDescription.lfHeight = -NativeLength(Tools, 26);
		const auto Large = CreateFontIndirectW(&LargeDescription);
		CHECK(Large);
		if (!Large)
			throw TScenarioFailure{};
		ThemeFontTraceTarget = Tools.GetHandle();
		ThemeFontTraceCount = 0;
		ThemeFontTraceOverflow = false;
		const auto PreviousObserver = TBarTestAccess::ObserveFonts(RecordThemeFont);

		struct TTraceReset
		{
			TToolbarFontObserver Previous;

			~TTraceReset()
			{
				TBarTestAccess::ObserveFonts(Previous);
				ThemeFontTraceTarget = nullptr;
			}
		} TraceReset{ PreviousObserver };

		const auto BeforeHeight = Tools.GetNativeBounds()->Height;
		NativeSendMessage(Tools.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Large), FALSE);
		Tools.AutoSize();
		const auto AfterHeight = Tools.GetNativeBounds()->Height;
		const auto CurrentFont = reinterpret_cast<HFONT>(NativeSendMessage(Tools.GetHandle(), WM_GETFONT, 0, 0));
		const auto LayoutSnapshot = TFormTestAccess::PresentationSession(Root);
		bool AComplete = false, BPending = false;
		for (const auto& Entry : LayoutSnapshot.Roots)
		{
			if (Entry.Identity == Root.GetIdentity())
				AComplete = !Entry.Pending;
			if (Entry.Identity == Other->GetIdentity())
				BPending = Entry.Pending;
			std::printf("CROSS_ROOT_LAYOUT_ROOT id=%llu generation=%llu native_generation=%llu pending=%d held_nodes=%zu\n",
				static_cast<unsigned long long>(Entry.Identity), static_cast<unsigned long long>(Entry.Generation),
				static_cast<unsigned long long>(Entry.NativeGeneration), Entry.Pending, Entry.HeldNodes);
		}
		SIZE Maximum{};
		CHECK(NativeSendMessage(Tools.GetHandle(), TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Maximum)));
		std::printf(
			"CROSS_ROOT_LAYOUT a_complete=%d b_pending=%d eligible=%d session_holds=%u before=%d after=%d maximum=%ld,%ld font_current=%d canonical=%d\n",
			AComplete, BPending, TFormAccess::Eligible(Root), LayoutSnapshot.LayoutHolds, BeforeHeight, AfterHeight, Maximum.cx, Maximum.cy,
			CurrentFont == Large, Tools.GetFont() == AuthoredFont && Tools.GetGeometry() == AuthoredGeometry);
		CHECK(AComplete && BPending && TFormAccess::Eligible(Root) && !TFormAccess::Eligible(*Other) && CurrentFont == Large);
		CHECK(LayoutSnapshot.LayoutHolds == 0);
		CHECK(AfterHeight > BeforeHeight);
		CHECK(Tools.GetFont() == AuthoredFont && Tools.GetGeometry() == AuthoredGeometry);
		for (unsigned I = 0; I < ThemeFontTraceCount; ++I)
		{
			const auto& Entry = ThemeFontTrace[I];
			std::printf(
				"TWO_ROOT_NATIVE_FONT index=%u requested=%p actual=%p read=%d height=%ld weight=%ld face=%ls max_ok=%lld maximum=%ld,%ld buttons=%u,%u\n",
				I, Entry.Requested, Entry.Native, Entry.FontBytes, Entry.Font.lfHeight, Entry.Font.lfWeight, Entry.Font.lfFaceName,
				static_cast<long long>(Entry.MaximumResult), Entry.Maximum.cx, Entry.Maximum.cy, LOWORD(Entry.ButtonSize), HIWORD(Entry.ButtonSize));
		}
		CHECK(!ThemeFontTraceOverflow && ThemeFontTraceCount == 1);
		CHECK(ThemeFontTrace[0].Requested == Large && ThemeFontTrace[0].Native == Large && ThemeFontTrace[0].FontBytes == sizeof(LOGFONTW) &&
			ThemeFontTrace[0].Font.lfHeight == LargeDescription.lfHeight);
		CompleteThemeNotification(*Other);
		const auto BAfter = BPanel.GetNativeBounds()->Width;
		std::printf("CROSS_ROOT_PLAIN_LAYOUT a_assigned=%d b_before=%d b_pending=%d b_after=%d\n", AAssigned, BBefore, BWhilePending, BAfter);
		CHECK(BAfter == NativeLength(BPanel, 71));
		NativeSendMessage(Tools.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Small), FALSE);
		Tools.AutoSize();
		CHECK(DeleteObject(Large));
		CHECK(Probe.Changes == 1 && Peer.Changes == 1 && Probe.Declarations == DeclarationCount + 1);
		CHECK((Probe.LastFlags & TPresentationChangeFlags::Theme) != TPresentationChangeFlags::None);
		CHECK(TNativeThemeTestAccess::View(Probe)->Epoch > BeforeSettings->Epoch);
		CHECK(!TNativeThemeTestAccess::Current(Probe, BeforeSettings) && !TNativeThemeTestAccess::Current(Peer, PeerView));
		CHECK(TNativeThemeTestAccess::View(Probe)->Epoch == TNativeThemeTestAccess::View(Peer)->Epoch);
		CHECK(TNativeThemeTestAccess::View(Probe)->Theme == TNativeThemeTestAccess::View(Peer)->Theme);
		MSG Extra{};
		const auto Completion = TFormTestAccess::DpiCompletionMessageId();
		CHECK(!PeekMessageW(&Extra, Root.GetHandle(), Completion, Completion, PM_NOREMOVE));
		CHECK(!PeekMessageW(&Extra, Other->GetHandle(), Completion, Completion, PM_NOREMOVE));
		const auto Installed = TNativeThemeTestAccess::View(Probe);
		NativeSendMessage(Other->GetHandle(), WM_THEMECHANGED, 0, 0);
		if (Enabled)
			Probe.OnState = [&]
			{
				Probe.Invalidate();
			};
		const auto InstalledPaints = Probe.Paints;
		Print(Probe, Image);
		CHECK(Probe.Paints == InstalledPaints + 1 && !Probe.OnState && TNativeThemeTestAccess::Current(Probe, Installed));
		if (Installed->Theme)
			CHECK(!Installed->Theme->IsCurrent() && Installed->Theme->GetHandle());
		CompleteThemeNotification(*Other);
		CompleteThemeNotification(Root);
		NativeSendMessage(Root.GetHandle(), WM_SYSCOLORCHANGE, 0, 0);
		CompleteThemeNotification(Root);
		CompleteThemeNotification(*Other);
		CHECK(Probe.Changes == 3 && Probe.LastFlags == TPresentationChangeFlags::Colors);
		Print(Probe, Image);
		CHECK(Probe.Text == GetSysColor(COLOR_BTNTEXT) && Probe.Background == GetSysColor(COLOR_BTNFACE));
		auto Design = MakeComponent<TForm>(TConstructionContext(Fixture.Ui(), TConstructionMode::Design()));
		Design->Visible = false;
		auto& Designed = Design->Create<TThemeProjectionProbe>();
		Designed.Parent = Design.get();
		auto& DesignMenu = Design->Create<TMainMenu>();
		auto& DesignSubmenu = DesignMenu.AddItem(TMenuItemKind::Submenu);
		DesignSubmenu.Caption = L"Design menu";
		DesignSubmenu.AddItem(TMenuItemKind::Command).Caption = L"Design command";
		Design->SetMainMenu(TComponentRef<TMainMenu>(DesignMenu));
		const auto MenuIdentity = Design->GetMainMenu().GetIdentity();
		auto& DesignImages = Design->Create<TImageList>();
		auto& DesignTools = Design->Create<TToolBar>();
		DesignTools.Parent = Design.get();
		DesignTools.SetImages(TComponentRef<TImageList>(DesignImages));
		DesignTools.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Design projection");
		Design->Realize();
		const auto Standalone = TNativeThemeTestAccess::View(Designed);
		CHECK(Designed.WithoutWindow > 0 && TNativeThemeTestAccess::Current(Designed, Standalone));
		NativeSendMessage(Design->GetHandle(), WM_THEMECHANGED, 0, 0);
		Print(Designed, Image);
		CHECK(Designed.Paints == 1);
		CompleteThemeNotification(*Design);
		CompleteThemeNotification(Root);
		CompleteThemeNotification(*Other);
		CHECK(Designed.Changes == 1 && !TNativeThemeTestAccess::Current(Designed, Standalone));
		CHECK(!GetMenu(Design->GetHandle()) && !DesignMenu.GetHandle() && Design->GetMainMenu().GetIdentity() == MenuIdentity &&
			DesignMenu.GetItemCount() == 1 && DesignMenu.GetItem(0).GetCaption() == L"Design menu" &&
			DesignMenu.GetItem(0).GetItem(0).GetCaption() == L"Design command" && !Fixture.App().GetLastException());
		CHECK(TNativeThemeTestAccess::View(Designed)->Theme == TNativeThemeTestAccess::View(Probe)->Theme);
		NativeSendMessage(Design->GetHandle(), WM_FONTCHANGE, 0, 0);
		CompleteThemeNotification(*Design);
		CompleteThemeNotification(Root);
		CompleteThemeNotification(*Other);
		CHECK(Designed.Changes == 2 && Designed.LastFlags == TPresentationChangeFlags::Font);
		Designed.SetFont(TExplicitFont{ L"Segoe UI", 768, 400, false, false, false });
		CHECK(Designed.Changes == 3 && !Fixture.App().GetLastException());
		Designed.SetFont(TParentFont{});
		DesignImages.SetDisplaySize({ 24, 24 });
		const auto ImageCohortChanges = Designed.Changes;
		TFormTestAccess::QueueProjectionAtCurrentDpi(*Design);
		CompleteThemeNotification(*Design);
		const auto EmptyImages = DesignImages.AcquireNativeView(*Design->GetWindowDpi());
		CHECK(Designed.Changes == ImageCohortChanges + 1 && Designed.LastFlags == TPresentationChangeFlags::Dpi && !GetMenu(Design->GetHandle()) &&
			!DesignMenu.GetHandle() && Design->GetMainMenu().GetIdentity() == MenuIdentity && !Fixture.App().GetLastException());
		CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(DesignTools.GetHandle(), TB_GETIMAGELIST, 0, 0)) == EmptyImages.GetHandle() &&
			EmptyImages.GetPixelSize() == LogicalToPixels(TLogicalSize{ 24, 24 }, *Design->GetWindowDpi()));
		std::printf(
			"DESIGN_IMAGE_MENU_COHORT theme_completed=1 dpi_completed=1 runtime_menu_absent=1 source_menu_unchanged=1 ordinary_display_write=1 application_error=0\n");
		Design->ReleaseHandle();
		CHECK(!Standalone->Paint->Current);
		auto& Surface = Root.Create<TDesignSurface>();
		Surface.Parent = &Root;
		Surface.Realize();
		Surface.Attach(*Design);
		Surface.RefreshView();
		const auto DesignView = TNativeThemeTestAccess::View(Designed);
		const auto DesignWindow = Designed.GetHandle();
		CHECK(Designed.WithoutWindow > 0 && TNativeThemeTestAccess::Current(Designed, DesignView));
		CHECK(DesignView->Declaration == TNativeThemeTestAccess::View(Probe)->Declaration);
		Print(Designed, Image);
		CHECK(Designed.Paints == 2 && Designed.Text == Probe.Text);
		if (Enabled)
		{
			Designed.Part = INT_MAX;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Surface.RefreshView();
				}));
			CHECK(Surface.IsViewActive() && Designed.GetHandle() == DesignWindow && DesignView->Paint->Current);
			Designed.Part = RP_SPLITTER;
		}
		Surface.RefreshView();
		CHECK(!DesignView->Paint->Current && !TNativeThemeTestAccess::Current(Designed, DesignView));
		Print(Designed, Image);
		CHECK(Designed.Paints == 3);
		Surface.Detach();
		Design.reset();
		if (Enabled)
		{
			unsigned Reports = 0;
			Fixture.App().GetOnDeferredFailure().BindRuntime(Root,
				[&](std::exception_ptr Error, TDeferredFailureSource Source)
				{
					CHECK(Source == TDeferredFailureSource::ControlViews);
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							std::rethrow_exception(Error);
						}));
					++Reports;
				});
			// Deliberately violate the subclass's Invalidate contract to exercise
			// an undefined declaration at an environment refresh, without changing OS settings.
			Probe.Part = INT_MAX;
			NativeSendMessage(Root.GetHandle(), WM_THEMECHANGED, 0, 0);
			CompleteThemeNotification(Root);
			CompleteThemeNotification(*Other);
			CHECK(Reports == 1 && TNativeThemeTestAccess::View(Probe)->Undefined && Probe.HandleAllocated());
			const auto Calls = Probe.States;
			Print(Probe, Image);
			Print(Probe, Image);
			CHECK(Reports == 1 && Probe.States == Calls && Image.Pixel(0, 0) == GetSysColor(COLOR_BTNFACE));
			NativeSendMessage(Root.GetHandle(), WM_SYSCOLORCHANGE, 0, 0);
			CompleteThemeNotification(Root);
			CompleteThemeNotification(*Other);
			CHECK(Reports == 1);
			NativeSendMessage(Root.GetHandle(), WM_THEMECHANGED, 0, 0);
			CompleteThemeNotification(Root);
			CompleteThemeNotification(*Other);
			CHECK(Reports == 2);
			Probe.Part = RP_SPLITTER;
			Probe.Invalidate();
			Fixture.App().GetOnDeferredFailure().Clear();
		}
		// Preparation failures leave the published view and native resources intact.

		Original.reset();
		Retired.reset();
		Other.reset();
		Root.ReleaseHandle();
	}
	const auto ThemeAfter = NativeThemeCounts();
	const auto ColorAfter = NativeColorCounts();
	CHECK(ThemeAfter.Opened - ThemeBefore.Opened == ThemeAfter.Closed - ThemeBefore.Closed);
	CHECK(ColorAfter.Created - ColorBefore.Created == ColorAfter.Destroyed - ColorBefore.Destroyed);
	CHECK(!Fixture.App().GetLastException());
	std::printf(
		"NATIVE_CUSTOM_THEMES preparation=1 state_at_paint=1 default_dc=1 grid_profile=1 reentrant_state=1 retire=1 session_cohort=1 coalesced=1 installed_paint=1 standalone_design=1 design_candidate=1 deferred_classic=1 balanced=1\n");
}
