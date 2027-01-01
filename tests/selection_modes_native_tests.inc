void SelectionModesNative()
{
	TFixture F;
	auto& List = *F.List;
	const std::array<std::wstring_view, 4> Labels{ L"a long label that continues well outside the visible width of the list and scrolls horizontally",
		L"b", L"b", L"d" };
	List.SetItems(Labels, 1);
	List.HorizontalExtent = 720;
	List.SetSelectionMode(TSelectionMode::MultiSimple);
	List.SetSelectedIndices(TIndexSet{ 1, 3 });
	CHECK((List.GetSelectedIndices() == TIndexSet{ 1, 3 } && List.GetCurrentIndices() == TIndexSet{ 1, 3 }));
	CHECK(List.GetSelectedIndex() == 1 && List.GetSelectedCount() == 2 && List.IsSelected(3));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			List.SetSelectionMode(static_cast<TSelectionMode>(99));
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			List.SetSelected(4, false);
		}));
	F.Show();
	const auto StyleMask = LBS_NOSEL | LBS_MULTIPLESEL | LBS_EXTENDEDSEL;
	const auto CheckNative = [&](DWORD Expected)
	{
		CHECK((GetWindowLongPtrW(List.GetHandle(), GWL_STYLE) & StyleMask) == Expected);
		const auto Current = List.GetCurrentIndices();
		if (List.GetSelectionMode() == TSelectionMode::MultiSimple || List.GetSelectionMode() == TSelectionMode::MultiExtended)
		{
			CHECK(NativeSendMessage(List.GetHandle(), LB_GETSELCOUNT, 0, 0) == static_cast<LRESULT>(Current.GetCount()));
			for (std::size_t I = 0; I < Labels.size(); ++I)
				CHECK(bool(NativeSendMessage(List.GetHandle(), LB_GETSEL, I, 0)) == Current.Contains(I));
		}
		else if (List.GetSelectionMode() == TSelectionMode::One)
			CHECK(
				NativeSendMessage(List.GetHandle(), LB_GETCURSEL, 0, 0) == (Current.GetCount() ? static_cast<LRESULT>(Current.GetItem(0)) : LB_ERR));
		std::printf("SELECTION_MODE_NATIVE mode=%d configured=%zu current=%zu callbacks=%u%c", static_cast<int>(List.GetSelectionMode()),
			List.GetSelectedCount(), List.GetCurrentSelectedCount(), F.Selections, 10);
	};
	CheckNative(LBS_MULTIPLESEL);
	NativeSendMessage(List.GetHandle(), LB_SETSEL, FALSE, -1);
	NativeSendMessage(List.GetHandle(), LB_SETSEL, TRUE, 0);
	NativeSendMessage(List.GetHandle(), LB_SETSEL, TRUE, 2);
	NativeSendMessage(List.GetHandle(), LB_SETCARETINDEX, 2, 0);
	NativeSendMessage(List.GetHandle(), LB_SETANCHORINDEX, 0, 0);
	Notify(F, List.GetHandle(), LBN_SELCHANGE);
	const auto Extent = LogicalToPixels(TLogicalSize{ 720, 0 }, *List.GetWindowDpi()).Width;
	NativeSendMessage(List.GetHandle(), WM_HSCROLL, SB_PAGERIGHT, 0);
	CHECK(GetScrollPos(List.GetHandle(), SB_HORZ) > 0);
	CheckNative(LBS_MULTIPLESEL);
	CHECK((List.GetCurrentIndices() == TIndexSet{ 0, 2 } && List.GetSelectedIndices() == TIndexSet{ 1, 3 } && F.Selections == 1));
	Notify(F, List.GetHandle(), LBN_SELCHANGE);
	CHECK(F.Selections == 1);
	List.SetSelectionMode(TSelectionMode::MultiExtended);
	CheckNative(LBS_EXTENDEDSEL);
	CHECK(NativeSendMessage(List.GetHandle(), LB_GETHORIZONTALEXTENT, 0, 0) == Extent);
	CHECK((List.GetCurrentIndices() == TIndexSet{ 0, 2 } && List.GetSelectedIndices() == TIndexSet{ 1, 3 }));
	CHECK(NativeSendMessage(List.GetHandle(), LB_GETCARETINDEX, 0, 0) == 2 && NativeSendMessage(List.GetHandle(), LB_GETANCHORINDEX, 0, 0) == 0);
	const auto Stable = List.GetHandle();
	const auto Generation = Detail::TWidgetTestAccess::ListGeneration(List);
	List.SetSelectionMode(TSelectionMode::MultiExtended);
	CHECK(List.GetHandle() == Stable && Detail::TWidgetTestAccess::ListGeneration(List) == Generation);
	auto Stale = TListBox::StaticClass().PrepareEdit(List, std::array{ TPropertyAssignment{ "SelectedIndices", TIndexSet{ 3 } } });
	NativeSendMessage(List.GetHandle(), LB_SETSEL, FALSE, 0);
	Notify(F, List.GetHandle(), LBN_SELCHANGE);
	CHECK(!Stale.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Stale.Apply();
			}));
	List.SetSelectionMode(TSelectionMode::One);
	CheckNative(0);
	CHECK(List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 2 && F.Selections == 2);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			List.SetSelectedIndices(TIndexSet{ 0, 2 });
		}));
	List.SetSelectionMode(TSelectionMode::None);
	CheckNative(LBS_NOSEL);
	CHECK(!List.GetSelectedIndex() && !List.GetCurrentIndex());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			List.SetSelectedIndex(0);
		}));
	List.SetSelectedIndices({});
	CHECK(F.Selections == 2);
	List.SetSelectionMode(TSelectionMode::MultiSimple);
	List.SetSelectedIndex(3);
	List.SetSelected(1, true);
	List.SetSelectedIndex(2);
	List.SetSelectedIndex(1);
	NativeSendMessage(List.GetHandle(), LB_SETSEL, FALSE, -1);
	NativeSendMessage(List.GetHandle(), LB_SETSEL, TRUE, 0);
	Notify(F, List.GetHandle(), LBN_SELCHANGE);
	List.SetSelectionMode(TSelectionMode::One);
	CHECK(List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 0);
	List.SetSelectionMode(TSelectionMode::MultiSimple);
	List.SetSelectedIndex(2);
	CHECK(List.GetSelectedIndices() == TIndexSet{ 2 } && List.GetCurrentIndices() == TIndexSet{ 2 } && F.Selections == 3);
	const auto Previous = Detail::TWidgetTestAccess::ListGeneration(List);
	const auto Before = List.GetHandle();
	Detail::TWidgetTestAccess::SetListGeneration(List, UINT64_MAX - 4);
	CHECK(Throws<std::overflow_error>(
		[&]
		{
			List.SetSelectionMode(TSelectionMode::One);
		}));
	CHECK(List.GetHandle() == Before && List.GetSelectionMode() == TSelectionMode::MultiSimple && List.GetCurrentIndices() == TIndexSet{ 2 });
	Detail::TWidgetTestAccess::SetListGeneration(List, Previous);
	CHECK(PostMessageW(List.GetHandle(), LB_SETSEL, TRUE, 0));
	List.SetSelectionMode(TSelectionMode::MultiExtended);
	MSG Message{};
	CHECK(!PeekMessageW(&Message, List.GetHandle(), LB_SETSEL, LB_SETSEL, PM_REMOVE));
	CHECK(List.GetCurrentIndices() == TIndexSet{ 2 });
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::SelectRow);
	CHECK(Throws<std::system_error>(
			  [&]
			  {
				  List.SetSelectedIndex(0);
			  }) &&
		!List.HandleAllocated());
	CHECK(List.GetSelectedIndices() == TIndexSet{ 0 });
	List.Realize();
	CheckNative(LBS_EXTENDEDSEL);
	CHECK(!F.App.GetLastException());
	{
		TFixture G;
		auto& C = *G.List;
		C.SetItems(Labels, 1);
		C.SetSelectionMode(TSelectionMode::MultiExtended);
		G.Show();
		const auto ChangeCurrent = [&]
		{
			NativeSendMessage(C.GetHandle(), LB_SETSEL, FALSE, -1);
			NativeSendMessage(C.GetHandle(), LB_SETSEL, TRUE, 0);
			Notify(G, C.GetHandle(), LBN_SELCHANGE);
		};
		ChangeCurrent();
		CHECK(C.GetSelectedIndex() == 1 && C.GetCurrentIndex() == 0);
		auto Explicit = TListBox::StaticClass().PrepareEdit(
			C, std::array{ TPropertyAssignment{ "SelectionMode", std::int64_t{ 1 } }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 1 } } });
		Explicit.Apply();
		CHECK(C.GetSelectedIndex() == 1 && C.GetCurrentIndex() == 0 && G.Selections == 1);
		C.SetSelectionMode(TSelectionMode::MultiExtended);
		ChangeCurrent();
		auto ModeOnly = TListBox::StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "SelectionMode", std::int64_t{ 1 } } });
		ModeOnly.Apply();
		CHECK(C.GetSelectedIndex() == 1 && C.GetCurrentIndex() == 0 && G.Selections == 1);
		C.SetSelectionMode(TSelectionMode::MultiExtended);
		auto Different = TListBox::StaticClass().PrepareEdit(
			C, std::array{ TPropertyAssignment{ "SelectionMode", std::int64_t{ 1 } }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 2 } } });
		Different.Apply();
		CHECK(C.GetSelectedIndex() == 2 && C.GetCurrentIndex() == 2 && G.Selections == 1);
		C.SetSelectionMode(TSelectionMode::MultiExtended);
		ChangeCurrent();
		auto Equal = TListBox::StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "SelectedIndices", TIndexSet{ 2 } } });
		CHECK(!Equal.HasChanges());
		Equal.Apply();
		CHECK(!Equal.WasPublished() && C.GetSelectedIndex() == 2 && C.GetCurrentIndex() == 0 && G.Selections == 2);
		C.SetSelectedIndices(TIndexSet{ 2 });
		CHECK(C.GetCurrentIndex() == 2 && G.Selections == 2);
	}
	{
		TFixture G;
		G.List->SetItems(Labels);
		G.List->SetSelectionMode(TSelectionMode::MultiSimple);
		G.Show();
		const auto Weak = TComponentRef<TListBox>(*G.List);
		const auto Window = G.List->GetHandle();
		G.List->GetOnSelectionChange().BindRuntime(*G.Shell,
			[&](TComponent&)
			{
				G.Shell->Erase(*G.List);
				G.List = nullptr;
			});
		NativeSendMessage(Window, LB_SETSEL, TRUE, 0);
		Notify(G, Window, LBN_SELCHANGE);
		CHECK(!Weak && !G.App.GetLastException());
	}
}
