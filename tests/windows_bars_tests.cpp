#include <dcl/form_components.hpp>
#include "accessibility_native_menu_client.hpp"
#include "scoped_keyboard_state.hpp"
#include "../src/core/accessibility_access.hpp"
#include "image_error_expectation.hpp"
#include "image_asset_fixtures.hpp"
#include "command_glyph_oracle.hpp"
#include <typeinfo>
#include "native_fixture.hpp"
#include "private_desktop.hpp"
#include "native_geometry_units.hpp"
#include "accessibility_splitter_tests.hpp"
#include "accessibility_toolbar_tests.hpp"
#include "modal_completion.hpp"
#include "status_bar_panels_input.hpp"
#include <dcl/windows_property_grid.hpp>
#include "test_support.hpp"
#include "layout_custom_probe.hpp"
#include "window_image_diagnostics.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include "../src/platform/windows/status_geometry.hpp"
#include "../src/platform/windows/layout_access.hpp"
#include "../src/platform/windows/native_font.hpp"
#include <dcl/windows_bars.hpp>
#include <dcl/windows_band_controls.hpp>
#include <dcl/windows_layout.hpp>
#include <dcl/windows_pages.hpp>
#include "../src/platform/windows/pages_access.hpp"
#include <dcl/forms.hpp>
#include "SplitterOracle.hpp"
#include "splitter_public_proof.hpp"
#include <dcl/designer_fragments.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_list_view.hpp>
#include "../src/platform/windows/image_test_access.hpp"
#include "../src/platform/windows/startup_test_access.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "../src/platform/windows/owned_forms_access.hpp"
#include "png_image_fixtures.hpp"
#include "toolbar_action_png_fixture.hpp"
#include "png_compressed_fixtures.hpp"
#include "../src/platform/windows/command_glyphs.hpp"
#include <cstring>
#include <thread>
#include "../src/platform/windows/layout_test_access.hpp"
#include "../src/platform/windows/widget_test_access.hpp"
#include "window_capture.hpp"
#include <array>
#include <functional>
#include <tuple>
#include <vssym32.h>
#include <windowsx.h>

namespace DclTests::Bars
{
	namespace
	{
		using namespace Dcl;
		using Access = Detail::TBarTestAccess;

		class TActions final : public TActionList
		{
		public:
			TActions(TConstructionKey Key, unsigned& Attempts)
				: TActionList(Key)
				, Attempts_(Attempts)
			{
			}

			std::function<void()> Before;

		protected:
			bool BeforeExecute(TActionId) override
			{
				++Attempts_;
				if (Before)
					Before();
				return true;
			}

		private:
			unsigned& Attempts_;
		};

		struct TFixture
		{
			struct TTag
			{
			};

			TNativeFixtureLease<TTag> Lease;
			TUiContext& Ui = Lease.Ui();
			TApplication& App = Lease.App();
			TComponentPtr<TForm>& Form = Lease.Host();
			unsigned Attempts = 0, Calls = 0;
			TActions& Actions = Form->Create<TActions>(Attempts);
			TAction& Action = Actions.Add();
			TToolBar& Toolbar = Form->Create<TToolBar>();

			explicit TFixture(std::string_view ExpectedCallbackFailure = {})
				: Lease(ExpectedCallbackFailure)
			{
				Form->SetActionList(TComponentRef<TActionList>(Actions));
				Action.Caption = L"&Test";
				Action.Hint = L"Execute test";
				Action.SetShortcut(TShortcut{ 'T', true });
				Action.GetOnExecute().BindRuntime(*Form,
					[this](TComponent&)
					{
						++Calls;
					});
				Toolbar.SetAlign(TAlign::None);
				Toolbar.Parent = Form.get();
				Toolbar.ControlId = 0x401;
				Toolbar.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 600, 30 });
				Toolbar.SetShowCaptions(true);
			}

			TToolBarButton& Item(TToolBarButtonStyle Kind = TToolBarButtonStyle::Push)
			{
				auto& Result = Toolbar.AddItem(Kind);
				if (Kind != TToolBarButtonStyle::Separator)
					Result.SetAction(TComponentRef<TAction>(Action));
				return Result;
			}

			void Realize(bool Visible = false)
			{
				if (Visible)
				{
					Form->Caption = L"DCL toolbar visual test";
					ShowHost(*Form);
				}
				else
				{
					Form->Visible = false;
					Form->Realize();
				}
				Actions.Update();
			}

			void Click(std::size_t Index, bool Arrow = false)
			{
				const TComponentRef<TToolBar> Target(Toolbar);
				const auto Window = Toolbar.GetHandle();
				const auto R = Dcl::Detail::PixelBoundsToRect(Toolbar.GetItemRect(Index).value());
				const int X = Arrow ? R.right - 2 : (R.left + R.right) / 2, Y = (R.top + R.bottom) / 2;
				NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(X, Y));
				if (auto* Current = Target.Get(); Current && Current->GetHandle() == Window)
					NativeSendMessage(Window, WM_LBUTTONUP, 0, MAKELPARAM(X, Y));
			}

			TBBUTTON Button(std::size_t Index)
			{
				TBBUTTON Result{};
				CHECK(NativeSendMessage(Toolbar.GetHandle(), TB_GETBUTTON, Index, reinterpret_cast<LPARAM>(&Result)));
				return Result;
			}
		};

		void LiveVerticalToolbar()
		{
			{
				TFixture Many;
				for (int I = 0; I < 257; ++I)
					Many.Toolbar.AddItem(TToolBarButtonStyle::Push);
				Many.Realize();
				CHECK(NativeSendMessage(Many.Toolbar.GetHandle(), TB_BUTTONCOUNT, 0, 0) == 257);
			}
			TFixture F;
			auto& Bar = F.Toolbar;
			Bar.SetShowCaptions(false);
			Bar.SetGeometry(TChildGeometry{ { 0, 0 }, 32, 200 });
			Bar.SetAlign(TAlign::Left);
			F.Realize(true);
			const auto W = Bar.GetHandle();
			const auto CheckColumn = [&]
			{
				CHECK(W == Bar.GetHandle() && (GetWindowLongW(W, GWL_STYLE) & CCS_VERT));
				int Bottom = 0;
				for (size_t I = 0; I < Bar.GetItemCount(); ++I)
				{
					const auto Button = F.Button(I);
					if (Button.fsState & TBSTATE_HIDDEN)
						continue;
					const auto R = Bar.GetItemRect(I).value();
					CHECK(R.Left == 0 && R.Top >= Bottom);
					Bottom = R.Top + R.Height;
				}
			};
			using G = Detail::TCommandGlyph;
			Bar.SetImages(TComponentRef<TImageList>(
				Detail::CreateCommandImages(*F.Form, "LineImages", std::array{ G::Indent, G::Outdent, G::MoveUp, G::MoveDown })));
			for (int I = 0; I < 4; ++I)
			{
				auto& Button = Bar.AddItem(TToolBarButtonStyle::Push);
				Button.SetLocalCaption(L"Indent line");
				Button.SetLocalImageIndex(I);
				Button.SetLocalHint(L"Indent line");
				CheckColumn();
			}
			const auto Id = F.Button(1).idCommand;
			CHECK(NativeSendMessage(W, TB_HIDEBUTTON, Id, TRUE));
			CheckColumn();
			CHECK(NativeSendMessage(W, TB_HIDEBUTTON, Id, FALSE));
			CheckColumn();
			Bar.Erase(Bar.GetItem(1));
			CheckColumn();
			Bar.Visible = false;
			Bar.AddItem(TToolBarButtonStyle::Push);
			Bar.Visible = true;
			CheckColumn();
		}

		void ToolbarAlignment()
		{
			TFixture F;
			auto& Bar = F.Toolbar;
			const TChildGeometry Requested{ { 4, 6 }, 104, 32 };
			Bar.SetGeometry(Requested);
			Bar.SetAlign(TAlign::Left);
			F.Item();
			F.Item(TToolBarButtonStyle::Separator);
			F.Item();
			F.Item();
			F.Realize(true);
			RECT Client{};
			CHECK(GetClientRect(F.Form->GetHandle(), &Client));
			unsigned Expected = 0;
			for (auto Align : { TAlign::Left, TAlign::Right, TAlign::Client, TAlign::Bottom, TAlign::Left, TAlign::None })
			{
				Bar.SetAlign(Align);
				const auto Style = GetWindowLongW(Bar.GetHandle(), GWL_STYLE);
				const bool Vertical = Align == TAlign::Left || Align == TAlign::Right;
				CHECK(bool(Style & CCS_VERT) == Vertical && bool(Style & TBSTYLE_WRAPABLE) == (Align == TAlign::Client));
				const auto Bounds = Bar.GetNativeBounds().value();
				const auto First = Bar.GetItemRect(0).value(), Separator = Bar.GetItemRect(1).value(), Last = Bar.GetItemRect(3).value();
				if (Vertical)
				{
					CHECK(Bounds.Height == Client.bottom && Bounds.Width == NativeLength(Bar, 104));
					CHECK(Bounds.Left == (Align == TAlign::Left ? 0 : Client.right - Bounds.Width));
					CHECK(First.Left == Last.Left && First.Top + First.Height <= Separator.Top && Separator.Top + Separator.Height <= Last.Top);
					CHECK(Separator.Width > Separator.Height && (F.Button(0).fsState & TBSTATE_WRAP));
				}
				else
				{
					CHECK(First.Top == Last.Top && First.Left + First.Width <= Separator.Left && Separator.Left + Separator.Width <= Last.Left);
					if (Align == TAlign::Client)
						CHECK(Bounds.Width == Client.right && Bounds.Height == Client.bottom);
				}
				CHECK(Bar.GetGeometry() == TControlGeometry(Requested));
				F.Click(0);
				++Expected;
				CHECK(F.Calls == Expected);
				CHECK(Bar.GetItemRect(3).value() == Last);
			}
			Bar.SetAlign(TAlign::Client);
			F.Form->SetGeometry(TFormGeometry{ { 40, 40 }, { 180, 240 } });
			for (int I = 0; I < 10; ++I)
				F.Item();
			F.Actions.Update();
			const auto Wrapped = Bar.GetItemRect(Bar.GetItemCount() - 1).value();
			CHECK(Wrapped.Top > 0 && Wrapped.Left + Wrapped.Width <= Bar.GetNativeBounds()->Width);
			F.Click(0);
			CHECK(Bar.GetItemRect(Bar.GetItemCount() - 1).value() == Wrapped);
			F.Form->SetGeometry(TFormGeometry{ { 40, 40 }, { 720, 240 } });
			CHECK(Bar.GetItemRect(Bar.GetItemCount() - 1)->Top == Bar.GetItemRect(0)->Top);
		}

		void Images()
		{
			const auto Before = Access::Counts();
			{
				TUiContext Ui;
				for (auto Depth : { TImageColorDepth::Color16, TImageColorDepth::Color24, TImageColorDepth::Color32 })
				{
					auto Images = MakeComponent<TImageList>(TConstructionContext(Ui), (TPixelSize{ 16, 16 }), Depth);
					const auto NativeView = Images->AcquireNativeView(TDpi(96));
					const auto Native = NativeView.GetHandle();
					CHECK(Native && Images->GetCount() == 0);
					CHECK(Images->GetSourceSize() == (TPixelSize{ 16, 16 }) && Images->GetColorDepth() == Depth);
					CHECK(Images->AddBitmapResource(GetModuleHandleW(nullptr), L"BAR_TEST_BITMAP", TBitmapAlphaMode::Opaque) == 0);
					CHECK(Images->AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON") == 1);
					const auto Icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), L"BAR_TEST_ICON", IMAGE_ICON, 16, 16, 0));
					CHECK(Icon && Images->AddIcon(Icon) == 2);
					CHECK(DestroyIcon(Icon));
					CHECK(Images->AcquireNativeView(TDpi(96)).GetHandle() && Images->GetCount() == 3);
					const auto Populated = Images->AcquireNativeView(TDpi(96));
					IMAGEINFO Info{};
					CHECK(ImageList_GetImageInfo(Populated.GetHandle(), 0, &Info));
					BITMAP Bitmap{};
					CHECK(GetObjectW(Info.hbmImage, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap));
					CHECK(Bitmap.bmBitsPixel ==
						static_cast<unsigned>(Depth == TImageColorDepth::Color16 ? 16
								: Depth == TImageColorDepth::Color24             ? 24
																				 : 32));
					Access::Fail(Detail::TBarFault::ImageAdd);
					CHECK(NativeImageRefused(
						[&]
						{
							Images->AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON");
						}));
					CHECK(Images->GetCount() == 3 && Images->GetImages().GetCount() == 3);
					HBITMAP Wrong = CreateBitmap(8, 8, 1, 1, nullptr);
					CHECK(Wrong);
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							Images->AddBitmap(Wrong, TBitmapAlphaMode::Opaque);
						}));
					CHECK(DeleteObject(Wrong) && Images->GetCount() == 3);
					BITMAPINFO Format{};
					Format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
					Format.bmiHeader.biWidth = 16;
					Format.bmiHeader.biHeight = -16;
					Format.bmiHeader.biPlanes = 1;
					Format.bmiHeader.biBitCount = 32;
					void* Pixels = nullptr;
					const auto Source = CreateDIBSection(nullptr, &Format, DIB_RGB_COLORS, &Pixels, nullptr, 0);
					CHECK(Source && Pixels);
					std::fill_n(static_cast<DWORD*>(Pixels), 256, 0xffff0000);
					const auto BitmapIndex = Images->AddBitmap(Source, TBitmapAlphaMode::Straight);
					const std::array<BYTE, 32> MaskBits{};
					const auto Mask = CreateBitmap(16, 16, 1, 1, MaskBits.data());
					CHECK(Mask);
					ICONINFO IconInfo{ TRUE, 0, 0, Mask, Source };
					const auto CopiedIcon = CreateIconIndirect(&IconInfo);
					CHECK(CopiedIcon);
					const auto IconIndex = Images->AddIcon(CopiedIcon);
					CHECK(DestroyIcon(CopiedIcon));
					std::fill_n(static_cast<DWORD*>(Pixels), 256, 0xff00ff00);
					CHECK(DeleteObject(Source) && DeleteObject(Mask));
					const auto Output = CreateDIBSection(nullptr, &Format, DIB_RGB_COLORS, &Pixels, nullptr, 0);
					const auto Dc = CreateCompatibleDC(nullptr);
					CHECK(Output && Dc);
					const auto Previous = SelectObject(Dc, Output);
					for (const auto Index : { BitmapIndex, IconIndex })
					{
						CHECK(ImageList_Draw(Images->AcquireNativeView(TDpi(96)).GetHandle(), static_cast<int>(Index), Dc, 0, 0, ILD_NORMAL));
						CHECK(GetPixel(Dc, 8, 8) == RGB(255, 0, 0));
					}
					SelectObject(Dc, Previous);
					CHECK(DeleteObject(Output) && DeleteDC(Dc));
				}
				CHECK(Throws<TImageError>(
					[&]
					{
						MakeComponent<TImageList>(TConstructionContext(Ui), TPixelSize{ 0, 16 });
					}));
				auto Design = MakeComponent<TImageList>(TConstructionContext(Ui, TConstructionMode::Design()));
				CHECK(Design->GetMode() == TCreationMode::Design && Design->GetCount() == 0);
				CHECK(Design->StaticClass().FindProperty("Images") != nullptr);
				CHECK(Design->AcquireNativeView(TDpi(96)).GetHandle() != nullptr);
				Access::Fail(Detail::TBarFault::ImageCreate);
				CHECK(NativeImageRefused(
					[&]
					{
						MakeComponent<TImageList>(TConstructionContext(Ui))->AcquireNativeView(TDpi(96));
					}));
			}
			const auto After = Access::Counts();
			const auto Created = After.ImagesCreated - Before.ImagesCreated, Destroyed = After.ImagesDestroyed - Before.ImagesDestroyed;
			// Cache entries are weak; every requested native generation must retire.
			if (Created != Destroyed)
				std::fprintf(stderr, "IMAGE_RESOURCE_COUNT created=%llu destroyed=%llu\n", static_cast<unsigned long long>(Created),
					static_cast<unsigned long long>(Destroyed));
			CHECK(Created > 0 && Created == Destroyed);
		}

		void Status()
		{
			TFixture F;
			auto& StatusBar = F.Form->Create<TStatusBar>();
			StatusBar.SetAlign(TAlign::None);
			StatusBar.Parent = F.Form.get();
			StatusBar.ControlId = 0x402;
			const std::array Panels{ TStatusBarPanel{ L"Document", 120 }, TStatusBarPanel{ L"Selection", 90 }, TStatusBarPanel{ L"Ready", -1 } };
			StatusBar.SetPanels(std::array{ TStatusBarPanel{ std::wstring(32768, L'z'), -1 } });
			CHECK(StatusBar.GetPanels().GetPanel(0).Text.size() == 32768);
			StatusBar.SetPanels(Panels);
			StatusBar.SetGeometry(Dcl::TChildGeometry{ { 0, 100 }, 600, 24 });
			F.Realize();
			for (int Width : { 600, 180, 600 })
			{
				StatusBar.SetGeometry(Dcl::TChildGeometry{ { 0, 100 }, Width, 24 });
				StatusBar.AutoSize();
				std::array<int, 3> Edges{};
				CHECK(NativeSendMessage(StatusBar.GetHandle(), SB_GETPARTS, 3, reinterpret_cast<LPARAM>(Edges.data())) == 3);
				CHECK(Edges[0] == std::min(Width, 120) && Edges[1] == std::min(Width, 210) && Edges[2] == -1);
				for (std::size_t I = 0; I < Panels.size(); ++I)
				{
					std::array<wchar_t, 64> Text{};
					NativeSendMessage(StatusBar.GetHandle(), SB_GETTEXTW, I, reinterpret_cast<LPARAM>(Text.data()));
					CHECK(Text.data() == Panels[I].Text);
					CHECK(StatusBar.GetPanel(I).Width == Panels[I].Width);
					const auto R = Dcl::Detail::PixelBoundsToRect(StatusBar.GetPanelRect(I).value());
					CHECK(R.right >= R.left && R.bottom >= R.top);
				}
			}
			StatusBar.SetPanelText(2, L"Error details retained");
			StatusBar.SetPanelWidth(0, 150);
			CHECK(StatusBar.GetPanel(2).Text == L"Error details retained" && StatusBar.GetPanel(0).Width == 150);
			const auto Native = StatusBar.GetHandle();
			StatusBar.SetPanels(std::array{ StatusBar.GetPanel(0), StatusBar.GetPanel(1), StatusBar.GetPanel(2) });
			CHECK(StatusBar.GetHandle() == Native);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					StatusBar.SetPanels(std::span<const TStatusBarPanel>{});
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					StatusBar.SetPanels(std::array{ TStatusBarPanel{ L"a", -1 }, TStatusBarPanel{ L"b", 1 } });
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					StatusBar.SetPanels(std::array{ TStatusBarPanel{ L"a", INT_MAX }, TStatusBarPanel{ L"b", 1 } });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					StatusBar.SetPanelText(0, L"line\nline");
				}));
			for (const auto Kind :
				{ TStatusBarPanelKind::Information, TStatusBarPanelKind::Warning, TStatusBarPanelKind::Error, TStatusBarPanelKind::Normal })
			{
				StatusBar.SetPanel(2, TStatusBarPanel{ L"Native severity", -1, Kind });
				const auto Icon = NativeSendMessage(StatusBar.GetHandle(), SB_GETICON, 2, 0);
				CHECK((Icon != 0) == (Kind != TStatusBarPanelKind::Normal));
				if (Icon)
				{
					ICONINFO Info{};
					CHECK(GetIconInfo(reinterpret_cast<HICON>(Icon), &Info));

					struct TBitmaps
					{
						ICONINFO& Info;

						~TBitmaps()
						{
							if (Info.hbmColor)
								DeleteObject(Info.hbmColor);
							if (Info.hbmMask)
								DeleteObject(Info.hbmMask);
						}
					} Bitmaps{ Info };

					BITMAP Pixels{};
					CHECK(Info.hbmColor && GetObjectW(Info.hbmColor, sizeof(Pixels), &Pixels) == sizeof(Pixels));
					const auto Dpi = GetDpiForWindow(StatusBar.GetHandle());
					CHECK(Pixels.bmWidth == GetSystemMetricsForDpi(SM_CXSMICON, Dpi) && Pixels.bmHeight == GetSystemMetricsForDpi(SM_CYSMICON, Dpi));
				}
				CHECK(StatusBar.GetPanel(2).Kind == Kind);
				std::array<wchar_t, 64> Text{};
				NativeSendMessage(StatusBar.GetHandle(), SB_GETTEXTW, 2, reinterpret_cast<LPARAM>(Text.data()));
				CHECK(std::wstring_view(Text.data()) == L"Native severity");
				StatusBar.RecreateHandle();
				CHECK((NativeSendMessage(StatusBar.GetHandle(), SB_GETICON, 2, 0) != 0) == (Kind != TStatusBarPanelKind::Normal));
			}
			StatusBar.RecreateHandle();
			CHECK(GetDlgItem(F.Form->GetHandle(), 0x402) == StatusBar.GetHandle());
		}

		void CaptionFontPublication()
		{
			TFixture F;
			F.Toolbar.SetAlign(TAlign::Top);
			using G = Detail::TCommandGlyph;
			auto& Images =
				Detail::CreateCommandImages(*F.Form, "CaptionFontImages", std::array{ G::Import, G::Replace, G::Delete, G::MoveUp, G::MoveDown });
			F.Toolbar.SetImages(TComponentRef<TImageList>(Images));
			constexpr std::array<std::wstring_view, 5> Captions{ L"Add from File", L"Replace", L"Remove", L"Move Up", L"Move Down" };
			for (unsigned I = 0; I < Captions.size(); ++I)
			{
				if (I == 2 || I == 3)
					F.Toolbar.AddItem(TToolBarButtonStyle::Separator);
				auto& Action = F.Actions.Add();
				Action.Caption = Captions[I];
				Action.ImageIndex = static_cast<int>(I);
				Action.GetOnExecute().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++F.Calls;
					});
				F.Toolbar.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Action));
			}
			F.Realize();
			const auto Window = F.Toolbar.GetHandle();
			const auto Canonical = F.Toolbar.GetGeometry();
			const auto AuthoredFont = F.Toolbar.GetFont();
			const auto BeforeBounds = F.Toolbar.GetNativeBounds().value();
			const auto BeforeButtons = NativeSendMessage(Window, TB_GETBUTTONSIZE, 0, 0);
			const auto BeforeFont = reinterpret_cast<HFONT>(NativeSendMessage(Window, WM_GETFONT, 0, 0));
			LOGFONTW Font{};
			CHECK(GetObjectW(BeforeFont, sizeof(Font), &Font) == sizeof(Font));
			Font.lfHeight = -26;
			const auto Large = CreateFontIndirectW(&Font);
			CHECK(Large);

			struct TRestore
			{
				HWND Window;
				HFONT Original, Large;

				~TRestore()
				{
					if (IsWindow(Window))
						NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Original), FALSE);
					CHECK(DeleteObject(Large));
				}
			};

			bool RawGrew = false;
			{
				TRestore Restore{ Window, BeforeFont, Large };
				NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Large), FALSE);
				F.Toolbar.AutoSize();
				const auto Buttons = NativeSendMessage(Window, TB_GETBUTTONSIZE, 0, 0);
				const auto Bounds = F.Toolbar.GetNativeBounds().value();
				RawGrew = HIWORD(Buttons) > HIWORD(BeforeButtons) && Bounds.Height > BeforeBounds.Height;
				std::printf("TOOLBAR_CAPTION_FONT_RAW before_buttons=%u,%u after_buttons=%u,%u before_height=%d after_height=%d grew=%d\n",
					LOWORD(BeforeButtons), HIWORD(BeforeButtons), LOWORD(Buttons), HIWORD(Buttons), BeforeBounds.Height, Bounds.Height, RawGrew);
				CHECK(F.Toolbar.GetHandle() == Window && F.Toolbar.GetGeometry() == Canonical && F.Toolbar.GetFont() == AuthoredFont);
			}
			CHECK(RawGrew);
			if (!RawGrew)
				throw TScenarioFailure{};
			F.Toolbar.SetFont(TExplicitFont{ L"Segoe UI", 1248, 400 });
			const auto ManagedButtons = NativeSendMessage(Window, TB_GETBUTTONSIZE, 0, 0);
			CHECK(HIWORD(ManagedButtons) > HIWORD(BeforeButtons) && F.Toolbar.GetNativeBounds()->Height > BeforeBounds.Height);
			F.Toolbar.SetFont(AuthoredFont);
			CHECK(F.Toolbar.GetHandle() == Window && F.Toolbar.GetGeometry() == Canonical &&
				NativeSendMessage(Window, TB_GETBUTTONSIZE, 0, 0) == BeforeButtons && F.Toolbar.GetNativeBounds()->Height == BeforeBounds.Height &&
				!IsWindowVisible(F.Form->GetHandle()) && !F.App.GetLastException());
			std::puts("TOOLBAR_CAPTION_FONT_PUBLICATION raw=1 managed=1 restored=1 same_hwnd=1 canonical_preserved=1 hidden=1");
		}

		void Native()
		{
			TFixture F;
			auto& Images = F.Form->Create<TImageList>();
			Images.AddBitmapResource(GetModuleHandleW(nullptr), L"BAR_TEST_BITMAP", TBitmapAlphaMode::Opaque);
			F.Toolbar.SetImages(TComponentRef<TImageList>(Images));
			F.Action.ImageIndex = 0;
			F.Item();
			F.Item(TToolBarButtonStyle::Separator);
			F.Item(TToolBarButtonStyle::Check);
			F.Item(TToolBarButtonStyle::CheckGroup);
			auto& Drop = F.Item(TToolBarButtonStyle::DropDown);
			auto& Popup = F.Form->Create<TContextMenu>();
			Popup.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(F.Action));
			Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
			F.Realize();
			wchar_t Class[128]{};
			GetClassNameW(F.Toolbar.GetHandle(), Class, 128);
			CHECK(std::wstring_view(Class) == TOOLBARCLASSNAMEW && GetDlgItem(F.Form->GetHandle(), 0x401) == F.Toolbar.GetHandle());
			CHECK(NativeSendMessage(F.Toolbar.GetHandle(), TB_BUTTONCOUNT, 0, 0) == 5);
			const std::array<BYTE, 5> Kinds{ BTNS_BUTTON, BTNS_SEP, BTNS_CHECK, BTNS_CHECKGROUP, BTNS_DROPDOWN };
			for (std::size_t I = 0; I < Kinds.size(); ++I)
			{
				const auto B = F.Button(I);
				CHECK((B.fsStyle & (BTNS_SEP | BTNS_CHECK | BTNS_GROUP | BTNS_DROPDOWN)) == Kinds[I]);
				if (I != 1)
					CHECK(B.iBitmap == 0 && (B.fsState & TBSTATE_ENABLED));
				const auto R = Dcl::Detail::PixelBoundsToRect(F.Toolbar.GetItemRect(I).value());
				CHECK(R.right > R.left && R.bottom > R.top);
			}
			std::array<wchar_t, 64> Text{};
			NativeSendMessage(
				F.Toolbar.GetHandle(), TB_GETBUTTONTEXTW, F.Toolbar.GetItem(0).GetNativeCommandId(), reinterpret_cast<LPARAM>(Text.data()));
			CHECK(std::wstring_view(Text.data()) == L"Test");
			CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(F.Toolbar.GetHandle(), TB_GETIMAGELIST, 0, 0)) ==
				Images.AcquireNativeView(TDpi(96)).GetHandle());
			F.Action.Enabled = false;
			CHECK(!(F.Button(0).fsState & TBSTATE_ENABLED));
			F.Action.Enabled = true;
			F.Action.Checked = true;
			CHECK(F.Button(2).fsState & TBSTATE_CHECKED);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Toolbar.SetImages(TComponentRef<TImageList>(F.Form->Create<TImageList>()));
				}));
			const auto NativeId = F.Toolbar.GetItem(0).GetNativeCommandId();
			F.Toolbar.RecreateHandle();
			CHECK(F.Toolbar.GetItem(0).GetNativeCommandId() == NativeId && GetDlgCtrlID(F.Toolbar.GetHandle()) == 0x401);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Toolbar.ControlId = 0x1000;
				}));
			auto& Other = F.Form->Create<TStatusBar>();
			Other.Parent = F.Form.get();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Other.ControlId = 0x401;
				}));
		}

#include "bar_owner_reflection_tests.inc"

		struct TBandMenuCheck
		{
			unsigned Opens = 0;
			bool Submenu = false;

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
			{
				auto& Check = *reinterpret_cast<TBandMenuCheck*>(Data);
				if (Message == WM_INITMENUPOPUP && LOWORD(L) == 0)
				{
					++Check.Opens;
					auto Menu = reinterpret_cast<HMENU>(W);
					const int N = GetMenuItemCount(Menu);
					CHECK(N == 3);
					MENUITEMINFOW Info{ sizeof(Info) };
					Info.fMask = MIIM_STATE | MIIM_BITMAP;
					CHECK(GetMenuItemInfoW(Menu, 0, TRUE, &Info) && Info.hbmpItem && (Info.fState & MFS_DISABLED) && (Info.fState & MFS_CHECKED));
					CHECK(GetSubMenu(Menu, N - 1));
					wchar_t Caption[80]{};
					CHECK(GetMenuStringW(Menu, 1, Caption, 80, MF_BYPOSITION) > 0 && std::wstring_view(Caption).starts_with(L"&Test"));
					CHECK(PostMessageW(Window, WM_APP + 477, 0, 0));
				}
				if (Message == WM_APP + 477)
				{
					for (int I = 0; I < (Check.Submenu ? 3 : 2); ++I)
						CHECK(PostMessageW(Window, WM_KEYDOWN, VK_DOWN, 0));
					if (Check.Submenu)
						CHECK(PostMessageW(Window, WM_KEYDOWN, VK_RIGHT, 0));
					CHECK(PostMessageW(Window, WM_KEYDOWN, VK_RETURN, 0));
				}
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		int BandCommands()
		{
			TFixture F;
			auto& Cool = F.Form->Create<TCoolBar>();
			Cool.Parent = F.Form.get();
			Cool.ShowChevron = true;
			Cool.Align = TAlign::None;
			Cool.SetGeometry(TChildGeometry{ { 0, 40 }, 72, 40 });
			auto& Bar = Cool.Create<TToolBar>();
			Bar.SetShowCaptions(true);
			Bar.TabStop = true;
			auto& Images = F.Form->Create<TImageList>();
			Images.AddBitmapResource(GetModuleHandleW(nullptr), L"BAR_TEST_BITMAP", TBitmapAlphaMode::Opaque);
			Bar.SetImages(TComponentRef<TImageList>(Images));
			Bar.AddItem(TToolBarButtonStyle::Check).SetLocalPresentation(TToolBarButtonStyle::Check, L"Unavailable", L"", 0, false, true);
			Bar.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(F.Action));
			auto& Drop = Bar.AddItem(TToolBarButtonStyle::DropDown);
			Drop.SetLocalPresentation(TToolBarButtonStyle::DropDown, L"Options", L"", -1, true, false);
			auto& Popup = F.Form->Create<TContextMenu>();
			Popup.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(F.Action));
			Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
			unsigned Opened = 0, Closed = 0;
			Popup.GetOnOpening().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Opened;
					CHECK(Popup.GetPopupComponent().Get() == &Bar);
				});
			Popup.GetOnClose().BindRuntime(*F.Form,
				[&](TComponent&, TPopupCloseReason R)
				{
					++Closed;
					CHECK(R == TPopupCloseReason::Selection);
				});
			auto& Band = Cool.AddBand();
			Band.MinWidth = 12;
			Band.MinHeight = 32;
			Band.Control = TComponentRef<TWinControl>(Bar);
			F.Realize(true);
			const auto Window = Bar.GetHandle();
			TBandMenuCheck Check;
			CHECK(SetWindowSubclass(Window, TBandMenuCheck::Procedure, 44, reinterpret_cast<DWORD_PTR>(&Check)));
			SetFocus(Window);
			NativeSendMessage(Window, WM_KEYDOWN, VK_F4, 0);
			CHECK(Check.Opens == 1 && F.Calls == 1 && !Opened && GetFocus() == Window);
			const auto Original = F.App.GetColorMode();
			F.App.SetColorMode(TColorMode::Dark);
			F.App.ProcessMessages();
			CHECK(!F.App.GetLastException());
			Check.Submenu = true;
			auto Peer = Detail::TAccessibilityAccess::Create(Cool);
			Peer->Execute({ Band.GetIdentity(), TAccessibleOperation::Expand, {} });
			CHECK(Check.Opens == 2 && F.Calls == 2 && Opened == 1 && Closed == 1 && GetFocus() == Window);
			CHECK(RemoveWindowSubclass(Window, TBandMenuCheck::Procedure, 44));
			F.App.SetColorMode(Original);
			return 0;
		}

		void Requests()
		{
			BarOwnerReflection();
			OnPrivateDesktop(BandCommands);
			TFixture F;
			F.Item(TToolBarButtonStyle::Check);
			F.Realize(true);
			F.Click(0);
			CHECK(F.Calls == 1 && F.Attempts == 1 && !F.Action.Checked && !(F.Button(0).fsState & TBSTATE_CHECKED));
			F.Action.Enabled = false;
			F.Click(0);
			CHECK(F.Calls == 1 && F.Attempts == 1);
			NativeSendMessage(F.Form->GetHandle(), WM_COMMAND, MAKEWPARAM(F.Toolbar.GetItem(0).GetNativeCommandId(), 0),
				reinterpret_cast<LPARAM>(F.Toolbar.GetHandle()));
			CHECK(F.Calls == 1 && F.Attempts == 2);
			F.Action.Enabled = true;
			F.Action.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++F.Calls;
					F.Action.Checked = true;
				});
			F.Click(0);
			CHECK(F.Calls == 2 && F.Action.Checked && (F.Button(0).fsState & TBSTATE_CHECKED));
			const auto Old = F.Toolbar.GetItem(0).GetNativeCommandId();
			auto& Replacement = F.Actions.Add();
			Replacement.Caption = L"Replacement";
			Replacement.Hint = L"Replacement";
			Replacement.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++F.Calls;
				});
			const auto BindingMeaningBefore = Detail::TBarTestAccess::Counters(F.Toolbar).Meaning;
			const auto BeforeBinding = Detail::TCommandTestAccess::ObservePending(*F.Form);
			const auto BindingWindow = F.Toolbar.GetHandle(), BindingRoot = F.Form->GetHandle();
			const auto BindingCalls = F.Calls, BindingAttempts = F.Attempts;
			CHECK(PostMessageW(BindingRoot, WM_COMMAND, MAKEWPARAM(Old, 0), reinterpret_cast<LPARAM>(BindingWindow)));
			CHECK(PostMessageW(BindingWindow, WM_KEYDOWN, VK_SPACE, 1));
			MSG BindingSourceBefore{};
			const bool BindingSourceQueued = PeekMessageW(&BindingSourceBefore, BindingWindow, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE) != FALSE;
			CHECK(BindingSourceQueued && BindingSourceBefore.hwnd == BindingWindow && BindingSourceBefore.message == WM_KEYDOWN &&
				BindingSourceBefore.wParam == VK_SPACE && BindingSourceBefore.lParam == 1);
			F.Toolbar.GetItem(0).SetAction(TComponentRef<TAction>(Replacement));
			const auto Fresh = F.Toolbar.GetItem(0).GetNativeCommandId();
			const auto AfterBinding = Detail::TCommandTestAccess::ObservePending(*F.Form);
			MSG RetiredBindingCommand{};
			const bool BindingQueued = PeekMessageW(&RetiredBindingCommand, BindingRoot, WM_COMMAND, WM_COMMAND, PM_NOREMOVE) != FALSE;
			const auto BindingMeaningAfter = Detail::TBarTestAccess::Counters(F.Toolbar).Meaning;
			MSG BindingSourceAfter{};
			const bool BindingSourceRetired = !PeekMessageW(&BindingSourceAfter, BindingWindow, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE);
			std::printf(
				"TOOLBAR_ACTION_ID_RETIREMENT id=%u/%u epoch=%llu/%llu meaning=%llu/%llu hwnd=%p/%p raw_queued=%d source_before=%d source_retired=%d raw_hwnd=%p raw_message=%u raw_wparam=%llu raw_lparam=%lld calls=%u/%u attempts=%u/%u%c",
				Old, Fresh, BeforeBinding.Epoch, AfterBinding.Epoch, BindingMeaningBefore, BindingMeaningAfter, BindingWindow, F.Toolbar.GetHandle(),
				BindingQueued, BindingSourceQueued, BindingSourceRetired, RetiredBindingCommand.hwnd, RetiredBindingCommand.message,
				static_cast<unsigned long long>(RetiredBindingCommand.wParam), static_cast<long long>(RetiredBindingCommand.lParam), BindingCalls,
				F.Calls, BindingAttempts, F.Attempts, 10);
			CHECK(Old && Fresh == Old && AfterBinding.Epoch == BeforeBinding.Epoch && BindingMeaningAfter > BindingMeaningBefore &&
				F.Toolbar.GetHandle() == BindingWindow && F.Form->GetHandle() == BindingRoot);
			CHECK(BindingSourceRetired && BindingQueued && RetiredBindingCommand.hwnd == BindingRoot && RetiredBindingCommand.message == WM_COMMAND &&
				RetiredBindingCommand.wParam == MAKEWPARAM(Old, 0) && RetiredBindingCommand.lParam == reinterpret_cast<LPARAM>(BindingWindow));
			CHECK(F.Calls == BindingCalls && F.Attempts == BindingAttempts && F.Toolbar.GetItem(0).GetAction().Get() == &Replacement &&
				(F.Button(0).fsState & TBSTATE_ENABLED));
			MSG BindingCleanup{};
			CHECK(PeekMessageW(&BindingCleanup, BindingRoot, WM_COMMAND, WM_COMMAND, PM_REMOVE) &&
				BindingCleanup.hwnd == RetiredBindingCommand.hwnd && BindingCleanup.message == RetiredBindingCommand.message &&
				BindingCleanup.wParam == RetiredBindingCommand.wParam && BindingCleanup.lParam == RetiredBindingCommand.lParam);
			NativeSendMessage(BindingRoot, WM_COMMAND, MAKEWPARAM(Fresh, 0), reinterpret_cast<LPARAM>(BindingWindow));
			CHECK(F.Calls == BindingCalls + 1 && F.Attempts == BindingAttempts + 1 && F.Calls == 3 && F.Attempts == 4);
			if (!Failures)
				std::puts("TOOLBAR_ACTION_ID stable=1 source_input_retired=1 raw_notification_retained=1 fresh_execution=1");
			F.Actions.Erase(Replacement);
			F.Actions.Update();
			CHECK(!(F.Button(0).fsState & TBSTATE_ENABLED));
			auto& SurvivingItem = F.Item();
			bool Enabled = false;
			F.Action.GetOnUpdate().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					F.Action.Enabled = Enabled;
				});
			F.Actions.Update();
			CHECK(!(F.Button(1).fsState & TBSTATE_ENABLED));
			Enabled = true;
			F.Actions.Update();
			CHECK(F.Button(1).fsState & TBSTATE_ENABLED);
			CHECK(F.Actions.GetAcceleratorHandle() && CopyAcceleratorTableW(F.Actions.GetAcceleratorHandle(), nullptr, 0) == 1);
			F.Action.GetOnUpdate().Clear();
			F.Toolbar.Erase(SurvivingItem);
			F.Actions.Update();
			F.Toolbar.GetItem(0).SetAction(TComponentRef<TAction>(F.Action));
			const auto Native = F.Toolbar.GetHandle();
			const auto Id = F.Toolbar.GetItem(0).GetNativeCommandId();
			auto& OtherList = F.Form->Create<TActionList>();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Form->SetActionList(TComponentRef<TActionList>(OtherList));
				}));
			CHECK(F.Form->GetActionList().Get() == &F.Actions && F.Toolbar.GetHandle() == Native);
			F.Form->SetActionList({});
			CHECK(F.Toolbar.GetHandle() == Native && !(F.Button(0).fsState & TBSTATE_ENABLED));
			NativeSendMessage(F.Form->GetHandle(), WM_COMMAND, MAKEWPARAM(Id, 0), reinterpret_cast<LPARAM>(Native));
			CHECK(F.Calls == 3);
			F.Form->SetActionList(TComponentRef<TActionList>(F.Actions));
			F.Actions.Update();
			CHECK(F.Button(0).fsState & TBSTATE_ENABLED);
			F.Toolbar.Erase(F.Toolbar.GetItem(0));
			F.Item(TToolBarButtonStyle::CheckGroup);
			auto& Second = F.Actions.Add();
			Second.Caption = L"Second";
			Second.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					F.Action.Checked = false;
					Second.Checked = true;
				});
			F.Toolbar.AddItem(TToolBarButtonStyle::CheckGroup).SetAction(TComponentRef<TAction>(Second));
			F.Action.Checked = true;
			Second.Checked = false;
			F.Actions.Update();
			CHECK(F.Button(1).fsState & TBSTATE_ENABLED);
			F.Click(1);
			CHECK(!F.Action.Checked && Second.Checked);
			CHECK(!(F.Button(0).fsState & TBSTATE_CHECKED) && (F.Button(1).fsState & TBSTATE_CHECKED));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.Checked = true;
				}));
			CHECK(!F.Action.Checked && Second.Checked);
			CHECK(!(F.Button(0).fsState & TBSTATE_CHECKED) && (F.Button(1).fsState & TBSTATE_CHECKED));
			F.Action.Checked = false;
			F.Actions.Update();
		}

		std::array<HWND, 2> Borrowers{};
		unsigned DetachObservations = 0;

		void BeforeDestroy(HIMAGELIST)
		{
			for (const auto Window : Borrowers)
				CHECK(NativeSendMessage(Window, TB_GETIMAGELIST, 0, 0) == 0);
			++DetachObservations;
		}

		void Lifetime()
		{
			TFixture F;
			F.Item();
			F.Action.ImageIndex = 0;
			auto& Images = F.Form->Create<TImageList>();
			Images.AddBitmapResource(GetModuleHandleW(nullptr), L"BAR_TEST_BITMAP", TBitmapAlphaMode::Opaque);
			auto& Other = F.Form->Create<TToolBar>();
			Other.SetAlign(TAlign::None);
			Other.Parent = F.Form.get();
			Other.ControlId = 0x402;
			Other.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(F.Action));
			Other.SetGeometry(Dcl::TChildGeometry{ { 0, 40 }, 600, 30 });
			F.Toolbar.SetImages(TComponentRef<TImageList>(Images));
			Other.SetImages(TComponentRef<TImageList>(Images));
			F.Realize();
			Images.AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON");
			Borrowers = { F.Toolbar.GetHandle(), Other.GetHandle() };
			DetachObservations = 0;
			{
				const auto NativeView = Images.AcquireNativeView(*F.Toolbar.GetWindowDpi());
				const auto Native = NativeView.GetHandle();
				CHECK(Images.GetCount() == 2 &&
					NativeSendMessage(F.Toolbar.GetHandle(), TB_GETIMAGELIST, 0, 0) == reinterpret_cast<LRESULT>(Native) &&
					NativeSendMessage(Other.GetHandle(), TB_GETIMAGELIST, 0, 0) == reinterpret_cast<LRESULT>(Native));
				Access::BeforeImageDestroy(BeforeDestroy);
				F.Form->Erase(Images);
				CHECK(DetachObservations == 0 && !F.Toolbar.GetImages() && !Other.GetImages() &&
					NativeSendMessage(Borrowers[0], TB_GETIMAGELIST, 0, 0) == 0 && NativeSendMessage(Borrowers[1], TB_GETIMAGELIST, 0, 0) == 0 &&
					ImageList_GetImageCount(Native) == 2);
			}
			Access::BeforeImageDestroy(nullptr);
			CHECK(DetachObservations == 1);
			F.Actions.Update();
			CHECK(F.Toolbar.HandleAllocated() && F.Button(0).iBitmap == I_IMAGENONE);
			Other.RecreateHandle();
			CHECK(NativeSendMessage(Other.GetHandle(), TB_GETIMAGELIST, 0, 0) == 0);
			for (unsigned I = 0; I < 8; ++I)
			{
				auto& Edit = F.Form->Create<TTextEdit>();
				Edit.Parent = F.Form.get();
				Edit.SetGeometry(Dcl::TChildGeometry{ { 0, 80 }, 180, 24 });
				Edit.Caption = L"Retained caption";
				Edit.Realize();
				const auto Identity = Edit.GetIdentity();
				Edit.SetMultiline(true);
				Edit.SetVerticalScroll(true);
				Edit.SetReadOnly(true);
				Edit.SetBorder(false);
				CHECK(Edit.HandleAllocated() && Edit.GetIdentity() == Identity && Edit.GetText() == L"Retained caption");
				const auto EditWindow = Edit.GetHandle();
				const TComponentRef<TTextEdit> Weak(Edit);
				F.Form->Erase(Edit);
				CHECK(!Weak && !IsWindow(EditWindow));
			}
		}

#include "toolbar_removal_tests.inc"

		void Faults()
		{
			TFixture F("Injected native bar operation failed.");
			F.Item();
			F.Realize();
			Access::Fail(Detail::TBarFault::ToolBarPublish);
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					F.Toolbar.Rebuild();
				}));
			CHECK(!F.Toolbar.HandleAllocated());
			F.Toolbar.Rebuild();
			CHECK(F.Toolbar.HandleAllocated());
			auto& StatusBar = F.Form->Create<TStatusBar>();
			StatusBar.Parent = F.Form.get();
			StatusBar.Realize();
			Access::Fail(Detail::TBarFault::StatusPublish);
			StatusBar.SetPanelText(0, L"Committed text");
			CHECK(F.App.GetLastException());
			CHECK(StatusBar.GetPanel(0).Text == L"Committed text" && !StatusBar.HandleAllocated());
			StatusBar.Rebuild();
			CHECK(StatusBar.HandleAllocated());
			Access::Fail(Detail::TBarFault::StatusPublish);
			StatusBar.SetPanel(0, TStatusBarPanel{ L"Committed error", -1, TStatusBarPanelKind::Error });
			CHECK(F.App.GetLastException());
			CHECK(StatusBar.GetPanel(0).Text == L"Committed error" && StatusBar.GetPanel(0).Kind == TStatusBarPanelKind::Error &&
				!StatusBar.HandleAllocated());
			StatusBar.Rebuild();
			CHECK(StatusBar.HandleAllocated());
			CHECK(NativeSendMessage(StatusBar.GetHandle(), SB_GETICON, 0, 0) != 0);
		}

		struct TMenuObserver
		{
			bool Opened = false, Select = false;
			TContextMenu* Popup = nullptr;
			std::function<void(unsigned)> Accessible;
			std::function<void()> MenuAccessible;

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& Observer = *reinterpret_cast<TMenuObserver*>(Data);
				if (Message == WM_APP + 401)
				{
					Observer.Opened = true;
					GUITHREADINFO Gui{};
					Gui.cbSize = sizeof(Gui);
					CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &Gui) && (Gui.flags & GUI_INMENUMODE));
					const auto Menu = Observer.Popup->GetHandle();
					CHECK(GetMenuItemCount(Menu) == 1);
					MENUITEMINFOW Info{};
					Info.cbSize = sizeof(Info);
					Info.fMask = MIIM_STATE | MIIM_ID;
					CHECK(GetMenuItemInfoW(Menu, 0, TRUE, &Info));
					CHECK(!(Info.fState & MFS_DISABLED) && Info.wID >= 0x8000 && Info.wID <= 0xefff);
					Observer.MenuAccessible();
					Observer.Accessible(Observer.Select ? 3 : 1);
					if (Observer.Select)
						CHECK(PostMessageW(Window, WM_KEYDOWN, VK_DOWN, 0));
					if (Observer.Select)
						CHECK(PostMessageW(Window, WM_KEYDOWN, VK_RETURN, 0));
				}
				if (Message == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Procedure, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void Dropdown()
		{
			TFixture F;
			auto& Drop = F.Item(TToolBarButtonStyle::DropDown);
			auto& Popup = F.Form->Create<TContextMenu>();
			Popup.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(F.Action));
			Popup.GetItem(0).SetAccessibleName(TExplicitAccessibleText{ L"Accessible toolbar popup command" });
			Popup.GetItem(0).SetAccessibleDescription(TExplicitAccessibleText{ L"Toolbar popup description" });
			Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
			F.Realize(true);
			TNativeMenuAccessibleClient Client;
			Popup.GetOnOpening().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					CHECK(F.Form->GetNativePopupActive());
					CHECK(PostMessageW(F.Form->GetHandle(), WM_APP + 401, 0, 0));
				});
			TMenuObserver Observer;
			Observer.Popup = &Popup;
			Observer.Accessible = Windows::PrepareToolbarTrackChecks(F.Toolbar);
			Observer.MenuAccessible = [&]
			{
				const auto View = Client.Next();
				CHECK(View.Items.size() == 1);
				const auto Projection = Detail::TCommandTestAccess::MenuAnnotationView(*F.Form, Popup.GetHandle(), 1);
				CHECK(Projection.Compose == S_OK && Projection.Slots.size() == 1 && Projection.Slots.at(0).Registered);
				CHECK(Projection.Answers[0].Text == L"Accessible toolbar popup command" &&
					Projection.Answers[1].Text == L"Toolbar popup description" && Projection.Answers[4].Text == L"Ctrl+T");
				// The system popup proxy may expose the native caption without consulting the HMENU annotation server.
				if (View.Items.at(0).Name == L"Test\tCtrl+T")
					CheckNativeMenuAccessibleCommand(View, 0, L"Test\tCtrl+T", L"", L"");
				else
					CheckNativeMenuAccessibleCommand(View, 0, L"Accessible toolbar popup command", L"Toolbar popup description", L"Ctrl+T");
			};
			CHECK(SetWindowSubclass(F.Form->GetHandle(), TMenuObserver::Procedure, 401, reinterpret_cast<DWORD_PTR>(&Observer)));
			F.Click(0);
			CHECK(F.Calls == 1 && F.Attempts == 1);
			F.Click(0, true);
			std::printf("DROPDOWN cancel opened=%d calls=%u attempts=%u\n", Observer.Opened, F.Calls, F.Attempts);
			CHECK(Observer.Opened && F.Calls == 1 && F.Attempts == 2);
			CHECK(!F.Form->GetNativePopupActive());
			F.Actions.Update();
			Observer.Accessible(2);
			Observer.Opened = false;
			Observer.Select = true;
			F.Click(0, true);
			std::printf("DROPDOWN select opened=%d calls=%u attempts=%u\n", Observer.Opened, F.Calls, F.Attempts);
			CHECK(Observer.Opened && F.Calls == 2 && F.Attempts == 4);
			CHECK(!F.Form->GetNativePopupActive());
			F.Actions.Update();
			Observer.Accessible(4);
			CHECK(RemoveWindowSubclass(F.Form->GetHandle(), TMenuObserver::Procedure, 401));
			Popup.GetOnOpening().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					F.Form->Erase(F.Toolbar);
				});
			F.Click(0, true);
			CHECK(F.Calls == 2 && F.Attempts == 5 && !F.App.GetLastException());
			Observer.Accessible(5);
			CHECK(!F.Form->GetNativePopupActive());
			Client.CheckCount(2);
			std::puts("ACCESSIBILITY_MENUS_TOOLBAR_POPUP annotated=1 cancel_select=1 owner_disposal=1 existing_tracks=2");
		}

		struct TInputMeaningTrackObserver
		{
			static constexpr UINT Observe = WM_APP + 402;
			TFixture& F;
			TToolBarButton& Drop;
			TAccessiblePeer& Peer;
			unsigned Change;
			bool Seen = false;
			std::exception_ptr Error;

			TInputMeaningTrackObserver(TFixture& Value, TToolBarButton& Item, TAccessiblePeer& P, unsigned C)
				: F(Value)
				, Drop(Item)
				, Peer(P)
				, Change(C)
			{
			}

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& S = *reinterpret_cast<TInputMeaningTrackObserver*>(Data);
				if (Message == Observe)
					try
					{
						S.Seen = true;
						GUITHREADINFO Gui{};
						Gui.cbSize = sizeof(Gui);
						CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &Gui) && (Gui.flags & GUI_INMENUMODE));
						CHECK(S.F.Form->GetNativePopupActive() && S.Peer.Read(0).Expand == TAccessibleExpandState::Expanded);
						const auto Before = Access::Counters(S.F.Toolbar);
						const auto Native = S.F.Toolbar.GetHandle();
						const auto Command = S.Drop.GetNativeCommandId();
						if (S.Change == 0)
						{
							S.F.Action.SetCaption(L"&Text");
							S.F.Action.SetImageIndex(1);
						}
						else
						{
							S.F.Action.SetEnabled(false);
							S.F.Action.SetCaption(L"&Other");
						}
						const auto After = Access::Counters(S.F.Toolbar);
						CHECK(S.F.Toolbar.GetHandle() == Native && S.Drop.GetNativeCommandId() == Command && After.Generation > Before.Generation);
						if (S.Change == 0)
						{
							CHECK(After.Meaning == Before.Meaning && After.CommandMeaning == Before.CommandMeaning);
							CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &Gui) && (Gui.flags & GUI_INMENUMODE));
							CHECK(S.F.Form->GetNativePopupActive() && S.Peer.Read(0).Expand == TAccessibleExpandState::Expanded);
							CHECK(!(NativeSendMessage(Native, TB_GETSTATE, Command, 0) & TBSTATE_PRESSED));
							S.Peer.Execute(TAccessibleRequest{ 0, TAccessibleOperation::Collapse, {} });
						}
						else
							CHECK(After.Meaning > Before.Meaning && After.CommandMeaning > Before.CommandMeaning);
					}
					catch (...)
					{
						S.Error = std::current_exception();
						CHECK(PostMessageW(Window, WM_CANCELMODE, 0, 0));
					}
				if (Message == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Procedure, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void InputMeaningDropdown()
		{
			for (unsigned Change = 0; Change < 2; ++Change)
			{
				TFixture F;
				auto& Images = F.Form->Create<TImageList>();
				Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
				Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
				F.Toolbar.SetImages(TComponentRef<TImageList>(Images));
				F.Action.SetImageIndex(0);
				auto& Drop = F.Item(TToolBarButtonStyle::DropDown);
				auto& Popup = F.Form->Create<TContextMenu>();
				Popup.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(F.Action));
				Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
				F.Realize(true);
				auto Peer = Detail::TAccessibilityAccess::Create(Drop);
				CHECK(Peer);
				const auto Before = Access::Counters(F.Toolbar);
				unsigned Openings = 0;
				Popup.GetOnOpening().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++Openings;
						CHECK(PostMessageW(F.Form->GetHandle(), TInputMeaningTrackObserver::Observe, 0, 0));
					});
				TInputMeaningTrackObserver Observer(F, Drop, *Peer, Change);
				CHECK(SetWindowSubclass(F.Form->GetHandle(), TInputMeaningTrackObserver::Procedure, 402, reinterpret_cast<DWORD_PTR>(&Observer)));
				F.Click(0, true);
				if (Observer.Error)
					std::rethrow_exception(Observer.Error);
				const auto After = Access::Counters(F.Toolbar);
				CHECK(Observer.Seen && Openings == 1 && !F.Form->GetNativePopupActive() && Peer->Read(0).Expand == TAccessibleExpandState::Collapsed);
				CHECK(F.Calls == 0 && F.Attempts == 1 && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
				CHECK(After.Meaning == Before.Meaning + (Change == 0 ? 2u : 4u) &&
					After.CommandMeaning == Before.CommandMeaning + (Change == 0 ? 0u : 2u));
				CHECK(RemoveWindowSubclass(F.Form->GetHandle(), TInputMeaningTrackObserver::Procedure, 402));
				std::printf(
					"TOOLBAR_INPUT_MEANING_TRACK change=%u opened=1 display_retains=%d semantic_ends=%d collapsed=1 one_track=1 callbacks=0%c",
					Change, Change == 0, Change == 1, 10);
			}
			std::puts("TOOLBAR_INPUT_MEANING_MODAL tracks=2 caption_image_retained=1 enabled_mnemonic_retired=1 no_reentry=1 no_synthetic_press=1");
		}

		void Tooltip()
		{
			TFixture F;
			F.Action.Hint = L"Run new task|Runs a new program";
			F.Item();
			auto& Plain = F.Toolbar.AddItem(TToolBarButtonStyle::Push);
			Plain.SetLocalPresentation(TToolBarButtonStyle::Push, L"Local", L"Local hint", -1, true, false);
			F.Form->Hint = L"Form|Form help";
			F.Realize(true);
			const auto Window = F.Toolbar.GetHandle();
			const auto Tip = reinterpret_cast<HWND>(NativeSendMessage(Window, TB_GETTOOLTIPS, 0, 0));
			CHECK(Tip);
			unsigned Changes = 0;
			F.App.GetOnHint().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Changes;
				});
			const auto CheckItem = [&](unsigned Index, std::wstring_view TooltipText, std::wstring_view Status)
			{
				const auto Rect = Dcl::Detail::PixelBoundsToRect(F.Toolbar.GetItemRect(Index).value());
				const auto Point = MAKELPARAM((Rect.left + Rect.right) / 2, (Rect.top + Rect.bottom) / 2);
				NativeSendMessage(Window, WM_MOUSEMOVE, 0, Point);
				CHECK(F.App.Hint == Status);
				const auto Before = Changes;
				NativeSendMessage(Window, WM_MOUSEMOVE, 0, Point);
				CHECK(Changes == Before);
				TOOLINFOW Tool{ sizeof(Tool) };
				Tool.hwnd = Window;
				Tool.uId = F.Button(Index).idCommand;
				std::array<wchar_t, INFOTIPSIZE> Text{};
				Tool.lpszText = Text.data();
				NativeSendMessage(Tip, TTM_GETTEXTW, Text.size(), reinterpret_cast<LPARAM>(&Tool));
				CHECK(std::wstring_view(Text.data()) == TooltipText);
			};
			CheckItem(0, L"Run new task (Ctrl+T)", L"Runs a new program");
			F.App.HintShortCuts = false;
			CheckItem(0, L"Run new task", L"Runs a new program");
			F.App.HintShortCuts = true;
			CheckItem(1, L"Local hint", L"Local hint");
			F.Action.Hint = std::wstring(INFOTIPSIZE - 2, L'x') + L"\U0001F600|Long help";
			CheckItem(0, std::wstring(INFOTIPSIZE - 2, L'x'), L"Long help");
			F.Action.Hint = L"Execute test";
			Plain.SetLocalHint(L"Local|Local command help");
			CheckItem(0, L"Execute test (Ctrl+T)", L"Execute test");
			CheckItem(1, L"Local", L"Local command help");
			NativeSendMessage(F.Form->GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(4, 40));
			CHECK(F.App.Hint == L"Form help");
			NativeSendMessage(F.Form->GetHandle(), WM_MOUSELEAVE, 0, 0);
			CHECK(F.App.Hint.empty());
		}

		std::function<void(HWND, UINT)> RetrievalActor;

		void Retrieved(HWND Window, UINT Message)
		{
			if (RetrievalActor)
				RetrievalActor(Window, Message);
		}

		void Stale()
		{
			TFixture F;
			auto& Item = F.Item();
			auto& Other = F.Actions.Add();
			Other.Caption = L"Other";
			Other.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++F.Calls;
				});
			F.Realize();
			const auto Window = F.Toolbar.GetHandle(), Root = F.Form->GetHandle();
			bool Retired = false;
			RetrievalActor = [&](HWND Target, UINT Message)
			{
				if (!Retired && Target == Window && Message == WM_LBUTTONDOWN)
				{
					Retired = true;
					Item.SetAction(TComponentRef<TAction>(Other));
				}
			};
			Access::Retrieved(Retrieved);
			const auto R = Dcl::Detail::PixelBoundsToRect(F.Toolbar.GetItemRect(0).value());
			const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
			CHECK(PostMessageW(Window, WM_LBUTTONDOWN, MK_LBUTTON, Point));
			CHECK(PostMessageW(Window, WM_LBUTTONUP, 0, Point));
			CHECK(PostMessageW(Root, WM_CLOSE, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && Retired && F.Calls == 0 && !F.App.GetLastException());
			Access::Retrieved(nullptr);
			RetrievalActor = {};
		}

		struct TNestedToolbarFont
		{
			HWND Window;
			HFONT Font;
			UINT Boundary;
			unsigned Calls = 0;
			bool Working = false;
			HHOOK Hook = nullptr;
			static inline thread_local TNestedToolbarFont* Current = nullptr;

			TNestedToolbarFont(HWND Target, HFONT Last, UINT Message)
				: Window(Target)
				, Font(Last)
				, Boundary(Message)
			{
				CHECK(!Current);
				Current = this;
				if (Boundary)
				{
					Hook = SetWindowsHookExW(WH_CALLWNDPROC, TNestedToolbarFont::Message, nullptr, GetCurrentThreadId());
					CHECK(Hook);
				}
			}

			~TNestedToolbarFont()
			{
				if (Hook)
					CHECK(UnhookWindowsHookEx(Hook));
				Current = nullptr;
			}

			void Deliver()
			{
				++Calls;
				Working = Access::NativeState(Window).Working;
				std::printf(
					"TOOLBAR_NESTED_FONT_DELIVERY boundary=%x calls=%u working=%d window=%p last=%p\n", Boundary, Calls, Working, Window, Font);
				std::fflush(stdout);
				::SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
			}

			static LRESULT CALLBACK Message(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0 && Current)
				{
					auto& Actor = *Current;
					const auto& Message = *reinterpret_cast<CWPSTRUCT*>(L);
					if (Message.hwnd == Actor.Window && Message.message == Actor.Boundary && !Actor.Calls)
					{
						Actor.Deliver();
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}
		};
		enum class TNestedFontBoundary
		{
			Measure,
			Add,
			Resize
		};

		bool NestedCaptionFont(TNestedFontBoundary Boundary)
		{
			const bool DuringAdd = Boundary == TNestedFontBoundary::Add, DuringResize = Boundary == TNestedFontBoundary::Resize;
			const auto Label = DuringAdd ? "add" : DuringResize ? "resize" : "measure";
			TFixture F;
			F.Item();
			if (DuringResize)
				F.Toolbar.SetAlign(TAlign::Top);
			auto& Body = F.Form->Create<TCustomProbe>();
			Body.Parent = F.Form.get();
			Body.SetAlign(TAlign::Client);
			F.Realize();
			const auto Window = F.Toolbar.GetHandle(), Root = F.Form->GetHandle();
			const auto Geometry = F.Toolbar.GetGeometry();
			const auto AuthoredFont = F.Toolbar.GetFont();
			const auto Original = reinterpret_cast<HFONT>(::SendMessageW(Window, WM_GETFONT, 0, 0));
			LOGFONTW Description{};
			CHECK(GetObjectW(Original, sizeof(Description), &Description) == sizeof(Description));
			Description.lfHeight = -NativeLength(F.Toolbar, 22);
			const auto Middle = CreateFontIndirectW(&Description);
			Description.lfHeight = -NativeLength(F.Toolbar, 40);
			const auto Last = CreateFontIndirectW(&Description);
			CHECK(Middle && Last);
			auto& Reference = F.Form->Create<TToolBar>();
			Reference.Parent = F.Form.get();
			Reference.SetAlign(TAlign::None);
			Reference.SetGeometry(TChildGeometry{ { 0, 100 }, 600, 30 });
			Reference.SetShowCaptions(true);
			Reference.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(DuringAdd ? L"Nested content" : L"Test");
			Reference.Realize();

			struct TRestore
			{
				TToolBar& Target;
				TToolBar& Reference;
				HFONT Original, Middle, Last;

				~TRestore()
				{
					if (Target.HandleAllocated())
						::SendMessageW(Target.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Original), FALSE);
					Reference.ReleaseHandle();
					CHECK(DeleteObject(Middle));
					CHECK(DeleteObject(Last));
				}
			} Restore{ F.Toolbar, Reference, Original, Middle, Last };

			::SendMessageW(Reference.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Last), FALSE);
			const auto Expected = ::SendMessageW(Reference.GetHandle(), TB_GETBUTTONSIZE, 0, 0);
			if (DuringAdd)
				::SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Middle), FALSE);
			unsigned Calls = 0;
			bool Working = false;
			std::exception_ptr Thrown;
			{
				TNestedToolbarFont Actor(Window, Last, DuringAdd ? TB_ADDBUTTONSW : DuringResize ? 0 : TB_GETMAXSIZE);
				if (DuringResize)
					Body.OnResize = [&]
					{
						if (!Actor.Calls)
							Actor.Deliver();
					};
				try
				{
					if (DuringAdd)
					{
						F.Action.SetCaption(L"&Nested content");
						F.Toolbar.Rebuild();
					}
					else
						::SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Middle), FALSE);
				}
				catch (...)
				{
					Thrown = std::current_exception();
					try
					{
						std::rethrow_exception(Thrown);
					}
					catch (const std::exception& Error)
					{
						std::printf("TOOLBAR_NESTED_FONT_EXCEPTION boundary=%s calls=%u working=%d what=%s\n", Label, Actor.Calls, Actor.Working,
							Error.what());
					}
					catch (...)
					{
						std::printf(
							"TOOLBAR_NESTED_FONT_EXCEPTION boundary=%s calls=%u working=%d nonstandard=1\n", Label, Actor.Calls, Actor.Working);
					}
				}
				Body.OnResize = {};
				Calls = Actor.Calls;
				Working = Actor.Working;
			}
			const bool Live = F.Toolbar.HandleAllocated() && F.Toolbar.GetHandle() == Window && IsWindow(Window);
			const auto Current = Live ? reinterpret_cast<HFONT>(::SendMessageW(Window, WM_GETFONT, 0, 0)) : nullptr;
			const auto Buttons = Live ? ::SendMessageW(Window, TB_GETBUTTONSIZE, 0, 0) : 0;
			std::printf("TOOLBAR_NESTED_FONT_TRACE boundary=%s calls=%u working=%d live=%d current=%p last=%p actual=%u,%u expected=%u,%u error=%d\n",
				Label, Calls, Working, Live, Current, Last, LOWORD(Buttons), HIWORD(Buttons), LOWORD(Expected), HIWORD(Expected),
				static_cast<bool>(F.App.GetLastException()));
			const bool Valid = !Thrown && Calls == 1 && Working && Live && Current == Last && Buttons == Expected && !F.App.GetLastException() &&
				F.Toolbar.GetGeometry() == Geometry && F.Toolbar.GetFont() == AuthoredFont && !IsWindowVisible(Root);
			CHECK(Valid);
			return Valid;
		}

		bool ContentDuringToolbarPublication(bool Rebuild)
		{
			TFixture F;
			F.Item();
			F.Toolbar.SetAlign(TAlign::Top);
			auto& Body = F.Form->Create<TCustomProbe>();
			Body.Parent = F.Form.get();
			Body.SetAlign(TAlign::Client);
			F.Realize();
			const auto Window = F.Toolbar.GetHandle(), Root = F.Form->GetHandle();
			const auto Geometry = F.Toolbar.GetGeometry();
			const auto AuthoredFont = F.Toolbar.GetFont();
			const auto Command = F.Toolbar.GetItem(0).GetNativeCommandId();
			const auto Original = reinterpret_cast<HFONT>(::SendMessageW(Window, WM_GETFONT, 0, 0));
			LOGFONTW Description{};
			CHECK(GetObjectW(Original, sizeof(Description), &Description) == sizeof(Description));
			Description.lfHeight = -40;
			const auto Large = CreateFontIndirectW(&Description);
			CHECK(Large);
			constexpr std::wstring_view Caption = L"Nested content";
			auto& Reference = F.Form->Create<TToolBar>();
			Reference.Parent = F.Form.get();
			Reference.SetAlign(TAlign::None);
			Reference.SetGeometry(TChildGeometry{ { 0, 100 }, 600, 30 });
			Reference.SetShowCaptions(true);
			Reference.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(Caption);
			Reference.Realize();

			struct TRestore
			{
				TToolBar& Target;
				TToolBar& Reference;
				HFONT Original, Large;

				~TRestore()
				{
					if (Target.HandleAllocated())
						::SendMessageW(Target.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Original), FALSE);
					Reference.ReleaseHandle();
					CHECK(DeleteObject(Large));
				}
			} Restore{ F.Toolbar, Reference, Original, Large };

			::SendMessageW(Reference.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Large), FALSE);
			const auto Expected = ::SendMessageW(Reference.GetHandle(), TB_GETBUTTONSIZE, 0, 0);
			unsigned Calls = 0;
			bool Working = false, Mutated = false, RequestedRebuild = false;
			std::exception_ptr Thrown;
			const auto Label = Rebuild ? "R1-rebuild" : "R2-mutation";
			Body.OnResize = [&]
			{
				if (Calls)
					return;
				++Calls;
				Working = Access::NativeState(Window).Working;
				std::printf("TOOLBAR_CONTENT_DELIVERY case=%s calls=%u working=%d window=%p\n", Label, Calls, Working, Window);
				std::fflush(stdout);
				F.Action.SetCaption(Caption);
				Mutated = F.Action.GetCaption() == Caption;
				if (Rebuild)
				{
					RequestedRebuild = true;
					F.Toolbar.Rebuild();
				}
			};
			const auto Attempt = [&](const char* Phase, auto&& Call)
			{
				try
				{
					Call();
				}
				catch (...)
				{
					if (!Thrown)
						Thrown = std::current_exception();
					try
					{
						std::rethrow_exception(std::current_exception());
					}
					catch (const std::exception& Error)
					{
						std::printf("TOOLBAR_CONTENT_EXCEPTION case=%s phase=%s calls=%u working=%d mutated=%d rebuild=%d what=%s\n", Label, Phase,
							Calls, Working, Mutated, RequestedRebuild, Error.what());
					}
					catch (...)
					{
						std::printf("TOOLBAR_CONTENT_EXCEPTION case=%s phase=%s nonstandard=1\n", Label, Phase);
					}
				}
			};
			Attempt("font",
				[&]
				{
					::SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Large), FALSE);
				});
			Body.OnResize = {};
			Attempt("commands",
				[&]
				{
					F.Actions.Update();
				});
			const bool Live = F.Toolbar.HandleAllocated() && F.Toolbar.GetHandle() == Window && IsWindow(Window);
			std::array<wchar_t, 128> Text{};
			const auto TextLength = Live ? ::SendMessageW(Window, TB_GETBUTTONTEXTW, Command, reinterpret_cast<LPARAM>(Text.data())) : -1;
			const auto Buttons = Live ? ::SendMessageW(Window, TB_GETBUTTONSIZE, 0, 0) : 0;
			const auto Model = F.Action.GetCaption();
			std::printf(
				"TOOLBAR_CONTENT_TRACE case=%s calls=%u working=%d mutated=%d rebuild=%d live=%d text_length=%lld text=[%ls] model=[%.*ls] actual=%u,%u expected=%u,%u error=%d thrown=%d\n",
				Label, Calls, Working, Mutated, RequestedRebuild, Live, static_cast<long long>(TextLength), Text.data(),
				static_cast<int>(Model.size()), Model.data(), LOWORD(Buttons), HIWORD(Buttons), LOWORD(Expected), HIWORD(Expected),
				static_cast<bool>(F.App.GetLastException()), static_cast<bool>(Thrown));
			const bool Valid = Calls == 1 && Working && Mutated && RequestedRebuild == Rebuild && Live && !Thrown && !F.App.GetLastException() &&
				TextLength == static_cast<LRESULT>(Caption.size()) && std::wstring_view(Text.data()) == Caption && Buttons == Expected &&
				F.Toolbar.GetGeometry() == Geometry && F.Toolbar.GetFont() == AuthoredFont && !IsWindowVisible(Root);
			CHECK(Valid);
			return Valid;
		}

		struct TToolbarPublicationObserver
		{
			HWND Window;
			HHOOK Hook = nullptr;
			unsigned Adds = 0, Fonts = 0;
			static inline thread_local TToolbarPublicationObserver* Current = nullptr;

			explicit TToolbarPublicationObserver(HWND Target)
				: Window(Target)
			{
				CHECK(!Current);
				Current = this;
				Hook = SetWindowsHookExW(WH_CALLWNDPROC, Message, nullptr, GetCurrentThreadId());
				CHECK(Hook);
			}

			~TToolbarPublicationObserver()
			{
				CHECK(UnhookWindowsHookEx(Hook));
				Current = nullptr;
			}

			static LRESULT CALLBACK Message(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0 && Current)
				{
					const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
					if (M.hwnd == Current->Window)
					{
						if (M.message == TB_ADDBUTTONSW)
							++Current->Adds;
						if (M.message == WM_SETFONT)
							++Current->Fonts;
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}
		};

		void DirtyToolbarInsideCurrentDpiHold()
		{
			using namespace Detail;
			TFixture F;
			auto& Images = CreateCommandImages(*F.Form, "CurrentDpiImages", std::array{ TCommandGlyph::Import });
			F.Actions.SetImages(TComponentRef<TImageList>(Images));
			F.Action.SetImageIndex(0);
			F.Toolbar.SetImages(TComponentRef<TImageList>(Images));
			F.Item();
			F.Toolbar.SetAlign(TAlign::Top);
			constexpr std::wstring_view Caption = L"Cohort content";
			auto& Peer = F.Form->Create<TToolBar>();
			Peer.Parent = F.Form.get();
			Peer.SetAlign(TAlign::None);
			Peer.SetGeometry(TChildGeometry{ { 0, 100 }, 600, 30 });
			Peer.SetShowCaptions(true);
			Peer.SetImages(TComponentRef<TImageList>(Images));
			Peer.AddItem(TToolBarButtonStyle::Push).SetLocalPresentation(TToolBarButtonStyle::Push, Caption, L"", 0, true, false);
			F.Realize();
			const auto Window = F.Toolbar.GetHandle(), Root = F.Form->GetHandle();
			const auto ActualDpi = F.Toolbar.GetWindowDpi();
			const auto Geometry = F.Toolbar.GetGeometry();
			const auto RootGeometry = F.Form->GetGeometry();
			const auto AuthoredFont = F.Toolbar.GetFont();
			const auto Command = F.Toolbar.GetItem(0).GetNativeCommandId();
			const auto Expected = NativeSendMessage(Peer.GetHandle(), TB_GETBUTTONSIZE, 0, 0);
			const auto Before = TFormTestAccess::PresentationSession(*F.Form);
			const bool InputBefore = TFormAccess::Input(F.Toolbar), EligibleBefore = TFormAccess::Eligible(*F.Form);
			CHECK(!TCommandTestAccess::Pending(*F.Form));
			TToolbarPublicationObserver Observer(Window);
			TFormTestAccess::QueueProjectionAtCurrentDpi(*F.Form);
			const auto Held = TFormTestAccess::PresentationSession(*F.Form);
			const bool Holding = std::any_of(Held.Roots.begin(), Held.Roots.end(),
				[&](const auto& R)
				{
					return R.Identity == F.Form->GetIdentity() && R.Pending && R.HeldNodes > 0;
				});
			CHECK(Holding && !TFormAccess::Input(F.Toolbar) && !TFormAccess::Eligible(*F.Form));
			F.Action.SetCaption(Caption);
			const bool PendingMutation = TCommandTestAccess::Pending(*F.Form);
			const auto AddsBefore = Observer.Adds;
			::SendMessageW(Window, WM_DPICHANGED_AFTERPARENT, 0, 0);
			const auto AddsAfterMessage = Observer.Adds;
			const bool MessageOk = !F.App.GetLastException() && F.Toolbar.HandleAllocated() && F.Toolbar.GetHandle() == Window;
			std::printf("TOOLBAR_DIRTY_DPI_MESSAGE actual_dpi=%u hold=%d pending_mutation=%d adds_before=%u adds_after=%u same_hwnd=%d error=%d\n",
				ActualDpi->Value, Holding, PendingMutation, AddsBefore, AddsAfterMessage, MessageOk, static_cast<bool>(F.App.GetLastException()));
			CHECK(MessageOk && Holding && PendingMutation && AddsBefore == 0 && AddsAfterMessage == 1);
			if (!MessageOk)
				throw TScenarioFailure{};
			MSG Completion{};
			const auto Message = TFormTestAccess::DpiCompletionMessageId();
			const bool Queued = PeekMessageW(&Completion, Root, Message, Message, PM_REMOVE) != FALSE;
			CHECK(Queued);
			if (!Queued)
				throw TScenarioFailure{};
			DispatchMessageW(&Completion);
			const bool Live =
				F.Form->HandleAllocated() && F.Form->GetHandle() == Root && F.Toolbar.HandleAllocated() && F.Toolbar.GetHandle() == Window;
			CHECK(Live && !F.App.GetLastException());
			if (!Live)
				throw TScenarioFailure{};
			const auto AddsAfterCohort = Observer.Adds, FontsAfterCohort = Observer.Fonts;
			const auto ImagesAfter = Images.AcquireNativeView(*ActualDpi);
			const auto NativeImages = reinterpret_cast<HIMAGELIST>(NativeSendMessage(Window, TB_GETIMAGELIST, 0, 0));
			const auto Font = NativeSendMessage(Window, WM_GETFONT, 0, 0), PeerFont = NativeSendMessage(Peer.GetHandle(), WM_GETFONT, 0, 0);
			const auto Buttons = NativeSendMessage(Window, TB_GETBUTTONSIZE, 0, 0);
			std::array<wchar_t, 128> Text{};
			const auto Length = NativeSendMessage(Window, TB_GETBUTTONTEXTW, Command, reinterpret_cast<LPARAM>(Text.data()));
			const bool PendingAfterCohort = TCommandTestAccess::Pending(*F.Form);
			F.Actions.Update();
			const auto Settled = TFormTestAccess::PresentationSession(*F.Form);
			const bool Released = std::any_of(Settled.Roots.begin(), Settled.Roots.end(),
				[&](const auto& R)
				{
					return R.Identity == F.Form->GetIdentity() && !R.Pending && R.HeldNodes == 0;
				});
			const bool InputRestored = TFormAccess::Input(F.Toolbar) == InputBefore && TFormAccess::Eligible(*F.Form) == EligibleBefore;
			const bool PendingAfterUpdate = TCommandTestAccess::Pending(*F.Form);
			std::printf(
				"TOOLBAR_DIRTY_DPI_COHORT adds_message=%u adds_cohort=%u adds_scheduled=%u fonts=%u actual=%u,%u expected=%u,%u pending_cohort=%d pending_updated=%d images=%d font=%d released=%d input_restored=%d\n",
				AddsAfterMessage, AddsAfterCohort, Observer.Adds, FontsAfterCohort, LOWORD(Buttons), HIWORD(Buttons), LOWORD(Expected),
				HIWORD(Expected), PendingAfterCohort, PendingAfterUpdate, NativeImages == ImagesAfter.GetHandle(), Font == PeerFont, Released,
				InputRestored);
			const bool Valid = Observer.Adds == 1 && AddsAfterCohort == 1 && FontsAfterCohort > 0 && Font == PeerFont && Buttons == Expected &&
				Length == static_cast<LRESULT>(Caption.size()) && std::wstring_view(Text.data()) == Caption &&
				NativeImages == ImagesAfter.GetHandle() && Released && InputRestored && Settled.LayoutHolds == Before.LayoutHolds &&
				!PendingAfterUpdate && F.Toolbar.GetWindowDpi() == ActualDpi && F.Form->GetWindowDpi() == ActualDpi &&
				F.Toolbar.GetHandle() == Window && F.Form->GetHandle() == Root && F.Form->GetGeometry() == RootGeometry &&
				F.Toolbar.GetGeometry() == Geometry && F.Toolbar.GetFont() == AuthoredFont && !F.App.GetLastException();
			CHECK(Valid);
			if (Valid)
				std::puts(
					"TOOLBAR_DIRTY_CURRENT_DPI wrapper=1 unchanged_dpi=1 one_content_publication=1 final_font_images=1 scheduled_noop=1 hold_released=1");
		}

		void Reentrant()
		{
			const bool Measure = NestedCaptionFont(TNestedFontBoundary::Measure), Add = NestedCaptionFont(TNestedFontBoundary::Add),
					   Resize = NestedCaptionFont(TNestedFontBoundary::Resize);
			if (Measure && Add && Resize)
				std::puts("TOOLBAR_NESTED_FONT_PUBLICATION measure=1 add=1 resize=1 same_hwnd=1 last_font_metrics=1 no_error=1 hidden=1");
			const bool Rebuild = ContentDuringToolbarPublication(true), Mutation = ContentDuringToolbarPublication(false);
			if (Rebuild && Mutation)
				std::puts("TOOLBAR_CONTENT_RECONCILIATION rebuild=1 mutation=1 same_hwnd=1 exact_caption_metrics=1 no_error=1 hidden=1");
			DirtyToolbarInsideCurrentDpiHold();
			TFixture F;
			F.Item();
			F.Realize(true);
			F.Actions.Before = [&]
			{
				F.Form->Erase(F.Toolbar);
			};
			F.Click(0);
			CHECK(F.Attempts == 1 && F.Calls == 0 && !F.App.GetLastException());
		}

#include "command_glyph_tests.inc"
#include "toolbar_hot_mirror_tests.inc"
#include "png_image_gate_tests.inc"
#include "windows_layout_tests.inc"
#include "design_layout_gate_tests.inc"
#include "toolbar_action_gate_tests.inc"
#include "context_menu_gate_tests.inc"
#include "status_bar_gate_tests.inc"
#include "status_bar_native_tests.inc"
#include "status_bar_panels_editor_tests.inc"
#include "splitter_gate_tests.inc"
	}

	bool DesignLayoutGateOnly = false;
	bool SplitterGateOnly = false;

	void SetSplitterGate()
	{
		SplitterGateOnly = true;
	}

	void SetDesignLayoutGate()
	{
		DesignLayoutGateOnly = true;
	}

	bool StatusGateOnly = false;

	void SetStatusBarGate()
	{
		StatusGateOnly = true;
	}

	bool PopupGateOnly = false;

	void SetContextMenuGate()
	{
		PopupGateOnly = true;
	}

	bool ToolbarActionGateOnly = false;

	void SetToolbarActionGate()
	{
		ToolbarActionGateOnly = true;
	}

	int Entry(const char* Scenario)
	{
		const std::string_view Name = Scenario;
		Run(Scenario,
			[&]
			{
				if (Name == "controls")
				{
					KInventory();
					ImageGateCompressed();
					ImageGateDecode();
					CommandGlyphs();
					StatusNativeRoutes();
					ToolbarHotMirror();
					ToolbarAlignment();
					LiveVerticalToolbar();
				}
				else if (Name == "layout")
				{
					if (SplitterGateOnly)
						SplitterGate();
					else if (DesignLayoutGateOnly)
						DesignLayoutGate();
					else
					{
						SplitterGate();
						LayoutControls();
						HiddenAlignedLayout(TConstructionMode::Runtime());
						HiddenAlignedLayout(TConstructionMode::Design());
					}
				}
				else if (Name == "panels")
					PanelsEditorGate();
				else if (Name == "requests")
				{
					if (StatusGateOnly)
						StatusBarGate();
					else if (PopupGateOnly)
						ContextMenuGate();
					else if (ToolbarActionGateOnly)
						ToolbarActionGate();
					else
						Requests();
				}
				else if (Name == "dropdown")
					Dropdown();
				else if (Name == "input_meaning")
					InputMeaningDropdown();
				else if (Name == "tooltip")
					Tooltip();
				else if (Name == "reentrant")
					Reentrant();
				else
					throw std::invalid_argument("Unknown bar test scenario.");
			});
		return Failures ? 1 : 0;
	}
}
