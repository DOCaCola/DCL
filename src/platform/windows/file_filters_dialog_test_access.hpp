#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TFileFiltersDialogAccess
	{
		static std::exception_ptr Error(const TFileFiltersDialog& D)
		{
			return D.OperationError_;
		}

		DCL_API static void Visibility(int);
		DCL_API static int Visibility();
		DCL_API static void Opened(void (*)(TFileFiltersDialog&));
		DCL_API static TListView& Grid(TFileFiltersDialog&);
		DCL_API static TToolBar& Toolbar(TFileFiltersDialog&);
		DCL_API static TTextEdit& Caption(TFileFiltersDialog&);
		DCL_API static TTextEdit& Pattern(TFileFiltersDialog&);
		DCL_API static TComboBox& Configured(TFileFiltersDialog&);
		DCL_API static TButton& Ok(TFileFiltersDialog&);
		DCL_API static TButton& Cancel(TFileFiltersDialog&);
		DCL_API static TFileDialogFilterEditValue Draft(const TFileFiltersDialog&);
		DCL_API static std::wstring_view Status(const TFileFiltersDialog&);
		DCL_API static bool Pending(const TFileFiltersDialog&);
		DCL_API static bool PinnedCurrent(const TFileFiltersDialog&);
		DCL_API static void Add(TFileFiltersDialog&);
		DCL_API static void Accept(TFileFiltersDialog&);
	};
}
