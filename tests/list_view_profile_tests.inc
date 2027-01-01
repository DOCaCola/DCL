void ListViewProfile()
{
	TFixture F;
	F.Form->Name = "ListViewProfileRoot";
	auto& List = F.Add<TListView>();
	List.Name = "ListViewProfile";
	const TListColumnCollection Columns(std::array{ TListViewColumn{ L"Name", 120 }, TListViewColumn{ L"Details", 140 } });
	const TListItemCollection Items(std::array{ TListViewItem{ "a", L"Alpha", "one", {}, { L"First" } },
		TListViewItem{ "b", L"Beta", "one", {}, { L"Second" } }, TListViewItem{ "c", L"Gamma", "two", {}, { L"Third" } } });
	const TListGroupCollection Groups(std::array{ TListViewGroup{ "one", L"One", true, false }, TListViewGroup{ "two", L"Two", true, true } });
	List.SetData(Columns, Items, Groups);
	List.SetCurrentSelection({ { "a" }, "a", "b" });
	F.Realize();
	const auto Selection = List.GetCurrentSelection();
	const auto Check = [&](TListViewStyle Style)
	{
		CHECK(List.GetStyle() == Style && List.GetColumns() == Columns && List.GetItems() == Items && List.GetGroups() == Groups &&
			List.GetCurrentSelection() == Selection && !List.GetGroupCollapsed("one") && List.GetGroupCollapsed("two"));
		const auto Enabled = NativeSendMessage(List.GetHandle(), LVM_ISGROUPVIEWENABLED, 0, 0);
		const auto Count = NativeSendMessage(List.GetHandle(), LVM_GETGROUPCOUNT, 0, 0);
		std::array<UINT, 2> States{};
		for (std::size_t I = 0; I < 2; ++I)
		{
			LVGROUP Group{ sizeof(Group) };
			Group.mask = LVGF_STATE;
			Group.stateMask = LVGS_COLLAPSED | LVGS_COLLAPSIBLE;
			const auto Read = NativeSendMessage(List.GetHandle(), LVM_GETGROUPINFO, I + 1, reinterpret_cast<LPARAM>(&Group));
			std::printf("LIST_VIEW_PROFILE_NATIVE style=%d group=%zu enabled=%lld count=%lld read=%lld state=%u\n", static_cast<int>(Style), I,
				static_cast<long long>(Enabled), static_cast<long long>(Count), static_cast<long long>(Read), Group.state);
			CHECK(Read == static_cast<LRESULT>(I + 1));
			States[I] = Group.state;
		}
		CHECK(Enabled == TRUE && Count == 2 && States[0] == LVGS_COLLAPSIBLE && States[1] == (LVGS_COLLAPSIBLE | LVGS_COLLAPSED));
		if (Failures)
			throw TScenarioFailure{};
	};
	Check(TListViewStyle::Report);
	List.SetStyle(TListViewStyle::Icon);
	Check(TListViewStyle::Icon);
	const auto Captured = CaptureForm(*F.Form);
	const auto Document = ReadForm(WriteForm(Captured.GetDocument(), ListCatalog()), ListCatalog());
	CHECK(Document == Captured.GetDocument());
	auto Loaded = LoadForm(F.Lease.Ui(), Document);
	Loaded.GetRoot().Visible = false;
	Loaded.GetRoot().Realize();
	TListView* Reload = nullptr;
	for (std::size_t I = 0; I < Loaded.GetRoot().GetComponentCount(); ++I)
		if (auto* Candidate = dynamic_cast<TListView*>(&Loaded.GetRoot().GetComponent(I)))
			Reload = Candidate;
	CHECK(Reload && Reload->GetStyle() == TListViewStyle::Icon && Reload->GetColumns() == Columns && Reload->GetItems() == Items &&
		Reload->GetGroups() == Groups && Reload->GetGroupCollapsed("two"));
	List.SetStyle(TListViewStyle::Report);
	Check(TListViewStyle::Report);
	auto& Empty = F.Add<TListView>(TListViewStyle::Icon);
	CHECK(!Empty.GetColumns().GetCount());
	Empty.SetItems(TListItemCollection(std::array{ TListViewItem{ "empty-column", L"No visible cell", "", {} } }));
	Empty.SetStyle(TListViewStyle::Report);
	Empty.Realize();
	const auto Header = reinterpret_cast<HWND>(NativeSendMessage(Empty.GetHandle(), LVM_GETHEADER, 0, 0));
	CHECK(!Empty.GetColumns().GetCount() && NativeSendMessage(Header, HDM_GETITEMCOUNT, 0, 0) == 0 &&
		NativeSendMessage(Empty.GetHandle(), LVM_GETITEMCOUNT, 0, 0) == 1);
	for (const auto Style : { TListViewStyle::Report, TListViewStyle::Icon })
	{
		Empty.SetStyle(Style);
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				Empty.SetItems(TListItemCollection(std::array{ TListViewItem{ "invalid", L"Invalid", "", {}, { L"Outside columns" } } }));
			}));
	}
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	std::puts(
		"LIST_VIEW_PROFILE populated_aba=1 collections=1 selection=1 caret=1 collapse=1 icon_native_groups=1 document_roundtrip=1 zero_columns=1 structural_subitems=1");
}

LRESULT CALLBACK CountListImageInstalls(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR, DWORD_PTR Data)
{
	if (M == LVM_SETIMAGELIST)
		++*reinterpret_cast<int*>(Data);
	return DefSubclassProc(W, M, A, B);
}

struct TColumnMessages
{
	int Inserts{}, Deletes{}, LastInsert{ -1 }, LastDelete{ -1 }, Updates{}, Widths{}, Rows{};

	static LRESULT CALLBACK Observe(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR, DWORD_PTR Data)
	{
		auto& Seen = *reinterpret_cast<TColumnMessages*>(Data);
		switch (M)
		{
			case LVM_INSERTCOLUMNW:
				++Seen.Inserts;
				Seen.LastInsert = static_cast<int>(A);
				break;
			case LVM_DELETECOLUMN:
				++Seen.Deletes;
				Seen.LastDelete = static_cast<int>(A);
				break;
			case LVM_SETCOLUMNWIDTH:
				++Seen.Widths;
				break;
			case LVM_SETCOLUMNW:
				++Seen.Updates;
				if (reinterpret_cast<LVCOLUMNW*>(B)->mask & LVCF_WIDTH)
					++Seen.Widths;
				break;
			case LVM_SETITEMCOUNT:
			case LVM_DELETEALLITEMS:
			case LVM_SETITEMSTATE:
			case LVM_SETITEMW:
				++Seen.Rows;
				break;
		}
		return DefSubclassProc(W, M, A, B);
	}
};

void CheckColumnChanges(TListView& List)
{
	std::vector<TListViewColumn> Columns{ { L"Name", 70 }, { L"First", 40 }, { L"Second", 80 }, { L"Last", 60 } };
	List.SetColumns(TListColumnCollection(Columns));
	if (!List.GetOwnerData())
		List.SetItems(TListItemCollection(std::array{ TListViewItem{ "row", L"R", "", {}, { L"One", L"Two" } } }));
	List.SetColumnPixelWidth(2, 91);
	Columns[2] = List.GetColumns().Get(2);
	List.SetColumnOrder(std::array{ 0, 3, 1, 2 });
	const HWND Window = List.GetHandle(), Header = ListView_GetHeader(Window);
	TColumnMessages Seen;
	CHECK(SetWindowSubclass(Window, TColumnMessages::Observe, 72, reinterpret_cast<DWORD_PTR>(&Seen)));
	// A native header can supply format bits outside the column model.
	HDITEMW Item{};
	Item.mask = HDI_FORMAT;
	CHECK(Header_GetItem(Header, 1, &Item));
	Item.fmt |= HDF_BITMAP_ON_RIGHT;
	const auto Procedure = reinterpret_cast<WNDPROC>(GetClassLongPtrW(Header, GCLP_WNDPROC));
	CHECK(CallWindowProcW(Procedure, Header, HDM_SETITEMW, 1, reinterpret_cast<LPARAM>(&Item)));
	Columns[1].SortIndicator = TListSortIndicator::Ascending;
	List.SetColumns(TListColumnCollection(Columns));
	CHECK(Header_GetItem(Header, 1, &Item) && (Item.fmt & HDF_SORTUP) && (Item.fmt & HDF_BITMAP_ON_RIGHT));
	CHECK(!Seen.Inserts && !Seen.Deletes && !Seen.Widths && !Seen.Rows && !Seen.Updates);
	Columns[1].Text = L"Renamed";
	Columns[1].Alignment = THeaderAlignment::Center;
	List.SetColumns(TListColumnCollection(Columns));
	wchar_t Caption[16]{};
	Item.mask |= HDI_TEXT;
	Item.pszText = Caption;
	Item.cchTextMax = 16;
	CHECK(Header_GetItem(Header, 1, &Item) && std::wstring_view(Caption) == L"Renamed" && (Item.fmt & HDF_SORTUP) &&
		(Item.fmt & HDF_JUSTIFYMASK) == HDF_CENTER && (Item.fmt & HDF_BITMAP_ON_RIGHT));
	CHECK(!Seen.Inserts && !Seen.Deletes && !Seen.Widths && !Seen.Rows && Seen.Updates == 1);
	const auto CheckCells = [&]
	{
		if (List.GetOwnerData())
			return;
		wchar_t Text[16]{};
		ListView_GetItemText(Window, 0, 1, Text, 16);
		CHECK(std::wstring_view(Text) == L"One");
		ListView_GetItemText(Window, 0, 2, Text, 16);
		CHECK(std::wstring_view(Text) == L"Two");
	};
	const auto Hidden = Columns[1];
	Columns.erase(Columns.begin() + 1);
	List.SetColumns(TListColumnCollection(Columns));
	CHECK(Seen.Deletes == 1 && Seen.LastDelete == 1 && !Seen.Inserts && !Seen.Rows);
	CHECK(List.GetColumnPixelWidth(1) == 91 && List.GetColumnOrder() == std::vector<int>({ 0, 2, 1 }) && Header_OrderToIndex(Header, 1) == 2);
	CheckCells();
	Columns.insert(Columns.begin() + 1, Hidden);
	List.SetColumns(TListColumnCollection(Columns));
	CHECK(Seen.Inserts == 1 && Seen.LastInsert == 1 && Seen.Deletes == 1 && !Seen.Rows);
	CHECK(List.GetColumnPixelWidth(2) == 91 && List.GetColumnOrder() == std::vector<int>({ 0, 1, 3, 2 }) && Header_OrderToIndex(Header, 2) == 3);
	CheckCells();
	CHECK(RemoveWindowSubclass(Window, TColumnMessages::Observe, 72));
}

void CheckStoredSelectionDuringImageChange(TListView& List, TImageList& Images)
{
	List.SetSmallImages(TComponentRef<TImageList>(Images));
	List.SetSelectedRows(std::array{ 0 });
	List.SetFocusedRow(0);
	const HWND Window = List.GetHandle();

	struct TChange
	{
		TImageList& Images;
		bool Appended = false;

		static LRESULT CALLBACK OnState(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
		{
			const auto Result = DefSubclassProc(Window, Message, W, L);
			auto& Change = *reinterpret_cast<TChange*>(Data);
			if ((Message == LVM_SETITEMSTATE || Message == LVM_SETITEMINDEXSTATE) && !std::exchange(Change.Appended, true))
				Change.Images.AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON");
			return Result;
		}
	} Change{ Images };

	CHECK(SetWindowSubclass(Window, TChange::OnState, 1, reinterpret_cast<DWORD_PTR>(&Change)));
	List.SetSelectedRows(std::array{ 1 });
	CHECK(RemoveWindowSubclass(Window, TChange::OnState, 1));
	CHECK(Change.Appended && List.GetSelectedRows() == std::vector<int>{ 1 } && ListView_GetNextItem(Window, -1, LVNI_SELECTED) == 1);
	CHECK(List.GetFocusedRow() == 0 && ListView_GetNextItem(Window, -1, LVNI_FOCUSED) == 0);
}

void VirtualSelectionRanges()
{
	using V = Detail::TListViewAccessibilityAccess;
	TFixture F;
	auto& List = F.Add<TListView>();
	List.SetOwnerData(true);
	List.SetMultiSelect(true);
	List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 120 } }));
	constexpr int Count = 100000;
	List.SetItemCount(Count);
	F.Realize();
	int Changes = 0;
	List.GetOnRowSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&, int First, int Last, bool Selected)
		{
			if (++Changes == 1)
			{
				CHECK(Selected && First == 0 && Last == Count - 1);
				CHECK(V::SelectedRanges(List).size() == 1);
			}
		});
	const auto Notify = [&](int First, int Last, bool Selected)
	{
		NMLVODSTATECHANGE Range{};
		Range.hdr = { List.GetHandle(), static_cast<UINT_PTR>(GetDlgCtrlID(List.GetHandle())), LVN_ODSTATECHANGED };
		Range.iFrom = First;
		Range.iTo = Last;
		Range.uNewState = Selected ? LVIS_SELECTED : 0;
		Range.uOldState = Selected ? 0 : LVIS_SELECTED;
		NativeSendMessage(F.Form->GetHandle(), WM_NOTIFY, Range.hdr.idFrom, reinterpret_cast<LPARAM>(&Range));
	};
	Notify(0, Count - 1, true);
	CHECK(Changes == 1);
	Notify(15, 15, false);
	CHECK(V::SelectedRanges(List).size() == 2 && !V::Selected(List, 15));
	const auto Rows = List.GetSelectedRows();
	CHECK(Rows.size() == Count - 1 && Rows.front() == 0 && Rows.back() == Count - 1 && std::ranges::is_sorted(Rows));
	CHECK(std::ranges::find(Rows, 15) == Rows.end());
	Notify(15, 15, true);
	CHECK(V::SelectedRanges(List).size() == 1);
	if (Failures)
		throw TScenarioFailure{};
	List.RecreateHandle();
	CHECK(ListView_GetSelectedCount(List.GetHandle()) == Count);
	List.SetItemCount(19);
	List.SetItemCount(Count);
	List.RecreateHandle();
	CHECK(V::SelectedRanges(List).size() == 1 && ListView_GetSelectedCount(List.GetHandle()) == 19);
	const auto Restored = List.GetSelectedRows();
	CHECK(Restored.size() == 19 && Restored.back() == 18 && !V::Selected(List, 19));
	List.SetSelectedRows(std::array{ 18, 17, 16, 15, 2, 1, 0 });
	CHECK((List.GetSelectedRows() == std::vector<int>{ 0, 1, 2, 15, 16, 17, 18 }));
	CHECK(V::SelectedRanges(List).size() == 2 && Changes == 3);
	List.SetMultiSelect(false);
	int Events = 0;
	List.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Events;
		});
	const HWND Window = List.GetHandle();
	const auto SetState = [&](int Row, UINT State, UINT Mask)
	{
		LVITEMW Item{};
		Item.state = State;
		Item.stateMask = Mask;
		CHECK(NativeSendMessage(Window, LVM_SETITEMSTATE, static_cast<WPARAM>(Row), reinterpret_cast<LPARAM>(&Item)));
		const int Selected = ListView_GetNextItem(Window, -1, LVNI_SELECTED);
		CHECK(List.GetSelectedRows() == (Selected >= 0 ? std::vector<int>{ Selected } : std::vector<int>{}));
		CHECK(List.GetFocusedRow() == ListView_GetNextItem(Window, -1, LVNI_FOCUSED));
	};
	for (UINT Mask : { LVIS_SELECTED, LVIS_SELECTED | LVIS_FOCUSED })
	{
		List.SetSelectedRows(std::array{ 4 });
		List.SetFocusedRow(4);
		SetState(-1, 0, Mask);
		CHECK(List.GetSelectedRows().empty() && !V::Selected(List, 4));
		SetState(5, LVIS_SELECTED, LVIS_SELECTED);
		SetState(6, LVIS_SELECTED, LVIS_SELECTED);
		SetState(6, 0, LVIS_SELECTED);
	}
	CHECK(Changes == 3 && Events == 0);
}

void LiveReportList()
{
	VirtualSelectionRanges();
	TFixture F;
	F.Form->Name = "LiveReportForm";
	auto& List = F.Add<TListView>();
	List.Name = "Report";
	List.SetOwnerData(true);
	List.SetMultiSelect(true);
	List.SetAllowColumnReorder(true);
	List.SetHideSelection(true);
	List.SetLabelTips(true);
	std::vector<TListViewColumn> Columns(50, { L"Value", 64 });
	Columns[1].Alignment = THeaderAlignment::Right;
	Columns[1].SortIndicator = TListSortIndicator::Descending;
	List.SetColumns(TListColumnCollection(Columns));
	List.SetItemCount(2000);
	auto& Stored = F.Add<TListView>();
	Stored.Name = "Flags";
	Stored.ReadOnly = false;
	Stored.SetCheckBoxes(true);
	Stored.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Value", 100 } }));
	Stored.SetItems(TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha" }, TListViewItem{ "b", L"Beta" } }));
	int CheckEvents = 0;
	const auto CountCheck = [&](TComponent&, int, bool)
	{
		++CheckEvents;
	};
	Stored.GetOnItemChecked().BindRuntime(*F.Form, CountCheck);
	CHECK(!Stored.HandleAllocated());
	Stored.SetItemChecked(1, true);
	F.Realize();
	const auto CheckFlags = [&]
	{
		CHECK(!Stored.GetItemChecked(0) && Stored.GetItemChecked(1));
		CHECK(ListView_GetItemState(Stored.GetHandle(), 0, LVIS_STATEIMAGEMASK) == INDEXTOSTATEIMAGEMASK(1));
		CHECK(ListView_GetItemState(Stored.GetHandle(), 1, LVIS_STATEIMAGEMASK) == INDEXTOSTATEIMAGEMASK(2));
		CHECK(CheckEvents == 1);
	};
	CheckFlags();
	Stored.RecreateHandle();
	CheckFlags();
	CHECK(GetWindowLongPtrW(Stored.GetHandle(), GWL_STYLE) & LVS_EDITLABELS);
	Stored.SetCheckBoxes(false);
	Stored.SetCheckBoxes(true);
	CheckFlags();
	const HWND Window = List.GetHandle();
	CHECK(Window && (GetWindowLongPtrW(Window, GWL_STYLE) & LVS_OWNERDATA));
	CHECK(ListView_GetItemCount(Window) == 2000 && !List.GetItems().GetCount());
	CHECK((ListView_GetExtendedListViewStyle(Window) & (LVS_EX_LABELTIP | LVS_EX_HEADERDRAGDROP)) == (LVS_EX_LABELTIP | LVS_EX_HEADERDRAGDROP));
	CHECK(!(GetWindowLongPtrW(Window, GWL_STYLE) & LVS_SHOWSELALWAYS));
	RECT Framed{}, Borderless{};
	CHECK(GetClientRect(Window, &Framed) && List.BorderStyle == TBorderStyle::Single);
	List.BorderStyle = TBorderStyle::None;
	CHECK(List.GetHandle() == Window && !(GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_CLIENTEDGE));
	CHECK(GetClientRect(Window, &Borderless) && Borderless.right > Framed.right && Borderless.bottom > Framed.bottom);
	Stored.GetOnItemChecked().Clear();
	const auto Document = CaptureForm(*F.Form).GetDocument();
	const auto Reloaded = ReadForm(WriteForm(Document, ListCatalog()), ListCatalog());
	CHECK(Reloaded == Document);
	auto Loaded = LoadForm(F.Lease.Ui(), Reloaded);
	auto& Copy = dynamic_cast<TListView&>(Loaded.GetRoot().GetComponent(0));
	CHECK(Copy.GetOwnerData() && Copy.GetItemCount() == 0 && Copy.GetColumns() == List.GetColumns());
	CHECK(Copy.BorderStyle == TBorderStyle::None);
	auto& Images = F.Form->Create<TImageList>();
	List.SetSmallImages(TComponentRef<TImageList>(Images));
	const auto Small = ListView_GetImageList(Window, LVSIL_SMALL);
	const auto HighDpi = Images.AcquireNativeView(TDpi(192));
	int Installs = 0;
	CHECK(SetWindowSubclass(Window, CountListImageInstalls, 1, reinterpret_cast<DWORD_PTR>(&Installs)));
	Images.AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON");
	RemoveWindowSubclass(Window, CountListImageInstalls, 1);
	CHECK(Installs == 0 && ListView_GetImageList(Window, LVSIL_SMALL) == Small);
	CHECK(ImageList_GetImageCount(Small) == 1 && ImageList_GetImageCount(HighDpi.GetHandle()) == 1);
	CheckStoredSelectionDuringImageChange(Stored, Images);
	CHECK(Copy.GetHideSelection() && Copy.GetLabelTips() && Copy.GetAllowColumnReorder());
	const auto& LoadedStored = dynamic_cast<TListView&>(Loaded.GetRoot().GetComponent(1));
	CHECK(LoadedStored.GetCheckBoxes() && !LoadedStored.ReadOnly);
	List.GetOnData().BindRuntime(*F.Form,
		[](TComponent&, TListDataArgs& A)
		{
			if (A.Row == 1999 && A.Column == 49 && A.Text.size() >= 2)
			{
				A.Text[0] = L'Z';
				A.Text[1] = 0;
			}
		});
	List.GetOnDataFind().BindRuntime(*F.Form,
		[](TComponent&, TListFindArgs& A)
		{
			if (A.StartRow == 1 && A.Prefix == L"Z" && A.Wrap)
				A.Result = 1999;
		});
	const auto Notify = [&](auto& N, UINT Code)
	{
		N.hdr = { Window, static_cast<UINT_PTR>(GetDlgCtrlID(Window)), Code };
		return NativeSendMessage(F.Form->GetHandle(), WM_NOTIFY, N.hdr.idFrom, reinterpret_cast<LPARAM>(&N));
	};
	wchar_t Buffer[8]{};
	NMLVDISPINFOW Data{};
	Data.item.mask = LVIF_TEXT;
	Data.item.iItem = 1999;
	Data.item.iSubItem = 49;
	Data.item.pszText = Buffer;
	Data.item.cchTextMax = 8;
	Notify(Data, LVN_GETDISPINFOW);
	CHECK(std::wstring_view(Buffer) == L"Z");
	NMLVFINDITEMW Find{};
	Find.iStart = 1;
	Find.lvfi.flags = LVFI_STRING | LVFI_WRAP;
	Find.lvfi.psz = L"Z";
	CHECK(Notify(Find, LVN_ODFINDITEMW) == 1999);
	int HintLast = -1;
	List.GetOnDataHint().BindRuntime(*F.Form,
		[&](TComponent&, int First, int Last)
		{
			if (First == 10)
				HintLast = Last;
		});
	NMLVCACHEHINT Hint{};
	Hint.iFrom = 10;
	Hint.iTo = 19;
	Notify(Hint, LVN_ODCACHEHINT);
	CHECK(HintLast == 19);
	List.SetSelectedRows(std::array{ 2, 5 });
	List.SetFocusedRow(3);
	CHECK(ListView_GetSelectedCount(Window) == 2 && ListView_GetNextItem(Window, -1, LVNI_FOCUSED) == 3);
	int ChangedLast = -1;
	List.GetOnRowSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&, int First, int Last, bool Selected)
		{
			if (First == 6 && Selected)
				ChangedLast = Last;
		});
	NMLVODSTATECHANGE Range{};
	Range.iFrom = 6;
	Range.iTo = 9;
	Range.uNewState = LVIS_SELECTED;
	Notify(Range, LVN_ODSTATECHANGED);
	CHECK(ChangedLast == 9 && List.GetSelectedRows().size() == 6);
	List.SetItemCount(1500);
	List.UpdateItems(3, 8);
	List.UpdateAll();
	List.EnsureVisible(3);
	CHECK(List.GetHandle() == Window && ListView_GetItemCount(Window) == 1500);
	auto Order = List.GetColumnOrder();
	std::swap(Order[1], Order[2]);
	List.SetColumnOrder(Order);
	CHECK(Header_OrderToIndex(ListView_GetHeader(Window), 1) == 2 && List.GetColumnOrder() == Order);
	bool CancelReorder = true;
	int Reordering = 0, Dragged = 0;
	List.GetOnColumnReordering().BindRuntime(*F.Form,
		[&](TComponent&, TListColumnReorder& Event)
		{
			CHECK(Event.Column == 2 && Event.OldDisplayIndex == 1 && Event.NewDisplayIndex == 2);
			++Reordering;
			Event.Cancel = CancelReorder;
		});
	List.GetOnColumnDragged().BindRuntime(*F.Form,
		[&](TComponent&, int Column)
		{
			CHECK(Column == 2);
			++Dragged;
		});
	HDITEMW Move{};
	Move.mask = HDI_ORDER;
	Move.iOrder = 2;
	NMHEADERW Drag{};
	Drag.hdr = { ListView_GetHeader(Window), 0, HDN_ENDDRAG };
	Drag.iItem = 2;
	Drag.pitem = &Move;
	const auto EndDrag = [&]
	{
		return NativeSendMessage(Window, WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&Drag));
	};
	CHECK(EndDrag() == TRUE && Reordering == 1 && Dragged == 0 && List.GetColumnOrder() == Order);
	CancelReorder = false;
	CHECK(EndDrag() == FALSE && Reordering == 2);
	// Complete the hidden header's accepted move and its enclosing input dispatch.
	std::swap(Order[1], Order[2]);
	List.SetColumnOrder(Order);
	NativeSendMessage(Drag.hdr.hwndFrom, WM_MOUSEMOVE, 0, 0);
	CHECK(Dragged == 1 && List.GetColumnOrder() == Order);
	HDITEMW Header{};
	Header.mask = HDI_FORMAT;
	CHECK(Header_GetItem(ListView_GetHeader(Window), 1, &Header));
	CHECK((Header.fmt & HDF_JUSTIFYMASK) == HDF_RIGHT && (Header.fmt & HDF_SORTDOWN) && List.GetColumnWidth(1) == 64);
	Stored.GetOnItemChecked().BindRuntime(*F.Form, CountCheck);
	Stored.SetItemChecked(0, true);
	CHECK(CheckEvents == 2 && Stored.GetItemChecked(0) && ListView_GetCheckState(Stored.GetHandle(), 0));
	Stored.SetFocusedRow(0);
	NativeSendMessage(Stored.GetHandle(), WM_KEYDOWN, VK_SPACE, 0);
	NativeSendMessage(Stored.GetHandle(), WM_KEYUP, VK_SPACE, 0);
	CHECK(CheckEvents == 3 && !Stored.GetItemChecked(0) && !ListView_GetCheckState(Stored.GetHandle(), 0));
	int SizedColumn = -1, ReportedWidth = -1;
	Stored.GetOnColumnWidthChanged().BindRuntime(*F.Form,
		[&](TComponent&, int Column, int Width)
		{
			SizedColumn = Column;
			ReportedWidth = Width;
		});
	const HWND StoredHeader = ListView_GetHeader(Stored.GetHandle());
	Stored.SetColumnWidth(0, 76);
	const auto Dpi = *Stored.GetWindowDpi();
	CHECK(Stored.GetColumnWidth(0) == 76 && Stored.GetColumnPixelWidth(0) == LogicalToPixels(TLogicalSize{ 76, 0 }, Dpi).Width);
	Stored.SetColumnPixelWidth(0, 83);
	CHECK(Stored.GetColumnPixelWidth(0) == 83 && ListView_GetColumnWidth(Stored.GetHandle(), 0) == 83);
	CHECK(Stored.GetColumns().Get(0).Width == PixelsToLogical(TPixelSize{ 83, 0 }, Dpi).Width);
	CHECK(SizedColumn == -1 && ListView_GetHeader(Stored.GetHandle()) == StoredHeader);

	RECT Cell{};
	CHECK(Header_GetItemRect(StoredHeader, 0, &Cell));
	const auto Y = (Cell.top + Cell.bottom) / 2;
	NativeSendMessage(StoredHeader, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Cell.right - 1, Y));
	NativeSendMessage(StoredHeader, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Cell.right + 12, Y));
	NativeSendMessage(StoredHeader, WM_LBUTTONUP, 0, MAKELPARAM(Cell.right + 12, Y));
	CHECK(SizedColumn == 0 && Stored.GetColumnPixelWidth(0) > 83);
	CHECK(ReportedWidth == PixelsToLogical(TPixelSize{ Stored.GetColumnPixelWidth(0), 0 }, Dpi).Width &&
		Stored.GetColumns().Get(0).Width == ReportedWidth);
	SizedColumn = -1;
	CHECK(Header_GetItemRect(StoredHeader, 0, &Cell));
	NativeSendMessage(StoredHeader, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(Cell.right - 1, (Cell.top + Cell.bottom) / 2));
	CHECK(SizedColumn == 0 && ReportedWidth == Stored.GetColumnWidth(0));
	CHECK(Stored.GetColumns().Get(0).Width == ReportedWidth);
	auto& Menu = F.Form->Create<TContextMenu>();
	Menu.AddItem(TMenuItemKind::Command).Caption = L"Inspect";
	List.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	const HWND HeaderWindow = ListView_GetHeader(Window);
	NMHDR RightClick{ HeaderWindow, static_cast<UINT_PTR>(GetDlgCtrlID(HeaderWindow)), NM_RCLICK };
	const auto NotifyRightClick = [&]
	{
		return NativeSendMessage(Window, WM_NOTIFY, RightClick.idFrom, reinterpret_cast<LPARAM>(&RightClick));
	};
	// NM_RCLICK carries no point. Position the hidden header under the last message's coordinates.
	const DWORD Position = GetMessagePos();
	POINT Point{ static_cast<short>(LOWORD(Position)), static_cast<short>(HIWORD(Position)) };
	ScreenToClient(Window, &Point);
	RECT Original{};
	CHECK(GetWindowRect(HeaderWindow, &Original));
	MapWindowPoints(nullptr, Window, reinterpret_cast<POINT*>(&Original), 2);
	const auto MoveHeader = [&](int X, int Y)
	{
		CHECK(SetWindowPos(HeaderWindow, nullptr, X, Y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
	};
	MoveHeader(Point.x - 8, Point.y - 5);
	CHECK(NotifyRightClick() == FALSE);
	int HeaderColumn = -1;
	List.GetOnColumnRightClick().BindRuntime(*F.Form,
		[&](TComponent&, int Column, TPixelPoint Screen)
		{
			HeaderColumn = Column;
			CHECK((Screen == TPixelPoint{ static_cast<short>(LOWORD(Position)), static_cast<short>(HIWORD(Position)) }));
		});
	CHECK(NotifyRightClick() == TRUE && HeaderColumn == 0);
	HeaderColumn = -1;
	MoveHeader(Point.x + 5, Point.y);
	CHECK(NotifyRightClick() == FALSE && HeaderColumn == -1);
	MoveHeader(Original.left, Original.top);
	int Context = -1;
	Menu.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			Context = List.GetContextRow();
			List.SetContextMenu({});
		});
	SetFocus(Window);
	NativeSendMessage(Window, WM_KEYUP, VK_APPS, 0);
	CHECK(Context == 3);
	CheckColumnChanges(List);
	CheckColumnChanges(Stored);
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}
