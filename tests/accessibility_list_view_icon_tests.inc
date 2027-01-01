void AccessibilityListViewIconScroll()
{
	using N = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleListViewTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 180, 90 });
	List.SetStyle(TListViewStyle::Icon);
	std::vector<TListViewItem> Rows;
	Rows.reserve(80);
	for (unsigned I = 0; I < 80; ++I)
		Rows.push_back({ std::to_string(I), L"Icon " + std::to_wstring(I), "", {} });
	List.SetItems(TListItemCollection(Rows));
	RealizeHost(Root, TDesktopPolicy::Hidden);

	const auto Window = List.GetHandle(), Focus = GetFocus();
	auto Raw = NativeAccessibleRaw(List);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	BOOL H = FALSE, V = FALSE;
	CHECK(Scroll->get_HorizontallyScrollable(&H) == S_OK && Scroll->get_VerticallyScrollable(&V) == S_OK);
	CHECK(H || V);
	const auto Info = [&](int Axis, const char* Phase)
	{
		SCROLLINFO S{ sizeof(S), SIF_RANGE | SIF_PAGE | SIF_POS };
		CHECK(GetScrollInfo(Window, Axis, &S));
		std::printf("ACCESSIBILITY_LISTVIEW_ICON_SCROLL_NATIVE phase=%s axis=%d min=%d max=%d page=%u pos=%d style=%llx\n", Phase, Axis, S.nMin,
			S.nMax, S.nPage, S.nPos, static_cast<unsigned long long>(GetWindowLongPtrW(Window, GWL_STYLE)));
		return S;
	};
	for (const int Percent : { 25, 100, 0 })
	{
		std::array<int, 2> Expected{};
		for (unsigned Axis = 0; Axis < 2; ++Axis)
			if (Axis ? V : H)
			{
				const auto S = Info(Axis ? SB_VERT : SB_HORZ, "before");
				const auto Last = static_cast<std::int64_t>(S.nMax) - std::max<std::int64_t>(S.nPage, 1) + 1;
				Expected[Axis] = S.nMin + static_cast<int>(std::llround((Last - static_cast<double>(S.nMin)) * Percent / 100.0));
			}
		CHECK(Scroll->SetScrollPercent(H ? Percent : -1, V ? Percent : -1) == S_OK);
		DrainAccessibleSourceCommands();
		for (unsigned Axis = 0; Axis < 2; ++Axis)
			if (Axis ? V : H)
			{
				const auto S = Info(Axis ? SB_VERT : SB_HORZ, "after");
				std::printf(
					"ACCESSIBILITY_LISTVIEW_ICON_SCROLL_EXPECT percent=%d axis=%u expected=%d actual=%d\n", Percent, Axis, Expected[Axis], S.nPos);
				CHECK(S.nPos == Expected[Axis]);
			}
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
	CHECK(!N::PendingCommands(List) && GetFocus() == Focus);
	std::puts("ACCESSIBILITY_LISTVIEW_ICON_SCROLL native_pixels=1 exact_percent=1 no_focus=1");
}
