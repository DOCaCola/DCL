void TestAccessibleStatusBarPresentation(TStatusBar& Bar)
{
	using Microsoft::WRL::ComPtr;
	TStatusNativeBoundary Boundary("visible-status-presentation");
	CHECK(IsWindowVisible(Bar.GetHandle()));
	const auto Panels = Bar.GetPanels();
	const auto Geometry = Bar.GetGeometry();
	const auto Pending = Detail::TNativeAccessibilityTestAccess::PendingCommands(Bar);
	auto Raw = NativeAccessibleRaw(Bar);
	ComPtr<IRawElementProviderFragment> Fragment;
	ComPtr<IRawElementProviderFragmentRoot> Root;
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Fragment) == S_OK && Raw.As(&Root) == S_OK && Raw.As(&Legacy) == S_OK);
	if (!Fragment || !Root || !Legacy)
		throw TScenarioFailure{};
	ComPtr<IUnknown> RootIdentity;
	CHECK(Raw.As(&RootIdentity) == S_OK);
	RECT Client{};
	POINT Origin{};
	CHECK(GetClientRect(Bar.GetHandle(), &Client) && ClientToScreen(Bar.GetHandle(), &Origin));
	std::vector<RECT> PartRects;
	ComPtr<IRawElementProviderFragment> Slot;
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Slot) == S_OK && Slot);
	unsigned Positive = 0;
	for (std::size_t I = 0; I < Panels.GetCount(); ++I)
	{
		CHECK(Slot);
		if (!Slot)
			throw TScenarioFailure{};
		const auto Native = Bar.GetPanelRect(I).value();
		RECT Part{ Native.Left, Native.Top, Native.Left + Native.Width, Native.Top + Native.Height }, Visible{};
		IntersectRect(&Visible, &Part, &Client);
		OffsetRect(&Visible, Origin.x, Origin.y);
		PartRects.push_back(Visible);
		UiaRect Actual{};
		CHECK(Slot->get_BoundingRectangle(&Actual) == S_OK);
		if (IsRectEmpty(&Visible))
			CHECK(Actual.left == 0 && Actual.top == 0 && Actual.width == 0 && Actual.height == 0);
		else
		{
			++Positive;
			CHECK(Actual.left == Visible.left && Actual.top == Visible.top && Actual.width == Visible.right - Visible.left &&
				Actual.height == Visible.bottom - Visible.top);
			const POINT Point{ Visible.left + (Visible.right - Visible.left) / 2, Visible.top + (Visible.bottom - Visible.top) / 2 };
			ComPtr<IRawElementProviderFragment> Hit;
			CHECK(Root->ElementProviderFromPoint(Point.x, Point.y, &Hit) == S_OK && Hit);
			if (!Hit)
				throw TScenarioFailure{};
			ComPtr<IUnknown> ExpectedIdentity, HitIdentity;
			CHECK(Slot.As(&ExpectedIdentity) == S_OK && Hit.As(&HitIdentity) == S_OK && HitIdentity == ExpectedIdentity);
			VARIANT Msaa{};
			CHECK(Legacy->accHitTest(Point.x, Point.y, &Msaa) == S_OK && Msaa.vt == VT_DISPATCH && Msaa.pdispVal);
			if (Msaa.vt == VT_DISPATCH && Msaa.pdispVal)
			{
				ComPtr<IUnknown> MsaaIdentity;
				CHECK(Msaa.pdispVal->QueryInterface(IID_PPV_ARGS(&MsaaIdentity)) == S_OK && MsaaIdentity == ExpectedIdentity);
			}
			VariantClear(&Msaa);
		}
		ComPtr<IRawElementProviderFragment> Next;
		CHECK(Slot->Navigate(NavigateDirection_NextSibling, &Next) == S_OK);
		Slot = Next;
	}
	CHECK(!Slot && Positive > 0);
	const auto RootHit = [&](POINT Point)
	{
		ComPtr<IRawElementProviderFragment> Hit;
		CHECK(Root->ElementProviderFromPoint(Point.x, Point.y, &Hit) == S_OK && Hit);
		if (!Hit)
			throw TScenarioFailure{};
		ComPtr<IUnknown> HitIdentity;
		CHECK(Hit.As(&HitIdentity) == S_OK && HitIdentity == RootIdentity);
		VARIANT Msaa{};
		CHECK(Legacy->accHitTest(Point.x, Point.y, &Msaa) == S_OK && Msaa.vt == VT_I4 && Msaa.lVal == CHILDID_SELF);
		VariantClear(&Msaa);
	};
	bool Gap = false;
	for (const auto Point : std::array<POINT, 4>{ { Origin, { Origin.x + Client.right - 1, Origin.y }, { Origin.x, Origin.y + Client.bottom - 1 },
			 { Origin.x + Client.right - 1, Origin.y + Client.bottom - 1 } } })
	{
		if (std::none_of(PartRects.begin(), PartRects.end(),
				[&](const auto& R)
				{
					return PtInRect(&R, Point) != FALSE;
				}))
		{
			RootHit(Point);
			Gap = true;
			break;
		}
	}
	const POINT Grip{ Origin.x + Client.right - 1, Origin.y + Client.bottom - 1 };
	const auto NativeHit = NativeSendMessage(Bar.GetHandle(), WM_NCHITTEST, 0, MAKELPARAM(Grip.x, Grip.y));
	const bool HasGrip = NativeHit == HTBOTTOMRIGHT || NativeHit == HTBOTTOMLEFT;
	if (HasGrip)
		RootHit(Grip);
	ComPtr<IRawElementProviderFragment> Focus;
	CHECK(Root->GetFocus(&Focus) == S_OK && !Focus);
	CHECK(Bar.GetPanels() == Panels && Bar.GetGeometry() == Geometry && Detail::TNativeAccessibilityTestAccess::PendingCommands(Bar) == Pending);
	std::printf("ACCESSIBILITY_STATUSBAR_VISIBLE slots=%zu exact_bounds=1 root_hit=1 msaa_hit=1 gap=%d grip=%d no_focus=1 query_quiet=1 dpi=%u\n",
		Panels.GetCount(), Gap, HasGrip, GetDpiForWindow(Bar.GetHandle()));
}
