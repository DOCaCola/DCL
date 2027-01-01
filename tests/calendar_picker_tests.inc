int CalendarHoverDamage()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& View = Form.Create<TCalendarView>();
	View.Parent = &Form;
	View.Date = TCivilDate(2024, 2, 29);
	View.SetGeometry(TChildGeometry{ { 0, 0 }, 280, 260 });
	auto& Picker = Form.Create<TCalendarPicker>();
	Picker.Parent = &Form;
	Picker.SetGeometry(TChildGeometry{ { 300, 0 }, 160, 28 });
	Picker.Date = View.Date;
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	const auto Window = View.GetHandle();
	const auto Move = [&](int X, int Y)
	{
		ValidateRect(Window, nullptr);
		NativeSendMessage(Window, WM_MOUSEMOVE, 0, MAKELPARAM(X, Y));
	};
	const auto A = View.GetCellBounds(2, 2), B = View.GetCellBounds(2, 5);
	RECT Damage{}, Both{};
	UnionRect(&Both, &A, &B);
	Move(A.left + 2, A.top + 2);
	CHECK(GetUpdateRect(Window, &Damage, FALSE) && EqualRect(&Damage, &A));
	Move(A.left + 4, A.top + 5);
	CHECK(!GetUpdateRect(Window, &Damage, FALSE));
	Move(B.left + 2, B.top + 2);
	CHECK(GetUpdateRect(Window, &Damage, FALSE) && EqualRect(&Damage, &Both));
	const auto Region = CreateRectRgn(0, 0, 0, 0);
	CHECK(GetUpdateRgn(Window, Region, FALSE) == COMPLEXREGION);
	CHECK(PtInRegion(Region, A.left, A.top) && PtInRegion(Region, B.left, B.top) && !PtInRegion(Region, A.right, A.top));
	DeleteObject(Region);
	ValidateRect(Window, nullptr);
	NativeSendMessage(Window, WM_MOUSELEAVE, 0, 0);
	CHECK(GetUpdateRect(Window, &Damage, FALSE) && EqualRect(&Damage, &B));

	RECT Client{};
	GetClientRect(Window, &Client);
	const auto H = MulDiv(36, GetDpiForWindow(Window), 96);
	const RECT Next{ Client.right - H, 0, Client.right, H };
	Move(Client.right - 5, 3);
	CHECK(GetUpdateRect(Window, &Damage, FALSE) && EqualRect(&Damage, &Next));
	Move(Client.right - 4, 4);
	CHECK(!GetUpdateRect(Window, &Damage, FALSE));
	Move(Client.right - H - 4, 4);
	CHECK(GetUpdateRect(Window, &Damage, FALSE) && Damage.left == Client.right - 2 * H && Damage.right == Client.right && Damage.bottom == H);
	Move(5, H + 2);
	CHECK(GetUpdateRect(Window, &Damage, FALSE) && Damage.right == Next.left);
	Move(15, H + 2);
	CHECK(!GetUpdateRect(Window, &Damage, FALSE));
	Move(A.left + 2, A.top + 2);
	View.Navigate(1);
	Move(A.left + 2, A.top + 2);
	CHECK(!GetUpdateRect(Window, &Damage, FALSE));
	View.SetGeometry(TChildGeometry{ { 0, 0 }, 175, 260 });
	ValidateRect(Window, nullptr);
	NativeSendMessage(Window, WM_MOUSELEAVE, 0, 0);
	const auto NewBounds = View.GetCellBounds(2, 3);
	CHECK(GetUpdateRect(Window, &Damage, FALSE) && EqualRect(&Damage, &NewBounds));
	Picker.DropDown();
	const auto Panel = GetWindow(Picker.GetPopupHandle(), GW_CHILD);
	CHECK(Panel && IsWindowVisible(Panel));
	const auto MovePopup = [&](int Offset)
	{
		ValidateRect(Panel, nullptr);
		POINT Point{ A.left + Offset, A.top + 2 };
		MapWindowPoints(Panel, Picker.GetHandle(), &Point, 1);
		NativeSendMessage(Picker.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(Point.x, Point.y));
	};
	MovePopup(2);
	CHECK(GetUpdateRect(Panel, &Damage, FALSE) && EqualRect(&Damage, &A));
	MovePopup(4);
	CHECK(!GetUpdateRect(Panel, &Damage, FALSE));
	Picker.CloseUp(false);
	return 0;
}

int CalendarWeekdays()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& View = Form.Create<TCalendarView>();
	View.Parent = &Form;
	const TCivilDate December(2023, 12, 31), January(2024, 1, 1);
	View.Date = January;
	auto& Picker = Form.Create<TCalendarPicker>();
	Picker.Parent = &Form;
	Picker.Date = January;
	Picker.SetGeometry(TChildGeometry{ { 300, 0 }, 160, 28 });
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	auto Raw = NativeAccessibleRaw(View);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	const auto FirstCell = [&](TCivilDate Expected, const wchar_t* Name)
	{
		CHECK(View.GetCellDate(0, 0) == Expected);
		SYSTEMTIME Day{};
		Day.wYear = static_cast<WORD>(Expected.GetYear());
		Day.wMonth = static_cast<WORD>(Expected.GetMonth());
		Day.wDay = static_cast<WORD>(Expected.GetDay());
		wchar_t Caption[80]{};
		CHECK(GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &Day, L"ddd", Caption, 80, nullptr) > 0);
		CHECK(View.GetWeekdayCaption(0) == Caption);
		Microsoft::WRL::ComPtr<IRawElementProviderSimple> Cell;
		CHECK(Grid && Grid->GetItem(0, 0, &Cell) == S_OK && Cell);
		VARIANT Value{};
		CHECK(Cell->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK && Value.vt == VT_BSTR && std::wstring_view(Value.bstrVal) == Name);
		VariantClear(&Value);
		return Cell;
	};
	CHECK(View.FirstDayOfWeek == TCalendarWeekStart::Sunday && Picker.FirstDayOfWeek == TCalendarWeekStart::Sunday);
	auto Sunday = FirstCell(December, L"2023-12-31");
	int Changes = 0, Views = 0;
	View.GetOnChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Changes;
		});
	View.GetOnChangeView().BindRuntime(Form,
		[&](TComponent& Sender, TCalendarDisplayMode Previous, TCalendarDisplayMode Current)
		{
			CHECK(&Sender == &View && Previous != Current && View.DisplayMode == Current);
			++Views;
		});
	View.FirstDayOfWeek = TCalendarWeekStart::Monday;
	VARIANT Name{};
	CHECK(Sunday->GetPropertyValue(UIA_NamePropertyId, &Name) == UIA_E_ELEMENTNOTAVAILABLE);
	FirstCell(January, L"2024-01-01");
	View.DisplayMode = TCalendarDisplayMode::Year;
	View.DisplayMode = TCalendarDisplayMode::Year;
	View.ActivateCell(0, 0);
	CHECK(Views == 2 && !Changes);
	const auto Click = [&](HWND Source, HWND Target, POINT P)
	{
		MapWindowPoints(Source, Target, &P, 1);
		NativeSendMessage(Target, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.x, P.y));
		NativeSendMessage(Target, WM_LBUTTONUP, 0, MAKELPARAM(P.x, P.y));
	};
	const auto Cell = View.GetCellBounds(0, 1);
	Click(View.GetHandle(), View.GetHandle(), { Cell.left + 4, Cell.top + 4 });
	CHECK(View.Date == TCivilDate(2024, 1, 2) && Changes == 1);
	for (int Step = 0; Step < 2; ++Step)
		NativeSendMessage(View.GetHandle(), WM_KEYDOWN, VK_LEFT, 1);
	CHECK(View.GetDisplayDate() == December && View.Date == TCivilDate(2024, 1, 2));
	NativeSendMessage(View.GetHandle(), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(View.Date == December && Changes == 2 && Views == 2);
	int Accepted = 0, PopupViews = 0;
	Picker.GetOnChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Accepted;
		});
	Picker.GetOnChangeView().BindRuntime(Form,
		[&](TComponent& Sender, TCalendarDisplayMode Previous, TCalendarDisplayMode Current)
		{
			CHECK(&Sender == &Picker && Previous != Current && Picker.GetDroppedDown());
			++PopupViews;
		});
	Click(Picker.GetHandle(), Picker.GetHandle(), { 5, 5 });
	CHECK(Picker.GetDroppedDown() && GetCapture() == Picker.GetHandle());
	const auto Panel = GetWindow(Picker.GetPopupHandle(), GW_CHILD);
	RECT Area{};
	GetClientRect(Panel, &Area);
	Click(Panel, Picker.GetHandle(), { Area.right / 2, 6 });
	CHECK(PopupViews == 1 && Picker.GetDroppedDown() && GetCapture() == Picker.GetHandle());
	NativeSendMessage(Picker.GetHandle(), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(PopupViews == 2 && Picker.GetDroppedDown());
	NativeSendMessage(Picker.GetHandle(), WM_KEYDOWN, VK_LEFT, 1);
	Picker.FirstDayOfWeek = TCalendarWeekStart::Monday;
	CHECK(!Accepted && Picker.Date == January && Picker.GetDroppedDown());
	NativeSendMessage(Picker.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(!Accepted && Picker.Date == January && !Picker.GetDroppedDown());
	Picker.DropDown();
	Click(GetWindow(Picker.GetPopupHandle(), GW_CHILD), Picker.GetHandle(), { Cell.left + 4, Cell.top + 4 });
	CHECK(Accepted == 1 && Picker.Date == TCivilDate(2024, 1, 2) && !Picker.GetDroppedDown());
	Picker.DropDown();
	Picker.FirstDayOfWeek = TCalendarWeekStart::Sunday;
	const auto First = View.GetCellBounds(0, 0);
	Click(GetWindow(Picker.GetPopupHandle(), GW_CHILD), Picker.GetHandle(), { First.left + 4, First.top + 4 });
	CHECK(Accepted == 2 && Picker.Date == December && !Picker.GetDroppedDown());
	return 0;
}

void CalendarViewAndPickers()
{
	OnPrivateDesktop(CalendarHoverDamage);
	OnPrivateDesktop(CalendarWeekdays);
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Pickup";
	auto& View = Form.Create<TCalendarView>();
	View.Name = "Calendar";
	View.Parent = &Form;
	View.Date = TCivilDate(2024, 2, 29);
	auto& Date = Form.Create<TDatePicker>();
	Date.Name = "Day";
	Date.Parent = &Form;
	Date.DateFormat = L"dd/MM/yyyy";
	Date.Date = View.Date;
	Date.MinYear = 2020;
	Date.MaxYear = 2030;
	auto& Time = Form.Create<TTimePicker>();
	Time.Name = "Time";
	Time.Parent = &Form;
	Time.TimeFormat = L"hh:nn";
	Time.MinuteIncrement = 5;
	Time.Time = TCivilDateTime({ 2000, 1, 1 }, 10, 55);
	auto& Calendar = Form.Create<TCalendarPicker>();
	Calendar.Name = "CalendarDay";
	Calendar.Parent = &Form;
	Calendar.Date = View.Date;
	Form.Realize();
	View.SelectionMode = TCalendarSelectionMode::Multiple;
	auto Raw = NativeAccessibleRaw(View);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	int Rows = 0, Columns = 0;
	CHECK(Grid && Grid->get_RowCount(&Rows) == S_OK && Grid->get_ColumnCount(&Columns) == S_OK);
	CHECK(Rows == 6 && Columns == 7);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Item;
	CHECK(Grid->GetItem(4, 3, &Item) == S_OK && Item);
	VARIANT Name{};
	CHECK(Item->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"2024-02-28");
	VariantClear(&Name);
	auto Selection = NativeAccessiblePattern<ISelectionItemProvider>(*Item.Get(), UIA_SelectionItemPatternId);
	CHECK(Selection && Selection->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(View.GetSelectedDates().size() == 2);
	View.DisplayMode = TCalendarDisplayMode::Decade;
	View.ActivateCell(1, 1);
	CHECK(View.DisplayMode == TCalendarDisplayMode::Year);
	View.ActivateCell(0, 1);
	CHECK(View.DisplayMode == TCalendarDisplayMode::Month && View.GetDisplayDate().GetMonth() == 2);
	const auto WheelMonth = [&](int Delta)
	{
		NativeSendMessage(View.GetHandle(), WM_MOUSEWHEEL, MAKEWPARAM(0, Delta), 0);
	};
	WheelMonth(60);
	WheelMonth(-60);
	CHECK(View.GetDisplayDate().GetMonth() == 2);
	for (int I = 0; I < 4; ++I)
		WheelMonth(30);
	CHECK(View.GetDisplayDate().GetMonth() == 1);
	WheelMonth(-120);
	CHECK(View.GetDisplayDate().GetMonth() == 2);
	int Changes = 0, Closed = 0;
	Time.GetOnChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Changes;
		});
	Time.GetOnCloseUp().BindRuntime(Form,
		[&](TComponent&)
		{
			++Closed;
		});
	Time.DropDown();
	CHECK(Time.GetDroppedDown() && !IsWindowVisible(Time.GetPopupHandle()));
	NativeSendMessage(Time.GetHandle(), WM_KEYDOWN, VK_RIGHT, 1);
	NativeSendMessage(Time.GetHandle(), WM_KEYDOWN, VK_DOWN, 1);
	NativeSendMessage(Time.GetHandle(), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(!Time.GetDroppedDown() && Changes == 1 && Closed == 1 && Time.Time.GetMinute() == 0);
	const auto WheelColumn = [&](int Column, int Delta)
	{
		const auto Panel = GetWindow(Time.GetPopupHandle(), GW_CHILD);
		RECT R{};
		CHECK(GetClientRect(Panel, &R));
		POINT Point{ R.right * (2 * Column + 1) / 4, R.bottom / 3 };
		ClientToScreen(Panel, &Point);
		NativeSendMessage(Panel, WM_MOUSEWHEEL, MAKEWPARAM(0, Delta), MAKELPARAM(Point.x, Point.y));
	};
	Time.DropDown();
	WheelColumn(0, 60);
	for (int I = 0; I < 4; ++I)
		WheelColumn(1, 30);
	CHECK(Time.Time.GetMinute() == 0 && Changes == 1);
	Time.CloseUp(true);
	CHECK(Time.Time.GetMinute() == 55 && Time.Time.GetHour() == 10 && Changes == 2);
	Time.DropDown();
	WheelColumn(0, 60);
	Time.CloseUp(true);
	CHECK(Time.Time.GetHour() == 10 && Changes == 2);
	Date.DropDown();
	NativeSendMessage(Date.GetHandle(), WM_KEYDOWN, VK_UP, 1);
	NativeSendMessage(Date.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(Date.Date == TCivilDate(2024, 2, 29));
	Calendar.DropDown();
	NativeSendMessage(Calendar.GetHandle(), WM_KEYDOWN, VK_RIGHT, 1);
	NativeSendMessage(Calendar.GetHandle(), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(Calendar.Date == TCivilDate(2024, 3, 1) && !Calendar.GetDroppedDown());
	Time.GetOnChange().Clear();
	Time.GetOnCloseUp().Clear();
	View.FirstDayOfWeek = TCalendarWeekStart::Monday;
	Calendar.FirstDayOfWeek = TCalendarWeekStart::Saturday;
	auto Document = CaptureForm(Form).GetDocument();
	auto Copy = LoadForm(Lease.Ui(), WriteForm(Document, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Copy).GetDocument() == Document);
}
