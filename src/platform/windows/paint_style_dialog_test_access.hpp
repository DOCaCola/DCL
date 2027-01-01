#pragma once
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TPaintStyleDialogAccess
	{
		DCL_API static void Opened(void (*)(TPaintStyleDialog&));
		DCL_API static int Visibility();
		DCL_API static void Visibility(int);
		DCL_API static void Refresh(TPaintStyleDialog&);

		static TComboBox& Style(TPaintStyleDialog& D)
		{
			return *D.Style_;
		}

		static TComboBox& Mode(TPaintStyleDialog& D)
		{
			return *D.Mode_;
		}

		static TTextEdit& Width(TPaintStyleDialog& D)
		{
			return *D.Width_;
		}

		static TButton& Color(TPaintStyleDialog& D)
		{
			return *D.Color_;
		}

		static TButton& Ok(TPaintStyleDialog& D)
		{
			return *D.Ok_;
		}

		static TButton& Cancel(TPaintStyleDialog& D)
		{
			return *D.Cancel_;
		}

		static const TPropertyDialogValue& Draft(TPaintStyleDialog& D)
		{
			return D.Draft_;
		}
	};
}
