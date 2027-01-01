int GridCellDamage()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Grid = Root.Create<TStringGrid>();
	Grid.Parent = &Root;
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 250, 140 });
	Grid.RowCount = 100;
	Grid.SetCell(1, 1, L"Initial");
	int Value = 5;
	Grid.SetObject(1, 1, &Value);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = Grid.GetHandle();
	RECT Damage{};
	ValidateRect(W, nullptr);
	Grid.SetCell(1, 1, L"Initial");
	CHECK(!GetUpdateRect(W, &Damage, FALSE));
	ValidateRect(W, nullptr);
	Grid.SetCell(2, 1, L"");
	CHECK(!GetUpdateRect(W, &Damage, FALSE));
	ValidateRect(W, nullptr);
	Grid.SetCell(1, 99, L"Off screen");
	CHECK(!GetUpdateRect(W, &Damage, FALSE) && Grid.GetCell(1, 99) == L"Off screen");
	ValidateRect(W, nullptr);
	int Draws = 0;
	Grid.GetOnDrawCell().BindRuntime(Root,
		[&](TComponent&, TGridDrawArgs& Args)
		{
			CHECK((Args.Cell == TGridCoord{ 1, 1 }));
			++Draws;
		});
	Grid.SetCell(1, 1, L"Changed");
	const auto Bounds = Grid.CellRect({ 1, 1 });
	CHECK(GetUpdateRect(W, &Damage, FALSE) && EqualRect(&Damage, &Bounds) && Grid.GetObject(1, 1) == &Value);
	UpdateWindow(W);
	CHECK(Draws == 1);
	Grid.GetOnDrawCell().Clear();
	Grid.SetCell(1, 1, L"");
	CHECK(Grid.GetCell(1, 1).empty() && Grid.GetObject(1, 1) == &Value);
	Grid.SetRowHeight(3, 44);
	Grid.SetColWidth(2, 27);
	Grid.TopRow = 20;
	Grid.LeftCol = 3;
	Grid.SetColWidth(3, 300);
	ValidateRect(W, nullptr);
	Grid.SetCell(1, 1, L"Behind fixed headings");
	CHECK(!GetUpdateRect(W, &Damage, FALSE));
	RECT Client{}, Clipped{};
	GetClientRect(W, &Client);
	const auto Partial = Grid.CellRect({ 3, 20 });
	CHECK(IntersectRect(&Clipped, &Partial, &Client) && Clipped.right < Partial.right);
	CHECK((Grid.CellAt({ Clipped.right - 1, Clipped.top }) == TGridCoord{ 3, 20 }));
	ValidateRect(W, nullptr);
	Grid.SetCell(3, 20, L"Visible portion");
	CHECK(GetUpdateRect(W, &Damage, FALSE) && EqualRect(&Damage, &Clipped));
	return 0;
}

int GridScrollRanges()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Schedule = Form.Create<TStringGrid>();
	Schedule.Parent = &Form;
	Schedule.SetGeometry(TChildGeometry{ { 0, 0 }, 458, 122 });
	Schedule.ColCount = 4;
	Schedule.DefaultColWidth = 108;
	auto& Capacity = Form.Create<TDrawGrid>();
	Capacity.Parent = &Form;
	Capacity.SetGeometry(TChildGeometry{ { 0, 150 }, 458, 80 });
	Capacity.ColCount = 4;
	Capacity.RowCount = 3;
	Capacity.DefaultColWidth = 84;
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	const auto Bars = [](TDrawGrid& Grid)
	{
		return GetWindowLongPtrW(Grid.GetHandle(), GWL_STYLE) & (WS_HSCROLL | WS_VSCROLL);
	};
	CHECK(!Bars(Schedule) && !Bars(Capacity));
	const auto Fits = [&]
	{
		RECT Client{};
		GetClientRect(Schedule.GetHandle(), &Client);
		return Schedule.CellRect({ 3, 4 }).bottom <= Client.bottom;
	};
	CHECK(Fits());
	auto Provider = NativeAccessibleRaw(Schedule);
	auto Table = NativeAccessiblePattern<IGridProvider>(*Provider.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Last;
	CHECK(Table && Table->GetItem(4, 3, &Last) == S_OK && Last);
	const auto LastVisible = [&]
	{
		VARIANT Value{};
		CHECK(Last->GetPropertyValue(UIA_IsOffscreenPropertyId, &Value) == S_OK && Value.vt == VT_BOOL);
		return Value.boolVal == VARIANT_FALSE;
	};
	CHECK(LastVisible());
	Schedule.SetRowHeight(1, 180);
	CHECK(!LastVisible() && Bars(Schedule) == WS_VSCROLL);
	Schedule.SetRowHeight(1, 24);
	CHECK(LastVisible() && !Bars(Schedule));
	Schedule.SetColWidth(2, 170);
	CHECK(Bars(Schedule) == (WS_HSCROLL | WS_VSCROLL));
	int WheelCalls = 0, ParentCalls = 0;
	Schedule.GetOnMouseWheel().BindRuntime(Form,
		[&](TComponent&, const TMouseWheelArgs& Args, bool&)
		{
			CHECK(Args.Horizontal == (WheelCalls != 1));
			CHECK(Args.Delta == (WheelCalls == 3 ? -WHEEL_DELTA : WHEEL_DELTA / 2));
			++WheelCalls;
		});
	Form.GetOnMouseWheel().BindRuntime(Form,
		[&](TComponent&, const TMouseWheelArgs& Args, bool&)
		{
			CHECK(Args.Horizontal);
			++ParentCalls;
		});
	const auto Tilt = [&](TDrawGrid& Target, int Delta)
	{
		NativeSendMessage(Target.GetHandle(), WM_MOUSEHWHEEL, MAKEWPARAM(0, static_cast<WORD>(Delta)), 0);
	};
	Tilt(Schedule, WHEEL_DELTA / 2);
	CHECK(Schedule.LeftCol == 1 && Schedule.TopRow == 1);
	NativeSendMessage(Schedule.GetHandle(), WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA / 2), 0);
	Tilt(Capacity, WHEEL_DELTA / 2);
	CHECK(Capacity.LeftCol == 1 && ParentCalls == 1);
	Tilt(Schedule, WHEEL_DELTA / 2);
	CHECK(Schedule.LeftCol == 2 && Schedule.TopRow == 1);
	Tilt(Schedule, -WHEEL_DELTA);
	CHECK(Schedule.LeftCol == 1 && Schedule.TopRow == 1 && WheelCalls == 4 && ParentCalls == 1);
	Form.GetOnMouseWheel().Clear();
	Schedule.GetOnMouseWheel().Clear();
	Schedule.SetColWidth(2, 108);
	CHECK(!Bars(Schedule) && Fits());
	Schedule.RowCount = 15;
	CHECK(Bars(Schedule) == WS_VSCROLL);
	Schedule.TopRow = 10;
	CHECK(Schedule.SelectCell({ 2, 11 }));
	const auto Selection = Schedule.GetSelection();
	Schedule.SetColWidth(2, 180);
	CHECK(Schedule.TopRow == 10 && Bars(Schedule) == (WS_HSCROLL | WS_VSCROLL));
	Schedule.SetColWidth(2, 108);
	SCROLLINFO Vertical{ sizeof(Vertical), SIF_ALL };
	CHECK(GetScrollInfo(Schedule.GetHandle(), SB_VERT, &Vertical) && Vertical.nPos == Schedule.TopRow && Vertical.nPos == 10 && Vertical.nPage == 4);
	Schedule.SetGeometry(TChildGeometry{ { 0, 0 }, 458, 400 });
	CHECK(!Bars(Schedule) && Schedule.TopRow == Schedule.FixedRows);
	NativeSendMessage(Schedule.GetHandle(), WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
	CHECK(!Bars(Schedule) && Schedule.TopRow == Schedule.FixedRows);
	Capacity.SetColWidth(1, 260);
	CHECK(Bars(Capacity) == (WS_HSCROLL | WS_VSCROLL));
	Capacity.RowCount = 2;
	CHECK(Bars(Capacity) == WS_HSCROLL);
	Capacity.SetColWidth(1, 84);
	CHECK(!Bars(Capacity));
	CHECK(Schedule.GetSelection() == Selection);
	return 0;
}

void GridInteraction()
{
	OnPrivateDesktop(GridScrollRanges);
	OnPrivateDesktop(GridCellDamage);
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Grid = Root.Create<TStringGrid>();
	Grid.Parent = &Root;
	Grid.Options = Grid.GetOptions() | TGridOption::Editing | TGridOption::ColSizing | TGridOption::Tabs;
	Grid.SetCell(1, 1, L"Before");
	Grid.GetOnSelectCell().BindRuntime(Root,
		[](TComponent&, TGridSelectArgs& A)
		{
			A.Allow = A.Cell.Col != 3;
		});
	int Commits = 0;
	Grid.GetOnSetEditText().BindRuntime(Root,
		[&](TComponent&, TGridEditArgs&)
		{
			++Commits;
		});
	Root.Realize();
	auto Send = [&](UINT M, WPARAM W, LPARAM L = 0)
	{
		return NativeSendMessage(Grid.GetHandle(), M, W, L);
	};
	Send(WM_KEYDOWN, VK_RIGHT);
	Send(WM_KEYDOWN, VK_RIGHT);
	CHECK(Grid.GetCol() == 2);
	Send(WM_KEYDOWN, VK_LEFT);
	Send(WM_KEYDOWN, VK_F2);
	CHECK(Grid.GetEditorHandle());
	SetWindowTextW(Grid.GetEditorHandle(), L"Committed");
	NativeSendMessage(Grid.GetEditorHandle(), WM_KEYDOWN, VK_RETURN, 0);
	CHECK(Grid.GetCell(1, 1) == L"Committed" && Commits == 1 && !Grid.GetEditorHandle());
	Send(WM_KEYDOWN, VK_F2);
	SetWindowTextW(Grid.GetEditorHandle(), L"Discard");
	NativeSendMessage(Grid.GetEditorHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(Grid.GetCell(1, 1) == L"Committed" && Commits == 1);
	Grid.Options = Grid.GetOptions() | TGridOption::FixedRowClick | TGridOption::FixedColClick;
	std::vector<TGridCoord> Headers;
	Grid.GetOnFixedCellClick().BindRuntime(Root,
		[&](TComponent& Sender, const TGridCoord& Hit)
		{
			CHECK(&Sender == &Grid && GetCapture() != Grid.GetHandle());
			Headers.push_back(Hit);
		});
	auto Header = Grid.CellRect({ 1, 0 });
	auto Edge = Header.right - 1;
	Send(WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Edge, 3));
	Send(WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Edge + 12, 3));
	Send(WM_LBUTTONUP, 0, MAKELPARAM(Edge + 12, 3));
	CHECK(Grid.GetColWidth(1) > 64 && !GetCapture());
	CHECK(Headers.empty());
	CHECK(Grid.SelectCell({ 2, 2 }, true));
	const auto Before = Grid.GetSelection();
	auto Cell = [&](int Col, int Row)
	{
		const auto R = Grid.CellRect({ Col, Row });
		return MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	};
	auto Click = [&](int Col, int Row)
	{
		Send(WM_LBUTTONDOWN, MK_LBUTTON, Cell(Col, Row));
		Send(WM_LBUTTONUP, 0, Cell(Col, Row));
	};
	Click(1, 0);
	Click(0, 1);
	Click(0, 0);
	CHECK((Headers == std::vector<TGridCoord>{ { 1, 0 }, { 0, 1 }, { 0, 0 } } && Grid.GetSelection() == Before));
	Send(WM_LBUTTONDOWN, MK_LBUTTON, Cell(1, 0));
	Send(WM_MOUSEMOVE, MK_LBUTTON, Cell(2, 0));
	Send(WM_LBUTTONUP, 0, Cell(1, 0));
	Send(WM_LBUTTONDOWN, MK_LBUTTON, Cell(1, 0));
	Send(WM_CANCELMODE, 0);
	Send(WM_LBUTTONUP, 0, Cell(1, 0));
	CHECK(Headers.size() == 3 && !GetCapture() && Grid.GetSelection() == Before);
	Grid.Options = Grid.GetOptions() | TGridOption::RowMoving;
	int Marker = 17;
	Grid.SetObject(1, 1, &Marker);
	Send(WM_LBUTTONDOWN, MK_LBUTTON, Cell(0, 1));
	Send(WM_MOUSEMOVE, MK_LBUTTON, Cell(0, 2));
	Send(WM_LBUTTONUP, 0, Cell(0, 2));
	CHECK(Grid.GetObject(1, 2) == &Marker && !Grid.GetObject(1, 1) && Grid.GetCell(1, 2) == L"Committed" && Headers.size() == 3);
	Grid.RowCount = 100;
	Grid.TopRow = 20;
	const auto Current = Grid.GetRow();
	const auto Wheel = [&](int Delta)
	{
		Send(WM_MOUSEWHEEL, MAKEWPARAM(0, Delta));
	};
	auto& Other = Root.Create<TStringGrid>();
	Other.Parent = &Root;
	Other.RowCount = 100;
	Other.TopRow = 20;
	Other.Realize();
	Wheel(60);
	NativeSendMessage(Other.GetHandle(), WM_MOUSEWHEEL, MAKEWPARAM(0, 60), 0);
	CHECK(Other.GetTopRow() == 20);
	Wheel(-60);
	CHECK(Grid.GetTopRow() == 20);
	for (int I = 0; I < 4; ++I)
		Wheel(30);
	CHECK(Grid.GetTopRow() == 17 && Grid.GetRow() == Current);
	Wheel(-120);
	CHECK(Grid.GetTopRow() == 20 && Grid.GetRow() == Current);
}

void GridCellsRoundtrip()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "GridForm";
	auto& Grid = Root.Create<TStringGrid>();
	Grid.Name = "Data";
	Grid.Options = Grid.GetOptions() | TGridOption::FixedRowClick | TGridOption::FixedColClick;
	Grid.Parent = &Root;
	Grid.RowCount = 7;
	Grid.ColCount = 4;
	Grid.SetCell(1, 5, L"Line one\nLine two");
	int Tag = 17;
	Grid.SetObject(1, 5, &Tag);
	Grid.SetColWidth(1, 88);
	Grid.MoveColumn(1, 2);
	CHECK(Grid.GetObject(2, 5) == &Tag && Grid.GetColWidth(2) == 88);
	const auto Document = CaptureForm(Root).GetDocument();
	const auto Text = WriteForm(Document, GetBuiltinFormComponents()->GetCatalog());
	auto Loaded = LoadForm(Root.GetContext(), Text);
	auto* Copy = dynamic_cast<TStringGrid*>(Loaded.GetRoot().FindComponent("Data"));
	CHECK(Copy && Copy->GetOptions() == Grid.GetOptions() && Copy->GetRowCount() == 7 && Copy->GetColWidth(2) == 88 &&
		Copy->GetCell(2, 5) == L"Line one\nLine two" && !Copy->GetObject(2, 5));
	CHECK(CaptureForm(Loaded).GetDocument() == Document);
}

void GridProviderLifetime(TWinControl& Control)
{
	using namespace Microsoft::WRL;
	using N = Detail::TNativeAccessibilityTestAccess;
	auto Raw = NativeAccessibleRaw(Control);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	const auto Cell = [&](int Row)
	{
		ComPtr<IRawElementProviderSimple> Part;
		CHECK(Grid->GetItem(Row, 1, &Part) == S_OK && Part);
		ComPtr<IRawElementProviderFragment> Fragment;
		CHECK(Part.As(&Fragment) == S_OK);
		return Fragment;
	};
	SetFocus(Control.GetHandle());
	auto Held = Cell(3);
	const auto Target = Detail::TAccessibilityAccess::Peer(Control)->GridCell(0, 2, 1);
	const auto Pending = N::PrepareObservedReference(Control, *Target.Target, true);
	const auto Runtime = AccessibleItemRuntime(*Cell(4).Get());
	const auto Initial = N::ProviderResidue()[0];
	const auto Visit = [&]
	{
		for (int I = 6; I < 106; ++I)
			Cell(I);
		CHECK(N::DomainCount(Control) < 16);
		CHECK(N::ProviderResidue()[0] < Initial + 16);
		CHECK(Held == Cell(3) && AccessibleItemRuntime(*Cell(4).Get()) == Runtime);
	};
	Visit();
	CHECK(!Pending.Reference.Source.expired());
	ComPtr<IRawElementProviderFragment> Parent;
	CHECK(Held->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent);
	ComPtr<IRawElementProviderSimple> Request;
	CHECK(Grid->GetItem(5, 1, &Request) == S_OK && Request);
	auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*Request.Get(), UIA_SelectionItemPatternId);
	CHECK(Select->Select() == S_OK);
	Request.Reset();
	Select.Reset();
	Visit();
	CHECK(!Pending.Reference.Source.expired());
	DrainAccessibleSourceCommands();
	CHECK(Grid->GetItem(5, 1, &Request) == S_OK && Request);
	Select = NativeAccessiblePattern<ISelectionItemProvider>(*Request.Get(), UIA_SelectionItemPatternId);
	BOOL Selected = FALSE;
	CHECK(Select->get_IsSelected(&Selected) == S_OK && Selected);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	ComPtr<IRawElementProviderFragment> Focus;
	CHECK(Raw.As(&Root) == S_OK && Root->GetFocus(&Focus) == S_OK && Focus == Cell(5));
	Visit();
	CHECK(Pending.Reference.Source.expired());
	ComPtr<IRawElementProviderFragment> After;
	CHECK(Root->GetFocus(&After) == S_OK && After == Focus);
}

void GridAccessibility()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TStringGrid>();
	G.Parent = &Root;
	G.SetCell(1, 0, L"Amount");
	G.RowCount = 110;
	auto& Data = Root.Create<TDataGrid>();
	Data.Parent = &Root;
	Data.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Number", 80 }, TDataGridColumn{ L"Name", 100 } });
	Data.SetSource(std::make_shared<TDataGridRows>(Data.GetColumns(), 110));
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	GridProviderLifetime(G);
	GridProviderLifetime(Data);
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	auto Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
	int Rows = 0;
	CHECK(Table && Grid && Grid->get_RowCount(&Rows) == S_OK && Rows == G.GetRowCount());
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Item;
	CHECK(Grid->GetItem(1, 1, &Item) == S_OK && Item);
	auto ItemTable = NativeAccessiblePattern<ITableItemProvider>(*Item.Get(), UIA_TableItemPatternId);
	SAFEARRAY* Headers = nullptr;
	CHECK(ItemTable && ItemTable->GetColumnHeaderItems(&Headers) == S_OK && Headers);
	CHECK(Headers->rgsabound[0].cElements == 1);
	SafeArrayDestroy(Headers);
}

void GridSelectionAccessibility()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::VisibleNoActivate);
	const auto CheckRemote = [&](TDrawGrid& G)
	{
		G.Parent = Form.get();
		G.Realize();
		int Changes = 0;
		G.GetOnSelectionChange().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Changes;
			});
		CHECK(
			AccessibilityExternalProcess(L"--accessibility-grid-selection " + std::to_wstring(reinterpret_cast<uintptr_t>(G.GetHandle()))).Exit == 0);
		DrainAccessibleSourceCommands();
		CHECK(G.GetRow() == 2 && G.GetCol() == 1 && Changes == 1);
		G.Row = 1;
		CHECK(Changes == 1);
		G.GetOnSelectionChange().Clear();
	};
	auto& Draw = Form->Create<TDrawGrid>();
	CheckRemote(Draw);
	auto& Strings = Form->Create<TStringGrid>();
	CheckRemote(Strings);
	auto& Values = Form->Create<TValueListEditor>();
	Values.SetStrings(TStringList(std::array<std::wstring_view, 3>{ L"One=1", L"Two=2", L"Three=3" }));
	CheckRemote(Values);

	auto Raw = NativeAccessibleRaw(Draw);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	const auto Cell = [&](int Row, int Col)
	{
		Microsoft::WRL::ComPtr<IRawElementProviderSimple> Part;
		CHECK(Grid->GetItem(Row, Col, &Part) == S_OK && Part);
		return NativeAccessiblePattern<ISelectionItemProvider>(*Part.Get(), UIA_SelectionItemPatternId);
	};
	int Changes = 0;
	Draw.GetOnSelectionChange().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Changes;
		});
	BOOL Multiple = FALSE;
	CHECK(Selection && Selection->get_CanSelectMultiple(&Multiple) == S_OK && Multiple);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Header;
	Microsoft::WRL::ComPtr<IUnknown> HeaderSelection;
	CHECK(Grid->GetItem(0, 1, &Header) == S_OK && Header);
	CHECK(Header->GetPatternProvider(UIA_SelectionItemPatternId, &HeaderSelection) == S_OK && !HeaderSelection);
	CHECK(Cell(1, 2)->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((Draw.GetSelection() == TGridSelection{ { 1, 1 }, { 2, 1 } } && Changes == 1));
	CHECK(Cell(1, 3)->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Cell(1, 2)->RemoveFromSelection() == UIA_E_INVALIDOPERATION);
	CHECK(Cell(2, 2)->AddToSelection() == UIA_E_INVALIDOPERATION);
	CHECK(Cell(1, 1)->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((Draw.GetSelection() == TGridSelection{ { 2, 1 }, { 3, 1 } } && Changes == 3));
	Draw.SetOptions(Draw.GetOptions() | TGridOption::RowSelect);
	CHECK(Cell(2, 2)->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Cell(3, 1)->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((Draw.GetSelection() == TGridSelection{ { 1, 2 }, { 4, 3 } } && Changes == 5));
	SAFEARRAY* Items = nullptr;
	CHECK(Selection->GetSelection(&Items) == S_OK && Items && Items->rgsabound[0].cElements == 8);
	SafeArrayDestroy(Items);
	CHECK(Cell(2, 4)->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Cell(3, 2)->RemoveFromSelection() == UIA_E_INVALIDOPERATION);
	CHECK((Draw.GetSelection() == TGridSelection{ { 1, 3 }, { 4, 3 } } && Changes == 6));
	Draw.SetOptions(Draw.GetOptions() & ~static_cast<unsigned>(TGridOption::RangeSelect));
	CHECK(Selection->get_CanSelectMultiple(&Multiple) == S_OK && !Multiple);
	CHECK(Cell(4, 2)->AddToSelection() == UIA_E_INVALIDOPERATION);
	NativeSendMessage(Draw.GetHandle(), WM_KEYDOWN, VK_UP, 0);
	CHECK(Draw.GetRow() == 2 && Changes == 7);
	const auto Bounds = Draw.CellRect({ 1, 1 });
	const auto Point = MAKELPARAM(Bounds.left + 2, Bounds.top + 2);
	NativeSendMessage(Draw.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Draw.GetHandle(), WM_LBUTTONUP, 0, Point);
	CHECK(Draw.GetRow() == 1 && Changes == 8);
	CHECK(!App.GetLastException());
}

void VirtualGridLook()
{
	struct TSource final : TDataGridSource
	{
		int GetRowCount() const override
		{
			return 5;
		}

		std::uint64_t GetRowId(int Row) const override
		{
			return Row;
		}

		void GetValue(int, int, TDataGridValue& V) const override
		{
			V.Text = L"Abc";
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 270, 190 });
	List.SetOwnerData(true);
	List.SetHideSelection(false);
	List.SetGridLines(false);
	List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 100 }, TListViewColumn{ L"Text", 110 } }));
	List.GetOnData().BindRuntime(Root,
		[](TComponent&, TListDataArgs& A)
		{
			if (!A.Text.empty())
				wcscpy_s(A.Text.data(), A.Text.size(), L"Abc");
		});
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 200 }, 270, 190 });
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Name", 100 }, TDataGridColumn{ L"Text", 110 } });
	G.SetSource(std::make_shared<TSource>());
	CHECK(!G.RowSelect && !G.GridLines && !G.AlternatingRows && G.DefaultRowHeight == 0);
	G.RowSelect = true;
	const auto Previous = Lease.App().GetColorMode();
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	List.SetItemCount(5);
	List.SetFocusedRow(1);
	List.SetSelectedRows(std::array{ 1 });
	G.SelectCell({ 0, 1 });
	Detail::TNativeFontPool Fonts;
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		Lease.App().ProcessMessages();
		auto W = List.GetHandle(), V = G.GetHandle();
		auto H = ListView_GetHeader(W);
		for (auto Dpi : { TDpi(96), TDpi(144) })
		{
			const auto Font = Fonts.Prepare(TSystemMessageFont{}, Dpi);
			for (auto Window : { W, V })
				SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font->GetHandle()), TRUE);
			RECT A{}, B{}, Heading{};
			CHECK(GetClientRect(H, &Heading) && ListView_GetItemRect(W, 0, &A, LVIR_BOUNDS) && ListView_GetItemRect(W, 1, &B, LVIR_BOUNDS));
			auto First = G.CellRect({ 0, 0 }), Last = G.CellRect({ 1, 1 });
			CHECK(A.top == Heading.bottom && First.top == A.top && First.bottom == A.bottom && Last.bottom == B.bottom && Last.right == B.right);
			TImageBitmap Expected(B.right, B.bottom + 1), Actual(B.right, B.bottom + 1);
			auto Render = [](HWND Window, TImageBitmap& Target)
			{
				SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Target.Dc), PRF_CLIENT | PRF_ERASEBKGND);
				GdiFlush();
			};
			auto Changed = [&](const RECT& Bounds)
			{
				for (int Y = Bounds.top; Y < Bounds.bottom; ++Y)
					for (int X = Bounds.left; X < Bounds.right; ++X)
						if (Expected.Pixel(X, Y) != Actual.Pixel(X, Y))
							return true;
				return false;
			};
			auto CheckState = [&](bool Focus, int Hot)
			{
				SetFocus(Focus ? W : V);
				SendMessageW(W, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
				const auto Hover = [&](HWND Window)
				{
					if (Hot < 0)
						SendMessageW(Window, WM_MOUSELEAVE, 0, 0);
					else
						SendMessageW(Window, WM_MOUSEMOVE, 0, MAKELPARAM(12, (Hot == 0 ? A.top : B.top) + 5));
				};
				Hover(W);
				ListView_SetHotItem(W, Hot);
				CHECK(ListView_GetHotItem(W) == Hot);
				Render(W, Expected);
				Render(H, Expected);
				SetFocus(Focus ? V : W);
				CHECK((GetFocus() == V) == Focus);
				Hover(V);
				Render(V, Actual);
				CHECK(!Changed({ 0, 0, B.right, B.bottom }));
			};
			CheckState(true, -1);
			CheckState(true, 0);
			CheckState(true, 1);
			CheckState(false, -1);
			G.SetSortIndicator(0, TListSortIndicator::Ascending);
			Render(V, Actual);
			CHECK(Changed({ 0, 0, First.right, First.top }));
			G.SetSortIndicator(0, TListSortIndicator::None);
			G.RowSelect = false;
			G.SelectCell({ 0, 0 });
			SetFocus(V);
			SendMessageW(V, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
			Render(V, Expected);
			SendMessageW(V, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
			Render(V, Actual);
			CHECK(Changed(First) && !Changed(G.CellRect({ 1, 0 })));
			G.AlternatingRows = true;
			Render(V, Actual);
			CHECK(Changed(Last));
			G.GridLines = true;
			Render(V, Actual);
			CHECK(Actual.Pixel(Last.right - 1, Last.top + 4) == SystemColor(COLOR_3DSHADOW));
			G.GridLines = false;
			G.AlternatingRows = false;
			G.RowSelect = true;
			G.SelectCell({ 0, 1 });
		}
	}
	Lease.App().SetColorMode(Previous);
}

void CheckFirstGridScrollBar()
{
	struct TRows final : TDataGridSource
	{
		int GetRowCount() const override
		{
			return 560;
		}

		std::uint64_t GetRowId(int Index) const override
		{
			return Index + 1;
		}

		void GetValue(int, int, TDataGridValue& V) const override
		{
			V.Text = L"Record";
		}
	};

	TOwnedLease Lease;
	auto& App = Lease.App();
	const auto Original = App.GetColorMode();
	App.SetColorMode(TColorMode::Dark);
	auto& Form = *Lease.Host();
	Form.SetGeometry(TFormGeometry{ { 30, 30 }, { 420, 360 } });
	auto& Book = Form.Create<TNotebook>();
	Book.Parent = &Form;
	Book.Align = TAlign::Client;
	Book.AddPage(L"Overview");
	auto& Details = Book.AddPage(L"Details");
	auto& Grid = Form.Create<TDataGrid>();
	Grid.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Name", 120 } });
	Grid.Parent = &Details;
	Grid.Align = TAlign::Client;
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	App.ProcessMessages();
	CHECK(!Grid.GetHandle());
	Book.SetActivePage(TComponentRef<TPage>(Details));
	const auto Window = Grid.GetHandle();
	CHECK(IsWindowVisible(Window));
	// Publish the range before the invalidation from the page switch is serviced.
	Grid.SetSource(std::make_shared<TRows>());
	const auto BarPixels = [&]()
	{
		RECT Bounds{};
		SCROLLBARINFO V{ sizeof(V) };
		CHECK(GetWindowRect(Window, &Bounds) && GetScrollBarInfo(Window, OBJID_VSCROLL, &V));
		const int X = (V.rcScrollBar.left + V.rcScrollBar.right) / 2 - Bounds.left;
		const int Y = V.rcScrollBar.top - Bounds.top;
		const auto Dc = GetWindowDC(Window);
		const auto Thumb = GetPixel(Dc, X, Y + (V.xyThumbTop + V.xyThumbBottom) / 2);
		const auto Track = GetPixel(Dc, X, Y + (V.rcScrollBar.bottom - V.rcScrollBar.top) / 2);
		ReleaseDC(Window, Dc);
		return std::pair{ Thumb, Track };
	};
	const auto First = BarPixels();
	CHECK(RedrawWindow(Window, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_UPDATENOW));
	const auto Painted = BarPixels();
	CHECK(First == Painted && Painted.first != CLR_INVALID && Painted.first != Painted.second && GetRValue(Painted.second) < 128);
	App.SetColorMode(Original);
}

void VirtualGridCore()
{
	struct TSource final : TDataGridSource
	{
		mutable int Reads = 0;

		int GetRowCount() const override
		{
			return 1000000;
		}

		std::uint64_t GetRowId(int Row) const override
		{
			return 2000000 + (Row == 500002 || Row == 500003 ? Row ^ Swap : Row);
		}

		int Swap = 0;
		std::wstring Suffix;

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			++Reads;
			V.Text = std::to_wstring(Row) + L"/" + std::to_wstring(Field) + Suffix;
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Report";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Invoices";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 280, 160 });
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Name", 70, 44, THeaderAlignment::Left, true, true },
		TDataGridColumn{ L"Internal", 100, 24, THeaderAlignment::Left, false },
		TDataGridColumn{ L"Amount", 80, 40, THeaderAlignment::Right, true, false, 8 }, TDataGridColumn{ L"Date", 88, 36, THeaderAlignment::Center },
		TDataGridColumn{ L"Notes", 200 } });
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	auto W = G.GetHandle();
	CHECK(G.RowCount == 0 && G.ColCount == 4 && G.GetSelection().empty());
	auto Source = std::make_shared<TSource>();
	G.SetSource(Source);
	CHECK(G.RowCount == 1000000 && G.IsSelected({ 0, 0 }));
	G.SetRowHeight(3, 55);
	G.SetRowHeight(500000, 38);
	G.TopRow = 500000;
	G.LeftCol = 2;
	const auto A = G.CellRect({ 0, 500000 });
	const auto B = G.CellRect({ 2, 500001 });
	CHECK(G.TopRow == 500000 && G.LeftCol == 2 && A.left == 0 && B.left == A.right && A.bottom == B.top);
	CHECK(A.bottom - A.top == MulDiv(38, GetDpiForWindow(W), 96));
	CHECK((G.CellAt({ B.left, B.top }) == TGridCoord{ 2, 500001 }));
	Source->Reads = 0;
	RedrawWindow(W, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
	CHECK(Source->Reads > 0 && Source->Reads < 50);
	Source->Reads = 0;
	RECT Area{}, Region{};
	GetClientRect(W, &Area);
	G.InvalidateCell({ 1, 500001 }); // Behind the frozen column.
	G.InvalidateRow(499999);
	G.InvalidateCell({ 2, 999999 });
	CHECK(!GetUpdateRect(W, &Region, FALSE));
	G.InvalidateCell({ 2, 500001 });
	CHECK(GetUpdateRect(W, &Region, FALSE) && EqualRect(&Region, &B));
	UpdateWindow(W);
	CHECK(Source->Reads == 1);
	G.InvalidateRow(500000);
	const RECT Strip{ 0, A.top, Area.right, A.bottom };
	CHECK(GetUpdateRect(W, &Region, FALSE) && EqualRect(&Region, &Strip));
	ValidateRect(W, nullptr);
	const auto Partial = G.CellRect({ 3, 500001 });
	G.InvalidateCell({ 3, 500001 });
	CHECK(GetUpdateRect(W, &Region, FALSE) && Region.left == Partial.left && Region.right == Area.right && Region.bottom == Partial.bottom);
	ValidateRect(W, nullptr);
	G.UpdateCellValue({ 0, 500000 });
	CHECK(GetUpdateRect(W, &Region, FALSE) && EqualRect(&Region, &A) && G.TopRow == 500000 && G.GetRowHeight(500000) == 38);
	const auto Mode = Lease.App().GetColorMode();
	Lease.App().SetColorMode(TColorMode::Dark);
	// Finish the mode transition before measuring damage from the scroll alone.
	Lease.App().ProcessMessages();
	RedrawWindow(Root.GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
	SendMessageW(W, WM_VSCROLL, SB_LINEUP, 0);
	CHECK(G.GetTopRow() == 499999);
	RECT Damage{};
	CHECK(GetUpdateRect(W, &Damage, FALSE));
	const auto Revealed = G.CellRect({ 0, 499999 });
	CHECK(Damage.top == Revealed.top && Damage.bottom == Revealed.bottom);
	Source->Reads = 0;
	UpdateWindow(W);
	CHECK(Source->Reads == 3);
	Lease.App().SetColorMode(Mode);
	G.LeftCol = 1;
	const auto Head = G.CellRect({ 1, -1 });
	const auto RefreshDuringDrag = [&]
	{
		CHECK(GetCapture() == W);
		Source->Swap ^= 1;
		G.RefreshSource();
	};
	const auto Drag = [&](int Start, int End)
	{
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Start, 5));
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM((Start + End) / 2, 5));
		RefreshDuringDrag();
		CHECK(GetCapture() == W);
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(End, 5));
		SendMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(End, 5));
	};
	Drag(Head.right - 1, Head.left + 2);
	CHECK(G.GetColWidth(1) == 40);
	const auto To = G.CellRect({ 2, -1 });
	Drag(Head.left + 5, To.right - 5);
	CHECK(G.GetColumns().Get(2).Caption == L"Date" && G.GetColumns().Get(2).Field == 3 && G.GetColumns().Get(3).Field == 8);
	Drag(4, To.left + 5);
	CHECK(G.GetColumns().Get(0).Frozen);
	const auto At = G.CellRect({ 1, 500001 });
	const auto Click = MAKELPARAM(At.left + 2, At.top + 2);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Click);
	RefreshDuringDrag();
	CHECK(GetCapture() != W);
	SendMessageW(W, WM_LBUTTONUP, 0, Click);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Click);
	SendMessageW(W, WM_LBUTTONUP, 0, Click);
	CHECK((G.GetCurrentCell() == TGridCoord{ 1, 500001 }));
	SendMessageW(W, WM_KEYDOWN, VK_DOWN, 0);
	CHECK((G.GetCurrentCell() == TGridCoord{ 1, 500002 }));
	G.SelectCell({ 2, 500003 }, true);
	G.SelectCell({ 0, 500000 }, false, true);
	CHECK(G.GetSelection().size() == 2 && G.IsSelected({ 1, 500003 }) && !G.IsSelected({ 1, 500001 }));
	G.RowSelect = true;
	G.SelectCell({ 1, 500002 }, true);
	CHECK(G.IsSelected({ 3, 500001 }) && G.IsSelected({ 0, 500002 }));
	G.MultiSelect = false;
	CHECK(!G.IsSelected({ 3, 500001 }) && G.IsSelected({ 0, 500002 }));
	G.GridLines = true;
	G.AlternatingRows = true;
	G.AllowRowResize = true;
	G.TreeColumn = 2;
	G.TreeLines = true;
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	auto* Copy = GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Invoices").Get();
	CHECK(Copy && Copy->GridLines && Copy->AlternatingRows && Copy->RowSelect && !Copy->MultiSelect && Copy->GetColumns() == G.GetColumns() &&
		Copy->AllowRowResize && Copy->TreeColumn == 2 && Copy->TreeLines && Copy->RowCount == 0);
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	G.RowSelect = false;
	G.MultiSelect = true;
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	auto Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	int Count = 0;
	CHECK(Grid && Table && Selection && Grid->get_RowCount(&Count) == S_OK && Count == 1000000);
	SAFEARRAY* Headers = nullptr;
	CHECK(Table->GetColumnHeaders(&Headers) == S_OK && Headers && Headers->rgsabound[0].cElements == 4);
	SafeArrayDestroy(Headers);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Last;
	CHECK(Grid->GetItem(999999, 2, &Last) == S_OK && Last);
	VARIANT Name{};
	CHECK(Last->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"Amount");
	VariantClear(&Name);
	CHECK(Last->GetPropertyValue(UIA_ValueValuePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"999999/8");
	VariantClear(&Name);
	Source->Suffix = L"!";
	G.UpdateCellValue({ 2, 999999 });
	CHECK(Last->GetPropertyValue(UIA_ValueValuePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"999999/8!");
	VariantClear(&Name);
	auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*Last.Get(), UIA_SelectionItemPatternId);
	CHECK(Select && Select->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(G.IsSelected({ 2, 999999 }) && G.TopRow > 999980);
	G.SelectCell({ 2, 999978 }, true);
	SAFEARRAY* Cells = nullptr;
	CHECK(Selection->GetSelection(&Cells) == S_OK && Cells && Cells->rgsabound[0].cElements == 22);
	SafeArrayDestroy(Cells);
	Source->Reads = 0;
	G.SelectCell({ 0, 0 }, true);
	CHECK(G.GetSelection().size() == 1 && G.IsSelected({ 1, 500001 }) && Source->Reads < 100);
	CHECK(Select->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(G.IsSelected({ 2, 999999 }) && !G.IsSelected({ 1, 500001 }));
	G.SetRowMap(std::array{ 72, 0, 420 });
	CHECK(G.RowCount == 3 && G.GetRowId(0) == 2000072 && G.GetSourceRow(2) == 420 && G.TopRow == 0);
	CHECK(Last->GetPropertyValue(UIA_NamePropertyId, &Name) == UIA_E_ELEMENTNOTAVAILABLE);
	G.SetRowMap({});
	CHECK(G.RowCount == 0 && G.GetSelection().empty());
	G.ClearRowMap();
	CHECK(G.RowCount == 1000000 && G.GetSourceRow(99) == 99);
}

void VirtualGridValues()
{
	using K = TDataGridColumnKind;

	struct TSource final : TDataGridSource
	{
		int Key = 12;
		mutable int Reads = 0;

		int GetRowCount() const override
		{
			return 1000000;
		}

		std::uint64_t GetRowId(int Row) const override
		{
			return Row;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			CHECK(V.IsEmpty());
			++Reads;
			if (Row == 1)
				return;
			switch (Field)
			{
				case 0:
					V.Text = L"Row";
					break;
				case 1:
					V.Integer = Key;
					break;
				case 2:
					V.Float = 1234.125;
					break;
				case 3:
					V.Currency = TDecimal(-12345, 2);
					break;
				case 4:
					V.Date = TCivilDate(2024, 2, 29);
					break;
				case 5:
					V.Time = std::chrono::minutes(75);
					break;
				case 6:
					V.DateTime = TCivilDateTime({ 2024, 2, 29 }, 1, 15);
					break;
			}
		}
	};

	TDataGridValue A, B;
	CHECK(A.Compare(B) == 0);
	B.Integer = 10;
	CHECK(A.Compare(B) < 0 && B.Compare(A) > 0);
	A.Integer = 2;
	CHECK(A.Compare(B) < 0);
	A.Text = L"hello";
	B.Text = L"HELLO";
	CHECK(A.Compare(B) == 0);
	A.Float = -0.25;
	B.Float = -0.5;
	CHECK(A.Compare(B) > 0);
	A.Currency = TDecimal(1, 1);
	B.Currency = TDecimal(999, 4);
	CHECK(A.Compare(B) > 0);
	A.Date = TCivilDate(2024, 2, 29);
	B.Date = TCivilDate(2024, 3, 1);
	CHECK(A.Compare(B) < 0);
	A.Time = std::chrono::minutes(75);
	B.Time = std::chrono::minutes(74);
	CHECK(A.Compare(B) > 0);
	A.DateTime = TCivilDateTime({ 2024, 2, 29 }, 23, 59);
	B.DateTime = TCivilDateTime({ 2024, 3, 1 });
	CHECK(A.Compare(B) < 0);
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "TypedReport";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Sales";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 430, 140 });
	std::array<TDataGridColumn, 7> Cols{};
	for (unsigned I = 0; I < Cols.size(); ++I)
	{
		Cols[I].Kind = static_cast<K>(I);
		Cols[I].Caption = DataGridKindNames[I];
		CHECK(Cols[I].GetAlignment() == (I >= 1 && I <= 3 ? THeaderAlignment::Right : THeaderAlignment::Left));
	}
	Cols[1].Alignment = THeaderAlignment::Left;
	Cols[1].Format = L"F0";
	Cols[2].Format = L"F3";
	Cols[4].Format = L"yyyy-MM-dd";
	Cols[5].Format = L"HH:mm";
	Cols[6].Format = L"yyyy-MM-dd|HH:mm";
	G.Columns = TDataGridColumns(Cols);
	CHECK(G.GetColumns().Get(1).GetAlignment() == THeaderAlignment::Left);
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Sales").Get()->GetColumns() == G.GetColumns());
	const auto Source = std::make_shared<TSource>();
	G.SetSource(Source);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	RedrawWindow(G.GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
	CHECK(Source->Reads > 0 && Source->Reads < 120);
	CHECK(G.GetDisplayText({ 1, 0 }) == L"12" && G.GetDisplayText({ 1, 1 }).empty());
	wchar_t Separator[16], Price[96];
	CHECK(GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, Separator, 16));
	CHECK(G.GetDisplayText({ 2, 0 }) == std::wstring(L"1234") + Separator + L"125");
	CHECK(GetCurrencyFormatEx(LOCALE_NAME_USER_DEFAULT, 0, L"-123.4500", nullptr, Price, 96));
	CHECK(G.GetDisplayText({ 3, 0 }) == Price);
	CHECK(G.GetDisplayText({ 5, 0 }) == L"01:15" && G.GetDisplayText({ 6, 0 }) == G.GetDisplayText({ 4, 0 }) + L" 01:15");
	Source->Key = 42;
	G.RefreshSource();
	CHECK(G.GetDisplayText({ 1, 0 }) == L"42");
	UpdateWindow(G.GetHandle());
	Source->Reads = 0;
	SendMessageW(Root.GetHandle(), WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"intl"));
	Lease.App().ProcessMessages();
	CHECK(Source->Reads > 0 && Source->Reads < 120);
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Cell;
	CHECK(Grid && Grid->GetItem(999999, 3, &Cell) == S_OK && Cell);
	auto Value = NativeAccessiblePattern<IValueProvider>(*Cell.Get(), UIA_ValuePatternId);
	BOOL ReadOnly = FALSE;
	BSTR Text = nullptr;
	CHECK(Value && Value->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly);
	CHECK(Value->get_Value(&Text) == S_OK && Text && std::wstring_view(Text) == Price);
	SysFreeString(Text);
	VARIANT Kind{};
	CHECK(Cell->GetPropertyValue(UIA_ItemTypePropertyId, &Kind) == S_OK && Kind.vt == VT_BSTR && std::wstring_view(Kind.bstrVal) == L"Currency");
	VariantClear(&Kind);
}

void GridStableOrder()
{
	using K = TDataGridColumnKind;
	using D = TListSortIndicator;

	struct TRecords final : TDataGridSource
	{
		std::vector<std::array<TDataGridValue, 2>> Values;
		mutable std::vector<TGridCoord> Reads;

		int GetRowCount() const override
		{
			return static_cast<int>(Values.size());
		}

		std::uint64_t GetRowId(int I) const override
		{
			return I;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			Reads.push_back({ Field, Row });
			V = Values[Row][Field];
		}
	};

	TOwnedLease Lease;
	auto& G = Lease.Host()->Create<TDataGrid>();
	auto Source = std::make_shared<TRecords>();
	auto& Values = Source->Values;
	const auto CheckOrder = [&](K Kind)
	{
		G.SetSource({});
		std::array<TDataGridColumn, 2> Columns{};
		Columns[0].Kind = Columns[1].Kind = Kind;
		G.Columns = TDataGridColumns(Columns);
		G.SetSource(Source);
		std::vector<int> Base(Values.size());
		std::iota(Base.rbegin(), Base.rend(), 0);
		G.SetRowMap(Base);
		const bool Text = Kind == K::Text;
		std::vector<TGridCoord> Reads;
		for (int Field = Text ? 0 : 1; Field >= 0; --Field)
			for (int Row : Base)
				Reads.push_back({ Field, Row });
		for (auto Direction : { D::Ascending, D::Descending })
		{
			const bool Down = Direction == D::Descending;
			auto Order = Base;
			std::stable_sort(Order.begin(), Order.end(),
				[&](int A, int B)
				{
					if (Text)
					{
						const auto X = Values[A][0].GetText(), Y = Values[B][0].GetText();
						const int Result = CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, X.data(), static_cast<int>(X.size()), Y.data(),
							static_cast<int>(Y.size()), nullptr, nullptr, 0);
						CHECK(Result);
						return Result == (Down ? CSTR_GREATER_THAN : CSTR_LESS_THAN);
					}
					int Result = Values[A][0].Compare(Values[B][0]);
					if (!Result)
						Result = Values[B][1].Compare(Values[A][1]);
					return Down ? Result > 0 : Result < 0;
				});
			Source->Reads.clear();
			if (Text)
				G.Sort(0, Direction);
			else
				G.SetSortKeys(std::array{ TDataGridSortKey{ 0, Direction }, TDataGridSortKey{ 1, Down ? D::Ascending : D::Descending } });
			CHECK(Reads == Source->Reads);
			std::vector<int> Actual;
			for (int I = 0; I < G.RowCount; ++I)
				Actual.push_back(G.GetSourceRow(I));
			CHECK(Actual == Order);
		}
		G.ClearSort();
		G.SetSource({});
	};
	for (const std::wstring& Text : std::vector<std::wstring>{ L"aa\u0385y", L"aa\u0385x", L"aaa\u0385y", L"aaa\u0385x", L"\u0f73", L"\u200d", L"",
			 L"\u200d", std::wstring(256, L'\ufb03'), L"Tie", L"tie" })
		Values.emplace_back()[0].Text = Text;
	CheckOrder(K::Text);
	for (auto Kind : { K::Integer, K::Float, K::Currency, K::Date, K::Time, K::DateTime })
		for (int Count : { 40, 1024 })
		{
			Values.clear();
			Values.resize(Count);
			for (int I = 0; I < Count; ++I)
				for (int Field = 0; Field < 2; ++Field)
				{
					auto& V = Values[I][Field];
					const int J = (Field ? I / 3 : I * 5) % 9;
					if (!J)
						continue;
					const auto Number = J == 1 ? INT64_MIN : J == 2 ? INT64_MAX : static_cast<std::int64_t>(J - 5);
					const TCivilDate Date = J == 1 ? TCivilDate(1753, 1, 1) : J == 2 ? TCivilDate(9998, 12, 31) : TCivilDate(2024, 2, 28 + J % 2);
					const int Time = J == 1 ? 0 : J == 2 ? 86399999 : J;
					switch (Kind)
					{
						case K::Integer:
							V.Integer = Number;
							break;
						case K::Currency:
							V.Currency = TDecimal(Number, 4);
							break;
						case K::Float:
							V.Float = J == 1 ? std::numeric_limits<double>::lowest()
								: J == 2     ? std::numeric_limits<double>::max()
								: J == 3     ? -0.0
											 : double(Number) / 8;
							break;
						case K::Date:
							V.Date = Date;
							break;
						case K::Time:
							V.Time = std::chrono::milliseconds(Time);
							break;
						case K::DateTime:
							V.DateTime = TCivilDateTime(Date, Time / 3600000, Time / 60000 % 60, Time / 1000 % 60, Time % 1000);
							break;
						default:
							break;
					}
				}
			CheckOrder(Kind);
		}
}

void GridTextAndRowPainting()
{
	TOwnedLease Lease;
	auto& F = *Lease.Host();
	auto& G = F.Create<TDataGrid>();
	G.Parent = &F;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 408, 232 });
	std::array<TDataGridColumn, 4> Columns{};
	for (int I = 0; I < 4; ++I)
	{
		Columns[I].Width = I == 3 ? 48 : 108;
		Columns[I].Alignment = I == 1 ? THeaderAlignment::Right : I == 2 ? THeaderAlignment::Center : THeaderAlignment::Left;
	}
	G.Columns = TDataGridColumns(Columns);
	G.RowSelect = true;
	auto Rows = G.CreateRows(128);
	const std::array<std::wstring_view, 5> Text{ L"office", L"ÀÁÂÃÄÅ", L"Ta", L"office", L"ÁÉÍÓÚ" };
	for (int I = 0; I < 5; ++I)
		for (int J = 0; J < 4; ++J)
		{
			TDataGridValue V;
			V.Text = J == 3 ? L"office timetable" : Text[I];
			Rows->SetValue(I, J, V);
		}
	RealizeHost(F, TDesktopPolicy::VisibleNoActivate);
	auto W = G.GetHandle();
	RECT Client{};
	GetClientRect(W, &Client);
	TImageBitmap Shot(Client.right, Client.bottom), Expected(Client.right, Client.bottom);
	const auto Paint = [&]
	{
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
	};
	G.SetSelectedRows({});
	G.SetFocusedRow(-1);
	G.GetOnCellStyle().BindRuntime(F,
		[](TComponent&, TDataGridCellStyle& Style)
		{
			Style.Bold = Style.Cell.Row == 3;
			Style.Italic = Style.Cell.Row == 4;
		});
	const auto Original = Lease.App().GetColorMode();
	SetBkMode(Expected.Dc, TRANSPARENT);
	const auto Pad = MulDiv(6, GetDpiForWindow(W), 96);
	int Painted = 0;
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		for (const auto* Family : { L"Calibri", L"Cambria" })
		{
			G.SetFont(TExplicitFont{ Family, 12 * 64, 400 });
			G.GetOnDrawCell().BindRuntime(F,
				[&](TComponent&, TDataGridDrawCell& E)
				{
					if (E.Phase != TDataGridDrawPhase::Content || E.Cell.Row >= 5)
						return;
					wchar_t Actual[LF_FACESIZE]{};
					CHECK(GetTextFaceW(E.Dc, LF_FACESIZE, Actual) > 0 && std::wstring_view(Actual) == Family);
					auto R = E.Bounds;
					BitBlt(Expected.Dc, R.left, R.top, R.right - R.left, R.bottom - R.top, E.Dc, R.left, R.top, SRCCOPY);
					auto Old = SelectObject(Expected.Dc, GetCurrentObject(E.Dc, OBJ_FONT));
					::SetTextColor(Expected.Dc, GetTextColor(E.Dc));
					InflateRect(&R, -Pad, 0);
					const auto Value = E.Style.Value.GetText();
					const UINT Alignment = E.Cell.Col == 1 ? DT_RIGHT : E.Cell.Col == 2 ? DT_CENTER : DT_LEFT;
					DrawTextW(Expected.Dc, Value.data(), static_cast<int>(Value.size()), &R,
						Alignment | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
					SelectObject(Expected.Dc, Old);
					++Painted;
				});
			Painted = 0;
			Paint();
			CHECK(Painted == 20);
			for (int I = 0; I < 5; ++I)
				for (int J = 0; J < 4; ++J)
				{
					const auto R = G.CellRect({ J, I });
					bool Same = true;
					for (int Y = R.top; Y < R.bottom; ++Y)
						for (int X = R.left; X < R.right; ++X)
							Same &= Shot.Pixel(X, Y) == Expected.Pixel(X, Y);
					CHECK(Same);
				}
			G.GetOnDrawCell().Clear();
		}
	}
	Lease.App().SetColorMode(Original);
	std::vector<int> Even;
	for (int I = 0; I < 128; I += 2)
		Even.push_back(I);
	G.SetSelectedRows(Even);
	G.GetOnCellState().BindRuntime(F,
		[](TComponent&, TDataGridCellState& State)
		{
			if (State.Cell.Col == 3)
				State.Enabled = false;
		});
	G.GetOnCellSpan().BindRuntime(F,
		[](TComponent&, TDataGridCellSpan& Span)
		{
			if (Span.Cell.Col == 1 && (Span.Cell.Row == 2 || Span.Cell.Row == 3))
			{
				Span.Origin = { 1, 2 };
				Span.RowSpan = 2;
			}
		});
	bool Changed = false, Merged = false, Later = false;
	G.GetOnCellStyle().BindRuntime(F,
		[&](TComponent&, TDataGridCellStyle& Style)
		{
			const auto P = Style.Cell;
			const bool Selected = Changed ? P.Row <= 2 : P.Row % 2 == 0;
			CHECK(Style.Selected == (P.Col != 3 && Selected));
			if (P.Row == 2 && P.Col == 1)
				Merged = Style.Selected;
			if (P.Row == 1 && P.Col == 0)
			{
				G.SetSelectedRows(std::array{ 0, 1, 2 });
				Changed = true;
			}
			if (P.Row == 1 && P.Col == 1)
				Later = Style.Selected;
		});
	Paint();
	CHECK(Changed && Later && Merged);
}

void GridRetiredRows()
{
	struct TRecords final
		: TDataGridSource
		, TDataGridHierarchy
	{
		bool Tree = false, Match = true;
		int Root = 0, Child = 1;
		mutable int Loads = 0, Reads = 0, Ids = 0;

		const TDataGridHierarchy* GetHierarchy() const noexcept override
		{
			return Tree ? this : nullptr;
		}

		int GetRowCount() const override
		{
			return Tree ? 1 : 100;
		}

		std::uint64_t GetRowId(int I) const override
		{
			++Ids;
			return I == 0 ? Root : I == 1 ? Child : I;
		}

		bool HasChildren(int I) const override
		{
			return I < 2;
		}

		int GetChildCount(int) const override
		{
			++Loads;
			return 1;
		}

		int GetChildRow(int I, int) const override
		{
			return I + 1;
		}

		void GetValue(int, int, TDataGridValue&) const override
		{
			++Reads;
		}
	};

	TOwnedLease Lease;
	auto& G = Lease.Host()->Create<TDataGrid>();
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Name", 100 } });
	G.DefaultRowHeight = 20;
	auto S = std::make_shared<TRecords>();
	G.SetSource(S);
	const auto Entries = [&]
	{
		return Detail::TStoredGridTestAccess::RowStateEntries(G);
	};
	const auto Filter = [&]
	{
		G.SetRowFilter(
			[&](const TDataGridSource&, int)
			{
				return S->Match;
			});
	};
	for (int I = 100; I < 124; ++I)
	{
		G.SetRowHeight(0, 43);
		S->Root = I;
		G.RefreshSource();
	}
	S->Root = 0;
	G.RefreshSource();
	S->Ids = 0;
	G.RefreshSource();
	CHECK(G.GetRowHeight(0) == 20 && Entries() == 0 && S->Ids < 10);
	G.SetRowHeight(0, 42);
	S->Match = false;
	Filter();
	G.RefreshSource();
	G.ClearFilters();
	CHECK(G.GetRowHeight(0) == 42);
	Filter();
	S->Root = 150;
	G.RefreshSource();
	S->Root = 0;
	G.RefreshSource();
	G.ClearFilters();
	CHECK(G.GetRowHeight(0) == 20 && Entries() == 0 && S->Reads == 0);

	S = std::make_shared<TRecords>();
	S->Tree = true;
	G.SetSource(S);
	G.ExpandAll();
	G.SetRowHeight(2, 47);
	G.SetExpanded(0, false);
	S->Loads = 0;
	G.RefreshSource();
	CHECK(S->Loads == 0);
	G.SetExpanded(0, true);
	CHECK(G.RowCount == 3 && G.GetExpanded(1) && G.GetRowHeight(2) == 47);
	G.SetExpanded(0, false);
	S->Child = 100;
	S->Loads = 0;
	G.RefreshSource();
	CHECK(S->Loads == 0);
	G.SetExpanded(0, true);
	CHECK(G.RowCount == 2 && !G.GetExpanded(1));
	G.SetExpanded(1, true);
	CHECK(G.GetRowHeight(2) == 20);
	G.SetRowHeight(2, 48);
	G.SetExpanded(0, false);
	S->Root = 200;
	G.RefreshSource();
	CHECK(Entries() == 0 && S->Reads == 0);
	S->Root = 0;
	S->Child = 1;
	G.RefreshSource();
	G.ExpandAll();
	G.SetRowHeight(2, 49);
	S->Match = false;
	Filter();
	G.RefreshSource();
	G.ClearFilters();
	CHECK(G.GetExpanded(1) && G.GetRowHeight(2) == 49);
	S->Match = true;
	Filter();
	for (int I = 100; I < 124; ++I)
	{
		G.SetExpanded(1, false);
		G.SetRowHeight(1, 45);
		S->Child = I;
		G.RefreshSource();
	}
	S->Child = 1;
	G.RefreshSource();
	CHECK(G.GetExpanded(1) && G.GetRowHeight(1) == 20 && Entries() < 10);
	G.ClearFilters();
	CHECK(!G.GetExpanded(1));
	for (int I = 100; I < 124; ++I)
	{
		G.ExpandAll();
		G.SetRowHeight(1, 40);
		S->Child = I;
		G.RefreshSource();
	}
	S->Child = 1;
	G.RefreshSource();
	CHECK(!G.GetExpanded(1) && G.GetRowHeight(1) == 20 && Entries() < 10 && S->Reads == 0);
}

void GridRefreshIdentities()
{
	struct TRecords final : TDataGridSource
	{
		std::vector<int> Ids{ 1, 2, 3 };
		mutable std::function<void()> OnRead;
		mutable int Reads = 0;

		int GetRowCount() const override
		{
			return static_cast<int>(Ids.size());
		}

		std::uint64_t GetRowId(int I) const override
		{
			++Reads;
			if (OnRead)
				std::exchange(OnRead, {})();
			return Ids.at(I);
		}

		void GetValue(int, int, TDataGridValue&) const override
		{
		}
	};

	TOwnedLease Lease;
	auto G = MakeComponent<TDataGrid>(TConstructionContext(Lease.Host()->GetContext()));
	G->Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Record", 100 } });
	G->RowSelect = true;
	auto S = std::make_shared<TRecords>();
	G->SetSource(S);
	G->SetSelectedRows(std::array{ 0, 2 });
	S->Ids[1] = 1;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			G->RefreshSource();
		}));
	S->Ids[1] = 2;
	S->OnRead = [&]
	{
		G->SetFocusedRow(1);
	};
	G->RefreshSource();
	CHECK(G->GetFocusedRow() == 1 && G->GetSelectedRows() == std::vector<int>({ 0, 2 }));
	S->OnRead = [&]
	{
		G->SetRowHeight(2, 47);
	};
	G->RefreshSource();
	CHECK(G->GetRowHeight(2) == 47);
	S->Ids = { 3, 4, 2, 1 };
	G->RefreshSource();
	CHECK(G->GetFocusedRow() == 2 && G->GetSelectedRows() == std::vector<int>({ 0, 3 }) && G->GetRowHeight(0) == 47);
	G->SelectCell({ 0, 1 }, true);
	CHECK(G->GetSelectedRows() == std::vector<int>({ 1, 2 }));
	S->Ids = { 3, 2, 5 };
	G->RefreshSource();
	CHECK(G->GetSelectedRows() == std::vector<int>{ 1 } && G->GetFocusedRow() == 1 && G->GetRowHeight(0) == 47);
	G->ResetRowHeight(0);
	G->SetSelectedRows({});
	G->SetFocusedRow(2);
	for (int I = 6; I < 70; ++I)
		S->Ids.push_back(I);
	G->RefreshSource();
	G->SetFocusedRow(G->RowCount - 1);
	S->Reads = 0;
	G->RefreshSource();
	CHECK(S->Reads < 6 && G->GetFocusedRow() == G->RowCount - 1);
	auto Next = std::make_shared<TRecords>();
	S->OnRead = [&]
	{
		G->SetSource(Next);
	};
	G->RefreshSource();
	CHECK(G->GetSource() == Next && G->RowCount == 3);
	Next->OnRead = [&]
	{
		G.reset();
	};
	G->RefreshSource();
	CHECK(!G);
}

void GridBatchFooter()
{
	struct TRecords final : TDataGridSource
	{
		mutable std::array<int, 3> Reads{};
		bool Overflow = false, Fail = false, Blank = false;
		int Value = 1;

		int GetRowCount() const override
		{
			return 100;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return I;
		}

		void GetValue(int I, int Field, TDataGridValue& V) const override
		{
			++Reads[Field];
			if (Blank && Field == 0)
				return;
			if (Fail && I == 99)
				throw std::runtime_error("Footer read failed.");
			V.Integer = Overflow && I == 0 ? INT64_MAX : Value;
		}
	};

	TOwnedLease Lease;
	auto& F = *Lease.Host();
	auto& G = F.Create<TDataGrid>();
	G.Parent = &F;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 385, 150 });
	std::array<TDataGridColumn, 4> Columns{};
	for (auto& C : Columns)
	{
		C.Width = 86;
		C.Kind = TDataGridColumnKind::Integer;
		C.Footer = TDataGridFooter::Sum;
	}
	Columns[3].Field = 0;
	Columns[3].Footer = TDataGridFooter::Average;
	Columns[3].Format = L"N0";
	G.Columns = TDataGridColumns(Columns);
	auto S = std::make_shared<TRecords>();
	G.SetSource(S);
	RealizeHost(F, TDesktopPolicy::VisibleNoActivate);
	const std::array Cells{ TGridCoord{ 0, 0 }, TGridCoord{ 3, 5 }, TGridCoord{ 1, 4 }, TGridCoord{ 1, 4 } };
	for (bool Batch : { false, true })
	{
		auto Update = [&]
		{
			if (Batch)
				G.UpdateCellValues(Cells);
			else
				G.UpdateCellValue(Cells.front());
		};
		S->Overflow = true;
		for (int I = 0; I < 2; ++I)
			CHECK(Throws<std::overflow_error>(Update));
		S->Overflow = false;
		S->Fail = true;
		for (int I = 0; I < 2; ++I)
			CHECK(Throws<std::runtime_error>(Update));
		S->Fail = false;
	}
	S->Value = 2;
	S->Reads = {};
	G.UpdateCellValues(Cells);
	CHECK((S->Reads == std::array{ 100, 100, 0 }));
	S->Reads = {};
	CHECK(G.GetFooterText(0) == L"200" && G.GetFooterText(1) == L"200" && G.GetFooterText(2) == L"100" && G.GetFooterText(3) == L"2");
	CHECK((S->Reads == std::array{ 0, 0, 0 }));
	S->Fail = true;
	RedrawWindow(G.GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Cell;
	CHECK(Grid && Grid->GetItem(0, 0, &Cell) == S_OK && Cell);
	auto Value = NativeAccessiblePattern<IValueProvider>(*Cell.Get(), UIA_ValuePatternId);
	BSTR Text = nullptr;
	CHECK(Value && Value->get_Value(&Text) == S_OK && Text && std::wstring_view(Text) == L"2");
	SysFreeString(Text);
	CHECK(S->Reads[0] > 0 && S->Reads[0] < 50 && S->Reads[1] < 50);
	S->Fail = false;

	int Measures = 0;
	G.GetOnMeasureRow().BindRuntime(F,
		[&](TComponent&, TDataGridMeasureRow& E)
		{
			if (E.Row == 0)
				++Measures;
		});
	G.RefreshRowHeights();
	G.GetRowHeight(0);
	Measures = 0;
	G.UpdateCellValues(std::array{ TGridCoord{ 0, 0 }, TGridCoord{ 1, 1 }, TGridCoord{ 1, 0 } });
	CHECK(Measures == 1);
	G.GetOnMeasureRow().Clear();

	// Null cells are compatible with either projection. A non-null value must
	// match both columns, even when the first column already computed the sum.
	Columns[0].Field = 0;
	Columns[3].Kind = TDataGridColumnKind::Float;
	Columns[3].Footer = TDataGridFooter::Sum;
	for (int Order = 0; Order < 2; ++Order)
	{
		auto Test = MakeComponent<TDataGrid>(TConstructionContext(F.GetContext()));
		Test->Columns = TDataGridColumns(Columns);
		auto Good = std::make_shared<TRecords>();
		Good->Blank = true;
		Test->SetSource(Good);
		const auto Reject = [&](auto Update)
		{
			bool Rejected = false;
			try
			{
				Update();
			}
			catch (const std::invalid_argument& Error)
			{
				Rejected = std::string_view(Error.what()) == "Grid source value does not match the column kind.";
			}
			CHECK(Rejected);
			CHECK(Test->GetSource() == Good && Test->GetFooterText(0).empty() && Test->GetFooterText(3).empty() && Test->GetFooterText(1) == L"100");
		};
		Reject(
			[&]
			{
				Test->SetSource(S);
			});
		Good->Blank = false;
		Good->Value = 2;
		Reject(
			[&]
			{
				Test->RefreshSource();
			});
		Reject(
			[&]
			{
				Test->UpdateCellValues(Cells);
			});
		std::swap(Columns[0], Columns[3]);
	}
}

void GridPackedRows()
{
	TOwnedLease Lease;
	auto& G = Lease.Host()->Create<TDataGrid>();
	std::array<TDataGridColumn, 4> Columns{};
	Columns[1].Kind = TDataGridColumnKind::Integer;
	Columns[2].Kind = TDataGridColumnKind::Float;
	Columns[3].Kind = TDataGridColumnKind::Time;
	G.Columns = TDataGridColumns(Columns);
	auto Rows = G.CreateRows();
	TDataGridRows Expected(G.GetColumns());
	TDataGridValue V;
	int Growths = 0;
	for (int I = 0; I < 96; ++I)
	{
		const auto Before = Detail::TStoredGridTestAccess::Capacity(*Rows);
		for (auto* Storage : { Rows.get(), &Expected })
		{
			V.Text = std::wstring(90, L'x');
			Storage->SetValue(I, 0, V);
			if (I % 4)
				V.Text = std::to_wstring(I);
			else
				V.Clear();
			Storage->SetValue(I, 0, V);
			if (I % 2)
			{
				V.Integer = I;
				Storage->SetValue(I, 1, V);
			}
			V.Float = -I * 0.25;
			Storage->SetValue(I, 2, V);
			V.Time = std::chrono::milliseconds(I);
			Storage->SetValue(I, 3, V);
		}
		G.RefreshSource();
		Growths += Before != Detail::TStoredGridTestAccess::Capacity(*Rows);
	}
	CHECK(Growths < 32);
	const auto Verify = [&]
	{
		CHECK(Rows->GetRowCount() == Expected.GetRowCount() && Rows->GetNewRowId() == Expected.GetNewRowId());
		for (int I = 0; I < Rows->GetRowCount(); ++I)
		{
			CHECK(Rows->GetRowId(I) == Expected.GetRowId(I));
			for (int Field = 0; Field < 4; ++Field)
			{
				TDataGridValue A, B;
				Rows->GetValue(I, Field, A);
				Expected.GetValue(I, Field, B);
				CHECK(A.Compare(B) == 0);
			}
		}
	};
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Rows->DeleteRows(std::array{ 1, 96 });
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Rows->DeleteRows(std::array{ 2, -1 });
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Rows->DeleteRows(std::array{ 20, 3, 20 });
		}));
	Rows->DeleteRows({});
	Verify();
	Rows->DeleteRows(std::array{ 7, 0, 45, 95, 6 });
	for (int I : { 95, 45, 7, 6, 0 })
		Expected.DeleteRow(I);
	G.RefreshSource();
	Verify();
	Rows->Compact();
	CHECK(Detail::TStoredGridTestAccess::Capacity(*Rows) == static_cast<size_t>(Expected.GetRowCount()));
	Verify();
	std::vector<int> All(Rows->GetRowCount());
	std::iota(All.begin(), All.end(), 0);
	Rows->DeleteRows(All);
	while (Expected.GetRowCount())
		Expected.DeleteRow(Expected.GetRowCount() - 1);
	Rows->Compact();
	G.RefreshSource();
	Verify();
	CHECK(G.RowCount == 0 && Detail::TStoredGridTestAccess::Capacity(*Rows) == 0);
}

// A structure notification can pump the paint before RefreshSource returns.
LRESULT CALLBACK RecordGridDamage(HWND W, UINT Message, WPARAM A, LPARAM B, UINT_PTR, DWORD_PTR Data)
{
	if (Message == WM_PAINT)
	{
		const auto Total = reinterpret_cast<HRGN>(Data);
		const auto Part = CreateRectRgn(0, 0, 0, 0);
		GetUpdateRgn(W, Part, FALSE);
		CombineRgn(Total, Total, Part, RGN_OR);
		DeleteObject(Part);
	}
	return DefSubclassProc(W, Message, A, B);
}

void VirtualGridSort()
{
	GridStableOrder();
	GridTextAndRowPainting();
	GridRefreshIdentities();
	GridRetiredRows();
	GridBatchFooter();
	GridPackedRows();

	struct TSource final : TDataGridSource
	{
		std::vector<int> Ids;
		mutable int Reads = 0;
		bool Delegate = false, BadOrder = false;

		int GetRowCount() const override
		{
			return static_cast<int>(Ids.size());
		}

		std::uint64_t GetRowId(int I) const override
		{
			return Ids.at(I);
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			++Reads;
			const int Id = Ids.at(Row);
			if (Field == 5)
				V.Integer = Id % 3;
			else if (Field == 1)
				V.Integer = Id / 3;
			else if (Id != 0)
				V.Text = std::to_wstring(Id);
		}

		bool GetSortOrder(std::span<const TDataGridSortField> Keys, std::span<int> Rows) const override
		{
			if (!Delegate)
				return false;
			CHECK(Keys.size() == 1 && Keys.front().Field == 5);
			if (BadOrder)
				Rows[0] = Rows[1];
			else
				std::reverse(Rows.begin(), Rows.end());
			return true;
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 320, 132 });
	using K = TDataGridColumnKind;
	using D = TListSortIndicator;
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Group", 80, 24, {}, true, false, 5, K::Integer },
		TDataGridColumn{ L"Place", 80, 24, {}, true, false, 1, K::Integer }, TDataGridColumn{ L"Bib", 80 } });
	auto Source = std::make_shared<TSource>();
	for (int I = 0; I < 60; ++I)
		Source->Ids.push_back(I);
	G.SetSource(Source);
	G.SelectCell({ 1, 11 });
	G.SelectCell({ 1, 13 }, true);
	G.TopRow = 6;
	Source->Reads = 0;
	G.Sort(0);
	CHECK(Source->Reads == 60 && G.GetRowId(1) == 3 && G.GetRowId(20) == 1 && G.GetRowId(40) == 2);
	CHECK(G.GetRowId(G.TopRow) == 6 && G.GetRowId(G.GetCurrentCell().Row) == 13);
	CHECK(G.IsSelected({ 1, 43 }) && G.IsSelected({ 1, 4 }) && G.IsSelected({ 1, 24 }) && !G.IsSelected({ 1, 5 }));
	G.ClearSort();
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	int Sorts = 0;
	G.GetOnSortChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Sorts;
			CHECK(G.GetRowId(G.GetCurrentCell().Row) == 13);
		});
	int Changes = 0;
	G.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	const auto Click = [&](int Col, WPARAM Flags = 0)
	{
		const auto R = G.CellRect({ Col, -1 });
		const auto Hit = MAKELPARAM(R.left + 8, R.top + 5);
		SendMessageW(G.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON | Flags, Hit);
		SendMessageW(G.GetHandle(), WM_LBUTTONUP, Flags, Hit);
	};
	auto Raw = NativeAccessibleRaw(G);
	auto Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
	SAFEARRAY* Headers = nullptr;
	CHECK(Table && Table->GetColumnHeaders(&Headers) == S_OK && Headers);
	LONG Index = 0;
	Microsoft::WRL::ComPtr<IUnknown> Part;
	CHECK(SafeArrayGetElement(Headers, &Index, Part.GetAddressOf()) == S_OK && Part);
	SafeArrayDestroy(Headers);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Header;
	CHECK(Part.As(&Header) == S_OK);
	Click(0);
	CHECK(G.GetSortIndicator(0) == D::Ascending && G.GetRowId(1) == 3);
	VARIANT Status{};
	CHECK(Header->GetPropertyValue(UIA_ItemStatusPropertyId, &Status) == S_OK && Status.vt == VT_BSTR &&
		std::wstring_view(Status.bstrVal) == L"Sorted ascending");
	VariantClear(&Status);
	Click(0);
	CHECK(G.GetRowId(0) == 2 && G.GetRowId(1) == 5 && G.GetSortIndicator(0) == D::Descending);
	Click(1, MK_SHIFT);
	CHECK(G.GetSortKeys().size() == 2 && G.GetSortIndicator(1) == D::Ascending);
	Click(1, MK_SHIFT);
	CHECK(G.GetRowId(0) == 59 && G.GetRowId(1) == 56 && G.GetSortIndicator(1) == D::Descending);
	CHECK(G.GetRowId(G.TopRow) == 6 || G.TopRow > 50);
	Click(0, MK_CONTROL);
	CHECK(G.GetSortKeys().empty() && G.GetRowId(1) == 1 && Changes == 0);
	CHECK(Sorts == 5);
	Click(0, MK_CONTROL);
	CHECK(Sorts == 5);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Header.Get(), UIA_InvokePatternId);
	CHECK(Invoke && Invoke->Invoke() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(G.GetSortIndicator(0) == D::Ascending);
	G.ClearSort();
	G.SelectCell({ 1, 17 });
	G.TopRow = 10;
	std::reverse(Source->Ids.begin(), Source->Ids.end());
	G.RefreshSource();
	CHECK(G.GetCurrentCell().Row == 42 && G.IsSelected({ 1, 42 }) && G.TopRow == 10);
	const auto GridWindow = G.GetHandle();
	auto Items = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Held;
	CHECK(Items && Items->GetItem(11, 1, &Held) == S_OK && Held);
	UpdateWindow(GridWindow);
	const auto Damage = CreateRectRgn(0, 0, 0, 0);
	CHECK(SetWindowSubclass(GridWindow, RecordGridDamage, 33, reinterpret_cast<DWORD_PTR>(Damage)));
	G.SetSource(Source);
	UpdateWindow(GridWindow);
	RECT Bounds{};
	CHECK(GetRgnBox(Damage, &Bounds) == NULLREGION);
	VARIANT Name{};
	CHECK(Held->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR);
	VariantClear(&Name);
	std::swap(Source->Ids[11], Source->Ids[13]);
	G.RefreshSource();
	UpdateWindow(GridWindow);
	CHECK(RemoveWindowSubclass(GridWindow, RecordGridDamage, 33));
	CHECK(G.TopRow == 10 && G.GetCurrentCell().Row == 42);
	for (int Row = 10; Row <= 13; ++Row)
	{
		const auto Cell = G.CellRect({ 0, Row });
		CHECK(bool(PtInRegion(Damage, Cell.left + 2, Cell.top + 2)) == (Row == 11 || Row == 13));
	}
	DeleteObject(Damage);
	std::swap(Source->Ids[11], Source->Ids[13]);
	G.SetSource(Source);
	G.TopRow = 49;
	std::array<int, 12> Map{ 55, 54, 49, 43, 42, 41, 40, 39, 38, 37, 36, 35 };
	G.SetRowMap(Map);
	CHECK(G.GetCurrentCell().Row == 4 && G.IsSelected({ 1, 4 }) && G.TopRow == 2);
	G.GetOnSortCompare().BindRuntime(Root,
		[&](TComponent&, TDataGridSortCompare& Compare)
		{
			CHECK(Compare.Column == 2 && Compare.Field == 2);
			Compare.Result = std::stoi(std::wstring(Compare.First.GetText())) - std::stoi(std::wstring(Compare.Second.GetText()));
		});
	G.Sort(2);
	CHECK(G.GetRowId(0) == 4 && G.GetRowId(2) == 10);
	G.GetOnSortCompare().Clear();
	G.ClearSort();
	Source->Delegate = true;
	G.Sort(0);
	CHECK(G.GetSourceRow(0) == 35 && G.GetRowId(G.GetCurrentCell().Row) == 17);
	Source->BadOrder = true;
	bool Rejected = false;
	try
	{
		G.Sort(0, D::Descending);
	}
	catch (const std::invalid_argument&)
	{
		Rejected = true;
	}
	CHECK(Rejected && G.GetSourceRow(0) == 35 && G.GetSortIndicator(0) == D::Ascending);
	G.ClearSort();
	CHECK(G.GetSourceRow(0) == 55 && G.GetCurrentCell().Row == 4);
	Source->Delegate = false;
	G.ClearRowMap();
	G.Sort(2);
	CHECK(G.GetRowId(0) == 0 && G.GetRowId(1) == 1 && G.GetRowId(2) == 10 && Changes == 0 && Sorts == 6);
	G.ClearSort();
	G.TopRow = 40;
	Source->Ids.resize(2);
	G.RefreshSource();
	CHECK(G.TopRow == 0 && G.RowCount == 2 && G.GetCurrentCell().Row == 1);
}

void VirtualGridPopupDisposal()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "PopupOwner";
	const auto FormData = WriteForm(CaptureForm(Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	enum class TDispose
	{
		Host,
		Grid,
		Both
	};
	for (auto Dispose : { TDispose::Host, TDispose::Grid, TDispose::Both })
		for (bool Filter : { true, false })
		{
			TComponentPtr<TDataGrid> Separate;
			HWND Popup = nullptr;
			{
				auto Loaded = LoadForm(Root.GetContext(), FormData);
				auto& Form = Loaded.GetRoot();
				// A dynamically hosted page can outlive the form whose windows it uses.
				if (Dispose != TDispose::Both)
					Separate = MakeComponent<TDataGrid>(TConstructionContext(Root.GetContext()));
				auto& G = Separate ? *Separate : Form.Create<TDataGrid>();
				G.Parent = &Form;
				G.AllowFiltering = true;
				TDataGridColumn Notes{ L"Notes", 160 };
				Notes.Editor = TDataGridEditor::PopupMemo;
				G.Columns = TDataGridColumns(std::array{ Notes });
				G.Rows = TStringList(std::array<std::wstring_view, 2>{ L"One", L"Two" });
				Form.Show();
				SetFocus(G.GetHandle());
				if (Filter)
				{
					TScopedKeyboardState Keys;
					auto Table = ReadKeyboardTable();
					Table[VK_MENU] = Table[VK_LMENU] = 0x80;
					Keys.Set(Table);
					SendMessageW(G.GetHandle(), WM_SYSKEYDOWN, VK_DOWN, 1LL << 29);
					CHECK(G.GetOpenFilterColumn() == 0);
				}
				else
				{
					CHECK(G.BeginEdit());
					auto& Editor = static_cast<TPopupMemoEdit&>(*G.GetEditor());
					Editor.DropDown();
					CHECK(Editor.GetDroppedDown());
				}
				Popup = GetActiveWindow();
				CHECK(Popup && Popup != Form.GetHandle());
				if (Dispose == TDispose::Grid)
				{
					Separate.reset();
					CHECK(!IsWindow(Popup));
				}
			}
			CHECK(!IsWindow(Popup));
			if (Separate)
				CHECK(!Separate->GetHandle() && !Separate->GetEditor() && Separate->GetOpenFilterColumn() == -1);
			CHECK(!Lease.App().GetLastException());
		}
}

void VirtualGridFilterAccess()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "FilterOptions";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Grid";
	G.Parent = &Root;
	std::array Columns{ TDataGridColumn{ L"Name" }, TDataGridColumn{ L"Note" } };
	CHECK(!G.AllowFiltering && Columns[0].AllowFilter);
	Columns[1].AllowFilter = false;
	G.Columns = TDataGridColumns(Columns);
	G.Rows = TStringList(std::array<std::wstring_view, 4>{ L"One", L"A", L"Two", L"B" });
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto Button = [&](LONG Col)
	{
		auto Raw = NativeAccessibleRaw(G);
		auto Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
		SAFEARRAY* Headers = nullptr;
		CHECK(Table && Table->GetColumnHeaders(&Headers) == S_OK && Headers);
		Microsoft::WRL::ComPtr<IUnknown> Part;
		CHECK(SafeArrayGetElement(Headers, &Col, Part.GetAddressOf()) == S_OK && Part);
		SafeArrayDestroy(Headers);
		Microsoft::WRL::ComPtr<IRawElementProviderFragment> Header, Child;
		CHECK(Part.As(&Header) == S_OK && Header->Navigate(NavigateDirection_FirstChild, &Child) == S_OK);
		return Child;
	};
	CHECK(!Button(0));
	G.OpenFilter(0);
	CHECK(G.GetOpenFilterColumn() == -1);
	TDataGridValue V;
	V.Text = L"A";
	G.SetColumnFilter(1, std::array{ V });
	CHECK(G.RowCount == 1 && G.HasColumnFilter(1));
	G.AllowFiltering = true;
	auto Held = Button(0);
	CHECK(Held && !Button(1));
	G.OpenFilter(1);
	CHECK(G.GetOpenFilterColumn() == -1);
	G.SelectCell({ 1, 0 });
	{
		TScopedKeyboardState Keys;
		auto Table = ReadKeyboardTable();
		Table[VK_MENU] = Table[VK_LMENU] = 0x80;
		Keys.Set(Table);
		SendMessageW(G.GetHandle(), WM_SYSKEYDOWN, VK_DOWN, 1LL << 29);
	}
	CHECK(G.GetOpenFilterColumn() == -1);
	G.OpenFilter(0);
	CHECK(G.GetOpenFilterColumn() == 0);
	G.AllowFiltering = false;
	UiaRect Bounds{};
	CHECK(Held->get_BoundingRectangle(&Bounds) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(G.GetOpenFilterColumn() == -1 && !Button(0) && G.RowCount == 1);
	G.AllowFiltering = true;
	G.OpenFilter(0);
	CHECK(G.GetOpenFilterColumn() == 0);
	Columns[0].AllowFilter = false;
	G.Columns = TDataGridColumns(Columns);
	CHECK(!Button(0) && G.GetOpenFilterColumn() == -1 && G.RowCount == 1 && G.HasColumnFilter(1));
	auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	const auto& Copy = *GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Grid").Get();
	CHECK(Copy.GetAllowFiltering() && !Copy.GetColumns().Get(0).AllowFilter && Copy.GetRowCount() == 2);
	CHECK(!Lease.App().GetLastException());
}

void VirtualGridConditions()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	using K = TDataGridColumnKind;
	using O = TDataGridFilterOp;
	std::array<TDataGridColumn, 6> Columns{};
	std::array Kinds{ K::Text, K::Integer, K::Float, K::Currency, K::Date, K::DateTime };
	for (int C = 0; C < 6; ++C)
		Columns[C].Kind = Kinds[C];
	G.Columns = TDataGridColumns(Columns);
	auto Rows = G.CreateRows(4);
	SYSTEMTIME Local{};
	GetLocalTime(&Local);
	using namespace std::chrono;
	const auto Today = sys_days(year(Local.wYear) / Local.wMonth / Local.wDay);
	const auto Date = [&](int Offset)
	{
		const year_month_day D(Today + days(Offset));
		return TCivilDate(int(D.year()), int(unsigned(D.month())), int(unsigned(D.day())));
	};
	TDataGridValue V;
	for (int R = 0; R < 3; ++R)
	{
		V.Text = R == 0 ? L"Sea" : R == 1 ? L"seaside" : L"Land";
		Rows->SetValue(R, 0, V);
		V.Integer = R + 1;
		Rows->SetValue(R, 1, V);
		V.Float = R + 0.5;
		Rows->SetValue(R, 2, V);
		V.Currency = TDecimal(100 + R, 2);
		Rows->SetValue(R, 3, V);
		V.Date = Date(R - 1);
		Rows->SetValue(R, 4, V);
		V.DateTime = TCivilDateTime(Date(R - 1), 23, 59, 59, 999);
		Rows->SetValue(R, 5, V);
	}
	G.RefreshSource();
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	std::vector<int> Changed;
	G.GetOnFilterChange().BindRuntime(Root,
		[&](TComponent&)
		{
			Changed.push_back(G.RowCount);
		});
	TDataGridValue A, B;
	A.Text = L"Sea";
	G.SetColumnCondition(0, { O::Contains, A });
	CHECK(G.RowCount == 2);
	G.SetColumnCondition(0, { O::Contains, A, {}, true });
	CHECK(G.RowCount == 1 && G.GetSourceRow(0) == 0);
	G.SetColumnFilter(0, std::array{ A });
	CHECK(G.RowCount == 1 && !G.GetColumnCondition(0));
	G.ClearFilters();
	A.Integer = 2;
	B.Integer = 3;
	for (auto [Op, N] : std::array{ std::pair{ O::Equal, 1 }, std::pair{ O::Less, 1 }, std::pair{ O::LessEqual, 2 }, std::pair{ O::Greater, 1 },
			 std::pair{ O::GreaterEqual, 2 } })
	{
		G.SetColumnCondition(1, { Op, A });
		CHECK(G.RowCount == N);
	}
	G.SetColumnCondition(1, { O::Between, A, B });
	CHECK(G.RowCount == 2 && G.GetSourceRow(0) == 1);
	bool Rejected = false;
	try
	{
		G.SetColumnCondition(1, { O::Between, B, A });
	}
	catch (const std::invalid_argument&)
	{
		Rejected = true;
	}
	CHECK(Rejected && G.RowCount == 2);
	A.Float = 1.5;
	G.SetColumnCondition(2, { O::LessEqual, A });
	CHECK(G.RowCount == 1 && G.GetSourceRow(0) == 1);
	G.ClearFilters();
	A.Currency = TDecimal(101, 2);
	G.SetColumnCondition(3, { O::Equal, A });
	CHECK(G.RowCount == 1 && G.GetSourceRow(0) == 1);
	G.ClearFilters();
	A.Date = Date(-1);
	B.Date = Date(0);
	G.SetColumnCondition(4, { O::Between, A, B });
	CHECK(G.RowCount == 2);
	G.ClearFilters();
	for (auto [Op, I] : std::array{ std::pair{ O::Yesterday, 0 }, std::pair{ O::Today, 1 }, std::pair{ O::Tomorrow, 2 } })
	{
		G.SetColumnCondition(5, { Op });
		CHECK(G.RowCount == 1 && G.GetSourceRow(0) == I);
	}
	DWORD Start = 0;
	CHECK(GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER, reinterpret_cast<wchar_t*>(&Start), 2));
	const int Day = (weekday(Today).iso_encoding() - 1 + 7 - Start) % 7;
	G.SetColumnCondition(5, { O::ThisWeek });
	CHECK(G.RowCount == 1 + (Day > 0) + (Day < 6) && G.GetSourceRow(0) == (Day == 0 ? 1 : 0));
	G.SetColumnCondition(5, { O::ThisMonth });
	CHECK(G.RowCount == 1 + (Date(-1).GetMonth() == Local.wMonth) + (Date(1).GetMonth() == Local.wMonth));
	G.SetColumnCondition(5, { O::ThisYear });
	CHECK(G.RowCount == 1 + (Date(-1).GetYear() == Local.wYear) + (Date(1).GetYear() == Local.wYear));
	G.ClearFilters();
	CHECK(Changed.empty());
	G.AllowFiltering = true;
	int Opened = 0;
	G.GetOnHeaderButtonClick().BindRuntime(Root,
		[&](TComponent&, TDataGridHeaderButton& Button)
		{
			++Opened;
			if (Opened == 1)
			{
				Button.Allow = false;
				TDataGridValue Part;
				Part.Text = L"Sea";
				G.SetColumnCondition(Button.Column, { O::Contains, Part });
			}
		});
	G.OpenFilter(0);
	CHECK(Opened == 1 && G.RowCount == 2 && Changed.empty() && G.GetOpenFilterColumn() == -1);
	G.OpenFilter(0);
	SendMessageW(FindWindowExW(GetActiveWindow(), nullptr, L"Button", L"OK"), BM_CLICK, 0, 0);
	CHECK(Changed.empty() && G.GetColumnCondition(0).has_value());
	G.OpenFilter(0);
	SendMessageW(FindWindowExW(GetActiveWindow(), nullptr, L"Button", L"Clear filter"), BM_CLICK, 0, 0);
	CHECK((Changed == std::vector<int>{ 4 } && !G.HasColumnFilter(0)));
	CHECK(!Lease.App().GetLastException());
}

void LargeFilterChoices()
{
	struct TSource final : TDataGridSource
	{
		int GetRowCount() const override
		{
			return 65600;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return I + 1;
		}

		void GetValue(int Row, int, TDataGridValue& V) const override
		{
			++Reads;
			V.Text = Row == GetRowCount() - 1 ? L"Zebra" : L"Item " + std::to_wstring(Row);
		}

		mutable int Reads = 0;
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 168 });
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Name", 200 } });
	G.AllowFiltering = true;
	const auto Source = std::make_shared<TSource>();
	const int Last = Source->GetRowCount() - 1;
	G.SetSource(Source);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	G.OpenFilter(0);
	const auto Popup = GetActiveWindow();
	const auto Search = GetFocus();
	const auto Window = FindWindowExW(Popup, nullptr, L"ListBox", nullptr);
	const auto Ref = Detail::TCommandTestAccess::ContextSource(Window);
	CHECK(Ref && Ref.Get()->GetHandle() == Window);
	auto& List = static_cast<TCheckListBox&>(*Ref.Get());
	CHECK(SendMessageW(Window, LB_GETCOUNT, 0, 0) == Last + 1);
	SendMessageW(FindWindowExW(Popup, nullptr, L"Button", L"Select all"), BM_CLICK, 0, 0);
	CHECK(!List.GetCheckedIndices().GetCount());
	SCROLLINFO Scroll{ sizeof(Scroll), SIF_POS };
	Scroll.nPos = Last;
	const int Bottom = SetScrollInfo(Window, SB_VERT, &Scroll, FALSE);
	CHECK(Bottom > 65535);
	SendMessageW(Window, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, Bottom), 0);
	CHECK(SendMessageW(Window, LB_GETTOPINDEX, 0, 0) == Bottom);
	RECT R{};
	CHECK(SendMessageW(Window, LB_GETITEMRECT, Last, reinterpret_cast<LPARAM>(&R)) != LB_ERR);
	const LPARAM Point = MAKELPARAM(8, (R.top + R.bottom) / 2);
	SendMessageW(Window, WM_LBUTTONDOWN, MK_LBUTTON, Point);
	SendMessageW(Window, WM_LBUTTONUP, 0, Point);
	CHECK(List.GetCheckedIndices().Contains(Last));
	SendMessageW(Window, WM_KEYDOWN, VK_HOME, 0);
	SendMessageW(Window, WM_CHAR, L'z', 0);
	CHECK(List.GetCurrentIndex() == Last);
	SendMessageW(Window, WM_KEYDOWN, VK_SPACE, 0);
	CHECK(!List.GetCheckedIndices().Contains(Last));
	const auto Reads = Source->Reads;
	SetWindowTextW(Search, L"Zebr");
	CHECK(List.GetItemCount() == 1);
	{
		using Microsoft::WRL::ComPtr;
		auto Raw = NativeAccessibleRaw(List);
		ComPtr<IRawElementProviderFragment> Parent, Child;
		CHECK(Raw.As(&Parent) == S_OK && Parent->Navigate(NavigateDirection_FirstChild, &Child) == S_OK && Child);
		ComPtr<IRawElementProviderSimple> Row;
		CHECK(Child.As(&Row) == S_OK);
		VARIANT Name{};
		CHECK(Row->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"Zebra");
		VariantClear(&Name);
		auto Toggle = NativeAccessiblePattern<IToggleProvider>(*Row.Get(), UIA_TogglePatternId);
		auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*Row.Get(), UIA_SelectionItemPatternId);
		CHECK(Select->Select() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Toggle->Toggle() == S_OK);
		DrainAccessibleSourceCommands();
		ToggleState State{};
		CHECK(List.GetCurrentIndex() == 0 && Toggle->get_ToggleState(&State) == S_OK && State == ToggleState_On);
	}
	SetWindowTextW(Search, L"Item 55");
	SetWindowTextW(Search, L"");
	CHECK(Source->Reads == Reads && List.GetCheckedIndices() == TIndexSet{ static_cast<std::size_t>(Last) });
	SendMessageW(FindWindowExW(Popup, nullptr, L"Button", L"OK"), BM_CLICK, 0, 0);
	CHECK(G.RowCount == 1 && G.GetSourceRow(0) == Last && !Lease.App().GetLastException());
}

void VirtualGridFilter()
{
	struct TSource final : TDataGridSource
	{
		int GetRowCount() const override
		{
			return 600;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return 5000 + I;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			if (Field == 5)
				V.Integer = Row % 5;
			else if (Field == 1)
				V.Text = L"Item " + std::to_wstring(Row);
			else
				V.Currency = TDecimal(Row * 25, 2);
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 168 });
	using K = TDataGridColumnKind;
	std::array Cols{ TDataGridColumn{ L"Bucket", 80, 24, {}, true, false, 5, K::Integer }, TDataGridColumn{ L"Name", 140, 24, {}, true, false, 1 },
		TDataGridColumn{ L"Cost", 100, 24, {}, true, false, 2, K::Currency } };
	G.Columns = TDataGridColumns(Cols);
	G.SetSource(std::make_shared<TSource>());
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	G.SelectCell({ 1, 80 });
	G.SelectCell({ 1, 82 }, true);
	G.TopRow = 70;
	int Calls = 0;
	std::vector<int> FilteredCounts;
	G.GetOnFilterChange().BindRuntime(Root,
		[&](TComponent&)
		{
			FilteredCounts.push_back(G.RowCount);
			CHECK(G.GetSourceRow(G.GetCurrentCell().Row) == 555);
		});
	G.SetRowFilter(
		[&](const TDataGridSource&, int Row)
		{
			++Calls;
			return Row % 2 == 0;
		});
	CHECK(Calls == 600 && G.RowCount == 300 && G.TopRow == 35 && G.GetCurrentCell().Row == 41);
	CHECK(G.IsSelected({ 1, 40 }) && G.IsSelected({ 1, 41 }) && !G.IsSelected({ 1, 42 }));
	TDataGridValue Zero;
	Zero.Integer = 0;
	G.SetColumnFilter(0, std::array{ Zero });
	CHECK(Calls == 1200 && G.HasColumnFilter(0) && G.RowCount == 60 && G.TopRow == 7 && G.GetCurrentCell().Row == 8);
	CHECK(G.IsSelected({ 1, 8 }) && !G.IsSelected({ 1, 9 }));
	G.Sort(1);
	const auto Current = G.GetCurrentCell();
	const int Top = G.TopRow;
	Cols[2].Format = L"N2";
	Cols[1].Caption = L"Item";
	Cols[0].Width = 92;
	Cols[0].Alignment = THeaderAlignment::Left;
	Calls = 0;
	G.Columns = TDataGridColumns(Cols);
	CHECK(Calls == 0 && G.GetCurrentCell() == Current && G.TopRow == Top && G.IsSelected(Current) && G.GetSortKeys().size() == 1);
	std::swap(Cols[1], Cols[2]);
	G.Columns = TDataGridColumns(Cols);
	CHECK(G.GetCurrentCell().Col == 2 && G.GetSortKeys().front().Column == 2 && G.TopRow == Top && G.IsSelected({ 2, Current.Row }));
	Cols[0].Visible = false;
	G.Columns = TDataGridColumns(Cols);
	CHECK(G.RowCount == 300 && G.GetCurrentCell().Col == 1 && G.GetRowId(G.GetCurrentCell().Row) == 5080);
	G.ClearSort();
	G.ClearFilters();
	CHECK(G.RowCount == 600);
	G.SelectCell({ 1, 0 });
	CHECK(G.FindCell(L"item 587", { 1, false, true, false }) && G.GetCurrentCell().Row == 587 && G.TopRow > 570);
	CHECK(!G.FindCell(L"item 587", { 1, false, true, true }) && G.GetCurrentCell().Row == 587);
	CHECK(G.FindCell(L"Item 1", { 1, false, true, true }) && G.GetCurrentCell().Row == 1);
	CHECK(G.FindCell(L"tem 59", { 1, true }) && G.GetCurrentCell().Row == 599);
	CHECK(G.FindCell(G.GetDisplayText({ 0, 22 }), { {}, false, true }) && G.GetCurrentCell().Col == 0 && G.GetCurrentCell().Row == 22);
	G.SelectCell({ 1, 8 });
	CHECK(FilteredCounts.empty());
	G.AllowFiltering = true;
	const auto R = G.CellRect({ 1, -1 });
	const auto P = MAKELPARAM(R.right - MulDiv(11, GetDpiForWindow(G.GetHandle()), 96), R.top + 5);
	int Requests = 0;
	bool Veto = true;
	G.GetOnHeaderButtonClick().BindRuntime(Root,
		[&](TComponent&, TDataGridHeaderButton& Button)
		{
			++Requests;
			CHECK(Button.Column == 1 && Button.ButtonRect.left > R.left && Button.ButtonRect.right <= R.right && Button.ButtonRect.top == R.top &&
				Button.ButtonRect.bottom == R.bottom);
			Button.Allow = !Veto;
		});
	SendMessageW(G.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, P);
	SendMessageW(G.GetHandle(), WM_LBUTTONUP, 0, P);
	CHECK(Requests == 1 && G.GetOpenFilterColumn() == -1);
	Veto = false;
	SendMessageW(G.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, P);
	SendMessageW(G.GetHandle(), WM_LBUTTONUP, 0, P);
	CHECK(G.GetOpenFilterColumn() == 1 && G.GetSortKeys().empty());
	const auto Popup = GetActiveWindow();
	CHECK(Popup && Popup != Root.GetHandle());
	const auto Search = GetFocus();
	CHECK(Search && IsChild(Popup, Search));
	const auto List = FindWindowExW(Popup, nullptr, L"ListBox", nullptr);
	CHECK(List && SendMessageW(List, LB_GETCOUNT, 0, 0) == 600);
	SetWindowTextW(Search, L"Item 555");
	CHECK(SendMessageW(List, LB_GETCOUNT, 0, 0) == 1);
	const auto All = FindWindowExW(Popup, nullptr, L"Button", L"Select all");
	CHECK(All);
	SendMessageW(All, BM_CLICK, 0, 0);
	SendMessageW(List, LB_SETCURSEL, 0, 0);
	SendMessageW(List, WM_KEYDOWN, VK_SPACE, 0);
	const auto OK = FindWindowExW(Popup, nullptr, L"Button", L"OK");
	CHECK(OK);
	SendMessageW(OK, BM_CLICK, 0, 0);
	CHECK(G.GetOpenFilterColumn() == -1 && G.RowCount == 1 && G.GetSourceRow(0) == 555);
	CHECK(FilteredCounts == std::vector<int>{ 1 });
	auto Raw = NativeAccessibleRaw(G);
	auto Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
	SAFEARRAY* Headers = nullptr;
	CHECK(Table && Table->GetColumnHeaders(&Headers) == S_OK && Headers);
	LONG Index = 1;
	Microsoft::WRL::ComPtr<IUnknown> Part;
	CHECK(SafeArrayGetElement(Headers, &Index, Part.GetAddressOf()) == S_OK && Part);
	SafeArrayDestroy(Headers);
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Header, Button;
	CHECK(Part.As(&Header) == S_OK && Header->Navigate(NavigateDirection_FirstChild, &Button) == S_OK && Button);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> ButtonRaw;
	CHECK(Button.As(&ButtonRaw) == S_OK);
	auto Expand = NativeAccessiblePattern<IExpandCollapseProvider>(*ButtonRaw.Get(), UIA_ExpandCollapsePatternId);
	CHECK(Requests == 2);
	Veto = true;
	CHECK(Expand && Expand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Requests == 3 && G.GetOpenFilterColumn() == -1);
	Veto = false;
	CHECK(Expand && Expand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	ExpandCollapseState Open{};
	CHECK(Expand->get_ExpandCollapseState(&Open) == S_OK && Open == ExpandCollapseState_Expanded);
	CHECK(Expand->Collapse() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(G.GetOpenFilterColumn() == -1 && G.RowCount == 1);
	const auto KeyboardOpen = [&]
	{
		TScopedKeyboardState Keys;
		auto Table = ReadKeyboardTable();
		Table[VK_MENU] = Table[VK_LMENU] = 0x80;
		Keys.Set(Table);
		SendMessageW(G.GetHandle(), WM_SYSKEYDOWN, VK_DOWN, 1LL << 29);
	};
	Veto = true;
	KeyboardOpen();
	CHECK(Requests == 5 && G.GetOpenFilterColumn() == -1);
	Veto = false;
	KeyboardOpen();
	CHECK(G.GetOpenFilterColumn() == 1);
	SendMessageW(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(G.GetOpenFilterColumn() == -1 && G.GetRowCount() == 1);
	KeyboardOpen();
	CHECK(G.GetOpenFilterColumn() == 1);
	const auto Clear = FindWindowExW(GetActiveWindow(), nullptr, L"Button", L"Clear filter");
	CHECK(Clear);
	SendMessageW(Clear, BM_CLICK, 0, 0);
	CHECK(!G.HasColumnFilter(1));
	CHECK((FilteredCounts == std::vector<int>{ 1, 600 }));

	CHECK(G.RowCount == 600 && G.GetCurrentCell().Row == 555);
}

void GridTreeDrawing(const std::shared_ptr<TDataGridSource>& Source)
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 382, 286 });
	G.SmoothScroll = TDataGridScrollMode::Both;
	G.ShowIndicator = true;
	G.AlternatingRows = true;
	G.GridLines = false;
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	auto W = G.GetHandle();
	const auto OldMode = Lease.App().GetColorMode();
	const auto Paint = [&](TImageBitmap& Image)
	{
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
	};
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		Lease.App().ProcessMessages();
		for (UINT Dpi : { 96u, 144u })
		{
			Detail::TGridTestAccess::SetScale(W, Dpi);
			G.SetGeometry(TChildGeometry{ { 0, 0 }, MulDiv(382, Dpi, GetDpiForWindow(W)), MulDiv(286, Dpi, GetDpiForWindow(W)) });
			for (int Size : { 0, 16, 32 })
			{
				const int C = Size == 16 ? 0 : 1;
				const int Other = 1 - C;
				std::array Columns{ TDataGridColumn{ L"A", C ? 68 : 202 }, TDataGridColumn{ L"B", C ? 202 : 68 }, TDataGridColumn{ L"C", 280 } };
				Columns[0].Frozen = C == 1;
				if (!Size)
					Columns[C].Field = 8;
				std::unique_ptr<std::remove_pointer_t<HIMAGELIST>, decltype(&ImageList_Destroy)> Icons(nullptr, ImageList_Destroy);
				if (Size)
				{
					Icons.reset(ImageList_Create(Size, Size, ILC_COLOR32, 1, 1));
					std::vector<DWORD> Bits(Size * Size, 0xffbd4020);
					const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> Bitmap(
						CreateBitmap(Size, Size, 1, 32, Bits.data()), DeleteObject);
					CHECK(ImageList_Add(Icons.get(), Bitmap.get(), nullptr) == 0);
					Columns[C].ImageField = 7;
				}
				G.NativeImages = Icons.get();
				G.Columns = TDataGridColumns(Columns);
				G.TreeColumn = C;
				G.TreeLines = true;
				G.SetSource(Source);
				G.SetExpanded(0, true);
				G.SetExpanded(1, true);
				for (int I = 0; I < 6; ++I)
					G.SetRowHeight(I, Dpi == 96 ? 43 : 46);
				G.TopRow = 0;
				G.LeftCol = C;
				RECT Client{};
				GetClientRect(W, &Client);
				TImageBitmap Plain(Client.right, Client.bottom), Shot(Client.right, Client.bottom);
				G.RowSelect = false;
				G.SelectCell({ C, 4 });
				Paint(Plain);
				const auto Row = [&](int R)
				{
					return G.CellRect({ C, R });
				};
				auto A = Row(0), B = Row(1), Leaf = Row(2), Closed = Row(4);
				const auto Step = std::max(MulDiv(18, Dpi, 96), Size + MulDiv(3, Dpi, 96));
				const int X = A.left + Step / 2, Child = X + Step;
				const int Start = B.left + 2 * Step + (Size ? Step / 2 - Size / 2 : 0);
				const int HighlightLeft = Start - MulDiv(2, Dpi, 96);
				const int Stem = Child + Step, Dot = (B.bottom - 3) & ~1;
				const int Y = (B.top + B.bottom) / 2;
				const auto Pixel = [&](int x, int y)
				{
					return GetPixel(Plain.Dc, x, y);
				};
				const auto Base = Pixel(X + 2, A.top + 1);
				const auto Line = Pixel(X, (B.top + 1) & ~1);
				CHECK(Line != Base && Pixel(X, (A.top + 1) & ~1) == Base);
				CHECK(Pixel(X, (Closed.top + 1) & ~1) == Line && Pixel(X, (Closed.bottom - 3) & ~1) == Line);
				if (Size)
					CHECK(Pixel(Child, (A.top + A.bottom) / 2) == RGB(0xBD, 0x40, 0x20));
				const int FirstDot = (A.bottom - 3) & ~1;
				CHECK(Pixel(Child, FirstDot) == Line && Pixel(Child + 1, FirstDot) == Base);
				bool Continuous = true;
				for (int y = B.top; y < Closed.top; ++y)
					Continuous &= (Pixel(X, y) == Line) == !(y & 1);
				CHECK(Continuous);
				CHECK(Pixel(Child, (B.top + 1) & ~1) == Line && Pixel(Child, (Leaf.top + 1) & ~1) == Line);
				CHECK(Pixel(Child, (Row(3).bottom - 3) & ~1) != Line);
				CHECK(Pixel(Child + Step, (Leaf.bottom - 3) & ~1) != Line);
				CHECK(Pixel(Child + Step, (Leaf.top + 1) & ~1) == Line);
				CHECK(Pixel(Stem, Dot) == Line);
				CHECK(Pixel(Child, (Y - 4)) != Line);
				for (bool Rows : { false, true })
				{
					G.RowSelect = Rows;
					G.SelectCell({ C, 1 });
					Paint(Shot);
					const auto Changed = [&](int x)
					{
						return GetPixel(Shot.Dc, x, B.top + 3) != Pixel(x, B.top + 3);
					};
					CHECK(!Changed(B.left + 2) && !Changed(HighlightLeft - 1) && Changed(HighlightLeft) && Changed(Start + 4));
					CHECK(GetPixel(Shot.Dc, Stem, Dot) == GetPixel(Shot.Dc, Stem + 1, Dot));
					CHECK(GetPixel(Shot.Dc, Stem, (Leaf.top + 1) & ~1) == Line);
					CHECK(Changed(G.CellRect({ Other, 1 }).left + 10) == Rows);
					CHECK(Pixel(B.left + 2, B.top + 3) != Base);
				}
				if (!Size)
				{
					SetFocus(W);
					SendMessageW(W, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
					Paint(Plain);
					SendMessageW(W, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
					Paint(Shot);
					const int Clear = HighlightLeft + 1 + GetSystemMetricsForDpi(SM_CXFOCUSBORDER, Dpi);
					bool Frame = false, Margin = true, Label = false;
					for (int y = Y - 8; y <= Y + 8; ++y)
					{
						const auto Paper = GetPixel(Shot.Dc, B.right - 12, y);
						Frame |= GetPixel(Shot.Dc, HighlightLeft + 1, y) != Pixel(HighlightLeft + 1, y);
						Margin &= GetPixel(Shot.Dc, Clear, y) == Paper;
						for (int x = Clear + 1; x < Clear + 12; ++x)
							Label |= GetPixel(Shot.Dc, x, y) != Paper;
					}
					CHECK(Frame && Margin && Label);
					SendMessageW(W, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
				}
				G.TreeLines = false;
				Paint(Shot);
				CHECK(GetPixel(Shot.Dc, X, B.top + 3) == Pixel(B.left + 2, B.top + 3));
				if (Size == 32)
				{
					G.GetOnCellSpan().BindRuntime(Root,
						[](TComponent&, TDataGridCellSpan& Span)
						{
							if (Span.Cell.Row == 1 && Span.Cell.Col >= 1)
							{
								Span.Origin = { 1, 1 };
								Span.ColumnSpan = 2;
							}
						});
					SetFocus(W);
					SendMessageW(W, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
					Paint(Plain);
					SendMessageW(W, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
					Paint(Shot);
					const auto Cue = [&](int Left, int Right)
					{
						for (int x = Left; x < Right; ++x)
							if (Pixel(x, B.top + 1) != GetPixel(Shot.Dc, x, B.top + 1))
								return true;
						return false;
					};
					CHECK(!Cue(B.left, HighlightLeft) && Cue(HighlightLeft, Start + 1));
					CHECK(Cue(G.CellRect({ 0, 1 }).left, B.left));
					G.GetOnCellSpan().Clear();
					SendMessageW(W, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
					G.TreeLines = true;
					G.SelectCell({ C, 4 });
					SendMessageW(W, WM_MOUSELEAVE, 0, 0);
					Paint(Plain);
					SendMessageW(W, WM_MOUSEMOVE, 0, MAKELPARAM(B.left + 2, Y));
					Paint(Shot);
					CHECK(Pixel(X, Y) == GetPixel(Shot.Dc, X, Y) && Pixel(HighlightLeft, B.top + 3) != GetPixel(Shot.Dc, HighlightLeft, B.top + 3));
					CHECK(Pixel(Stem, Dot) == Line && GetPixel(Shot.Dc, Stem, Dot) == GetPixel(Shot.Dc, Stem + 1, Dot));
					SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(B.left + 2, Y));
					SendMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(B.left + 2, Y));
					CHECK(G.IsSelected({ C, 1 }) && G.GetExpanded(1));
					SendMessageW(W, WM_MOUSELEAVE, 0, 0);
				}
				G.TreeLines = true;
				G.SelectCell({ C, 4 });
				Paint(Plain);
				SendMessageW(W, WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, 3), 0);
				SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 5), 0);
				CHECK(Row(0).top == A.top - 5 && Row(0).left == A.left - 3);
				Paint(Shot);
				// Compare retained scroll pixels with a full repaint, including signs and both axes of the dotted lines.
				bool Matches = true;
				for (int y = A.top + 5; y < Closed.top; ++y)
					for (int x = A.left + 4; x < Start + 1; ++x)
						Matches &= Pixel(x, y) == GetPixel(Shot.Dc, x - 3, y - 5);
				CHECK(Matches);
				G.NativeImages = nullptr;
				G.SetSource({});
			}
			Detail::TGridTestAccess::SetScale(nullptr, 0);
		}
	}
	Lease.App().SetColorMode(OldMode);
}

void VirtualGridTree()
{
	struct TSource final
		: TDataGridSource
		, TDataGridHierarchy
	{
		mutable int Reads = 0;
		bool ExtraBranch = false;

		const TDataGridHierarchy* GetHierarchy() const noexcept override
		{
			return this;
		}

		int GetRowCount() const override
		{
			return 12;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return 5000 + I;
		}

		bool HasChildren(int I) const override
		{
			return I == 0 || I == 20 || I == 11 || (I == 1 && ExtraBranch);
		}

		int GetChildCount(int I) const override
		{
			++Reads;
			return I == 0 ? 2 : I == 20 ? 1 : 0;
		}

		int GetChildRow(int I, int Index) const override
		{
			return I == 0 ? 20 + Index : 30;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			if (Field == 7)
				V.Integer = 0;
			else if (Field == 8)
				V.Text = L"Kepler";
			else
				V.Text = std::to_wstring(100 - Row);
		}
	};

	GridTreeDrawing(std::make_shared<TSource>());
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 320, 132 });
	auto& Icons = Root.Create<TImageList>();
	Icons.Name = "Images";
	std::array<std::byte, 16 * 16 * 3> Pixels{};
	Pixels.fill(std::byte{ 0x71 });
	Icons.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Pixels, {} }));
	G.Images = TComponentRef<TImageList>(Icons);
	auto Tree = TDataGridColumn{ L"Tree", 160 };
	Tree.ImageField = 7;
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Number", 80 }, Tree });
	G.TreeColumn = 1;
	G.TreeLines = true;
	const auto Source = std::make_shared<TSource>();
	G.SetSource(Source);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	UpdateWindow(W);
	CHECK(G.RowCount == 12 && G.HasChildren(0) && !G.GetExpanded(0) && Source->Reads == 0);
	{
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		const auto R = G.CellRect({ 1, 0 });
		CHECK(GetPixel(Shot.Dc, R.left + MulDiv(27, GetDpiForWindow(W), 96), (R.top + R.bottom) / 2) == RGB(0x71, 0x71, 0x71));
		SendMessageW(W, WM_CHAR, L'9', 1);
		SendMessageW(W, WM_CHAR, L'8', 1);
		CHECK((G.GetCurrentCell() == TGridCoord{ 1, 2 }));
		G.SelectCell({ 0, 0 });
	}
	// A collapsed branch can gain a glyph without changing any visible IDs.
	ValidateRect(W, nullptr);
	Source->ExtraBranch = true;
	G.RefreshSource(0);
	const auto Branch = G.CellRect({ 1, 1 });
	RECT Changed{};
	CHECK(G.HasChildren(1) && GetUpdateRect(W, &Changed, FALSE) && Changed.top == Branch.top && Changed.bottom == Branch.bottom);
	Source->ExtraBranch = false;
	G.RefreshSource(0);
	CHECK(!G.HasChildren(1));
	std::vector<int> Opening, Opened, Closing, Closed;
	int Veto = 0;
	bool Replace = false;
	G.GetOnExpanding().BindRuntime(Root,
		[&](TComponent& Sender, TDataGridTreeChange& A)
		{
			CHECK(&Sender == &G && A.RowId == 5000u + A.SourceRow);
			CHECK(A.Row == -1 || (G.GetSourceRow(A.Row) == A.SourceRow && !G.GetExpanded(A.Row)));
			Opening.push_back(A.SourceRow);
			A.Allow = A.SourceRow != Veto;
			if (Replace)
				G.SetSource(nullptr);
		});
	G.GetOnExpanded().BindRuntime(Root,
		[&](TComponent&, const TDataGridTreeRow& A)
		{
			CHECK(A.RowId == G.GetRowId(A.Row) && G.GetExpanded(A.Row));
			Opened.push_back(A.SourceRow);
		});
	G.GetOnCollapsing().BindRuntime(Root,
		[&](TComponent&, TDataGridTreeChange& A)
		{
			CHECK(A.RowId == G.GetRowId(A.Row) && G.GetExpanded(A.Row));
			A.Allow = A.SourceRow != Veto;
			Closing.push_back(A.SourceRow);
		});
	G.GetOnCollapsed().BindRuntime(Root,
		[&](TComponent&, const TDataGridTreeRow& A)
		{
			CHECK(A.RowId == 5000u + A.SourceRow && A.Row >= 0);
			Closed.push_back(A.SourceRow);
		});
	G.SetExpanded(0, true);
	CHECK(!Source->Reads && G.RowCount == 12 && Opening == std::vector<int>{ 0 } && Opened.empty());
	Veto = -1;
	G.SelectCell({ 1, 0 });
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Row;
	CHECK(Grid && Grid->GetItem(0, 1, &Row) == S_OK && Row);
	auto Expand = NativeAccessiblePattern<IExpandCollapseProvider>(*Row.Get(), UIA_ExpandCollapsePatternId);
	CHECK(Expand && Expand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	ExpandCollapseState Open{};
	CHECK(Expand->get_ExpandCollapseState(&Open) == S_OK && Open == ExpandCollapseState_Expanded);
	CHECK(G.RowCount == 14 && Source->Reads == 1 && G.GetSourceRow(2) == 21);
	G.SetExpanded(0, true);
	CHECK(Opening.size() == 2 && Opened == std::vector<int>{ 0 });
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Child;
	CHECK(Grid->GetItem(2, 1, &Child) == S_OK && Child);
	for (auto Id : { UIA_LevelPropertyId, UIA_PositionInSetPropertyId, UIA_SizeOfSetPropertyId })
	{
		VARIANT V{};
		CHECK(Child->GetPropertyValue(Id, &V) == S_OK && V.vt == VT_I4 && V.lVal == 2);
		VariantClear(&V);
	}
	const auto Key = [&](int Code)
	{
		SendMessageW(W, WM_KEYDOWN, Code, 0);
	};
	Key(VK_RIGHT);
	CHECK(G.GetCurrentCell().Row == 1);
	Key(VK_ADD);
	Key(VK_RIGHT);
	CHECK(G.GetCurrentCell().Row == 2 && G.GetParentRow(2) == 1 && G.GetSourceRow(2) == 30 && G.GetLevel(2) == 2 && Source->Reads == 2);
	Key(VK_LEFT);
	CHECK(G.GetCurrentCell().Row == 1);
	Veto = 20;
	Key(VK_SUBTRACT);
	CHECK(G.RowCount == 15 && Closing == std::vector<int>{ 20 } && Closed.empty());
	Veto = -1;
	Key(VK_SUBTRACT);
	CHECK(G.RowCount == 14);
	CHECK((Opened == std::vector<int>{ 0, 20 } && Closed == std::vector<int>{ 20 }));
	Key(VK_LEFT);
	Key(VK_MULTIPLY);
	CHECK(G.GetExpanded(1) && G.RowCount == 15);
	G.SelectCell({ 1, 2 });
	G.SetRowHeight(2, 42);
	G.SetExpanded(0, false);
	CHECK(G.GetCurrentCell().Row == 0 && G.IsSelected({ 1, 0 }) && G.RowCount == 12);
	const auto R = G.CellRect({ 1, 0 });
	const auto Click = [&](UINT Message, int X)
	{
		const auto Point = MAKELPARAM(R.left + MulDiv(X, GetDpiForWindow(W), 96), (R.top + R.bottom) / 2);
		SendMessageW(W, Message, MK_LBUTTON, Point);
		SendMessageW(W, WM_LBUTTONUP, 0, Point);
	};
	Click(WM_LBUTTONDOWN, 8);
	CHECK(G.GetRowHeight(2) == 42);
	CHECK(G.RowCount == 15);
	Click(WM_LBUTTONDBLCLK, 48);
	CHECK(G.RowCount == 12);
	CHECK((Opened == std::vector<int>{ 0, 20, 20, 0 } && Closed == std::vector<int>{ 20, 0, 0 }));
	G.AllowFiltering = true;
	G.OpenFilter(1);
	const auto List = FindWindowExW(GetActiveWindow(), nullptr, L"ListBox", nullptr);
	CHECK(List && SendMessageW(List, LB_GETCOUNT, 0, 0) == 15);
	SendMessageW(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0);
	G.SelectCell({ 1, 4 });
	G.TopRow = 3;
	G.SetExpanded(0, true);
	CHECK(G.GetSourceRow(G.TopRow) == 3 && G.GetCurrentCell().Row == 7 && G.IsSelected({ 1, 7 }));
	G.CollapseAll();
	CHECK((Closed == std::vector<int>{ 20, 0, 0, 20, 0 }));
	Opened.clear();
	Closed.clear();
	G.SetExpanded(11, true);
	CHECK(!G.HasChildren(11) && G.RowCount == 12);
	CHECK(Opened.empty() && Opening.back() == 11);
	CHECK(G.TopRow == 3 && G.GetCurrentCell().Row == 4);
	Veto = 20;
	G.ExpandAll();
	CHECK(Opened == std::vector<int>{ 0 } && G.RowCount == 14);
	Veto = -1;
	G.ExpandAll();
	G.ExpandAll();
	CHECK((Opened == std::vector<int>{ 0, 20 }));
	G.SelectCell({ 1, 2 });
	Veto = 0;
	G.CollapseAll();
	CHECK(Closed == std::vector<int>{ 20 } && G.RowCount == 14 && G.GetCurrentCell().Row == 1);
	Veto = -1;
	G.ExpandAll();
	G.SelectCell({ 1, 2 });
	G.Sort(1);
	CHECK(G.GetRowHeight(3) == 42);
	CHECK(G.GetSourceRow(0) == 0 && G.GetSourceRow(1) == 21 && G.GetSourceRow(2) == 20 && G.GetSourceRow(3) == 30 && G.GetCurrentCell().Row == 3);
	G.CollapseAll();
	Opened.clear();
	Closed.clear();
	Opening.clear();
	Closing.clear();
	G.SetRowFilter(
		[](const TDataGridSource&, int Row)
		{
			return Row == 30;
		});
	CHECK(G.GetRowHeight(2) == 42);
	CHECK(G.RowCount == 3 && G.GetSourceRow(0) == 0 && G.GetSourceRow(1) == 20 && G.GetSourceRow(2) == 30);
	CHECK(Opening.empty() && Opened.empty() && Closing.empty() && Closed.empty());
	G.CollapseAll();
	CHECK(G.RowCount == 1 && G.HasChildren(0));
	G.SetExpanded(0, true);
	CHECK(G.RowCount == 2 && !G.GetExpanded(1));
	G.ExpandAll();
	CHECK(G.RowCount == 3);
	G.ClearFilters();
	CHECK(G.RowCount == 12 && !G.GetExpanded(0));
	CHECK((Opened == std::vector<int>{ 0, 20 } && Closed == std::vector<int>{ 20, 0 }));
	Replace = true;
	G.SetExpanded(0, true);
	CHECK(!G.GetSource() && Opened.size() == 2);
}

void VirtualGridPixels()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "PixelForm";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Timetable";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 320, 190 });
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Station", 70, 44, THeaderAlignment::Left, true, true },
		TDataGridColumn{ L"Stops", 150 }, TDataGridColumn{ L"Connections", 400 } });
	using Mode = TDataGridScrollMode;
	CHECK(G.SmoothScroll == Mode::None);
	G.SmoothScroll = Mode::Both;
	G.DefaultRowHeight = 20;
	G.ShowIndicator = true;
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Timetable").Get()->SmoothScroll == Mode::Both);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	std::vector<std::wstring_view> Rows(300, L"Test");
	G.Rows = TStringList(Rows);
	G.SetRowHeight(0, 320);
	const auto Header = G.CellRect({ 0, -1 });
	const auto Start = G.CellRect({ 1, 0 });
	const auto Bar = [&](int Which)
	{
		SCROLLINFO I{ sizeof(I), SIF_ALL };
		CHECK(GetScrollInfo(W, Which, &I));
		return I;
	};
	const int Page = static_cast<int>(Bar(SB_VERT).nPage);
	CHECK(Page > 0 && Page < Start.bottom - Start.top);
	SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 17), 0);
	SendMessageW(W, WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, 24), 0);
	CHECK(G.TopRow == 0 && G.LeftCol == 1 && Bar(SB_VERT).nPos == 17 && Bar(SB_HORZ).nPos == 24);
	const auto Fixed = G.CellRect({ 0, -1 });
	const auto Partial = G.CellRect({ 1, 0 });
	CHECK(EqualRect(&Header, &Fixed) && Partial.top == Start.top - 17 && Partial.left == Start.left - 24);
	CHECK((G.CellAt({ Start.left, Start.top }) == TGridCoord{ 1, 0 }));
	CHECK((G.CellAt({ Start.left - 1, Start.top }) == TGridCoord{ 0, 0 }));
	CHECK((G.CellAt({ Start.left, Start.top - 1 }) == TGridCoord{ 1, -1 }));
	auto Raw = NativeAccessibleRaw(G);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	double Percent = 0;
	CHECK(Scroll && Scroll->get_VerticalScrollPercent(&Percent) == S_OK && Percent > 0 && Percent < 100);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Cell;
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment;
	UiaRect Bounds{};
	CHECK(Grid && Grid->GetItem(0, 1, &Cell) == S_OK && Cell && Cell.As(&Fragment) == S_OK && Fragment->get_BoundingRectangle(&Bounds) == S_OK);
	POINT Visible{ Start.left, Start.top };
	ClientToScreen(W, &Visible);
	CHECK(Bounds.left == Visible.x && Bounds.top == Visible.y && Bounds.height == Page && Bounds.width == Partial.right - Start.left);
	CHECK(Scroll->SetScrollPercent(0, 50) == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Bar(SB_HORZ).nPos == 0 && G.TopRow > 0 && Scroll->get_VerticalScrollPercent(&Percent) == S_OK && std::abs(Percent - 50) < 0.1);
	G.SelectCell({ 1, 0 });
	CHECK(Bar(SB_VERT).nPos == 0);
	UINT Lines = 0;
	CHECK(SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &Lines, 0));
	SendMessageW(W, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA / 2), 0);
	const auto Line = MulDiv(20, GetDpiForWindow(W), 96);
	const auto Distance = Lines == WHEEL_PAGESCROLL ? Page : static_cast<int>(Lines) * Line;
	CHECK(Bar(SB_VERT).nPos == std::min(Distance / 2, Bar(SB_VERT).nMax + 1 - Page));
	UINT Chars = 0;
	CHECK(SystemParametersInfoW(SPI_GETWHEELSCROLLCHARS, 0, &Chars, 0));
	const auto DC = GetDC(W);
	const auto Font = reinterpret_cast<HFONT>(SendMessageW(W, WM_GETFONT, 0, 0));
	CHECK(DC && Font);
	const auto Old = SelectObject(DC, Font);
	TEXTMETRICW Metrics{};
	CHECK(GetTextMetricsW(DC, &Metrics));
	SelectObject(DC, Old);
	ReleaseDC(W, DC);
	const auto H = Bar(SB_HORZ);
	const int Limit = H.nMax + 1 - static_cast<int>(H.nPage);
	SendMessageW(W, WM_HSCROLL, SB_LINERIGHT, 0);
	CHECK(Bar(SB_HORZ).nPos == Metrics.tmAveCharWidth);
	SendMessageW(W, WM_HSCROLL, SB_LINELEFT, 0);
	CHECK(Bar(SB_HORZ).nPos == 0);
	SendMessageW(W, WM_HSCROLL, SB_PAGERIGHT, 0);
	CHECK(Bar(SB_HORZ).nPos == std::min(Limit, static_cast<int>(H.nPage)));
	G.LeftCol = 1;
	const int Step = Chars == WHEEL_PAGESCROLL ? static_cast<int>(H.nPage) : static_cast<int>(Chars) * Metrics.tmAveCharWidth;
	for (int I = 1; I <= 4; ++I)
	{
		SendMessageW(W, WM_MOUSEHWHEEL, MAKEWPARAM(0, WHEEL_DELTA / 4), 0);
		CHECK(Bar(SB_HORZ).nPos == (I < 4 ? 0 : std::min(Step, Limit)));
	}
	G.LeftCol = 1;
	G.TopRow = 0;
	SendMessageW(W, WM_KEYDOWN, VK_NEXT, 0);
	CHECK(Bar(SB_VERT).nPos == Page && G.TopRow == 0);
	SendMessageW(W, WM_KEYDOWN, VK_DOWN, 0);
	RECT Client{};
	GetClientRect(W, &Client);
	CHECK(G.CellRect({ 1, 1 }).bottom == Client.bottom);
	G.SelectCell({ 1, 0 });
	CHECK(G.CellRect({ 1, 0 }).top == Start.top);
	CHECK(G.BeginEdit());
	SendMessageW(W, WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, 19), 0);
	RECT Edit{};
	CHECK(G.GetEditor() && GetWindowRect(G.GetEditor()->GetHandle(), &Edit));
	MapWindowPoints(nullptr, W, reinterpret_cast<POINT*>(&Edit), 2);
	CHECK(Edit.left == Start.left && Edit.right == Start.right - 19);
	G.CancelEdit();
	// A report view keeps its vertical origin aligned even during a horizontal drag.
	SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 11), 0);
	G.SmoothScroll = Mode::Horizontal;
	CHECK(Bar(SB_HORZ).nPos == 19 && Bar(SB_VERT).nMin == 1 && Bar(SB_VERT).nMax == G.GetRowCount());
	CHECK(G.CellRect({ 1, 0 }).top == Start.top);
	SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 18), 0);
	CHECK(G.TopRow == 17 && G.CellRect({ 1, 17 }).top == Start.top);
	for (int X : { 23, 24, 25 })
	{
		SendMessageW(W, WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, X), 0);
		CHECK(G.CellRect({ 1, 17 }).left == Start.left - X && G.CellRect({ 1, -1 }).left == Start.left - X);
		CHECK((G.CellAt({ Start.left, Start.top }) == TGridCoord{ 1, 17 }));
		CHECK(G.TopRow == 17 && Bar(SB_VERT).nPos == 18);
	}
	SendMessageW(W, WM_VSCROLL, SB_LINEDOWN, 0);
	CHECK(G.TopRow == 18 && Bar(SB_HORZ).nPos == 25);
	CHECK(Scroll->SetScrollPercent(50, 50) == S_OK);
	DrainAccessibleSourceCommands();
	const auto V = Bar(SB_VERT);
	CHECK(G.TopRow == (V.nMax + 1 - static_cast<int>(V.nPage) - V.nMin + 1) / 2 && G.CellRect({ 0, G.TopRow }).top == Start.top);
	CHECK(Bar(SB_HORZ).nPos == (Limit + 1) / 2);
	G.SelectCell({ 1, 0 });
	SendMessageW(W, WM_KEYDOWN, VK_DOWN, 0);
	CHECK(G.TopRow == 1 && G.CellRect({ 1, 1 }).top == Start.top);
	G.SmoothScroll = Mode::Vertical;
	G.TopRow = 0;
	SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 21), 0);
	SendMessageW(W, WM_HSCROLL, SB_LINERIGHT, 0);
	CHECK(G.LeftCol == 2 && G.CellRect({ 2, 0 }).left == Start.left && Bar(SB_VERT).nPos == 21);
	SendMessageW(W, WM_HSCROLL, SB_LINELEFT, 0);
	CHECK(G.LeftCol == 1 && G.CellRect({ 1, 0 }).top == Start.top - 21);
	G.SmoothScroll = Mode::Both;
	CHECK(Bar(SB_VERT).nPos == 21);
	G.GetOnCellSpan().BindRuntime(Root,
		[](TComponent&, TDataGridCellSpan& Span)
		{
			if (Span.Cell.Col == 1 && Span.Cell.Row <= 1)
			{
				Span.Origin = { 1, 0 };
				Span.RowSpan = 2;
			}
		});
	G.TopRow = 1;
	CHECK(G.CellRect({ 1, 1 }).top == Start.top - (Start.bottom - Start.top));
	CHECK((G.CellAt({ Start.left, Start.top }) == TGridCoord{ 1, 0 }));
	SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBPOSITION, 21), 0);
	G.GetOnMeasureRow().BindRuntime(Root,
		[](TComponent&, TDataGridMeasureRow& A)
		{
			if (A.Row == 49 || A.Row == 79)
				A.Height = 110;
		});
	G.TopRow = 50;
	G.TopRow = 49;
	CHECK(G.TopRow == 49 && G.CellRect({ 0, 49 }).top == Start.top);
	G.TopRow = 80;
	SendMessageW(W, WM_VSCROLL, SB_LINEUP, 0);
	CHECK(G.TopRow == 79 && G.CellRect({ 0, 79 }).bottom == Start.top + Line);
	G.TopRow = 0;
	SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBPOSITION, 21), 0);
	G.SmoothScroll = Mode::None;
	CHECK(G.CellRect({ 1, 0 }).top == Start.top);
}

void VirtualGridHeights()
{
	VirtualGridPixels();

	struct TSource final : TDataGridSource
	{
		mutable int Reads = 0;

		int GetRowCount() const override
		{
			return 1000000;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return 1000 + I;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			++Reads;
			if (Field == 1 && Row % 2 == 0 && Row != Shortened)
				V.Text = L"The line of text wraps at the next word boundary.";
			else
				V.Text = L"Short";
		}

		int Shortened = -1;
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "HeightForm";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Notes";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 320, 240 });
	std::array C{ TDataGridColumn{ L"Ticket", 70 }, TDataGridColumn{ L"Description", 105 } };
	C[1].WordWrap = true;
	G.Columns = TDataGridColumns(C);
	CHECK(!G.AllowRowResize);
	G.AllowRowResize = true;
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	const auto Dpi = GetDpiForWindow(W);
	int Calls = 0;
	G.GetOnMeasureRow().BindRuntime(Root,
		[&](TComponent& Sender, TDataGridMeasureRow& A)
		{
			++Calls;
			CHECK(&Sender == &G && A.RowId == 1000u + A.SourceRow && A.Height > 0);
			if (A.SourceRow == 1)
				A.Height = 45;
		});
	auto Source = std::make_shared<TSource>();
	G.SetSource(Source);
	const int Tall = G.GetRowHeight(0);
	CHECK(Tall > G.GetRowHeight(3) && G.GetRowHeight(1) == 45 && Calls > 0 && Calls < 30 && Source->Reads < 30);
	G.SetColWidth(1, 205);
	CHECK(G.GetRowHeight(0) < Tall);
	G.SetColWidth(1, 105);
	SendMessageW(W, WM_VSCROLL, SB_PAGEDOWN, 0);
	CHECK(G.TopRow > 0 && G.TopRow < 10);
	SendMessageW(W, WM_VSCROLL, SB_PAGEUP, 0);
	CHECK(G.TopRow == 0);
	G.TopRow = 500000;
	CHECK(G.GetRowHeight(500000) == Tall && G.TopRow == 500000 && Calls < 100);
	const auto At = G.CellRect({ 1, 500000 });
	const auto Next = G.CellRect({ 1, 500001 });
	CHECK(At.bottom == Next.top && G.CellAt({ Next.left + 1, Next.top })->Row == 500001);
	const int Before = Calls;
	UpdateWindow(W);
	RedrawWindow(W, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
	CHECK(Calls == Before);
	G.UpdateCellValue({ 1, 500000 });
	RECT Damage{};
	CHECK(Calls == Before + 1 && GetUpdateRect(W, &Damage, FALSE) && EqualRect(&Damage, &At));
	ValidateRect(W, nullptr);
	Source->Shortened = 500000;
	G.UpdateCellValue({ 1, 500000 });
	CHECK(G.GetRowHeight(500000) < Tall && G.CellRect({ 1, 500001 }).top < Next.top);
	CHECK(GetUpdateRect(W, &Damage, FALSE) && Damage.top == At.top && Damage.bottom > Next.top);
	Source->Shortened = -1;
	G.UpdateCellValue({ 1, 500000 });
	CHECK(G.GetRowHeight(500000) == Tall);
	const auto Drag = [&](bool Cancel)
	{
		const auto A = MAKELPARAM(At.left + 10, At.bottom - 1), B = MAKELPARAM(At.left + 10, At.bottom - 1 + MulDiv(20, Dpi, 96));
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, A);
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, B);
		CHECK(GetCapture() == W && G.GetRowHeight(500000) == Tall);
		if (Cancel)
			SendMessageW(W, WM_KEYDOWN, VK_ESCAPE, 0);
		SendMessageW(W, WM_LBUTTONUP, 0, B);
		CHECK(GetCapture() != W);
	};
	Drag(true);
	CHECK(G.GetRowHeight(500000) == Tall);
	Drag(false);
	CHECK(G.GetRowHeight(500000) == Tall + 20);
	CHECK(G.CellRect({ 1, 500001 }).top == At.top + MulDiv(Tall + 20, Dpi, 96));
	G.ResetRowHeight(500000);
	CHECK(G.CellRect({ 1, 500001 }).top == Next.top);
	G.SetRowHeight(500001, 63);
	G.SetRowMap(std::array{ 1, 2, 500001, 3 });
	CHECK(G.GetRowHeight(2) == 63 && G.GetRowHeight(0) == 45);
	G.SetRowFilter(
		[](const TDataGridSource&, int)
		{
			return false;
		});
	CHECK(!G.RowCount);
	G.ClearFilters();
	CHECK(G.GetRowHeight(2) == 63);
	G.ClearRowMap();
	G.TopRow = 999999;
	const auto Last = G.CellRect({ 0, 999999 });
	RECT Client{};
	GetClientRect(W, &Client);
	CHECK(Last.bottom <= Client.bottom && Last.bottom > 0);
}

void CellEditingControls()
{
	using namespace ::Dcl::Detail;

	struct THost final : TCellEditors
	{
		using TCellEditors::TCellEditors;
		int Changes = 0;
		std::vector<UINT> Keys;

		void EditorChanged() override
		{
			++Changes;
		}

		void EditorKey(UINT Key, bool) override
		{
			Keys.push_back(Key);
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Grid = Root.Create<TDataGrid>();
	Grid.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	SetFocus(Grid.GetHandle());
	THost Host(Grid);
	const TPixelBounds Cell{ 4, 5, 148, 19 };
	const auto Check = [&](auto& Edit, const TCellEditorValue& V)
	{
		const auto Before = Host.Changes;
		Host.Show(Cell, V);
		const auto W = Edit.GetHandle();
		CHECK(Host.Active() == &Edit && W && IsWindowVisible(W));
		CHECK(GetFocus() == W || IsChild(W, GetFocus()));
		CHECK(Host.Read() == V && Host.Changes == Before);
		const auto Face = GetParent(W) == Grid.GetHandle() ? W : GetParent(W);
		RECT Bounds{};
		GetWindowRect(Face, &Bounds);
		MapWindowPoints(nullptr, Grid.GetHandle(), reinterpret_cast<POINT*>(&Bounds), 2);
		CHECK(Bounds.left == Cell.Left && Bounds.top == Cell.Top && Bounds.right - Bounds.left == Cell.Width &&
			Bounds.bottom - Bounds.top == Cell.Height);
		CHECK(!(GetWindowLongPtrW(GetFocus(), GWL_EXSTYLE) & WS_EX_CLIENTEDGE));
		CHECK(Edit.GetFont() == Grid.GetFont());
		Host.Hide();
		CHECK(!Host.Active() && !IsWindowVisible(W));
		CHECK(&Host.Prepare<std::remove_reference_t<decltype(Edit)>>() == &Edit);
		Host.Show(Cell, V);
		CHECK(Edit.GetHandle() == W && Host.Read() == V && Host.Changes == Before);
	};
	const auto Key = [&](UINT K)
	{
		CHECK(PostMessageW(GetFocus(), WM_KEYDOWN, K, 1));
		Lease.App().ProcessMessages();
	};
	const auto OldMode = Lease.App().GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		auto& Text = Host.Prepare<TTextEdit>();
		Check(Text, std::wstring(L"hello"));
		CHECK(!Text.GetBorder());
		const auto W = Text.GetHandle();
		TImageBitmap Shot(Cell.Width, Cell.Height);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		CHECK(GetPixel(Shot.Dc, Cell.Width - 5, Cell.Height / 2) == (Mode == TColorMode::Dark ? RGB(0x29, 0x31, 0x34) : GetSysColor(COLOR_WINDOW)));
		Host.Keys.clear();
		SendMessageW(W, EM_SETSEL, 1, 1);
		Key(VK_LEFT);
		CHECK(Host.Keys.empty());
		Key(VK_LEFT);
		SendMessageW(W, EM_SETSEL, 5, 5);
		Key(VK_RIGHT);
		Key(VK_TAB);
		Key(VK_RETURN);
		Key(VK_ESCAPE);
		CHECK((Host.Keys == std::vector<UINT>{ VK_LEFT, VK_RIGHT, VK_TAB, VK_RETURN, VK_ESCAPE }));
		const int Changes = Host.Changes;
		SendMessageW(W, WM_CHAR, L'!', 1);
		CHECK(Host.Changes == Changes + 1 && std::get<std::wstring>(*Host.Read()) == L"hello!");
		auto& Mask = Host.Prepare<TMaskEdit>();
		Mask.SetEditMask(L"00;0;_");
		Check(Mask, std::wstring(L"46"));
		SendMessageW(GetFocus(), WM_CHAR, L'1', 1);
		CHECK(!Host.Read());
		auto& Number = Host.Prepare<TNumberBox>();
		Check(Number, 13.0);
		const int Drafts = Host.Changes;
		SetWindowTextW(GetFocus(), L"-");
		CHECK(!Host.Read() && Number.GetValue() == 13);
		SetWindowTextW(GetFocus(), L"21");
		CHECK(Host.Changes == Drafts + 2 && std::get<double>(*Host.Read()) == 21);
		auto& Spin = Host.Prepare<TNumericUpDown>();
		Check(Spin, TDecimal(4));
		const int Count = Host.Changes;
		Key(VK_UP);
		CHECK(Host.Changes == Count + 1 && std::get<TDecimal>(*Host.Read()) == TDecimal(5));
		Check(Host.Prepare<TButtonedEdit>(), std::wstring(L"Options"));
		auto& Combo = Host.Prepare<TComboBox>();
		Combo.SetItems(std::array<std::wstring_view, 2>{ L"A", L"B" });
		Check(Combo, TCellChoice{ 1, L"B" });
		const auto Keys = Host.Keys.size();
		Combo.SetDroppedDown(true);
		Key(VK_ESCAPE);
		CHECK(!Combo.GetDroppedDown() && Host.Keys.size() == Keys);
		auto& Image = Host.Prepare<TComboBoxEx>();
		Image.SetItems(TComboExItems(std::array{ TComboExItem{ L"A" }, TComboExItem{ L"B" } }));
		Check(Image, TCellChoice{ 0, L"A" });
		Host.Prepare<TComboBoxEx>().SetStyle(TComboBoxStyle::DropDown);
		Check(Image, TCellChoice{ -1, L"typed" });
		Image.SetDroppedDown(true);
		Key(VK_ESCAPE);
		CHECK(!Image.GetDroppedDown() && Host.Keys.size() == Keys);
		Host.Prepare<TComboBox>().SetStyle(TComboBoxStyle::DropDown);
		Check(Combo, TCellChoice{ -1, L"typed" });
		Combo.SetDroppedDown(true);
		Key(VK_RETURN);
		CHECK(!Combo.GetDroppedDown() && Host.Keys.size() == Keys);
		Host.Prepare<TComboBox>().SetStyle(TComboBoxStyle::DropDownList);
		Check(Host.Prepare<TColorBox>(), TColorValue{ TRgbColor{ 255, 0, 0 } });
		auto& Date = Host.Prepare<TDatePicker>();
		Check(Date, TCivilDate(2025, 3, 14));
		Date.DropDown();
		Key(VK_ESCAPE);
		CHECK(!Date.GetDroppedDown() && Host.Keys.size() == Keys);
		Check(Host.Prepare<TTimePicker>(), TCivilDateTime({ 2000, 1, 1 }, 10, 30));
		Check(Host.Prepare<TCalendarPicker>(), TCivilDate(2024, 2, 29));
		Host.Hide();
		CHECK(!Lease.App().GetLastException());
	}
	Lease.App().SetColorMode(OldMode);
}

void VirtualGridEditing()
{
	struct TSource final
		: TDataGridSource
		, TDataGridWriter
		, TDataGridHierarchy
	{
		std::array<std::wstring, 4> Names{ L"C", L"B", L"A", L"child" };
		std::int64_t Number = 9007199254740993LL;
		TDataGridValue Extra;
		int Writes = 0, Last = -1;
		bool Writable = true, Tree = false, Reject = false;

		int GetRowCount() const override
		{
			return 3;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return I + 100;
		}

		const TDataGridHierarchy* GetHierarchy() const noexcept override
		{
			return Tree ? this : nullptr;
		}

		bool HasChildren(int I) const override
		{
			return I == 0;
		}

		int GetChildCount(int I) const override
		{
			return HasChildren(I) ? 1 : 0;
		}

		int GetChildRow(int, int) const override
		{
			return 3;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			if (Field == 1)
				V.Integer = Number;
			else if (Field == 2)
				V = Extra;
			else
				V.Text = Names[Row];
		}

		TDataGridWriter* GetWriter() noexcept override
		{
			return Writable ? this : nullptr;
		}

		bool SetValue(int Row, int Field, const TDataGridValue& V) override
		{
			if (Reject)
				return false;
			++Writes;
			Last = Row;
			if (Field == 1)
				Number = V.GetInteger();
			else if (Field == 2)
				Extra = V;
			else
				Names[Row] = V.GetText();
			return true;
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "EditForm";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Tickets";
	G.Parent = &Root;
	std::array C{ TDataGridColumn{ L"Name", 110 }, TDataGridColumn{ L"Tickets", 130 }, TDataGridColumn{ L"Code", 90 } };
	C[1].Kind = TDataGridColumnKind::Integer;
	C[2].Editor = TDataGridEditor::ReadOnly;
	G.Columns = TDataGridColumns(C);
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	auto Source = std::make_shared<TSource>();
	G.SetSource(Source);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	SetFocus(W);
	const auto Key = [&](UINT K)
	{
		CHECK(PostMessageW(GetFocus(), WM_KEYDOWN, K, 1));
		Lease.App().ProcessMessages();
	};
	bool Allow = false, Accept = false;
	int Started = 0, Ended = 0, Cancelled = 0;
	G.GetOnBeginEdit().BindRuntime(Root,
		[&](TComponent&, TDataGridBeginEdit& A)
		{
			CHECK(A.RowId == 100u + A.SourceRow);
			if (A.Editor.GetClassIdentity().IsA(TComboBox::StaticIdentity()))
			{
				auto& Choices = static_cast<TComboBox&>(A.Editor);
				Choices.SetStyle(TComboBoxStyle::DropDownList);
				Choices.SetItems(std::array<std::wstring_view, 2>{ L"Guest", L"Speaker" });
			}
			A.Allow = Allow;
			if (Allow)
				++Started;
		});
	G.GetOnValidateEdit().BindRuntime(Root,
		[&](TComponent&, TDataGridValidateEdit& A)
		{
			A.Accept = Accept;
		});
	G.GetOnEndEdit().BindRuntime(Root,
		[&](TComponent&, const TDataGridEndEdit& A)
		{
			CHECK(!G.GetEditor());
			++Ended;
			if (A.Cancelled)
				++Cancelled;
		});
	Key(VK_F2);
	CHECK(!G.GetEditor() && !Ended);
	Allow = true;
	CHECK(!G.CanEdit({ 2, 0 }));
	Key(VK_F2);
	CHECK(G.GetEditor() && G.GetEditor()->GetHandle() == GetFocus());
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Cell;
	CHECK(Grid && Grid->GetItem(0, 0, &Cell) == S_OK && Cell);
	auto Value = NativeAccessiblePattern<IValueProvider>(*Cell.Get(), UIA_ValuePatternId);
	BOOL ReadOnly = TRUE;
	CHECK(Value && Value->get_IsReadOnly(&ReadOnly) == S_OK && !ReadOnly);
	SetWindowTextW(GetFocus(), L"draft");
	BSTR Draft = nullptr;
	CHECK(Value->get_Value(&Draft) == S_OK && Draft && std::wstring_view(Draft) == L"draft");
	SysFreeString(Draft);
	Key(VK_RETURN);
	CHECK(G.GetEditor() && Source->Writes == 0 && !Ended);
	G.Sort(0);
	CHECK(G.GetSortKeys().empty() && G.GetEditor() && G.GetSourceRow(0) == 0);
	Accept = true;
	Source->Reject = true;
	CHECK(!G.CommitEdit() && G.GetEditor());
	Source->Reject = false;
	Key(VK_ESCAPE);
	CHECK(!G.GetEditor() && Ended == 1 && Cancelled == 1 && Source->Names[0] == L"C");
	auto Hr = Value->SetValue(L"c");
	Lease.App().ProcessMessages();
	CHECK(Hr == S_OK && Source->Names[0] == L"c" && Source->Writes == 1);
	SendMessageW(W, WM_CHAR, L'Z', 1);
	CHECK(G.GetEditor());
	Key(VK_TAB);
	CHECK(Source->Names[0] == L"Z" && G.GetEditor() && G.GetCurrentCell().Col == 1);
	{
		TScopedKeyboardState Keyboard;
		auto Keys = ReadKeyboardTable();
		Keys[VK_SHIFT] = 0x80;
		Keyboard.Set(Keys);
		SendMessageW(GetFocus(), WM_KEYDOWN, VK_TAB, 1);
		CHECK(G.GetEditor() && G.GetCurrentCell().Col == 0);
	}
	Key(VK_TAB);
	CHECK(G.GetCurrentCell().Col == 1 && G.CommitEdit() && Source->Number == 9007199254740993LL);
	Key(VK_RETURN);
	CHECK(G.GetEditor());
	SetWindowTextW(GetFocus(), L"-");
	CHECK(!G.CommitEdit() && G.GetEditor());
	SetWindowTextW(GetFocus(), L"52");
	Key(VK_RETURN);
	CHECK(!G.GetEditor() && Source->Number == 52 && (G.GetCurrentCell() == TGridCoord{ 1, 1 }));
	G.Sort(0);
	G.SelectCell({ 0, 0 });
	CHECK(G.GetSourceRow(0) == 2);
	const auto R = G.CellRect({ 0, 0 });
	SendMessageW(W, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(R.left + 12, R.top + 6));
	CHECK(G.GetEditor());
	SetWindowTextW(GetFocus(), L"ZZZ");
	G.SetRowHeight(0, 36);
	RECT Editor{};
	GetWindowRect(GetFocus(), &Editor);
	CHECK(Editor.bottom - Editor.top == MulDiv(36, GetDpiForWindow(W), 96));
	CHECK(G.CommitEdit() && Source->Last == 2 && G.GetSourceRow(0) == 2);
	G.SetRowFilter(
		[](const TDataGridSource&, int Row)
		{
			return Row != 1;
		});
	CHECK(G.GetSourceRow(1) == 2 && G.GetCurrentCell().Row == 1 && G.GetRowHeight(1) == 36);
	G.ClearFilters();
	G.ClearSort();
	Source->Tree = true;
	G.RefreshSource();
	G.SetExpanded(0, true);
	G.SelectCell({ 0, 1 });
	CHECK(G.BeginEdit());
	SetWindowTextW(GetFocus(), L"branch");
	G.SetExpanded(0, false);
	CHECK(!G.GetEditor() && Source->Last == 3 && Source->Names[3] == L"branch" && G.GetCurrentCell().Row == 0);
	CHECK(G.BeginEdit());
	G.RefreshSource();
	CHECK(!G.GetEditor() && Started == Ended && Cancelled == 2);
	Source->Extra.Text = L"Guest";
	C[2].Editor = TDataGridEditor::Combo;
	G.Columns = TDataGridColumns(C);
	G.SelectCell({ 2, 0 });
	CHECK(G.BeginEdit());
	Key(VK_DOWN);
	CHECK(G.CommitEdit() && Source->Extra.GetText() == L"Speaker");

	C[2].Kind = TDataGridColumnKind::Date;
	C[2].Editor = TDataGridEditor::Calendar;
	Source->Extra.Date = TCivilDate(1899, 12, 31);
	G.Columns = TDataGridColumns(C);
	CHECK(G.BeginEdit());
	CHECK(G.GetEditor() && G.GetEditor()->GetClassIdentity().IsA(TCalendarPicker::StaticIdentity()));
	CHECK(G.CommitEdit() && Source->Extra.GetDate() == TCivilDate(1899, 12, 31));

	C[2].Kind = TDataGridColumnKind::Currency;
	C[2].Editor = TDataGridEditor::Automatic;
	Source->Extra.Currency = TDecimal(12345, 4);
	G.Columns = TDataGridColumns(C);
	CHECK(G.BeginEdit());
	Key(VK_UP);
	CHECK(G.CommitEdit() && Source->Extra.GetCurrency() == TDecimal(22345, 4));
	CHECK(Started == Ended);
	Source->Writable = false;
	CHECK(!G.BeginEdit() && !G.GetEditor());
	CHECK(!Lease.App().GetLastException());
}

void PopupEditingControls()
{
	struct TPeople final : TLookupSource
	{
		TListColumnCollection GetColumns() const override
		{
			return TListColumnCollection(std::array{ TListViewColumn{ L"Name", 118 }, TListViewColumn{ L"Team", 96 } });
		}

		int GetRowCount() const override
		{
			return 2;
		}

		std::wstring GetKey(int Row) const override
		{
			return Row ? L"k2" : L"k1";
		}

		std::wstring GetText(int Row, int Col) const override
		{
			if (Col == 1)
				return Row ? L"South" : L"North";
			return Row ? L"Beth" : L"Anna";
		}
	};

	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "PopupForm";
	auto& TopicsBox = F.Create<TCheckComboBox>();
	auto& Lookup = F.Create<TLookupComboBox>();
	auto& Memo = F.Create<TPopupMemoEdit>();
	TopicsBox.Name = "Topics";
	Lookup.Name = "Person";
	Memo.Name = "Notes";
	const std::array<TCustomPopupEdit*, 3> Fields{ &TopicsBox, &Lookup, &Memo };
	int Y = 0;
	for (auto* Face : Fields)
	{
		Face->SetParent(&F);
		Face->SetGeometry(TChildGeometry{ { 0, Y }, 180, 24 });
		Face->DropDownWidth = 230;
		Y += 30;
	}
	const TStringList Topics(std::array<std::wstring_view, 3>{ L"One", L"Two, three", L"Four" });
	TopicsBox.SetChecks(Topics, { 1 }, { 2 });
	CHECK(TopicsBox.GetText() == L"\"Two, three\"");
	const auto People = std::make_shared<TPeople>();
	Lookup.KeyValue = L"k1";
	Lookup.ListFieldIndex = 1;
	Lookup.SetSource(People);
	CHECK(Lookup.GetText() == L"North");
	Memo.Text = L"first\r\nsecond";
	for (auto* Face : Fields)
		Face->ReadOnly = true;
	const auto Doc = CaptureForm(F).GetDocument();
	CHECK(WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()).find("\"ReadOnly\"") != std::string::npos);
	for (auto* Face : Fields)
		Face->ReadOnly = false;
	auto Loaded = LoadForm(F.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	auto& G = F.Create<TDataGrid>();
	G.Parent = &F;
	G.SetGeometry(TChildGeometry{ { 0, 98 }, 360, 100 });
	RealizeHost(F, TDesktopPolicy::VisibleNoActivate);
	auto& App = Lease.App();
	const auto Key = [&](UINT K)
	{
		CHECK(PostMessageW(GetFocus(), WM_KEYDOWN, K, 1));
		App.ProcessMessages();
	};
	SetFocus(G.GetHandle());
	for (auto* Face : Fields)
	{
		int Entered = 0, Exited = 0, Keys = 0;
		Face->GetOnEnter().BindRuntime(F,
			[&](TComponent& Sender)
			{
				CHECK(&Sender == Face);
				++Entered;
			});
		Face->GetOnExit().BindRuntime(F,
			[&](TComponent& Sender)
			{
				CHECK(&Sender == Face);
				++Exited;
			});
		Face->GetOnKeyDown().BindRuntime(F,
			[&](TComponent&, TKeyEventArgs& Args)
			{
				if (Args.Key == VK_F4)
					++Keys;
			});
		const HWND H = Face->GetHandle();
		SendMessageW(H, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
		SendMessageW(H, WM_LBUTTONUP, 0, MAKELPARAM(4, 4));
		App.ProcessMessages();
		CHECK(Face->GetPopupControl() && GetFocus() == Face->GetPopupControl()->GetHandle());
		CHECK(Entered == 1 && Exited == 0);
		Key(VK_ESCAPE);
		CHECK(GetFocus() == H && Entered == 1 && Exited == 0);
		Key(VK_F4);
		CHECK(Keys == 1 && Face->GetDroppedDown());
		Face->CloseUp(true);
		CHECK(GetFocus() == H && Entered == 1 && Exited == 0);
		SetFocus(G.GetHandle());
		CHECK(Entered == 1 && Exited == 1);
		Face->GetOnEnter().Clear();
		Face->GetOnExit().Clear();
		Face->GetOnKeyDown().Clear();
	}
	const auto Original = App.GetColorMode();
	int Changes = 0;
	for (auto* Face : Fields)
		Face->GetOnChange().BindRuntime(F,
			[&](TComponent&)
			{
				++Changes;
			});
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		App.SetColorMode(Mode);
		App.ProcessMessages();
		TopicsBox.SetCheckedIndices({ 1 });
		Lookup.KeyValue = L"k1";
		Memo.Text = L"first\r\nsecond";
		const auto Before = Changes;
		for (auto* Face : Fields)
		{
			Face->ReadOnly = true;
			auto Peer = NativeAccessibleRaw(*Face);
			auto Value = NativeAccessiblePattern<IValueProvider>(*Peer.Get(), UIA_ValuePatternId);
			BOOL Locked = FALSE;
			CHECK(Value && Value->get_IsReadOnly(&Locked) == S_OK && Locked);
		}
		SetFocus(TopicsBox.GetHandle());
		TopicsBox.DropDown();
		Key(VK_SPACE);
		CHECK(static_cast<TCheckListBox*>(TopicsBox.GetPopupControl())->GetCheckedIndices() == TIndexSet{ 1 });
		Key(VK_RETURN);
		SetFocus(Lookup.GetHandle());
		Key(VK_DOWN);
		{
			TScopedKeyboardState Alt;
			TKeyboardTable State{};
			State[VK_MENU] = 0x80;
			Alt.Set(State);
			SendMessageW(Lookup.GetHandle(), WM_SYSKEYDOWN, VK_UP, 1LL << 29);
			CHECK(Lookup.GetDroppedDown());
		}
		Key(VK_DOWN);
		Key(VK_RETURN);
		SetFocus(Memo.GetHandle());
		Memo.DropDown();
		CHECK((GetWindowLongPtrW(GetFocus(), GWL_STYLE) & ES_READONLY) != 0);
		Memo.CloseUp(true);
		CHECK(Changes == Before && Lookup.KeyValue == L"k1" && TopicsBox.CheckedIndices == TIndexSet{ 1 } && Memo.Text == L"first\r\nsecond");
		for (auto* Face : Fields)
			Face->ReadOnly = false;
		for (auto* Face : Fields)
		{
			RECT R{};
			GetClientRect(Face->GetHandle(), &R);
			TImageBitmap Shot(R.right, R.bottom);
			SendMessageW(Face->GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
			CHECK(GetPixel(Shot.Dc, R.right * 4 / 5, R.bottom / 2) == (Mode == TColorMode::Dark ? RGB(0x29, 0x31, 0x34) : GetSysColor(COLOR_WINDOW)));
		}
		SetFocus(TopicsBox.GetHandle());
		auto Raw = NativeAccessibleRaw(TopicsBox);
		auto Expand = NativeAccessiblePattern<IExpandCollapseProvider>(*Raw.Get(), UIA_ExpandCollapsePatternId);
		CHECK(Expand && Expand->Expand() == S_OK);
		App.ProcessMessages();
		CHECK(TopicsBox.GetPopupControl() && GetFocus() == TopicsBox.GetPopupControl()->GetHandle());
		Key(VK_SPACE);
		Key(VK_RETURN);
		CHECK(!TopicsBox.GetDroppedDown() && TopicsBox.GetText() == L"One, \"Two, three\"" && Changes == Before + 1);
		TopicsBox.DropDown();
		Key(VK_SPACE);
		Key(VK_ESCAPE);
		CHECK(!TopicsBox.GetDroppedDown() && TopicsBox.CheckedIndices.Contains(0) && Changes == Before + 1);
		SetFocus(Lookup.GetHandle());
		Key(VK_F4);
		CHECK(Lookup.GetDroppedDown() && Lookup.GetPopupControl());
		if (auto* C = Lookup.GetPopupControl())
			CHECK(Header_GetItemCount(ListView_GetHeader(C->GetHandle())) == 2);
		Key(VK_DOWN);
		Key(VK_RETURN);
		CHECK(!Lookup.GetDroppedDown() && Lookup.KeyValue == L"k2" && Lookup.Text == L"South" && Changes == Before + 2);
		SetFocus(Memo.GetHandle());
		Key(VK_F4);
		CHECK(Memo.GetDroppedDown());
		SetWindowTextW(GetFocus(), L"discard");
		Key(VK_ESCAPE);
		CHECK(!Memo.GetDroppedDown() && Memo.Text == L"first\r\nsecond" && Changes == Before + 2);
		Memo.DropDown();
		SetWindowTextW(GetFocus(), L"new");
		SendMessageW(GetFocus(), EM_SETSEL, 3, 3);
		Key(VK_RETURN);
		CHECK(Memo.GetDroppedDown());
		{
			TScopedKeyboardState Keyboard;
			auto State = ReadKeyboardTable();
			State[VK_CONTROL] = 0x80;
			Keyboard.Set(State);
			Key(VK_RETURN);
		}
		CHECK(!Memo.GetDroppedDown() && Memo.Text == L"new\r\n" && Changes == Before + 3);
		auto MemoRaw = NativeAccessibleRaw(Memo);
		auto V = NativeAccessiblePattern<IValueProvider>(*MemoRaw.Get(), UIA_ValuePatternId);
		BSTR S = nullptr;
		CHECK(V && V->get_Value(&S) == S_OK && S && std::wstring_view(S) == Memo.GetText());
		SysFreeString(S);
	}
	App.SetColorMode(Original);

	struct TSource final
		: TDataGridSource
		, TDataGridWriter
	{
		std::array<std::wstring, 3> Cells{ L"One", L"k1", L"original" };

		int GetRowCount() const override
		{
			return 1;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return I + 1;
		}

		void GetValue(int, int Field, TDataGridValue& V) const override
		{
			V.Text = Cells.at(Field);
		}

		TDataGridWriter* GetWriter() noexcept override
		{
			return this;
		}

		bool SetValue(int, int Field, const TDataGridValue& V) override
		{
			Cells.at(Field) = V.GetText();
			return true;
		}
	};

	auto S = std::make_shared<TSource>();
	std::array Columns{ TDataGridColumn{ L"Topics", 100 }, TDataGridColumn{ L"Person", 100 }, TDataGridColumn{ L"Notes", 100 } };
	Columns[0].Editor = TDataGridEditor::CheckCombo;
	Columns[1].Editor = TDataGridEditor::Lookup;
	Columns[2].Editor = TDataGridEditor::PopupMemo;
	G.Columns = TDataGridColumns(Columns);
	G.SetSource(S);
	G.GetOnBeginEdit().BindRuntime(F,
		[&](TComponent&, TDataGridBeginEdit& A)
		{
			if (A.Field == 0)
				static_cast<TCheckComboBox&>(A.Editor).SetItems(Topics);
			if (A.Field == 1)
				static_cast<TLookupComboBox&>(A.Editor).SetSource(People);
		});
	SetFocus(G.GetHandle());
	CHECK(G.BeginEdit());
	Key(VK_F4);
	Key(VK_DOWN);
	Key(VK_SPACE);
	Key(VK_RETURN);
	CHECK(G.GetEditor());
	Key(VK_TAB);
	CHECK(S->Cells[0] == L"One, \"Two, three\"");
	Key(VK_F4);
	Key(VK_DOWN);
	Key(VK_RETURN);
	Key(VK_TAB);
	CHECK(S->Cells[1] == L"k2");
	Key(VK_F4);
	SetWindowTextW(GetFocus(), L"accepted\r\ntext");
	auto& Editor = static_cast<TPopupMemoEdit&>(*G.GetEditor());
	CHECK(Editor.GetDroppedDown());
	CHECK(SendMessageW(Editor.GetHandle(), WM_MOUSEACTIVATE, reinterpret_cast<WPARAM>(F.GetHandle()), MAKELPARAM(HTCLIENT, WM_LBUTTONDOWN)) ==
		MA_NOACTIVATE);
	SendMessageW(Editor.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
	SendMessageW(Editor.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
	CHECK(!Editor.GetDroppedDown());
	CHECK(G.CommitEdit() && S->Cells[2] == L"accepted\r\ntext");
	CHECK(G.BeginEdit());
	Key(VK_F4);
	CHECK(Editor.GetDroppedDown());
	SetWindowTextW(GetFocus(), L"on leaving");
	SetActiveWindow(F.GetHandle());
	SetFocus(Lookup.GetHandle());
	App.ProcessMessages();
	CHECK(!Editor.GetDroppedDown() && !G.GetEditor() && S->Cells[2] == L"on leaving");
	CHECK(!App.GetLastException());
}

void StoredDataGridRows()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "StockForm";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Stock";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 180 });
	std::array<TDataGridColumn, 8> Columns{};
	for (int I = 0; I < 7; ++I)
	{
		Columns[I].Kind = static_cast<TDataGridColumnKind>(I);
		Columns[I].Field = I + 5;
	}
	Columns[7].Field = 5;
	G.Columns = TDataGridColumns(Columns);
	const auto Rows = G.CreateRows(3);
	CHECK(G.GetSource() == Rows && G.GetStoredRows() == Rows && Rows->GetWriter() == Rows.get());
	std::array<TDataGridValue, 7> Sample;
	Sample[0].Text = LR"(\Harbour)";
	Sample[1].Integer = INT64_MIN;
	Sample[2].Float = 17.125;
	Sample[3].Currency = TDecimal(-72541, 4);
	const TCivilDate Leap(2024, 2, 29);
	Sample[4].Date = Leap;
	Sample[5].Time = std::chrono::milliseconds(86399999);
	Sample[6].DateTime = TCivilDateTime(Leap, 12, 34, 56, 789);
	for (int I = 0; I < 7; ++I)
		Rows->SetValue(0, I + 5, Sample[I]);
	TDataGridValue V;
	V.Text = L"";
	Rows->SetValue(1, 5, V);
	V.Integer = 12;
	Rows->SetValue(1, 6, V);
	V.Integer = 7;
	Rows->SetValue(2, 6, V);
	G.RefreshSource();
	CHECK(G.GetDisplayText({ 7, 0 }) == Sample[0].GetText());
	bool Rejected = false;
	try
	{
		Rows->SetValue(0, 5, V);
	}
	catch (const std::invalid_argument&)
	{
		Rejected = true;
	}
	CHECK(Rejected && G.GetRows().GetCount() == 21);
	auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	const auto Copy = GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Stock").Get()->GetStoredRows();
	CHECK(Copy && Copy->GetRowCount() == 3);
	for (int I = 0; I < 7; ++I)
	{
		Copy->GetValue(0, 5 + I, V);
		CHECK(V.Compare(Sample[I]) == 0);
	}
	Copy->GetValue(1, 5, V);
	CHECK(!V.IsEmpty() && V.GetText().empty());
	Copy->GetValue(2, 5, V);
	CHECK(V.IsEmpty());
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	G.Sort(1);
	CHECK(G.GetSourceRow(1) == 2);
	G.SelectCell({ 0, 1 });
	const auto Id = G.GetRowId(1);
	CHECK(G.BeginEdit());
	SetWindowTextW(GetFocus(), L"Station");
	CHECK(G.CommitEdit());
	Rows->GetValue(2, 5, V);
	CHECK(V.GetText() == L"Station");
	Rows->DeleteRow(1);
	G.RefreshSource();
	CHECK(G.GetRowId(G.GetCurrentCell().Row) == Id && G.GetSourceRow(1) == 1);
	G.ClearSort();
	G.AllowUserToAddRows = true;
	CHECK(G.IsNewRow(2));
	G.SelectCell({ 0, 2 });
	CHECK(G.BeginEdit());
	SetWindowTextW(GetFocus(), L"Road");
	CHECK(G.CommitEdit());
	CHECK(Rows->GetRowCount() == 3 && G.IsNewRow(3) && G.GetDisplayText({ 7, 2 }) == L"Road");
	std::swap(Columns[0], Columns[1]);
	G.Columns = TDataGridColumns(Columns);
	CHECK(G.GetDisplayText({ 1, 1 }) == L"Station");
	for (int I = 0; I < 20; ++I)
	{
		V.Text = std::wstring(1500 + I, L'X');
		Rows->SetValue(1, 5, V);
	}
	Rows->GetValue(0, 5, V);
	CHECK(V.GetText() == Sample[0].GetText());
	Rows->GetValue(2, 5, V);
	CHECK(V.GetText() == L"Road");
	Rejected = false;
	try
	{
		G.Rows = TStringList(std::array<std::wstring_view, 1>{ L"missing fields" });
	}
	catch (const std::invalid_argument&)
	{
		Rejected = true;
	}
	CHECK(Rejected && G.GetSource() == Rows);
	Rows->Clear();
	G.RefreshSource();
	CHECK(G.RowCount == 1 && G.IsNewRow(0));
	G.SetSource({});
	CHECK(!G.GetStoredRows() && !G.GetRows().GetCount() && !G.RowCount);
	const auto Many = G.CreateRows(600);
	Many->SetValue(599, 5, V);
	G.RefreshSource();
	CHECK(G.GetRows().GetCount() == 4200);
	const auto Stored = CaptureForm(Root).GetDocument();
	auto Large = LoadForm(Root.GetContext(), WriteForm(Stored, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Large).GetDocument() == Stored);
	CHECK(!Lease.App().GetLastException());
}

void VirtualGridSpanNavigation()
{
	TOwnedLease Lease;
	auto& F = *Lease.Host();
	auto& G = F.Create<TDataGrid>();
	G.Parent = &F;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 210 });
	std::array Columns{ TDataGridColumn{ L"Train", 80 }, TDataGridColumn{ L"Stop", 80 }, TDataGridColumn{ L"Platform", 80 } };
	Columns[0].Selectable = false;
	G.Columns = TDataGridColumns(Columns);
	G.GetOnCellSpan().BindRuntime(F,
		[](TComponent&, TDataGridCellSpan& Span)
		{
			if (Span.Cell.Row % 2)
			{
				Span.Origin = { 0, Span.Cell.Row };
				Span.ColumnSpan = 3;
			}
		});
	G.GetOnCellState().BindRuntime(F,
		[](TComponent&, TDataGridCellState& State)
		{
			if (State.Cell.Row % 2)
				State.Selectable = State.Cell.Col == 0;
			if (State.Cell.Row == 4 && State.Cell.Col == 2)
				State.Enabled = false;
		});
	G.Rows = TStringList(std::vector<std::wstring_view>(18, L"Test"));
	RealizeHost(F, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	const auto Key = [&](UINT Code, TGridCoord Expected)
	{
		SendMessageW(W, WM_KEYDOWN, Code, 0);
		CHECK(G.GetCurrentCell() == Expected);
	};
	G.SelectCell({ 1, 1 });
	Key(VK_DOWN, { 1, 2 });
	Key(VK_UP, { 0, 1 });
	Key(VK_UP, { 1, 0 });
	Key(VK_DOWN, { 0, 1 });
	G.SelectCell({ 2, 1 });
	Key(VK_DOWN, { 2, 2 });
	Key(VK_DOWN, { 0, 3 });
	Key(VK_DOWN, { 0, 5 });
	Key(VK_UP, { 0, 3 });
	Key(VK_UP, { 2, 2 });
	Key(VK_LEFT, { 1, 2 });
	Key(VK_UP, { 0, 1 });
	Key(VK_UP, { 1, 0 });
	const auto X = G.CellRect({ 2, 0 }).left + 5;
	const auto Y = G.CellRect({ 0, 1 }).top + 5;
	const auto Point = MAKELPARAM(X, Y);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Point);
	SendMessageW(W, WM_LBUTTONUP, 0, Point);
	CHECK((G.GetCurrentCell() == TGridCoord{ 0, 1 }));
	Key(VK_DOWN, { 2, 2 });
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Part;
	CHECK(Grid && Grid->GetItem(1, 2, &Part) == S_OK && Part);
	auto Item = NativeAccessiblePattern<ISelectionItemProvider>(*Part.Get(), UIA_SelectionItemPatternId);
	CHECK(Item && Item->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((G.GetCurrentCell() == TGridCoord{ 0, 1 }));
	Key(VK_UP, { 2, 0 });
}

void VirtualGridAppearance()
{
	VirtualGridSpanNavigation();

	struct TSource final : TDataGridSource
	{
		int GetRowCount() const override
		{
			return 50;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return I + 200;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			V.Text = std::to_wstring(Row) + L"-" + std::to_wstring(Field);
		}
	};

	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "StationForm";
	auto& G = F.Create<TDataGrid>();
	G.Name = "Departures";
	G.Parent = &F;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 430, 236 });
	std::array<TDataGridColumn, 8> Columns{};
	for (auto& C : Columns)
		C.Width = 65;
	Columns[0].Caption = L"Stop";
	Columns[0].Frozen = true;
	Columns[0].Selectable = false;
	Columns[1].Caption = L"Waterfront";
	Columns[1].VerticalHeader = true;
	Columns[4].Empty = true;
	Columns[6].Enabled = false;
	G.Columns = TDataGridColumns(Columns);
	G.GridLines = true;
	const auto Doc = CaptureForm(F).GetDocument();
	auto Loaded = LoadForm(F.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	G.GetOnCellSpan().BindRuntime(F,
		[](TComponent&, TDataGridCellSpan& Span)
		{
			if (Span.Cell.Row >= 1 && Span.Cell.Row <= 2 && Span.Cell.Col >= 1 && Span.Cell.Col <= 2)
			{
				Span.Origin = { 1, 1 };
				Span.ColumnSpan = Span.RowSpan = 2;
			}
		});
	G.GetOnCellState().BindRuntime(F,
		[](TComponent&, TDataGridCellState& State)
		{
			if (State.Cell.Col == 3 && State.Cell.Row == 1)
				State.Enabled = false;
			if (State.Cell.Col == 1 && State.Cell.Row == 3)
				State.Selectable = false;
			if (State.Cell.Col == 2 && State.Cell.Row == 0)
				State.Empty = true;
		});
	int Styles = 0, Backgrounds = 0, Contents = 0;
	bool PaintedFont = false;
	const TGridCoord Origin{ 1, 1 };
	G.GetOnCellStyle().BindRuntime(F,
		[&](TComponent&, TDataGridCellStyle& Style)
		{
			if (Style.Cell == Origin)
			{
				++Styles;
				Style.Bold = true;
				Style.Underline = true;
				Style.TextColor = RGB(32, 45, 77);
				Style.Background = RGB(190, 216, 249);
				Style.BottomBorder = RGB(66, 78, 89);
			}
		});
	G.GetOnDrawCell().BindRuntime(F,
		[&](TComponent&, TDataGridDrawCell& E)
		{
			if (E.Cell != Origin)
				return;
			if (E.Phase == TDataGridDrawPhase::Background)
				++Backgrounds;
			else
			{
				++Contents;
				LOGFONTW Face{};
				GetObjectW(GetCurrentObject(E.Dc, OBJ_FONT), sizeof(Face), &Face);
				PaintedFont = Face.lfWeight == FW_BOLD && Face.lfUnderline && GetTextColor(E.Dc) == RGB(32, 45, 77);
				SetDCBrushColor(E.Dc, RGB(14, 101, 42));
				RECT R{ E.Bounds.left, E.Bounds.top, E.Bounds.left + 12, E.Bounds.top + 12 };
				FillRect(E.Dc, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				E.Handled = true;
			}
		});
	G.SetSource(std::make_shared<TSource>());
	RealizeHost(F, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	CHECK((G.GetCurrentCell() == TGridCoord{ 1, 0 }));
	CHECK(G.GetDisplayText({ 4, 0 }).empty() && G.GetDisplayText({ 2, 0 }).empty() && G.GetDisplayText({ 2, 2 }) == L"1-1");
	const auto Header = G.CellRect({ 1, -1 });
	const auto R = G.CellRect(Origin), Other = G.CellRect({ 2, 2 });
	CHECK(EqualRect(&R, &Other) && R.right == G.CellRect({ 3, 1 }).left && R.bottom == G.CellRect({ 1, 3 }).top);
	CHECK(Header.bottom > 2 * (G.CellRect({ 0, 0 }).bottom - Header.bottom));
	CHECK(G.CellAt({ R.right - 3, R.bottom - 4 }) == Origin);
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		Lease.App().ProcessMessages();
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		Styles = Backgrounds = Contents = 0;
		PaintedFont = false;
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		CHECK(Styles == 1 && Contents == 1 && Backgrounds == 1 && PaintedFont);
		CHECK(Shot.Pixel(R.left + 5, R.top + 6) == RGB(14, 101, 42));
		CHECK(Shot.Pixel(R.right - 8, R.bottom - 4) == RGB(190, 216, 249));
		CHECK(Shot.Pixel(R.right - 8, R.bottom - 1) == RGB(66, 78, 89));
	}
	G.AllowRowResize = true;
	const auto Click = MAKELPARAM(R.right - 3, G.CellRect({ 3, 1 }).bottom);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Click);
	SendMessageW(W, WM_LBUTTONUP, 0, Click);
	CHECK(G.GetCurrentCell() == Origin && G.IsSelected({ 2, 2 }));
	SendMessageW(W, WM_KEYDOWN, VK_RIGHT, 0);
	CHECK((G.GetCurrentCell() == TGridCoord{ 5, 1 }));
	SendMessageW(W, WM_KEYDOWN, VK_LEFT, 0);
	CHECK(G.GetCurrentCell() == Origin);
	SendMessageW(W, WM_KEYDOWN, VK_DOWN, 0);
	CHECK((G.GetCurrentCell() == TGridCoord{ 1, 4 }));
	G.SelectCell({ 6, 1 });
	CHECK((G.GetCurrentCell() == TGridCoord{ 1, 4 }));
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Part;
	CHECK(Grid && Grid->GetItem(2, 2, &Part) == S_OK && Part);
	auto Cell = NativeAccessiblePattern<IGridItemProvider>(*Part.Get(), UIA_GridItemPatternId);
	int V = 0;
	CHECK(Cell && Cell->get_Row(&V) == S_OK && V == 1 && Cell->get_Column(&V) == S_OK && V == 1);
	CHECK(Cell->get_RowSpan(&V) == S_OK && V == 2 && Cell->get_ColumnSpan(&V) == S_OK && V == 2);
	Part.Reset();
	CHECK(Grid->GetItem(1, 3, &Part) == S_OK && Part);
	VARIANT Enabled{};
	CHECK(Part->GetPropertyValue(UIA_IsEnabledPropertyId, &Enabled) == S_OK && Enabled.vt == VT_BOOL && !Enabled.boolVal);
	VariantClear(&Enabled);
	G.TopRow = 2;
	G.LeftCol = 2;
	const auto Partial = G.CellRect({ 2, 2 });
	CHECK(Partial.top == Header.bottom && Partial.left == R.left && G.CellAt({ Partial.left + 1, Partial.top + 1 }) == Origin);
	CHECK(!Lease.App().GetLastException());
}

void VirtualGridFooter()
{
	using F = TDataGridFooter;

	struct TSource final
		: TDataGridSource
		, TDataGridWriter
	{
		std::vector<std::int64_t> Values = std::vector<std::int64_t>(100, 1);
		mutable int Reads = 0;
		bool Reject = false;

		int GetRowCount() const override
		{
			return static_cast<int>(Values.size());
		}

		std::uint64_t GetRowId(int I) const override
		{
			CHECK(I < GetRowCount());
			return 1000 + I;
		}

		std::optional<std::uint64_t> GetNewRowId() const override
		{
			return 1000 + GetRowCount();
		}

		void GetValue(int Row, int, TDataGridValue& V) const override
		{
			++Reads;
			CHECK(Row < GetRowCount());
			if (Row != 2)
				V.Integer = Values.at(Row);
		}

		TDataGridWriter* GetWriter() noexcept override
		{
			return this;
		}

		bool SetValue(int Row, int, const TDataGridValue& V) override
		{
			if (Reject)
				return false;
			if (Row == GetRowCount())
				Values.push_back(V.GetInteger());
			else
				Values.at(Row) = V.GetInteger();
			return true;
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Books";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Ledger";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 170 });
	std::array<TDataGridColumn, 6> Cols{};
	const std::array Modes{ F::Text, F::Sum, F::Average, F::Minimum, F::Maximum, F::Count };
	for (int I = 0; I < 6; ++I)
	{
		auto& C = Cols[I];
		C.Caption = L"Column " + std::to_wstring(I);
		C.Width = 96;
		C.Kind = TDataGridColumnKind::Integer;
		C.Field = 0;
		C.Editor = TDataGridEditor::Text;
		C.Format = L"N0";
		C.Footer = Modes[I];
	}
	Cols[0].Frozen = true;
	Cols[0].FooterText = L"Total";
	G.Columns = TDataGridColumns(Cols);
	G.AllowUserToAddRows = true;
	G.GridLines = true;
	G.VerticalLines = false;
	G.ShowIndicator = true;
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	auto S = std::make_shared<TSource>();
	S->Values[0] = 3;
	G.SetSource(S);
	CHECK(G.RowCount == 101 && G.IsNewRow(100) && G.GetDisplayText({ 1, 100 }).empty());
	CHECK(G.GetFooterText(0) == L"Total" && G.GetFooterText(1) == L"101" && G.GetFooterText(5) == L"100");
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	const auto Original = Lease.App().GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		Lease.App().ProcessMessages();
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		const auto Row = G.CellRect({ 0, 1 });
		const auto Top = Client.bottom - G.CellRect({ 0, -1 }).bottom;
		const auto Face = SystemColor(COLOR_BTNFACE), Edge = SystemColor(COLOR_3DSHADOW);
		CHECK(Shot.Pixel(Row.left + 2, Top + 2) == Face);
		CHECK(Shot.Pixel(Row.left + 2, Top) == Edge);
		CHECK(Shot.Pixel(Row.left / 2, Row.top + 2) == Face);
		CHECK(Shot.Pixel(Row.left - 1, Row.top + 2) == Edge);
		CHECK(Shot.Pixel(Row.left + 2, Row.top + 2) != Face);
		const auto Strong = SystemColor(Mode == TColorMode::Dark ? COLOR_3DHIGHLIGHT : COLOR_3DDKSHADOW);
		const auto Width = MulDiv(2, GetDpiForWindow(W), 96);
		for (bool Pixel : { false, true })
		{
			G.SmoothScroll = Pixel ? TDataGridScrollMode::Horizontal : TDataGridScrollMode::None;
			G.GridLines = !Pixel;
			G.VerticalLines = !Pixel;
			G.TopRow = 100;
			const auto LastRow = G.CellRect({ 0, 100 });
			const int X = LastRow.right;
			const auto CheckDivider = [&](bool Holding)
			{
				SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
				GdiFlush();
				for (auto Y : std::array<LONG, 4>{ 3, G.CellRect({ 0, G.TopRow }).top + 3, LastRow.top + 3, Client.bottom - 3 })
				{
					CHECK((Shot.Pixel(X - Width, Y) == Strong) == Holding);
					CHECK((Shot.Pixel(X - 1, Y) == Strong) == Holding);
				}
				if (!Holding && !Pixel)
					CHECK(Shot.Pixel(X - 1, LastRow.top + 3) == Edge);
			};
			const auto Scroll = [&](WPARAM Command)
			{
				ValidateRect(W, nullptr);
				SendMessageW(W, WM_HSCROLL, Command, 0);
				auto Damage = CreateRectRgn(0, 0, 0, 0);
				GetUpdateRgn(W, Damage, FALSE);
				CHECK(PtInRegion(Damage, X - Width, 3) && !PtInRegion(Damage, X - Width - 1, 3));
				DeleteObject(Damage);
			};
			CheckDivider(false);
			Scroll(Pixel ? MAKEWPARAM(SB_THUMBTRACK, 1) : SB_LINERIGHT);
			CHECK(G.LeftCol == (Pixel ? 1 : 2));
			CheckDivider(true);
			Scroll(SB_LEFT);
			CheckDivider(false);
		}
		G.SmoothScroll = TDataGridScrollMode::None;
		G.GridLines = true;
		G.VerticalLines = false;
		G.TopRow = 0;
	}
	Lease.App().SetColorMode(Original);
	G.LeftCol = 3;
	G.TopRow = 20;
	auto A = G.CellRect({ 0, 20 });
	auto B = G.CellRect({ 3, 20 });
	RECT Area{};
	GetClientRect(W, &Area);
	CHECK(A.left > 0 && B.left == A.right && !G.CellAt({ A.left - 1, A.top }));
	CHECK(!G.CellAt({ A.left, Area.bottom - 1 }));
	S->Reads = 0;
	RedrawWindow(W, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
	CHECK(S->Reads > 0 && S->Reads < 60);
	S->Reads = 0;
	RECT Last{ 0, Area.bottom - 2, Area.right, Area.bottom };
	RedrawWindow(W, &Last, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
	CHECK(S->Reads == 0);
	G.SetRowFilter(
		[](const TDataGridSource&, int Row)
		{
			return Row < 3;
		});
	CHECK(G.RowCount == 4 && G.GetFooterText(5) == L"3");
	CHECK(G.GetFooterText(1) == L"4" && G.GetFooterText(2) == L"2");
	CHECK(G.GetFooterText(3) == L"1" && G.GetFooterText(4) == L"3");
	S->Values[1] = 7;
	G.UpdateCellValue({ 1, 1 });
	CHECK(G.GetFooterText(1) == L"10" && G.GetFooterText(2) == L"5" && G.GetFooterText(4) == L"7");
	G.ClearFilters();
	G.Sort(1);
	CHECK(G.IsNewRow(100));
	G.SelectCell({ 1, 100 });
	CHECK(G.BeginEdit());
	SetWindowTextW(GetFocus(), L"42");
	G.CancelEdit();
	CHECK(G.RowCount == 101 && S->GetRowCount() == 100);
	CHECK(G.BeginEdit());
	SetWindowTextW(GetFocus(), L"9");
	S->Reject = true;
	CHECK(!G.CommitEdit() && G.GetEditor() && G.IsNewRow(100));
	S->Reject = false;
	CHECK(G.CommitEdit() && !G.GetEditor());
	CHECK(G.RowCount == 102 && G.IsNewRow(101) && S->Values.back() == 9 && G.GetRowId(G.GetCurrentCell().Row) == 1100);
	CHECK(G.GetFooterText(1) == L"116" && G.GetFooterText(5) == L"101");
	G.AllowUserToAddRows = false;
	CHECK(G.RowCount == 101 && !G.IsNewRow(100));
	G.Columns =
		TDataGridColumns(std::array{ TDataGridColumn{ L"Amount", 100, 24, THeaderAlignment::Right, true, false, 0, TDataGridColumnKind::Integer } });
	CHECK(G.GetFooterText(0).empty() && G.CellAt({ A.left, Area.bottom - 1 }));
	CHECK(!Lease.App().GetLastException());
}

void GestureEscape()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Grid = Root.Create<TDataGrid>();
	Grid.Parent = &Root;
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 280, 100 });
	const TDataGridColumns Columns(std::array{ TDataGridColumn{ L"Name", 80 }, TDataGridColumn{ L"Size", 80 } });
	Grid.Columns = Columns;
	Grid.Rows = TStringList(std::array<std::wstring_view, 2>{ L"A", L"1" });
	auto& Track = Root.Create<TTrackBar>();
	Track.Parent = &Root;
	Track.SetGeometry(TChildGeometry{ { 0, 110 }, 200, 36 });
	Root.SetKeyPreview(true);
	unsigned Escapes = 0;
	Root.GetOnKeyDown().BindRuntime(Root,
		[&](TComponent&, TKeyEventArgs& E)
		{
			if (E.Key == VK_ESCAPE)
			{
				++Escapes;
				E.Key = 0;
				Root.Close();
			}
		});
	Root.GetOnKeyUp().BindRuntime(Root,
		[&](TComponent&, TKeyEventArgs& E)
		{
			if (E.Key == VK_ESCAPE)
				++Escapes;
		});
	Root.GetOnKeyPress().BindRuntime(Root,
		[&](TComponent&, TKeyPressArgs& E)
		{
			if (E.Character == VK_ESCAPE)
				++Escapes;
		});
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	Lease.App().ProcessMessages();
	const auto Escape = [&](HWND Window)
	{
		CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, 1));
		CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, MAKELPARAM(1, KF_REPEAT)));
		CHECK(PostMessageW(Window, WM_CHAR, VK_ESCAPE, 1));
		CHECK(PostMessageW(Window, WM_KEYUP, VK_ESCAPE, MAKELPARAM(1, KF_REPEAT | KF_UP)));
		Lease.App().ProcessMessages();
	};
	const auto Hold = [](TScopedKeyboardState& Keys)
	{
		TKeyboardTable State{};
		State[VK_LBUTTON] = 0x80;
		Keys.Set(State);
	};
	const HWND W = Grid.GetHandle();
	SetFocus(W);
	const int Edge = Grid.CellRect({ 0, -1 }).right;
	for (const bool Resize : { false, true })
	{
		TScopedKeyboardState Keys;
		Hold(Keys);
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Resize ? Edge - 1 : 15, 6));
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Edge + 30, 6));
		CHECK(GetCapture() == W && (GetKeyState(VK_LBUTTON) & 0x8000));
		CHECK(Resize ? Grid.GetColWidth(0) > 80 : ImageList_GetDragImage(nullptr, nullptr) != nullptr);
		Escape(W);
		CHECK(!Escapes && Root.HandleAllocated() && !GetCapture() && !ImageList_GetDragImage(nullptr, nullptr));
		Keys.Restore();
		SendMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(Edge + 30, 6));
		CHECK(Grid.GetColumns() == Columns);
	}
	TOwnedDialog Dialog(Lease.Ui(), Root);
	auto& List = Dialog.Form->Create<TListView>();
	List.Parent = Dialog.Form.get();
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 220, 100 });
	List.SetShowColumnHeaders(false);
	List.ItemDragMode = TListItemDragMode::Automatic;
	List.SetData(
		TListColumnCollection(std::array{ TListViewColumn{ L"Name", -1 } }), TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha" } }), {});
	Dialog.Realize();
	TOwnedActor Actor;
	bool CancelledDrag = false;
	Actor.Call = [&]
	{
		if (Actor.Calls > 1)
		{
			Dialog.Form->Close();
			return;
		}
		const auto H = List.GetHandle();
		SetFocus(H);
		TScopedKeyboardState Keys;
		Hold(Keys);
		// Let the native list detect the threshold and send LVN_BEGINDRAG.
		CHECK(PostMessageW(H, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(90, 8)));
		CHECK(PostMessageW(H, WM_LBUTTONUP, 0, MAKELPARAM(90, 8)));
		NativeSendMessage(H, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8));
		MSG Pending{};
		PeekMessageW(&Pending, H, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE);
		CHECK(GetCapture() == H && ImageList_GetDragImage(nullptr, nullptr));
		Escape(H);
		CancelledDrag = !Dialog.Cancels && !GetCapture() && !ImageList_GetDragImage(nullptr, nullptr);
		Keys.Restore();
		NativeSendMessage(H, WM_LBUTTONUP, 0, MAKELPARAM(90, 8));
		CHECK(PostMessageW(H, WM_KEYDOWN, VK_ESCAPE, 1));
		Actor.Post(*Dialog.Form);
	};
	Actor.Attach(*Dialog.Form);
	Actor.Post(*Dialog.Form);
	CHECK(Dialog.Form->ShowModal(Root) == TModalResult::Cancelled);
	CHECK(CancelledDrag && Dialog.Cancels == 1 && !Dialog.Accepts);
	{
		const HWND Slider = Track.GetHandle();
		SetFocus(Slider);
		TScopedKeyboardState Keys;
		Hold(Keys);
		RECT Thumb{};
		NativeSendMessage(Slider, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&Thumb));
		const auto P = MAKELPARAM((Thumb.left + Thumb.right) / 2, (Thumb.top + Thumb.bottom) / 2);
		NativeSendMessage(Slider, WM_LBUTTONDOWN, MK_LBUTTON, P);
		CHECK(GetCapture() == Slider);
		Escape(Slider);
		CHECK(!Escapes && !GetCapture());
		NativeSendMessage(Slider, WM_LBUTTONUP, 0, P);
	}
	if (!Escapes)
	{
		SetFocus(W);
		CHECK(PostMessageW(W, WM_KEYDOWN, VK_ESCAPE, 1));
		Lease.App().ProcessMessages();
		CHECK(Escapes == 1);
	}
	Root.GetOnKeyDown().Clear();
	Root.GetOnKeyPress().Clear();
	Root.GetOnKeyUp().Clear();
	Root.SetKeyPreview(false);
}

HWND GridLabelTip(HWND W, TOOLINFOW& Tool)
{
	HWND Tip = nullptr;
	while ((Tip = FindWindowExW(nullptr, Tip, TOOLTIPS_CLASSW, nullptr)) != nullptr)
	{
		if (GetWindowThreadProcessId(Tip, nullptr) == GetCurrentThreadId() && IsWindowVisible(Tip) &&
			SendMessageW(Tip, TTM_GETCURRENTTOOLW, 0, reinterpret_cast<LPARAM>(&Tool)) && Tool.hwnd == W)
			return Tip;
	}
	return nullptr;
}

void GridRefreshViewport()
{
	struct TRows final : TDataGridSource
	{
		std::vector<int> Ids;
		mutable int Reads = 0, Counts = 0;

		int GetRowCount() const override
		{
			++Counts;
			return static_cast<int>(Ids.size());
		}

		std::uint64_t GetRowId(int I) const override
		{
			return Ids.at(I);
		}

		void GetValue(int Row, int Col, TDataGridValue& V) const override
		{
			++Reads;
			V.Text = std::to_wstring(Ids.at(Row)) + (Col ? L" detail" : L" process name with a label tip");
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 335, 184 });
	std::array Columns{ TDataGridColumn{ L"Name", 85 }, TDataGridColumn{ L"One", 109 }, TDataGridColumn{ L"Two", 121 },
		TDataGridColumn{ L"Three", 90 } };
	Columns[0].Frozen = true;
	G.Columns = TDataGridColumns(Columns);
	G.RowSelect = true;
	G.ShowIndicator = true;
	auto Source = std::make_shared<TRows>();
	auto& Ids = Source->Ids;
	for (int I = 1; I <= 80; ++I)
		Ids.push_back(I);
	G.SetSource(Source);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const HWND W = G.GetHandle();
	SetFocus(W);
	int Scrolls = 0;
	using M = TDataGridScrollMode;
	G.GetOnScroll().BindRuntime(Root,
		[&](TComponent&, M)
		{
			++Scrolls;
		});
	const auto Paint = [&](TImageBitmap& Shot)
	{
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
	};
	const HRGN Damage = CreateRectRgn(0, 0, 0, 0);
	CHECK(SetWindowSubclass(W, RecordGridDamage, 67, reinterpret_cast<DWORD_PTR>(Damage)));
	const auto ComparePaint = [&](auto Change, bool Clean = false)
	{
		UpdateWindow(W);
		RECT R{};
		GetWindowRect(W, &R);
		TImageBitmap Surface(R.right - R.left, R.bottom - R.top), Full(R.right - R.left, R.bottom - R.top);
		Paint(Surface);
		SetRectRgn(Damage, 0, 0, 0, 0);
		const auto X = GetScrollPos(W, SB_HORZ);
		const auto Events = Scrolls;
		Source->Reads = 0;
		Change();
		UpdateWindow(W);
		CHECK(Scrolls == Events && GetScrollPos(W, SB_HORZ) == X);
		RECT Bounds{};
		const bool Empty = GetRgnBox(Damage, &Bounds) == NULLREGION;
		CHECK(Empty == Clean);
		if (Clean)
			CHECK(Source->Reads == 0);
		// Project only damaged pixels onto the previous image and compare with a complete repaint.
		if (!Empty)
		{
			SelectClipRgn(Surface.Dc, Damage);
			Paint(Surface);
			SelectClipRgn(Surface.Dc, nullptr);
		}
		Paint(Full);
		GetClientRect(W, &R);
		bool Equal = true;
		for (int Y = 0; Y < R.bottom; ++Y)
		{
			const auto I = Surface.Width * Y;
			Equal &= std::equal(Surface.Pixels + I, Surface.Pixels + I + R.right, Full.Pixels + I);
		}
		CHECK(Equal);
	};
	const auto Refresh = [&](int Top, auto Change, bool Clean = false)
	{
		ComparePaint(
			[&]
			{
				Change();
				G.RefreshSource(Top);
			},
			Clean);
	};
	const auto Remove = [&]
	{
		Ids.erase(Ids.begin());
	};
	const auto Insert = [&]
	{
		Ids.insert(Ids.begin(), 1);
	};
	const auto Dirty = [&](int Row)
	{
		const auto B = G.CellRect({ 0, Row });
		return PtInRegion(Damage, B.left + 1, B.top + 1) != FALSE;
	};
	const auto None = [] {};
	for (auto Mode : { M::None, M::Horizontal, M::Vertical, M::Both })
	{
		G.SmoothScroll = Mode;
		G.SelectCell({ 0, 22 });
		G.TopRow = 20;
		const bool Pixels = Mode == M::Vertical || Mode == M::Both;
		SendMessageW(W, WM_HSCROLL, SB_LEFT, 0);
		SendMessageW(W, WM_HSCROLL, Mode == M::Horizontal || Mode == M::Both ? MAKEWPARAM(SB_THUMBTRACK, 13) : SB_LINERIGHT, 0);
		const auto H = G.CellRect({ 0, 20 });
		const auto Hit = MAKELPARAM(H.left + 5, H.top + 3);
		SendMessageW(W, WM_MOUSEMOVE, 0, Hit);
		SendMessageW(W, WM_MOUSEHOVER, 0, Hit);
		TOOLINFOW Tool{ sizeof(Tool) };
		const auto Tip = GridLabelTip(W, Tool);
		CHECK(Tip);
		Refresh(19, Remove, true);
		CHECK(G.TopRow == 19 && G.GetFocusedRow() == 21 && G.GetSelectedRows() == std::vector<int>{ 21 } && IsWindowVisible(Tip));
		CHECK(GetScrollPos(W, SB_VERT) == (Pixels ? 19 * (H.bottom - H.top) : 20));
		Refresh(20, Insert, true);
		CHECK(G.GetRowId(G.GetFocusedRow()) == 23 && IsWindowVisible(Tip));
		SendMessageW(W, WM_MOUSELEAVE, 0, 0);
		if (Pixels)
		{
			SendMessageW(W, WM_VSCROLL, SB_TOP, 0);
			SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 7), 0);
			CHECK(G.CellRect({ 0, 0 }).top == H.top - 7);
			Refresh(0, None);
			CHECK(G.CellRect({ 0, 0 }).top == H.top);
		}
		Refresh(INT_MAX, None);
		const int Last = G.TopRow;
		G.SetTopRow(79);
		CHECK(Last == G.TopRow && Last > 20 && Last < 79);
		Refresh(0, None);
		CHECK(G.TopRow == 0 && G.CellRect({ 0, 0 }).top == H.top);
	}
	const int Counts = Source->Counts;
	CHECK(Throws<std::out_of_range>(
			  [&]
			  {
				  G.RefreshSource(-1);
			  }) &&
		G.TopRow == 0 && Source->Counts == Counts);
	G.TopRow = 20;
	Refresh(
		20,
		[&]
		{
			std::swap(Ids[70], Ids[71]);
		},
		true);
	Refresh(20,
		[&]
		{
			std::swap(Ids[21], Ids[23]);
		});
	CHECK(!Dirty(20) && Dirty(21) && !Dirty(22) && Dirty(23) && !Dirty(24));
	G.SetRowHeight(21, 48);
	Refresh(19, Remove, true);
	CHECK(G.GetRowHeight(20) == 48);
	Refresh(20, Insert, true);
	G.ResetRowHeight(21);
	G.AlternatingRows = true;
	Refresh(19, Remove);
	CHECK(Dirty(19) && Dirty(22));
	Refresh(
		17,
		[&]
		{
			Ids.erase(Ids.begin(), Ids.begin() + 2);
		},
		true);
	Refresh(20,
		[&]
		{
			Ids.insert(Ids.begin(), { 1, 2, 3 });
		});
	G.AlternatingRows = false;
	// Removing the active record changes its successor's indicator and selection
	// even when the successor remains on the same scan lines.
	G.SelectCell({ 0, 19 });
	G.TopRow = 20;
	Refresh(19,
		[&]
		{
			Ids.erase(Ids.begin() + 19);
		});
	CHECK(Dirty(19) && !Dirty(20) && G.GetFocusedRow() == 19 && G.GetSelectedRows() == std::vector<int>{ 19 });
	Refresh(
		20,
		[&]
		{
			Ids.insert(Ids.begin() + 19, 20);
		},
		true);
	G.GetOnCellStyle().BindRuntime(Root,
		[](TComponent&, TDataGridCellStyle& Style)
		{
			Style.Bold = Style.Cell.Row % 2 != 0;
		});
	Refresh(19, Remove);
	CHECK(Dirty(19) && Dirty(20));
	G.GetOnCellStyle().Clear();
	const auto B = G.CellRect({ 0, -1 });
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(B.right - 1, 4));
	SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(B.right + 3, 4));
	Insert();
	G.RefreshSource(20);
	CHECK(GetCapture() == W);
	SendMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(B.right + 17, 4));
	CHECK(GetCapture() != W && G.GetColWidth(0) == 85 + MulDiv(18, 96, GetDpiForWindow(W)));
	{
		auto Raw = NativeAccessibleRaw(G);
		auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
		TAccessibilityEventClient Client(W);
		CHECK(Client.Code == S_OK);
		TAccessiblePublicationTrace Trace(
			W, nullptr,
			+[](const Detail::TNativeAccessibilityTestAccess::TObservation& O) noexcept
			{
				return std::string_view(O.Event) == "structure-raised";
			});
		int Count = 0;
		Remove();
		G.RefreshSource(19);
		CHECK(Grid && Grid->get_RowCount(&Count) == S_OK && Count == 79 && G.TopRow == 19);
		CHECK(Trace.Entries().size() == 1);
		Source->Reads = 0;
		G.RefreshSource(19);
		CHECK(Trace.Entries().size() == 1 && Source->Reads == 0);
		// Scroll bars change the client size synchronously. Fitting a column in
		// OnResize must leave both axes, the paint region and the peer up to date.
		const auto Long = Ids;
		const auto Selected = G.GetRowId(G.GetFocusedRow());
		const auto Dpi = GetDpiForWindow(W);
		int Fitted = 0;
		G.GetOnResize().BindRuntime(Root,
			[&](TComponent&)
			{
				RECT R{};
				GetClientRect(W, &R);
				Fitted = MulDiv(R.right, 96, Dpi) / 2;
				G.SetColWidth(1, Fitted);
			});
		const auto Resize = [&](auto Publish, int Top)
		{
			for (bool Grow : { false, true })
			{
				const auto Events = Trace.Entries().size();
				Fitted = 0;
				ComparePaint(
					[&]
					{
						if (Grow)
							Ids = Long;
						else
							Ids = { static_cast<int>(Selected), 81 };
						Publish();
					});
				CHECK(Fitted && G.GetColWidth(1) == Fitted);
				CHECK(G.TopRow == (Grow ? Top : 0) && G.GetRowId(G.GetFocusedRow()) == Selected &&
					G.GetSelectedRows() == std::vector<int>{ G.GetFocusedRow() });
				CHECK(bool(GetWindowLongPtrW(W, GWL_STYLE) & WS_VSCROLL) == Grow);
				SCROLLINFO I{ sizeof(I), SIF_RANGE };
				CHECK(GetScrollInfo(W, SB_HORZ, &I) && I.nMax + 1 == MulDiv(Fitted, Dpi, 96) + MulDiv(121, Dpi, 96) + MulDiv(90, Dpi, 96));
				CHECK(Trace.Entries().size() == Events + 1);
			}
		};
		Resize(
			[&]
			{
				G.RefreshSource();
			},
			0);
		Resize(
			[&]
			{
				G.RefreshSource(11);
			},
			11);
		Resize(
			[&]
			{
				G.SetSource(Source);
			},
			0);
		G.GetOnResize().Clear();

		bool Measured = false;
		G.GetOnMeasureRow().BindRuntime(Root,
			[&](TComponent&, TDataGridMeasureRow& Row)
			{
				if (!std::exchange(Measured, true))
					G.SetRowHeight(Row.Row + 1, 49);
			});
		const auto Events = Trace.Entries().size();
		ComparePaint(
			[&]
			{
				Ids.push_back(81);
				G.RefreshSource(13);
			});
		G.GetOnMeasureRow().Clear();
		CHECK(Measured && G.TopRow == 13 && G.GetRowHeight(14) == 49);
		const auto Line = G.CellRect({ 0, 13 });
		const int Step = Line.bottom - Line.top;
		SCROLLINFO Vertical{ sizeof(Vertical), SIF_RANGE | SIF_POS };
		CHECK(GetScrollInfo(W, SB_VERT, &Vertical) && Vertical.nPos == 13 * Step &&
			Vertical.nMax + 1 == (G.GetRowCount() - 1) * Step + MulDiv(49, Dpi, 96));
		CHECK(G.GetRowId(G.GetFocusedRow()) == Selected && G.GetSelectedRows() == std::vector<int>{ G.GetFocusedRow() });
		CHECK(Trace.Entries().size() == Events + 1);
		Ids.pop_back();
		G.RefreshSource();
	}
	CHECK(RemoveWindowSubclass(W, RecordGridDamage, 67));
	DeleteObject(Damage);

	G.SetRowFilter(
		[&](const TDataGridSource&, int Row)
		{
			return Ids[Row] % 2 == 0;
		});
	G.Sort(0, TListSortIndicator::Descending);
	const auto Expected = G.GetRowId(10);
	std::reverse(Ids.begin(), Ids.end());
	G.RefreshSource(10);
	CHECK(G.TopRow == 10 && G.GetRowCount() == 40 && G.GetRowId(G.TopRow) == Expected);
	G.ClearSort();
	G.ClearFilters();
	Ids.resize(2);
	G.RefreshSource(123);
	CHECK(G.TopRow == 0 && G.GetRowCount() == 2);
	Ids.clear();
	G.RefreshSource(INT_MAX);
	CHECK(G.TopRow == 0 && G.GetRowCount() == 0);
}

void GridResizeTracking()
{
	struct TRows final : TDataGridSource
	{
		int Count = 100;
		bool Reverse = false;

		int GetRowCount() const override
		{
			return Count;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return Reverse ? Count - I : I + 1;
		}

		void GetValue(int, int, TDataGridValue& V) const override
		{
			V.Text = L"Row";
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 776, 636 });
	std::array Columns{ TDataGridColumn{ L"Name", 145 }, TDataGridColumn{ L"A", 50 }, TDataGridColumn{ L"B", 98 }, TDataGridColumn{ L"C", 80 },
		TDataGridColumn{ L"D", 50 }, TDataGridColumn{ L"E", 98 }, TDataGridColumn{ L"F", 80 }, TDataGridColumn{ L"G", 60 },
		TDataGridColumn{ L"H", 98 } };
	Columns[0].Frozen = true;
	G.Columns = TDataGridColumns(Columns);
	G.RowSelect = true;
	G.AllowRowResize = true;
	auto Rows = std::make_shared<TRows>();
	G.SetSource(Rows);
	int Changes = 0;
	G.GetOnColumnResized().BindRuntime(Root,
		[&](TComponent&, int Col, int Width)
		{
			CHECK(Col == 6 && G.GetColWidth(Col) == Width);
			++Changes;
		});
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const HWND W = G.GetHandle();
	const auto Dpi = GetDpiForWindow(W);
	const auto Px = [&](int L)
	{
		return MulDiv(L, Dpi, 96);
	};
	// Fit the headings exactly, including at a scale where widths round separately.
	int Width = 0;
	for (const auto& C : Columns)
		Width += Px(C.Width);
	RECT Outer{}, Client{};
	CHECK(GetWindowRect(W, &Outer) && GetClientRect(W, &Client));
	CHECK(SetWindowPos(W, nullptr, 0, 0, Width + Outer.right - Outer.left - Client.right, Px(636) + Outer.bottom - Outer.top - Client.bottom,
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
	const auto Bar = [&](LONG Style)
	{
		return (GetWindowLongPtrW(W, GWL_STYLE) & Style) != 0;
	};
	const auto Send = [&](UINT M, int X, int Y)
	{
		SendMessageW(W, M, M == WM_LBUTTONUP ? 0 : MK_LBUTTON, MAKELPARAM(X, Y));
	};
	const int Y = Px(12);
	int X = 0, Start = 0;
	const auto Begin = [&]
	{
		Changes = 0;
		Start = G.GetColWidth(6);
		X = G.CellRect({ 6, -1 }).right - Px(3);
		Send(WM_LBUTTONDOWN, X, Y);
		CHECK(GetCapture() == W);
	};
	const auto Move = [&](int Delta)
	{
		Send(WM_MOUSEMOVE, X + Px(Delta), Y);
		CHECK(G.GetColWidth(6) == Start + Delta && GetCapture() == W && !Changes);
	};
	const auto End = [&](int Delta)
	{
		Send(WM_LBUTTONUP, X + Px(Delta), Y);
		CHECK(G.GetColWidth(6) == Start + Delta && GetCapture() != W && Changes == 1);
	};
	for (auto Mode : { TDataGridScrollMode::Horizontal, TDataGridScrollMode::None })
	{
		G.SmoothScroll = Mode;
		G.SetColWidth(6, 80);
		CHECK(Bar(WS_VSCROLL) && !Bar(WS_HSCROLL));
		Begin();
		for (int D : { 1, 3, 7, 30 })
			Move(D);
		CHECK(Bar(WS_HSCROLL));
		End(30);
		G.SetColWidth(6, 80);
		Begin();
		Move(5);
		CHECK(Bar(WS_HSCROLL));
		Move(-5);
		CHECK(!Bar(WS_HSCROLL));
		CHECK(PostMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(X + Px(30), Y)));
		Move(30);
		CHECK(Bar(WS_HSCROLL));
		MSG Up{};
		CHECK(PeekMessageW(&Up, W, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE) && Up.message == WM_LBUTTONUP);
		DispatchMessageW(&Up);
		CHECK(G.GetColWidth(6) == 110 && GetCapture() != W && Changes == 1);
		const int Right = G.CellRect({ 6, -1 }).right;
		SendMessageW(W, WM_HSCROLL, SB_RIGHT, 0);
		CHECK(G.CellRect({ 6, -1 }).right < Right);
		Begin();
		Move(-10);
		Move(-31);
		CHECK(!Bar(WS_HSCROLL));
		End(-31);
	}
	G.SetColWidth(6, 80);
	for (UINT Cancel : { WM_KEYDOWN, WM_CANCELMODE, WM_CAPTURECHANGED })
	{
		Begin();
		Move(8);
		CHECK(Bar(WS_HSCROLL));
		if (Cancel == WM_CAPTURECHANGED)
			ReleaseCapture();
		else
			SendMessageW(W, Cancel, Cancel == WM_KEYDOWN ? VK_ESCAPE : 0, 0);
		CHECK(GetCapture() != W && G.GetColWidth(6) == 80 && !Changes && !Bar(WS_HSCROLL));
		Send(WM_LBUTTONUP, X + Px(8), Y);
		CHECK(!Changes);
	}
	Begin();
	Move(4);
	Rows->Reverse = true;
	Rows->Count = 2;
	G.RefreshSource();
	CHECK(!Bar(WS_VSCROLL));
	Move(7);
	Rows->Reverse = false;
	Rows->Count = 120;
	G.RefreshSource();
	CHECK(Bar(WS_VSCROLL));
	Move(25);
	End(25);
	G.SetColWidth(6, 80);
	const auto R = G.CellRect({ 1, 1 });
	const int Height = G.GetRowHeight(1);
	Send(WM_LBUTTONDOWN, R.left + 10, R.bottom - 1);
	Send(WM_MOUSEMOVE, R.left + 10, R.bottom - 1 + Px(8));
	G.SetColWidth(6, 100);
	CHECK(GetCapture() == W && Bar(WS_HSCROLL));
	Send(WM_LBUTTONUP, R.left + 10, R.bottom - 1 + Px(16));
	CHECK(GetCapture() != W && G.GetRowHeight(1) == Height + 16);
	const int Drop = G.CellRect({ 3, -1 }).right - Px(8);
	Send(WM_LBUTTONDOWN, R.left + 10, Y);
	Send(WM_MOUSEMOVE, Drop, Y);
	Rows->Count = 2;
	G.RefreshSource();
	CHECK(!Bar(WS_VSCROLL) && GetCapture() == W && ImageList_GetDragImage(nullptr, nullptr));
	Send(WM_LBUTTONUP, Drop, Y);
	CHECK(GetCapture() != W && !ImageList_GetDragImage(nullptr, nullptr) && G.GetColumns().Get(3).Caption == L"A");
}

void GridParentResizeTracking()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	const auto Size = [&](int Height)
	{
		Root.SetGeometry(TFormGeometry{ { 40, 40 }, { 440, Height } });
	};
	Size(340);
	auto& Box = Root.Create<TScrollBox>();
	Box.Parent = &Root;
	Box.Align = TAlign::Client;
	auto& Grid = Root.Create<TStringGrid>();
	Grid.Parent = &Box;
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 340, 150 });
	Grid.ColCount = 4;
	Grid.RowCount = 5;
	Grid.DefaultColWidth = 80;
	Grid.DefaultRowHeight = 24;
	Grid.Options = Grid.GetOptions() | TGridOption::ColSizing | TGridOption::RowSizing;
	auto& Header = Root.Create<THeader>();
	Header.Parent = &Box;
	Header.SetGeometry(TChildGeometry{ { 0, 160 }, 340, 28 });
	Header.Sections = TStringList(std::array<std::wstring_view, 2>{ L"Name", L"Size" });
	Header.AllowResize = true;
	auto& Inspector = Root.Create<TPropertyGrid>();
	Inspector.Parent = &Box;
	Inspector.SetGeometry(TChildGeometry{ { 0, 200 }, 340, 100 });
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto Px = [&](int V)
	{
		return MulDiv(V, GetDpiForWindow(Grid.GetHandle()), 96);
	};
	const auto Drag = [&](HWND W, int X, int Y, bool Vertical, auto Resize)
	{
		auto At = [&](int D)
		{
			return MAKELPARAM(X + (Vertical ? 0 : Px(D)), Y + (Vertical ? Px(D) : 0));
		};
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, At(0));
		CHECK(GetCapture() == W);
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, At(32));
		Resize();
		CHECK(GetCapture() == W);
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, At(50));
		SendMessageW(W, WM_LBUTTONUP, 0, At(50));
		CHECK(GetCapture() != W);
	};
	Drag(Grid.GetHandle(), Grid.CellRect({ 1, 0 }).right - 1, 5, false,
		[&]
		{
			CHECK(GetWindowLongPtrW(Grid.GetHandle(), GWL_STYLE) & WS_HSCROLL);
			Size(240);
			CHECK(GetWindowLongPtrW(Box.GetHandle(), GWL_STYLE) & WS_VSCROLL);
		});
	CHECK(Grid.GetColWidth(1) == 130);
	Drag(Grid.GetHandle(), 5, Grid.CellRect({ 0, 1 }).bottom - 1, true,
		[&]
		{
			CHECK(GetWindowLongPtrW(Grid.GetHandle(), GWL_STYLE) & WS_VSCROLL);
			Size(340);
		});
	CHECK(Grid.GetRowHeight(1) == 74);
	const int Before = Header.GetSectionWidth(0);
	Drag(Header.GetHandle(), Px(Before), 5, false,
		[&]
		{
			Size(330);
		});
	CHECK(Header.GetSectionWidth(0) == Before + 50);
	const int Divider = Inspector.GetDivider();
	Drag(Inspector.GetHandle(), Px(Divider), 5, false,
		[&]
		{
			Size(320);
		});
	CHECK(Inspector.GetDivider() == Divider + 50);
}

void GridHeadingDrag()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 140 });
	const TDataGridColumns Columns(std::array{
		TDataGridColumn{ L"Name", 80 }, TDataGridColumn{ L"Size", 80 }, TDataGridColumn{ L"Date", 80 }, TDataGridColumn{ L"Owner", 80 } });
	G.Columns = Columns;
	G.Rows = TStringList(std::array<std::wstring_view, 4>{ L"1", L"2", L"3", L"4" });
	std::vector<TGridMovedArgs> Moves;
	G.GetOnColumnMoved().BindRuntime(Root,
		[&](TComponent&, const TGridMovedArgs& M)
		{
			Moves.push_back(M);
		});
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	const auto Bounds = [&](int Col)
	{
		return G.CellRect({ Col, -1 });
	};
	const auto Send = [&](UINT Msg, int X, int Y = 6)
	{
		SendMessageW(W, Msg, Msg == WM_LBUTTONUP ? 0 : MK_LBUTTON, MAKELPARAM(X, Y));
	};
	const auto CheckLine = [&](int Boundary)
	{
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		const auto Width = MulDiv(2, GetDpiForWindow(W), 96);
		const auto Y = Bounds(0).bottom / 2;
		for (int I = 1; I <= 4; ++I)
		{
			const int Edge = Bounds(I - 1).right;
			for (int X = Edge - Width / 2; X < Edge - Width / 2 + Width; ++X)
				CHECK((Shot.Pixel(X, Y) == SystemColor(COLOR_HIGHLIGHT)) == (I == Boundary));
		}
	};
	const auto Before = Lease.App().GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		Lease.App().ProcessMessages();
		G.Sort(0);
		Send(WM_LBUTTONDOWN, 17);
		Send(WM_MOUSEMOVE, 18);
		CHECK(!ImageList_GetDragImage(nullptr, nullptr));
		auto& Images = Detail::DragImageCounts();
		Images = {};
		Send(WM_MOUSEMOVE, Bounds(2).left + 12);
		POINT First{}, Hot{};
		const auto Image = ImageList_GetDragImage(&First, &Hot);
		CHECK(Image && Hot.x == 17 && !Hot.y);
		int Width = 0, Height = 0;
		CHECK(ImageList_GetIconSize(Image, &Width, &Height) && Width == Bounds(0).right && Height == Bounds(0).bottom);
		TImageBitmap Ghost(Width, Height);
		PatBlt(Ghost.Dc, 0, 0, Width, Height, BLACKNESS);
		CHECK(ImageList_Draw(Image, 0, Ghost.Dc, 0, 0, ILD_TRANSPARENT));
		GdiFlush();
		const auto Face = Ghost.Pixel(Width - 7, Height / 2);
		TImageBitmap White(Width, Height);
		PatBlt(White.Dc, 0, 0, Width, Height, WHITENESS);
		CHECK(ImageList_Draw(Image, 0, White.Dc, 0, 0, ILD_TRANSPARENT));
		GdiFlush();
		const auto Light = White.Pixel(Width - 7, Height / 2);
		// The native drag copy must retain the heading's theme and let the background show through.
		CHECK(Face != 0 && (GetRValue(Face) < 80) == (Mode == TColorMode::Dark));
		const int Blend = GetRValue(Light) - GetRValue(Face);
		CHECK(Blend > 120 && Blend < 135);
		bool Ink = false;
		for (int Y = Height / 4; Y < 3 * Height / 4; ++Y)
			for (int X = 7; X < Width / 2; ++X)
				Ink |= Ghost.Pixel(X, Y) != Face;
		CHECK(Ink);
		CheckLine(2);
		Send(WM_MOUSEMOVE, Bounds(2).left + 18, 90);
		POINT Next{};
		CHECK(ImageList_GetDragImage(&Next, nullptr) && Next.y == First.y && Next.x == First.x + 6);
		CHECK(Images.Enters == 1 && Images.Moves == 1 && !Images.Leaves && !Images.Hides);
		Send(WM_MOUSEMOVE, Bounds(2).right - 12);
		CheckLine(3);
		CHECK(Images.Enters == 1 && Images.Moves == 2 && !Images.Leaves && Images.Hides == 1 && Images.Shows == 1);
		SendMessageW(W, WM_KEYDOWN, VK_ESCAPE, 1);
		CHECK(Images.Leaves == 1);
		CHECK(GetCapture() != W && !ImageList_GetDragImage(nullptr, nullptr));
		CheckLine(-1);
		Send(WM_LBUTTONDOWN, 17);
		Send(WM_MOUSEMOVE, Bounds(3).left + 15);
		ReleaseCapture();
		CHECK(!ImageList_GetDragImage(nullptr, nullptr));
		CheckLine(-1);
		CHECK(Moves.empty() && G.GetColumns() == Columns);
		G.ClearSort();
	}
	Lease.App().SetColorMode(Before);
	const auto Move = [&](int From, int Col, bool After, int Boundary, int To)
	{
		G.Columns = Columns;
		const auto R = Bounds(Col);
		const int X = After ? R.right - 12 : R.left + 12;
		const auto Count = Moves.size();
		Send(WM_LBUTTONDOWN, Bounds(From).left + 20);
		Send(WM_MOUSEMOVE, X);
		CheckLine(Boundary);
		Send(WM_LBUTTONUP, X);
		CHECK(!ImageList_GetDragImage(nullptr, nullptr));
		if (To == From)
			CHECK(Moves.size() == Count && G.GetColumns() == Columns && G.GetSortKeys().empty());
		else
		{
			CHECK(Moves.size() == Count + 1 && Moves.back().From == From && Moves.back().To == To);
			CHECK(G.GetColumns().Get(To).Caption == Columns.Get(From).Caption);
		}
	};
	Move(0, 1, false, -1, 0);
	Move(3, 2, true, -1, 3);
	Move(0, 2, false, 2, 1);
	Move(0, 2, true, 3, 2);
	Move(3, 1, false, 1, 1);
	Move(3, 1, true, 2, 2);
	G.Columns = Columns;
	Send(WM_LBUTTONDOWN, 17);
	Send(WM_MOUSEMOVE, Bounds(3).right + 30);
	CheckLine(4);
	Send(WM_LBUTTONUP, Bounds(3).right + 30);
	CHECK(Moves.back().To == 3 && G.GetColumns().Get(3).Caption == L"Name");
}

void VirtualGridFrozenHeadings()
{
	GestureEscape();
	GridHeadingDrag();
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Report";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Grid";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 140 });
	std::array Columns{ TDataGridColumn{ L"A", 80 }, TDataGridColumn{ L"B", 80 }, TDataGridColumn{ L"C", 80 }, TDataGridColumn{ L"D", 80 } };
	Columns[0].Frozen = Columns[1].Frozen = true;
	G.Columns = TDataGridColumns(Columns);
	G.Rows = TStringList(std::array<std::wstring_view, 4>{ L"1", L"2", L"3", L"4" });
	CHECK(!G.LockFrozenColumns);
	G.LockFrozenColumns = true;
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(CaptureForm(Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog()));
	CHECK(GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Grid").Get()->LockFrozenColumns);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	std::vector<TGridMovedArgs> Moves;
	G.GetOnColumnMoved().BindRuntime(Root,
		[&](TComponent&, const TGridMovedArgs& M)
		{
			Moves.push_back(M);
		});
	const auto Header = [&](int Col)
	{
		const auto R = G.CellRect({ Col, -1 });
		return MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	};
	const auto Drag = [&](int From, int To, bool Preview)
	{
		const auto Target = G.CellRect({ To, -1 });
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Header(From));
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, Header(To));
		CHECK((ImageList_GetDragImage(nullptr, nullptr) != nullptr) == (!G.LockFrozenColumns || From >= 2));
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		CHECK((Shot.Pixel(Target.right - 1, (Target.top + Target.bottom) / 2) == SystemColor(COLOR_HIGHLIGHT)) == Preview);
		SendMessageW(W, WM_LBUTTONUP, 0, Header(To));
	};
	Drag(0, 1, false);
	Drag(2, 0, false);
	Drag(1, 3, false);
	CHECK(Moves.empty() && G.GetColumns() == TDataGridColumns(Columns));
	Drag(2, 3, true);
	CHECK(Moves.size() == 1 && Moves.back().From == 2 && Moves.back().To == 3 && G.GetDisplayText({ 2, 0 }) == L"4");
	G.MoveColumn(0, 1);
	CHECK(Moves.size() == 1 && G.GetDisplayText({ 0, 0 }) == L"2");
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Header(0));
	SendMessageW(W, WM_LBUTTONUP, 0, Header(0));
	CHECK(G.GetSortKeys().size() == 1 && G.GetSortKeys().front().Column == 0);
	const auto R = G.CellRect({ 0, -1 });
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(R.right - 1, R.top + 5));
	SendMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(R.right + 15, R.top + 5));
	CHECK(G.GetColWidth(0) > 80);
	G.LockFrozenColumns = false;
	Drag(0, 1, true);
	CHECK(Moves.size() == 2 && Moves.back().From == 0 && Moves.back().To == 1 && G.GetDisplayText({ 0, 0 }) == L"1");
}

void VirtualGridHeadings()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Measurements";
	auto& G = Root.Create<TDataGrid>();
	G.Name = "Grid";
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 240, 145 });
	std::array Columns{ TDataGridColumn{ L"Description longer than heading", 82 }, TDataGridColumn{ L"Key longer than heading", 120 },
		TDataGridColumn{ L"Last", 120 } };
	const std::wstring Summary = L"Memory used by the process, including shared pages and private data. "
								 L"This value changes as the process allocates or releases memory.";
	Columns[0].Hint = Summary + L"|Full description of the measurement";
	G.Columns = TDataGridColumns(Columns);
	G.ShowHint = true;
	G.SetRows(TStringList(std::array<std::wstring_view, 6>{ L"Long text | with details", L"B", L"1", L"Short", L"A", L"2" }));
	CHECK(G.LabelTips && !G.HeaderTabStop);
	CHECK(G.HeaderHintWidth == 400 &&
		Throws<std::invalid_argument>(
			[&]
			{
				G.HeaderHintWidth = 0;
			}));
	G.HeaderHintWidth = 200;
	G.ClipboardCopy = TDataGridClipboardCopy::CellsWithHeadings;
	G.HeaderTabStop = true;
	G.LabelTips = false;
	G.AllowFiltering = true;
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	const auto& Copy = *GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Grid").Get();
	CHECK(Copy.ClipboardCopy == TDataGridClipboardCopy::CellsWithHeadings);
	CHECK(Copy.HeaderTabStop && Copy.HeaderHintWidth == 200 && !Copy.LabelTips && Copy.GetColumns() == G.GetColumns());
	auto& Next = Root.Create<TButton>();
	Next.Parent = &Root;
	Next.TabStop = true;
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	SetFocus(W);
	const auto Hover = [&](int Row)
	{
		auto R = G.CellRect({ 0, Row });
		const auto Hit = MAKELPARAM(R.left + 7, R.top + 4);
		SendMessageW(W, WM_MOUSEMOVE, 0, Hit);
		SendMessageW(W, WM_MOUSEHOVER, 0, Hit);
		G.RefreshSource();
		TOOLINFOW Tool{ sizeof(Tool) };
		if (const auto Tip = GridLabelTip(W, Tool))
		{
			wchar_t Text[160]{};
			GetWindowTextW(Tip, Text, 160);
			RECT TipRect{};
			GetWindowRect(Tip, &TipRect);
			MapWindowPoints(nullptr, W, reinterpret_cast<POINT*>(&TipRect), 2);
			CHECK(IntersectRect(&TipRect, &TipRect, &R));
			return std::wstring(Text);
		}
		return std::wstring{};
	};
	CHECK(Hover(0).empty());
	G.LabelTips = true;
	CHECK(Hover(0) == L"Long text | with details");
	TOOLINFOW CellTool{ sizeof(CellTool) };
	const auto CellTip = GridLabelTip(W, CellTool);
	SendMessageW(CellTip, WM_CLOSE, 0, 0);
	CHECK(IsWindow(CellTip) && GridLabelTip(W, CellTool) == CellTip);
	CHECK(Hover(1).empty());
	// Headings use application hints independently of the cell label tips.
	const auto First = G.CellRect({ 0, -1 });
	const auto Second = G.CellRect({ 1, -1 });
	const auto Area = G.GetHintAt({ First.left + 1, First.top + 1 });
	CHECK((Area && Area->MaxWidth == 200 && Area->Text == Columns[0].Hint &&
		Area->ClientBounds == TPixelBounds{ First.left, First.top, First.right - First.left, First.bottom - First.top } && !Area->ScreenPosition));
	CHECK(!G.GetHintAt({ Second.left + 1, Second.top + 1 }));
	auto& App = Lease.App();
	App.HintPause = 60000;
	App.HintShortPause = 60000;
	std::wstring Shown;
	App.GetOnShowHint().BindRuntime(Root,
		[&](TComponent&, std::wstring& Text, bool&)
		{
			Shown = Text;
		});
	const auto NoHint = MAKELPARAM(Second.left + 4, Second.top + 4);
	SendMessageW(W, WM_MOUSEMOVE, 0, NoHint);
	SendMessageW(W, WM_MOUSEHOVER, 0, NoHint);
	CHECK(App.Hint.empty() && Shown.empty());
	G.ShowHint = false;
	CHECK(Hover(-1).empty() && Shown.empty() && App.Hint.empty());
	G.ShowHint = true;
	G.LabelTips = false;
	const auto Description = MAKELPARAM(First.left + 4, First.top + 4);
	SendMessageW(W, WM_MOUSEMOVE, 0, Description);
	CHECK(App.Hint == L"Full description of the measurement" && Shown.empty());
	SendMessageW(W, WM_MOUSEHOVER, 0, Description);
	CHECK(Shown == Summary);
	TOOLINFOW Tool{ sizeof(Tool) };
	const auto Tip = GridLabelTip(W, Tool);
	CHECK(Tip && SendMessageW(Tip, TTM_GETMAXTIPWIDTH, 0, 0) == MulDiv(200, GetDpiForWindow(Tip), 96));
	const auto SizeAt = [&](TDpi Dpi)
	{
		Detail::SetHintWrapWidth(Tip, Area->MaxWidth, Dpi);
		Tool.lpszText = Shown.data();
		SendMessageW(Tip, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&Tool));
		RECT R{};
		CHECK(GetWindowRect(Tip, &R));
		return TPixelSize{ R.right - R.left, R.bottom - R.top };
	};
	const auto Narrow = SizeAt(TDpi(96));
	const auto Wide = SizeAt(TDpi(144));
	CHECK(Narrow.Width < Wide.Width && Narrow.Height > Wide.Height);
	CHECK(SendMessageW(Tip, TTM_GETMAXTIPWIDTH, 0, 0) == 300);
	SendMessageW(Tip, WM_CLOSE, 0, 0);
	CHECK(IsWindow(Tip));
	SendMessageW(W, WM_MOUSEMOVE, 0, NoHint);
	SendMessageW(W, WM_MOUSEMOVE, 0, Description);
	SendMessageW(W, WM_MOUSEHOVER, 0, Description);
	CHECK(GridLabelTip(W, Tool) == Tip && !App.GetLastException());

	SendMessageW(W, WM_MOUSEMOVE, 0, NoHint);
	CHECK(App.Hint.empty());
	G.LabelTips = true;
	SendMessageW(W, WM_MOUSELEAVE, 0, 0);

	std::vector<int> Clicks, Context;
	bool Handled = true;
	G.GetOnColumnClick().BindRuntime(Root,
		[&](TComponent&, int C, bool& Stop)
		{
			Clicks.push_back(C);
			Stop = Handled;
		});
	G.GetOnColumnRightClick().BindRuntime(Root,
		[&](TComponent&, int C, TPixelPoint Screen)
		{
			Context.push_back(C);
			auto R = G.CellRect({ C, -1 });
			MapWindowPoints(W, nullptr, reinterpret_cast<POINT*>(&R), 2);
			CHECK(Screen.X >= R.left && Screen.X < R.right && Screen.Y >= R.top && Screen.Y <= R.bottom);
		});
	std::vector<int> Widths;
	G.GetOnColumnResized().BindRuntime(Root,
		[&](TComponent&, int C, int Width)
		{
			CHECK(C == 0 && G.GetColWidth(C) == Width);
			Widths.push_back(Width);
		});
	G.SetColWidth(0, 86);
	const auto Start = G.CellRect({ 0, -1 });
	auto Hit = MAKELPARAM(Start.left + 10, Start.top + 4);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Hit);
	SendMessageW(W, WM_LBUTTONUP, 0, Hit);
	CHECK(Clicks == std::vector<int>{ 0 } && G.GetSortKeys().empty());
	POINT Pos{ Start.left + 12, Start.top + 6 };
	ClientToScreen(W, &Pos);
	SendMessageW(W, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(W), MAKELPARAM(Pos.x, Pos.y));
	CHECK(Context == std::vector<int>{ 0 });
	const auto Move = MAKELPARAM(Start.right + 19, Start.top + 5);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Start.right - 1, Start.top + 5));
	SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, Move);
	CHECK(Widths.empty());
	SendMessageW(W, WM_LBUTTONUP, 0, Move);
	CHECK(Widths == std::vector<int>{ 86 + MulDiv(20, 96, GetDpiForWindow(W)) });

	const auto Key = [&](WPARAM Code)
	{
		SendMessageW(W, WM_KEYDOWN, Code, 1);
	};
	const auto WantsTab = [&]()
	{
		return (SendMessageW(W, WM_GETDLGCODE, VK_TAB, 0) & DLGC_WANTTAB) != 0;
	};
	CHECK(WantsTab());
	CHECK(PostMessageW(W, WM_KEYDOWN, VK_TAB, 1));
	Lease.App().ProcessMessages();
	CHECK(!WantsTab());
	auto Raw = NativeAccessibleRaw(G);
	auto Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
	SAFEARRAY* Headers = nullptr;
	CHECK(Table && Table->GetColumnHeaders(&Headers) == S_OK && Headers);
	LONG Index = 0;
	Microsoft::WRL::ComPtr<IUnknown> Part;
	CHECK(SafeArrayGetElement(Headers, &Index, Part.GetAddressOf()) == S_OK && Part);
	SafeArrayDestroy(Headers);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Header;
	CHECK(Part.As(&Header) == S_OK);
	VARIANT Help{};
	CHECK(Header->GetPropertyValue(UIA_HelpTextPropertyId, &Help) == S_OK && Help.vt == VT_BSTR &&
		std::wstring_view(Help.bstrVal) == L"Full description of the measurement");
	VariantClear(&Help);
	VARIANT Focus{};
	CHECK(Header->GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &Focus) == S_OK && Focus.boolVal == VARIANT_TRUE);
	VariantClear(&Focus);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Header.Get(), UIA_InvokePatternId);
	CHECK(Invoke && Invoke->Invoke() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Clicks.size() == 2 && G.GetSortKeys().empty());
	Key(VK_RIGHT);
	Key(VK_RIGHT);
	CHECK(G.LeftCol > 0);
	Key(VK_LEFT);
	SendMessageW(W, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(W), -1);
	CHECK(Context == std::vector<int>({ 0, 1 }));
	Key(VK_SPACE);
	CHECK(Clicks == std::vector<int>({ 0, 0, 1 }) && G.GetSortKeys().empty());
	Handled = false;
	Key(VK_RETURN);
	CHECK(Clicks.size() == 4 && G.GetSortIndicator(1) == TListSortIndicator::Ascending);
	{
		TScopedKeyboardState Keyboard;
		auto Keys = ReadKeyboardTable();
		Keys[VK_MENU] = Keys[VK_LMENU] = 0x80;
		Keyboard.Set(Keys);
		SendMessageW(W, WM_SYSKEYDOWN, VK_DOWN, 1LL << 29);
		CHECK(G.GetOpenFilterColumn() == 1);
		G.CloseFilter();
	}
	{
		TScopedKeyboardState Keyboard;
		auto Keys = ReadKeyboardTable();
		Keys[VK_SHIFT] = 0x80;
		Keyboard.Set(Keys);
		CHECK(WantsTab());
		CHECK(PostMessageW(W, WM_KEYDOWN, VK_TAB, 1));
		Lease.App().ProcessMessages();
		CHECK(!WantsTab());
	}
	CHECK(WantsTab() && G.GetCurrentCell().Col == 0 && G.LeftCol == 0);
	const auto Tab = [&]()
	{
		CHECK(PostMessageW(GetFocus(), WM_KEYDOWN, VK_TAB, 1));
		Lease.App().ProcessMessages();
	};
	Tab();
	CHECK(GetFocus() == W && !WantsTab());
	Tab();
	CHECK(GetFocus() == Next.GetHandle());
	{
		TScopedKeyboardState Keyboard;
		auto Keys = ReadKeyboardTable();
		Keys[VK_SHIFT] = 0x80;
		Keyboard.Set(Keys);
		Tab();
		CHECK(GetFocus() == W && WantsTab());
		Tab();
		CHECK(GetFocus() == W && !WantsTab());
	}
	G.HeaderTabStop = false;
	const auto Divider = [&]()
	{
		const auto R = G.CellRect({ 0, -1 });
		const auto Edge = MAKELPARAM(R.right - 1, R.top + 5);
		SendMessageW(W, WM_LBUTTONDBLCLK, MK_LBUTTON, Edge);
		SendMessageW(W, WM_LBUTTONUP, 0, Edge);
	};
	Divider();
	CHECK(Widths.size() == 2 && Widths.back() > Widths.front() && Hover(0).empty());
	Shown.clear();
	SendMessageW(W, WM_MOUSEMOVE, 0, Description);
	SendMessageW(W, WM_MOUSEHOVER, 0, Description);
	CHECK(Shown == Summary);
	App.GetOnShowHint().Clear();
	Divider();
	CHECK(Widths.size() == 2);
	CHECK(!WantsTab() && !Lease.App().GetLastException());
}

void VirtualGridRowAutomation()
{
	struct TSource final : TDataGridSource
	{
		mutable int Reads = 0;

		int GetRowCount() const override
		{
			return 1000000;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return I + 100;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			++Reads;
			V.Text = (Field ? L"Name " : L"Code ") + std::to_wstring(Row);
		}
	};

	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Box = Root.Create<TScrollBox>();
	Box.Parent = &Root;
	Box.Align = TAlign::Client;
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Box;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 320, 142 });
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Number", 220 }, TDataGridColumn{ L"Title", 250 } });
	G.SmoothScroll = TDataGridScrollMode::Horizontal;
	G.SearchColumn = 1;
	G.RowSelect = true;
	G.MultiSelect = true;
	auto Source = std::make_shared<TSource>();
	G.SetSource(Source);
	int Activations = 0;
	G.GetOnRowActivate().BindRuntime(Root,
		[&](TComponent&, const TDataGridEditCell& A)
		{
			CHECK(A.Cell.Row == 999998 && A.RowId == 1000098);
			++Activations;
		});
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	SetFocus(G.GetHandle());
	auto Raw = NativeAccessibleRaw(G);
	auto Items = NativeAccessiblePattern<IItemContainerProvider>(*Raw.Get(), UIA_ItemContainerPatternId);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	CHECK(Items && Selection);
	using Microsoft::WRL::ComPtr;
	using TElement = ComPtr<IRawElementProviderSimple>;
	const auto Go = [](const TElement& From, NavigateDirection Direction)
	{
		ComPtr<IRawElementProviderFragment> F, Target;
		CHECK(From.As(&F) == S_OK && F->Navigate(Direction, &Target) == S_OK && Target);
		TElement Child;
		CHECK(Target.As(&Child) == S_OK);
		return Child;
	};
	const auto Text = [](const TElement& From, PROPERTYID Property = UIA_NamePropertyId)
	{
		VARIANT V{};
		CHECK(From->GetPropertyValue(Property, &V) == S_OK && V.vt == VT_BSTR);
		std::wstring Result(V.bstrVal);
		VariantClear(&V);
		return Result;
	};
	const auto Header = Go(Raw, NavigateDirection_FirstChild);
	CHECK(!Text(Header).empty() && Text(Go(Header, NavigateDirection_FirstChild)) == L"Number");
	auto First = Go(Header, NavigateDirection_NextSibling);
	CHECK(Text(First) == L"Name 0");
	auto Cell = Go(First, NavigateDirection_FirstChild);
	CHECK(Text(Cell) == L"Number" && Text(Cell, UIA_ValueValuePropertyId) == L"Code 0");
	CHECK(Text(Go(Cell, NavigateDirection_Parent)) == L"Name 0");
	CHECK(NativeAccessiblePattern<IGridItemProvider>(*Cell.Get(), UIA_GridItemPatternId));
	CHECK(NativeAccessiblePattern<ITableItemProvider>(*Cell.Get(), UIA_TableItemPatternId));
	VARIANT Query{};
	Query.vt = VT_BSTR;
	Query.bstrVal = SysAllocString(L"999998");
	TElement Row, Following;
	CHECK(Items->FindItemByProperty(nullptr, UIA_AutomationIdPropertyId, Query, &Row) == S_OK && Row);
	VariantClear(&Query);
	CHECK(Text(Row) == L"Name 999998");
	CHECK(Items->FindItemByProperty(Row.Get(), 0, Query, &Following) == S_OK && Following && Text(Following) == L"Name 999999");
	auto Virtual = NativeAccessiblePattern<IVirtualizedItemProvider>(*Row.Get(), UIA_VirtualizedItemPatternId);
	auto Scroll = NativeAccessiblePattern<IScrollItemProvider>(*Row.Get(), UIA_ScrollItemPatternId);
	auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*Row.Get(), UIA_SelectionItemPatternId);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Row.Get(), UIA_InvokePatternId);
	CHECK(Virtual && Scroll && Select && Invoke && G.TopRow == 0);
	SendMessageW(G.GetHandle(), WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, 31), 0);
	CHECK(Virtual->Realize() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(G.TopRow > 999980 && G.GetFocusedRow() == 0);
	CHECK(Select->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(G.GetSelectedRows() == std::vector<int>{ 999998 } && GetScrollPos(G.GetHandle(), SB_HORZ) == 31);
	G.SetFocusedRow(999999);
	G.TopRow = 0;
	CHECK(Text(Go(Raw, NavigateDirection_LastChild)) == L"Name 999999");
	CHECK(Text(Go(Following, NavigateDirection_PreviousSibling)) == L"Name 999998");
	SAFEARRAY* Selected = nullptr;
	CHECK(Selection->GetSelection(&Selected) == S_OK && Selected && Selected->rgsabound[0].cElements == 1);
	LONG Index = 0;
	TElement SelectedRow;
	CHECK(SafeArrayGetElement(Selected, &Index, SelectedRow.GetAddressOf()) == S_OK && SelectedRow.Get() == Row.Get());
	SafeArrayDestroy(Selected);
	Source->Reads = 0;
	G.RefreshSource();
	CHECK(Source->Reads == 0 && Text(Row) == L"Name 999998");
	ComPtr<IRawElementProviderFragment> Focus;
	CHECK(Row.As(&Focus) == S_OK);
	for (int I = 0; I < 2; ++I)
	{
		CHECK(Focus->SetFocus() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(G.GetFocusedRow() == 999998 && G.TopRow == 0 && GetScrollPos(G.GetHandle(), SB_HORZ) == 31);
	}
	CHECK(Scroll->ScrollIntoView() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(G.TopRow > 999980);
	CHECK(Invoke->Invoke() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Activations == 1 && G.GetFocusedRow() == 999998);
	G.SetRowMap(std::array{ 0, 1 });
	VARIANT Gone{};
	CHECK(Row->GetPropertyValue(UIA_NamePropertyId, &Gone) == UIA_E_ELEMENTNOTAVAILABLE);
}

void VirtualGridKeyboard()
{
	using Mode = TDataGridClipboardCopy;
	TTestClipboardScope Native;
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	TApplication App(Root.GetContext());
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 320, 175 });
	G.RowSelect = true;
	G.DefaultRowHeight = 24;
	std::array Columns{ TDataGridColumn{ L"Name", 200 }, TDataGridColumn{ L"Status", 200 }, TDataGridColumn{ L"City", 190 } };
	G.Columns = TDataGridColumns(Columns);
	std::vector<std::wstring_view> Rows(90, L"Item");
	Rows[0] = L"Alpha";
	Rows[1] = L"Ready";
	Rows[2] = L"Paris";
	Rows[6] = L"Charlie";
	G.Rows = TStringList(Rows);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	SetFocus(W);
	TScopedKeyboardState Keys;
	const auto Key = [&](UINT Code, bool Control = true, bool Shift = false)
	{
		TKeyboardTable State{};
		if (Control)
			State[VK_CONTROL] = 0x80;
		if (Shift)
			State[VK_SHIFT] = 0x80;
		Keys.Set(State);
		SendMessageW(W, WM_KEYDOWN, Code, 1);
		SendMessageW(W, WM_KEYUP, Code, 0xC0000001);
	};
	int Changes = 0;
	G.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	const std::vector<int> Original{ 1, 9 };
	G.SetSelectedRows(Original);
	G.SetFocusedRow(1);
	Key(VK_DOWN);
	CHECK(G.GetFocusedRow() == 2);
	Key(VK_UP);
	CHECK(G.GetFocusedRow() == 1);
	Key(VK_NEXT);
	CHECK(G.GetFocusedRow() > 1 && G.TopRow == 0);
	Key(VK_PRIOR);
	CHECK(G.GetFocusedRow() == 0);
	Key(VK_END);
	CHECK(G.GetFocusedRow() == 29);
	Key(VK_HOME);
	CHECK(G.GetFocusedRow() == 0 && G.GetSelectedRows() == Original && !Changes);
	Key(VK_SPACE);
	CHECK(G.GetSelectedRows() == std::vector<int>({ 0, 1, 9 }) && Changes == 1);
	Key(VK_SPACE);
	CHECK(G.GetSelectedRows() == Original && Changes == 2);
	Key(VK_DOWN);
	Key(VK_DOWN, true, true);
	CHECK(G.GetSelectedRows() == std::vector<int>({ 0, 1, 2, 9 }) && Changes == 3);
	Key('A');
	Key('A');
	CHECK(G.GetSelectedRows().size() == 30 && Changes == 4 && G.GetFocusedRow() == 2);
	Key(VK_END, false);
	CHECK(G.GetFocusedRow() == 29 && G.GetSelectedRows() == std::vector<int>{ 29 });
	Key(VK_HOME, false);
	CHECK(G.GetFocusedRow() == 0 && G.GetSelectedRows() == std::vector<int>{ 0 });
	G.SetSelectedRows(std::array{ 2, 0 });
	CHECK(G.ClipboardCopy == Mode::Cells);
	Key('C');
	CHECK(App.Clipboard.GetText() == L"Alpha\tReady\tParis\r\nCharlie\tItem\tItem");
	G.ClipboardCopy = Mode::CellsWithHeadings;
	Key(VK_INSERT);
	const auto Copy = App.Clipboard.GetText();
	CHECK(Copy == L"Name\tStatus\tCity\r\nAlpha\tReady\tParis\r\nCharlie\tItem\tItem");
	G.ClipboardCopy = Mode::None;
	G.MultiSelect = false;
	Key('A');
	Key('C');
	CHECK(G.GetSelectedRows().size() == 1 && App.Clipboard.GetText() == Copy);
	std::vector<int> Resized;
	G.GetOnColumnResized().BindRuntime(Root,
		[&](TComponent&, int Col, int Width)
		{
			CHECK(G.GetColWidth(Col) == Width && Width < 190);
			Resized.push_back(Col);
		});
	Key(VK_ADD);
	Key(VK_ADD);
	CHECK(Resized == std::vector<int>({ 0, 1, 2 }));
	G.SetFocusedRow(2);
	int Requests = 0;
	G.GetOnContextPopup().BindRuntime(Root,
		[&](TComponent&, const TContextPopupArgs& Args, bool& Handled)
		{
			CHECK(Args.Keyboard);
			++Requests;
			Handled = true;
		});
	Key(VK_APPS, false);
	CHECK(Requests == 1);
	Key(VK_F10, false, true);
	CHECK(Requests == 2);
	const auto Anchor = Detail::TCommandTestAccess::ContextAnchor(G);
	POINT Expected{ 0, G.CellRect({ 0, 2 }).bottom };
	ClientToScreen(W, &Expected);
	CHECK(Anchor.x == Expected.x && Anchor.y == Expected.y);
	G.MultiSelect = true;
	G.RowSelect = false;
	G.SelectCell({ 0, 0 });
	G.SelectCell({ 2, 0 }, false, true);
	G.ClipboardCopy = Mode::Cells;
	Key('C');
	CHECK(App.Clipboard.GetText() == L"Alpha\t\tParis");
	const int Before = Changes;
	Key(VK_DOWN);
	CHECK((G.GetCurrentCell() == TGridCoord{ 2, 1 } && Changes == Before && !G.IsSelected({ 2, 1 })));
	Key(VK_SPACE);
	CHECK(G.IsSelected({ 2, 1 }) && Changes == Before + 1);
	Key('A');
	CHECK(G.IsSelected({ 1, 18 }) && G.IsSelected({ 2, 29 }) && Changes == Before + 2);
}

void VirtualGridRowReveal()
{
	using Mode = TDataGridScrollMode;
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& G = Root.Create<TDataGrid>();
	G.Parent = &Root;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 320, 190 });
	G.SmoothScroll = Mode::Horizontal;
	G.DefaultRowHeight = 24;
	G.RowSelect = true;
	std::array Columns{ TDataGridColumn{ L"Name", 200 }, TDataGridColumn{ L"Description", 230 }, TDataGridColumn{ L"Status", 170 } };
	Columns[0].Editor = TDataGridEditor::ReadOnly;
	G.Columns = TDataGridColumns(Columns);
	std::vector<std::wstring_view> Rows(300, L"Item");
	Rows[3 * 70] = L"Target";
	G.Rows = TStringList(Rows);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	SetFocus(W);
	const auto X = [&]
	{
		return GetScrollPos(W, SB_HORZ);
	};
	const auto Key = [&](WPARAM K)
	{
		SendMessageW(W, WM_KEYDOWN, K, 1);
	};
	const auto Track = [&](int Pos)
	{
		SendMessageW(W, WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, Pos), 0);
	};
	std::vector<Mode> Events;
	CHECK(TDataGrid::StaticClass().FindEvent("OnScroll")->GetSignature() == TEvent<Mode>::Signature());
	G.GetOnScroll().BindRuntime(Root,
		[&](TComponent&, Mode M)
		{
			Events.push_back(M);
		});
	Track(37);
	Track(37);
	SendMessageW(W, WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, 37), 0);
	CHECK(X() == 37 && Events == std::vector{ Mode::Horizontal });
	Events.clear();
	G.SetSelectedRows(std::array{ 1, 3 });
	G.SetFocusedRow(1);
	RECT Client{};
	GetClientRect(W, &Client);
	const auto First = G.CellRect({ 0, 0 });
	const int Height = First.bottom - First.top;
	const int Full = (Client.bottom - First.top) / Height;
	G.EnsureRowVisible(Full);
	CHECK(G.TopRow == 1 && G.GetFocusedRow() == 1 && G.GetSelectedRows() == std::vector<int>({ 1, 3 }));
	G.SetFocusedRow(Full + 1);
	CHECK(G.TopRow == 2 && X() == 37 && Events.empty());
	G.TopRow = 30;
	G.RefreshSource();
	G.SetFocusedRow(G.GetFocusedRow());
	CHECK(G.GetFocusedRow() == Full + 1 && G.TopRow == 30 && X() == 37 && Events.empty());
	G.TopRow = 0;
	G.EnsureRowVisible(G.GetFocusedRow());
	CHECK(G.TopRow == 2 && X() == 37 && Events.empty());
	Key(VK_DOWN);
	CHECK(G.TopRow == 3 && X() == 37 && Events == std::vector{ Mode::Vertical });
	for (auto K : { VK_NEXT, VK_PRIOR, VK_END, VK_HOME })
	{
		const auto Top = G.TopRow;
		Events.clear();
		Key(K);
		CHECK(X() == 37 && Events == std::vector<Mode>(Top != G.TopRow, Mode::Vertical));
	}
	Events.clear();
	SendMessageW(W, WM_CHAR, L't', 1);
	CHECK(G.GetFocusedRow() == 70 && X() == 37 && Events == std::vector{ Mode::Vertical });
	Events.clear();
	Key(VK_RIGHT);
	CHECK(X() > 37 && Events == std::vector{ Mode::Horizontal });
	Events.clear();
	SendMessageW(W, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
	CHECK(Events == std::vector{ Mode::Vertical });
	Events.clear();
	G.SmoothScroll = Mode::Both;
	G.TopRow = 0;
	const int Before = X();
	SendMessageW(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 7), 0);
	CHECK(Events == std::vector{ Mode::Vertical } && G.CellRect({ 1, 0 }).top == First.top - 7);
	Events.clear();
	G.EnsureRowVisible(0);
	CHECK(G.CellRect({ 1, 0 }).top == First.top && X() == Before);
	G.EnsureRowVisible(Full);
	CHECK(G.CellRect({ 1, Full }).bottom == Client.bottom && X() == Before && Events.empty());
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			G.EnsureRowVisible(G.GetRowCount());
		}));
	G.RowSelect = false;
	G.SelectCell({ 0, 0 });
	CHECK(X() == 0 && G.TopRow == 0 && Events.empty());
	G.TopRow = 30;
	Track(42);
	Events.clear();
	Key(VK_DOWN);
	CHECK(X() == 0 && G.TopRow == 1 && Events == std::vector{ Mode::Both });
	G.SmoothScroll = Mode::None;
	Events.clear();
	SendMessageW(W, WM_VSCROLL, SB_LINEDOWN, 0);
	SendMessageW(W, WM_MOUSEHWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
	CHECK(Events == std::vector<Mode>({ Mode::Vertical, Mode::Horizontal }));
}

void VirtualGridReportInput()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& G = Form.Create<TDataGrid>();
	G.Parent = &Form;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 180 });
	G.RowSelect = true;
	G.MultiSelect = true;
	G.Columns = TDataGridColumns(std::array{ TDataGridColumn{ L"Item", 156 } });
	G.SetRows(TStringList(std::array<std::wstring_view, 3>{ L"First", L"Middle", L"Last" }));
	G.BackgroundColor = TRgbColor{ 19, 53, 78 };
	G.TextColor = TRgbColor{ 253, 97, 21 };
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	const auto Previous = Lease.App().GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		const auto R = G.CellRect({ 0, 1 });
		CHECK(GetPixel(Shot.Dc, Client.right - 2, Client.bottom - 2) == RGB(19, 53, 78));
		CHECK(GetPixel(Shot.Dc, R.right - 4, R.top + 4) == RGB(19, 53, 78));
		bool Text = false;
		for (int Y = R.top; Y < R.bottom; ++Y)
			for (int X = R.left; X < R.right; ++X)
			{
				const auto Pixel = GetPixel(Shot.Dc, X, Y);
				Text |= GetRValue(Pixel) > 200 && GetBValue(Pixel) < 70;
			}
		CHECK(Text);
	}
	Lease.App().SetColorMode(Previous);
	int Down = 0, Up = 0, Typed = 0, Mouse = 0;
	G.GetOnKeyDown().BindRuntime(Form,
		[&](TComponent&, TKeyEventArgs& A)
		{
			Down = A.Key;
		});
	G.GetOnKeyUp().BindRuntime(Form,
		[&](TComponent&, TKeyEventArgs& A)
		{
			Up = A.Key;
		});
	G.GetOnKeyPress().BindRuntime(Form,
		[&](TComponent&, TKeyPressArgs& A)
		{
			Typed = A.Character;
			A.Character = 0;
		});
	G.GetOnMouseDown().BindRuntime(Form,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			CHECK(A.Button == TMouseButton::Right);
			++Mouse;
		});
	G.SetSelectedRows(std::array{ 0, 1 });
	G.SetFocusedRow(0);
	const auto RightClick = [&](int Row)
	{
		const auto R = G.CellRect({ 0, Row });
		const auto Point = MAKELPARAM(R.left + 10, R.top + 4);
		SendMessageW(W, WM_RBUTTONDOWN, MK_RBUTTON, Point);
		CHECK(GetFocus() == W && G.GetFocusedRow() == Row);
		SendMessageW(W, WM_RBUTTONUP, 0, Point);
	};
	RightClick(1);
	CHECK(G.GetSelectedRows() == std::vector<int>({ 0, 1 }));
	RightClick(2);
	CHECK(G.GetSelectedRows() == std::vector<int>{ 2 } && Mouse == 2);
	SendMessageW(W, WM_KEYDOWN, VK_DELETE, 1);
	SendMessageW(W, WM_KEYUP, VK_DELETE, 1);
	SendMessageW(W, WM_CHAR, L'm', 1);
	CHECK(Down == VK_DELETE && Up == VK_DELETE && Typed == L'm');
	SendMessageW(Form.GetHandle(), WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS | UISF_HIDEACCEL), 0);
	const auto State = SendMessageW(W, WM_QUERYUISTATE, 0, 0);
	CHECK(State & UISF_HIDEFOCUS);
	ValidateRect(W, nullptr);
	SendMessageW(W, WM_KEYDOWN, VK_DOWN, 1);
	CHECK(SendMessageW(W, WM_QUERYUISTATE, 0, 0) == (State & ~UISF_HIDEFOCUS));
	CHECK(GetUpdateRect(W, nullptr, FALSE));
	CHECK(!Lease.App().GetLastException());
}

void VirtualGridReportRows()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Details";
	auto& G = Form.Create<TDataGrid>();
	G.Name = "Grid";
	G.Parent = &Form;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 180 });
	G.RowSelect = true;
	G.MultiSelect = true;
	std::array<TDataGridColumn, 2> Cols{ TDataGridColumn{ L"Name", 146 }, TDataGridColumn{ L"Details", 140 } };
	Cols[0].ImageField = 7;
	Cols[0].Editor = TDataGridEditor::ReadOnly;
	auto& Icons = Form.Create<TImageList>();
	Icons.Name = "Images";
	std::array<std::byte, 16 * 16 * 3> Pixels{};
	Pixels.fill(std::byte{ 0x71 });
	Icons.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Pixels, {} }));
	G.Images = TComponentRef<TImageList>(Icons);
	G.Columns = TDataGridColumns(Cols);
	G.SearchColumn = 0;
	G.SetRows(TStringList(std::array<std::wstring_view, 12>{
		L"Alpha", L"Delta", L"0", L"Alpine", L"Echo", L"0", L"Amber", L"Foxtrot", L"-1", L"Beta", L"Golf", L"0" }));
	auto Doc = CaptureForm(Form).GetDocument();
	auto Loaded = LoadForm(Form.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	const auto& Copy = *GetFormComponent<TDataGrid>(Loaded.GetRoot(), "Grid").Get();
	CHECK(Copy.SearchColumn == 0 && Copy.GetColumns().Get(0).ImageField == 7 && Copy.GetRows() == G.GetRows());
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	SetFocus(W);
	int Changed = 0;
	G.GetOnSelectionChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Changed;
		});
	std::vector<int> Activated;
	G.GetOnRowActivate().BindRuntime(Form,
		[&](TComponent&, const TDataGridEditCell& A)
		{
			CHECK(A.RowId == G.GetRowId(A.Cell.Row) && G.GetFocusedRow() == A.Cell.Row);
			Activated.push_back(A.SourceRow);
		});
	G.SetSelectedRows(std::array{ 3, 0, 1 });
	G.SetFocusedRow(2);
	CHECK(G.GetSelectedRows() == std::vector<int>({ 0, 1, 3 }) && G.GetSelection().size() == 2);
	const auto Ids = G.GetSelectedRowIds();
	CHECK(Ids.size() == 3 && Ids[0] == G.GetRowId(0) && Ids[2] == G.GetRowId(3));
	G.SetFocusedRow(-1);
	G.RefreshSource();
	SendMessageW(W, WM_KEYDOWN, 'A', 1);
	CHECK(G.GetFocusedRow() == -1 && G.GetSelectedRowIds() == Ids);
	G.SetSelectedRows({});
	G.SetFocusedRow(3);
	CHECK(G.GetSelectedRows().empty() && G.GetFocusedRow() == 3 && !Changed);
	G.MultiSelect = false;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			G.SetSelectedRows(std::array{ 0, 1 });
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			G.SetFocusedRow(4);
		}));
	CHECK(!Changed);
	auto R = G.CellRect({ 0, 0 });
	RECT Client{};
	GetClientRect(W, &Client);
	TImageBitmap Shot(Client.right, Client.bottom);
	SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	const int X = R.left + MulDiv(12, GetDpiForWindow(W), 96);
	const int Y = (R.top + R.bottom) / 2;
	CHECK(GetPixel(Shot.Dc, X, Y) == RGB(0x71, 0x71, 0x71));
	CHECK((G.CellAt({ X, Y }) == TGridCoord{ 0, 0 }) && G.GetDisplayText({ 0, 0 }) == L"Alpha");
	const auto Type = [&](wchar_t C)
	{
		SendMessageW(W, WM_CHAR, C, 1);
	};
	Type(L'a');
	CHECK(G.GetFocusedRow() == 0 && G.IsSelected({ 0, 0 }) && GetFocus() == W);
	SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	CHECK(GetPixel(Shot.Dc, X, Y) == RGB(0x71, 0x71, 0x71));
	Type(L'A');
	CHECK(G.GetFocusedRow() == 1);
	Type(L'm');
	CHECK(G.GetFocusedRow() == 2 && Changed == 3 && !G.GetEditor());
	SendMessageW(W, WM_KEYDOWN, VK_RETURN, 1);
	SendMessageW(W, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(X, Y));
	SendMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(X, Y));
	CHECK(Activated == std::vector<int>({ 2, 0 }));
	G.SearchColumn = 1;
	Type(L'g');
	CHECK(G.GetFocusedRow() == 3 && G.GetCurrentCell().Col == 0);
	G.SelectCell({ 1, 0 });
	SendMessageW(W, WM_KEYDOWN, VK_RETURN, 1);
	CHECK(G.GetEditor() && Activated.size() == 2);
	G.CancelEdit();
	Type(L'z');
	CHECK(G.GetEditor() && Activated.size() == 2);
	G.CancelEdit();
	CHECK(!Lease.App().GetLastException());
}

void VirtualGridNativeImages()
{
	TOwnedLease Lease;
	using TImages = std::unique_ptr<std::remove_pointer_t<HIMAGELIST>, decltype(&ImageList_Destroy)>;
	TImages Icons(ImageList_Create(16, 16, ILC_COLOR32, 600, 4), ImageList_Destroy);
	TImages Large(ImageList_Create(120, 40, ILC_COLOR32, 1, 1), ImageList_Destroy);
	const auto Add = [&](int First, int Count)
	{
		std::vector<DWORD> Pixels(16 * 16 * Count);
		for (int Y = 0; Y < 16; ++Y)
			for (int I = 0; I < Count; ++I)
				std::fill_n(&Pixels[(Y * Count + I) * 16], 16, 0xFFBD4020u + First + I);
		const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> Bitmap(
			CreateBitmap(16 * Count, 16, 1, 32, Pixels.data()), DeleteObject);
		CHECK(ImageList_Add(Icons.get(), Bitmap.get(), nullptr) == First);
	};
	Add(0, 600);
	auto Form = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
	auto& G = Form->Create<TDataGrid>();
	G.Parent = Form.get();
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 185 });
	G.RowSelect = true;
	std::array<TDataGridColumn, 2> Cols{ TDataGridColumn{ L"Name", 176 }, TDataGridColumn{ L"Icon", 95 } };
	Cols[0].ImageField = 1;
	Cols[0].WordWrap = true;
	Cols[1].Kind = TDataGridColumnKind::Integer;
	Cols[1].Presentation = TDataGridPresentation::Image;
	G.Columns = TDataGridColumns(Cols);
	std::vector<std::wstring_view> Rows(48, L"0");
	Rows[4] = L"An icon can take up most of the available space in a cell.";
	Rows[17] = L"256";
	Rows[19] = L"599";
	Rows[21] = L"600";
	Rows[23] = L"1999";
	G.Rows = TStringList(Rows);
	G.GetOnCellState().BindRuntime(*Form,
		[](TComponent&, TDataGridCellState& State)
		{
			if (State.SourceRow == 1)
				State.Enabled = false;
		});
	auto& Assets = Form->Create<TImageList>();
	std::array<DWORD, 16 * 16> Pixels{};
	Pixels.fill(0xFFBD4020u);
	Assets.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, std::as_bytes(std::span(Pixels)), {} }));
	G.Images = TComponentRef<TImageList>(Assets);
	RealizeHost(*Form, TDesktopPolicy::VisibleNoActivate);
	const auto W = G.GetHandle();
	SetFocus(W);
	G.SetSelectedRows(std::array{ 0 });
	RECT Client{};
	GetClientRect(W, &Client);
	TImageBitmap Shot(Client.right, Client.bottom);
	const auto Paint = [&]
	{
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	};
	const auto Read = [&](int Row)
	{
		const auto Icon = G.CellRect({ 1, Row });
		const auto Text = G.CellRect({ 0, Row });
		const auto Y = (Text.top + Text.bottom) / 2;
		return std::pair{ GetPixel(Shot.Dc, Text.left + MulDiv(6, GetDpiForWindow(W), 96) + 6, Y),
			GetPixel(Shot.Dc, (Icon.left + Icon.right) / 2, Y) };
	};
	const auto Original = Lease.App().GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		Paint();
		const auto Selected = Read(0), Disabled = Read(1);
		CHECK(Selected.first == RGB(0xBD, 0x40, 0x20) && Selected.second == Selected.first);
		G.NativeImages = Icons.get();
		CHECK(G.NativeImages == Icons.get() && G.GetImages().Get() == &Assets);
		Paint();
		CHECK(Read(0) == Selected && Read(1) == Disabled);
		RedrawWindow(Form->GetHandle(), nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
		CHECK(!GetUpdateRect(W, nullptr, FALSE));
		G.NativeImages = Icons.get();
		CHECK(!GetUpdateRect(W, nullptr, FALSE));
		G.NativeImages = nullptr;
		Paint();
		CHECK(!G.NativeImages && Read(0) == Selected && Read(1) == Disabled);
	}
	Lease.App().SetColorMode(Original);
	G.NativeImages = Icons.get();
	const auto Wrapped = G.GetRowHeight(2);
	G.NativeImages = Large.get();
	const auto Tall = G.CellRect({ 0, 0 });
	CHECK(Tall.bottom - Tall.top == 40 && G.GetRowHeight(2) > Wrapped);
	G.NativeImages = Icons.get();
	CHECK(G.GetRowHeight(2) == Wrapped);
	G.TopRow = 8;
	const auto Check = [&](int Row, int Index)
	{
		const auto Color = RGB(0xBD, (0x4020 + Index) >> 8, (0x4020 + Index) & 255);
		CHECK((Read(Row) == std::pair{ Color, Color }));
	};
	Paint();
	Check(8, 256);
	Check(9, 599);
	G.NativeImages = nullptr;
	Paint();
	CHECK(Read(8).second != RGB(0xBD, 0x41, 0x20));
	G.NativeImages = Icons.get();
	G.SetRowMap(std::array{ 9, 8, 10, 0, 1, 2, 3, 4, 5, 6, 7, 11 });
	G.TopRow = 0;
	Paint();
	Check(0, 599);
	Check(1, 256);
	CHECK(Read(2).second != RGB(0xBD, 0x42, 0x78));
	Add(600, 1);
	G.UpdateCellValues(std::array{ TGridCoord{ 0, 2 }, TGridCoord{ 1, 2 } });
	Paint();
	Check(2, 600);

	G.NativeImages = nullptr;
	const auto Base = Assets.GetImages().GetAsset(0);
	for (int I = 1; I < 1999; ++I)
		Assets.AddAsset(Base);
	Pixels.fill(0xFFBD4020u + 1999);
	Assets.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, std::as_bytes(std::span(Pixels)), {} }));
	CHECK(Assets.GetCount() == 2000);
	G.SetRowMap(std::array{ 11 });
	Paint();
	Check(0, 1999);
	G.NativeImages = Icons.get();
	Form.reset();
	CHECK(ImageList_GetImageCount(Icons.get()) == 601 && ImageList_GetImageCount(Large.get()) == 0);
	CHECK(!Lease.App().GetLastException());
}

void VirtualGridGraphics()
{
	using P = TDataGridPresentation;

	struct TSource final
		: TDataGridSource
		, TDataGridWriter
	{
		std::array<int, 8> Values{ 0, 42, 3, 0, RGB(207, 34, 120), 0, 0, 70 };
		int Writes = 0;

		int GetRowCount() const override
		{
			return 2;
		}

		std::uint64_t GetRowId(int I) const override
		{
			return 100 + I;
		}

		void GetValue(int Row, int Field, TDataGridValue& V) const override
		{
			if (Field == 5 || Field == 6)
				V.Text = Field == 5 ? L"Play" : L"Website";
			else
				V.Integer = Row ? 0 : Values.at(Field);
		}

		TDataGridWriter* GetWriter() noexcept override
		{
			return this;
		}

		bool CanEdit(int Row, int) const override
		{
			return Row == 0;
		}

		bool SetValue(int Row, int Field, const TDataGridValue& V) override
		{
			CHECK(Row == 0);
			++Writes;
			Values.at(Field) = static_cast<int>(V.GetInteger());
			return true;
		}
	};

	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "Form1";
	auto& G = F.Create<TDataGrid>();
	G.Name = "Grid";
	G.Parent = &F;
	G.SetGeometry(TChildGeometry{ { 0, 0 }, 784, 154 });
	auto& Images = F.Create<TImageList>();
	Images.Name = "Icons";
	std::array<std::byte, 16 * 16 * 3> Pixels{};
	Pixels.fill(std::byte{ 0x71 });
	Images.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Pixels, {} }));
	G.Images = TComponentRef<TImageList>(Images);
	const std::array Faces{ P::CheckBox, P::Progress, P::Rating, P::Image, P::Color, P::Button, P::Hyperlink, P::Slider };
	std::vector<TDataGridColumn> Columns;
	for (auto Face : Faces)
	{
		auto& C = Columns.emplace_back(std::wstring(DataGridPresentationNames[static_cast<int>(Face)]), 96);
		C.Presentation = Face;
		if (Face != P::Button && Face != P::Hyperlink)
			C.Kind = TDataGridColumnKind::Integer;
	}
	G.Columns = TDataGridColumns(Columns);
	const auto Doc = CaptureForm(F).GetDocument();
	auto Copy = LoadForm(F.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Copy).GetDocument() == Doc);
	auto Source = std::make_shared<TSource>();
	G.SetSource(Source);
	int Clicks = 0, Field = -1, Ended = 0;
	bool Allow = true;
	G.GetOnCellClick().BindRuntime(F,
		[&](TComponent&, const TDataGridEditCell& A)
		{
			++Clicks;
			Field = A.Field;
			CHECK(A.RowId == 100 && A.SourceRow == 0 && A.Cell.Col == Field);
		});
	G.GetOnValidateEdit().BindRuntime(F,
		[&](TComponent&, TDataGridValidateEdit& A)
		{
			A.Accept = Allow;
		});
	G.GetOnEndEdit().BindRuntime(F,
		[&](TComponent&, const TDataGridEndEdit& A)
		{
			CHECK(!A.Cancelled && A.Changed);
			++Ended;
		});
	auto& Bar = F.Create<TProgressBar>();
	Bar.Parent = &F;
	Bar.SetGeometry(TChildGeometry{ { 0, 160 }, 96, 20 });
	Bar.SetPosition(Source->Values[1]);
	RealizeHost(F, TDesktopPolicy::VisibleNoActivate);
	auto& App = Lease.App();
	const auto W = G.GetHandle();
	SetFocus(W);
	const auto Center = [&](int Col)
	{
		auto R = G.CellRect({ Col, 0 });
		return MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	};
	const auto Click = [&](int Col)
	{
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Center(Col));
		SendMessageW(W, WM_LBUTTONUP, 0, Center(Col));
	};
	const auto Key = [&](UINT Code)
	{
		SendMessageW(W, WM_KEYDOWN, Code, 1);
		SendMessageW(W, WM_KEYUP, Code, 1);
	};
	Source->Values[0] = 1;
	G.SelectCell({ 2, 0 });
	const auto Old = App.GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		App.SetColorMode(Mode);
		App.ProcessMessages();
		SendMessageW(W, WM_MOUSELEAVE, 0, 0);
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		const auto Pixel = [&](int C)
		{
			const auto Point = Center(C);
			return GetPixel(Shot.Dc, LOWORD(Point), HIWORD(Point));
		};
		CHECK(Pixel(3) == RGB(0x71, 0x71, 0x71) && Pixel(4) == RGB(207, 34, 120));
		if (Mode == TColorMode::Dark)
		{
			RECT Bounds{};
			CHECK(GetClientRect(Bar.GetHandle(), &Bounds));
			TImageBitmap Native(Bounds.right, Bounds.bottom);
			SendMessageW(Bar.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Native.Dc), PRF_CLIENT | PRF_ERASEBKGND);
			const auto Cell = G.CellRect({ 1, 0 });
			for (const int Quarter : { 1, 3 })
			{
				const auto Expected = GetPixel(Native.Dc, Quarter * Bounds.right / 4, Bounds.bottom / 2);
				CHECK(Expected == SystemColor(Quarter == 1 ? COLOR_HIGHLIGHT : COLOR_WINDOW));
				CHECK(GetPixel(Shot.Dc, Cell.left + Quarter * (Cell.right - Cell.left) / 4, (Cell.top + Cell.bottom) / 2) == Expected);
			}
		}
		const auto Dpi = GetDpiForWindow(W);
		const auto Theme = OpenThemeDataForDpi(nullptr, Mode == TColorMode::Dark ? L"DarkMode_Explorer::Button" : L"Button", Dpi);
		if (Theme)
		{
			TImageBitmap Expected(Client.right, Client.bottom);
			for (const int I : { 0, 5 })
			{
				const auto Part = I == 0 ? BP_CHECKBOX : BP_PUSHBUTTON;
				const int State = I == 0 ? int(CBS_CHECKEDNORMAL) : int(PBS_NORMAL);
				const auto Cell = G.CellRect({ I, 0 });
				auto R = Cell;
				SetDCBrushColor(Expected.Dc, GetPixel(Shot.Dc, R.left + 2, R.top + 2));
				FillRect(Expected.Dc, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				if (I == 0)
				{
					SIZE Size{};
					CHECK(SUCCEEDED(GetThemePartSize(Theme, Expected.Dc, Part, State, nullptr, TS_DRAW, &Size)));
					R.left += (R.right - R.left - Size.cx) / 2;
					R.top += (R.bottom - R.top - Size.cy) / 2;
					R.right = R.left + Size.cx;
					R.bottom = R.top + Size.cy;
				}
				else
					InflateRect(&R, -MulDiv(6, Dpi, 96), -1);
				CHECK(SUCCEEDED(DrawThemeBackground(Theme, Expected.Dc, Part, State, &R, nullptr)));
				// Compare the entire box and the button's leading edge away from its caption.
				bool Equal = true;
				for (LONG Y = R.top; Y < R.bottom; ++Y)
					for (LONG X = R.left; X < (I == 0 ? R.right : R.left + 5); ++X)
						Equal &= GetPixel(Shot.Dc, X, Y) == GetPixel(Expected.Dc, X, Y);
				CHECK(Equal);
			}
			CloseThemeData(Theme);
		}
		for (int I : { 0, 1, 2, 5, 6, 7 })
		{
			const auto R = G.CellRect({ I, 0 });
			const auto Background = GetPixel(Shot.Dc, R.left + 2, R.top + 2);
			bool Ink = false;
			for (int Y = R.top + 2; Y < R.bottom - 2 && !Ink; ++Y)
				for (int X = R.left + 6; X < R.right - 6; ++X)
					if (GetPixel(Shot.Dc, X, Y) != Background)
					{
						Ink = true;
						break;
					}
			CHECK(Ink);
		}
	}
	App.SetColorMode(Old);
	Source->Values[0] = 0;
	Click(0);
	CHECK(Source->Values[0] == 1 && Source->Writes == 1 && !G.GetEditor());
	Key(VK_SPACE);
	CHECK(Source->Values[0] == 0 && Source->Writes == 2);
	Allow = false;
	Click(0);
	CHECK(Source->Writes == 2 && !G.GetEditor());
	Allow = true;
	G.SelectCell({ 2, 0 });
	Key(VK_RIGHT);
	CHECK(Source->Values[2] == 4);
	Click(2);
	CHECK(Source->Values[2] == 3);
	Click(7);
	CHECK(Source->Values[7] == 50);
	Key(VK_LEFT);
	CHECK(Source->Values[7] == 49);
	const auto Slider = G.CellRect({ 7, 0 });
	const auto Edge = MAKELPARAM(Slider.right - 2, (Slider.top + Slider.bottom) / 2);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Center(7));
	for (auto Point : { Edge, Center(7), Edge })
	{
		SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, Point);
		CHECK(GetCapture() == W && Source->Values[7] == 49);
	}
	SendMessageW(W, WM_LBUTTONUP, 0, Edge);
	CHECK(GetCapture() != W && Source->Values[7] == 100);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Center(7));
	SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, Center(5));
	Key(VK_ESCAPE);
	SendMessageW(W, WM_LBUTTONUP, 0, Center(5));
	CHECK(Source->Values[7] == 100 && !Clicks);
	Click(5);
	CHECK(Clicks == 1 && Field == 5);
	const auto R = G.CellRect({ 6, 0 });
	const auto Link = [&](int X)
	{
		const auto Point = MAKELPARAM(X, (R.top + R.bottom) / 2);
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Point);
		SendMessageW(W, WM_LBUTTONUP, 0, Point);
	};
	Link(R.right - 8);
	CHECK(Clicks == 1);
	Link(R.left + MulDiv(9, GetDpiForWindow(W), 96));
	CHECK(Clicks == 2 && Field == 6);
	Key(VK_SPACE);
	CHECK(Clicks == 3 && Field == 6);
	G.SelectCell({ 0, 1 });
	Key(VK_SPACE);
	CHECK(!G.GetEditor() && !G.CanEdit({ 0, 1 }) && !G.CanEdit({ 1, 0 }));
	auto Raw = NativeAccessibleRaw(G);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	const auto Cell = [&](int Col)
	{
		Microsoft::WRL::ComPtr<IRawElementProviderSimple> Part;
		CHECK(Grid && Grid->GetItem(0, Col, &Part) == S_OK && Part);
		return Part;
	};
	auto Check = NativeAccessiblePattern<IToggleProvider>(*Cell(0).Get(), UIA_TogglePatternId);
	CHECK(Check && Check->Toggle() == S_OK);
	App.ProcessMessages();
	ToggleState State{};
	CHECK(Check->get_ToggleState(&State) == S_OK && State == ToggleState_On && Source->Values[0] == 1);
	auto Progress = NativeAccessiblePattern<IRangeValueProvider>(*Cell(1).Get(), UIA_RangeValuePatternId);
	BOOL ReadOnly = FALSE;
	double N = 0;
	CHECK(Progress && Progress->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly && Progress->get_Value(&N) == S_OK && N == 42);
	for (int I : { 2, 7 })
	{
		auto Range = NativeAccessiblePattern<IRangeValueProvider>(*Cell(I).Get(), UIA_RangeValuePatternId);
		CHECK(Range && Range->get_Maximum(&N) == S_OK && N == (I == 2 ? 5 : 100));
		CHECK(Range->SetValue(2) == S_OK);
		App.ProcessMessages();
		CHECK(Source->Values[I] == 2 && !G.GetEditor());
	}
	for (int I : { 5, 6 })
	{
		auto Action = NativeAccessiblePattern<IInvokeProvider>(*Cell(I).Get(), UIA_InvokePatternId);
		CHECK(Action && Action->Invoke() == S_OK);
		App.ProcessMessages();
		CHECK(Field == I);
	}
	for (int I : { 3, 4 })
	{
		auto Value = NativeAccessiblePattern<IValueProvider>(*Cell(I).Get(), UIA_ValuePatternId);
		BSTR Text = nullptr;
		CHECK(Value && Value->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly);
		CHECK(Value->get_Value(&Text) == S_OK && Text && std::wstring_view(Text) == (I == 4 ? L"#CF2278" : L"0"));
		SysFreeString(Text);
	}
	F.Extract(Images).reset();
	CHECK(!G.GetImages());
	CHECK(Clicks == 5 && Ended == 10 && Source->Writes == 10 && !App.GetLastException());
}
