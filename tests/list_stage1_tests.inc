void VirtualListLabelEditing()
{
	TFixture F;
	auto& List = F.Add<TListView>();
	List.OwnerData = true;
	List.ReadOnly = false;
	std::wstring Label = L"Second";
	List.GetOnData().BindRuntime(*F.Form,
		[&](TComponent&, TListDataArgs& A)
		{
			if (!A.Text.empty())
				wcsncpy_s(A.Text.data(), A.Text.size(), A.Row ? Label.c_str() : L"First", _TRUNCATE);
		});
	List.SetItemCount(2);
	F.Form->Show(SW_SHOWNORMAL);
	List.SetSelectedRows(std::array{ 1 });
	List.SetFocusedRow(1);
	CHECK(!List.BeginLabelEdit(1));
	int Begins = 0, Ends = 0;
	List.GetOnEditing().BindRuntime(*F.Form,
		[&](TComponent&, TListLabelEdit& Edit)
		{
			CHECK(Edit.Row == 1 && Edit.Key.empty() && Edit.Text == Label);
			++Begins;
		});
	List.GetOnEdited().BindRuntime(*F.Form,
		[&](TComponent&, TListLabelEdit& Edit)
		{
			CHECK(Edit.Row == 1 && Edit.Key.empty());
			++Ends;
			Edit.Allow = Edit.Text != L"reject";
			if (Edit.Allow)
				Label = Edit.Text + L" accepted";
		});
	const auto Window = List.GetHandle();
	const auto Peer = Detail::TAccessibilityAccess::Create(List);
	const auto Row = Detail::TListViewAccessibilityAccess::VirtualPart(List, 1);
	const auto Start = [&](const wchar_t* Draft)
	{
		NativeSendMessage(Window, WM_KEYDOWN, VK_F2, 1);
		const auto Editor = ListView_GetEditControl(Window);
		CHECK(Editor);
		if (!Editor)
			throw TScenarioFailure{};
		wchar_t Value[64]{};
		GetWindowTextW(Editor, Value, 64);
		CHECK(Value == Label);
		SetWindowTextW(Editor, Draft);
		return Editor;
	};
	NativeSendMessage(Start(L"Change"), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(Begins == 1 && Ends == 1 && Label == L"Change accepted" && Peer->Read(Row).Name == Label);
	NativeSendMessage(Start(L"cancel"), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(Begins == 2 && Ends == 1 && Label == L"Change accepted");
	Start(L"reject");
	List.EndLabelEdit(false);
	CHECK(Begins == 3 && Ends == 2 && Label == L"Change accepted" && List.GetItems().GetCount() == 0);
	CHECK(List.GetFocusedRow() == 1 && List.GetSelectedRows() == std::vector<int>{ 1 });
	CHECK(List.BeginLabelEdit(1));
	List.SetItemCount(1);
	List.SetItemCount(2);
	CHECK(!ListView_GetEditControl(Window) && Ends == 2);
	List.SetStyle(TListViewStyle::List);
	CHECK(List.BeginLabelEdit(1));
	SetWindowTextW(ListView_GetEditControl(List.GetHandle()), L"List");
	List.EndLabelEdit(false);
	CHECK(Ends == 3 && Label == L"List accepted");
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}

void CompactListViews()
{
	TFixture F;
	auto& List = F.Add<TListView>();
	F.Form->Name = "CompactListRoot";
	List.Name = "CompactList";
	const TListColumnCollection Columns(std::array{ TListViewColumn{ L"Name", 94 }, TListViewColumn{ L"Other", 145 } });
	const TListGroupCollection Groups(std::array{ TListViewGroup{ "g", L"Group", true, false } });
	List.SetData(Columns, TListItemCollection(std::array{ TListViewItem{ "key", L"Original", "g", {}, { L"Detail" } } }), Groups);
	List.SetSelectedKey("key");
	List.ReadOnly = false;
	F.Form->Show(SW_SHOWNORMAL);
	for (const auto Style : { TListViewStyle::SmallIcon, TListViewStyle::List })
	{
		List.SetStyle(Style);
		const auto Window = List.GetHandle();
		const bool Small = Style == TListViewStyle::SmallIcon;
		CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & LVS_TYPEMASK) == (Small ? LVS_SMALLICON : LVS_LIST));
		CHECK((ListView_IsGroupViewEnabled(Window) != FALSE) == Small);
		const auto Members = Detail::TListViewAccessibilityAccess::Members(List);
		CHECK(!Members->Report && Members->Cells.empty() && Members->Groups.size() == (Small ? 1 : 0));
		CHECK(List.GetSelectedKey() == "key" && List.GetColumns() == Columns && List.GetGroups() == Groups);
		if (!Small)
		{
			CHECK(List.GetColumnPixelWidth(0) == MulDiv(94, GetDpiForWindow(Window), 96));
			List.SetColumnPixelWidth(0, 102);
			CHECK(List.GetColumnPixelWidth(0) == 102);
			List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Name", -1 }, TListViewColumn{ L"Other", 145 } }));
			RECT Client{};
			CHECK(GetClientRect(Window, &Client) && List.GetColumnPixelWidth(0) == Client.right);
		}
		const auto Captured = CaptureForm(*F.Form);
		auto Loaded = LoadForm(F.Lease.Ui(), ReadForm(WriteForm(Captured.GetDocument(), ListCatalog()), ListCatalog()));
		const auto& Copy = *GetFormComponent<TListView>(Loaded.GetRoot(), "CompactList").Get();
		CHECK(Copy.GetStyle() == Style && Copy.GetItems() == List.GetItems() && Copy.GetColumns() == List.GetColumns());
		CHECK(List.BeginLabelEdit("key"));
		const auto Name = Small ? L"Small" : L"List";
		SetWindowTextW(ListView_GetEditControl(Window), Name);
		List.EndLabelEdit(false);
		CHECK(List.FindItem("key")->Text == Name && List.FindItem("key")->SubItems[0] == L"Detail");
	}
	List.SetStyle(TListViewStyle::Report);
	wchar_t Text[32]{};
	ListView_GetItemText(List.GetHandle(), 0, 1, Text, 32);
	CHECK(std::wstring_view(Text) == L"Detail" && List.GetSelectedKey() == "key" && ListView_IsGroupViewEnabled(List.GetHandle()));
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}

void DisabledListItems()
{
	TFixture F;
	auto& List = F.Add<TListView>();
	List.SetShowColumnHeaders(false);
	std::array Items{ TListViewItem{ "off", L"Unavailable" }, TListViewItem{ "a", L"Alpha" }, TListViewItem{ "b", L"Bravo", "", {}, { L"Disabled" } },
		TListViewItem{ "c", L"Charlie" }, TListViewItem{ "d", L"Beta" }, TListViewItem{ "last", L"Unavailable" } };
	Items[0].Enabled = Items[2].Enabled = Items[5].Enabled = false;
	List.SetData(
		TListColumnCollection(std::array{ TListViewColumn{ L"Title", 116 }, TListViewColumn{ L"State", -1 } }), TListItemCollection(Items), {});
	unsigned Changes = 0, Actions = 0;
	List.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Changes;
		});
	List.GetOnActivate().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Actions;
		});
	List.GetOnItemDrag().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Actions;
		});
	F.Form->Show(SW_SHOWNORMAL);
	const auto W = List.GetHandle();
	SetFocus(W);
	List.SetSelectedKey("a");
	List.SetFocusedKey("a");
	for (bool Focus : { false, true })
	{
		bool Refused = false;
		try
		{
			if (Focus)
				List.SetFocusedRow(2);
			else
				List.SetSelectedRows(std::array{ 2 });
		}
		catch (const std::logic_error&)
		{
			Refused = true;
		}
		CHECK(Refused);
	}
	const auto Original = F.App.GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		F.App.SetColorMode(Mode);
		F.App.ProcessMessages();
		RECT Client{};
		GetClientRect(W, &Client);
		TImageBitmap Image(Client.right, Client.bottom);
		NativeSendMessage(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		const auto R = *List.GetItemRect("b");
		const auto Split = ListView_GetColumnWidth(W, 0);
		int Ink[2]{};
		for (int Y = R.Top; Y < R.Top + R.Height; ++Y)
			for (int X = 1; X < Client.right - 1; ++X)
				if (Image.Pixel(X, Y) == SystemColor(COLOR_GRAYTEXT))
					++Ink[X >= Split];
		CHECK(Ink[0] && Ink[1]);
	}
	F.App.SetColorMode(Original);
	const auto R = *List.GetItemRect("b");
	const auto P = MAKELPARAM(12, R.Top + R.Height / 2);
	for (auto M : { WM_LBUTTONDOWN, WM_LBUTTONUP, WM_LBUTTONDBLCLK, WM_LBUTTONUP })
		NativeSendMessage(W, M, M == WM_LBUTTONUP ? 0 : MK_LBUTTON, P);
	CHECK(List.GetSelectedKey() == "a" && List.GetFocusedKey() == "a" && !Changes && !Actions);
	const auto Key = [&](WPARAM K, int Row)
	{
		NativeSendMessage(W, WM_KEYDOWN, K, 1);
		CHECK(List.GetFocusedRow() == Row && List.GetSelectedRows() == std::vector<int>{ Row });
	};
	Key(VK_DOWN, 3);
	Key(VK_UP, 1);
	Key(VK_NEXT, 4);
	Key(VK_PRIOR, 1);
	Key(VK_END, 4);
	Key(VK_DOWN, 4);
	Key(VK_HOME, 1);
	Key(VK_UP, 1);
	NativeSendMessage(W, WM_CHAR, 'b', 1);
	CHECK(List.GetFocusedRow() == 4 && List.GetSelectedKey() == "d");
	List.SetSelectedKey("d");
	List.SetFocusedKey("d");
	Changes = 0;
	Items[4].Enabled = false;
	List.SetItems(TListItemCollection(Items));
	CHECK(List.GetFocusedRow() == -1 && List.GetSelectedRows().empty() && !Changes);
	CHECK(List.GetConfiguredSelectedKey().empty() && List.GetConfiguredFocusedKey().empty());
	CHECK(!ListView_GetSelectedCount(W) && ListView_GetNextItem(W, -1, LVNI_FOCUSED) == -1);
	for (auto& Item : Items)
		Item.GroupKey = "g";
	List.SetData(List.GetColumns(), TListItemCollection(Items), TListGroupCollection(std::array{ TListViewGroup{ "g", L"Group" } }));
	List.SetCurrentSelection({ { "a" }, "a", "a" });
	Key(VK_DOWN, 3);
	Key(VK_UP, 1);
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}

void ReportItemDrag()
{
	TFixture F;
	F.Form->SetGeometry(TFormGeometry{ { 0, 0 }, { 610, 300 } });
	auto& A = F.Add<TListView>();
	auto& B = F.Add<TListView>();
	B.SetGeometry(TChildGeometry{ { 310, 0 }, 260, 220 });
	const TListColumnCollection Columns(std::array{ TListViewColumn{ L"Name", -1 } });
	std::array Source{ TListViewItem{ "a", L"Alpha" }, TListViewItem{ "b", L"Beta" }, TListViewItem{ "c", L"Gamma" } };
	Source[1].Enabled = false;
	A.SetData(Columns, TListItemCollection(Source), {});
	A.SetShowColumnHeaders(false);
	A.SetMultiSelect(true);
	B.SetColumns(Columns);
	int Manual = 0, Drops = 0, Overs = 0, Index = -1;
	std::string Group;
	TDropMode Action = TDropMode::Insert;
	A.GetOnItemDrag().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Manual;
		});
	A.GetOnDragEnter().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& D)
		{
			D.Effect = TDragEffect::Move;
		});
	A.GetOnDragDrop().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& D)
		{
			CHECK(D.Source == &A && D.DropPosition.Index == 3 && D.Data.GetKeys().size() == 1 && D.Data.GetKeys()[0] == "a" &&
				D.DropPosition.Mode == TDropMode::Insert);
			std::rotate(Source.begin(), Source.begin() + 1, Source.end());
			A.SetItems(TListItemCollection(Source));
			++Drops;
		});
	B.GetOnDragOver().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& D)
		{
			++Overs;
			D.Effect = TDragEffect::Move;
			if (Action == TDropMode::None)
				D.DropPosition.Index = 10000;
			else if (Action == TDropMode::Whole)
				D.DropPosition.Mode = Action;
		});
	B.GetOnDragDrop().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& D)
		{
			CHECK(D.Source == &A && D.Data.GetKeys().size() == 2 && D.Data.GetKeys()[0] == "c" && D.Data.GetKeys()[1] == "a" &&
				D.DropPosition.Mode == Action);
			Group = D.DropPosition.Group;
			Index = D.DropPosition.Index;
			if (!B.GetItems().GetCount())
				B.SetItems(TListItemCollection(std::array{ Source[1], Source[2] }));
			++Drops;
		});
	F.Form->Show(SW_SHOWNORMAL);
	F.App.ProcessMessages();
	const HWND W = A.GetHandle(), Other = B.GetHandle();
	SetFocus(W);
	const auto Begin = [&](int Row)
	{
		NMLISTVIEW N{};
		N.hdr = { W, A.GetControlId(), LVN_BEGINDRAG };
		N.iItem = Row;
		N.ptAction = { 8, 6 };
		NativeSendMessage(GetParent(W), WM_NOTIFY, N.hdr.idFrom, reinterpret_cast<LPARAM>(&N));
	};
	const auto Send = [&](UINT M, HWND Target, int Y)
	{
		POINT P{ 8, Y };
		MapWindowPoints(Target, W, &P, 1);
		NativeSendMessage(W, M, M == WM_MOUSEMOVE ? MK_LBUTTON : 0, MAKELPARAM(P.x, P.y));
	};
	const auto Line = [](HWND Target, int Y)
	{
		RECT R{};
		GetClientRect(Target, &R);
		TImageBitmap Pixels(R.right, R.bottom);
		NativeSendMessage(Target, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Pixels.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		return Pixels.Pixel(R.right / 2, Y) == SystemColor(COLOR_HIGHLIGHT);
	};
	CHECK(!A.AllowDrop && A.ItemDragMode == TListItemDragMode::Manual);
	A.SetSelectedKey("a");
	Begin(0);
	CHECK(Manual == 1 && A.GetDraggedKey() == "a");
	int Started = 0, Ended = 0, Left = 0;
	TDragEffect Result{};
	A.GetOnStartDrag().BindRuntime(*F.Form,
		[&](TComponent&, TDragObject&)
		{
			++Started;
		});
	A.GetOnEndDrag().BindRuntime(*F.Form,
		[&](TComponent&, TDragObject& E)
		{
			++Ended;
			Result = E.Effect;
		});
	A.GetOnDragLeave().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs&)
		{
			++Left;
		});
	A.ItemDragMode = TListItemDragMode::Automatic;
	A.AllowDrop = true;
	Begin(1);
	CHECK(GetCapture() != W);
	CHECK(PostMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(90, 8)));
	CHECK(PostMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(90, 8)));
	NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8));
	MSG Pending{};
	PeekMessageW(&Pending, W, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE);
	CHECK(GetCapture() == W && ImageList_GetDragImage(nullptr, nullptr));
	auto& Images = Detail::DragImageCounts();
	Images = {};
	const auto C = *A.GetItemRect("c");
	Send(WM_MOUSEMOVE, W, C.Top + 2);
	CHECK(Line(W, C.Top));
	Send(WM_MOUSEMOVE, W, C.Top + 3);
	CHECK(Images.Enters == 1 && Images.Moves == 1 && !Images.Leaves && !Images.Hides);
	Send(WM_MOUSEMOVE, W, C.Top + C.Height - 2);
	CHECK(Images.Enters == 1 && Images.Moves == 2 && !Images.Leaves && Images.Hides == 1 && Images.Shows == 1);
	CHECK(!Line(W, C.Top));
	CHECK(Line(W, C.Top + C.Height - 1));
	Send(WM_LBUTTONUP, W, C.Top + C.Height - 2);
	CHECK(Images.Leaves == 1 && !ImageList_GetDragImage(nullptr, nullptr));
	CHECK(Started == 1 && Ended == 1 && Result == TDragEffect::Move && !Left);
	CHECK(Drops == 1 && GetCapture() != W && A.GetItems().Get(2).Key == "a");
	const auto Original = F.App.GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		F.App.SetColorMode(Mode);
		F.App.ProcessMessages();
		const auto Disabled = *A.GetItemRect("b");
		Begin(1);
		Send(WM_MOUSEMOVE, W, Disabled.Top + Disabled.Height - 2);
		CHECK(Line(W, Disabled.Top + Disabled.Height - 1));
		NativeSendMessage(W, WM_KEYDOWN, VK_ESCAPE, 1);
		CHECK(!Line(W, Disabled.Top + Disabled.Height - 1));
	}
	F.App.SetColorMode(Original);
	A.SetSelectedRows(std::array{ 1, 2 });
	Begin(1);
	Send(WM_MOUSEMOVE, Other, 34);
	CHECK(GetCursor() == LoadCursorW(nullptr, IDC_NO));
	B.AllowDrop = true;
	Send(WM_MOUSEMOVE, Other, 34);
	Send(WM_LBUTTONUP, Other, 34);
	CHECK(Drops == 2 && Overs && Index == 0 && Group.empty() && B.GetItems().GetCount() == 2);
	const auto Y = B.GetItemRect("a")->Top + 2;
	Action = TDropMode::None;
	Begin(1);
	Send(WM_MOUSEMOVE, Other, Y);
	CHECK(GetCursor() == LoadCursorW(nullptr, IDC_NO));
	Send(WM_LBUTTONUP, Other, Y);
	CHECK(Drops == 2);
	Action = TDropMode::Whole;
	Begin(1);
	Send(WM_MOUSEMOVE, Other, Y);
	CHECK(!Line(Other, Y - 2));
	Send(WM_LBUTTONUP, Other, Y);
	CHECK(Drops == 3);
	Action = TDropMode::Insert;
	B.SetData(Columns, TListItemCollection(std::array{ TListViewItem{ "late", L"Last", "last" }, TListViewItem{ "early", L"First", "first" } }),
		TListGroupCollection(std::array{ TListViewGroup{ "first", L"First group" }, TListViewGroup{ "last", L"Last group" } }));
	const auto Last = B.GetItemRect("late")->Top + 2;
	Begin(1);
	Send(WM_MOUSEMOVE, Other, Last);
	CHECK(Line(Other, Last - 2));
	Send(WM_LBUTTONUP, Other, Last);
	CHECK(Drops == 4 && Group == "last" && Index == 1);
	std::vector<TListViewItem> Many;
	for (int I = 0; I < 50; ++I)
		Many.push_back(TListViewItem{ std::to_string(I), L"Row" });
	B.SetData(Columns, TListItemCollection(Many), {});
	RECT Client{};
	GetClientRect(Other, &Client);
	Images = {};
	Begin(1);
	Send(WM_MOUSEMOVE, Other, Client.bottom - 2);
	const auto Limit = GetTickCount64() + 2000;
	while (!ListView_GetTopIndex(Other) && GetTickCount64() < Limit)
	{
		MsgWaitForMultipleObjects(0, nullptr, FALSE, 40, QS_ALLINPUT);
		F.App.ProcessMessages();
	}
	CHECK(ListView_GetTopIndex(Other) > 0);
	CHECK(Images.Enters == 1 && !Images.Leaves && Images.Hides > 0 && Images.Shows == Images.Hides);
	NativeSendMessage(W, WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(GetCapture() != W && Images.Leaves == 1 && !ImageList_GetDragImage(nullptr, nullptr));
	Begin(1);
	Send(WM_MOUSEMOVE, Other, Y);
	Send(WM_RBUTTONDOWN, Other, Y);
	CHECK(GetCapture() != W);
	Begin(1);
	Send(WM_MOUSEMOVE, Other, Y);
	SetCapture(Other);
	CHECK(GetCapture() == Other);
	ReleaseCapture();
	CHECK(Started == Ended && Result == TDragEffect::None && Left == 2);

	// External movement uses the same insertion feedback and scrolling.
	TTestDropData Data;
	int Leaves = 0, Enters = 0;
	B.GetOnDragEnter().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& D)
		{
			++Enters;
			if (!D.Source && D.Data.ContainsText())
				D.Effect = TDragEffect::Copy;
		});
	B.GetOnDragOver().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& D)
		{
			CHECK(D.DropPosition.Mode == TDropMode::Insert && D.Effect == TDragEffect::Copy);
		});
	B.GetOnDragLeave().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs&)
		{
			++Leaves;
		});
	auto* O = Detail::RegisteredDropTarget(B);
	const int Before = ListView_GetTopIndex(Other);
	const auto R = *B.GetItemRect(std::to_string(Before));
	POINT P{ 8, R.Top + 2 };
	ClientToScreen(Other, &P);
	DWORD E = DROPEFFECT_COPY;
	CHECK(O->DragEnter(&Data, MK_LBUTTON, { P.x, P.y }, &E) == S_OK && E == DROPEFFECT_COPY && Line(Other, R.Top));
	P = { 8, Client.bottom - 2 };
	ClientToScreen(Other, &P);
	CHECK(O->DragOver(MK_LBUTTON, { P.x, P.y }, &E) == S_OK && E == DROPEFFECT_COPY);
	const auto Deadline = GetTickCount64() + 2000;
	while (ListView_GetTopIndex(Other) == Before && GetTickCount64() < Deadline)
	{
		MsgWaitForMultipleObjects(0, nullptr, FALSE, 40, QS_ALLINPUT);
		F.App.ProcessMessages();
	}
	CHECK(ListView_GetTopIndex(Other) > Before);
	CHECK(O->DragLeave() == S_OK && Leaves == 1 && Enters == 1);
	B.GetOnDragOver().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& D)
		{
			D.Effect = TDragEffect::Move;
		});
	Begin(1);
	Send(WM_MOUSEMOVE, Other, Y);
	CHECK(Enters == 2);
	F.Form->Erase(A);
	CHECK(Leaves == 2 && !ImageList_GetDragImage(nullptr, nullptr));
	CHECK(Manual == 1 && Drops == 4 && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}

int ListLabelEditing()
{
	DragNativePress();
	DropFailures();
	ExternalDrops();
	DragAcrossHeader();
	ReportItemDrag();
	DisabledListItems();
	VirtualListLabelEditing();
	CompactListViews();
	TFixture F;
	auto& List = F.Add<TListView>();
	const TListViewItem Other{ "other", L"Other" };
	List.SetItems(TListItemCollection(std::array{ TListViewItem{ "key", L"Original" }, Other }));
	List.SetSelectedKey("key");
	unsigned Begins = 0, Ends = 0, Selections = 0;
	bool Veto = false;
	List.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Selections;
		});
	List.GetOnEditing().BindRuntime(*F.Form,
		[&](TComponent& Sender, TListLabelEdit& Edit)
		{
			CHECK(&Sender == &List && Edit.Row == 0 && Edit.Key == "key" && Edit.Text == List.FindItem("key")->Text);
			++Begins;
			Edit.Allow = !Veto;
		});
	List.GetOnEdited().BindRuntime(*F.Form,
		[&](TComponent& Sender, TListLabelEdit& Edit)
		{
			CHECK(&Sender == &List && Edit.Key == "key");
			++Ends;
			if (Edit.Text == L"reject")
				Edit.Allow = false;
			if (Edit.Text == L"draft")
				Edit.Text = L"Renamed";
		});
	F.Form->Show(SW_SHOWNORMAL);
	const auto Window = List.GetHandle();
	CHECK(List.ReadOnly && !List.BeginLabelEdit("key") && !(GetWindowLongPtrW(Window, GWL_STYLE) & LVS_EDITLABELS));
	List.ReadOnly = false;
	CHECK(GetWindowLongPtrW(Window, GWL_STYLE) & LVS_EDITLABELS);
	const auto Peer = Detail::TAccessibilityAccess::Create(List);
	const auto Row = Detail::TListViewAccessibilityAccess::Members(List)->Items.front();
	const auto Start = [&](const wchar_t* Text)
	{
		NativeSendMessage(Window, WM_KEYDOWN, VK_F2, 1);
		const auto Editor = ListView_GetEditControl(Window);
		CHECK(Editor);
		if (!Editor)
			throw TScenarioFailure{};
		NativeSendMessage(Editor, EM_SETSEL, 0, -1);
		NativeSendMessage(Editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Text));
		return Editor;
	};
	NativeSendMessage(Start(L"draft"), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(Begins == 1 && Ends == 1 && List.FindItem("key")->Text == L"Renamed");
	wchar_t Text[32]{};
	ListView_GetItemText(Window, 0, 0, Text, 32);
	CHECK(std::wstring_view(Text) == L"Renamed" && Peer->Read(Row).Name == L"Renamed");
	NativeSendMessage(Start(L"cancel"), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(Begins == 2 && Ends == 1 && List.FindItem("key")->Text == L"Renamed");
	Start(L"reject");
	List.EndLabelEdit(false);
	CHECK(Begins == 3 && Ends == 2 && List.FindItem("key")->Text == L"Renamed");
	Veto = true;
	CHECK(!List.BeginLabelEdit("key") && Begins == 4 && !ListView_GetEditControl(Window));
	Veto = false;
	CHECK(List.GetSelectedKey() == "key" && List.GetFocusedKey() == "key" && Selections == 0);
	Start(L"read only");
	List.ReadOnly = true;
	CHECK(!ListView_GetEditControl(Window) && Ends == 2 && List.FindItem("key")->Text == L"Renamed");
	List.ReadOnly = false;
	Start(L"stale");
	List.SetItems(TListItemCollection(std::array{ Other }));
	CHECK(!ListView_GetEditControl(Window) && List.GetItems().Get(0).Text == L"Other" && Ends == 2);
	List.SetItems(TListItemCollection(std::array{ TListViewItem{ "key", L"Back" }, Other }));
	List.SetSelectedKey("key");
	List.GetOnEdited().BindRuntime(*F.Form,
		[&](TComponent&, TListLabelEdit&)
		{
			List.SetItems(TListItemCollection(std::array{ Other }));
			List.SetItems(TListItemCollection(std::array{ TListViewItem{ "key", L"Replacement" }, Other }));
		});
	Start(L"removed in callback");
	List.EndLabelEdit(false);
	CHECK(List.FindItem("key")->Text == L"Replacement");
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	return 0;
}

class TListSizeProbe final : public TListView
{
public:
	explicit TListSizeProbe(TConstructionKey Key)
		: TListView(Key)
	{
	}

	unsigned Resizes = 0;

protected:
	void Resize(Dcl::TPixelSize) override
	{
		++Resizes;
		CheckListReportProjection(*this, 180, L"Component", L"Details", L"Subitem");
	}
};

class TListOracleForm final : public TForm
{
public:
	explicit TListOracleForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_ListOracle::Fields FormFields;
	unsigned Selections = 0, Activations = 0, Backgrounds = 0;

	void Handle_Changed(TComponent& Sender)
	{
		++Selections;
		CHECK(dynamic_cast<TListView*>(&Sender));
	}

	void Handle_Activated(TComponent& Sender)
	{
		++Activations;
		CHECK(!dynamic_cast<TListView&>(Sender).GetActivatedKey().empty());
	}

	void Handle_Background(TComponent& Sender)
	{
		++Backgrounds;
		CHECK(dynamic_cast<TListView*>(&Sender));
	}
};

struct TListMutationFixture
{
	TUiContext Ui;
	TApplication App{ Ui };
	TNativeCallbackScope Callbacks;
	TComponentPtr<TForm> Root, Host;
	TListView* List = nullptr;
	TDesignSurface* Surface = nullptr;
	TImageList* Small = nullptr;
	TImageList* Large = nullptr;
	TImageList* Other = nullptr;

	explicit TListMutationFixture(TConstructionMode Mode, bool Icon = false)
	{
		Callbacks.Enter(App);
		Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Visible = false;
		Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 500, 400 } });
		List = &Root->Create<TListView>(Icon ? TListViewStyle::Icon : TListViewStyle::Report);
		List->Parent = Root.get();
		List->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 240 });
		if (Icon)
			List->SetItems(TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha", "", 0 }, TListViewItem{ "b", L"Beta", "", 1 } }));
		else
			List->SetData(List->GetColumns(),
				TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha", "one", 0 }, TListViewItem{ "b", L"Beta", "one", 1 } }),
				TListGroupCollection(std::array{ TListViewGroup{ "one", L"One", true, false } }));
		if (Icon)
			List->SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Dormant", -1 } }));
		Small = &Root->Create<TImageList>();
		Large = &Root->Create<TImageList>();
		Other = &Root->Create<TImageList>();
		for (auto* I : { Small, Large, Other })
			ApplyTreeFixtureImages(*I, ImageFixture::Collection());
		List->SetSmallImages(TComponentRef<TImageList>(*Small));
		List->SetLargeImages(TComponentRef<TImageList>(*Large));
		List->SetSelectedKey("a");
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			Surface = &Host->Create<TDesignSurface>();
			Surface->Parent = Host.get();
			Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 600, 500 });
			Host->Realize();
			Surface->Attach(*Root);
			Surface->RefreshView();
		}
		else
			Root->Realize();
	}

	~TListMutationFixture()
	{
		if (Surface)
			Surface->Detach();
		Root->ReleaseHandle();
	}
};

struct TListContentSizeReceipt
{
	HWND Window;
	unsigned Depth = 0, RedrawDepth = 0, Sizes = 0, ScrollbarSizes = 0, RedrawSizes = 0, RedrawScrollbarSizes = 0, Inserts = 0;

	explicit TListContentSizeReceipt(HWND Value)
		: Window(Value)
	{
		CHECK(SetWindowSubclass(Window, Procedure, 0xDC79, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TListContentSizeReceipt()
	{
		if (IsWindow(Window))
			CHECK(RemoveWindowSubclass(Window, Procedure, 0xDC79));
	}

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TListContentSizeReceipt*>(Data);
		const bool Content = Message == LVM_INSERTITEMW || Message == LVM_SETITEMW || Message == LVM_SETITEMTEXTW || Message == LVM_DELETEALLITEMS ||
			Message == LVM_INSERTGROUP || Message == LVM_REMOVEALLGROUPS || Message == LVM_SETGROUPINFO || Message == LVM_ENABLEGROUPVIEW ||
			Message == LVM_SETIMAGELIST;
		if (Message == WM_SIZE && S.Depth)
		{
			++S.Sizes;
			if (GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL)
				++S.ScrollbarSizes;
		}
		if (Message == WM_SIZE && S.RedrawDepth)
		{
			++S.RedrawSizes;
			if (GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL)
				++S.RedrawScrollbarSizes;
		}
		if (Message == LVM_INSERTITEMW)
			++S.Inserts;
		if (Content)
			++S.Depth;
		const bool Redraw = Message == WM_SETREDRAW && W;
		if (Redraw)
			++S.RedrawDepth;
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Redraw)
			--S.RedrawDepth;
		if (Content)
			--S.Depth;
		if (Message == WM_NCDESTROY)
			CHECK(RemoveWindowSubclass(Window, Procedure, Id));
		return Result;
	}
};

struct TListMutationSnapshot
{
	TListViewStyle Style;
	bool Headers, MultiSelect;
	TListViewSelection Current;
	std::optional<TLogicalSize> Spacing;
	TListColumnCollection Columns;
	TListItemCollection Items;
	TListGroupCollection Groups;
	std::string Selected, Focused, ConfiguredSelected, ConfiguredFocused;
	TComponentId Small, Large;
	HWND Window, Root;
	bool operator==(const TListMutationSnapshot&) const = default;
};

TListMutationSnapshot ListMutationSnapshot(TListMutationFixture& F)
{
	auto& L = *F.List;
	return { L.GetStyle(), L.GetShowColumnHeaders(), L.GetMultiSelect(), L.GetCurrentSelection(), L.GetIconSpacing(), L.GetColumns(), L.GetItems(),
		L.GetGroups(), std::string(L.GetSelectedKey()), std::string(L.GetFocusedKey()), std::string(L.GetConfiguredSelectedKey()),
		std::string(L.GetConfiguredFocusedKey()), L.GetSmallImages().GetIdentity(), L.GetLargeImages().GetIdentity(), L.GetHandle(),
		F.Root->GetHandle() };
}

struct TListProjectionFault
{
	HWND Window = nullptr;
	UINT Target;
	bool Armed = true;
	unsigned Consumptions = 0;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& F = *reinterpret_cast<TListProjectionFault*>(Data);
		if (F.Armed && M == F.Target)
		{
			F.Armed = false;
			++F.Consumptions;
			return M == LVM_SETGROUPINFO ? -1 : M == LVM_SETITEMINDEXSTATE ? E_FAIL : FALSE;
		}
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Message, Id);
			F.Window = nullptr;
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Attach(TListView& List)
	{
		Window = List.GetHandle();
		CHECK(SetWindowSubclass(Window, Message, 0x7E04, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TListProjectionFault()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Message, 0x7E04));
	}
};

struct TListSupersedingObserver
{
	HWND Window = nullptr;
	TListView* List;
	TForm* Root;
	unsigned Family;
	bool Armed = true;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& O = *reinterpret_cast<TListSupersedingObserver*>(Data);
		if (M == LVM_SETITEMW && O.Armed)
		{
			O.Armed = false;
			if (O.Family == 0)
			{
				auto Values = std::vector<TListViewItem>(O.List->GetItems().GetValues().begin(), O.List->GetItems().GetValues().end());
				Values[0].Text = L"Survivor";
				O.List->SetItems(TListItemCollection(Values));
			}
			else if (O.Family == 1)
				O.List->RecreateHandle();
			else if (O.Family == 2)
				O.Root->Erase(*O.List);
			else
				O.Root->Erase(*O.List->GetSmallImages().Get());
			return FALSE;
		}
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Message, Id);
			O.Window = nullptr;
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Attach()
	{
		Window = List->GetHandle();
		CHECK(SetWindowSubclass(Window, Message, 0x7E05, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TListSupersedingObserver()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Message, 0x7E05));
	}
};

void SparseStoredSelection()
{
	for (bool Grouped : { false, true })
	{
		TFixture F;
		auto& List = F.Add<TListView>();
		std::vector<TListViewItem> Rows;
		for (int I = 0; I < 128; ++I)
			Rows.push_back(TListViewItem{ std::to_string(I), L"Row", Grouped ? (I < 64 ? "open" : "closed") : "" });
		TListGroupCollection Groups;
		if (Grouped)
			Groups = TListGroupCollection(std::array{ TListViewGroup{ "open", L"Visible" }, TListViewGroup{ "closed", L"Hidden" } });
		List.SetData(List.GetColumns(), TListItemCollection(Rows), Groups);
		List.SetMultiSelect(true);
		List.SetCurrentSelection({ { "1", "83" }, "1", "1" });
		F.Realize();
		if (Grouped)
			List.SetGroupCollapsed("closed", true);
		const auto W = List.GetHandle();
		int Reads = 0;
		const auto Count = +[](HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR, DWORD_PTR Data) -> LRESULT
		{
			if (Message == LVM_GETITEMSTATE)
				++*reinterpret_cast<int*>(Data);
			return DefSubclassProc(Window, Message, WParam, LParam);
		};
		CHECK(SetWindowSubclass(W, Count, 1, reinterpret_cast<DWORD_PTR>(&Reads)));
		const auto Mark = ListView_GetSelectionMark(W);
		NativeSendMessage(W, WM_TIMER, 0, 0);
		CHECK(Reads == 0);
		CHECK((List.GetCurrentSelection().Keys == std::vector<std::string>{ "1", "83" }));
		CHECK(List.GetFocusedKey() == "1" && ListView_GetSelectionMark(W) == Mark);
		if (Grouped)
			CHECK(List.GetGroupCollapsed("closed"));
		unsigned Changes = 0;
		List.GetOnSelectionChange().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++Changes;
				CHECK(List.GetFocusedKey() == "2" && List.GetSelectedKey() == "2");
				List.SetSelectedKey("5");
			});
		NativeSendMessage(W, WM_KEYDOWN, VK_DOWN, 1);
		CHECK(Changes == 1 && List.GetSelectedKey() == "5");
		CHECK(Reads == 0);
		CHECK(RemoveWindowSubclass(W, Count, 1));
	}
}
