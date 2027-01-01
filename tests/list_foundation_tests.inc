TFormClassCatalog ListCatalog()
{
	const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TListView::StaticClass(),
		&TImageList::StaticClass() };
	return TFormClassCatalog(Types);
}

struct TListGroupUpdateObserver
{
	unsigned Inserts = 0, Deletes = 0, Sets = 0;
	HWND Window = nullptr;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TListGroupUpdateObserver*>(Data);
		if (M == LVM_INSERTGROUP)
			++S.Inserts;
		if (M == LVM_REMOVEGROUP || M == LVM_REMOVEALLGROUPS)
			++S.Deletes;
		if (M == LVM_SETGROUPINFO)
			++S.Sets;
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Message, Id);
			S.Window = nullptr;
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Attach(TListView& C)
	{
		Window = C.GetHandle();
		CHECK(SetWindowSubclass(Window, Message, 0x7E02, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TListGroupUpdateObserver()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Message, 0x7E02));
	}
};

void ListAccessibleMembership()
{
	using A = Detail::TListViewAccessibilityAccess;
	using Parts = Detail::TListAccessiblePartKind;
	TFixture F;
	auto& List = F.Add<TListView>();
	const TListColumnCollection Columns(std::array{ TListViewColumn{ L"one", 100 }, TListViewColumn{ L"two", 100 } });
	const TListItemCollection Items(std::array{ TListViewItem{ "a", L"A", "", {} }, TListViewItem{ "b", L"B", "", {} } });
	List.SetData(Columns, Items, {});
	const auto Initial = A::Members(List);
	CHECK(A::Header(List) && Initial->Items.size() == 2 && Initial->Columns.size() == 2 && Initial->Cells.size() == 4 && Initial->Parts.size() == 8);
	List.SetCurrentSelection({ { "b" }, "b", "b" });
	CHECK(A::Members(List) == Initial);
	List.SetItems(TListItemCollection(std::array{ TListViewItem{ "b", L"B changed", "", {} }, TListViewItem{ "a", L"A", "", {} } }));
	const auto Reordered = A::Members(List);
	CHECK(Reordered->Items[0] == Initial->Items[1] && Reordered->Items[1] == Initial->Items[0] && Reordered->Cells[0] == Initial->Cells[2] &&
		Reordered->Cells[2] == Initial->Cells[0]);
	CHECK(Reordered->Parts.at(Reordered->Cells[0]).Kind == Parts::Cell && Reordered->Parts.at(Reordered->Cells[0]).Index == 0 &&
		Reordered->Parts.at(Reordered->Cells[0]).Column == 0);
	List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"renamed", 120 } }));
	const auto Narrow = A::Members(List);
	CHECK(Narrow->Columns[0] == Initial->Columns[0] && !Narrow->Parts.contains(Initial->Columns[1]) && !Narrow->Parts.contains(Initial->Cells[1]) &&
		!Narrow->Parts.contains(Initial->Cells[3]));
	List.SetColumns(Columns);
	const auto Wide = A::Members(List);
	CHECK(Wide->Columns[0] == Initial->Columns[0] && Wide->Columns[1] != Initial->Columns[1]);
	List.SetStyle(TListViewStyle::Icon);
	const auto Icon = A::Members(List);
	CHECK(!Icon->Report && Icon->Cells.empty() && Icon->Items == Wide->Items);
	List.SetStyle(TListViewStyle::Report);
	const auto Report = A::Members(List);
	CHECK(Report->Report && Report->Items == Wide->Items);
	for (const auto Part : Wide->Cells)
		CHECK(!Report->Parts.contains(Part));
	List.SetItems(TListItemCollection(std::array{ TListViewItem{ "b", L"B", "", {} } }));
	List.SetItems(Items);
	const auto Refilled = A::Members(List);
	CHECK(Refilled->Items[0] != Initial->Items[0] && Refilled->Items[1] == Initial->Items[1]);
	const auto Before = Detail::TAccessibilityAccess::NewPartId(List);
	for (unsigned I = 0; I < 8; ++I)
		CHECK(A::Members(List) == Refilled && A::Header(List));
	CHECK(Detail::TAccessibilityAccess::NewPartId(List) == Before + 1 && !List.HandleAllocated() && !Detail::TAccessibilityAccess::Peer(List));
	std::puts(
		"ACCESSIBILITY_LIST_MEMBERS prepared=1 reorder=1 positional_columns=1 truncate_nonreuse=1 icon_retires_cells=1 row_incarnation=1 query_no_ids=1 no_native=1");
}

struct TListAnchorObserver
{
	HWND Window = nullptr;
	unsigned Ensures = 0, Scrolls = 0, DisabledGeometry = 0;
	bool RedrawOff = false, FailEnsure = false;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& O = *reinterpret_cast<TListAnchorObserver*>(Data);
		if (M == WM_SETREDRAW)
			O.RedrawOff = A == FALSE;
		if (M == LVM_ENSUREVISIBLE)
		{
			++O.Ensures;
			if (O.RedrawOff)
				++O.DisabledGeometry;
			if (O.FailEnsure)
			{
				O.FailEnsure = false;
				return FALSE;
			}
		}
		if (M == LVM_SCROLL)
		{
			++O.Scrolls;
			if (O.RedrawOff)
				++O.DisabledGeometry;
		}
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Message, Id);
			O.Window = nullptr;
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Attach(TListView& List)
	{
		Window = List.GetHandle();
		CHECK(SetWindowSubclass(Window, Message, 0x7E03, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TListAnchorObserver()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Message, 0x7E03));
	}
};
