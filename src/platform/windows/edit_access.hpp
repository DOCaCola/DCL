#pragma once
#include <optional>

namespace Dcl
{
	class TSearchBox;
}

namespace Dcl::Detail
{
	struct TEditAccess
	{
		static void UseEditFrame(TWinControl&);
		static std::optional<TDecimal> ReadValue(const TNumericUpDown&, std::wstring_view);

		static std::optional<double> ReadValue(const TNumberBox& C, std::wstring_view Text)
		{
			return C.ReadValue(Text);
		}

		static void ProjectReadOnly(TCustomEditBox&);
		static void ValidateTextHint(std::wstring_view);
		static void ProjectTextHint(TCustomEditBox&);

		static auto& Parts(TCustomEditBox& C)
		{
			return *C.Parts_;
		}

		static HWND Child(TCustomEditBox&, const wchar_t*, DWORD Style, DWORD Ex, int Id);
		static void CreateButtons(TCustomEditBox&);
		static void CreateSpin(TCustomEditBox&);
		static bool Ready(TCustomEditBox&);
		static bool TextChanged(TCustomEditBox&, UINT, WPARAM, LPARAM);
		static void Change(TCustomEditBox&);
		static int ButtonClick(TCustomEditBox&, UINT, WPARAM, LPARAM);
		static std::optional<int> SpinDelta(TCustomEditBox&, UINT, LPARAM);
		static void Release(TCustomEditBox&);
		static void Layout(TCustomEditBox&, UINT EditorFlags);
		static void Project(TCustomEditBox&, std::wstring_view);
		static void Font(TCustomEditBox&, WPARAM);
		static bool Message(TCustomEditBox&, UINT, WPARAM, LPARAM, LRESULT&);

		static void HotKeyChanged(THotKey&);
		static void ProjectHotKey(THotKey&);
		static LRESULT CALLBACK ChildProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
		// A search box shows its button in the nonclient area of its edit window.
		// Inside a docked tool the field and the button use the tool-window colors.
		static RECT SearchButtonBounds(const TSearchBox&);
		static std::wstring SearchButtonName(const TSearchBox&);
		static void ActivateSearchButton(TSearchBox&);
		static void UpdateSearchButton(TSearchBox&);
		static bool ToolLook(const TCustomEditBox&);
		static std::optional<LRESULT> SearchPaint(TSearchBox&, HWND, UINT, WPARAM, LPARAM);
		static std::optional<LRESULT> SearchInput(TSearchBox&, HWND, UINT, WPARAM, LPARAM);
		static bool SearchColors(TSearchBox&, HDC, LRESULT&);
		static void PaintSearchFrame(TSearchBox&, HWND, HDC);
		static void RedrawSearch(HWND);

		static std::wstring KeyText(const THotKey& C)
		{
			return C.GetHotKeyText();
		}

		static void KeyText(THotKey& C, std::wstring_view S)
		{
			C.SetHotKeyText(S);
		}

		static void CommitSpin(TCustomEditBox&);
		static bool Commit(TCustomEditBox&, std::wstring_view);

		static int ParseHotKey(std::wstring_view);
		struct TWrite;
	};
} // namespace Dcl::Detail
