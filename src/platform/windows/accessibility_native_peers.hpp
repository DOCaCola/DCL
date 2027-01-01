#pragma once
#include <dcl/windows.hpp>

namespace Dcl
{
	class TButtonControl;
	class TTabControl;
}

namespace Dcl::Detail
{
	int AccessibleRowIndex(std::wstring_view Text);
	std::wstring DefaultHeaderName(HWND Window = nullptr);
	void SelectAccessibleTab(TTabControl&, int Index);

	struct TNativeButtonRead
	{
		std::wstring_view Caption, Shortcut, Hint;
		bool Enabled;
		int Check;
	};

	DCL_API TNativeButtonRead NativeAccessibleButtonRead(const TButtonControl&);
	DCL_API std::wstring AccessibleCaption(std::wstring_view, bool MenuCaption = false);
	DCL_API TAccessibleSnapshot ReadNativeAccessibleControl(
		const TWinControl&, TAccessibleRole, bool Caption, bool Focusable, bool MnemonicRoute = false);
	DCL_API std::vector<TAccessibleReference> NativeAccessibleChildren(const TWinControl&);
	DCL_API void NativeAccessibleDialogChanged(TControl&);
	DCL_API void NativeAccessibleSubtreeChanged(TWinControl&);
}
