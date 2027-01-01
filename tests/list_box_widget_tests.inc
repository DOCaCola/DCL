struct TListProjection
{
	TListBox& List;
	bool Reenter = false, Called = false;
	unsigned Resets = 0;

	static LRESULT CALLBACK Procedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Probe = *reinterpret_cast<TListProjection*>(Data);
		if (M == LB_RESETCONTENT)
			++Probe.Resets;
		const auto Result = DefSubclassProc(Window, M, W, L);
		if (M == LB_ADDSTRING && Probe.Reenter && !Probe.Called)
		{
			Probe.Called = true;
			Probe.List.SetSelectedIndex(2);
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		return Result;
	}
};

void ListConfiguration(TFixture& F)
{
	auto& List = *F.List;
	const auto Window = List.GetHandle();
	const auto Events = F.Selections;
	const auto Snapshot = List.GetItems();
	List.SetCaption(L"Independent\nCaption");
	std::vector<std::wstring_view> Views(0);
	for (const auto& Item : Snapshot.GetValues())
		Views.push_back(Item);
	CHECK(List.GetItems() == Snapshot && List.GetSelectedIndex() == 0 && List.GetCurrentIndex() == 1 && F.Selections == Events);
	CHECK(NativeSendMessage(Window, LB_GETCOUNT, 0, 0) == static_cast<LRESULT>(Snapshot.GetCount()) &&
		NativeSendMessage(Window, LB_GETCURSEL, 0, 0) == 1);
	for (std::size_t I = 0; I < Snapshot.GetCount(); ++I)
	{
		std::array<wchar_t, 128> Text{};
		CHECK(NativeSendMessage(Window, LB_GETTEXT, I, reinterpret_cast<LPARAM>(Text.data())) == static_cast<LRESULT>(Snapshot.GetItem(I).size()));
		CHECK(std::wstring_view(Text.data()) == Snapshot.GetItem(I));
	}
	CHECK(List.HorizontalExtent == 0 && NativeSendMessage(Window, LB_GETHORIZONTALEXTENT, 0, 0) == 0);
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			List.HorizontalExtent = -1;
		}));
	const auto Extent = LogicalToPixels(TLogicalSize{ 720, 0 }, *List.GetWindowDpi()).Width;
	List.HorizontalExtent = 720;
	CHECK(List.GetHandle() == Window && NativeSendMessage(Window, LB_GETHORIZONTALEXTENT, 0, 0) == Extent);
	NativeSendMessage(Window, WM_HSCROLL, SB_RIGHT, 0);
	CHECK(GetScrollPos(Window, SB_HORZ) > 0 && List.GetCurrentIndex() == 1 && List.GetSelectedIndex() == 0 && F.Selections == Events);
	const auto& Type = TListBox::StaticClass();
	const auto Defaults = Type.PreparePersistentValues();
	std::vector<TPropertyAssignment> Config(0);
	for (const auto& V : Defaults.GetValues())
		Config.emplace_back(V.Name, Type.FindProperty(V.Name)->Get(List));
	CHECK(PostMessageW(Window, LB_SETCURSEL, 2, 0));
	Type.PreparePersistentValues(Config).Apply(List);
	CHECK(List.GetHandle() == Window && List.GetCurrentIndex() == 1 && List.GetSelectedIndex() == 0 && F.Selections == Events &&
		NativeSendMessage(Window, LB_GETCURSEL, 0, 0) == 1 &&
		NativeSendMessage(Window, LB_GETCOUNT, 0, 0) == static_cast<LRESULT>(Snapshot.GetCount()));
	MSG Pending{};
	CHECK(PeekMessageW(&Pending, Window, LB_SETCURSEL, LB_SETCURSEL, PM_REMOVE));
	CHECK(Pending.hwnd == Window && Pending.message == LB_SETCURSEL && Pending.wParam == 2 && Pending.lParam == 0);
	List.RecreateHandle();
	CHECK(NativeSendMessage(List.GetHandle(), LB_GETHORIZONTALEXTENT, 0, 0) == Extent);
	Type.PrepareEdit(List, std::array{ TPropertyAssignment{ "HorizontalExtent", std::int64_t{ 0 } } }).Apply();
	CHECK(List.HorizontalExtent == 0 && NativeSendMessage(List.GetHandle(), LB_GETHORIZONTALEXTENT, 0, 0) == 0);

	CHECK(List.GetCurrentIndex() == 1 && List.GetSelectedIndex() == 0 && NativeSendMessage(List.GetHandle(), LB_GETCURSEL, 0, 0) == 1);
	TListProjection Probe{ List };
	CHECK(SetWindowSubclass(List.GetHandle(), TListProjection::Procedure, 0x7C, reinterpret_cast<DWORD_PTR>(&Probe)));
	List.SetSelectedIndex(0);
	CHECK(Probe.Resets == 0 && List.GetCurrentIndex() == 0 && F.Selections == Events);
	NativeSendMessage(List.GetHandle(), LB_SETCURSEL, 2, 0);
	CHECK(F.Selections == Events && List.GetCurrentIndex() == 0);
	Notify(F, List.GetHandle(), LBN_SELCHANGE);
	CHECK(List.GetCurrentIndex() == 2 && List.GetSelectedIndex() == 0 && F.Selections == Events + 1);
	List.SetItems(Views, 0);
	CHECK(List.GetCurrentIndex() == 0 && List.GetSelectedIndex() == 0 && F.Selections == Events + 1);
	NativeSendMessage(List.GetHandle(), LB_SETCURSEL, static_cast<WPARAM>(-1), 0);
	Notify(F, List.GetHandle(), LBN_SELCANCEL);
	CHECK(!List.GetCurrentIndex() && List.GetSelectedIndex() == 0 && F.Selections == Events + 2);
	Notify(F, List.GetHandle(), LBN_SELCANCEL);
	CHECK(F.Selections == Events + 2);
	List.SetSelectedIndex(0);
	const auto Caption = List.GetCaption();
	const std::array<std::wstring_view, 3> Partial{ L"first", L"", L"last" };
	const auto ResetsBeforeReplacement = Probe.Resets;
	Probe.Reenter = true;
	CHECK(Throws<std::logic_error>(
		[&]
		{
			List.SetItems(Partial, 0);
		}));
	CHECK(Probe.Resets > ResetsBeforeReplacement);
	CHECK(Probe.Called && List.HandleAllocated() && List.GetItemCount() == 3 && List.GetSelectedIndex() == 2 && List.GetCurrentIndex() == 2 &&
		List.GetCaption() == Caption && !F.App.GetLastException());
	CHECK(NativeSendMessage(List.GetHandle(), LB_GETCOUNT, 0, 0) == 3 && NativeSendMessage(List.GetHandle(), LB_GETCURSEL, 0, 0) == 2);
	for (std::size_t I = 0; I < Partial.size(); ++I)
	{
		std::array<wchar_t, 16> Text{};
		CHECK(NativeSendMessage(List.GetHandle(), LB_GETTEXT, I, reinterpret_cast<LPARAM>(Text.data())) == static_cast<LRESULT>(Partial[I].size()));
		CHECK(std::wstring_view(Text.data()) == Partial[I]);
	}
	RemoveWindowSubclass(List.GetHandle(), TListProjection::Procedure, 0x7C);
	const auto New = List.GetItems();
	for (const auto& Bad : std::array<std::wstring, 4>{ std::wstring(L"a\0b", 3), L"a\nb", L"a\rb", std::wstring(1, wchar_t{ 0xd800 }) })
	{
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				List.SetItems(std::array<std::wstring_view, 1>{ Bad });
			}));
		CHECK(List.GetItems() == New && List.GetSelectedIndex() == 2 && List.HandleAllocated());
	}
	const std::wstring Long(32768, L'x');
	std::vector<std::wstring_view> Large(100000, L"file");
	Large.back() = Long;
	List.SetItems(Large, Large.size() - 1);
	CHECK(NativeSendMessage(List.GetHandle(), LB_GETCOUNT, 0, 0) == 100000);
	CHECK(NativeSendMessage(List.GetHandle(), LB_GETTEXTLEN, 99999, 0) == 32768);
	List.SetItems(Partial, 2);
	CHECK(List.GetItems() == New && List.GetCurrentIndex() == 2 && List.HandleAllocated());
	List.SetGeometry(Dcl::TChildGeometry{ { 20, 65 }, 120, 96 });
	const auto Bounds = [&]
	{
		RECT R{};
		CHECK(GetWindowRect(List.GetHandle(), &R));
		SetLastError(ERROR_SUCCESS);
		CHECK(MapWindowPoints(HWND_DESKTOP, GetParent(List.GetHandle()), reinterpret_cast<POINT*>(&R), 2) || !GetLastError());
		CHECK(R.left == List.GetNativeBounds().value().Left && R.top == List.GetNativeBounds().value().Top &&
			R.right - R.left == List.GetNativeBounds().value().Width && R.bottom - R.top == List.GetNativeBounds().value().Height);
	};
	Bounds();
	List.SetGeometry(Dcl::TChildGeometry{ { 20, 65 }, 180, 140 });
	Bounds();
	HFONT Font = CreateFontW(-30, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
		DEFAULT_PITCH, L"Segoe UI");
	CHECK(Font);
	const auto OldFont = NativeSendMessage(List.GetHandle(), WM_GETFONT, 0, 0);
	NativeSendMessage(List.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Font), TRUE);
	Bounds();
	CHECK(List.GetCurrentIndex() == 2 && List.GetSelectedIndex() == 2);
	NativeSendMessage(List.GetHandle(), WM_SETFONT, OldFont, TRUE);
	CHECK(DeleteObject(Font));
	const auto BeforePreparedEvents = F.Selections;
	const TStringList PreparedItems(std::array<std::wstring_view, 2>{ L"prepared", L"last" });
	auto Prepared =
		Type.PrepareEdit(List, std::array{ TPropertyAssignment{ "Items", PreparedItems }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 1 } } });
	CHECK(List.GetItems() == New && List.GetSelectedIndex() == 2 && NativeSendMessage(List.GetHandle(), LB_GETCOUNT, 0, 0) == 3);
	Prepared.Apply();
	CHECK(Prepared.WasPublished() && List.GetItems() == PreparedItems && List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 1 &&
		NativeSendMessage(List.GetHandle(), LB_GETCOUNT, 0, 0) == 2 && NativeSendMessage(List.GetHandle(), LB_GETCURSEL, 0, 0) == 1 &&
		F.Selections == BeforePreparedEvents);
	auto Nested = Type.PrepareEdit(
		List, std::array{ TPropertyAssignment{ "Items", TStringList(Partial) }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 0 } } });
	TListProjection PreparedReentry{ List, true };
	CHECK(SetWindowSubclass(List.GetHandle(), TListProjection::Procedure, 0x7D, reinterpret_cast<DWORD_PTR>(&PreparedReentry)));
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Nested.Apply();
			  }) &&
		Nested.WasPublished() && PreparedReentry.Called && List.HandleAllocated() && List.GetItems() == TStringList(Partial) &&
		List.GetSelectedIndex() == 2 && List.GetCurrentIndex() == 2 && NativeSendMessage(List.GetHandle(), LB_GETCOUNT, 0, 0) == 3 &&
		NativeSendMessage(List.GetHandle(), LB_GETCURSEL, 0, 0) == 2);
	CHECK(RemoveWindowSubclass(List.GetHandle(), TListProjection::Procedure, 0x7D));
	auto StaleSelection = Type.PrepareEdit(List, std::array{ TPropertyAssignment{ "SelectedIndices", TIndexSet{ 0 } } });
	NativeSendMessage(List.GetHandle(), LB_SETCURSEL, 0, 0);
	Notify(F, List.GetHandle(), LBN_SELCHANGE);
	CHECK(!StaleSelection.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				StaleSelection.Apply();
			}) &&
		!StaleSelection.WasPublished() && List.GetSelectedIndex() == 2 && List.GetCurrentIndex() == 0);
	auto FailedProjection = Type.PrepareEdit(List,
		std::array{ TPropertyAssignment{ "Items", TStringList(std::array<std::wstring_view, 1>{ L"committed" }) },
			TPropertyAssignment{ "SelectedIndices", TIndexSet{ 0 } } });
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
	CHECK(Throws<std::system_error>(
			  [&]
			  {
				  FailedProjection.Apply();
			  }) &&
		FailedProjection.WasPublished() && !List.HandleAllocated() && List.GetItemCount() == 1 && List.GetSelectedIndex() == 0);
	List.Realize();
	CHECK(List.GetCurrentIndex() == 0 && NativeSendMessage(List.GetHandle(), LB_GETCOUNT, 0, 0) == 1 && !F.App.GetLastException());
	std::printf("PREPARED_SELECTION_LIST group_atomic=1 current_selection_stale=1 quiet=1 committed_on_projection_failure=1\n");
	List.SetItems(Views, 0);
}
