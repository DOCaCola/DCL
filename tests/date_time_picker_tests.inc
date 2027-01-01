namespace
{
	using TPickerLease = TNativeFixtureLease<struct TDatePickerTestTag>;
	constexpr auto PickerSource =
		R"({"version":10,"root":{"class":"TForm","name":"Root","parent":null,"properties":{"Visible":false},"events":{},"components":[{"class":"TDateTimePicker","name":"Picker","parent":"Root","properties":{},"events":{},"components":[]}]},"zOrder":{"Root":["Picker"]}})";

	TCivilDateTime PickerTestTime()
	{
		return { { 2028, 2, 29 }, 13, 4, 5, 7 };
	}

	void PickerNotify(TDateTimePicker& P, UINT Code, DWORD Flags = GDT_VALID, SYSTEMTIME Time = {})
	{
		NMDATETIMECHANGE N{};
		N.nmhdr = { P.GetHandle(), P.GetControlId(), Code };
		N.dwFlags = Flags;
		N.st = Time;
		NativeSendMessage(P.GetParent()->GetHandle(), WM_NOTIFY, N.nmhdr.idFrom, reinterpret_cast<LPARAM>(&N));
	}

	void CivilValueCodec()
	{
		for (const auto* Text : { "1753-01-01", "9998-12-31T23:59:59.999", "2000-02-29", "2028-02-29T13:04:05.007", "2024-03-31T02:30:00.000",
				 "2024-10-27T02:30:00.000", "auto", "start" })
			CHECK(FormatCivilValue(ParseCivilValue(Text)) == Text);
		for (const auto* Bad :
			{ "", "1752-12-31", "9999-01-01", "1900-02-29", "2100-02-29", "2024-04-31", "2024-2-29", "2024-02-29 ", "2024-02-29T00:00:00Z",
				"2024-02-29T24:00:00.000", "2024-02-29T00:00:60.000", "2024-02-29T00:00:00.12", "2024-02-29T00:00:00.000+01:00" })
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					(void)ParseCivilValue(Bad);
				}));
		const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
		const auto Doc = [&](std::string Fields)
		{
			std::string S(PickerSource);
			const auto I = S.find("\"properties\":{}");
			S.replace(I, 15, "\"properties\":{" + Fields + "}");
			return S;
		};
		const auto Default = WriteForm(ReadForm(PickerSource, Catalog), Catalog);
		CHECK(Default.find("\"DateTime\"") == Default.npos && Default == WriteForm(ReadForm(Doc(R"("DateTime":"auto")"), Catalog), Catalog));
		const auto A = ReadForm(Doc(R"("DateTime":"2028-02-29T13:04:05.007","MinDate":"2028-02-29","Checked":false)"), Catalog);
		const auto B = ReadForm(Doc(R"("Checked":false,"MinDate":"2028-02-29","DateTime":"2028-02-29T13:04:05.007")"), Catalog);
		CHECK(A == B && ReadForm(WriteForm(A, Catalog), Catalog) == B);
		for (const auto* Fields :
			{ R"("DateTime":"2028-02-29")", R"("DateTime":"start")", R"("MinDate":"auto")", R"("DateTime":null)", R"("DateTime":0)",
				R"("MinDate":"2030-01-01","DateTime":"2029-01-01T00:00:00.000")", R"("MinDate":"2030-01-01","MaxDate":"2029-12-31")" })
			CHECK(Throws<TFormError>(
				[&]
				{
					(void)ReadForm(Doc(Fields), Catalog);
				}));
		auto Unknown = Doc(R"("DateTime" : "future-civil-format")");
		Unknown.replace(Unknown.find("TDateTimePicker"), 15, "MissingCalendar");
		const auto Preserve = TFormDocumentPolicy::DesignerPreserveUnknown;
		const auto Held = ReadForm(Unknown, Catalog, {}, Preserve);
		CHECK(Held.GetData().Nodes.back().Opaque && WriteForm(Held, Catalog, {}, Preserve).find("future-civil-format") != std::string::npos);
	}

	TCivilDateTime PickerClockSample()
	{
		SYSTEMTIME S{};
		GetLocalTime(&S);
		return { { S.wYear, S.wMonth, S.wDay }, S.wHour, S.wMinute, S.wSecond, S.wMilliseconds };
	}

	void PickerAutomatic()
	{
		TUiContext Ui;
		const auto Before = PickerClockSample();
		auto P = MakeComponent<TDateTimePicker>(TConstructionContext(Ui));
		const auto After = PickerClockSample();
		const auto Seed = P->GetDateTime();
		CHECK(Before <= Seed && Seed <= After);
		P->SetMaxDate({ 1753, 1, 1 });
		CHECK(P->GetDateTime().GetDate() == TCivilDate(1753, 1, 1));
		CHECK(std::holds_alternative<TCivilAutomatic>(P->GetConfiguredDateTime()));
		P->SetMaxDate({ 9998, 12, 31 });
		CHECK(P->GetDateTime() == Seed);
		auto Design = MakeComponent<TDateTimePicker>(TConstructionContext(Ui, TConstructionMode::Design()));
		CHECK((Design->GetDateTime() == TCivilDateTime({ 2000, 1, 1 }, 12)));
	}

	void PickerCapture()
	{
		TPickerLease Fixture;
		const auto Components = GetBuiltinFormComponents();
		const auto Document = ReadForm(PickerSource, Components->GetCatalog());
		auto Loaded = LoadForm(Fixture.Ui(), Document);
		auto& Picker = *Loaded.GetReference<TDateTimePicker>("00000000000000000000000000000002").Get();
		CHECK(CaptureForm(Loaded).GetDocument() == Document);
		Picker.SetRange({ 2020, 1, 1 }, { 2040, 12, 31 }, PickerTestTime());
		Picker.SetShowCheckBox(true);
		RealizeHost(Loaded.GetRoot(), TDesktopPolicy::Hidden);
		Picker.ParseInput = true;
		CHECK((GetWindowLongPtrW(Picker.GetHandle(), GWL_STYLE) & DTS_APPCANPARSE) != 0);
		NMDATETIMESTRINGW N{};
		N.nmhdr = { Picker.GetHandle(), Picker.GetControlId(), DTN_USERSTRINGW };
		N.pszUserString = L"leap day";
		Picker.GetOnUserInput().BindRuntime(Picker,
			[](TComponent&, TDateUserInput& V)
			{
				V.Accept = V.Text == L"leap day";
				V.Value = PickerTestTime();
			});
		NativeSendMessage(Picker.GetParent()->GetHandle(), WM_NOTIFY, N.nmhdr.idFrom, reinterpret_cast<LPARAM>(&N));
		CHECK(N.dwFlags == GDT_VALID && N.st.wDay == 29 && N.st.wMonth == 2);
		Picker.GetOnUserInput().Clear();
		const auto Configured = CaptureForm(Loaded).GetDocument();
		SYSTEMTIME Next{};
		Next.wYear = 2032;
		Next.wMonth = 3;
		Next.wDay = 1;
		PickerNotify(Picker, DTN_DATETIMECHANGE, GDT_VALID, Next);
		PickerNotify(Picker, DTN_DATETIMECHANGE, GDT_NONE);
		CHECK(!Picker.GetChecked() && Picker.GetConfiguredChecked() && Picker.GetDateTime().GetDate() == TCivilDate(2032, 3, 1));
		CHECK(CaptureForm(Loaded).GetDocument() == Configured);
		Picker.SetMinDate({ 2030, 1, 1 });
		CHECK(std::get<TCivilDateTime>(Picker.GetConfiguredDateTime()).GetDate() == TCivilDate(2030, 1, 1));
		CHECK(Picker.GetDateTime().GetDate() == TCivilDate(2032, 3, 1));
		Picker.SetFormat(L"MMMM tt");
		Next.wYear = 2038;
		Next.wMonth = 4;
		Next.wDay = 17;
		Next.wHour = 8;
		PickerNotify(Picker, DTN_DATETIMECHANGE, GDT_VALID, Next);
		CHECK((Picker.GetDateTime() == TCivilDateTime({ 2032, 4, 1 }, 1, 4, 5, 7)));
		Picker.SetFormat(L"dddd");
		Picker.SetDateTime({ { 2032, 12, 31 }, 21, 4, 5, 798 });
		Next.wYear = 2033;
		Next.wMonth = 1;
		Next.wDay = 1;
		PickerNotify(Picker, DTN_DATETIMECHANGE, GDT_VALID, Next);
		CHECK((Picker.GetDateTime() == TCivilDateTime({ 2033, 1, 1 }, 21, 4, 5, 798)));
		CHECK(!Fixture.App().GetLastException());
	}

	void DateTimePickerNative()
	{
		PickerAutomatic();
		PickerCapture();
		TPickerLease F;
		auto& Root = *F.Host();
		auto& P = Root.Create<TDateTimePicker>();
		P.Parent = &Root;
		CHECK(std::holds_alternative<TCivilAutomatic>(P.GetConfiguredDateTime()));
		P.SetRange({ 2020, 1, 1 }, { 2030, 12, 31 }, PickerTestTime());
		P.SetShowCheckBox(true);
		unsigned Changes = 0;
		std::vector<int> Order;
		P.GetOnChange().BindRuntime(Root,
			[&](TComponent& Sender)
			{
				CHECK(&Sender == &P);
				++Changes;
				Order.push_back(2);
			});
		P.GetOnDropDown().BindRuntime(Root,
			[&](TComponent&)
			{
				CHECK(P.GetDroppedDown());
				Order.push_back(1);
			});
		P.GetOnCloseUp().BindRuntime(Root,
			[&](TComponent&)
			{
				CHECK(!P.GetDroppedDown());
				Order.push_back(3);
			});
		RealizeHost(Root, TDesktopPolicy::Hidden);
		CHECK(!IsWindowVisible(P.GetHandle()));
		SYSTEMTIME S{};
		CHECK(NativeSendMessage(P.GetHandle(), DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>(&S)) == GDT_VALID);
		CHECK(S.wYear == 2028 && S.wMonth == 2 && S.wDay == 29 && S.wHour == 13);
		SIZE Ideal{};
		CHECK(NativeSendMessage(P.GetHandle(), DTM_GETIDEALSIZE, 0, reinterpret_cast<LPARAM>(&Ideal)) && Ideal.cx > 0 && Ideal.cy > 0);
		const auto Minimum = P.GetMinimumClientPixelSize();
		CHECK(Minimum && Minimum->Width >= Ideal.cx && Minimum->Height >= Ideal.cy);
		const auto Authored = P.GetGeometry();
		NativeSendMessage(P.GetHandle(), WM_THEMECHANGED, 0, 0);
		CHECK(P.GetGeometry() == Authored);
		PickerNotify(P, DTN_DROPDOWN);
		PickerNotify(P, DTN_DROPDOWN);
		S.wDay = 28;
		S.wHour = 0;
		PickerNotify(P, DTN_DATETIMECHANGE, GDT_VALID, S);
		PickerNotify(P, DTN_DATETIMECHANGE, GDT_VALID, S);
		PickerNotify(P, DTN_CLOSEUP);
		PickerNotify(P, DTN_CLOSEUP);
		CHECK((Order == std::vector<int>{ 1, 2, 3 } && P.GetDateTime() == TCivilDateTime({ 2028, 2, 28 }, 13, 4, 5, 7)));
		PickerNotify(P, DTN_DATETIMECHANGE, GDT_NONE);
		CHECK(!P.GetChecked() && P.GetConfiguredChecked());
		P.SetChecked(false);
		P.SetShowCheckBox(false);
		CHECK(!P.GetChecked());
		CHECK(NativeSendMessage(P.GetHandle(), DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>(&S)) == GDT_VALID);
		P.SetShowCheckBox(true);
		CHECK(NativeSendMessage(P.GetHandle(), DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>(&S)) == GDT_NONE);
		P.SetMinDate({ 2029, 1, 1 });
		CHECK((P.GetDateTime() == TCivilDateTime({ 2029, 1, 1 }, 13, 4, 5, 7) &&
			std::get<TCivilDateTime>(P.GetConfiguredDateTime()) == P.GetDateTime()));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				P.SetMaxDate({ 2028, 12, 31 });
			}));
		P.SetKind(TDateTimeKind::Time);
		P.SetFormat(L"HH':'mm':'ss");
		P.SetChecked(true);
		P.SetShowCheckBox(false);
		P.RecreateHandle();
		CHECK(Changes == 2);
		const auto Before = P.GetDateTime();
		NativeSendMessage(P.GetHandle(), WM_KEYDOWN, VK_RIGHT, 1);
		NativeSendMessage(P.GetHandle(), WM_KEYUP, VK_RIGHT, 1);
		NativeSendMessage(P.GetHandle(), WM_KEYDOWN, VK_UP, 1);
		NativeSendMessage(P.GetHandle(), WM_KEYUP, VK_UP, 1);
		CHECK(P.GetDateTime() != Before && P.GetDateTime().GetMillisecond() == 7 && Changes == 3);
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				P.SetFormat(L"XXXX");
			}));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				P.SetFormat(L"'open");
			}));
		P.SetFormat(L"'o''clock' HH:mm");
		P.SetFormat(L"");
		const auto Keep = P.GetDateTime();
		NativeSendMessage(P.GetHandle(), WM_SETTINGCHANGE, 0, 0);
		CHECK(P.GetDateTime() == Keep && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
} // namespace

namespace
{
	void DateTimePickerLifetime()
	{
		TPickerLease F;
		auto& Root = *F.Host();
		auto& P = Root.Create<TDateTimePicker>();
		P.Parent = &Root;
		RealizeHost(Root, TDesktopPolicy::Hidden);
		unsigned Calls = 0;
		const TComponentRef<TDateTimePicker> Ref(P);
		P.GetOnDropDown().BindRuntime(Root,
			[&](TComponent&)
			{
				++Calls;
				P.SetShowCheckBox(true);
			});
		const auto OldWindow = P.GetHandle();
		const auto Id = P.GetControlId();
		PickerNotify(P, DTN_DROPDOWN);
		CHECK(Ref && Calls == 1 && !P.GetDroppedDown() && P.GetHandle() != OldWindow);
		NMHDR Stale{ OldWindow, Id, DTN_DROPDOWN };
		NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Id, reinterpret_cast<LPARAM>(&Stale));
		CHECK(Calls == 1 && !P.GetDroppedDown());
		P.GetOnChange().BindRuntime(Root,
			[&](TComponent&)
			{
				CHECK(!P.GetChecked());
				++Calls;
				Root.Erase(P);
			});
		PickerNotify(P, DTN_DATETIMECHANGE, GDT_NONE);
		CHECK(!Ref && Calls == 2 && !F.App().GetLastException());
	}

	void DateTimePickerFailure()
	{
		TNativeFixtureLease<struct TPickerFailureTag> F("picker handler failure");
		auto& Root = *F.Host();
		auto& P = Root.Create<TDateTimePicker>();
		P.Parent = &Root;
		P.SetShowCheckBox(true);
		RealizeHost(Root, TDesktopPolicy::Hidden);
		P.GetOnChange().BindRuntime(Root,
			[&](TComponent&)
			{
				CHECK(!P.GetChecked());
				throw std::runtime_error("picker handler failure");
			});
		PickerNotify(P, DTN_DATETIMECHANGE, GDT_NONE);
		CHECK(F.App().GetLastException());
	}

	void DateTimePickerAccessibility()
	{
		using Microsoft::WRL::ComPtr;
		TPickerLease F;
		auto& Root = *F.Host();
		auto& P = Root.Create<TDateTimePicker>();
		P.Parent = &Root;
		P.SetShowCheckBox(true);
		P.SetDateTime(PickerTestTime());
		RealizeHost(Root, TDesktopPolicy::Hidden);
		ComPtr<IAccessible> Legacy;
		CHECK(AccessibleObjectFromWindow(P.GetHandle(), static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&Legacy)) == S_OK && Legacy);
		VARIANT Id{};
		Id.vt = VT_I4;
		Id.lVal = CHILDID_SELF;
		BSTR Name = nullptr;
		CHECK(Legacy->get_accValue(Id, &Name) == S_OK && Name && std::wstring_view(Name) == L"2028-02-29T13:04:05.007");
		SysFreeString(Name);
		auto Raw = NativeAccessibleRaw(P);
		ToolbarInteger(*Raw.Get(), UIA_ControlTypePropertyId, UIA_ComboBoxControlTypeId);
		auto Value = NativeAccessiblePattern<IValueProvider>(*Raw.Get(), UIA_ValuePatternId);
		auto Toggle = NativeAccessiblePattern<IToggleProvider>(*Raw.Get(), UIA_TogglePatternId);
		auto Expand = NativeAccessiblePattern<IExpandCollapseProvider>(*Raw.Get(), UIA_ExpandCollapsePatternId);
		ExpandCollapseState State{};
		CHECK(Expand->get_ExpandCollapseState(&State) == S_OK && State == ExpandCollapseState_Collapsed);
		unsigned Calls = 0;
		P.GetOnChange().BindRuntime(Root,
			[&](TComponent& Sender)
			{
				CHECK(&Sender == &P);
				++Calls;
			});
		CHECK(Value->SetValue(L"1752-12-31T00:00:00.000") == E_INVALIDARG);
		CHECK(Value->SetValue(L"2032-02-29T23:45:12.987") == S_OK);
		DrainAccessibleSourceCommands();
		CHECK((Calls == 1 && P.GetDateTime() == TCivilDateTime({ 2032, 2, 29 }, 23, 45, 12, 987)));
		CHECK(Toggle->Toggle() == S_OK);
		DrainAccessibleSourceCommands();
		BSTR Text = nullptr;
		CHECK(Calls == 2 && !P.GetChecked() && Value->get_Value(&Text) == S_OK && SysStringLen(Text) == 0);
		SysFreeString(Text);
		P.SetShowCheckBox(false);
		P.SetKind(TDateTimeKind::Time);
		CHECK(Value->get_Value(&Text) == UIA_E_ELEMENTNOTAVAILABLE);
		auto Spin = NativeAccessibleRaw(P);
		ToolbarInteger(*Spin.Get(), UIA_ControlTypePropertyId, UIA_SpinnerControlTypeId);
		ComPtr<IUnknown> Missing;
		CHECK(Spin->GetPatternProvider(UIA_TogglePatternId, &Missing) == S_OK && !Missing);
		CHECK(Spin->GetPatternProvider(UIA_ExpandCollapsePatternId, &Missing) == S_OK && !Missing);
		CHECK(!IsWindowVisible(P.GetHandle()) && !F.App().GetLastException());
	}

} // namespace
