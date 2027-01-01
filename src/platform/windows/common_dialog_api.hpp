#pragma once
#include "system_library.hpp"
#include <commdlg.h>

namespace Dcl::Detail
{
	struct TCommonDialogApi
	{
		TSystemLibrary Library{ L"comdlg32.dll" };
		decltype(&::GetOpenFileNameW) OpenFile = Library.Get<decltype(OpenFile)>("GetOpenFileNameW");
		decltype(&::GetSaveFileNameW) SaveFile = Library.Get<decltype(SaveFile)>("GetSaveFileNameW");
		decltype(&::ChooseFontW) Font = Library.Get<decltype(Font)>("ChooseFontW");
		decltype(&::ChooseColorW) Color = Library.Get<decltype(Color)>("ChooseColorW");
		decltype(&::FindTextW) Find = Library.Get<decltype(Find)>("FindTextW");
		decltype(&::ReplaceTextW) Replace = Library.Get<decltype(Replace)>("ReplaceTextW");
		decltype(&::PrintDlgW) Print = Library.Get<decltype(Print)>("PrintDlgW");
		decltype(&::PageSetupDlgW) PageSetup = Library.Get<decltype(PageSetup)>("PageSetupDlgW");
		decltype(&::CommDlgExtendedError) ExtendedError = Library.Get<decltype(ExtendedError)>("CommDlgExtendedError");
	};

	inline const TCommonDialogApi& CommonDialogApi()
	{
		static const TCommonDialogApi Api;
		return Api;
	}
}
