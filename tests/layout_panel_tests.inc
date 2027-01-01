void FlowPanelLayout()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Flow = Root.Create<TFlowPanel>();
	Flow.SetGeometry(TChildGeometry{ { 0, 0 }, 100, 90 });
	Flow.BevelOuter = TPanelBevel::Raised;
	Flow.Parent = &Root;
	auto& A = Root.Create<TPanel>();
	A.SetGeometry(TChildGeometry{ { 0, 0 }, 57, 18 });
	A.SetMargins({ 2, 3, 4, 5 });
	A.AlignWithMargins = true;
	A.Parent = &Flow;
	auto& B = Root.Create<TPanel>();
	B.SetGeometry(TChildGeometry{ { 0, 0 }, 48, 22 });
	B.Parent = &Flow;
	Root.Realize();
	const auto Dpi = *Flow.GetWindowDpi();
	const auto Px = [&](int V)
	{
		return LogicalToPixels(TLogicalSize{ V, 0 }, Dpi).Width;
	};
	// The raised outer bevel insets the flow area by one bevel width.
	const int Inset = Px(Flow.BevelWidth);
	CHECK(A.GetNativeBounds()->Left == Inset + Px(2));
	CHECK(B.GetNativeBounds()->Top == Inset + Px(3) + Px(18) + Px(5));
	Flow.AutoWrap = false;
	CHECK(B.GetNativeBounds()->Left == Inset + Px(2) + Px(57) + Px(4));
	Flow.FlowStyle = TFlowStyle::BottomTopRightLeft;
	CHECK(B.GetNativeBounds()->Top < A.GetNativeBounds()->Top);
	A.Visible = false;
	CHECK(B.GetNativeBounds()->Top == Px(90) - Inset - Px(22));
	Flow.BevelOuter = TPanelBevel::None;
	CHECK(B.GetNativeBounds()->Top == Px(90) - Px(22));
	Flow.BevelInner = TPanelBevel::Lowered;
	Flow.BevelWidth = 3;
	CHECK(B.GetNativeBounds()->Top == Px(90) - Px(3) - Px(22));
}

void GridPanelLayout()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Grid = Root.Create<TGridPanel>();
	Grid.Parent = &Root;
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 240, 150 });
	Grid.SetColumnCollection(TGridTracks(std::array{ TGridTrack{ TGridSizeStyle::Absolute, 40 }, TGridTrack{} }));
	Grid.SetRowCollection(TGridTracks(std::array{ TGridTrack{ TGridSizeStyle::Auto, 0 }, TGridTrack{} }));
	auto& A = Root.Create<TPanel>();
	A.SetGeometry(TChildGeometry{ { 0, 0 }, 20, 30 });
	A.Parent = &Grid;
	auto& B = Root.Create<TPanel>();
	B.Parent = &Grid;
	B.Align = TAlign::Client;
	Grid.SetCell(B, { 0, 1, 2, 1 });
	Root.Realize();
	const auto Point = LogicalToPixels(TLogicalPoint{ 41, 31 }, *Grid.GetWindowDpi());
	CHECK((Grid.CellAt(Point) == TGridCell{ 1, 1, 1, 1 }));
	CHECK(*B.GetNativeBounds() == Grid.CellBounds(Grid.GetCell(B)));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Grid.SetCell(A, { 0, 1 });
		}));
	auto& C = Root.Create<TPanel>();
	C.Parent = &Grid;
	auto& D = Root.Create<TPanel>();
	Grid.ExpandStyle = TGridExpandStyle::FixedSize;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			D.Parent = &Grid;
		}));
	Grid.ExpandStyle = TGridExpandStyle::AddColumns;
	D.Parent = &Grid;
	CHECK((Grid.GetColumnCollection().GetCount() == 3 && Grid.GetCell(D) == TGridCell{ 2, 0 }));
}

int CategoryHeaderFocus()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Group = Form.Create<TCategoryPanelGroup>();
	Group.Parent = &Form;
	Group.Align = TAlign::Client;
	auto& Panel = Form.Create<TCategoryPanel>();
	Panel.Parent = &Group;
	auto& Other = Form.Create<TButton>();
	Other.Parent = &Panel;
	Form.Show();
	const auto Original = Lease.App().GetColorMode();
	for (const auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		const auto Window = Panel.GetHandle();
		const auto Scale = [&](int Value)
		{
			return MulDiv(Value, GetDpiForWindow(Window), 96);
		};
		RECT Bounds{};
		GetWindowRect(Window, &Bounds);
		const int Width = Bounds.right - Bounds.left;
		const int Height = Scale(Group.GetHeaderHeight());
		const RECT Focus{ Scale(2), Scale(2), Width - Scale(4), Height - Scale(3) };
		TPaintedMemoryDc Plain(Width, Height), Active(Width, Height), After(Width, Height);
		auto Render = [&](TPaintedMemoryDc& Image)
		{
			Image.Fill(RGB(0, 0, 0));
			NativeSendMessage(Window, WM_PRINT, reinterpret_cast<WPARAM>(Image.Get()), PRF_NONCLIENT);
		};
		SetFocus(Other.GetHandle());
		Panel.Caption = L"";
		Render(After);
		Panel.Caption = L"Updates";
		UpdateWindow(Window);
		Render(Plain);
		CHECK(!Plain.Equals(After));
		// Only the interior of the cue may contain caption ink.
		CHECK(BitBlt(After.Get(), Focus.left + 1, Focus.top + 1, Focus.right - Focus.left - 2, Focus.bottom - Focus.top - 2, Plain.Get(),
			Focus.left + 1, Focus.top + 1, SRCCOPY));
		CHECK(Plain.Equals(After));
		unsigned Paints = 0;
		CHECK(SetWindowSubclass(Window, CountFramePaint, 1, reinterpret_cast<DWORD_PTR>(&Paints)));
		SetFocus(Window);
		UpdateWindow(Window);
		CHECK(GetFocus() == Window && Paints > 0);
		Render(Active);
		Paints = 0;
		SetFocus(Other.GetHandle());
		UpdateWindow(Window);
		CHECK(GetFocus() == Other.GetHandle() && Paints > 0);
		CHECK(RemoveWindowSubclass(Window, CountFramePaint, 1));
		Render(After);
		CHECK(After.Equals(Plain));
		SetTextColor(Plain.Get(), SystemColor(COLOR_BTNTEXT));
		CHECK(DrawFocusRect(Plain.Get(), &Focus));
		CHECK(Active.Equals(Plain));
	}
	Lease.App().SetColorMode(Original);
	return 0;
}

void CategoryPanelLayout()
{
	OnPrivateDesktop(CategoryHeaderFocus);
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Group = Root.Create<TCategoryPanelGroup>();
	Group.SetAlign(TAlign::None);
	Group.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 100 });
	Group.Parent = &Root;
	auto& First = Root.Create<TCategoryPanel>();
	First.Caption = L"First category";
	First.Parent = &Group;
	auto& Second = Root.Create<TCategoryPanel>();
	Second.Parent = &Group;
	auto& Button = Root.Create<TButton>();
	Button.Parent = &First;
	Root.Realize();
	const auto Dpi = *Group.GetWindowDpi();
	const auto Height = [&](int V)
	{
		return LogicalToPixels(TLogicalSize{ 0, V }, Dpi).Height;
	};
	CHECK(Group.GetScrollExtent().Height >= 400 && Second.GetNativeBounds()->Top == Height(200));
	auto& Images = Root.Create<TImageList>();
	Group.SetImages(TComponentRef<TImageList>(Images));
	First.ExpandedImageIndex = 0;
	First.CollapsedImageIndex = 1;
	CHECK(Group.GetImages().Get() == &Images && First.GetExpandedImageIndex() == 0 && First.GetCollapsedImageIndex() == 1);
	Group.HeaderHeight = 32;
	int Expanded = 0, Collapsed = 0;
	First.GetOnExpand().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			++Expanded;
			CHECK(&Sender == &First && !First.Collapsed && Second.GetNativeBounds()->Top == Height(200));
		});
	First.GetOnCollapse().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			++Collapsed;
			CHECK(&Sender == &First && First.Collapsed && Second.GetNativeBounds()->Top == Height(32));
		});
	CHECK(NativeSendMessage(First.GetHandle(), WM_GETDLGCODE, VK_RETURN, 0) & DLGC_WANTMESSAGE);
	NativeSendMessage(First.GetHandle(), WM_KEYDOWN, VK_LEFT, 0);
	First.SetCollapsed(true);
	CHECK(Collapsed == 1 && Expanded == 0);
	RECT Client{};
	GetClientRect(First.GetHandle(), &Client);
	CHECK(!(GetWindowLongPtrW(Button.GetHandle(), GWL_STYLE) & WS_VISIBLE) && Button.GetVisible());
	CHECK(First.Collapsed && Client.bottom == 0 && Second.GetNativeBounds()->Top == Height(32));
	NativeSendMessage(First.GetHandle(), WM_KEYDOWN, VK_SPACE, 0);
	First.SetCollapsed(false);
	CHECK(Collapsed == 1 && Expanded == 1);
	CHECK(!First.Collapsed && Second.GetNativeBounds()->Top == Height(200));
	Group.SetScrollOffset({ 0, 80 });
	CHECK(Group.GetScrollOffset().Y == 80 && Second.GetNativeBounds()->Top == Height(120));
}
