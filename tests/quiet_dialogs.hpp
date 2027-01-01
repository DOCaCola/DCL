#pragma once
#include "../src/platform/windows/question_test_access.hpp"
#include <system_error>

namespace Dcl::Tests
{
	inline void QuietDialogs()
	{
		// Native message boxes signal the icon type. Task dialogs can display the same icon
		// by handle without requesting the sound associated with a stock icon identifier.
		static const Detail::TDialogTestAccess Quiet{ [](UINT& Flags)
			{
				Flags &= ~MB_ICONMASK;
			},
			[](TASKDIALOGCONFIG& Page)
			{
				if (Page.dwFlags & TDF_USE_HICON_MAIN)
					return;
				const auto Stock = Page.pszMainIcon;
				const auto Resource = Stock == TD_WARNING_ICON ? IDI_WARNING
					: Stock == TD_ERROR_ICON                   ? IDI_ERROR
					: Stock == TD_INFORMATION_ICON             ? IDI_INFORMATION
															   : nullptr;
				if (!Resource)
					return;
				const auto Icon = LoadIconW(nullptr, Resource);
				if (!Icon)
					throw std::system_error(GetLastError(), std::system_category(), "Load dialog icon");
				Page.hMainIcon = Icon;
				Page.dwFlags |= TDF_USE_HICON_MAIN;
			} };
		Detail::TDialogTestAccess::Presentation = &Quiet;
	}
}
