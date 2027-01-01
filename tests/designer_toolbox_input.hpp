#pragma once
#include "native_callback.hpp"
#include "scoped_keyboard_state.hpp"
#include "designer_test_access.hpp"
#include "test_support.hpp"

namespace DclTests
{
	// Arms a toolbox class with a click on its item in the toolbox list. Keyboard
	// navigation of the toolbox has its own scenario.
	inline void DesignerToolboxInput(DclDesigner::TDesignerShell& Shell, std::string_view Class)
	{
		TNativeActorBoundary Actor("toolbox selection");
		auto& List = RequireComponent<Dcl::TListView>(Shell, "Toolbox");
		const auto& Items = List.GetItems();
		std::size_t Index = 0;
		while (Index < Items.GetCount() && Items.Get(Index).Key != Class)
			++Index;
		if (Index == Items.GetCount())
			throw std::logic_error("Missing toolbox class: " + std::string(Class));
		const auto Window = List.GetHandle();
		auto& Session = DclDesigner::TDesignerTestAccess::Session(Shell);
		const auto Snapshot = Session.GetSnapshot();
		const auto History = Session.GetUndoCount();
		NativeSendMessage(Window, LVM_ENSUREVISIBLE, Index, FALSE);
		RECT Bounds{};
		Bounds.left = LVIR_LABEL;
		CHECK(NativeSendMessage(Window, LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Bounds)));
		const auto Position = MAKELPARAM((Bounds.left + Bounds.right) / 2, (Bounds.top + Bounds.bottom) / 2);
		CHECK(PostMessageW(Window, WM_LBUTTONUP, 0, Position));
		NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, Position);
		MSG Up{};
		if (PeekMessageW(&Up, Window, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE))
			DispatchMessageW(&Up);
		CHECK(!GetCapture());
		CHECK(List.GetSelectedKey() == Class);
		CHECK(Session.GetUndoCount() == History && Session.GetSnapshot().GetDocument() == Snapshot.GetDocument());
		DclDesigner::TDesignerTestAccess::Settle(Shell);
	}

	inline void DesignerTrayBackgroundInput(DclDesigner::TDesignerShell& Shell)
	{
		TNativeActorBoundary Actor("tray background click");
		auto& Tray = RequireComponent<Dcl::TListView>(Shell, "ComponentTray");
		const auto Window = Tray.GetHandle();
		RECT Client{};
		CHECK(GetClientRect(Window, &Client));
		const POINT Point{ Client.right - 4, Client.bottom - 4 };
		CHECK(Tray.HitTest({ Point.x, Point.y }).empty());
		const auto Position = MAKELPARAM(Point.x, Point.y);
		CHECK(PostMessageW(Window, WM_LBUTTONUP, 0, Position));
		NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, Position);
		MSG Up{};
		if (PeekMessageW(&Up, Window, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE))
			DispatchMessageW(&Up);
		CHECK(!GetCapture());
		DclDesigner::TDesignerTestAccess::Settle(Shell);
	}

}
