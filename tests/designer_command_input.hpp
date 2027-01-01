#pragma once
#include "native_callback.hpp"
#include "designer_test_access.hpp"
#include <commctrl.h>

namespace DclTests
{
	inline bool IsToolbarCommand(DclDesigner::TDesignerCommandKey Key)
	{
		using K = DclDesigner::TDesignerCommandKey;
		return Key == K::New || Key == K::Open || Key == K::Save || Key == K::Undo || Key == K::Redo || Key == K::Delete;
	}

	// The designer toolbar is a band of the toolbar tray.
	inline HWND DesignerToolbarWindow(HWND Shell)
	{
		return GetDlgItem(GetDlgItem(Shell, DclDesigner::ToolbarTrayControlId), DclDesigner::ToolbarControlId);
	}

	inline void DesignerCommandInput(DclDesigner::TDesignerShell& Shell, DclDesigner::TDesignerCommandKey Key)
	{
		TNativeActorBoundary Actor("designer command");
		using namespace DclDesigner;
		const Dcl::TComponentRef<TDesignerShell> Self(Shell);
		const auto Window = Shell.GetHandle();
		if (IsToolbarCommand(Key))
		{
			const auto Toolbar = DesignerToolbarWindow(Window);
			const auto Id = NativeSendMessage(Window, QueryToolbarCommandId, static_cast<WPARAM>(Key), 0);
			RECT Rect{};
			if (!Toolbar || !Id || !NativeSendMessage(Toolbar, TB_GETRECT, Id, reinterpret_cast<LPARAM>(&Rect)))
				throw std::logic_error("Designer toolbar command is unavailable.");
			const auto Point = MAKELPARAM((Rect.left + Rect.right) / 2, (Rect.top + Rect.bottom) / 2);
			NativeSendMessage(Toolbar, WM_LBUTTONDOWN, MK_LBUTTON, Point);
			if (Self && Self.Get()->HandleAllocated() && DesignerToolbarWindow(Self.Get()->GetHandle()) == Toolbar)
				NativeSendMessage(Toolbar, WM_LBUTTONUP, 0, Point);
		}
		else if (Key == TDesignerCommandKey::SaveAs || Key == TDesignerCommandKey::Exit || Key == TDesignerCommandKey::StatusDetails ||
			Key == TDesignerCommandKey::Pointer || Key == TDesignerCommandKey::RetryPreview || Key >= TDesignerCommandKey::ToggleToolbox)
		{
			// Choosing the menu bar item runs its action, as the dropdown does.
			TDesignerTestAccess::MenuItem(Shell, Key).Execute();
		}
		else
		{
			const auto Button = reinterpret_cast<HWND>(NativeSendMessage(Window, QueryControlWindow, static_cast<WPARAM>(Key), 0));
			if (!Button)
				throw std::logic_error("Designer command control is unavailable.");
			NativeSendMessage(Button, BM_CLICK, 0, 0);
		}
		if (Self)
			TDesignerTestAccess::Settle(*Self.Get());
	}
}
