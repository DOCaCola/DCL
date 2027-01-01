struct TAccessibleListViewCallbackFailure final : std::logic_error
{
	const TListView* Owner;
	unsigned Token;

	TAccessibleListViewCallbackFailure(const TListView* Source, unsigned Value)
		: std::logic_error("ListView planning callback failure")
		, Owner(Source)
		, Token(Value)
	{
	}
};

struct TAccessibleListViewScrollMessages
{
	unsigned Horizontal = 0, Vertical = 0, Pixels = 0, Ensure = 0;
	TListView* Owner = nullptr;
	TImageList* Images = nullptr;
	unsigned Change = 0;
	bool Transparent = false;
	unsigned Token = 0;
	bool Captured = false;
	unsigned EnableTransitions = 0;
	bool Armed = false, Fired = false;
	std::exception_ptr Error;

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TAccessibleListViewScrollMessages*>(Data);
		if (Message == LVM_GETTOPINDEX && S.Armed)
		{
			S.Armed = false;
			S.Fired = true;
			try
			{
				if (S.Change == 1)
				{
					S.Transparent = !S.Transparent;
					if (S.Transparent)
						S.Images->ReplacePng(0, std::as_bytes(std::span(PngFixtures::Transparent)));
					else
						S.Images->ReplacePng(0, std::as_bytes(std::span(PngFixtures::Rgba)));
				}
				else
				{
					S.Owner->SetEnabled(false);
					S.EnableTransitions += !S.Owner->GetEnabled();
					S.Owner->SetEnabled(true);
					S.EnableTransitions += S.Owner->GetEnabled();
				}
				if (S.Change == 2)
					Detail::ApplicationCallback(
						[&]
						{
							throw TAccessibleListViewCallbackFailure(S.Owner, S.Token);
						});
			}
			catch (const TAccessibleListViewCallbackFailure&)
			{
				S.Captured = Detail::TCallbackFailureScope::Capture(std::current_exception());
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
		if (Message == WM_HSCROLL)
			++S.Horizontal;
		if (Message == WM_VSCROLL)
			++S.Vertical;
		if (Message == LVM_SCROLL)
			++S.Pixels;
		if (Message == LVM_ENSUREVISIBLE)
			++S.Ensure;
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

void AccessibilityListViewScroll()
{
	using Microsoft::WRL::ComPtr;
	using N = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleListViewTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 180, 90 });
	std::vector<TListViewItem> Rows;
	Rows.reserve(80);
	for (unsigned I = 0; I < 80; ++I)
		Rows.push_back({ std::to_string(I), L"Row " + std::to_wstring(I), "", {}, { L"Detail" } });
	List.SetData(
		TListColumnCollection(std::array{ TListViewColumn{ L"Name", 320 }, TListViewColumn{ L"Details", 260 } }), TListItemCollection(Rows), {});
	List.SetCurrentSelection({ { "0" }, "0", "0" });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const auto Window = List.GetHandle();
	const TDesktopBoundary Desktop("list-view-scale");
	auto Raw = NativeAccessibleRaw(List);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	TAccessibleListViewScrollMessages Messages;
	Messages.Owner = &List;
	CHECK(SetWindowSubclass(Window, TAccessibleListViewScrollMessages::Hook, 0x7C1, reinterpret_cast<DWORD_PTR>(&Messages)));
	const auto Info = [&](int Axis, const char* Phase)
	{
		SCROLLINFO S{ sizeof(S), SIF_RANGE | SIF_PAGE | SIF_POS };
		CHECK(GetScrollInfo(Window, Axis, &S));
		std::printf("ACCESSIBILITY_LISTVIEW_SCROLL_NATIVE phase=%s axis=%d min=%d max=%d page=%u pos=%d style=%llx\n", Phase, Axis, S.nMin, S.nMax,
			S.nPage, S.nPos, static_cast<unsigned long long>(GetWindowLongPtrW(Window, GWL_STYLE)));
		return S;
	};
	const auto Position = [](const SCROLLINFO& S, int Percent)
	{
		const auto Last = static_cast<std::int64_t>(S.nMax) - std::max<std::int64_t>(S.nPage, 1) + 1;
		return S.nMin + static_cast<int>(std::llround((Last - static_cast<double>(S.nMin)) * Percent / 100.0));
	};
	BOOL H = FALSE, V = FALSE;
	CHECK(Scroll->get_HorizontallyScrollable(&H) == S_OK && H);
	CHECK(Scroll->get_VerticallyScrollable(&V) == S_OK && V);
	CHECK(Scroll->SetScrollPercent(50, std::numeric_limits<double>::quiet_NaN()) == E_INVALIDARG);
	CHECK(Scroll->SetScrollPercent(-2, 50) == E_INVALIDARG && Scroll->SetScrollPercent(101, 50) == E_INVALIDARG);
	CHECK(Scroll->Scroll(static_cast<ScrollAmount>(99), ScrollAmount_NoAmount) == E_INVALIDARG);
	CHECK(!N::PendingCommands(List) && !Messages.Horizontal && !Messages.Vertical && !Messages.Pixels);
	CHECK(Scroll->SetScrollPercent(-1, -1) == S_OK && Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_NoAmount) == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Messages.Horizontal && !Messages.Vertical && !Messages.Pixels);
	unsigned Changes = 0;
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	const auto Selection = List.GetCurrentSelection();
	for (const int Percent : { 25, 100, 0 })
	{
		const auto BeforeH = Info(SB_HORZ, "before"), BeforeV = Info(SB_VERT, "before");
		CHECK(Scroll->SetScrollPercent(Percent, Percent) == S_OK);
		CHECK(Info(SB_HORZ, "queued").nPos == BeforeH.nPos && Info(SB_VERT, "queued").nPos == BeforeV.nPos);
		DrainAccessibleSourceCommands();
		const auto ActualH = Info(SB_HORZ, "after"), ActualV = Info(SB_VERT, "after");
		std::printf("ACCESSIBILITY_LISTVIEW_SCROLL_EXPECT percent=%d horizontal=%d vertical=%d\n", Percent, Position(BeforeH, Percent),
			Position(BeforeV, Percent));
		CHECK(ActualH.nPos == Position(BeforeH, Percent) && ActualV.nPos == Position(BeforeV, Percent));
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
	CHECK(Scroll->Scroll(ScrollAmount_SmallIncrement, ScrollAmount_SmallIncrement) == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Info(SB_HORZ, "line").nPos > 0 && Info(SB_VERT, "line").nPos == 1);
	const auto Small = Info(SB_VERT, "line").nPos;
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_LargeIncrement) == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Info(SB_VERT, "page").nPos > Small);
	CHECK(Scroll->SetScrollPercent(100, 100) == S_OK);
	DrainAccessibleSourceCommands();
	const auto EndH = Info(SB_HORZ, "end"), EndV = Info(SB_VERT, "end");
	CHECK(Scroll->Scroll(ScrollAmount_LargeIncrement, ScrollAmount_SmallIncrement) == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Info(SB_HORZ, "saturated").nPos == EndH.nPos && Info(SB_VERT, "saturated").nPos == EndV.nPos);
	auto First = AccessibleListViewRow(*Raw.Get(), 0);
	ComPtr<IRawElementProviderSimple> FirstRaw;
	CHECK(First.As(&FirstRaw) == S_OK);
	auto Ensure = NativeAccessiblePattern<IScrollItemProvider>(*FirstRaw.Get(), UIA_ScrollItemPatternId);
	CHECK(Ensure->ScrollIntoView() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Info(SB_VERT, "ensure").nPos == 0 && Messages.Ensure == 1);
	auto& Images = Root.Create<TImageList>();
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	List.SetSmallImages(TComponentRef<TImageList>(Images));
	Messages.Images = &Images;
	for (unsigned Change = 0; Change < 3; ++Change)
		for (unsigned Phase = 0; Phase < 2; ++Phase)
		{
			const auto Writes = Messages.Horizontal + Messages.Vertical + Messages.Pixels;
			const auto Before = Detail::TFormTestAccess::NativeInputGeneration(List), Native = Detail::TFormTestAccess::NativeWindowGeneration(List);
#ifdef DCL_RUNTIME_INSTRUMENTED
			const auto Counters = Detail::TFormTestAccess::WidgetInputCounters(List);
#endif
			Messages.Change = Change;
			Messages.Armed = Phase == 0;
			Messages.Fired = false;
			Messages.Captured = false;
			Messages.EnableTransitions = 0;
			Messages.Token = 0x7C100u + Phase;
			HRESULT Code = S_OK;
			bool Original = false;
			const TAccessibleRequest Request{ 0, TAccessibleOperation::SetScrollPercent, TAccessibleScrollPercent{ -1, 50 } };
			if (Change == 2)
			{
				Messages.Armed = true;
				try
				{
					if (Phase == 0)
						Detail::TListViewAccessibilityAccess::ValidateRequest(List, Request);
					else
						Detail::TListViewAccessibilityAccess::Execute(List, Request);
				}
				catch (const TAccessibleListViewCallbackFailure& E)
				{
					Original = typeid(E) == typeid(TAccessibleListViewCallbackFailure) && E.Owner == &List && E.Token == Messages.Token &&
						std::string_view(E.what()) == "ListView planning callback failure";
				}
				CHECK(Original && Messages.Captured);
			}
			else
			{
				Code = Scroll->SetScrollPercent(-1, 50);
				if (Phase == 0)
					CHECK(Code == UIA_E_ELEMENTNOTAVAILABLE && !N::PendingCommands(List));
				else
				{
					CHECK(Code == S_OK && N::PendingCommands(List) == 1);
					Messages.Armed = true;
					DrainAccessibleSourceCommands();
				}
			}
			const auto After = Detail::TFormTestAccess::NativeInputGeneration(List);
			CHECK(List.GetEnabled() && List.GetHandle() == Window && Detail::TFormTestAccess::NativeWindowGeneration(List) == Native);
			CHECK(Change == 1 ? After == Before && !Messages.EnableTransitions : After > Before && Messages.EnableTransitions == 2);
#ifdef DCL_RUNTIME_INSTRUMENTED
			const auto Current = Detail::TFormTestAccess::WidgetInputCounters(List);
			CHECK(Current[0] > Counters[0] && (Change == 1 ? Current[1] == Counters[1] : Current[1] > Counters[1]));
			std::printf("ACCESSIBILITY_LISTVIEW_SCROLL_CONTENT change=%u phase=%u content=%llu/%llu meaning=%llu/%llu%c", Change, Phase, Counters[0],
				Current[0], Counters[1], Current[1], 10);
#endif
			std::printf(
				"ACCESSIBILITY_LISTVIEW_SCROLL_REENTRY change=%u phase=%u hr=%08lx fired=%d writes_before=%u writes_after=%u pending=%zu meaning=%llu/%llu enable_transitions=%u original_error=%d%c",
				Change, Phase, static_cast<unsigned long>(Code), Messages.Fired, Writes, Messages.Horizontal + Messages.Vertical + Messages.Pixels,
				N::PendingCommands(List), Before, After, Messages.EnableTransitions, Original, 10);
			CHECK(Messages.Fired && !Messages.Error && !Messages.Armed && !N::PendingCommands(List) &&
				Writes == Messages.Horizontal + Messages.Vertical + Messages.Pixels && Info(SB_VERT, "reentry").nPos == 0);
			CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		}
	Messages.Change = 1;
	CHECK(Scroll->SetScrollPercent(-1, 50) == S_OK && N::PendingCommands(List) == 1);
	const auto Meaning = Detail::TFormTestAccess::NativeInputGeneration(List);
	Images.ReplacePng(0, std::as_bytes(std::span(PngFixtures::Transparent)));
	CHECK(Detail::TFormTestAccess::NativeInputGeneration(List) == Meaning && N::PendingCommands(List) == 1);
	DrainAccessibleSourceCommands();
	CHECK(Info(SB_VERT, "display-queued").nPos > 0 && !N::PendingCommands(List));
	CHECK(Scroll->SetScrollPercent(-1, 0) == S_OK);
	DrainAccessibleSourceCommands();
	std::puts("ACCESSIBILITY_LISTVIEW_SCROLL_SUPERSESSION semantic_aba=2 display_measurement=2 queued_display_preserved=1 original_callback=2");
	CHECK(Desktop.UnchangedFocus() && List.GetCurrentSelection() == Selection && !Changes);
	CHECK(RemoveWindowSubclass(Window, TAccessibleListViewScrollMessages::Hook, 0x7C1));
	List.SetItems({});
	Raw = NativeAccessibleRaw(List);
	Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	CHECK(Scroll->get_VerticallyScrollable(&V) == S_OK && !V);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) == UIA_E_INVALIDOPERATION);
	CHECK(Scroll->SetScrollPercent(-1, 50) == UIA_E_INVALIDOPERATION && !N::PendingCommands(List));
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_LISTVIEW_SCROLL report_rows=1 both_axes=1 exact_percent=1 invalid_preflight=1 native_amounts=1 endpoint_saturation=1 ensure_visible=1 getter_aba_drop=1 no_selection_or_focus=1 empty_refused=1");
}
