unsigned TestAccessibleToolbarPresentation(TToolBar& Bar)
{
	using Microsoft::WRL::ComPtr;
	TToolbarAccessibleBoundary Boundary("visible-toolbar-presentation");
	CHECK(IsWindowVisible(Bar.GetHandle()));
	const auto Count = Bar.GetItemCount(), Pending = Detail::TNativeAccessibilityTestAccess::PendingCommands(Bar);
	const auto Geometry = Bar.GetGeometry();
	auto Raw = NativeAccessibleRaw(Bar);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Root) == S_OK && Raw.As(&Legacy) == S_OK);
	RECT Client{};
	POINT Origin{};
	CHECK(GetClientRect(Bar.GetHandle(), &Client) && ClientToScreen(Bar.GetHandle(), &Origin));
	std::vector<RECT> Rects;
	unsigned Positive = 0, Groups = 0;
	const auto CheckBounds = [](IRawElementProviderFragment& Item, const RECT& Expected)
	{
		UiaRect Actual{};
		CHECK(Item.get_BoundingRectangle(&Actual) == S_OK);
		CHECK(Actual.left == Expected.left && Actual.top == Expected.top && Actual.width == Expected.right - Expected.left &&
			Actual.height == Expected.bottom - Expected.top);
	};
	const auto CheckHit = [&](IRawElementProviderFragment& Item, const RECT& R)
	{
		const POINT P{ R.left + (R.right - R.left) / 2, R.top + (R.bottom - R.top) / 2 };
		ComPtr<IRawElementProviderFragment> Hit;
		ComPtr<IUnknown> Expected, Actual;
		CHECK(Item.QueryInterface(IID_PPV_ARGS(&Expected)) == S_OK);
		CHECK(Root->ElementProviderFromPoint(P.x, P.y, &Hit) == S_OK && Hit);
		CHECK(Hit && Hit.As(&Actual) == S_OK && Actual == Expected);
		VARIANT Value{};
		CHECK(Legacy->accHitTest(P.x, P.y, &Value) == S_OK && Value.vt == VT_DISPATCH && Value.pdispVal);
		Actual.Reset();
		if (Value.vt == VT_DISPATCH && Value.pdispVal)
			CHECK(Value.pdispVal->QueryInterface(IID_PPV_ARGS(&Actual)) == S_OK && Actual == Expected);
		VariantClear(&Value);
	};
	auto Peer = Detail::TAccessibilityAccess::Create(Bar);
	const auto Children = Peer->Children(0);
	std::size_t Index = 0;
	for (std::size_t C = 0; C < Children.size(); ++C)
	{
		auto Child = ToolbarChild(*Raw.Get(), C);
		ComPtr<IRawElementProviderFragment> Fragment;
		CHECK(Child.As(&Fragment) == S_OK);
		const bool Group = Children[C].Owner.Get() == &Bar && Children[C].Part;
		const auto Members = Group ? Peer->Children(Children[C].Part) : std::vector<TAccessibleReference>{ Children[C] };
		RECT Union{};
		for (std::size_t M = 0; M < Members.size(); ++M, ++Index)
		{
			CHECK(Index < Count && Members[M].Owner.Get() == &Bar.GetItem(Index));
			const auto B = Bar.GetItemRect(Index).value();
			RECT R{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height }, Visible{};
			IntersectRect(&Visible, &R, &Client);
			if (!IsRectEmpty(&Visible))
				OffsetRect(&Visible, Origin.x, Origin.y);
			Rects.push_back(Visible);
			auto Item = Group ? ToolbarChild(*Child.Get(), M) : Child;
			ComPtr<IRawElementProviderFragment> Member;
			CHECK(Item.As(&Member) == S_OK);
			CheckBounds(*Member.Get(), Visible);
			if (!IsRectEmpty(&Visible))
			{
				++Positive;
				CheckHit(*Member.Get(), Visible);
				RECT Next{};
				UnionRect(&Next, &Union, &Visible);
				Union = Next;
			}
		}
		if (Group)
		{
			++Groups;
			CheckBounds(*Fragment.Get(), Union);
			CHECK(!IsRectEmpty(&Union));
		}
	}
	CHECK(Index == Count && Positive > 0);
	bool Gap = false;
	for (LONG Y = Client.top; Y < Client.bottom && !Gap; ++Y)
		for (LONG X = Client.left; X < Client.right && !Gap; ++X)
		{
			const POINT P{ X + Origin.x, Y + Origin.y };
			if (std::any_of(Rects.begin(), Rects.end(),
					[&](const RECT& R)
					{
						return PtInRect(&R, P) != FALSE;
					}))
				continue;
			ComPtr<IRawElementProviderFragment> Hit;
			ComPtr<IUnknown> Expected, Actual;
			CHECK(Raw.As(&Expected) == S_OK && Root->ElementProviderFromPoint(P.x, P.y, &Hit) == S_OK && Hit);
			CHECK(Hit && Hit.As(&Actual) == S_OK && Actual == Expected);
			VARIANT Value{};
			CHECK(Legacy->accHitTest(P.x, P.y, &Value) == S_OK && Value.vt == VT_I4 && Value.lVal == CHILDID_SELF);
			VariantClear(&Value);
			Gap = true;
		}
	CHECK(Bar.GetItemCount() == Count && Bar.GetGeometry() == Geometry && Detail::TNativeAccessibilityTestAccess::PendingCommands(Bar) == Pending);
	std::printf("ACCESSIBILITY_TOOLBAR_VISIBLE items=%zu groups=%u positive=%u exact_bounds=1 root_scoped_hit=1 msaa_hit=1 gap=%d dpi=%u\n", Count,
		Groups, Positive, Gap, GetDpiForWindow(Bar.GetHandle()));
	return Groups;
}

void TestAccessibleToolbarGroupedPresentation(TToolBar& Existing)
{
	TestAccessibleToolbarPresentation(Existing);
	auto& Parent = *Existing.GetParent();
	auto& Bar = Parent.Create<TToolBar>();
	Bar.Parent = &Parent;
	Bar.Align = TAlign::None;
	Bar.SetGeometry(TChildGeometry{ { 10, 100 }, 400, 32 });
	Bar.SetShowCaptions(true);
	Bar.AddItem(TToolBarButtonStyle::CheckGroup).SetLocalCaption(L"First group member");
	Bar.AddItem(TToolBarButtonStyle::CheckGroup).SetLocalCaption(L"Second group member");
	Bar.Realize();
	CHECK(TestAccessibleToolbarPresentation(Bar) == 1);
	const auto Window = Bar.GetHandle();
	const TComponentRef<TToolBar> Weak(Bar);
	Parent.Erase(Bar);
	CHECK(!Weak && !IsWindow(Window));
}
