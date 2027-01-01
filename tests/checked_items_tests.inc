int CheckedItemEdits()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Rows = Root.Create<TCheckListBox>();
	Rows.Parent = &Root;
	std::vector<std::wstring_view> Duplicates(40, L"Same");
	Rows.SetItems(Duplicates, { 12 }, { 9 }, { 10 }, { 12 });
	Rows.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 260 });
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto W = Rows.GetHandle();
	CHECK(W && NativeSendMessage(W, LB_SETTOPINDEX, 8, 0) == 0);
	const auto Before = Detail::TListBoxAccessibilityAccess::Parts(Rows)[8];

	struct TEdits
	{
		int Resets = 0, Inserts = 0, Deletes = 0;
	} Edits;

	const auto Track = [](HWND Window, UINT M, WPARAM WP, LPARAM LP, UINT_PTR, DWORD_PTR Data) -> LRESULT
	{
		auto& Calls = *reinterpret_cast<TEdits*>(Data);
		Calls.Resets += M == LB_RESETCONTENT;
		Calls.Inserts += M == LB_INSERTSTRING;
		Calls.Deletes += M == LB_DELETESTRING;
		return DefSubclassProc(Window, M, WP, LP);
	};
	CHECK(SetWindowSubclass(W, Track, 1, reinterpret_cast<DWORD_PTR>(&Edits)));
	Rows.InsertItem(2, L"Same");
	CHECK(Rows.GetSelectedIndex() == 13 && Rows.GetCurrentIndex() == 13 && Rows.GetDisabledIndices().Contains(13));
	CHECK(Rows.GetGrayedIndices().Contains(11) && Rows.GetCheckedIndices().Contains(10));
	CHECK(NativeSendMessage(W, LB_GETTOPINDEX, 0, 0) == 9 && Detail::TListBoxAccessibilityAccess::Parts(Rows)[9] == Before);
	Rows.MoveItem(13, 14);
	CHECK(Rows.GetCurrentIndex() == 14 && NativeSendMessage(W, LB_GETCURSEL, 0, 0) == 14);
	Rows.DeleteItem(2);
	CHECK(NativeSendMessage(W, LB_GETTOPINDEX, 0, 0) == 8 && NativeSendMessage(W, LB_GETCURSEL, 0, 0) == 13);
	CHECK(Edits.Resets == 0 && Edits.Inserts == 2 && Edits.Deletes == 2);
	CHECK(RemoveWindowSubclass(W, Track, 1));
	RECT Row{}, Damage{};
	CHECK(NativeSendMessage(W, LB_GETITEMRECT, 13, reinterpret_cast<LPARAM>(&Row)) != LB_ERR);
	CHECK(ValidateRect(W, nullptr));
	Rows.SetDisabledIndices({});
	CHECK(GetUpdateRect(W, &Damage, FALSE) && EqualRect(&Damage, &Row));
	CHECK(ValidateRect(W, nullptr));
	NativeSendMessage(W, WM_KEYDOWN, VK_SPACE, 1);
	CHECK(Rows.GetCheckedIndices().Contains(13));
	CHECK(GetUpdateRect(W, &Damage, FALSE) && EqualRect(&Damage, &Row));
	return 0;
}

void CheckedItems()
{
	OnPrivateDesktop(CheckedItemEdits);
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& List = Root.Create<TCheckListBox>();
	List.Parent = &Root;
	auto& Group = Root.Create<TCheckGroup>();
	Group.Parent = &Root;
	const std::array<std::wstring_view, 3> Labels{ L"Same", L"Same", L"" };
	CHECK(!List.GetAllowGrayed() && Group.GetColumns() == 1);
	List.SetItems(Labels, { 0 }, { 1 }, { 2 }, { 2 });
	Group.SetItems(Labels, { 1 }, { 2 });
	Root.Realize();
	CHECK(!IsWindowVisible(Root.GetHandle()));
	CHECK((GetWindowLongPtrW(List.GetHandle(), GWL_STYLE) & (LBS_OWNERDRAWFIXED | LBS_HASSTRINGS)) == (LBS_OWNERDRAWFIXED | LBS_HASSTRINGS));
	CHECK(NativeSendMessage(List.GetHandle(), LB_GETITEMHEIGHT, 0, 0) > 0);
	const auto Normal = Detail::TFixedListRowMetrics::Measure(TDpi(96), 16, { 13, 13 });
	const auto Double = Detail::TFixedListRowMetrics::Measure(TDpi(192), 32, { 26, 26 });
	CHECK(Double.Height == 2 * Normal.Height && Double.Padding == 2 * Normal.Padding);
	const RECT SyntheticBounds{ 2, 2, 118, 2 + Normal.Height };
	CHECK(Normal.ArtworkBounds(SyntheticBounds).right < Normal.TextBounds(SyntheticBounds).left);
	TPaintedMemoryDc Picture(128, 80);
	const auto Fill = RGB(11, 22, 33);
	DRAWITEMSTRUCT Draw{};
	Draw.CtlType = ODT_LISTBOX;
	Draw.CtlID = List.GetControlId();
	Draw.hwndItem = List.GetHandle();
	Draw.hDC = Picture.Get();
	Draw.rcItem = { 2, 2, 118, 40 };
	Draw.itemAction = ODA_DRAWENTIRE;
	Draw.itemState = ODS_SELECTED | ODS_FOCUS;
	for (const UINT Item : { 1u, 2u, static_cast<UINT>(-1) })
	{
		Picture.Fill(Fill);
		Draw.itemID = Item;
		CHECK(NativeSendMessage(Root.GetHandle(), WM_DRAWITEM, Draw.CtlID, reinterpret_cast<LPARAM>(&Draw)) == TRUE);
		CHECK(Picture.Pixel(0, 0) == Fill && Picture.Pixel(114, 35) == GetSysColor(COLOR_HIGHLIGHT));
	}
	const auto Parts = Detail::TListBoxAccessibilityAccess::Parts(List);
	const auto Second = Parts[1];
	List.MoveItem(1, 0);
	Group.MoveItem(1, 0);
	CHECK(Detail::TListBoxAccessibilityAccess::Parts(List)[0] == Second);
	CHECK(List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 1 && List.GetCheckedIndices() == TIndexSet{ 0 });
	CHECK(Group.GetCheckedIndices() == TIndexSet{ 0 } && Group.GetDisabledIndices() == TIndexSet{ 2 });
	List.InsertItem(1, L"Inserted");
	Group.InsertItem(1, L"Inserted");
	CHECK(List.GetSelectedIndex() == 2 && List.GetGrayedIndices() == TIndexSet{ 3 } && Group.GetDisabledIndices() == TIndexSet{ 3 });
	List.DeleteItem(1);
	Group.DeleteItem(1);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			List.SetGrayedIndices({ 0 });
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Group.SetCheckedIndices({ 3 });
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Group.SetColumns(17);
		}));
	Group.SetColumns(2);
	List.SetAllowGrayed(true);
	CHECK(!IsWindowEnabled(GetDlgItem(Group.GetHandle(), 3)) && Group.GetComponentCount() == 0);
	CHECK(NativeSendMessage(GetDlgItem(Group.GetHandle(), 1), BM_GETCHECK, 0, 0) == BST_CHECKED);
	std::string Trace;
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			Trace += 'S';
		});
	List.GetOnClickCheck().BindRuntime(Root,
		[&](TComponent& Sender, int Row)
		{
			CHECK(&Sender == &List && Row == 0);
			Trace += 'T';
		});
	List.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			Trace += 'C';
		});
	const auto Click = [&](std::size_t Row, bool Glyph)
	{
		const HWND Window = List.GetHandle();
		RECT R{};
		CHECK(NativeSendMessage(Window, LB_GETITEMRECT, Row, reinterpret_cast<LPARAM>(&R)) != LB_ERR);
		const auto Point = MAKELPARAM(Glyph ? R.left + 1 : R.right - 2, (R.top + R.bottom) / 2);
		NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, Point);
		NativeSendMessage(Window, WM_LBUTTONUP, 0, Point);
	};
	Click(0, true);
	CHECK(Trace == "STC" && List.GetCurrentIndex() == 0 && List.GetCheckedIndices().GetCount() == 0);
	Trace.clear();
	NativeSendMessage(List.GetHandle(), WM_KEYDOWN, VK_SPACE, 1);
	CHECK(Trace == "T" && List.GetGrayedIndices().Contains(0));
	Trace.clear();
	Click(2, true);
	CHECK(Trace == "SC" && List.GetCurrentIndex() == 2 && List.GetGrayedIndices().Contains(2));
	Trace.clear();
	Click(1, false);
	CHECK(Trace == "SC" && List.GetCurrentIndex() == 1 && List.GetSelectedIndex() == 1);
	Group.GetOnItemClick().BindRuntime(Root,
		[&](TComponent& Sender, int Index)
		{
			CHECK(&Sender == &Group && Index == 0 && !Group.GetCheckedIndices().Contains(0));
			Trace += 'I';
		});
	Group.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			Trace += 'C';
		});
	Trace.clear();
	NativeSendMessage(GetDlgItem(Group.GetHandle(), 1), BM_CLICK, 0, 0);
	CHECK(Trace == "IC");
	Group.RecreateHandle();
	List.RecreateHandle();
	CHECK(Trace == "IC" && !IsWindowEnabled(GetDlgItem(Group.GetHandle(), 3)));
	CHECK(List.GetDisabledIndices().Contains(2) && List.GetGrayedIndices().Contains(0));
	static_cast<TListBox&>(List).SetItems(Labels);
	Group.SetItems(Labels);
	CHECK(!List.GetDisabledIndices().GetCount() && !List.GetGrayedIndices().GetCount() && !Group.GetDisabledIndices().GetCount());
	const TComponentRef<TCheckListBox> LiveList(List);
	Trace.clear();
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			Trace += 'S';
			Root.Erase(Sender);
		});
	Click(0, true);
	CHECK(!LiveList && Trace == "S");
	const TComponentRef<TCheckGroup> LiveGroup(Group);
	Group.GetOnItemClick().BindRuntime(Root,
		[&](TComponent& Sender, int)
		{
			Trace += 'I';
			Root.Erase(Sender);
		});
	NativeSendMessage(GetDlgItem(Group.GetHandle(), 1), BM_CLICK, 0, 0);
	CHECK(!LiveGroup && Trace == "SI");
	CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
}
