#pragma once
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TCivilDialogAccess
	{
		DCL_API static void Opened(void (*)(TCivilDialog&));
		DCL_API static bool ActorArmed();
		DCL_API static int Visibility();
		DCL_API static void Visibility(int);
		DCL_API static void Refresh(TCivilDialog&);

		static TComboBox& Mode(TCivilDialog& D)
		{
			return *D.Mode_;
		}

		static TTextEdit& Text(TCivilDialog& D)
		{
			return *D.Text_;
		}

		static TTextEdit& Time(TCivilDialog& D)
		{
			return *D.Time_;
		}

		static TButton& Ok(TCivilDialog& D)
		{
			return *D.Ok_;
		}

		static TButton& Cancel(TCivilDialog& D)
		{
			return *D.Cancel_;
		}

		static std::wstring_view Status(TCivilDialog& D)
		{
			return D.Status_->GetCaption();
		}
	};
} // namespace Dcl::Detail
