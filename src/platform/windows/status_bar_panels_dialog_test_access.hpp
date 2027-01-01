#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TStatusBarPanelsDialogAccess
	{
		static std::exception_ptr Error(const TStatusBarPanelsDialog& D)
		{
			return D.OperationError_;
		}

		DCL_API static bool Pending(const TStatusBarPanelsDialog&);
		DCL_API static bool Aborted(const TStatusBarPanelsDialog&);
		DCL_API static bool PinnedCurrent(const TStatusBarPanelsDialog&);
		DCL_API static void Visibility(int);
		DCL_API static int Visibility();
		DCL_API static void Opened(void (*)(TStatusBarPanelsDialog&));
		DCL_API static TListView& Grid(TStatusBarPanelsDialog&);
		DCL_API static TToolBar& Toolbar(TStatusBarPanelsDialog&);
		DCL_API static TTextEdit& Text(TStatusBarPanelsDialog&);
		DCL_API static TTextEdit& Width(TStatusBarPanelsDialog&);
		DCL_API static TComboBox& Kind(TStatusBarPanelsDialog&);
		DCL_API static TComboBox& Stretch(TStatusBarPanelsDialog&);
		DCL_API static TButton& Ok(TStatusBarPanelsDialog&);
		DCL_API static TButton& Cancel(TStatusBarPanelsDialog&);
		DCL_API static void Add(TStatusBarPanelsDialog&);
		DCL_API static void Remove(TStatusBarPanelsDialog&);
		DCL_API static void Move(TStatusBarPanelsDialog&, int);
		DCL_API static std::wstring_view Status(TStatusBarPanelsDialog&);
		DCL_API static TStatusBarPanelCollection Draft(TStatusBarPanelsDialog&);
	};
}
