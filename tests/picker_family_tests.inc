void ComboExSelectionRoundTrip(TUiContext& Ui)
{
	constexpr std::string_view Source = R"({"version":10,"root":{"class":"TForm","name":"Main","components":[
		{"class":"TComboBoxEx","name":"Edition","parent":"Main","properties":{
			"ItemIndex":0,"Items":[{"caption":"Hardcover"}]}},
		{"class":"TComboBoxEx","name":"Format","parent":"Main","properties":{
			"Items":[{"caption":"Print"},{"caption":"Print"}],"Style":"DropDownList","ItemIndex":1}},
		{"class":"TComboBoxEx","name":"Draft","parent":"Main","properties":{
			"Caption":"Free text","DropDownWidth":280,"MaxLength":3,"DropDownCount":5,"Items":[{"caption":"Print"}]}}
	]}})";
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	const auto Document = ReadForm(Source, Catalog);
	auto Loaded = LoadForm(Ui, Document);
	auto& Form = Loaded.GetRoot();
	auto& Edition = *GetFormComponent<TComboBoxEx>(Form, "Edition").Get();
	auto& Format = *GetFormComponent<TComboBoxEx>(Form, "Format").Get();
	auto& Draft = *GetFormComponent<TComboBoxEx>(Form, "Draft").Get();
	CHECK(Edition.GetItemIndex() == 0 && Edition.GetEditText() == L"Hardcover");
	CHECK(Format.GetItemIndex() == 1 && Format.GetEditText() == L"Print");
	CHECK(Draft.GetItemIndex() == -1 && Draft.GetEditText() == L"Free text");
	Form.Realize();
	CHECK(NativeSendMessage(Edition.GetHandle(), CB_GETCURSEL, 0, 0) == 0 && Edition.GetEditText() == L"Hardcover");
	CHECK(NativeSendMessage(Format.GetHandle(), CB_GETCURSEL, 0, 0) == 1);
	CHECK(NativeSendMessage(Draft.GetHandle(), CB_GETCURSEL, 0, 0) == -1 && Draft.GetEditText() == L"Free text");
	CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == WriteForm(Document, Catalog));
	const auto CheckDraft = [&]
	{
		const auto ListWindow = reinterpret_cast<HWND>(NativeSendMessage(Draft.GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0));
		const auto Editor = reinterpret_cast<HWND>(NativeSendMessage(Draft.GetHandle(), CBEM_GETEDITCONTROL, 0, 0));
		CHECK(NativeSendMessage(ListWindow, CB_GETMINVISIBLE, 0, 0) == 5);
		CHECK(NativeSendMessage(ListWindow, CB_GETDROPPEDWIDTH, 0, 0) == MulDiv(280, GetDpiForWindow(ListWindow), 96));
		CHECK(NativeSendMessage(Editor, EM_GETLIMITTEXT, 0, 0) == 3 && Draft.GetEditText() == L"Free text");
		return Editor;
	};
	CheckDraft();
	Draft.RecreateHandle();
	const auto Editor = CheckDraft();
	NativeSendMessage(Editor, EM_SETSEL, 0, -1);
	// An overlong replacement exercises the same native limit without the rejected keystroke's alert.
	NativeSendMessage(Editor, WM_CHAR, L'a', 1);
	NativeSendMessage(Editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"bcd"));
	CHECK(Draft.GetEditText() == L"abc");
	Draft.MaxLength = 2;
	CHECK(Draft.GetEditText() == L"abc" && NativeSendMessage(Editor, EM_GETLIMITTEXT, 0, 0) == 2);
}

int PickerDropdownInput()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Edition = Form->Create<TComboBoxEx>();
	auto& Box = Form->Create<TColorBox>();
	Box.Parent = Form.get();
	auto& Draft = Form->Create<TComboBoxEx>();
	Draft.Parent = Form.get();
	Draft.SetCaption(L"First draft");
	Draft.GetOnDropDown().BindRuntime(*Form,
		[&](TComponent&)
		{
			Draft.SetItems(TComboExItems(std::array{ TComboExItem{ L"New" }, TComboExItem{ L"Open" } }));
		});
	int Opens = 0, Accepts = 0, Cancels = 0;
	const auto Bind = [&](auto& C)
	{
		C.GetOnDropDown().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Opens;
			});
		C.GetOnCloseUp().BindRuntime(*Form,
			[&](TComponent&, bool Accepted)
			{
				++(Accepted ? Accepts : Cancels);
			});
	};
	Bind(Edition);
	Bind(Box);
	Edition.SetStyle(TComboBoxStyle::DropDownList);
	Edition.SetItems(TComboExItems(std::array{ TComboExItem{ L"Hardcover" }, TComboExItem{ L"E-book" } }));
	Edition.SetItemIndex(1);
	Edition.Parent = Form.get();
	int Changes = 0;
	Edition.GetOnSelectionChange().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Changes;
		});
	Form->Show(SW_SHOWNORMAL);
	const auto Combo = reinterpret_cast<HWND>(NativeSendMessage(Edition.GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0));
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(Combo, &Info));
	Draft.SetDroppedDown(true);
	const auto DraftWindow = reinterpret_cast<HWND>(NativeSendMessage(Draft.GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0));
	NativeSendMessage(DraftWindow, WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(!Draft.GetDroppedDown() && Draft.GetItems().GetCount() == 2 && Draft.GetEditText() == L"First draft");
	Box.SetDroppedDown(true);
	CHECK(Box.GetDroppedDown());
	NativeSendMessage(Box.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(!Box.GetDroppedDown() && Opens == 1 && Cancels == 1 && !Accepts);
	Edition.SetDroppedDown(true);
	CHECK(Edition.GetDroppedDown());
	NativeSendMessage(Combo, WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(!Edition.GetDroppedDown() && Opens == 2 && Cancels == 2 && !Accepts && Changes == 0);
	NativeSendMessage(Combo, WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
	NativeSendMessage(Combo, WM_MOUSELEAVE, 0, 0);
	CHECK(!App.GetLastException());
	NativeSendMessage(Combo, CB_SHOWDROPDOWN, TRUE, 0);
	const int Row = static_cast<int>(NativeSendMessage(Combo, CB_GETITEMHEIGHT, 0, 0));
	RECT List{};
	CHECK(GetClientRect(Info.hwndList, &List) && Row > 0 && List.bottom >= 2 * Row);
	const auto Point = MAKELPARAM(10, Row / 2);
	CHECK(PostMessageW(Info.hwndList, WM_MOUSEMOVE, 0, Point));
	CHECK(PostMessageW(Info.hwndList, WM_LBUTTONDOWN, MK_LBUTTON, Point));
	CHECK(PostMessageW(Info.hwndList, WM_LBUTTONUP, 0, Point));
	bool ClosedAfterSelection = false;
	Form->GetOnCloseQuery().BindRuntime(*Form,
		[&](TComponent&, bool&)
		{
			ClosedAfterSelection =
				!NativeSendMessage(Combo, CB_GETDROPPEDSTATE, 0, 0) && !GetCapture() && Edition.GetItemIndex() == 0 && Changes == 1;
		});
	CHECK(PostMessageW(Form->GetHandle(), WM_CLOSE, 0, 0));
	CHECK(App.Run(*Form) == 0 && ClosedAfterSelection && !App.GetLastException());
	CHECK(Opens == 3 && Cancels == 2 && Accepts == 1);
	return 0;
}

int PickerColumnRows()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Appointments";
	auto& Date = Form.Create<TDatePicker>();
	Date.Name = "Day";
	Date.Parent = &Form;
	Date.DateFormat = L"MM/dd/yyyy";
	Date.Date = TCivilDate(2024, 1, 31);
	auto& Time = Form.Create<TTimePicker>();
	Time.Name = "Time";
	Time.Parent = &Form;
	Time.SetGeometry(TChildGeometry{ { 160, 0 }, 150, 32 });
	Time.TimeFormat = L"hh:nn";
	Time.Time = TCivilDateTime({ 2000, 1, 1 }, 10, 55);
	Time.MinuteIncrement = 5;
	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	const auto Defaults = Save();
	CHECK(Date.DropDownCount == 7 && Time.ShowOkCancel);
	CHECK(Defaults.find("DropDownCount") == std::string::npos && Defaults.find("ShowOkCancel") == std::string::npos);
	Date.DropDownCount = 3;
	Time.DropDownCount = 8;
	Time.ShowOkCancel = false;
	auto Copy = LoadForm(Lease.Ui(), Save());
	CHECK(GetFormComponent<TDatePicker>(Copy.GetRoot(), "Day").Get()->DropDownCount == 3);
	auto& Stored = *GetFormComponent<TTimePicker>(Copy.GetRoot(), "Time").Get();
	CHECK(Stored.DropDownCount == 8 && !Stored.ShowOkCancel);
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	int Changes = 0;
	Date.GetOnChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Changes;
		});
	Time.GetOnChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Changes;
		});
	const auto Open = [](TCustomPicker& Picker, int Rows)
	{
		SetFocus(Picker.GetHandle());
		Picker.DropDown();
		const auto Panel = GetWindow(Picker.GetPopupHandle(), GW_CHILD);
		RECT Area{}, Field{};
		CHECK(Panel && GetClientRect(Panel, &Area) && GetClientRect(Picker.GetHandle(), &Field));
		CHECK(Area.bottom == Rows * Field.bottom && GetCapture() == Picker.GetHandle());
		return Area;
	};
	const auto Click = [](TCustomPicker& Picker, POINT Point)
	{
		MapWindowPoints(GetWindow(Picker.GetPopupHandle(), GW_CHILD), Picker.GetHandle(), &Point, 1);
		NativeSendMessage(Picker.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Point.x, Point.y));
		NativeSendMessage(Picker.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Point.x, Point.y));
	};
	const auto Short = Open(Date, 4);
	const POINT NextMonth{ Short.right / 6, Short.bottom * 5 / 8 };
	Click(Date, NextMonth);
	CHECK(Date.GetDroppedDown() && Date.Date == TCivilDate(2024, 1, 31) && !Changes);
	NativeSendMessage(Date.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(!Date.GetDroppedDown() && Date.Date == TCivilDate(2024, 1, 31) && !Changes);
	Open(Date, 4);
	Click(Date, NextMonth);
	Click(Date, { Short.right / 4, Short.bottom - 4 });
	CHECK(!Date.GetDroppedDown() && Date.Date == TCivilDate(2024, 2, 29) && Changes == 1);
	const auto Tall = Open(Time, 8);
	const LONG Minutes = Tall.right * 3 / 4;
	Click(Time, { Minutes, Tall.bottom / 2 });
	Click(Time, { Minutes, Tall.bottom * 5 / 8 });
	CHECK(Time.GetDroppedDown() && Time.Time.GetMinute() == 55 && Changes == 1);
	Click(Time, { -5, 4 });
	CHECK(!Time.GetDroppedDown() && Time.Time.GetMinute() == 0 && Changes == 2);
	Open(Time, 8);
	POINT Screen{ Minutes, Tall.bottom / 2 };
	ClientToScreen(GetWindow(Time.GetPopupHandle(), GW_CHILD), &Screen);
	for (int Step = 0; Step < 4; ++Step)
		NativeSendMessage(Time.GetHandle(), WM_MOUSEWHEEL, MAKEWPARAM(0, -30), MAKELPARAM(Screen.x, Screen.y));
	CHECK(Time.GetDroppedDown() && Time.Time.GetMinute() == 0 && Changes == 2);
	NativeSendMessage(Time.GetHandle(), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(!Time.GetDroppedDown() && Time.Time.GetMinute() == 5 && Changes == 3);
	Open(Time, 8);
	Click(Time, { Minutes, Tall.bottom * 5 / 8 });
	NativeSendMessage(Time.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(!Time.GetDroppedDown() && Time.Time.GetMinute() == 5 && Changes == 3);
	return 0;
}

void PickerFamily()
{
	TOwnedLease Lease;
	ComboExSelectionRoundTrip(Lease.Ui());
	auto& Root = *Lease.Host();
	auto& Box = Root.Create<TColorBox>();
	auto& List = Root.Create<TColorListBox>();
	auto& Combo = Root.Create<TComboBoxEx>();
	auto& Images = Root.Create<TImageList>();
	Box.Parent = &Root;
	List.Parent = &Root;
	Combo.Parent = &Root;
	Box.SetShowCustomColor(true);
	Box.DropDownCount = 4;
	Box.DropDownWidth = 260;
	List.SetStandardColors(false);
	List.SetExtendedColors(false);
	List.SetSystemColors(false);
	List.SetCustomColors(TStringList(std::array<std::wstring_view, 1>{ L"Ink=#123456" }));
	CHECK(List.GetColorCount() == 1 && List.GetColorName(0) == L"Ink");
	Images.AddPng(std::as_bytes(std::span(::DclTests::TreePngFixtures::Tree)));
	Images.AddPng(std::as_bytes(std::span(::DclTests::PngFixtures::Rgba)));
	Combo.SetImages(TComponentRef<TImageList>(Images));
	Combo.SetItems(TComboExItems(std::array{ TComboExItem{ L"Root", 0, 1, -1, 0 }, TComboExItem{ L"Leaf", 1, 0, 1, 2 } }));
	Combo.SetItemIndex(1);
	Root.Realize();
	CHECK(!IsWindowVisible(Root.GetHandle()));
	CHECK(NativeSendMessage(Box.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 4);
	CHECK(NativeSendMessage(Box.GetHandle(), CB_GETDROPPEDWIDTH, 0, 0) == MulDiv(260, GetDpiForWindow(Box.GetHandle()), 96));
	Box.DropDownCount = 6;
	CHECK(NativeSendMessage(Box.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 6);
	CHECK(TRibbonComboBox::StaticClass().FindProperty("MaxLength") && TRibbonComboBox::StaticClass().FindProperty("DropDownWidth"));
	const auto Notify = [&](TWinControl& C, int Code)
	{
		NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(C.GetHandle()), Code), reinterpret_cast<LPARAM>(C.GetHandle()));
	};
	NativeSendMessage(List.GetHandle(), LB_SETCURSEL, 0, 0);
	Notify(List, LBN_SELCHANGE);
	CHECK(List.GetSelected() == TColorValue(TRgbColor{ 0x12, 0x34, 0x56 }));
	TPaintedMemoryDc Canvas(80, 20);
	DRAWITEMSTRUCT D{};
	D.CtlType = ODT_LISTBOX;
	D.CtlID = GetDlgCtrlID(List.GetHandle());
	D.hwndItem = List.GetHandle();
	D.hDC = Canvas.Get();
	D.rcItem = { 0, 0, 80, 20 };
	NativeSendMessage(Root.GetHandle(), WM_DRAWITEM, D.CtlID, reinterpret_cast<LPARAM>(&D));
	CHECK(Canvas.Pixel(8, 8) == RGB(0x12, 0x34, 0x56));
	Box.SetSelected(TSystemColor::ControlText);
	const auto Index = NativeSendMessage(Box.GetHandle(), CB_GETCURSEL, 0, 0);
	CHECK(Index > 0 && Box.GetColor(Index) == TColorValue{ TSystemColor::ControlText });
	CHECK(Box.GetColorName(0) == L"Custom…");
	Box.SetSelected(TRgbColor{ 10, 20, 30 });
	CHECK(NativeSendMessage(Box.GetHandle(), CB_GETCURSEL, 0, 0) == 0);
	auto Read = [&]
	{
		COMBOBOXEXITEMW R{};
		R.iItem = 1;
		R.mask = CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_OVERLAY | CBEIF_INDENT;
		CHECK(NativeSendMessage(Combo.GetHandle(), CBEM_GETITEMW, 0, reinterpret_cast<LPARAM>(&R)));
		return R;
	};
	auto R = Read();
	CHECK(R.iImage == 1 && R.iSelectedImage == 0 && R.iOverlay == 1 && R.iIndent == 2);
	const auto CountImages = [](HWND W, UINT M, WPARAM WP, LPARAM LP, UINT_PTR, DWORD_PTR Data) -> LRESULT
	{
		if (M == CBEM_SETITEMW)
		{
			const auto Mask = reinterpret_cast<const COMBOBOXEXITEMW*>(LP)->mask;
			CHECK((Mask & ~(CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_OVERLAY)) == 0);
		}
		if (M == CB_RESETCONTENT || M == CBEM_INSERTITEMW || M == CBEM_DELETEITEM)
			++*reinterpret_cast<int*>(Data);
		return DefSubclassProc(W, M, WP, LP);
	};
	int Rebuilt = 0;
	const auto Handle = Combo.GetHandle();
	CHECK(SetWindowSubclass(Handle, CountImages, 1, reinterpret_cast<DWORD_PTR>(&Rebuilt)));
	const auto DraftEdit = reinterpret_cast<HWND>(NativeSendMessage(Handle, CBEM_GETEDITCONTROL, 0, 0));
	Combo.SetCaption(L"New edition");
	NativeSendMessage(DraftEdit, EM_SETSEL, 1, 5);
	Images.ReplaceAsset(0, Images.GetImages().GetAsset(1));
	CHECK(Combo.GetEditText() == L"New edition" && NativeSendMessage(DraftEdit, EM_GETSEL, 0, 0) == MAKELONG(1, 5));
	CHECK(Rebuilt == 0);
	const auto Previous = Images.GetImages();
	const TImageListEditRequest Move{ TComponentRef<TImageList>(Images),
		{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(),
			TImageCollection(std::array{ Previous.GetAsset(1), Previous.GetAsset(0) }), { 1, 0 } } };
	PrepareImageListEdit(std::span(&Move, 1)).Apply();
	R = Read();
	CHECK(R.iImage == 0 && R.iSelectedImage == 1 && Combo.GetItems().Get(1).OverlayImageIndex == 0);
	Images.SetImages({});
	CHECK(Combo.GetItems().Get(1).ImageIndex == -1 && Combo.GetItems().Get(1).OverlayImageIndex == -1);
	R = Read();
	CHECK(R.iImage == I_IMAGENONE && R.iSelectedImage == I_IMAGENONE && !R.iOverlay && R.iIndent == 2);
	CHECK(Rebuilt == 0 && Combo.GetEditText() == L"New edition" && NativeSendMessage(DraftEdit, EM_GETSEL, 0, 0) == MAKELONG(1, 5));
	CHECK(RemoveWindowSubclass(Handle, CountImages, 1));
	int Changed = 0;
	Combo.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changed;
		});
	NativeSendMessage(Combo.GetHandle(), CB_SETCURSEL, 0, 0);
	Notify(Combo, CBN_SELCHANGE);
	Notify(Combo, CBN_SELCHANGE);
	CHECK(Changed == 1 && Combo.GetItemIndex() == 0);
	Combo.SetItemIndex(-1);
	const auto Editor = reinterpret_cast<HWND>(NativeSendMessage(Combo.GetHandle(), CBEM_GETEDITCONTROL, 0, 0));
	NativeSendMessage(Editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"Typed"));
	CHECK(Combo.GetEditText() == L"Typed" && Combo.GetCaption() == L"Typed");
	Combo.SetItemIndex(0);
	Combo.SetStyle(TComboBoxStyle::DropDownList);
	CHECK(Combo.GetItemIndex() == 0 && NativeSendMessage(Combo.GetHandle(), CB_GETCOUNT, 0, 0) == 2);
}
