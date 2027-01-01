namespace
{
	using TCalendarLease = TNativeFixtureLease<struct TCalendarTestTag>;

	SYSTEMTIME CalendarTestDate(TCivilDate D)
	{
		SYSTEMTIME S{};
		S.wYear = static_cast<WORD>(D.GetYear());
		S.wMonth = static_cast<WORD>(D.GetMonth());
		S.wDay = static_cast<WORD>(D.GetDay());
		return S;
	}

	void CalendarNotice(TMonthCalendar& C, UINT Code, TCivilDate Start, TCivilDate End)
	{
		NMSELCHANGE N{};
		N.nmhdr = { C.GetHandle(), C.GetControlId(), Code };
		N.stSelStart = CalendarTestDate(Start);
		N.stSelEnd = CalendarTestDate(End);
		NativeSendMessage(C.GetParent()->GetHandle(), WM_NOTIFY, N.nmhdr.idFrom, reinterpret_cast<LPARAM>(&N));
	}

	void CalendarDocument()
	{
		std::string Text(PickerSource);
		Text.replace(Text.find("TDateTimePicker"), 15, "TMonthCalendar");
		const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
		const auto Doc = [&](std::string Fields)
		{
			auto S = Text;
			S.replace(S.find("\"properties\":{}"), 15, "\"properties\":{" + Fields + "}");
			return ReadForm(S, Catalog);
		};
		const auto Initial = Doc("");
		const auto Written = WriteForm(Initial, Catalog);
		CHECK(Written.find("\"EndDate\"") == Written.npos && Written.find("\"Date\"") == Written.npos &&
			WriteForm(Doc(R"("Date":"auto","EndDate":"start")"), Catalog) == Written);
		const auto Group = Doc(R"("EndDate":"2028-03-01","MultiSelect":true,"Date":"2028-02-29","MaxSelectRange":2,"FirstDayOfWeek":"Sunday")");
		CHECK(ReadForm(WriteForm(Group, Catalog), Catalog) == Group);
		for (const auto Fields : { R"("Date":"2028-02-29","EndDate":"2028-02-29")", R"("MultiSelect":true,"EndDate":"2028-02-29")",
				 R"("MultiSelect":true,"Date":"2028-02-29","EndDate":"2028-03-02","MaxSelectRange":2)",
				 R"("Date":"2020-01-01","MinDate":"2032-01-01")", R"("MaxDate":"2000-01-01","MinDate":"2000-02-02")", R"("FirstDayOfWeek":1)",
				 R"("FirstDayOfWeek":"monday")", R"("MaxSelectRange":3011790)" })
			CHECK(Throws<TFormError>(
				[&]
				{
					(void)Doc(Fields);
				}));
		TFormFragment Fragment;
		auto CalendarNode = Group.GetData().Nodes.back();
		CalendarNode.Parent = TDocumentReference{};
		Fragment.OwnershipRoots = { CalendarNode.Id };
		Fragment.SelectionRoots = { CalendarNode.Id };
		Fragment.VisualRoots = { CalendarNode.Id };
		Fragment.Nodes.push_back(CalendarNode);
		auto Bytes = WriteFragment(Fragment, Catalog);
		CHECK(WriteFragment(ReadFragment(Bytes, Catalog), Catalog) == Bytes);
		const auto Position = Bytes.find("2028-03-01");
		CHECK(Position != Bytes.npos);
		Bytes.replace(Position, 10, "2028-03-02");
		CHECK(Throws<TFormError>(
			[&]
			{
				(void)ReadFragment(Bytes, Catalog);
			}));
		TCalendarLease F;
		auto Loaded = LoadForm(F.Ui(), Group);
		auto& C = *Loaded.GetReference<TMonthCalendar>("00000000000000000000000000000002").Get();
		CHECK(C.GetDate() == TCivilDate(2028, 2, 29) && C.GetEndDate() == TCivilDate(2028, 3, 1) && CaptureForm(Loaded).GetDocument() == Group);
		RealizeHost(Loaded.GetRoot(), TDesktopPolicy::Hidden);
		CalendarNotice(C, MCN_SELCHANGE, { 2030, 12, 31 }, { 2031, 1, 1 });
		C.SetMinDate({ 2029, 1, 1 });
		CHECK(std::get<TCivilDate>(C.GetConfiguredDate()) == TCivilDate(2029, 1, 1) &&
			std::get<TCivilDate>(C.GetConfiguredEndDate()) == TCivilDate(2029, 1, 1));
		CHECK(C.GetDate() == TCivilDate(2030, 12, 31) && C.GetEndDate() == TCivilDate(2031, 1, 1));
	}

	void MonthCalendarNative()
	{
		CalendarDocument();
		TCalendarLease F;
		auto& Root = *F.Host();
		auto& C = Root.Create<TMonthCalendar>();
		C.Parent = &Root;
		CHECK(std::holds_alternative<TCivilAutomatic>(C.GetConfiguredDate()) && std::holds_alternative<TCivilSameAsStart>(C.GetConfiguredEndDate()));
		C.SetMinDate({ 9998, 12, 30 });
		CHECK(C.GetDate() == TCivilDate(9998, 12, 30));
		C.SetMinDate({ 1753, 1, 1 });
		C.SetMultiSelect(true);
		C.SetMaxSelectRange(3011789);
		C.SetSelectionRange(TCivilDate{ 1753, 1, 1 }, TCivilDate{ 9998, 12, 31 });
		RealizeHost(Root, TDesktopPolicy::Hidden);
		CHECK(!IsWindowVisible(C.GetHandle()));
		SYSTEMTIME Values[2]{};
		CHECK(NativeSendMessage(C.GetHandle(), MCM_GETSELRANGE, 0, reinterpret_cast<LPARAM>(Values)) && Values[1].wYear == 9998);
		C.SetMaxSelectRange(3);
		CHECK(C.GetEndDate() == TCivilDate(1753, 1, 3));
		const TCivilDate Start{ 2028, 2, 28 }, End{ 2028, 3, 1 };
		C.SetSelectionRange(Start, End);
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				C.SetSelectionRange(Start, TCivilDate{ 2028, 3, 2 });
			}));
		C.SetFirstDayOfWeek(TCalendarWeekStart::Sunday);
		CHECK(LOWORD(NativeSendMessage(C.GetHandle(), MCM_GETFIRSTDAYOFWEEK, 0, 0)) == 6);
		C.SetFirstDayOfWeek(TCalendarWeekStart::LocaleDefault);
		CHECK(!HIWORD(NativeSendMessage(C.GetHandle(), MCM_GETFIRSTDAYOFWEEK, 0, 0)) && C.GetEndDate() == End);
		C.SetMultiSelect(false);
		CHECK(C.GetEndDate() == Start && std::holds_alternative<TCivilSameAsStart>(C.GetConfiguredEndDate()));
		const auto Geometry = C.GetGeometry();
		const auto Measure = [&]
		{
			RECT R{};
			CHECK(NativeSendMessage(C.GetHandle(), MCM_GETMINREQRECT, 0, reinterpret_cast<LPARAM>(&R)));
			const auto Footer = C.GetShowToday() ? NativeSendMessage(C.GetHandle(), MCM_GETMAXTODAYWIDTH, 0, 0) : 0;
			const auto Size = C.GetMinimumClientPixelSize().value();
			CHECK(Size.Width >= R.right && Size.Width >= Footer && Size.Height >= R.bottom && C.GetGeometry() == Geometry);
		};
		CHECK(Detail::MinimumExtent(381, TDpi{ 192 }) == 191 && Detail::MinimumExtent(320, TDpi{ 192 }) == 160);
		Measure();
		C.SetFont(TExplicitFont{ L"Segoe UI", 1152, 400, false, false, false });
		Measure();
		NativeSendMessage(C.GetHandle(), WM_THEMECHANGED, 0, 0);
		Measure();
		C.SetShowToday(false);
		Measure();
		std::vector<int> Events;
		C.GetOnChange().BindRuntime(Root,
			[&](TComponent&)
			{
				Events.push_back(1);
			});
		C.GetOnSelect().BindRuntime(Root,
			[&](TComponent&)
			{
				Events.push_back(2);
			});
		NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_RIGHT, 1);
		NativeSendMessage(C.GetHandle(), WM_KEYUP, VK_RIGHT, 1);
		CHECK(C.GetDate() == TCivilDate(2028, 2, 29) && !Events.empty());
		Events.clear();
		CalendarNotice(C, MCN_SELECT, End, End);
		CalendarNotice(C, MCN_SELCHANGE, End, End);
		CalendarNotice(C, MCN_SELECT, End, End);
		CHECK(Events == std::vector<int>({ 1, 2, 2 }));
		Events.clear();
		C.GetOnChange().BindRuntime(Root,
			[&](TComponent&)
			{
				Events.push_back(1);
				C.SetMultiSelect(true);
			});
		CalendarNotice(C, MCN_SELECT, Start, Start);
		CHECK(Events == std::vector<int>({ 1 }));
		const TComponentRef<TMonthCalendar> Ref(C);
		C.GetOnChange().BindRuntime(Root,
			[&](TComponent&)
			{
				Root.Erase(C);
			});
		CalendarNotice(C, MCN_SELECT, End, End);
		CHECK(!Ref && !F.App().GetLastException());
	}

	void MonthCalendarDayState()
	{
		TCalendarLease F;
		auto& Root = *F.Host();
		auto& C = Root.Create<TMonthCalendar>();
		C.Parent = &Root;
		C.SetDate({ 2027, 12, 18 });
		RealizeHost(Root, TDesktopPolicy::Hidden);
		const auto Sample = [&](unsigned Year, unsigned Month, MONTHDAYSTATE(&Answer)[3])
		{
			NMDAYSTATE N{};
			N.nmhdr = { C.GetHandle(), C.GetControlId(), MCN_GETDAYSTATE };
			N.stStart.wYear = static_cast<WORD>(Year);
			N.stStart.wMonth = static_cast<WORD>(Month);
			N.stStart.wDay = 1;
			N.cDayState = 3;
			N.prgDayState = Answer;
			NativeSendMessage(Root.GetHandle(), WM_NOTIFY, N.nmhdr.idFrom, reinterpret_cast<LPARAM>(&N));
		};
		MONTHDAYSTATE Answer[]{ 7u, 7u, 7u };
		Sample(2027, 12, Answer);
		CHECK(!Answer[0] && !Answer[1] && !Answer[2]);
		std::vector<unsigned> Months;
		C.GetOnGetMonthBoldInfo().BindRuntime(Root,
			[&](TComponent& Sender, unsigned Y, unsigned M, std::uint32_t& Mask)
			{
				CHECK(&Sender == &C && !Mask);
				Months.push_back(Y * 100 + M);
				Mask = 0xffffffffu;
			});
		Sample(2027, 12, Answer);
		CHECK(Months == std::vector<unsigned>({ 202712, 202801, 202802 }) && Answer[0] == 0x7fffffff && Answer[1] == 0x7fffffff &&
			Answer[2] == 0x1fffffff);
		Months.clear();
		Sample(1752, 12, Answer);
		CHECK(!Answer[0] && Months == std::vector<unsigned>({ 175301, 175302 }));
		Months.clear();
		SYSTEMTIME Span[2]{};
		const auto Count = NativeSendMessage(C.GetHandle(), MCM_GETMONTHRANGE, GMR_DAYSTATE, reinterpret_cast<LPARAM>(Span));
		C.RefreshBoldDays();
		CHECK(Count > 0 && Months.size() == static_cast<std::size_t>(Count) &&
			Months.front() == static_cast<unsigned>(Span[0].wYear) * 100 + Span[0].wMonth);
		const TComponentRef<TMonthCalendar> Ref(C);
		C.GetOnGetMonthBoldInfo().BindRuntime(Root,
			[&](TComponent&, unsigned, unsigned, std::uint32_t& Mask)
			{
				Mask = 9;
				Root.Erase(C);
			});
		Sample(2028, 1, Answer);
		CHECK(!Ref && !Answer[0] && !Answer[1] && !Answer[2] && !F.App().GetLastException());
	}

	void MonthCalendarFailure()
	{
		TNativeFixtureLease<struct TCalendarFailureTag> F("calendar bold handler failure");
		auto& Root = *F.Host();
		auto& C = Root.Create<TMonthCalendar>();
		C.Parent = &Root;
		RealizeHost(Root, TDesktopPolicy::Hidden);
		C.GetOnGetMonthBoldInfo().BindRuntime(Root,
			[&](TComponent&, unsigned, unsigned M, std::uint32_t& Mask)
			{
				Mask = 7;
				if (M == 2)
					throw std::runtime_error("calendar bold handler failure");
			});
		MONTHDAYSTATE Answer[]{ 1u, 2u };
		NMDAYSTATE N{};
		N.nmhdr = { C.GetHandle(), C.GetControlId(), MCN_GETDAYSTATE };
		N.stStart = CalendarTestDate({ 2028, 1, 1 });
		N.cDayState = 2;
		N.prgDayState = Answer;
		NativeSendMessage(Root.GetHandle(), WM_NOTIFY, N.nmhdr.idFrom, reinterpret_cast<LPARAM>(&N));
		CHECK(!Answer[0] && !Answer[1] && F.App().GetLastException());
	}

	void MonthCalendarAccessibility()
	{
		using Microsoft::WRL::ComPtr;
		TCalendarLease F;
		auto& Root = *F.Host();
		auto& C = Root.Create<TMonthCalendar>();
		C.Parent = &Root;
		C.SetDate({ 2028, 2, 29 });
		RealizeHost(Root, TDesktopPolicy::Hidden);
		ComPtr<IAccessible> Legacy;
		CHECK(AccessibleObjectFromWindow(C.GetHandle(), static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&Legacy)) == S_OK && Legacy);
		VARIANT Id{};
		Id.vt = VT_I4;
		Id.lVal = CHILDID_SELF;
		VARIANT Role{};
		CHECK(Legacy->get_accRole(Id, &Role) == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_CLIENT);
		VariantClear(&Role);
		long Children = 0;
		CHECK(Legacy->get_accChildCount(&Children) == S_OK && Children >= 28);
		VARIANT Child{};
		CHECK(Legacy->accNavigate(NAVDIR_FIRSTCHILD, Id, &Child) == S_OK);
		if (Child.vt == VT_DISPATCH && Child.pdispVal)
		{
			ComPtr<IAccessible> Part;
			CHECK(SUCCEEDED(Child.pdispVal->QueryInterface(IID_PPV_ARGS(&Part))));
			CHECK(Part && Part->get_accRole(Id, &Role) == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_CELL);
		}
		else
			CHECK(Child.vt == VT_I4 && Legacy->get_accRole(Child, &Role) == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_CELL);
		VariantClear(&Role);
		VariantClear(&Child);
		auto Raw = NativeAccessibleRaw(C);
		ToolbarInteger(*Raw.Get(), UIA_ControlTypePropertyId, UIA_CalendarControlTypeId);
		auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
		auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
		int Rows = 0, Cols = 0;
		CHECK(Grid->get_RowCount(&Rows) == S_OK && Rows >= 6 && Grid->get_ColumnCount(&Cols) == S_OK && Cols == 7);
		SAFEARRAY* Selected = nullptr;
		CHECK(Selection->GetSelection(&Selected) == S_OK && Selected);
		LONG Last = -1;
		CHECK(SafeArrayGetUBound(Selected, 1, &Last) == S_OK && Last >= 0);
		SafeArrayDestroy(Selected);
		ComPtr<IRawElementProviderSimple> Cell;
		CHECK(Grid->GetItem(2, 2, &Cell) == S_OK && Cell);
		auto Item = NativeAccessiblePattern<IGridItemProvider>(*Cell.Get(), UIA_GridItemPatternId);
		int Row = -1;
		CHECK(Item->get_Row(&Row) == S_OK && Row == 2);
		auto Day = NativeAccessiblePattern<ISelectionItemProvider>(*Cell.Get(), UIA_SelectionItemPatternId);
		CHECK(Day->Select() == S_OK);
		DrainAccessibleSourceCommands();
		BOOL On = FALSE;
		CHECK(Day->get_IsSelected(&On) == S_OK && On);
		CHECK(NativeSendMessage(C.GetHandle(), MCM_SETCURRENTVIEW, 0, MCMV_YEAR));
		CHECK(Item->get_Row(&Row) == UIA_E_ELEMENTNOTAVAILABLE);
		CHECK(Grid->get_ColumnCount(&Cols) == S_OK && Cols == 4 && Grid->get_RowCount(&Rows) == S_OK && Rows >= 3);
		ComPtr<IRawElementProviderSimple> Period;
		CHECK(Grid->GetItem(0, 1, &Period) == S_OK && Period);
		auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Period.Get(), UIA_InvokePatternId);
		CHECK(Invoke->Invoke() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(NativeSendMessage(C.GetHandle(), MCM_GETCURRENTVIEW, 0, 0) == MCMV_MONTH && Item->get_Row(&Row) == UIA_E_ELEMENTNOTAVAILABLE);
		CHECK(!IsWindowVisible(C.GetHandle()) && !F.App().GetLastException());
	}

} // namespace
