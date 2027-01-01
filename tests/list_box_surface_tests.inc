struct TListSiblingTraffic
{
	unsigned Calls = 0;

	static LRESULT CALLBACK Procedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Probe = *reinterpret_cast<TListSiblingTraffic*>(Data);
		if (M == LB_SETCURSEL)
		{
			++Probe.Calls;
			return static_cast<LRESULT>(W);
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		return DefSubclassProc(Window, M, W, L);
	}
};

void ListDesignInput(TFixture& F, TListBox& List)
{
	const auto Window = List.GetHandle();
	const auto Inputs = F.Surface->Inputs;
	CHECK(!(GetWindowLongPtrW(Window, GWL_STYLE) & WS_TABSTOP));
	const auto Focus = GetFocus();
	CHECK(!IsWindowVisible(F.Surface->GetHandle()));
	SendMessageW(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 4));
	POINT Point{ 3, 4 };
	CHECK(MapWindowPoints(Window, F.Surface->GetHandle(), &Point, 1));
	CHECK(F.Surface->Inputs == Inputs + 1 && F.Surface->Last.Target.Get() == &List &&
		F.Surface->Last.SurfacePosition == F.Surface->SurfacePixelsToLogical({ Point.x, Point.y }) && GetFocus() == Focus);
	SendMessageW(Window, WM_LBUTTONUP, 0, MAKELPARAM(3, 4));
	for (const UINT Message : { LB_SETCURSEL, LB_SETSEL, LB_SELITEMRANGE, LB_SELITEMRANGEEX, LB_SETCARETINDEX, LB_SETANCHORINDEX })
		SendMessageW(Window, Message, 0, 0);
	SendMessageW(Window, LB_SELECTSTRING, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(L"first"));
	for (const UINT Message : { WM_CHAR, WM_IME_STARTCOMPOSITION, WM_IME_COMPOSITION, WM_IME_ENDCOMPOSITION })
		SendMessageW(Window, Message, L'f', 0);
	for (const UINT Code : { LBN_SELCHANGE, LBN_SELCANCEL, LBN_ERRSPACE, LBN_DBLCLK })
		SendMessageW(F.Root->GetHandle(), WM_COMMAND, MAKEWPARAM(List.GetControlId(), Code), reinterpret_cast<LPARAM>(Window));
	CHECK(List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 1 && SendMessageW(Window, LB_GETCURSEL, 0, 0) == 1);
	List.SetSelectedIndex(0);
	CHECK(List.GetSelectedIndex() == 0 && List.GetCurrentIndex() == 0 && SendMessageW(Window, LB_GETCURSEL, 0, 0) == 0);
	List.SetSelectedIndex(1);
	const auto Contexts = F.Surface->Contexts;
	SendMessageW(Window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(3, 4));
	SendMessageW(Window, WM_RBUTTONUP, 0, MAKELPARAM(3, 4));
	CHECK(F.Surface->Contexts == Contexts + 1 && F.Surface->Last.Target.Get() == &List && List.GetSelectedIndex() == 1 &&
		List.GetCurrentIndex() == 1 && SendMessageW(Window, LB_GETCURSEL, 0, 0) == 1);
	TListSiblingTraffic Native, Custom;
	CHECK(SetWindowSubclass(F.Button->GetHandle(), TListSiblingTraffic::Procedure, 0x7C, reinterpret_cast<DWORD_PTR>(&Native)));
	CHECK(SetWindowSubclass(F.Surface->GetHandle(), TListSiblingTraffic::Procedure, 0x7C, reinterpret_cast<DWORD_PTR>(&Custom)));
	const auto Retire = [&]
	{
		CHECK(PostMessageW(Window, LB_SETCURSEL, 0, 0));
		CHECK(PostMessageW(F.Button->GetHandle(), LB_SETCURSEL, 13, 0));
		CHECK(PostMessageW(F.Surface->GetHandle(), LB_SETCURSEL, 17, 0));
		F.Surface->BeginCapture();
		const auto Generation = F.Surface->GetViewGeneration();
		auto Geometry = std::get<Dcl::TChildGeometry>(List.GetGeometry());
		++Geometry.Position.X;
		List.SetGeometry(Geometry);
		CHECK(F.Surface->GetViewGeneration() == Generation + 1 && F.Surface->IsViewActive() && List.GetHandle() == Window);
		MSG Pending{};
		CHECK(!PeekMessageW(&Pending, Window, LB_SETCURSEL, LB_SETCURSEL, PM_REMOVE));
		CHECK(PeekMessageW(&Pending, F.Button->GetHandle(), LB_SETCURSEL, LB_SETCURSEL, PM_REMOVE));
		CHECK(Pending.hwnd == F.Button->GetHandle() && Pending.wParam == 13);
		CHECK(DispatchMessageW(&Pending) == 13);
		CHECK(PeekMessageW(&Pending, F.Surface->GetHandle(), LB_SETCURSEL, LB_SETCURSEL, PM_REMOVE));
		CHECK(Pending.hwnd == F.Surface->GetHandle() && Pending.wParam == 17);
		CHECK(DispatchMessageW(&Pending) == 17);
	};
	Retire();
	Retire();
	CHECK(Native.Calls == 2 && Custom.Calls == 2);
	CHECK(RemoveWindowSubclass(F.Button->GetHandle(), TListSiblingTraffic::Procedure, 0x7C));
	CHECK(RemoveWindowSubclass(F.Surface->GetHandle(), TListSiblingTraffic::Procedure, 0x7C));
	CHECK(List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 1 && SendMessageW(Window, LB_GETCURSEL, 0, 0) == 1 &&
		!F.Application.GetLastException());
}
