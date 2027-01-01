#pragma once
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TButtonInstalledView
	{
		std::wstring Caption = L"", Hint = L"", Shortcut = L"";
		TComponentRef<TAction> Action;
		HWND Window = nullptr;
		std::uint64_t NativeGeneration = 0;
		bool Enabled = true;
		int Check = 0;
	};
}
