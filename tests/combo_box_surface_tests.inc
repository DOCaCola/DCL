void ComboDesignInput(TFixture& F, TComboBox& Combo)
{
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(Combo.GetHandle(), &Info));
	CHECK(!(GetWindowLongPtrW(Combo.GetHandle(), GWL_STYLE) & WS_TABSTOP));
	std::vector<HWND> Windows{ Combo.GetHandle(), Info.hwndItem, Info.hwndList };
	std::sort(Windows.begin(), Windows.end());
	Windows.erase(std::unique(Windows.begin(), Windows.end()), Windows.end());
	CHECK(Windows.size() == (Combo.GetStyle() == TComboBoxStyle::DropDown ? 3 : 2));
	for (const auto Window : Windows)
	{
		const auto Inputs = F.Surface->Inputs;
		const auto Focus = GetFocus();
		CHECK(!IsWindowVisible(F.Surface->GetHandle()));
		SendMessageW(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 4));
		POINT Point{ 3, 4 };
		CHECK(MapWindowPoints(Window, F.Surface->GetHandle(), &Point, 1));
		CHECK(F.Surface->Inputs == Inputs + 1 && F.Surface->Last.Target.Get() == &Combo &&
			F.Surface->Last.SurfacePosition == F.Surface->SurfacePixelsToLogical({ Point.x, Point.y }) && GetFocus() == Focus);
		SendMessageW(Window, WM_LBUTTONUP, 0, MAKELPARAM(3, 4));
		const auto Contexts = F.Surface->Contexts;
		SendMessageW(Window, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Window), MAKELPARAM(-1, -1));
		CHECK(F.Surface->Contexts == Contexts + 1 && F.Surface->Last.Target.Get() == &Combo);
		for (const auto Message :
			{ WM_CHAR, WM_IME_STARTCOMPOSITION, WM_IME_COMPOSITION, WM_IME_ENDCOMPOSITION, WM_CUT, WM_COPY, WM_PASTE, WM_CLEAR, WM_UNDO })
			SendMessageW(Window, Message, L'x', 0);
		SendMessageW(Window, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"forbidden"));
	}
	for (const auto Code : { CBN_SELCHANGE, CBN_EDITCHANGE, CBN_ERRSPACE })
		SendMessageW(F.Root->GetHandle(), WM_COMMAND, MAKEWPARAM(Combo.GetControlId(), Code), reinterpret_cast<LPARAM>(Combo.GetHandle()));
	SendMessageW(Combo.GetHandle(), WM_COMMAND, MAKEWPARAM(0, EN_MAXTEXT), reinterpret_cast<LPARAM>(Info.hwndItem));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Combo.SetDroppedDown(true);
		}));
	SendMessageW(Combo.GetHandle(), CB_SHOWDROPDOWN, TRUE, 0);
	CHECK(!Combo.GetDroppedDown() && !IsWindowVisible(Info.hwndList) && Combo.GetSelectedIndex() == 1 && Combo.GetCurrentIndex() == 1 &&
		Combo.GetText() == L"second" && Combo.GetEditText() == L"second" && Combo.GetEditStatus() == TTextEditStatus::Ready);
	for (const auto Window : Windows)
	{
		CHECK(PostMessageW(Window, WM_CHAR, L'x', 0));
		CHECK(PostMessageW(Window, WM_IME_STARTCOMPOSITION, 0, 0));
		CHECK(PostMessageW(Window, WM_CLEAR, 0, 0));
		CHECK(PostMessageW(Window, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Window), MAKELPARAM(-1, -1)));
	}
	CHECK(PostMessageW(F.Finish->GetHandle(), WM_APP + 0xDC9, 29, 0));
	F.Surface->RefreshView();
	MSG Message{};
	CHECK(PeekMessageW(&Message, F.Finish->GetHandle(), WM_APP + 0xDC9, WM_APP + 0xDC9, PM_REMOVE) && Message.wParam == 29);
	for (const auto Window : Windows)
		CHECK(!IsWindow(Window));
	CHECK(Combo.HandleAllocated() && Combo.GetCurrentIndex() == 1 && Combo.GetEditText() == L"second" && !F.Application.GetLastException());
}
