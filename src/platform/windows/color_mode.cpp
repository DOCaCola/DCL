#include "color_mode.hpp"
#include <commctrl.h>
#include <dwmapi.h>
#include <winternl.h>
#include <vssym32.h>
#include <array>
#include <atomic>
#include <mutex>
#include <vector>
#include <algorithm>
#include <string>
#include <system_error>

namespace Dcl
{
	namespace
	{
		constexpr COLORREF Rgb(unsigned Hex)
		{
			return RGB(Hex >> 16, Hex >> 8, Hex);
		}

		// Indexed by the Win32 COLOR_* values. Index 25 is reserved.
		constexpr std::array DarkColors{
			Rgb(0x505050), Rgb(0x101010), Rgb(0x3c5f78), Rgb(0x374b5a), // scrollbar, desktop, captions
			Rgb(0x202020), Rgb(0x383838), Rgb(0x646464), Rgb(0xe0e0e0), // menu, window, frame, menu text
			Rgb(0xe0e0e0), Rgb(0xffffff), Rgb(0x646464), Rgb(0x484848), // window/caption text, borders
			Rgb(0x3c3c3c), Rgb(0x60cdff), Rgb(0x000000), Rgb(0x202020), // workspace, highlight pair, face
			Rgb(0x646464), Rgb(0x808080), Rgb(0xe0e0e0), Rgb(0xc0c0c0), // shadow, disabled, control/inactive text
			Rgb(0x9b9b9b), Rgb(0x484848), Rgb(0x454545), Rgb(0xe0e0e0), // edge highlight, dark shadow, light, info text
			Rgb(0x202020), Rgb(0), Rgb(0x60cdff), Rgb(0x416482), // info background, reserved, hot text, gradient caption
			Rgb(0x557396), Rgb(0x454545), Rgb(0x202020) // inactive gradient caption, menu hover, menu bar
		};
		std::atomic<TColorMode> Requested{ TColorMode::Light };
		std::atomic<bool> Dark{ false };
		std::mutex ModeMutex;
		unsigned NativeSessions = 0;
		std::vector<HWND> FormWindows;
		std::atomic<unsigned long long> ColorRevision{ 0 }, PaletteRevision{ 0 };

		struct TThemeApi
		{
			DWORD Build = 0;
			bool ModernClasses = false;
			using TWindow = bool(WINAPI*)(HWND, bool);
			using TNc = HTHEME(WINAPI*)(HWND, LPCWSTR);
			TWindow AllowWindow = nullptr;
			TNc OpenNonclient = nullptr;
			FARPROC AppMode = nullptr;
			void(WINAPI* Refresh)() = nullptr;
			bool(WINAPI* RefreshContrast)(int) = nullptr;
			void(WINAPI* FlushMenus)() = nullptr;

			TThemeApi()
			{
				RTL_OSVERSIONINFOW Version{ sizeof(Version) };
				auto Query = reinterpret_cast<LONG(WINAPI*)(PRTL_OSVERSIONINFOW)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
				if (!Query || Query(&Version) != 0 || Version.dwBuildNumber < 17763)
					return;
				Build = Version.dwBuildNumber;
				DWORD Revision = 0, Size = sizeof(Revision);
				RegGetValueW(
					HKEY_LOCAL_MACHINE, LR"(SOFTWARE\Microsoft\Windows NT\CurrentVersion)", L"UBR", RRF_RT_REG_DWORD, nullptr, &Revision, &Size);
				ModernClasses = Build > 26200 || ((Build == 26100 || Build == 26200) && Revision >= 6899);
				// uxtheme is a linked dependency and stays loaded with the runtime.
				const auto Theme = GetModuleHandleW(L"uxtheme.dll");
				auto Ordinal = [Theme](WORD N)
				{
					return GetProcAddress(Theme, MAKEINTRESOURCEA(N));
				};
				AllowWindow = reinterpret_cast<TWindow>(Ordinal(133));
				AppMode = Ordinal(135);
				Refresh = reinterpret_cast<decltype(Refresh)>(Ordinal(104));
				RefreshContrast = reinterpret_cast<decltype(RefreshContrast)>(Ordinal(106));
				FlushMenus = reinterpret_cast<decltype(FlushMenus)>(Ordinal(136));
				OpenNonclient = reinterpret_cast<TNc>(Ordinal(49));
			}
		};

		const TThemeApi& ThemeApi()
		{
			static const TThemeApi Api;
			return Api;
		}

		bool WantsDark(TColorMode Mode)
		{
			if (Mode == TColorMode::Light || !ThemeApi().AppMode || !ThemeApi().AllowWindow)
				return false;
			HIGHCONTRASTW Contrast{ sizeof(Contrast) };
			if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0) || (Contrast.dwFlags & HCF_HIGHCONTRASTON))
				return false;
			if (Mode == TColorMode::Dark)
				return true;
			DWORD Light = 1, Size = sizeof(Light);
			return RegGetValueW(HKEY_CURRENT_USER, LR"(Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)", L"AppsUseLightTheme",
					   RRF_RT_REG_DWORD, nullptr, &Light, &Size) == ERROR_SUCCESS &&
				!Light;
		}

		const wchar_t* WindowThemeClass(HWND Window, const wchar_t* Class)
		{
			if (!_wcsicmp(Class, WC_LISTVIEWW) || !_wcsicmp(Class, WC_TREEVIEWW) || !_wcsicmp(Class, L"REBAR"))
				return L"DarkMode_Explorer";
			if (ThemeApi().ModernClasses)
				return L"DarkMode_DarkTheme";
			if (!_wcsicmp(Class, WC_HEADERW))
				return L"DarkMode_ItemsView";
			if (!_wcsicmp(Class, WC_COMBOBOXW) || (!_wcsicmp(Class, WC_EDITW) && !(GetWindowLongPtrW(Window, GWL_STYLE) & (WS_HSCROLL | WS_VSCROLL))))
				return L"DarkMode_CFD";
			return L"DarkMode_Explorer";
		}

#include "common_control_color_imports.inc"
	}

	COLORREF SystemColor(int Index) noexcept
	{
		return Dark.load(std::memory_order_relaxed) && static_cast<unsigned>(Index) < DarkColors.size() ? DarkColors[Index] : GetSysColor(Index);
	}

	HBRUSH SystemColorBrush(int Index)
	{
		if (!Dark.load(std::memory_order_relaxed) || static_cast<unsigned>(Index) >= DarkColors.size())
			return GetSysColorBrush(Index);

		struct TBrushes
		{
			std::mutex Mutex;
			std::array<HBRUSH, DarkColors.size()> Handles{};

			~TBrushes()
			{
				for (auto Brush : Handles)
					if (Brush)
						DeleteObject(Brush);
			}
		};

		static TBrushes Cache;
		std::lock_guard Lock(Cache.Mutex);
		auto& Brush = Cache.Handles[Index];
		if (!Brush && !(Brush = CreateSolidBrush(DarkColors[Index])))
			throw std::system_error(GetLastError(), std::system_category(), "Create dark system brush");
		return Brush;
	}

	bool IsDarkModeEnabled() noexcept
	{
		return Detail::DarkModeEnabled();
	}

	namespace Detail
	{
		bool PointerOutside(HWND Window)
		{
			POINT Cursor{};
			// A client-to-border crossing is still inside the same window.
			return !GetCursorPos(&Cursor) || WindowFromPoint(Cursor) != Window;
		}

		TClientEdgeClip::TClientEdgeClip(HWND Window, UINT Message, WPARAM& Parameter)
		{
			const bool Edge = (GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) != 0;
			if (!Edge && !(GetWindowLongPtrW(Window, GWL_STYLE) & WS_BORDER))
				return;
			RECT R{};
			GetWindowRect(Window, &R);
			const auto Dpi = GetDpiForWindow(Window);
			if (Message == WM_PRINT)
				OffsetRect(&R, -R.left, -R.top);
			InflateRect(
				&R, -GetSystemMetricsForDpi(Edge ? SM_CXEDGE : SM_CXBORDER, Dpi), -GetSystemMetricsForDpi(Edge ? SM_CYEDGE : SM_CYBORDER, Dpi));
			if (Message == WM_PRINT)
			{
				Dc_ = reinterpret_cast<HDC>(Parameter);
				Saved_ = SaveDC(Dc_);
				if (Saved_)
					IntersectClipRect(Dc_, R.left, R.top, R.right, R.bottom);
			}
			else
			{
				// WM_NCPAINT supplies a screen region, or 1 for the entire frame.
				Region_ = CreateRectRgnIndirect(&R);
				if (Parameter > 1)
					CombineRgn(Region_, Region_, reinterpret_cast<HRGN>(Parameter), RGN_AND);
				Parameter = reinterpret_cast<WPARAM>(Region_);
			}
		}

		TClientEdgeClip::~TClientEdgeClip()
		{
			if (Region_)
				DeleteObject(Region_);
			if (Saved_)
				RestoreDC(Dc_, Saved_);
		}

		void ApplyTaskDialogTheme(HWND Dialog)
		{
			if (!DarkModeEnabled())
				return;
			ApplyWindowTreeColorMode(Dialog);
			SetWindowTheme(Dialog, L"DarkMode_Explorer", nullptr);
			EnumChildWindows(
				Dialog,
				[](HWND Child, LPARAM) -> BOOL
				{
					wchar_t Class[64]{};
					GetClassNameW(Child, Class, 64);
					if (!_wcsicmp(Class, L"DirectUIHWND") || !_wcsicmp(Class, L"CtrlNotifySink") || !_wcsicmp(Class, L"Button"))
						SetWindowTheme(Child, L"DarkMode_Explorer", nullptr);
					return TRUE;
				},
				0);
		}

		HRESULT ShowNativeTaskDialog(const TASKDIALOGCONFIG& Config, int& Button, int& Radio, BOOL& Verified)
		{
			TTaskDialogColors Colors(Config.hwndParent);
			return TaskDialogIndirect(&Config, &Button, &Radio, &Verified);
		}

		void SetTaskDialogThemeWindow(HWND Window)
		{
			if (TaskDialogColors)
			{
				TaskDialogColors->Window = Window;
				TaskDialogColors->PrepareThemes(Window);
			}
		}

		COLORREF TaskDialogBodyColor(HWND Child)
		{
			const HWND Root = GetAncestor(Child, GA_ROOT);
			for (auto* Dialog = TaskDialogColors; Dialog; Dialog = Dialog->Previous)
			{
				if (Dialog->Window == Root)
				{
					Dialog->PrepareThemes(Root);
					COLORREF Color{};
					if (SUCCEEDED(GetThemeColor(Dialog->Monitor.DarkTheme, TDLG_PRIMARYPANEL, 0, TMT_FILLCOLOR, &Color)))
						return Color;
					break;
				}
			}
			return CLR_INVALID;
		}

		TColorMode ApplicationColorMode() noexcept
		{
			return Requested.load();
		}

		bool ModernDarkClasses()
		{
			return ThemeApi().ModernClasses;
		}

		bool Windows11Appearance()
		{
			return ThemeApi().Build >= 22000;
		}

		bool DarkModeEnabled() noexcept
		{
			return Dark.load();
		}

		static bool SetModeLocked(TColorMode Mode)
		{
			if (Mode != TColorMode::Light && Mode != TColorMode::Dark && Mode != TColorMode::System)
				throw std::invalid_argument("Invalid application color mode.");
			const bool Effective = WantsDark(Mode);
			const bool Changed = Requested.load() != Mode || Dark.load() != Effective;
			if (Dark.load() != Effective)
			{
				const auto& Api = ThemeApi();
				CommonControlColorImports().SetDark(Effective);
				if (Api.Build < 18362)
					reinterpret_cast<bool(WINAPI*)(bool)>(Api.AppMode)(Effective);
				else
					reinterpret_cast<int(WINAPI*)(int)>(Api.AppMode)(Effective ? 2 : 3); // ForceDark / ForceLight
				Dark.store(Effective);
				RefreshMenuColors();
			}
			Requested.store(Mode);
			if (Changed)
			{
				++ColorRevision;
				++PaletteRevision;
				for (auto Window : FormWindows)
					PostMessageW(Window, ColorChangeMessage(), 0, 0);
			}
			return Changed;
		}

		bool UpdateApplicationColorMode(TColorMode Mode)
		{
			std::lock_guard Lock(ModeMutex);
			return SetModeLocked(Mode);
		}

		UINT ColorChangeMessage()
		{
			static const UINT Message = RegisterWindowMessageW(L"DCL.Application.ColorModeChanged");
			return Message;
		}

		unsigned long long ApplicationColorRevision()
		{
			return ColorRevision.load();
		}

		unsigned long long NativePaletteRevision() noexcept
		{
			return PaletteRevision.load();
		}

		void RegisterColorWindow(HWND Window)
		{
			std::lock_guard Lock(ModeMutex);
			FormWindows.push_back(Window);
		}

		void UnregisterColorWindow(HWND Window)
		{
			std::lock_guard Lock(ModeMutex);
			std::erase(FormWindows, Window);
		}

		void RefreshMenuColors()
		{
			const auto& Api = ThemeApi();
			if (Api.Refresh)
				Api.Refresh();
			if (Api.RefreshContrast)
				Api.RefreshContrast(1);
			if (Api.FlushMenus)
				Api.FlushMenus();
		}

		void RefreshApplicationColorMode(bool RefreshPalette)
		{
			std::lock_guard Lock(ModeMutex);
			if (!SetModeLocked(Requested.load()) && RefreshPalette)
			{
				// System colors and high contrast can change while the effective mode stays Light.
				++PaletteRevision;
				RefreshMenuColors();
			}
		}

		void UseRichEditColors(HWND Window)
		{
			std::lock_guard Lock(ModeMutex);
			if (Dark.load())
				CommonControlColorImports().UseRichEdit(Window);
		}

		void AttachColorModeSession()
		{
			std::lock_guard Lock(ModeMutex);
			++NativeSessions;
		}

		void DetachColorModeSession()
		{
			std::lock_guard Lock(ModeMutex);
			if (--NativeSessions == 0)
				SetModeLocked(TColorMode::Light);
		}

		const wchar_t* ExplorerWindowTheme() noexcept
		{
			return DarkModeEnabled() ? L"DarkMode_Explorer" : L"Explorer";
		}

		static void ApplyWindowAppearance(HWND Window, bool Refresh)
		{
			const bool Enabled = DarkModeEnabled();
			// Only undo overrides this runtime actually installed. The default light path leaves HWND themes intact.
			constexpr auto Mark = L"Dcl.DarkAppearance";
			if (Enabled == (GetPropW(Window, Mark) != nullptr) && !(Enabled && Refresh))
				return;
			auto& Api = ThemeApi();
			wchar_t Class[128]{};
			GetClassNameW(Window, Class, 128);
			// The native dark list palette replaces the selection with a near-background gray.
			// Keep the system highlight pair. The explicit theme and control colors still supply the dark surface and scroll bars.
			const bool List = !_wcsicmp(Class, WC_LISTBOXW) || !_wcsicmp(Class, L"ComboLBox");
			Api.AllowWindow(Window, Enabled && !List);
			if (!(GetWindowLongPtrW(Window, GWL_STYLE) & WS_CHILD))
			{
				const BOOL Value = Enabled;
				DwmSetWindowAttribute(Window, Api.Build < 18985 ? 19 : 20, &Value, sizeof(Value));
			}
			const bool Explorer = !_wcsicmp(Class, WC_TREEVIEWW) || !_wcsicmp(Class, WC_LISTVIEWW);
			if (Enabled)
				SetPropW(Window, Mark, reinterpret_cast<HANDLE>(1));
			else
				RemovePropW(Window, Mark);
			if (Enabled && !_wcsicmp(Class, WC_SCROLLBARW))
				SetWindowTheme(Window, nullptr, L"DarkMode_Explorer::ScrollBar");
			else
				SetWindowTheme(Window, Enabled ? WindowThemeClass(Window, Class) : Explorer ? L"Explorer" : nullptr, nullptr);
			// SetWindowTheme resets the nonclient theme. Let Windows initialize it
			// without painting before a range update can draw a classic scroll bar.
			if (Enabled)
				DefWindowProcW(Window, WM_NCHITTEST, 0, 0);
			ConfigureDarkNativeControl(Window, Enabled);
			if (!_wcsicmp(Class, WC_COMBOBOXW))
			{
				COMBOBOXINFO Info{ sizeof(Info) };
				if (GetComboBoxInfo(Window, &Info) && Info.hwndList)
					ApplyWindowAppearance(Info.hwndList, Refresh);
			}
		}

		void ApplyWindowColorMode(HWND Window)
		{
			ApplyWindowAppearance(Window, false);
		}

		void ApplyWindowTreeColorMode(HWND Root, bool Refresh, bool (*Defer)(HWND, HWND))
		{
			struct TWalk
			{
				HWND Root;
				bool Refresh;
				bool (*Defer)(HWND, HWND);
			} Walk{ Root, Refresh, Defer };

			ApplyWindowAppearance(Root, Refresh);
			EnumChildWindows(
				Root,
				[](HWND Child, LPARAM Data) -> BOOL
				{
					const auto& Visit = *reinterpret_cast<const TWalk*>(Data);
					if (!Visit.Defer || IsWindowVisible(Child) || !Visit.Defer(Visit.Root, Child))
						ApplyWindowAppearance(Child, Visit.Refresh);
					return TRUE;
				},
				reinterpret_cast<LPARAM>(&Walk));
		}

		HTHEME OpenColorThemeForDpi(HWND Window, const wchar_t* Class, UINT Dpi)
		{
			auto Open = [&](const wchar_t* Name)
			{
				return Dpi ? OpenThemeDataForDpi(Window, Name, Dpi) : OpenThemeData(Window, Name);
			};
			if (DarkModeEnabled())
			{
				std::wstring_view Part(Class);
				if (auto Split = Part.find(L"::"); Split != Part.npos)
					Part.remove_prefix(Split + 2);
				auto App = WindowThemeClass(Window, Part.data());
				std::wstring Name(App);
				Name += L"::";
				Name += Part;
				if (auto Theme = Open(Name.c_str()))
					return Theme;
			}
			return Open(Class);
		}

		HTHEME OpenColorTheme(HWND Window, const wchar_t* Class)
		{
			return OpenColorThemeForDpi(Window, Class, 0);
		}
	}
}
