void PageRequire(bool Value, const char* What)
{
	CHECK(Value);
	if (!Value)
	{
		std::printf("7L_PAGE_GEOMETRY_FAILURE %s\n", What);
		throw TScenarioFailure{};
	}
}

TPixelBounds PageNativeBounds(TWinControl& C)
{
	RECT R{};
	PageRequire(GetWindowRect(C.GetHandle(), &R) != FALSE, "native bounds read");
	SetLastError(0);
	PageRequire(MapWindowPoints(nullptr, C.GetParent()->GetHandle(), reinterpret_cast<POINT*>(&R), 2) != 0 || !GetLastError(), "native bounds map");
	return { R.left, R.top, R.right - R.left, R.bottom - R.top };
}

void PageDisplayOracle(TPageControl& C)
{
	PageNativeVisibility(C);
	RECT Body{};
	PageRequire(GetClientRect(C.GetHandle(), &Body) != FALSE, "page client read");
	NativeSendMessage(C.GetHandle(), TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&Body));
	const TPixelBounds Expected{ Body.left, Body.top, Body.right - Body.left, Body.bottom - Body.top };
	for (std::size_t I = 0; I < C.GetPageCount(); ++I)
	{
		auto& P = C.GetPage(I);
		PageRequire(P.GetNativeBounds().value() == Expected && PageNativeBounds(P) == Expected, "exact managed display rectangle");
	}
}
