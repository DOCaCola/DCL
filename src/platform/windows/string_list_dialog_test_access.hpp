#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TStringListDialogAccess
	{
		static std::exception_ptr Error(const TStringListDialog& D)
		{
			return D.OperationError_;
		}

		DCL_API static void Visibility(int ShowCommand);
		DCL_API static int Visibility();
		DCL_API static void Refresh(TStringListDialog&);
		DCL_API static bool Pending(const TStringListDialog&);
		DCL_API static void Opened(void (*Actor)(TStringListDialog&));
		DCL_API static TTextEdit& Text(TStringListDialog& Dialog);
		DCL_API static TButton& Ok(TStringListDialog& Dialog);
		DCL_API static TButton& Clear(TStringListDialog& Dialog);
		DCL_API static TButton& Cancel(TStringListDialog& Dialog);
		DCL_API static std::wstring_view Status(TStringListDialog& Dialog);
	};
}
