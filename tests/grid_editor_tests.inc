void ValueListInteraction()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "ValueForm";
	auto& V = Root.Create<TValueListEditor>();
	V.Parent = &Root;
	V.Name = "Values";
	V.Strings = TStringList(std::array<std::wstring_view, 3>{ L"Port=12", L"Color=Blue", L"File=a.txt" });
	V.SetItemProp({ L"Port", L"00;0;_" });
	V.SetItemProp({ L"Color", {}, TValueEditStyle::PickList, TStringList(std::array<std::wstring_view, 2>{ L"Blue", L"Red" }) });
	V.SetItemProp({ L"File", {}, TValueEditStyle::Ellipsis });
	V.GetOnValidate().BindRuntime(Root,
		[](TComponent&, TValueValidateArgs& A)
		{
			A.Allow = A.Value != L"00";
		});
	int Picks = 0;
	V.GetOnGetPickList().BindRuntime(Root,
		[&](TComponent&, TValuePickListArgs& A)
		{
			if (A.Key == L"Color")
				++Picks;
		});
	V.GetOnEditButtonClick().BindRuntime(Root,
		[](TComponent&, TValueButtonArgs& A)
		{
			A.Value = L"b.txt";
		});
	Root.Realize();
	const auto Title = V.CellRect({ 1, 0 });
	const auto AtTitle = MAKELPARAM(Title.left + 5, Title.top + 5);
	int Clicks = 0;
	V.GetOnFixedCellClick().BindRuntime(Root,
		[&](TComponent&, const TGridCoord& Hit)
		{
			CHECK((Hit == TGridCoord{ 1, 0 }));
			++Clicks;
		});
	const auto ClickTitle = [&]
	{
		NativeSendMessage(V.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, AtTitle);
		NativeSendMessage(V.GetHandle(), WM_LBUTTONUP, 0, AtTitle);
	};
	ClickTitle();
	CHECK(Clicks == 0);
	V.Options = V.GetOptions() | TGridOption::FixedRowClick;
	ClickTitle();
	CHECK(Clicks == 1 && !V.GetEditorHandle());
	V.GetOnFixedCellClick().Clear();
	CHECK(V.BeginEdit());
	auto E = V.GetEditorHandle();
	NativeSendMessage(E, EM_SETSEL, 0, -1);
	NativeSendMessage(E, WM_CHAR, L'x', 0);
	wchar_t Masked[4]{};
	GetWindowTextW(E, Masked, 4);
	CHECK(std::wstring_view(Masked) == L"12");
	SetWindowTextW(E, L"00");
	CHECK(!V.EndEdit(true) && V.GetEditorHandle() == E);
	SetWindowTextW(E, L"34");
	CHECK(V.EndEdit(true) && V.GetStrings().GetItem(0) == L"Port=34");
	V.SelectCell({ 1, 2 });
	CHECK(V.BeginEdit());
	E = V.GetEditorHandle();
	CHECK(Picks == 1);
	NativeSendMessage(E, WM_KEYDOWN, VK_DOWN, 0);
	CHECK(V.EndEdit(true) && V.GetStrings().GetItem(1) == L"Color=Red");
	CHECK(V.BeginEdit());
	E = V.GetEditorHandle();
	wchar_t Class[16]{};
	GetClassNameW(E, Class, 16);
	CHECK(_wcsicmp(Class, L"Edit") == 0 && !(GetWindowLongPtrW(E, GWL_EXSTYLE) & WS_EX_CLIENTEDGE));
	RECT Cell{}, Field{};
	GetClientRect(E, &Field);
	GetWindowRect(E, &Cell);
	CHECK(Field.bottom == Cell.bottom - Cell.top && Field.right == Cell.right - Cell.left - GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(E)));
	NativeSendMessage(E, EM_SETSEL, 0, -1);
	NativeSendMessage(E, WM_CHAR, L'Z', 0);
	CHECK(V.EndEdit(true) && V.GetStrings().GetItem(1) == L"Color=Z");
	V.SelectCell({ 1, 3 });
	CHECK(V.BeginEdit());
	auto B = GetDlgItem(V.GetEditorHandle(), 1);
	CHECK(B);
	NativeSendMessage(B, BM_CLICK, 0, 0);
	CHECK(V.EndEdit(true) && V.GetStrings().GetItem(2) == L"File=b.txt");
	auto Prop = V.GetItemProp(L"File");
	Prop.ReadOnly = true;
	V.SetItemProp(Prop);
	CHECK(!V.BeginEdit());
	V.KeyOptions = TValueKeyOption::Add | TValueKeyOption::Unique;
	V.DisplayOptions = TValueDisplayOption::ColumnTitles | TValueDisplayOption::AutoColResize;
	V.TitleCaptions = TStringList(std::array<std::wstring_view, 2>{ L"Setting", L"Current value" });
	NativeSendMessage(V.GetHandle(), WM_KEYDOWN, VK_INSERT, 0);
	E = V.GetEditorHandle();
	CHECK(E && V.GetCol() == 0);
	SetWindowTextW(E, L"port");
	CHECK(!V.EndEdit(true));
	SetWindowTextW(E, L"Format");
	CHECK(V.EndEdit(true) && V.GetStrings().GetItem(3) == L"Format=");
	V.GetOnValidate().Clear();
	V.GetOnGetPickList().Clear();
	V.GetOnEditButtonClick().Clear();
	auto Document = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Document, GetBuiltinFormComponents()->GetCatalog()));
	auto* Copy = dynamic_cast<TValueListEditor*>(Loaded.GetRoot().FindComponent("Values"));
	CHECK(Copy && Copy->GetStrings() == V.GetStrings() && Copy->GetItemProps() == V.GetItemProps() &&
		Copy->GetTitleCaptions() == V.GetTitleCaptions() && Copy->GetDisplayOptions() == V.GetDisplayOptions());
}

void HeaderSectionsInteraction()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "HeaderForm";
	auto& H = Root.Create<THeaderControl>();
	H.Name = "Header";
	H.Parent = &Root;
	H.DragReorder = true;
	H.AddSection({ L"Name", 88, 50, 120 });
	H.AddSection({ L"Date", 64, 24, 180, THeaderAlignment::Right, -1, false });
	int Clicks = 0, Tracks = 0, Resizes = 0, Drags = 0;
	H.GetOnSectionClick().BindRuntime(Root,
		[&](TComponent&, THeaderSectionArgs&)
		{
			++Clicks;
		});
	H.GetOnSectionTrack().BindRuntime(Root,
		[&](TComponent&, THeaderSectionArgs& A)
		{
			++Tracks;
			A.Width = 92;
		});
	H.GetOnSectionResize().BindRuntime(Root,
		[&](TComponent&, THeaderSectionArgs&)
		{
			++Resizes;
		});
	H.GetOnSectionDrag().BindRuntime(Root,
		[&](TComponent&, THeaderSectionArgs&)
		{
			++Drags;
		});
	Root.Realize();
	wchar_t Class[32]{};
	GetClassNameW(H.GetHandle(), Class, 32);
	CHECK(std::wstring_view(Class) == WC_HEADERW && Header_GetItemCount(H.GetHandle()) == 2);
	HDITEMW Item{};
	Item.mask = HDI_WIDTH;
	Item.cxy = 200;
	NMHEADERW N{};
	N.hdr.hwndFrom = H.GetHandle();
	N.pitem = &Item;
	auto Notify = [&](UINT Code, int Index)
	{
		N.hdr.code = Code;
		N.iItem = Index;
		return NativeSendMessage(Root.GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&N));
	};
	Notify(HDN_ITEMCLICKW, 0);
	Notify(HDN_ITEMCLICKW, 1);
	CHECK(Clicks == 1);
	Notify(HDN_TRACKW, 0);
	CHECK(Tracks == 1 && Item.cxy == LogicalToPixels(TLogicalSize{ 92, 0 }, *H.GetWindowDpi()).Width);
	NativeSendMessage(H.GetHandle(), HDM_SETITEMW, 0, reinterpret_cast<LPARAM>(&Item));
	CHECK(Resizes == 1 && H.GetSections().GetValues()[0].Width == 92);
	Item.mask = HDI_ORDER;
	Item.iOrder = 1;
	Notify(HDN_ENDDRAG, 0);
	CHECK(Drags == 1 && H.GetSections().GetValues()[0].Text == L"Date");
	H.GetOnSectionClick().Clear();
	H.GetOnSectionTrack().Clear();
	H.GetOnSectionResize().Clear();
	H.GetOnSectionDrag().Clear();
	auto D = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(D, GetBuiltinFormComponents()->GetCatalog()));
	auto* Copy = dynamic_cast<THeaderControl*>(Loaded.GetRoot().FindComponent("Header"));
	CHECK(Copy && Copy->GetSections() == H.GetSections() && Copy->GetDragReorder());
}
