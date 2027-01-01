#pragma once
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TAccessibleTextDialogAccess
	{
		DCL_API static void Opened(void (*)(TAccessibleTextDialog&));
		DCL_API static bool ActorArmed();
		DCL_API static int Visibility();
		DCL_API static void Visibility(int);
		DCL_API static void Refresh(TAccessibleTextDialog&);

		static TComboBox& Mode(TAccessibleTextDialog& D)
		{
			return *D.Mode_;
		}

		static TTextEdit& Text(TAccessibleTextDialog& D)
		{
			return *D.Text_;
		}

		static TButton& Ok(TAccessibleTextDialog& D)
		{
			return *D.Ok_;
		}

		static TButton& Cancel(TAccessibleTextDialog& D)
		{
			return *D.Cancel_;
		}

		static std::wstring_view Status(TAccessibleTextDialog& D)
		{
			return D.Status_->GetCaption();
		}
	};
}
