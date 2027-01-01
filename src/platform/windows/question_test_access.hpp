#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_dialogs.hpp>
#include <commctrl.h>

namespace Dcl::Detail
{
	// Optional presentation hooks installed once before automated UI checks start their worker threads.
	struct TDialogTestAccess
	{
		void (*MessageBoxOptions)(UINT&);
		void (*TaskOptions)(TASKDIALOGCONFIG&);
		DCL_API static const TDialogTestAccess* Presentation;
	};

	struct TQuestionTestAccess
	{
		DCL_API static TASKDIALOGCONFIG Configuration(const TQuestionOptions& Options);
		DCL_API static void Created(void (*Actor)(HWND, const TQuestionOptions&));
	};
}
