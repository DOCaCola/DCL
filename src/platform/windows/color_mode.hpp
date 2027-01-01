#pragma once
#include <dcl/windows_color_mode.hpp>
#include "native_theme.hpp"
#include <uxtheme.h>
#include <string>

namespace Dcl::Detail
{
	TColorMode ApplicationColorMode() noexcept;
	bool ModernDarkClasses();
	bool Windows11Appearance();
	bool DarkModeEnabled() noexcept;
	void AttachColorModeSession();
	UINT ColorChangeMessage();
	unsigned long long ApplicationColorRevision();
	unsigned long long NativePaletteRevision() noexcept;
	void RegisterColorWindow(HWND);
	void UnregisterColorWindow(HWND);
	void RefreshMenuColors();
	void RefreshApplicationColorMode(bool RefreshPalette);
	void DetachColorModeSession();
	bool UpdateApplicationColorMode(TColorMode);
	void ApplyWindowColorMode(HWND);
	void RefreshCommonDialogColors(HWND Owner);
	COLORREF TaskDialogBodyColor(HWND Child);
	void ApplyWindowTreeColorMode(HWND, bool Refresh = false, bool (*Defer)(HWND, HWND) = nullptr);
	const wchar_t* ExplorerWindowTheme() noexcept;
	HTHEME OpenColorTheme(HWND, const wchar_t*);
	HTHEME OpenColorThemeForDpi(HWND, const wchar_t*, UINT);
	void SetLinkAppearance(HWND, bool Enabled);
	bool HasDockedSearchFrame(HWND);
	bool HasScrollingFrame(HWND);
	bool PointerOutside(HWND);

	// Keep native nonclient painting (including scroll bars) inside the replacement border.
	class TClientEdgeClip
	{
		HRGN Region_{};
		HDC Dc_{};
		int Saved_{};

	public:
		TClientEdgeClip(HWND Window, UINT Message, WPARAM& Parameter);
		TClientEdgeClip(const TClientEdgeClip&) = delete;
		TClientEdgeClip& operator=(const TClientEdgeClip&) = delete;
		~TClientEdgeClip();
	};

	bool HasTabPaneBorder(HWND);
	bool AddressFieldMessage(HWND Window, bool ReadOnly, UINT, WPARAM, LPARAM, LRESULT&);
	bool PaintReadOnlyShortcut(HWND Window, const std::wstring& Text, UINT, WPARAM, LPARAM, LRESULT&);
	bool DarkDatePickerMessage(HWND, UINT, WPARAM, LPARAM, LRESULT&);
	bool DarkTabMessage(HWND, UINT, WPARAM, LPARAM, LRESULT&);
	void PaintDarkProgress(HDC Dc, RECT Bounds, long long Position, long long Span, bool Vertical, int State);
	void PaintDarkHeaderItem(HDC, const RECT&, bool Hot);
	void PaintDarkTabStrip(HWND Window, HDC Dc, const RECT& Strip);
	bool HasControlWindowHandler(HWND);
	bool PaintDarkStatusBar(HWND, UINT, WPARAM, LPARAM, LRESULT&);
	void UseRichEditColors(HWND);
	DWORD WINAPI RichEditSystemColor(int Index);
	void ConfigureDarkNativeControl(HWND, bool Enabled);
	void ApplyDarkMessageBox(HWND);
	bool DarkControlColor(UINT, WPARAM, LPARAM, LRESULT&);
	void DrawSplitButtonArrow(HWND Window, HDC Dc, RECT& Body, bool Enabled);

	struct TDarkPartTheme
	{
		TNativeThemePool& Themes;
		std::wstring_view Class;
		TNativeThemeLease Lease;
		UINT Dpi = 0;
		std::uint64_t Epoch = 0;
		TNativeThemeLease Prepare(UINT Resolution);
	};

	bool DarkNativeCustomDraw(LPARAM, LRESULT&, TDarkPartTheme*);
	bool DrawMenuBitmap(HDC, HBITMAP, int X, int Y, int Width, int Height);
	void DrawDocumentMenuButton(HDC, RECT, HWND Document, UINT Command, UINT Dpi, COLORREF Ink);
	bool DrawDarkMenu(HWND, UINT, LPARAM, HWND Document);
	void PaintDarkMenuEdge(HWND);
	void PaintChildFrame(HWND, HDC);
	constexpr COLORREF DarkViewBackground = RGB(0x29, 0x31, 0x34);
	constexpr COLORREF DarkViewText = RGB(0xe0, 0xe2, 0xe4);
}
