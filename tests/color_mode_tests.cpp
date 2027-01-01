#include <dcl/windows_date_time_picker.hpp>
#include <dcl/windows_month_calendar.hpp>
#include "test_suites.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_timer.hpp>
#include <dcl/windows_application_events.hpp>
#include <dcl/windows_color_lists.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_scrolling.hpp>
#include <dcl/windows_media.hpp>
#include <dcl/windows_modern.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_common_dialogs.hpp>
#include <dcl/windows_ranges.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_action_bands.hpp>
#include <dcl/windows_text_controls.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_tabs.hpp>
#include <dcl/windows_categories.hpp>
#include <dcl/windows_button_groups.hpp>
#include <dcl/windows_edits.hpp>
#include <dcl/windows_grid_editors.hpp>
#include <dcl/forms.hpp>
#include <dcl/windows_color_mode.hpp>
#include <dcl/windows_custom.hpp>
#include <algorithm>
#include <vssym32.h>
#include "private_desktop.hpp"
#include "native_menu_input.hpp"
#include "window_capture.hpp"
#include "../src/platform/windows/native_font.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"

namespace DclTests::VisualStyles
{
	using namespace Dcl;

	namespace
	{
		// Only this test process sees the temporary Windows application preference.
		class TTestAppPreference
		{
		public:
			TTestAppPreference()
				: Path(LR"(Software\DCL.ColorModeTest.)" + std::to_wstring(GetCurrentProcessId()))
			{
				WindowCaptureRequire(RegCreateKeyExW(HKEY_CURRENT_USER, Path.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, nullptr,
										 &Root, nullptr) == ERROR_SUCCESS,
					"Create private color preference root");
			}

			void Set(DWORD Light)
			{
				constexpr auto Key = LR"(Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)";
				WindowCaptureRequire(RegSetKeyValueW(Root, Key, L"AppsUseLightTheme", REG_DWORD, &Light, sizeof(Light)) == ERROR_SUCCESS,
					"Set private application preference");
				WindowCaptureRequire(RegOverridePredefKey(HKEY_CURRENT_USER, Root) == ERROR_SUCCESS, "Use process-local preference");
			}

			~TTestAppPreference()
			{
				RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
				RegCloseKey(Root);
				RegDeleteTreeW(HKEY_CURRENT_USER, Path.c_str());
			}

		private:
			std::wstring Path;
			HKEY Root{};
		};

		void CompleteAppearance(TApplication& App)
		{
			MSG Message{};
			while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&Message);
				DispatchMessageW(&Message);
			}
			if (auto Error = App.GetLastException())
				std::rethrow_exception(Error);
			if (auto Failure = App.GetLastDeferredFailure())
				std::rethrow_exception(Failure->Exception);
		}

		// Records the free dark state each time a color mode change reaches the control.
		class TDarkStateProbe final : public TCustomControl
		{
		public:
			explicit TDarkStateProbe(TConstructionKey Key)
				: TCustomControl(Key)
			{
			}

			std::vector<bool> Seen;

		protected:
			void PresentationChanged(const TPresentationChange& Change) override
			{
				TCustomControl::PresentationChanged(Change);
				Seen.push_back(Dcl::IsDarkModeEnabled());
			}
		};

		template<class Control>
		class TPresentationProbe final : public Control
		{
		public:
			explicit TPresentationProbe(TConstructionKey Key)
				: Control(Key)
			{
			}

			TPresentationProbe(TConstructionKey Key, TImageList& Images)
				requires std::same_as<Control, TToolBar>
				: Control(Key)
			{
				this->SetImages(TComponentRef<TImageList>(Images));
			}

			std::function<void(const TPresentationChange&)> OnPresentation;

		protected:
			void PresentationChanged(const TPresentationChange& Change) override
			{
				Control::PresentationChanged(Change);
				if (OnPresentation)
					OnPresentation(Change);
			}
		};

		void CheckPresentationDelivery(TUiContext& Ui, TApplication& App, bool DarkSupported)
		{
			std::array<unsigned, 5> Calls{};
			std::uint64_t Generation = 0;
			App.ColorMode = TColorMode::Light;
			auto Form = MakeComponent<TPresentationProbe<TForm>>(TConstructionContext(Ui));
			using TPanelProbe = TPresentationProbe<TPanel>;
			auto& Panel = Form->Create<TPanelProbe>();
			Panel.Parent = Form.get();
			auto& Later = Form->Create<TPanelProbe>();
			Later.Parent = Form.get();
			auto& Hidden = Form->Create<TPanelProbe>();
			Hidden.Visible = false;
			Hidden.Parent = Form.get();
			auto& Nested = Hidden.Create<TPanelProbe>();
			Nested.Parent = &Hidden;
			Nested.SetGeometry(TChildGeometry{ { 40, 0 }, 30, 30 });
			Form->Show(SW_SHOWNOACTIVATE);
			CompleteAppearance(App);
			WindowCaptureRequire(!Hidden.HandleAllocated() && !Nested.HandleAllocated(), "Hidden subtree has no native windows");

			const auto Watch = [&](auto& C, std::size_t Index, bool SetColor)
			{
				C.OnPresentation = [&, Index, SetColor](const TPresentationChange& Change)
				{
					++Calls[Index];
					if (Index == 0)
						Generation = Change.Generation;
					WindowCaptureRequire(
						Change.Generation == Generation && Change.Dpi == Form->GetWindowDpi(), "Shared presentation generation and DPI");
					if (SetColor)
					{
						const auto Blue = static_cast<std::uint8_t>(Dcl::IsDarkModeEnabled() ? 70 : 180);
						C.SetBackgroundColor(TRgbColor{ 30, static_cast<std::uint8_t>(50 + Index), Blue });
					}
				};
			};
			Watch(*Form, 0, true);
			Watch(Panel, 1, true);
			Watch(Later, 2, false);
			Watch(Hidden, 3, true);
			Watch(Nested, 4, false);
			if (DarkSupported)
				App.ColorMode = TColorMode::Dark;
			else
				SendMessageW(Form->GetHandle(), WM_SYSCOLORCHANGE, 0, 0);
			CompleteAppearance(App);
			WindowCaptureRequire(Calls == std::array<unsigned, 5>{ 1, 1, 1, 1, 1 }, "Color writes preserve delivery to every control exactly once");
			WindowCaptureRequire(!Hidden.HandleAllocated() && !Nested.HandleAllocated(), "Delivery preserves lazy realization");
			for (UINT Message : { WM_FONTCHANGE, WM_THEMECHANGED })
			{
				Calls.fill(0);
				SendMessageW(Form->GetHandle(), Message, 0, 0);
				CompleteAppearance(App);
				WindowCaptureRequire(Calls == std::array<unsigned, 5>{ 1, 1, 1, 1, 1 }, "Font and theme changes reach hidden descendants");
			}
			Hidden.Visible = true;
			TImageBitmap Image(24, 24);
			SendMessageW(Hidden.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
			GdiFlush();
			WindowCaptureRequire(Image.Pixel(12, 12) == RGB(30, 53, DarkSupported ? 70 : 180), "Newly shown panel paints its updated color");
		}

		void CheckHiddenAppearance(TUiContext& Ui, TApplication& App)
		{
			App.ColorMode = TColorMode::Light;
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Tabs = Form->Create<TPageControl>();
			Tabs.Parent = Form.get();
			Tabs.Align = TAlign::Client;
			auto& Tab = Tabs.AddPage(L"Test");
			auto& Box = Tab.Create<TCheckBox>();
			Box.Parent = &Tab;
			Box.Caption = L"Check";
			auto& Label = Tab.Create<TLabel>();
			Label.Parent = &Tab;
			Label.SetGeometry(TChildGeometry{ { 130, 0 }, 70, 24 });
			Label.Caption = L"Label";
			Label.AutoSize = true;
			auto& Page = Form->Create<TPanel>();
			Page.Parent = &Tab;
			Page.SetGeometry(TChildGeometry{ { 0, 40 }, 180, 90 });
			auto& Child = Page.Create<TPresentationProbe<TPanel>>();
			Child.Parent = &Page;
			Child.SetGeometry(TChildGeometry{ { 10, 10 }, 80, 60 });
			Form->Show();
			CompleteAppearance(App);
			int Calls = 0;
			Child.OnPresentation = [&](const TPresentationChange& Change)
			{
				if ((Change.Flags & TPresentationChangeFlags::Theme) != TPresentationChangeFlags::None)
				{
					++Calls;
					Child.SetBackgroundColor(TRgbColor{ 30, 50, static_cast<std::uint8_t>(Dcl::IsDarkModeEnabled() ? 70 : 180) });
				}
			};
			const auto Dark = [&]
			{
				return GetPropW(Child.GetHandle(), L"Dcl.DarkAppearance") != nullptr;
			};
			for (bool Target : { true, false })
			{
				Calls = 0;
				Page.Visible = false;
				CompleteAppearance(App);
				const auto Mode = Target ? TColorMode::Dark : TColorMode::Light;
				PostMessageW(Box.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 10));
				PostMessageW(Box.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 10));
				App.ColorMode = Mode;
				App.ProcessMessages();
				CompleteAppearance(App);
				WindowCaptureRequire(Box.Checked == Target, "A click queued across a switch reaches the check box");
				WindowCaptureRequire(Calls == 0 && Dark() != Target, "Hidden page retains its native theme without presentation work");
				App.ColorMode = Target ? TColorMode::Light : TColorMode::Dark;
				CompleteAppearance(App);
				App.ColorMode = Mode;
				CompleteAppearance(App);
				WindowCaptureRequire(Calls == 0 && Dark() != Target, "Hidden page coalesces mode switches");
				Page.Visible = true;
				TImageBitmap Image(24, 24);
				SendMessageW(Child.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
				GdiFlush();
				WindowCaptureRequire(Calls == 1 && Dark() == Target && Image.Pixel(12, 12) == RGB(30, 50, Target ? 70 : 180),
					"First paint after showing a page uses its latest appearance");
				CompleteAppearance(App);
				WindowCaptureRequire(Calls == 1, "Showing a page delivers once");
			}
			Page.Visible = false;
			for (bool Font : { true, false })
			{
				Calls = 0;
				bool ThemeCurrent = false;
				const auto Save = Child.OnPresentation;
				Child.OnPresentation = [&](const TPresentationChange& Change)
				{
					Save(Change);
					ThemeCurrent = Dark() == App.IsDarkModeEnabled();
				};
				App.ColorMode = Font ? TColorMode::Dark : TColorMode::Light;
				if (Font)
				{
					CompleteAppearance(App);
					SendMessageW(Form->GetHandle(), WM_FONTCHANGE, 0, 0);
				}
				else
				{
					const auto Dpi = *Form->GetWindowDpi();
					Detail::TFormTestAccess::SetPreviousDpi(*Form, TDpi{ Dpi.Value == 144 ? 96u : 144u });
					Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(*Form);
				}
				CompleteAppearance(App);
				Child.OnPresentation = Save;
				WindowCaptureRequire(Calls == 1 && ThemeCurrent, "Hidden window theme is current inside a font or DPI delivery");
				Page.Visible = true;
				CompleteAppearance(App);
				WindowCaptureRequire(Calls == 1, "Showing a page after font or DPI delivery does not repeat it");
				Page.Visible = false;
			}
			{
				TTestAppPreference Preference;
				Preference.Set(1);
				App.ColorMode = TColorMode::System;
				CompleteAppearance(App);
				Calls = 0;
				const auto Broadcast = [&]
				{
					SendMessageW(Form->GetHandle(), WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"ImmersiveColorSet"));
					CompleteAppearance(App);
				};
				Preference.Set(0);
				Broadcast();
				const auto Generation = Detail::TFormTestAccess::PresentationGeneration(*Form);
				Broadcast();
				WindowCaptureRequire(
					App.IsDarkModeEnabled() && !Dark() && Calls == 0 && Generation == Detail::TFormTestAccess::PresentationGeneration(*Form),
					"System switch defers hidden themes and ignores repeats");
				Page.Visible = true;
				WindowCaptureRequire(Calls == 1 && Dark(), "Showing a page after a system switch applies the new theme once");
				App.ColorMode = TColorMode::Light;
				CompleteAppearance(App);
				Page.Visible = false;
			}
			Calls = 0;
			App.ColorMode = TColorMode::Dark;
			Page.Visible = true;
			WindowCaptureRequire(Calls == 1 && Dark(), "Showing before the posted completion uses the new mode");
			CompleteAppearance(App);
			WindowCaptureRequire(Calls == 1, "Posted completion does not repeat delivery");
			Page.Visible = false;
			Calls = 0;
			App.ColorMode = TColorMode::Light;
			CompleteAppearance(App);
			Child.RecreateHandle();
			Child.Parent = &Tab;
			CompleteAppearance(App);
			WindowCaptureRequire(Calls == 1 && !Dark(), "Moving a control out of a hidden page delivers the pending appearance");
		}

		void CheckDarkTabs(HWND Window)
		{
			RECT Client{}, Selected{}, Hot{}, Normal{};
			GetClientRect(Window, &Client);
			WindowCaptureRequire(
				TabCtrl_GetItemRect(Window, 0, &Selected) && TabCtrl_GetItemRect(Window, 1, &Hot) && TabCtrl_GetItemRect(Window, 2, &Normal),
				"Native tab geometry");
			SendMessageW(Window, WM_MOUSEMOVE, 0, MAKELPARAM((Hot.left + Hot.right) / 2, (Hot.top + Hot.bottom) / 2));
			TImageBitmap Image(Client.right, Client.bottom);
			SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
			GdiFlush();
			const auto Surface = RGB(32, 32, 32), Edge = RGB(100, 100, 100);
			const int Offset = MulDiv(2, GetDpiForWindow(Window), 96);
			const auto FillSample = [&](RECT R)
			{
				return Image.Pixel(R.left + 2, (R.top + R.bottom) / 2);
			};
			const auto ContainsText = [&](RECT R, COLORREF Ink)
			{
				for (LONG Y = R.top + Offset + 2; Y < R.bottom - 2; ++Y)
					for (LONG X = R.left + 4; X < R.right - 4; ++X)
						if (Image.Pixel(X, Y) == Ink)
							return true;
				return false;
			};
			WindowCaptureRequire(FillSample(Selected) == Surface && FillSample(Hot) == RGB(69, 69, 69) && FillSample(Normal) == RGB(56, 56, 56),
				"Selected, hot and normal tab fills");
			const LONG X = (Normal.left + Normal.right) / 2;
			WindowCaptureRequire(Image.Pixel(X, Normal.top + Offset - 1) == Surface && Image.Pixel(X, Normal.top + Offset) == Edge,
				"Normal tab starts below the strip edge");
			const LONG Join = (Selected.left + Selected.right) / 2;
			OSVERSIONINFOEXW Version{ sizeof(Version) };
			Version.dwBuildNumber = 22000;
			const bool Rounded = VerifyVersionInfoW(&Version, VER_BUILDNUMBER, VerSetConditionMask(0, VER_BUILDNUMBER, VER_GREATER_EQUAL)) != FALSE;
			WindowCaptureRequire(Image.Pixel(Join, Selected.top + 1) == (Rounded ? RGB(96, 205, 255) : Surface),
				"Selected tab top highlight follows the Windows version");
			WindowCaptureRequire(Image.Pixel(Join, Selected.bottom - 1) == Surface && Image.Pixel(Join, Selected.bottom) == Surface &&
					Image.Pixel(Client.right - 8, Selected.bottom - 1) == Edge,
				"Selected tab joins the page across the frame line");
			WindowCaptureRequire(
				ContainsText(Selected, RGB(224, 224, 224)) && ContainsText(Hot, RGB(224, 224, 224)) && ContainsText(Normal, RGB(192, 192, 192)),
				"Selected and hot captions use bright text, normal captions use dim text");
		}

		void CheckTabStripPositions(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Tabs = Form->Create<TTabControl>();
			Tabs.Parent = Form.get();
			Tabs.SetGeometry(TChildGeometry{ { 0, 0 }, 250, 225 });
			Tabs.SetTabs(TStringList(std::array<std::wstring_view, 3>{ L"General", L"History", L"Memory" }));
			Form->Show(SW_SHOWNOACTIVATE);
			CheckDarkTabs(Tabs.GetHandle());
			Tabs.ShowPaneBorder = false;
			for (auto Position : { TTabPosition::Top, TTabPosition::Bottom, TTabPosition::Left, TTabPosition::Right })
			{
				Tabs.TabPosition = Position;
				RECT Item{}, Client{};
				const auto Window = Tabs.GetHandle();
				WindowCaptureRequire(TabCtrl_GetItemRect(Window, 0, &Item) && GetClientRect(Window, &Client), "Oriented tab bounds");
				TImageBitmap Image(Client.right, Client.bottom);
				SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
				GdiFlush();
				const bool Horizontal = Position == TTabPosition::Top || Position == TTabPosition::Bottom;
				const int Mid = Horizontal ? (Item.left + Item.right) / 2 : (Item.top + Item.bottom) / 2;
				const int Edge = Position == TTabPosition::Top ? Item.bottom - 1
					: Position == TTabPosition::Bottom         ? Item.top
					: Position == TTabPosition::Left           ? Item.right - 1
															   : Item.left;
				const int Far = Horizontal ? Client.right - 8 : Client.bottom - 8;
				const auto Pixel = [&](int Along, int Across)
				{
					return Horizontal ? Image.Pixel(Along, Across) : Image.Pixel(Across, Along);
				};
				WindowCaptureRequire(Pixel(Mid, Edge) == RGB(32, 32, 32) && Pixel(Far, Edge) == RGB(100, 100, 100),
					"Strip-only frame joins the selected tab in every orientation");
				const int Opposite = Position == TTabPosition::Top ? Client.bottom - 1 : Position == TTabPosition::Left ? Client.right - 1 : 0;
				WindowCaptureRequire(Pixel(Far, Opposite) == RGB(32, 32, 32), "Strip-only page leaves the far edge open");
			}
		}

		void CheckMessageBox(TForm& Form, TApplication& App)
		{
			SetActiveWindow(Form.GetHandle());
			bool DarkStrip = false;
			auto& Capture = Form.Create<TTimer>();
			Capture.Interval = 50;
			Capture.GetOnTimer().BindRuntime(Form,
				[&](TComponent&)
				{
					const auto Box = GetActiveWindow();
					RECT Button{};
					if (!GetWindowRect(GetDlgItem(Box, IDYES), &Button))
						return;
					Capture.Enabled = false;
					PostMessageW(Box, WM_COMMAND, IDYES, 0);
					POINT Origin{};
					ClientToScreen(Box, &Origin);
					DarkStrip = TWindowImage(Box).PixelAtScreen({ Origin.x + 2, (Button.top + Button.bottom) / 2 }) == SystemColor(COLOR_BTNFACE);
				});
			WindowCaptureRequire(App.MessageBox(L"Continue?", L"Message", MB_YESNO) == IDYES && DarkStrip, "Dark message box button strip");
		}

		// Restrict the samples to the primary panel, beyond the icon and before the footer.
		void CheckTaskDialogInk(HWND W, const TImageBitmap& Image)
		{
			const auto Theme = OpenThemeDataForDpi(nullptr, L"DarkMode_Explorer::TaskDialog", GetDpiForWindow(W));
			COLORREF Heading{}, Body{}, Panel{};
			const bool Colors = Theme && SUCCEEDED(GetThemeColor(Theme, TDLG_MAININSTRUCTIONPANE, 0, TMT_TEXTCOLOR, &Heading)) &&
				SUCCEEDED(GetThemeColor(Theme, TDLG_CONTENTPANE, 0, TMT_TEXTCOLOR, &Body)) &&
				SUCCEEDED(GetThemeColor(Theme, TDLG_PRIMARYPANEL, 0, TMT_FILLCOLOR, &Panel));
			if (Theme)
				CloseThemeData(Theme);
			WindowCaptureRequire(Colors, "Read task dialog theme colors");
			RECT Window{}, Client{};
			GetWindowRect(W, &Window);
			GetClientRect(W, &Client);
			MapWindowPoints(W, nullptr, reinterpret_cast<POINT*>(&Client), 2);
			OffsetRect(&Client, -Window.left, -Window.top);
			const int Padding = MulDiv(5, GetDpiForWindow(W), 96);
			std::vector<HWND> Radios;
			EnumChildWindows(
				W,
				[](HWND Child, LPARAM Data) -> BOOL
				{
					wchar_t Class[32]{};
					GetClassNameW(Child, Class, 32);
					const auto Style = GetWindowLongPtrW(Child, GWL_STYLE) & BS_TYPEMASK;
					if (!_wcsicmp(Class, WC_BUTTONW) && (Style == BS_RADIOBUTTON || Style == BS_AUTORADIOBUTTON))
						reinterpret_cast<std::vector<HWND>*>(Data)->push_back(Child);
					return TRUE;
				},
				reinterpret_cast<LPARAM>(&Radios));
			WindowCaptureRequire(Radios.size() == 2, "Locate both task dialog radio buttons");
			std::vector<RECT> Glyphs;
			for (auto Radio : Radios)
			{
				RECT R{};
				GetWindowRect(Radio, &R);
				OffsetRect(&R, -Window.left, -Window.top);
				const int Y = R.top + 1;
				WindowCaptureRequire(Image.Pixel(R.left - 1, Y) == Panel && Image.Pixel(R.right - 2, Y) == Panel,
					"Radio button background matches the adjacent task dialog body");
				// The selected radio's native glyph can contain a black center dot.
				const auto Button = GetWindowTheme(Radio);
				SIZE Size{};
				if (Button && SUCCEEDED(GetThemePartSize(Button, Image.Dc, BP_RADIOBUTTON, RBS_CHECKEDNORMAL, nullptr, TS_DRAW, &Size)))
				{
					const auto Top = (R.top + R.bottom - Size.cy) / 2;
					Glyphs.push_back({ R.left, Top, R.left + Size.cx, Top + Size.cy });
				}
			}
			bool TitleInk = false, ContentInk = false, BlackInk = false;
			for (int Y = Client.top; Y < Client.bottom; ++Y)
			{
				if (Image.Pixel(Client.right - Padding, Y) != Panel)
					continue;
				for (int X = Client.left + 10 * Padding; X < Client.right - Padding; ++X)
				{
					const auto Ink = Image.Pixel(X, Y);
					TitleInk |= Ink == Heading;
					ContentInk |= Ink == Body;
					if (Ink == RGB(0, 0, 0) &&
						std::none_of(Glyphs.begin(), Glyphs.end(),
							[&](const RECT& Glyph)
							{
								return PtInRect(&Glyph, { X, Y });
							}))
						BlackInk = true;
				}
			}
			WindowCaptureRequire(TitleInk && ContentInk, "Native task heading and body use dark theme text");

			WindowCaptureRequire(!BlackInk, "Expanded task details use the dark foreground");
		}

		// Capture from the common dialog after it has processed its initial layout and paint.
		void CaptureCommonDialog(TForm& Form, TCommonDialog& Dialog, const std::filesystem::path& Path)
		{
			struct TCapture
			{
				const std::filesystem::path& Path;
				bool Task;
				std::exception_ptr Error;
			};

			TCapture Capture{ Path, dynamic_cast<TTaskDialog*>(&Dialog) != nullptr };
			constexpr UINT CaptureMessage = WM_APP + 513;
			Dialog.GetOnShow().BindRuntime(Form,
				[&](TComponent&)
				{
					WindowCaptureRequire(SetWindowSubclass(
											 Dialog.GetHandle(),
											 [](HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR, DWORD_PTR Data) -> LRESULT
											 {
												 if (M == WM_TIMER && A == CaptureMessage)
												 {
													 KillTimer(W, CaptureMessage);
													 auto& S = *reinterpret_cast<TCapture*>(Data);
													 try
													 {
														 RECT Bounds{};
														 WindowCaptureRequire(IsWindowVisible(W), "Private dialog is showing");
														 RedrawWindow(W, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
														 GetWindowRect(W, &Bounds);
														 OffsetRect(&Bounds, -Bounds.left, -Bounds.top);
														 TImageBitmap Image(Bounds.right, Bounds.bottom);
														 // Request the task panel and its child buttons in the same DC. A redirected
														 // WM_PAINT can capture just the erased panel behind the buttons.
														 if (S.Task)
														 {
															 SendMessageW(W, WM_PRINT, reinterpret_cast<WPARAM>(Image.Dc),
																 PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
														 }
														 else
														 {
															 WindowCaptureRequire(
																 PrintWindow(W, Image.Dc, PW_RENDERFULLCONTENT), "Capture native dialog surface");
														 }
														 GdiFlush();
														 if (!S.Path.empty())
															 Image.Save(S.Path);
														 if (S.Task)
															 CheckTaskDialogInk(W, Image);
													 }
													 catch (...)
													 {
														 S.Error = std::current_exception();
													 }
													 PostMessageW(W, S.Task ? TDM_CLICK_BUTTON : WM_COMMAND, S.Task ? IDOK : IDCANCEL, 0);
													 return 0;
												 }
												 return DefSubclassProc(W, M, A, B);
											 },
											 1, reinterpret_cast<DWORD_PTR>(&Capture)),
						"Install dialog capture");
					WindowCaptureRequire(SetTimer(Dialog.GetHandle(), CaptureMessage, 120, nullptr) != 0, "Schedule dialog capture");
				});
			Dialog.Execute(Form);
			Dialog.GetOnShow().Clear();
			if (Capture.Error)
				std::rethrow_exception(Capture.Error);
		}

		void CheckGlyphEdges(TUiContext& Ui, bool Dark)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 160, 45 } });
			const auto Add = [&]<class T>(int X, int Width) -> T&
			{
				auto& Control = Form->Create<T>();
				Control.SetGeometry(TChildGeometry{ { X, 8 }, Width, 24 });
				Control.Parent = Form.get();
				return Control;
			};
			auto& Toggle = Add.operator()<TToggleSwitch>(4, 50);
			Toggle.ShowStateCaption = false;
			Toggle.FrameColor = TRgbColor{ 255, 0, 0 };
			Toggle.ThumbColor = TRgbColor{ 0, 255, 0 };
			auto& Player = Add.operator()<TMediaPlayer>(64, 32);
			Player.AutoEnable = false;
			Player.VisibleButtons = MediaButtonBit(TMediaButton::Record);
			auto& Radio = Add.operator()<TRadioButton>(112, 36);
			Radio.Checked = true;
			Form->Show(SW_SHOWNOACTIVATE);
			const TWindowImage Image(Form->GetHandle());
			// A curved edge contributes partially covered pixels between its solid ink and the neutral surface.
			const auto HasBlendedEdge = [&](HWND Control, auto Contrast, int Solid)
			{
				RECT R{};
				GetClientRect(Control, &R);
				POINT Origin{};
				ClientToScreen(Control, &Origin);
				for (int Y = 0; Y < R.bottom; ++Y)
				{
					for (int X = 0; X < R.right; ++X)
					{
						const int Amount = Contrast(Image.PixelAtScreen({ Origin.x + X, Origin.y + Y }));
						if (Amount > Solid / 5 && Amount < 4 * Solid / 5)
							return true;
					}
				}
				return false;
			};
			const auto Red = [](COLORREF C)
			{
				return GetRValue(C) - GetBValue(C);
			};
			const auto Green = [](COLORREF C)
			{
				return GetGValue(C) - GetBValue(C);
			};
			WindowCaptureRequire(HasBlendedEdge(Toggle.GetHandle(), Red, 255) && HasBlendedEdge(Toggle.GetHandle(), Green, 255),
				"Switch frame and thumb have partial edge coverage");
			WindowCaptureRequire(HasBlendedEdge(Player.GetHandle(), Red, 181 - 45), "Record dot has partial edge coverage");
			if (Dark)
				WindowCaptureRequire(HasBlendedEdge(
										 Radio.GetHandle(),
										 [](COLORREF C)
										 {
											 return GetBValue(C) - GetRValue(C);
										 },
										 -Red(SystemColor(COLOR_HIGHLIGHT))),
					"Dark radio has partial edge coverage");
		}

		void CheckButtonImages(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 112, 80 } });
			auto& Images = Form->Create<TImageList>();
			std::array<std::uint32_t, 16 * 16> Red;
			Red.fill(0xffff0000);
			Images.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, std::as_bytes(std::span(Red)), {} }));
			auto& Panel = Form->Create<TPanel>();
			Panel.SetGeometry(TChildGeometry{ { 0, 0 }, 112, 80 });
			Panel.Parent = Form.get();
			const auto AddButton = [&]<class T>(int X) -> T&
			{
				auto& Button = Panel.Create<T>();
				Button.SetGeometry(TChildGeometry{ { X, 10 }, 48, 36 });
				Button.Parent = &Panel;
				Button.Caption = L"";
				Button.Images = TComponentRef<TImageList>(Images);
				Button.ImageIndex = 0;
				return Button;
			};
			auto& Speed = AddButton.operator()<TSpeedButton>(0);
			auto& Bit = AddButton.operator()<TBitBtn>(52);
			Form->Show(SW_SHOWNOACTIVATE);
			for (bool Enabled : { true, false, true })
			{
				Panel.Enabled = Enabled;
				const TWindowImage Image(Form->GetHandle());
				for (auto* Button : std::array<TControl*, 2>{ &Speed, &Bit })
				{
					const auto Bounds = Button->GetNativeBounds().value();
					POINT Point{ Bounds.Left + Bounds.Width / 2, Bounds.Top + Bounds.Height / 2 };
					ClientToScreen(Panel.GetHandle(), &Point);
					const auto Color = Image.PixelAtScreen(Point);
					if (Enabled)
						WindowCaptureRequire(Color == RGB(255, 0, 0), "Enabled button uses the original image");
					else
						WindowCaptureRequire(GetRValue(Color) == GetGValue(Color) && GetGValue(Color) == GetBValue(Color) &&
								Color != Image.PixelAtScreen({ Point.x, Point.y + Bounds.Height / 2 - 5 }),
							"Disabled button draws a visible gray image");
				}
			}
		}

		void CheckStatusBarPanelClip(TStatusBar& Bar)
		{
			Bar.SetPanels(std::array{ TStatusBarPanel{ L"Ready", 90 }, TStatusBarPanel{ L"Processing", 110 }, TStatusBarPanel{ L"Connected", -1 } });
			Bar.SimplePanel = false;
			const auto Window = Bar.GetHandle();
			RECT Client{}, Cell{};
			GetClientRect(Window, &Client);
			WindowCaptureRequire(SendMessageW(Window, SB_GETRECT, 1, reinterpret_cast<LPARAM>(&Cell)) != 0, "Read middle status panel bounds");
			TImageBitmap Full(Client.right, Client.bottom), Partial(Client.right, Client.bottom);
			SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Full.Dc), PRF_CLIENT);
			const auto Observe = +[](HWND W, UINT M, WPARAM Part, LPARAM L, UINT_PTR, DWORD_PTR Data) -> LRESULT
			{
				if ((M == SB_GETTEXTW || M == SB_GETTEXTLENGTHW || M == SB_GETICON) && Part != 1)
					*reinterpret_cast<bool*>(Data) = true;
				return DefSubclassProc(W, M, Part, L);
			};
			bool ReadOutside = false;
			IntersectClipRect(Partial.Dc, Cell.left, Cell.top, Cell.right, Cell.bottom);
			WindowCaptureRequire(
				SetWindowSubclass(Window, Observe, 1, reinterpret_cast<DWORD_PTR>(&ReadOutside)) != FALSE, "Observe status panel reads");
			SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Partial.Dc), PRF_CLIENT);
			RemoveWindowSubclass(Window, Observe, 1);
			GdiFlush();
			WindowCaptureRequire(!ReadOutside, "A partial paint reads only visible panel content");
			for (int Y = Cell.top; Y < Cell.bottom; ++Y)
				for (int X = Cell.left; X < Cell.right; ++X)
					WindowCaptureRequire(Partial.Pixel(X, Y) == Full.Pixel(X, Y), "A partial status paint matches a full paint");
		}

		TImageEntry SolidToolbarImage(std::uint32_t Color)
		{
			std::array<std::uint32_t, 16 * 16> Pixels;
			Pixels.fill(Color);
			return TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, std::as_bytes(std::span(Pixels)), {} });
		}

		void CheckToolbarPresentationWrites(TUiContext& Ui, TApplication& App, bool Drawn)
		{
			using F = TPresentationChangeFlags;
			App.ColorMode = TColorMode::Dark;
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Images = Form->Create<TImageList>();
			Images.AddImage(SolidToolbarImage(0xffffffff));
			Images.AddImage(SolidToolbarImage(0xffffffff));
			auto& Earlier = Form->Create<TToolBar>();
			Earlier.Parent = Form.get();
			Earlier.SetImages(TComponentRef<TImageList>(Images));
			Earlier.AddItem(TToolBarButtonStyle::Push).SetLocalImageIndex(1);
			auto& Bar = Form->Create<TPresentationProbe<TToolBar>>(Images);
			Bar.Parent = Form.get();
			Bar.AddItem(TToolBarButtonStyle::Push).SetLocalImageIndex(0);
			auto& Popup = Form->Create<TContextMenu>();
			Popup.Images = TComponentRef<TImageList>(Images);
			auto& Command = Popup.AddItem(TMenuItemKind::Command);
			Command.Caption = L"Open";
			Command.ImageIndex = 0;
			Form->SetContextMenu(TComponentRef<TContextMenu>(Popup));
			TMainMenu* Main = nullptr;
			TActionMainMenuBar* Actions = nullptr;
			TActionClientItem* Heading = nullptr;
			if (Drawn)
			{
				auto& Manager = Form->Create<TActionManager>();
				Manager.Images = TComponentRef<TImageList>(Images);
				auto& Model = Manager.AddActionBar();
				Heading = &Model.AddItem();
				Heading->Caption = L"File";
				Heading->ImageIndex = 0;
				Heading->AddItem().Caption = L"Open";
				Actions = &Form->Create<TActionMainMenuBar>();
				Actions->Parent = Form.get();
				Actions->ActionBar = TComponentRef<TActionBarItem>(Model);
			}
			else
			{
				Main = &Form->Create<TMainMenu>();
				Main->Images = TComponentRef<TImageList>(Images);
				auto& File = Main->AddItem(TMenuItemKind::Submenu);
				File.Caption = L"File";
				auto& Open = File.AddItem(TMenuItemKind::Command);
				Open.Caption = L"Open";
				Open.ImageIndex = 0;
				Form->SetMainMenu(TComponentRef<TMainMenu>(*Main));
			}
			auto& Later = Form->Create<TPresentationProbe<TPanel>>();
			Later.Parent = Form.get();
			Form->Show(SW_SHOWNOACTIVATE);
			CompleteAppearance(App);
			{
				TNativeMenuInput Track(Form->GetHandle(),
					[&]() -> TContextMenu&
					{
						return Popup;
					});
				Track.DismissWithEscape = true;
				Popup.Popup(*Form, { 40, 40 });
				Track.Check();
			}
			const auto CheckMenu = [](HMENU Menu, DWORD Color)
			{
				MENUITEMINFOW Info{ sizeof(Info) };
				Info.fMask = MIIM_BITMAP;
				BITMAP B{};
				WindowCaptureRequire(GetMenuItemInfoW(Menu, 0, TRUE, &Info) && Info.hbmpItem &&
						GetObjectW(Info.hbmpItem, sizeof(B), &B) == sizeof(B) && B.bmBits && B.bmBitsPixel == 32,
					"Read native menu glyph");
				WindowCaptureRequire(*static_cast<const DWORD*>(B.bmBits) == Color, "Native menu uses current glyph");
			};
			CheckMenu(Popup.GetHandle(), 0xffffffff);
			if (Main)
				CheckMenu(GetSubMenu(Main->GetHandle(), 0), 0xffffffff);
			const auto CheckInstalled = [](TToolBar& Control, COLORREF Expected)
			{
				auto Images = reinterpret_cast<HIMAGELIST>(SendMessageW(Control.GetHandle(), TB_GETIMAGELIST, 0, 0));
				int Width{}, Height{};
				WindowCaptureRequire(Images && ImageList_GetIconSize(Images, &Width, &Height), "Read installed toolbar images");
				TImageBitmap Shot(Width, Height);
				for (int I = 0; I < 2; ++I)
				{
					WindowCaptureRequire(ImageList_Draw(Images, I, Shot.Dc, 0, 0, ILD_TRANSPARENT), "Draw installed toolbar glyph");
					GdiFlush();
					WindowCaptureRequire(Shot.Pixel(Width / 2, Height / 2) == Expected, "Installed toolbar uses current glyph");
				}
			};
			const TFontValue Font = TExplicitFont{ L"Segoe UI", 13 * 64, FW_BOLD };
			static constexpr auto Both = F::Colors | F::Theme;
			const auto Switch = [&](TColorMode Mode, F Write, DWORD Glyph)
			{
				const auto Color = RGB(Glyph >> 16, Glyph >> 8, Glyph);
				const TImageAsset Replacement(SolidToolbarImage(Glyph));
				int FirstCalls = 0, LaterCalls = 0;
				std::uint64_t Generation = 0;
				Bar.OnPresentation = [&](const TPresentationChange& Change)
				{
					++FirstCalls;
					if ((Change.Flags & Both) != Both)
						return;
					Generation = Change.Generation;
					if (Write == F::Images)
					{
						Images.ReplaceAsset(0, Replacement);
						Images.ReplaceAsset(1, Replacement);
					}
					else
						Bar.SetFont(Font);
				};
				Later.OnPresentation = [&](const TPresentationChange& Change)
				{
					++LaterCalls;
					const auto Expected = Both | Write;
					WindowCaptureRequire(Generation && Change.Generation == Generation && (Change.Flags & Expected) == Expected,
						"Later sibling sees the theme and toolbar write together");
				};
				App.ColorMode = Mode;
				CompleteAppearance(App);
				Bar.OnPresentation = {};
				Later.OnPresentation = {};
				WindowCaptureRequire(FirstCalls == 1 && LaterCalls == 1, "Toolbar write preserves one delivery per control");
				WindowCaptureRequire(Images.GetImages().GetAsset(0) == Replacement, "Recolored toolbar image committed");
				CheckInstalled(Bar, Color);
				CheckInstalled(Earlier, Color);
				CheckMenu(Popup.GetHandle(), Glyph);
				if (Main)
					CheckMenu(GetSubMenu(Main->GetHandle(), 0), Glyph);
				else
				{
					const auto R = Actions->GetItemRect(*Heading);
					TImageBitmap Shot(R.right, R.bottom);
					SendMessageW(Actions->GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT);
					GdiFlush();
					bool Found = false;
					for (int X = R.left; X < R.right; ++X)
						Found |= Shot.Pixel(X, (R.top + R.bottom) / 2) == Color;
					WindowCaptureRequire(Found, "Action menu uses current glyph");
				}
				if (Write == F::Font)
				{
					const auto Handle = reinterpret_cast<HFONT>(SendMessageW(Bar.GetHandle(), WM_GETFONT, 0, 0));
					LOGFONTW Info{};
					WindowCaptureRequire(Bar.GetFont() == Font && GetObjectW(Handle, sizeof(Info), &Info) == sizeof(Info) && Info.lfWeight == FW_BOLD,
						"Toolbar font installed");
				}
			};
			Switch(TColorMode::Light, F::Images, 0xff102040);
			Switch(TColorMode::Dark, F::Images, 0xffe0e0e0);
			Switch(TColorMode::Light, F::Font, 0xffe0e0e0);
		}

		void CheckLightToolbarImages(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Images = Form->Create<TImageList>();
			Images.AddImage(SolidToolbarImage(0xff000000));
			auto& Bar = Form->Create<TToolBar>();
			Bar.Parent = Form.get();
			Bar.SetImages(TComponentRef<TImageList>(Images));
			auto& Button = Bar.AddItem(TToolBarButtonStyle::Push);
			Button.SetLocalImageIndex(0);
			Form->Show(SW_SHOWNOACTIVATE);
			Button.SetLocalEnabled(false);
			const auto Check = [&](int Index, int Gray, int Alpha)
			{
				Button.SetLocalImageIndex(Index);
				const auto Rect = Bar.GetItemRect(0).value();
				RECT Client{};
				GetClientRect(Bar.GetHandle(), &Client);
				TImageBitmap Image(Client.right, Client.bottom);
				RenderOwnedWindow(Bar.GetHandle(), Image, PW_CLIENTONLY);
				const auto Y = Rect.Top + Rect.Height / 2;
				const auto Pixel = Image.Pixel(Rect.Left + Rect.Width / 2, Y);
				const auto Background = Image.Pixel(Rect.Left + 1, Y);
				const auto Channel = [&](int Value)
				{
					return (Gray * Alpha + Value * (255 - Alpha) + 127) / 255;
				};
				WindowCaptureRequire(std::abs(GetRValue(Pixel) - Channel(GetRValue(Background))) <= 2 &&
						std::abs(GetGValue(Pixel) - Channel(GetGValue(Background))) <= 2 &&
						std::abs(GetBValue(Pixel) - Channel(GetBValue(Background))) <= 2,
					"Light disabled toolbar image uses faded luminance and source alpha");
			};
			Check(0, 97, 178);
			Images.ReplaceAsset(0, TImageAsset(SolidToolbarImage(0xffff0000)));
			Check(0, 151, 178);
			Images.AddImage(SolidToolbarImage(0x80000000));
			Check(1, 97, 89);
			Images.ReplaceAsset(1, TImageAsset(SolidToolbarImage(0x01000000)));
			Check(1, 97, 0);
		}

		void CheckDarkToolbar(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 300, 66 } });
			auto& Images = Form->Create<TImageList>();
			std::array<std::uint32_t, 16 * 16> Red;
			Red.fill(0xffff0000);
			Images.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, std::as_bytes(std::span(Red)), {} }));
			auto& Bar = Form->Create<TToolBar>();
			Bar.Parent = Form.get();
			Bar.SetAlign(TAlign::Top);
			Bar.SetImages(TComponentRef<TImageList>(Images));
			Bar.SetShowCaptions(true);
			Bar.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Start");
			Bar.AddItem(TToolBarButtonStyle::Separator);
			auto& End = Bar.AddItem(TToolBarButtonStyle::Push);
			End.SetLocalCaption(L"End task");
			End.SetLocalImageIndex(0);
			Form->Show(SW_SHOWNOACTIVATE);
			for (auto Style : { TBarDrawingStyle::Normal, TBarDrawingStyle::Flat })
			{
				Bar.SetDrawingStyle(Style);
				End.SetLocalEnabled(true);
				RECT Client{};
				GetClientRect(Bar.GetHandle(), &Client);
				TImageBitmap Enabled(Client.right, Client.bottom), Disabled(Client.right, Client.bottom);
				RenderOwnedWindow(Bar.GetHandle(), Enabled, PW_CLIENTONLY);
				End.SetLocalEnabled(false);
				RenderOwnedWindow(Bar.GetHandle(), Disabled, PW_CLIENTONLY);
				const auto Separator = Bar.GetItemRect(1).value();
				const auto Button = Bar.GetItemRect(2).value();
				const auto Ink = SystemColor(COLOR_GRAYTEXT);
				bool HasDivider = false, HasGlyph = false, HasText = false;
				for (int X = Separator.Left; X < Separator.Left + Separator.Width; ++X)
				{
					const auto Color = Disabled.Pixel(X, Separator.Top + Separator.Height / 2);
					HasDivider |= Color == SystemColor(COLOR_3DSHADOW);
					WindowCaptureRequire(Color != RGB(255, 255, 255) && Color != RGB(160, 160, 160), "Dark toolbar separator has no etched edge");
				}
				for (int Y = Button.Top + 1; Y < Button.Top + Button.Height - 1; ++Y)
					for (int X = Button.Left + 1; X < Button.Left + Button.Width - 1; ++X)
					{
						const auto Color = Disabled.Pixel(X, Y);
						if (Enabled.Pixel(X, Y) == RGB(255, 0, 0))
						{
							WindowCaptureRequire(
								GetRValue(Color) == GetBValue(Color) && GetRValue(Color) == GetGValue(Color) && GetRValue(Color) > 60,
								"Disabled toolbar image is visible and grayscale");
							HasGlyph = true;
						}
						else
						{
							HasText |= Color == Ink;
							WindowCaptureRequire(std::max({ GetRValue(Color), GetGValue(Color), GetBValue(Color) }) <= GetRValue(Ink),
								"Disabled toolbar caption has no highlight emboss");
						}
					}
				WindowCaptureRequire(HasDivider && HasGlyph && HasText, "Dark toolbar draws the divider, disabled icon and GrayText caption");
				std::puts(Style == TBarDrawingStyle::Normal ? "Dark normal toolbar pixels passed" : "Dark flat toolbar pixels passed");
			}
		}

		void CheckLabelWordWrap(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->Name = "Example";
			Form->SetGeometry(TFormGeometry{ { 30, 30 }, { 400, 200 } });
			auto& Label = Form->Create<TLabel>();
			Label.Name = "Instructions";
			Label.Parent = Form.get();
			const auto Set = GetBuiltinFormComponents();
			const auto Save = [&]
			{
				return WriteForm(CaptureForm(*Form).GetDocument(), Set->GetCatalog());
			};
			WindowCaptureRequire(
				!Label.WordWrap && !Label.AutoSize && Save().find("WordWrap") == std::string::npos, "Label wrapping is opt-in and elided");
			Label.SetGeometry(TChildGeometry{ { 0, 0 }, 78, 80 });
			Label.Caption = L"Open window open window";
			Label.WordWrap = true;
			Label.AutoSize = true;
			TFormLoadOptions Options;
			Options.Components = Set;
			const auto Copy = LoadForm(Ui, Save(), Options);
			const auto& Saved = *GetFormComponent<TLabel>(Copy.GetRoot(), "Instructions").Get();
			WindowCaptureRequire(Saved.WordWrap && Saved.AutoSize, "Label wrapping and automatic size round trip");
			Form->Show(SW_SHOWNOACTIVATE);
			const HWND Window = Label.GetHandle();
			const auto First = *Label.GetNativeBounds();
			Label.Caption = L"Open";
			WindowCaptureRequire(Label.GetNativeBounds()->Width == First.Width && Label.GetNativeBounds()->Height < First.Height,
				"Wrapped label initially fits its text and shrinks for a shorter caption");
			Label.Caption = L"Open window open window";
			Label.SetGeometry(TChildGeometry{ { 0, 0 }, 250, 80 });
			WindowCaptureRequire(Label.GetNativeBounds()->Width > First.Width && Label.GetNativeBounds()->Height < First.Height,
				"Widening a wrapped label immediately reduces its height");
			Detail::TNativeFontPool Fonts;
			for (const TDpi Dpi : { TDpi(96), TDpi(144) })
			{
				// Project the same message font and client width at both DPIs on the private desktop.
				const auto Font = Fonts.Prepare(TSystemMessageFont{}, Dpi);
				SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font->GetHandle()), FALSE);
				const auto Width = LogicalToPixels(TLogicalSize{ 78, 0 }, Dpi).Width;
				const auto LogicalWidth = PixelsToLogical(TPixelSize{ Width, 0 }, *Label.GetWindowDpi()).Width;
				Label.SetGeometry(TChildGeometry{ { 0, 0 }, LogicalWidth, 80 });
				Label.WordWrap = false;
				const auto Single = *Label.GetNativeBounds();
				Label.WordWrap = true;
				const auto Wrapped = *Label.GetNativeBounds();
				TImageBitmap Image(Wrapped.Width, Wrapped.Height);
				auto Previous = SelectObject(Image.Dc, Font->GetHandle());
				RECT Expected{ 0, 0, Wrapped.Width, 0 };
				DrawTextW(Image.Dc, Label.GetCaption().data(), static_cast<int>(Label.GetCaption().size()), &Expected,
					DT_CALCRECT | DT_WORDBREAK | DT_EXPANDTABS);
				SelectObject(Image.Dc, Previous);
				WindowCaptureRequire(Label.GetHandle() == Window && Single.Width > Wrapped.Width &&
						Wrapped.Width == LogicalToPixels(TLogicalSize{ LogicalWidth, 0 }, *Label.GetWindowDpi()).Width &&
						Wrapped.Height == Expected.bottom && Wrapped.Height > Single.Height,
					"Live wrapping fits native word-break metrics at the assigned width");
				SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
				GdiFlush();
				const auto Paper = Image.Pixel(Wrapped.Width - 1, Wrapped.Height - 1);
				bool LastLineInk = false;
				for (int Y = Wrapped.Height - Single.Height; Y < Wrapped.Height; ++Y)
				{
					for (int X = 0; X < Wrapped.Width; ++X)
						LastLineInk |= Image.Pixel(X, Y) != Paper;
				}
				WindowCaptureRequire(LastLineInk, "Wrapped label paints its last line");
				Label.AutoSize = false;
				Label.WordWrap = false;
				const auto Fixed = *Label.GetNativeBounds();
				TImageBitmap FixedImage(Fixed.Width, Fixed.Height);
				SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(FixedImage.Dc), PRF_CLIENT);
				GdiFlush();
				for (int Y = Single.Height; Y < Fixed.Height; ++Y)
				{
					for (int X = 0; X < Fixed.Width; ++X)
						WindowCaptureRequire(
							FixedImage.Pixel(X, Y) == FixedImage.Pixel(Fixed.Width - 1, Fixed.Height - 1), "Label with wrapping off keeps one line");
				}
				Label.WordWrap = true;
				WindowCaptureRequire(*Label.GetNativeBounds() == Fixed, "Wrapping with AutoSize off preserves geometry");
				Label.AutoSize = true;
				Label.ClearNativeFontOverride();
			}
			const auto Small = *Label.GetNativeBounds();
			Label.SetFont(TExplicitFont{ L"Segoe UI", 18 * 64, 400, false, false, false });
			WindowCaptureRequire(Label.GetNativeBounds()->Width == Small.Width && Label.GetNativeBounds()->Height > Small.Height,
				"Live font change remeasures wrapped caption");
		}

		void CheckDarkCaptions(TUiContext& Ui, TApplication& App)
		{
			const auto Check = [&](TForm& Form)
			{
				const auto Window = Form.GetHandle();
				BOOL Requested = FALSE;
				if (FAILED(DwmGetWindowAttribute(Window, 20, &Requested, sizeof(Requested))))
					WindowCaptureRequire(SUCCEEDED(DwmGetWindowAttribute(Window, 19, &Requested, sizeof(Requested))), "Read immersive caption");
				WindowCaptureRequire(bool(Requested) == App.IsDarkModeEnabled(), "Immersive caption follows mode");
			};
			for (const auto Style : { TFormBorderStyle::Window, TFormBorderStyle::ToolWindow, TFormBorderStyle::Dialog, TFormBorderStyle::None })
			{
				auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
				Form->BorderStyle = Style;
				if (Style == TFormBorderStyle::Window)
					Form->FormStyle = TFormStyle::MDIForm;
				Form->Show(SW_SHOWNOACTIVATE);
				Check(*Form);
				App.ColorMode = TColorMode::Light;
				CompleteAppearance(App);
				Check(*Form);
				App.ColorMode = TColorMode::Dark;
				CompleteAppearance(App);
				Check(*Form);
			}
		}

		void CheckPositionTip(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Track = Form->Create<TTrackBar>();
			Track.Parent = Form.get();
			Track.SetGeometry(TChildGeometry{ { 40, 50 }, 220, 40 });
			Track.Position = 40;
			Track.PositionToolTip = TTrackBarPositionToolTip::Top;
			Form->Show();
			const auto Window = Track.GetHandle();
			SetFocus(Window);
			for (auto Side : { TTrackBarPositionToolTip::Top, TTrackBarPositionToolTip::Bottom })
			{
				ValidateRect(Window, nullptr);
				Track.PositionToolTip = Side;
				WindowCaptureRequire(
					Window == Track.GetHandle() && !GetUpdateRect(Window, nullptr, FALSE), "Changing tip side leaves the trackbar intact");
				const auto Tip = reinterpret_cast<HWND>(SendMessageW(Window, TBM_GETTOOLTIPS, 0, 0));
				const auto CheckTip = [&]
				{
					RECT Field{}, Bubble{};
					GetWindowRect(Window, &Field);
					GetWindowRect(Tip, &Bubble);
					wchar_t Text[24]{};
					GetWindowTextW(Tip, Text, 24);
					WindowCaptureRequire(
						IsWindowVisible(Tip) && Text == std::to_wstring(Track.GetPosition()), "Visible tooltip reads current thumb position");
					WindowCaptureRequire(Side == TTrackBarPositionToolTip::Top ? Bubble.bottom <= Field.top : Bubble.top >= Field.bottom,
						"Trackbar tip is on the requested side");
				};
				RECT Thumb{};
				SendMessageW(Window, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&Thumb));
				const auto X = (Thumb.left + Thumb.right) / 2, Y = (Thumb.top + Thumb.bottom) / 2;
				SendMessageW(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(X, Y));
				SendMessageW(Window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(X + 10, Y));
				CheckTip();
				SendMessageW(Window, WM_LBUTTONUP, 0, MAKELPARAM(X + 10, Y));
				SendMessageW(Window, WM_KEYDOWN, VK_RIGHT, 0);
				CheckTip();
				SendMessageW(Window, WM_KEYUP, VK_RIGHT, 0);
				WindowCaptureRequire(!IsWindowVisible(Tip), "Position tip closes after keyboard adjustment");
			}
			Track.PositionToolTip = TTrackBarPositionToolTip::None;
			WindowCaptureRequire(Window == Track.GetHandle() && !SendMessageW(Window, TBM_GETTOOLTIPS, 0, 0), "Position tip turns off in place");
			Track.PositionToolTip = TTrackBarPositionToolTip::Bottom;
			SendMessageW(Window, WM_KEYDOWN, VK_LEFT, 0);
			WindowCaptureRequire(Window == Track.GetHandle() && IsWindowVisible(reinterpret_cast<HWND>(SendMessageW(Window, TBM_GETTOOLTIPS, 0, 0))),
				"Re-enabled position tip opens on the same trackbar");
			SendMessageW(Window, WM_KEYUP, VK_LEFT, 0);
		}

		void CheckListAnnotation(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 360, 180 } });
			auto& Edit = Form->Create<TTextEdit>();
			Edit.Parent = Form.get();
			auto& List = Form->Create<TListView>();
			List.Parent = Form.get();
			List.SetGeometry(TChildGeometry{ { 8, 48 }, 330, 116 });
			List.SetShowColumnHeaders(false);
			List.HideSelection = false;
			List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Name", -1 } }));
			std::array Rows{ TListViewItem{ "one", L"Alpha" }, TListViewItem{ "two", L"Beta" } };
			List.SetItems(TListItemCollection(Rows));
			Form->Show();
			const auto W = List.GetHandle();
			Rows[0].Annotation = L"ordinary";
			Rows[1].Annotation = L"Ctrl+Shift+F";
			List.SetItems(TListItemCollection(Rows));
			List.SetSelectedRows(std::array{ 1 });
			SetFocus(Edit.GetHandle());
			WindowCaptureRequire(GetFocus() != W && ListView_GetNextItem(W, -1, LVNI_SELECTED) == 1, "List has inactive selection");
			RECT R{};
			GetWindowRect(W, &R);
			TImageBitmap Image(R.right - R.left, R.bottom - R.top);
			POINT Origin{};
			ClientToScreen(W, &Origin);
			const auto Check = [&](int X, int Y)
			{
				GdiFlush();
				const auto Gray = SystemColor(COLOR_GRAYTEXT);
				for (int I : { 0, 1 })
				{
					RECT Label{};
					WindowCaptureRequire(ListView_GetItemRect(W, I, &Label, LVIR_LABEL), "List label bounds");
					const int After = Label.left + ListView_GetStringWidth(W, Rows[I].Text.c_str()) + MulDiv(14, GetDpiForWindow(W), 96);
					int Ink = 0;
					for (int Row = Label.top + 2; Row < Label.bottom - 2; ++Row)
					{
						const auto Fill = Image.Pixel(Label.right - 6 + X, Row + Y);
						for (int Col = After; Col < Label.right - 8; ++Col)
						{
							const auto Pixel = Image.Pixel(Col + X, Row + Y);
							if (abs(GetGValue(Pixel) - GetGValue(Gray)) < 24 && abs(GetGValue(Pixel) - GetGValue(Fill)) > 40)
								++Ink;
						}
					}
					WindowCaptureRequire(Ink > 10, I ? "Readable shortcut on inactive selection" : "Readable report annotation");
				}
			};
			const auto Paint = [&]
			{
				RedrawWindow(W, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE);
				const auto Screen = GetDC(W);
				RECT Client{};
				GetClientRect(W, &Client);
				const auto Copied = BitBlt(Image.Dc, 0, 0, Client.right, Client.bottom, Screen, 0, 0, SRCCOPY);
				ReleaseDC(W, Screen);
				WindowCaptureRequire(Copied, "Read painted report");
				Check(0, 0);
				PatBlt(Image.Dc, 0, 0, R.right - R.left, R.bottom - R.top, BLACKNESS);
				SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
				Check(0, 0);
				RenderOwnedWindow(W, Image, 0);
				Check(Origin.x - R.left, Origin.y - R.top);
			};
			Paint();
			auto Dialog = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Events = Form->Create<TApplicationEvents>();
			Events.GetOnModalBegin().BindRuntime(Events,
				[&](TComponent&)
				{
					Paint();
					Dialog->FinishModal(TModalResult::Accepted);
				});
			WindowCaptureRequire(Dialog->ShowModal(*Form, SW_HIDE) == TModalResult::Accepted, "Print report during modal input");
			Events.GetOnModalBegin().Clear();
		}

		void CheckCalendarColors(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Calendar = Form->Create<TMonthCalendar>();
			Calendar.Parent = Form.get();
			Calendar.SetGeometry(TChildGeometry{ { 0, 42 }, 260, 220 });
			auto& Date = Form->Create<TDateTimePicker>();
			Date.Parent = Form.get();
			Date.SetGeometry(TChildGeometry{ { 0, 4 }, 180, 26 });
			auto& Time = Form->Create<TDateTimePicker>();
			Time.Parent = Form.get();
			Time.Kind = TDateTimeKind::Time;
			Time.SetGeometry(TChildGeometry{ { 190, 4 }, 124, 26 });
			Form->Show();
			const auto Check = [](HWND W)
			{
				RECT Bounds{}, Ideal{};
				GetClientRect(W, &Bounds);
				WindowCaptureRequire(MonthCal_GetMinReqRect(W, &Ideal) && Bounds.right >= Ideal.right && Bounds.bottom >= Ideal.bottom,
					"Calendar fits its current theme metrics");
				TImageBitmap Image(Bounds.right, Bounds.bottom);
				SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
				GdiFlush();
				WindowCaptureRequire(Image.Pixel(1, 1) == SystemColor(COLOR_BTNFACE), "Calendar surround uses the dark background");
				for (auto Part : { MCGIP_PREV, MCGIP_NEXT })
				{
					MCGRIDINFO Info{ sizeof(Info) };
					Info.dwPart = Part;
					Info.dwFlags = MCGIF_RECT;
					WindowCaptureRequire(MonthCal_GetCalendarGridInfo(W, &Info), "Month calendar navigation bounds");
					const auto R = Info.rc;
					WindowCaptureRequire(R.top >= 0 && R.bottom <= Bounds.bottom && GetGValue(Image.Pixel(R.left + 3, R.top + 3)) < 100,
						"Dark calendar navigation button inside the header");
				}
			};
			Check(Calendar.GetHandle());
			const auto CheckButton = [](HWND W, POINT Point)
			{
				ClientToScreen(W, &Point);
				WindowCaptureRequire(GetGValue(TWindowImage(W).PixelAtScreen(Point)) < 100, "Dark picker button surface");
			};
			DATETIMEPICKERINFO Clock{ sizeof(Clock) };
			SendMessageW(Time.GetHandle(), DTM_GETDATETIMEPICKERINFO, 0, reinterpret_cast<LPARAM>(&Clock));
			WindowCaptureRequire(Clock.hwndUD != nullptr, "Time spinner present");
			CheckButton(Clock.hwndUD, { 2, 2 });
			SetFocus(Date.GetHandle());
			DATETIMEPICKERINFO Info{ sizeof(Info) };
			SendMessageW(Date.GetHandle(), DTM_GETDATETIMEPICKERINFO, 0, reinterpret_cast<LPARAM>(&Info));
			CheckButton(Date.GetHandle(), { Info.rcButton.left + 2, Info.rcButton.top + 2 });
			const auto Arrow = MAKELPARAM((Info.rcButton.left + Info.rcButton.right) / 2, (Info.rcButton.top + Info.rcButton.bottom) / 2);
			SendMessageW(Date.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Arrow);
			SendMessageW(Date.GetHandle(), WM_LBUTTONUP, 0, Arrow);
			const auto Popup = DateTime_GetMonthCal(Date.GetHandle());
			WindowCaptureRequire(Popup && IsWindowVisible(Popup), "Visible date picker popup");
			Check(Popup);
			DateTime_CloseMonthCal(Date.GetHandle());
		}

		void CheckComboHighlight(TUiContext& Ui, bool Dark)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 300, 240 } });
			auto& Combo = Form->Create<TComboBox>();
			Combo.Parent = Form.get();
			Combo.SetGeometry(TChildGeometry{ { 8, 8 }, 200, std::nullopt });
			const std::array<std::wstring_view, 3> Items{ L"Portugal", L"Puerto Rico", L"Qatar" };
			Combo.SetItems(Items, 0);
			auto& Images = Form->Create<TComboBoxEx>();
			Images.Parent = Form.get();
			Images.SetGeometry(TChildGeometry{ { 8, 48 }, 200, 24 });
			Images.Style = TComboBoxStyle::DropDownList;
			Images.SetItems(TComboExItems(std::array{ TComboExItem{ L"Portugal" }, TComboExItem{ L"Puerto Rico" }, TComboExItem{ L"Qatar" } }));
			Images.ItemIndex = 0;
			auto& List = Form->Create<TListBox>();
			List.Parent = Form.get();
			List.SetGeometry(TChildGeometry{ { 8, 90 }, 200, 100 });
			List.SetItems(Items, 0);
			Form->Show();
			const auto Pixel = [](HWND Window, int Y)
			{
				RECT Client{};
				GetClientRect(Window, &Client);
				TImageBitmap Image(Client.right, Client.bottom);
				SendMessageW(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
				GdiFlush();
				return Image.Pixel(Client.right - 45, Y);
			};
			const auto Highlight = GetSysColor(COLOR_HIGHLIGHT);
			for (auto Window : { Combo.GetHandle(), reinterpret_cast<HWND>(SendMessageW(Images.GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0)) })
			{
				COMBOBOXINFO Info{ sizeof(Info) };
				WindowCaptureRequire(GetComboBoxInfo(Window, &Info), "Combo list handle");
				SetFocus(List.GetHandle());
				const int Y = (Info.rcItem.top + Info.rcItem.bottom) / 2;
				const auto Idle = Pixel(Window, Y);
				SetFocus(Window);
				SendMessageW(Window, WM_UPDATEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
				WindowCaptureRequire(GetFocus() == Window && Idle != Highlight, "Combo receives focus from a normal unselected face");
				const auto Focused = Pixel(Window, Y);
				SendMessageW(Window, CB_SHOWDROPDOWN, TRUE, 0);
				const auto Height = static_cast<int>(SendMessageW(Window, CB_GETITEMHEIGHT, 0, 0));
				WindowCaptureRequire(IsWindowVisible(Info.hwndList) && Pixel(Info.hwndList, Height / 2) == Highlight &&
						Pixel(Info.hwndList, Height + Height / 2) == SystemColor(COLOR_WINDOW),
					"Combo popup highlights only the selected row");
				// The light visual style shows a focus rectangle and tints the open face. Dark uses a solid selection.
				WindowCaptureRequire(Dark ? Focused == Highlight && Pixel(Window, Y) == Highlight : Pixel(Window, Y) != Idle || Focused == Highlight,
					"Focused drop-down list field distinguishes its selection");
				SendMessageW(Window, CB_SHOWDROPDOWN, FALSE, 0);
			}
			// In-place choice lists keep keyboard focus in their edit field.
			WindowCaptureRequire(
				GetFocus() != List.GetHandle() && Pixel(List.GetHandle(), 5) == Highlight, "List selection stays visible without focus");
		}

		void CheckFieldAppearance(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 40, 40 }, { 230, 160 } });
			auto& Mask = Form->Create<TMaskEdit>();
			auto& Hot = Form->Create<THotKey>();
			auto& IP = Form->Create<TIPAddress>();
			IP.Address = L"192.0.2.1";
			auto& Next = Form->Create<TButton>();
			int Top = 8;
			for (TWinControl* Control : std::array<TWinControl*, 4>{ &Mask, &Hot, &IP, &Next })
			{
				Control->SetGeometry(TChildGeometry{ { 8, Top }, 200, 24 });
				Control->Parent = Form.get();
				Top += 32;
			}
			Form->Show();
			SetFocus(Next.GetHandle());
			for (bool Locked : { true, false })
			{
				Mask.ReadOnly = Locked;
				Hot.ReadOnly = Locked;
				IP.ReadOnly = Locked;
				const auto Reference = FindWindowExW(Mask.GetHandle(), nullptr, WC_EDITW, nullptr);
				const auto FocusedFrame = [&](HWND Window)
				{
					SetFocus(Window);
					RECT Bounds{};
					GetWindowRect(Window, &Bounds);
					const auto Color = TWindowImage(Form->GetHandle()).PixelAtScreen({ Bounds.right - 1, (Bounds.top + Bounds.bottom) / 2 });
					SetFocus(Next.GetHandle());
					return Color;
				};
				const auto Frame = FocusedFrame(Reference);
				WindowCaptureRequire(FocusedFrame(Hot.GetHandle()) == Frame, "Shortcut focus frame");
				WindowCaptureRequire(FocusedFrame(IP.GetHandle()) == Frame, "Address focus frame");
				const TWindowImage Image(Form->GetHandle());
				const auto Sample = [&](HWND Window, int Offset)
				{
					RECT Bounds{};
					WindowCaptureRequire(GetWindowRect(Window, &Bounds), "Edit field bounds");
					return Image.PixelAtScreen({ Bounds.right - 1 - Offset, (Bounds.top + Bounds.bottom) / 2 });
				};
				WindowCaptureRequire(Sample(Reference, 6) == SystemColor(Locked ? COLOR_BTNFACE : COLOR_WINDOW), "Edit background follows ReadOnly");
				for (auto Window : { Hot.GetHandle(), IP.GetHandle() })
					for (int Offset : { 0, 1, 6 })
						WindowCaptureRequire(Sample(Window, Offset) == Sample(Reference, Offset), "Shortcut and address match edit border and fill");
				if (Locked)
				{
					RECT Bounds{};
					GetClientRect(Hot.GetHandle(), &Bounds);
					MapWindowPoints(Hot.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Bounds), 2);
					bool Ink = false;
					int WindowPixels = 0;
					for (int Y = Bounds.top; Y < Bounds.bottom; ++Y)
						for (int X = Bounds.left; X < Bounds.right; ++X)
						{
							const auto Pixel = Image.PixelAtScreen({ X, Y });
							Ink |= Pixel == SystemColor(COLOR_WINDOWTEXT);
							WindowPixels += Pixel == SystemColor(COLOR_WINDOW);
						}
					WindowCaptureRequire(
						Ink && (SystemColor(COLOR_WINDOW) == SystemColor(COLOR_BTNFACE) || WindowPixels < Bounds.bottom - Bounds.top),
						"Read-only shortcut has no window-colored patch behind its text");
				}
			}
		}

		void CheckReadOnlyShortcut(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Hot = Form->Create<THotKey>();
			Hot.Parent = Form.get();
			Form->Show();
			const auto Window = Hot.GetHandle();
			SetFocus(Window);
			const auto Press = [&](WPARAM Key)
			{
				SendMessageW(Window, WM_KEYDOWN, Key, 0);
				SendMessageW(Window, WM_KEYUP, Key, 0);
			};
			for (bool Locked : { true, false })
			{
				Hot.ReadOnly = Locked;
				WindowCaptureRequire(GetFocus() == Window && Hot.GetTabStop(), "Shortcut remains a focusable tab stop");
				Hot.SetHotKey(TShortcut{ 'P', true, true, false });
				WindowCaptureRequire(Hot.GetHotKey()->Key == 'P', "Shortcut can be assigned from code");
				Press(VK_F2);
				WindowCaptureRequire(Hot.GetHotKey()->Key == (Locked ? 'P' : VK_F2), "Shortcut keyboard editing follows ReadOnly");
				RECT R{};
				GetClientRect(Window, &R);
				POINT Point{ R.right - 6, 6 };
				ClientToScreen(Window, &Point);
				TWindowImage(Form->GetHandle())
					.CheckedPixel(Point, Window, SystemColor(Locked ? COLOR_BTNFACE : COLOR_WINDOW), "Shortcut background");
			}
		}

		void CheckDarkFieldText(TUiContext& Ui)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 210, 90 } });
			auto& Hot = Form->Create<THotKey>();
			Hot.SetGeometry(TChildGeometry{ { 8, 8 }, 180, 24 });
			Hot.SetHotKey(TShortcut{ 'P', true, true, false });
			Hot.Parent = Form.get();
			auto& Label = Form->Create<TLabel>();
			Label.SetGeometry(TChildGeometry{ { 8, 45 }, 180, 26 });
			Label.Caption = L"&Disabled text";
			Label.SetBackgroundColor(TRgbColor{ 24, 40, 48 });
			Label.Enabled = false;
			Label.Parent = Form.get();
			Form->Show(SW_SHOWNOACTIVATE);
			for (bool Enabled : { true, false })
			{
				Hot.Enabled = Enabled;
				Label.Enabled = !Enabled;
				const TWindowImage Image(Form->GetHandle());
				const auto CheckText = [&](HWND Window, COLORREF Background, COLORREF Ink)
				{
					RECT R{};
					GetClientRect(Window, &R);
					MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&R), 2);
					const int Brightest = std::max({ GetRValue(Ink), GetGValue(Ink), GetBValue(Ink) });
					bool HasInk = false;
					int MaxInk = 0;
					for (int Y = R.top + 2; Y < R.bottom - 2; ++Y)
					{
						for (int X = R.left + 2; X < R.right - 2; ++X)
						{
							const auto Pixel = Image.PixelAtScreen({ X, Y });
							MaxInk = std::max<int>(MaxInk, std::max({ GetRValue(Pixel), GetGValue(Pixel), GetBValue(Pixel) }));
							HasInk |= Pixel == Ink;
						}
					}
					Image.CheckedPixel({ R.right - 6, R.top + 6 }, Window, Background, "Dark field background");
					WindowCaptureRequire(HasInk && MaxInk <= Brightest, "Field draws text in the effective color without embossing");
				};
				CheckText(
					Hot.GetHandle(), SystemColor(Enabled ? COLOR_WINDOW : COLOR_BTNFACE), SystemColor(Enabled ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
				CheckText(Label.GetHandle(), RGB(24, 40, 48), SystemColor(Enabled ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
				RECT R{};
				GetWindowRect(Hot.GetHandle(), &R);
				Image.CheckedPixel({ R.right - 1, (R.top + R.bottom) / 2 }, Hot.GetHandle(), SystemColor(Enabled ? COLOR_3DSHADOW : COLOR_3DDKSHADOW),
					"Dark hotkey frame");
			}
		}

		void CheckAddressFontLifetime(TForm& Form, TButton& Button)
		{
			const auto FontOf = [](HWND Window)
			{
				return reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
			};
			const auto Inherited = FontOf(Button.GetHandle());
			const TExplicitFont Explicit{ L"Segoe UI", 13 * 64, FW_BOLD };
			Button.SetFont(Explicit);
			const auto Shared = FontOf(Button.GetHandle());
			WindowCaptureRequire(Inherited && Shared && Shared != Inherited, "Distinct shared fonts for the address control");
			const auto Cycle = [&]
			{
				auto& Address = Form.Create<TIPAddress>();
				Address.Parent = &Form;
				// The native address window reports its installed font through its edit fields.
				const auto FieldFont = [&]
				{
					return FontOf(GetWindow(Address.GetHandle(), GW_CHILD));
				};
				WindowCaptureRequire(FieldFont() == Inherited, "New address control inherits its parent's font");
				Address.SetFont(Explicit);
				WindowCaptureRequire(FieldFont() == Shared, "Live address font matches the sibling button");
				Address.RecreateHandle();
				WindowCaptureRequire(FieldFont() == Shared, "Recreated address control uses the same shared font");
				Form.Erase(Address);
				GdiFlush();
				LOGFONTW Description{};
				WindowCaptureRequire(GetObjectW(Inherited, sizeof(Description), &Description) == sizeof(Description) &&
						GetObjectW(Shared, sizeof(Description), &Description) == sizeof(Description) && Description.lfWeight == FW_BOLD,
					"Changing, recreating and destroying the IPv4 control preserves both shared fonts");
			};
			Cycle();
			const auto Before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
			for (int I = 0; I < 4; ++I)
				Cycle();
			WindowCaptureRequire(
				GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == Before, "IPv4 font changes and recreation release GDI objects");
		}

	}

	int ColorModes(const std::filesystem::path& Capture)
	{
		return OnPrivateDesktop(
			[&]
			{
				TUiContext Ui;
				TApplication App(Ui);
				WindowCaptureRequire(App.ColorMode == TColorMode::Light && !App.IsDarkModeEnabled(), "Default application theme");
				auto Sender = MakeComponent<TComponent>(TConstructionContext(Ui));
				int Changes = 0;
				App.GetOnColorModeChanged().BindRuntime(*Sender,
					[&](TComponent&)
					{
						++Changes;
					});
				std::array<COLORREF, 3> LightFaces{};
				for (auto Mode : { TColorMode::Light, TColorMode::Dark })
				{
					App.ColorMode = Mode;
					const bool Dark = App.IsDarkModeEnabled();
					CheckGlyphEdges(Ui, Dark);
					CheckLabelWordWrap(Ui);
					CheckComboHighlight(Ui, Dark);
					if (Dark)
						CheckCalendarColors(Ui);
					CheckListAnnotation(Ui);
					CheckReadOnlyShortcut(Ui);
					CheckFieldAppearance(Ui);
					CheckPositionTip(Ui);
					CheckButtonImages(Ui);
					if (Dark)
					{
						CheckDarkFieldText(Ui);
						CheckDarkToolbar(Ui);
					}
					else
						CheckLightToolbarImages(Ui);
					auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
					Form->Caption = L"Workspace settings";
					Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 504, 336 } });
					auto Add = [&]<class T>(int X, int Y, int Width, int Height) -> T&
					{
						auto& C = Form->Create<T>();
						C.Parent = Form.get();
						auto Bounds = std::get<TChildGeometry>(C.GetGeometry());
						Bounds.Position = { X, Y };
						if (Bounds.Width)
							Bounds.Width = Width;
						if (Bounds.Height)
							Bounds.Height = Height;
						C.SetGeometry(Bounds);
						return C;
					};
					auto& Edit = Add.operator()<TTextEdit>(16, 16, 244, 26);
					Edit.SetText(L"Project workspace");
					auto& Combo = Add.operator()<TComboBox>(272, 16, 216, 26);
					Combo.SetItems(std::array<std::wstring_view, 2>{ L"All components", L"Favorites" }, 0);
					auto& Tree = Add.operator()<TTreeView>(16, 54, 180, 138);
					Tree.AddNode({}, L"Components");
					Tree.AddNode({}, L"Forms");
					Tree.AddNode({}, L"Settings");
					auto& List = Add.operator()<TListView>(208, 54, 280, 138);
					List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 155 }, TListViewColumn{ L"Type", 96 } }));
					List.SetItems(TListItemCollection(std::array{
						TListViewItem{ "main", L"Main window", "", {}, { L"Form" } }, TListViewItem{ "tools", L"Toolbox", "", {}, { L"Panel" } } }));
					auto& Scroll = Add.operator()<TScrollBar>(16, 211, 250, 18);
					auto& Button = Add.operator()<TButton>(368, 207, 120, 30);
					Button.Caption = L"Apply";
					auto& Menu = Form->Create<TMainMenu>();
					auto& File = Menu.AddItem(TMenuItemKind::Submenu);
					File.Caption = L"&File";
					File.AddItem(TMenuItemKind::Command).Caption = L"Close";
					Form->SetMainMenu(TComponentRef<TMainMenu>(Menu));
					auto& Progress = Add.operator()<TProgressBar>(16, 258, 180, 22);
					Progress.SetRange(0, 100, 50);
					auto& Rich = Add.operator()<TRichEdit>(208, 252, 280, 38);
					Rich.SetLines(TStringList(std::array<std::wstring_view, 1>{ L"Notes" }));
					auto& Status = Form->Create<TStatusBar>();
					Status.Parent = Form.get();
					Status.Align = TAlign::Bottom;
					Status.SimplePanel = true;
					Status.SimpleText = L"Ready";
					Form->Show(SW_SHOWNOACTIVATE);
					const HWND Root = Form->GetHandle();
					if (Dark && !Capture.empty())
						CaptureWindowScene(*Form, Root, Capture);
					TWindowImage Image(Root);
					auto Pixel = [&](HWND Control, int X, int Y)
					{
						POINT Position{ X, Y };
						ClientToScreen(Control, &Position);
						return Image.PixelAtScreen(Position);
					};
					WindowCaptureRequire(Pixel(Root, 5, 5) == SystemColor(COLOR_BTNFACE), "Form face pixel");
					WindowCaptureRequire(Pixel(Edit.GetHandle(), 115, 8) == SystemColor(COLOR_WINDOW), "Edit fill pixel");
					const auto ViewInk = Dark ? RGB(0x29, 0x31, 0x34) : GetSysColor(COLOR_WINDOW);
					WindowCaptureRequire(
						Pixel(Tree.GetHandle(), 10, 106) == ViewInk && Pixel(List.GetHandle(), 10, 106) == ViewInk, "View fill pixels");
					if (Dark)
					{
						for (auto Window : { Edit.GetHandle(), Rich.GetHandle(), List.GetHandle() })
						{
							RECT Frame{};
							GetWindowRect(Window, &Frame);
							Image.CheckedPixel(
								{ Frame.right - 1, (Frame.top + Frame.bottom) / 2 }, Window, SystemColor(COLOR_3DSHADOW), "Dark native client edge");
						}
						const HWND Header = ListView_GetHeader(List.GetHandle());
						WindowCaptureRequire(Pixel(Header, 90, 6) == SystemColor(COLOR_BTNFACE), "Dark list header face");
						RECT HeaderCell{};
						Header_GetItemRect(Header, 0, &HeaderCell);
						InflateRect(&HeaderCell, -3, -2);
						bool Readable = false;
						for (int Y = HeaderCell.top; Y < HeaderCell.bottom && !Readable; ++Y)
							for (int X = HeaderCell.left; X < HeaderCell.right && !Readable; ++X)
								Readable = GetGValue(Pixel(Header, X, Y)) >= 160;
						WindowCaptureRequire(Readable, "Dark header caption contrasts with its face");
						WindowCaptureRequire(Pixel(Progress.GetHandle(), 15, 8) == SystemColor(COLOR_HIGHLIGHT), "Dark progress fill");
						WindowCaptureRequire(Pixel(Rich.GetHandle(), 170, 12) == SystemColor(COLOR_WINDOW), "Dark rich edit background");
						RECT StatusBounds{};
						GetClientRect(Status.GetHandle(), &StatusBounds);
						bool SimpleTextInk = false;
						for (int Y = 2; Y < StatusBounds.bottom - 2 && !SimpleTextInk; ++Y)
							for (int X = 3; X < 40 && !SimpleTextInk; ++X)
								SimpleTextInk = GetGValue(Pixel(Status.GetHandle(), X, Y)) >= 160;
						WindowCaptureRequire(SimpleTextInk, "Dark simple status text is visible");
						CheckStatusBarPanelClip(Status);
						Status.SimplePanel = true;
						MENUBARINFO MenuBar{ sizeof(MenuBar) };
						WindowCaptureRequire(GetMenuBarInfo(Root, OBJID_MENU, 0, &MenuBar) &&
								Image.PixelAtScreen({ MenuBar.rcBar.right - 5, (MenuBar.rcBar.top + MenuBar.rcBar.bottom) / 2 }) ==
									SystemColor(COLOR_MENU),
							"Dark native menu bar face");
						BOOL Caption = FALSE;
						const bool Title = (SUCCEEDED(DwmGetWindowAttribute(Root, 20, &Caption, sizeof(Caption))) && Caption) ||
							(SUCCEEDED(DwmGetWindowAttribute(Root, 19, &Caption, sizeof(Caption))) && Caption);
						WindowCaptureRequire(Title, "DWM title bar dark");
					}
					if (Dark)
					{
						CheckMessageBox(*Form, App);
						auto& Task = Form->Create<TTaskDialog>();
						Task.Title = L"Project settings";
						Task.RadioButtons = TStringList(std::array<std::wstring_view, 2>{ L"All pages", L"Current page" });
						Task.ExpandedText = L"The workspace contains several documents.";
						Task.Options = TDF_EXPANDED_BY_DEFAULT;
						Task.Text = L"The selected workspace is ready.";
						CaptureCommonDialog(*Form, Task, Capture.empty() ? Capture : Capture.parent_path() / "TTaskDialog.bmp");
					}
					if (Dark && !Capture.empty())
					{
						CaptureCommonDialog(*Form, Form->Create<TColorDialog>(), Capture.parent_path() / "TColorDialog.bmp");
						CaptureCommonDialog(*Form, Form->Create<TFontDialog>(), Capture.parent_path() / "TFontDialog.bmp");
					}
					const std::array Faces{ Pixel(Button.GetHandle(), 12, 12), Pixel(Scroll.GetHandle(), 100, 8), Pixel(Combo.GetHandle(), 110, 9) };
					if (Mode == TColorMode::Light)
						LightFaces = Faces;
					for (std::size_t Index = 0; Index < Faces.size(); ++Index)
					{
						const auto Ink = Faces[Index];
						WindowCaptureRequire(Ink != CLR_INVALID, "Native face pixel is inside the control");
						if (Dark)
							WindowCaptureRequire(Ink != LightFaces[Index] && GetRValue(Ink) < 150 && GetGValue(Ink) < 150 && GetBValue(Ink) < 150,
								"Button, scrollbar and combo faces switch from the light to the dark theme");
					}
				}
				App.ColorMode = TColorMode::Light;
				WindowCaptureRequire(Changes == 2 && !App.IsDarkModeEnabled(), "Application theme change notifications");
				DWORD Light = 1, Size = sizeof(Light);
				const bool SystemDark = RegGetValueW(HKEY_CURRENT_USER, LR"(Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)",
											L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &Light, &Size) == ERROR_SUCCESS &&
					!Light;
				App.ColorMode = TColorMode::Dark;
				const bool Supported = App.IsDarkModeEnabled();
				if (Supported)
					CheckDarkCaptions(Ui, App);
				App.ColorMode = TColorMode::System;
				WindowCaptureRequire(App.IsDarkModeEnabled() == (Supported && SystemDark), "System mode follows the Windows app preference");
				{
					auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
					auto& Probe = Form->Create<TDarkStateProbe>();
					Probe.Parent = Form.get();
					Form->Show(SW_SHOWNOACTIVATE);
					bool Delivered = false;
					for (auto Mode : { TColorMode::Light, TColorMode::Dark, TColorMode::Light, TColorMode::System })
					{
						const bool Before = App.IsDarkModeEnabled();
						Probe.Seen.clear();
						App.ColorMode = Mode;
						CompleteAppearance(App);
						const bool After = App.IsDarkModeEnabled();
						WindowCaptureRequire(Dcl::IsDarkModeEnabled() == After, "Free dark state agrees with the application");
						WindowCaptureRequire(std::ranges::all_of(Probe.Seen,
												 [&](bool Seen)
												 {
													 return Seen == After;
												 }),
							"PresentationChanged sees the new dark state");
						if (Before != After)
						{
							WindowCaptureRequire(!Probe.Seen.empty(), "A color mode switch reaches PresentationChanged");
							Delivered = true;
						}
					}
					WindowCaptureRequire(Delivered == Supported, "Dark switches were observed");
				}
				CheckPresentationDelivery(Ui, App, Supported);
				if (Supported)
					CheckHiddenAppearance(Ui, App);
				if (Supported)
					CheckToolbarPresentationWrites(Ui, App, false);
				CheckToolbarPresentationWrites(Ui, App, true);
				App.ColorMode = TColorMode::System;
				if (Supported)
				{
					TTestAppPreference Preference;
					Preference.Set(1);
					auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
					auto& List = Form->Create<TListView>();
					List.Parent = Form.get();
					Form->Show(SW_SHOWNOACTIVATE);
					const auto Handle = List.GetHandle();
					for (DWORD UseLight : { 1u, 0u, 1u })
					{
						Preference.Set(UseLight);
						SendMessageW(Form->GetHandle(), WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"ImmersiveColorSet"));
						SendMessageW(Form->GetHandle(), WM_SYSCOLORCHANGE, 0, 0);
						CompleteAppearance(App);
						WindowCaptureRequire(
							App.ColorMode == TColorMode::System && App.IsDarkModeEnabled() == !UseLight, "Live Windows app preference");
						WindowCaptureRequire(Handle == List.GetHandle() &&
								ListView_GetBkColor(Handle) == (UseLight ? GetSysColor(COLOR_WINDOW) : RGB(0x29, 0x31, 0x34)),
							"Live list background on original HWND");
					}
				}
				App.ColorMode = TColorMode::Light;
				return 0;
			});
	}

	int NativeInputControls()
	{
		return OnPrivateDesktop(
			[]
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
				Form->Name = "Network";
				Form->SetGeometry(TFormGeometry{ { 30, 30 }, { 320, 180 } });
				auto& IP = Form->Create<TIPAddress>();
				IP.Name = "Host";
				IP.ReadOnly = true;
				IP.Parent = Form.get();
				IP.SetFieldRange(0, { 1, 223 });
				IP.Address = L"192.0.2.1";
				auto& Button = Form->Create<TButton>();
				Button.Name = "Connect";
				Button.Parent = Form.get();
				Button.SetGeometry(TChildGeometry{ { 0, 35 }, 120, 28 });
				Button.Caption = L"Connect";
				Button.Style = TButtonStyle::SplitButton;
				Form->SetDefaultButton(TComponentRef<TButton>(Button));
				auto& Menu = Form->Create<TContextMenu>();
				Menu.Name = "Servers";
				Menu.AddItem(TMenuItemKind::Command).Name = "Local";
				Button.DropDownMenu = TComponentRef<TContextMenu>(Menu);
				auto& List = Form->Create<TListView>();
				List.Name = "Addresses";
				List.Parent = Form.get();
				List.SetGeometry(TChildGeometry{ { 0, 72 }, 260, 84 });
				List.GridLines = true;
				auto Set = CreateFullFormComponentSet();
				auto Document = ReadForm(WriteForm(CaptureForm(*Form).GetDocument(), Set->GetCatalog()), Set->GetCatalog());
				TFormLoadOptions Load;
				Load.Components = Set;
				Load.Mode = TConstructionMode::Runtime();
				auto Copy = LoadForm(Ui, Document, Load);
				auto& SavedIP = dynamic_cast<TIPAddress&>(*Copy.GetRoot().FindComponent("Host"));
				auto& SavedButton = dynamic_cast<TButton&>(*Copy.GetRoot().FindComponent("Connect"));
				WindowCaptureRequire(SavedIP.ReadOnly && SavedIP.Address == L"192.0.2.1" && SavedIP.GetFieldRange(0) == TIPAddressRange{ 1, 223 },
					"Address and field limits round trip");
				WindowCaptureRequire(SavedButton.Style == TButtonStyle::SplitButton &&
						SavedButton.GetDropDownMenu().Get() == Copy.GetRoot().FindComponent("Servers") &&
						dynamic_cast<TListView&>(*Copy.GetRoot().FindComponent("Addresses")).GridLines,
					"Split menu and grid lines round trip");
				IP.ReadOnly = false;
				Form->Show();
				const HWND ListWindow = List.GetHandle();
				unsigned Clicks = 0, Drops = 0, Openings = 0, Edits = 0;
				Button.GetOnClick().BindRuntime(*Form,
					[&](TComponent&)
					{
						++Clicks;
					});
				Button.GetOnDropDownClick().BindRuntime(*Form,
					[&](TComponent&)
					{
						++Drops;
					});
				Menu.GetOnOpening().BindRuntime(*Form,
					[&](TComponent&)
					{
						++Openings;
						Button.SetDropDownMenu({});
					});
				IP.GetOnChange().BindRuntime(*Form,
					[&](TComponent&)
					{
						++Edits;
					});
				for (auto Mode : { TColorMode::Light, TColorMode::Dark })
				{
					App.ColorMode = Mode;
					CompleteAppearance(App);
					DWORD Packed{};
					WindowCaptureRequire(SendMessageW(IP.GetHandle(), IPM_GETADDRESS, 0, reinterpret_cast<LPARAM>(&Packed)) == 4 &&
							Packed == MAKEIPADDRESS(192, 0, 2, 1),
						"All four IPv4 bytes were projected");
					const TWindowImage Face(Form->GetHandle());
					POINT Sample{ 8, 3 };
					ClientToScreen(IP.GetHandle(), &Sample);
					Face.CheckedPixel(Sample, IP.GetHandle(), SystemColor(COLOR_WINDOW), "IPv4 field background");
					WindowCaptureRequire(
						(GetWindowLongPtrW(Button.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_DEFSPLITBUTTON, "Default split button retains arrow");
					Button.Style = TButtonStyle::PushButton;
					WindowCaptureRequire((GetWindowLongPtrW(Button.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_DEFPUSHBUTTON, "Live push style");
					Button.Style = TButtonStyle::SplitButton;
					SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
					NMBCDROPDOWN Drop{};
					Drop.hdr = { Button.GetHandle(), static_cast<UINT_PTR>(GetDlgCtrlID(Button.GetHandle())), BCN_DROPDOWN };
					GetClientRect(Button.GetHandle(), &Drop.rcButton);
					Button.SetDropDownMenu(TComponentRef<TContextMenu>(Menu));
					SendMessageW(Form->GetHandle(), WM_NOTIFY, Drop.hdr.idFrom, reinterpret_cast<LPARAM>(&Drop));
					WindowCaptureRequire(Drops == Clicks && Drops == Openings && Drops != 0, "Arrow opens menu independently from primary click");
					Button.SetEnabled(false);
					SendMessageW(Form->GetHandle(), WM_NOTIFY, Drop.hdr.idFrom, reinterpret_cast<LPARAM>(&Drop));
					Button.SetEnabled(true);
					WindowCaptureRequire(Drops == Openings, "Disabled split button ignores drop-down");
					WindowCaptureRequire(ListView_GetExtendedListViewStyle(ListWindow) & LVS_EX_GRIDLINES, "Report grid lines applied");
					List.GridLines = false;
					WindowCaptureRequire(List.GetHandle() == ListWindow && !(ListView_GetExtendedListViewStyle(ListWindow) & LVS_EX_GRIDLINES),
						"Grid lines toggle in place");
					List.GridLines = true;
				}
				IP.ReadOnly = true;
				const auto CheckLocked = [&]
				{
					WindowCaptureRequire(IP.GetTabStop() && IsWindowEnabled(IP.GetHandle()), "Locked address keeps its tab stop");
					for (int I = 0; I < 4; ++I)
					{
						SendMessageW(IP.GetHandle(), IPM_SETFOCUS, I, 0);
						const auto Field = GetFocus();
						WindowCaptureRequire(GetParent(Field) == IP.GetHandle() && (GetWindowLongPtrW(Field, GWL_STYLE) & ES_READONLY),
							"Every IPv4 field is focusable and read-only");
						SendMessageW(Field, EM_SETSEL, 0, -1);
						SendMessageW(Field, WM_CHAR, L'8', 0);
						SendMessageW(Field, WM_CLEAR, 0, 0);
					}
					WindowCaptureRequire(IP.Address == L"192.0.2.1" && !Edits, "Locked IPv4 fields reject input without change events");
				};
				CheckLocked();
				IP.RecreateHandle();
				CheckLocked();
				IP.ReadOnly = false;
				SendMessageW(IP.GetHandle(), IPM_SETFOCUS, 3, 0);
				const HWND Field = GetFocus();
				WindowCaptureRequire(GetParent(Field) == IP.GetHandle(), "Focus reaches the requested IPv4 field");
				SendMessageW(Field, EM_SETSEL, 0, -1);
				SendMessageW(Field, WM_CHAR, L'8', 0);
				WindowCaptureRequire(IP.Address == L"192.0.2.8" && Edits > 0, "Typing updates the address before focus leaves the field");
				const auto BeforeCommit = Edits;
				NMIPADDRESS Change{};
				Change.hdr = { IP.GetHandle(), static_cast<UINT_PTR>(GetDlgCtrlID(IP.GetHandle())), IPN_FIELDCHANGED };
				Change.iField = 0;
				Change.iValue = 250;
				SendMessageW(Form->GetHandle(), WM_NOTIFY, Change.hdr.idFrom, reinterpret_cast<LPARAM>(&Change));
				WindowCaptureRequire(
					Change.iValue == 223 && IP.Address == L"223.0.2.8" && Edits == BeforeCommit + 1, "Native field range and change event");
				IP.RecreateHandle();
				DWORD Read{};
				WindowCaptureRequire(
					SendMessageW(IP.GetHandle(), IPM_GETADDRESS, 0, reinterpret_cast<LPARAM>(&Read)) == 4 && Read == MAKEIPADDRESS(223, 0, 2, 8),
					"Address survives recreation");
				IP.Address = L"";
				WindowCaptureRequire(SendMessageW(IP.GetHandle(), IPM_ISBLANK, 0, 0) != 0, "Empty address clears all native fields");
				CheckAddressFontLifetime(*Form, Button);
				return 0;
			});
	}

	int TabSheetBackgrounds()
	{
		return OnPrivateDesktop(
			[&]
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
				Form->Name = "SheetHost";
				Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 460, 460 } });
				auto& Pages = Form->Create<TPageControl>();
				Pages.Name = "Pages";
				Pages.Parent = Form.get();
				Pages.Align = TAlign::Client;
				auto& Sheet = Pages.AddPage(L"General");
				Sheet.Name = "General";
				Pages.AddPage(L"History").Name = "History";
				Pages.AddPage(L"Memory").Name = "Memory";
				auto Add = [&]<class T>(TWinControl& Parent, const char* Name, int X, int Y, int Width, int Height) -> T&
				{
					auto& C = Parent.Create<T>();
					C.Name = Name;
					C.Parent = &Parent;
					C.SetGeometry(TChildGeometry{ { X, Y }, Width, Height });
					return C;
				};
				auto& Label = Add.operator()<TLabel>(Sheet, "Label", 10, 10, 200, 22);
				Label.Caption = L"Label";
				auto& Check = Add.operator()<TCheckBox>(Sheet, "Check", 10, 40, 200, 22);
				Check.Caption = L"Check";
				auto& Button = Add.operator()<TButton>(Sheet, "Button", 10, 70, 100, 28);
				Button.Caption = L"Button";
				auto& Group = Add.operator()<TGroupBox>(Sheet, "Group", 220, 10, 200, 90);
				Group.Caption = L"Group";
				auto& Panel = Add.operator()<TPanel>(Sheet, "Plain", 10, 110, 200, 90);
				Panel.ShowCaption = false;
				auto& Inner = Add.operator()<TLabel>(Panel, "Inner", 10, 10, 150, 22);
				Inner.Caption = L"Inner";
				auto& Beveled = Add.operator()<TPanel>(Sheet, "Beveled", 220, 110, 200, 90);
				Beveled.BevelOuter = TPanelBevel::Raised;
				Beveled.ShowCaption = false;
				auto& Colored = Add.operator()<TLabel>(Sheet, "Colored", 10, 210, 200, 22);
				Colored.Caption = L"Colored";
				Colored.BackgroundColor = TSystemColor::Highlight;
				auto& Categories = Add.operator()<TCategoryPanelGroup>(Sheet, "Categories", 220, 205, 200, 60);
				Categories.Align = TAlign::None;
				Categories.SetGeometry(TChildGeometry{ { 220, 205 }, 200, 60 });
				auto& Buttons = Add.operator()<TButtonGroup>(Sheet, "Buttons", 10, 238, 200, 30);
				auto& Labeled = Add.operator()<TLabeledEdit>(Sheet, "Labeled", 220, 275, 200, 46);
				auto& Track = Add.operator()<TTrackBar>(Sheet, "Track", 10, 280, 200, 32);
				auto& Cards = Add.operator()<TCardPanel>(Sheet, "Cards", 10, 320, 200, 70);
				auto& Card = Cards.AddCard();
				Card.Name = "Card";
				auto& Nested = Add.operator()<TPanel>(Card, "Nested", 10, 10, 120, 40);
				Nested.ShowCaption = false;
				Form->Show(SW_SHOWNOACTIVATE);
				// Light first, then a live switch to Dark on the same windows.
				for (auto Mode : { TColorMode::Light, TColorMode::Dark })
				{
					App.ColorMode = Mode;
					CompleteAppearance(App);
					const TWindowImage Image(Form->GetHandle());
					auto Pixel = [&](const TWinControl& Control, int X, int Y)
					{
						RECT Client{};
						GetClientRect(Control.GetHandle(), &Client);
						POINT Position{ X < 0 ? Client.right + X : X, Y < 0 ? Client.bottom + Y : Y };
						ClientToScreen(Control.GetHandle(), &Position);
						return Image.PixelAtScreen(Position);
					};
					const auto Body = Pixel(Sheet, 300, 260);
					std::printf("TAB_SHEET_PIXELS dark=%d body=%06lx label=%06lx check=%06lx button=%06lx group=%06lx panel=%06lx inner=%06lx%c",
						App.IsDarkModeEnabled(), Body, Pixel(Label, -4, 4), Pixel(Check, -4, 4), Pixel(Button, 0, 0), Pixel(Group, 100, 60),
						Pixel(Panel, 180, 60), Pixel(Inner, -4, 4), 10);
					if (Mode == TColorMode::Light)
					{
						// The sheet paints the visual-style tab body.
						RECT Client{};
						GetClientRect(Sheet.GetHandle(), &Client);
						TImageBitmap Reference(Client.right, Client.bottom);
						const auto Theme = OpenThemeDataForDpi(nullptr, L"TAB", GetDpiForWindow(Sheet.GetHandle()));
						WindowCaptureRequire(Theme && SUCCEEDED(DrawThemeBackground(Theme, Reference.Dc, TABP_BODY, 0, &Client, nullptr)),
							"Draw the reference tab body");
						CloseThemeData(Theme);
						WindowCaptureRequire(Body == Reference.Pixel(300, 260), "Light tab sheet shows the themed tab body");
					}
					else if (App.IsDarkModeEnabled())
					{
						WindowCaptureRequire(Body == SystemColor(COLOR_BTNFACE), "Dark tab sheet shows the dark tab pane color");
						CheckDarkTabs(Pages.GetHandle());
						CheckTabStripPositions(Ui);
					}
					WindowCaptureRequire(Pixel(Label, -4, 4) == Body, "Label shows the sheet background");
					WindowCaptureRequire(Pixel(Check, -4, 4) == Body, "Check box shows the sheet background");
					WindowCaptureRequire(Pixel(Button, 0, 0) == Body, "Button corner shows the sheet background");
					WindowCaptureRequire(Pixel(Group, 100, 60) == Body, "Group box interior shows the sheet background");
					WindowCaptureRequire(Pixel(Panel, 180, 60) == Body && Pixel(Inner, -4, 4) == Body,
						"Parent-background panel and its label show the sheet background");
					WindowCaptureRequire(Pixel(Beveled, 100, 60) == Body, "Beveled panel interior shows the sheet background");
					WindowCaptureRequire(Pixel(Categories, 100, 30) == Body, "Category panel group shows the sheet background");
					WindowCaptureRequire(Pixel(Buttons, 100, 12) == Body, "Button group shows the sheet background");
					WindowCaptureRequire(Pixel(Labeled, -4, 4) == Body, "Labeled edit label shows the sheet background");
					WindowCaptureRequire(Pixel(Track, -2, 2) == Body, "Track bar shows the sheet background");
					WindowCaptureRequire(
						Pixel(Card, -4, 4) == Body && Pixel(Nested, 60, 20) == Body, "Card page and its nested panel show the sheet background");
					WindowCaptureRequire(Pixel(Colored, -4, 4) == SystemColor(COLOR_HIGHLIGHT), "Explicit label color wins");
					// The category panel group draws a flat window frame line instead of a sunken edge.
					const auto GroupWindow = Categories.GetHandle();
					WindowCaptureRequire(
						(GetWindowLongPtrW(GroupWindow, GWL_STYLE) & WS_BORDER) && !(GetWindowLongPtrW(GroupWindow, GWL_EXSTYLE) & WS_EX_CLIENTEDGE),
						"Category panel group has a window frame line");
					RECT GroupBounds{};
					GetWindowRect(GroupWindow, &GroupBounds);
					const auto Line = Image.PixelAtScreen(POINT{ GroupBounds.left + 50, GroupBounds.top });
					WindowCaptureRequire(Line != Body && Line == Image.PixelAtScreen(POINT{ GroupBounds.left, GroupBounds.top + 30 }),
						"Category panel group frame line is one color");
					WindowCaptureRequire(Image.PixelAtScreen(POINT{ GroupBounds.left + 50, GroupBounds.top + 1 }) != Line,
						"Category panel group frame line is one pixel wide");
					if (Mode == TColorMode::Light)
						WindowCaptureRequire(Line == GetSysColor(COLOR_WINDOWFRAME), "Light category frame uses the window frame color");
				}
				App.ColorMode = TColorMode::Light;

				// The writer elides the flat default and keeps an explicit bevel.
				const auto Components = CreateFullFormComponentSet();
				const auto Text = WriteForm(CaptureForm(*Form).GetDocument(), Components->GetCatalog());
				const auto First = Text.find("\"BevelOuter\"");
				WindowCaptureRequire(
					First != Text.npos && Text.find("\"BevelOuter\"", First + 1) == Text.npos && Text.find("\"BevelOuter\": \"Raised\"") == First,
					"The bevel default is elided and an explicit bevel is stored");
				const auto Document = ReadForm(Text, Components->GetCatalog());
				std::string Plain, Raised;
				for (const auto& Node : Document.GetData().Nodes)
					if (Node.Name == "Plain" || Node.Name == "Beveled")
						(Node.Name == "Plain" ? Plain : Raised) = Node.Id;
				TFormLoadOptions Load;
				Load.Mode = TConstructionMode::Runtime();
				Load.Components = Components;
				auto Reloaded = LoadForm(Ui, Document, Load);
				WindowCaptureRequire(Reloaded.GetReference<TPanel>(Plain).Get()->BevelOuter == TPanelBevel::None &&
						Reloaded.GetReference<TPanel>(Raised).Get()->BevelOuter == TPanelBevel::Raised,
					"Panel bevels round trip");
				return 0;
			});
	}

	int ControlStates()
	{
		return OnPrivateDesktop(
			[&]
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
				Form->Name = "StateHost";
				Form->SetGeometry(TFormGeometry{ { 50, 50 }, { 460, 470 } });
				auto Add = [&]<class T>(TWinControl& Parent, const char* Name, int X, int Y, int Width, int Height) -> T&
				{
					auto& C = Parent.Create<T>();
					C.Name = Name;
					C.Parent = &Parent;
					C.SetGeometry(TChildGeometry{ { X, Y }, Width, Height });
					return C;
				};
				auto& Outer = Add.operator()<TPanel>(*Form, "Outer", 10, 10, 200, 140);
				auto& Edit = Add.operator()<TTextEdit>(Outer, "Edit", 10, 10, 150, 24);
				auto& Button = Add.operator()<TButton>(Outer, "Button", 10, 40, 100, 28);
				auto& Inner = Add.operator()<TPanel>(Outer, "Inner", 10, 75, 180, 55);
				auto& Nested = Add.operator()<TButton>(Inner, "Nested", 10, 10, 100, 28);
				auto& ReadOnly = Add.operator()<TTextEdit>(*Form, "ReadOnly", 220, 10, 200, 24);
				ReadOnly.ReadOnly = true;
				auto& Colored = Add.operator()<TTextEdit>(*Form, "Colored", 220, 40, 200, 24);
				Colored.ReadOnly = true;
				Colored.BackgroundColor = TSystemColor::Highlight;
				auto& Box = Add.operator()<TScrollBox>(*Form, "Box", 220, 75, 200, 80);
				auto& Rich = Add.operator()<TRichEdit>(*Form, "Rich", 220, 165, 200, 80);
				Form->Show(SW_SHOWNOACTIVATE);
				CompleteAppearance(App);

				// The effective state follows the parent chain while each control keeps its own value.
				auto Native = [](const TWinControl& C)
				{
					return IsWindowEnabled(C.GetHandle()) != FALSE;
				};
				Nested.Enabled = false;
				Outer.Enabled = false;
				CompleteAppearance(App);
				WindowCaptureRequire(!Edit.GetEnabled() && !Native(Edit) && Edit.GetLocalEnabled(), "Disabled panel disables its edit");
				WindowCaptureRequire(!Button.GetEnabled() && !Native(Button) && Button.GetLocalEnabled(), "Disabled panel disables its button");
				WindowCaptureRequire(!Inner.GetEnabled() && !Native(Nested), "Disabled panel disables nested controls");
				Outer.Enabled = true;
				CompleteAppearance(App);
				WindowCaptureRequire(Edit.GetEnabled() && Native(Edit) && Button.GetEnabled() && Native(Button) && Native(Inner),
					"Enabling the panel restores its controls");
				WindowCaptureRequire(!Nested.GetEnabled() && !Native(Nested) && !Nested.GetLocalEnabled(), "A disabled child stays disabled");

				const TWindowImage Image(Form->GetHandle());
				auto Pixel = [&](const TWinControl& Control, int X, int Y)
				{
					POINT Position{ X, Y };
					ClientToScreen(Control.GetHandle(), &Position);
					return Image.PixelAtScreen(Position);
				};
				WindowCaptureRequire(Pixel(ReadOnly, 190, 12) == SystemColor(COLOR_BTNFACE), "Read-only edit shows the control face");
				WindowCaptureRequire(Pixel(Colored, 190, 12) == SystemColor(COLOR_HIGHLIGHT), "Explicit read-only edit color wins");

				// Text and read-only changes repaint the edit on the same window, like a plain edit, and leave the parent alone.
				struct TPaints
				{
					int Erase = 0, Paint = 0, Destroy = 0;
				};

				const auto Count = +[](HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR, DWORD_PTR Data) -> LRESULT
				{
					auto& Paints = *reinterpret_cast<TPaints*>(Data);
					Paints.Erase += M == WM_ERASEBKGND;
					Paints.Paint += M == WM_PAINT;
					Paints.Destroy += M == WM_DESTROY;
					return DefSubclassProc(W, M, A, B);
				};
				const auto Plain = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"40", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_READONLY, 220, 260,
					200, 24, Form->GetHandle(), nullptr, GetModuleHandleW(nullptr), nullptr);
				WindowCaptureRequire(Plain, "Create the plain edit");
				SendMessageW(Plain, WM_SETFONT, SendMessageW(ReadOnly.GetHandle(), WM_GETFONT, 0, 0), TRUE);
				TPaints PlainPaints, EditPaints, ParentPaints;
				const auto EditWindow = ReadOnly.GetHandle();
				WindowCaptureRequire(SetWindowSubclass(Plain, Count, 1, reinterpret_cast<DWORD_PTR>(&PlainPaints)) &&
						SetWindowSubclass(EditWindow, Count, 1, reinterpret_cast<DWORD_PTR>(&EditPaints)) &&
						SetWindowSubclass(Form->GetHandle(), Count, 1, reinterpret_cast<DWORD_PTR>(&ParentPaints)),
					"Count edit paints");
				auto Flush = [&]
				{
					CompleteAppearance(App);
					RedrawWindow(Form->GetHandle(), nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
				};
				Flush();
				PlainPaints = EditPaints = ParentPaints = {};
				SetWindowTextW(Plain, L"41");
				ReadOnly.Caption = L"41";
				Flush();
				WindowCaptureRequire(
					EditPaints.Paint == PlainPaints.Paint && EditPaints.Erase == PlainPaints.Erase && !ParentPaints.Paint && !ParentPaints.Erase,
					"A text change repaints like a plain edit");
				PlainPaints = EditPaints = ParentPaints = {};
				SendMessageW(Plain, EM_SETREADONLY, FALSE, 0);
				ReadOnly.ReadOnly = false;
				Flush();
				WindowCaptureRequire(ReadOnly.GetHandle() == EditWindow && !EditPaints.Destroy, "A read-only change keeps the edit window");
				WindowCaptureRequire(!(GetWindowLongPtrW(EditWindow, GWL_STYLE) & ES_READONLY), "The edit is writable");
				WindowCaptureRequire(
					EditPaints.Paint == PlainPaints.Paint && EditPaints.Erase == PlainPaints.Erase && !ParentPaints.Paint && !ParentPaints.Erase,
					"A read-only change repaints like a plain edit");
				RemoveWindowSubclass(Form->GetHandle(), Count, 1);
				RemoveWindowSubclass(EditWindow, Count, 1);
				DestroyWindow(Plain);
				ReadOnly.ReadOnly = true;
				CompleteAppearance(App);

				// Range position changes repaint only their own control, so a neighbouring edit and the parent stay untouched.
				{
					auto& Row = Add.operator()<TPanel>(*Form, "Row", 10, 250, 440, 60);
					auto& Track = Add.operator()<TTrackBar>(Row, "RowTrack", 4, 4, 120, 32);
					auto& Amount = Add.operator()<TTextEdit>(Row, "RowAmount", 130, 4, 44, 26);
					Amount.ReadOnly = true;
					auto& Steps = Add.operator()<TUpDown>(Row, "RowSteps", 176, 4, 22, 26);
					auto& Progress = Add.operator()<TProgressBar>(Row, "RowProgress", 204, 4, 100, 20);
					auto& Fine = Add.operator()<TScrollBar>(Row, "RowFine", 4, 40, 200, 17);
					Track.Max = 100;
					Steps.Max = 100;
					CompleteAppearance(App);
					Flush();
					TPaints AmountPaints, RowPaints, FormPaints;
					SetWindowSubclass(Amount.GetHandle(), Count, 1, reinterpret_cast<DWORD_PTR>(&AmountPaints));
					SetWindowSubclass(Row.GetHandle(), Count, 1, reinterpret_cast<DWORD_PTR>(&RowPaints));
					SetWindowSubclass(Form->GetHandle(), Count, 1, reinterpret_cast<DWORD_PTR>(&FormPaints));
					auto Step = [&](const char* What, int AmountPaint, auto&& Change)
					{
						AmountPaints = RowPaints = FormPaints = {};
						Change();
						Flush();
						WindowCaptureRequire(
							AmountPaints.Paint == AmountPaint && !AmountPaints.Erase && !RowPaints.Paint && !FormPaints.Paint && !FormPaints.Erase,
							What);
					};
					Step("A track bar position repaints only the track bar", 0,
						[&]
						{
							Track.Position = 50;
						});
					Step("A scroll bar position repaints only the scroll bar", 0,
						[&]
						{
							Fine.Position = 50;
						});
					Step("An up-down position repaints only the up-down", 0,
						[&]
						{
							Steps.Position = 50;
						});
					Step("A progress position repaints only the progress bar", 0,
						[&]
						{
							Progress.Position = 50;
						});
					Step("An edit text change repaints the edit once", 1,
						[&]
						{
							Amount.Caption = L"50";
						});
					RemoveWindowSubclass(Form->GetHandle(), Count, 1);
					RemoveWindowSubclass(Row.GetHandle(), Count, 1);
					RemoveWindowSubclass(Amount.GetHandle(), Count, 1);
				}

				// The focused current cell keeps the window color inside a focus frame, other selected cells use the highlight,
				// and a press on the current cell opens a frameless editor inside the grid lines.
				{
					auto& Values = Add.operator()<TValueListEditor>(*Form, "Values", 10, 320, 300, 120);
					Values.Strings = TStringList(std::array<std::wstring_view, 3>{ L"Name=Alpha", L"Size=12", L"Kind=Box" });
					CompleteAppearance(App);
					const auto Grid = Values.GetHandle();
					SetActiveWindow(Form->GetHandle());
					SetFocus(Grid);
					Flush();
					WindowCaptureRequire(GetFocus() == Grid && Values.GetCol() == 1 && Values.GetRow() == 1, "Focus the value list");
					const auto Bounds = Values.CellRect({ 1, 1 });
					const RECT Content{ Bounds.left, Bounds.top, Bounds.right - 1, Bounds.bottom - 1 };
					const auto Shadow = SystemColor(COLOR_3DSHADOW), Window = SystemColor(COLOR_WINDOW);
					{
						const TWindowImage Focused(Form->GetHandle());
						auto At = [&](int X, int Y)
						{
							POINT Position{ X, Y };
							ClientToScreen(Grid, &Position);
							return Focused.PixelAtScreen(Position);
						};
						const int MiddleY = (Content.top + Content.bottom) / 2;
						WindowCaptureRequire(At(Content.right - 4, MiddleY) == Window, "The focused cell keeps the window color");
						WindowCaptureRequire(At(Content.right - 2, MiddleY) != Window || At(Content.right - 2, MiddleY + 1) != Window,
							"The focus frame lies one pixel inside the cell");
						WindowCaptureRequire(At(Content.right - 1, MiddleY) == Window && At(Content.right - 1, MiddleY + 1) == Window,
							"The focus frame keeps off the cell edge");
						WindowCaptureRequire(At(Bounds.right - 1, MiddleY) == Shadow && At(Bounds.right - 1, MiddleY + 1) == Shadow &&
								At((Content.left + Content.right) / 2, Bounds.bottom - 1) == Shadow &&
								At((Content.left + Content.right) / 2 + 1, Bounds.bottom - 1) == Shadow,
							"The focus frame leaves the grid lines intact");
						const auto Last = Values.CellRect({ 1, 3 });
						WindowCaptureRequire(
							At((Last.left + Last.right) / 2, Last.bottom + 3) == Window, "The area below the last row uses the window color");
					}
					SetFocus(ReadOnly.GetHandle());
					Flush();
					{
						const TWindowImage Unfocused(Form->GetHandle());
						POINT Position{ Content.right - 4, (Content.top + Content.bottom) / 2 };
						ClientToScreen(Grid, &Position);
						WindowCaptureRequire(
							Unfocused.PixelAtScreen(Position) == SystemColor(COLOR_HIGHLIGHT), "An unfocused selection uses the highlight");
					}
					SetFocus(Grid);
					const auto Press = MAKELPARAM((Content.left + Content.right) / 2, (Content.top + Content.bottom) / 2);
					SendMessageW(Grid, WM_LBUTTONDOWN, MK_LBUTTON, Press);
					SendMessageW(Grid, WM_LBUTTONUP, 0, Press);
					Flush();
					const auto Editor = Values.GetEditorHandle();
					WindowCaptureRequire(
						Editor && !(GetWindowLongPtrW(Editor, GWL_STYLE) & WS_BORDER) && !(GetWindowLongPtrW(Editor, GWL_EXSTYLE) & WS_EX_CLIENTEDGE),
						"A press on the current cell opens a frameless editor");
					RECT Placed{};
					GetWindowRect(Editor, &Placed);
					MapWindowPoints(nullptr, Grid, reinterpret_cast<POINT*>(&Placed), 2);
					WindowCaptureRequire(EqualRect(&Placed, &Content), "The editor covers the cell inside its grid lines");
					Values.EndEdit(false);
				}

				// Client edges paint the themed edit border.
				auto Border = [&](const TWinControl& Control)
				{
					const auto Window = Control.GetHandle();
					RECT Bounds{};
					GetWindowRect(Window, &Bounds);
					const int Width = Bounds.right - Bounds.left, Height = Bounds.bottom - Bounds.top;
					const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
					const int Part = EP_EDITBORDER_NOSCROLL + ((Style & WS_HSCROLL) ? 1 : 0) + ((Style & WS_VSCROLL) ? 2 : 0);
					TImageBitmap Reference(Width, Height);
					const RECT Frame{ 0, 0, Width, Height };
					const auto Theme = OpenThemeDataForDpi(nullptr, L"EDIT", GetDpiForWindow(Window));
					WindowCaptureRequire(Theme && SUCCEEDED(DrawThemeBackground(Theme, Reference.Dc, Part, EPSN_NORMAL, &Frame, nullptr)),
						"Draw the reference edit border");
					CloseThemeData(Theme);
					const POINT Top{ Bounds.left + Width / 2, Bounds.top }, Left{ Bounds.left, Bounds.top + Height / 2 };
					return Image.PixelAtScreen(Top) == Reference.Pixel(Width / 2, 0) && Image.PixelAtScreen(Left) == Reference.Pixel(0, Height / 2);
				};
				WindowCaptureRequire(GetWindowLongPtrW(Box.GetHandle(), GWL_EXSTYLE) & WS_EX_CLIENTEDGE, "Scroll box has a client edge");
				WindowCaptureRequire(Border(Box), "Scroll box shows the themed edit border");
				WindowCaptureRequire(Border(Rich), "Rich edit shows the themed edit border");
				return 0;
			});
	}
}
