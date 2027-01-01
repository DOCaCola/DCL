#pragma once
#include <dcl/windows_html_help.hpp>
#include <windows.h>
#include <shellapi.h>

namespace Dcl::Detail
{
	struct THtmlHelpTestAccess
	{
		// A real shell open launches the user's registered browser or HTML application.
		DCL_API static void SubstituteOpener(decltype(&ShellExecuteExW) Opener) noexcept;
	};
} // namespace Dcl::Detail
