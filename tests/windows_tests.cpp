#include "../src/platform/windows/cell_editors.hpp"
#include "../src/platform/windows/stored_grid_fields.hpp"
#include "../src/platform/windows/grid_test_access.hpp"
#include <numeric>
#include "../src/platform/windows/grid_pick_edit.hpp"
#include "accessibility_report_fixture.hpp"
#include <dcl/windows_trend_graph.hpp>
#include <psapi.h>
#include <tlhelp32.h>
#include "../src/platform/windows/trend_paint.hpp"
#include <dcl/windows_ribbon.hpp>
#include <dcl/windows_action_bands.hpp>
#include <dcl/windows_common_dialogs.hpp>
#include <dcl/windows_button_groups.hpp>
#include <dcl/windows_tabs.hpp>
#include <dcl/windows_date_time_picker.hpp>
#include <dcl/windows_month_calendar.hpp>
#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_modern.hpp>
#include <dcl/windows_pickers.hpp>
#include <dcl/windows_outline.hpp>
#include <dcl/windows_samples.hpp>
#include <dcl/windows_file_controls.hpp>
#include "FileLinks.hpp"
#include <dcl/windows_classic.hpp>
#include <dcl/windows_edits.hpp>
#include <dcl/windows_text_controls.hpp>
#include <dcl/windows_layout_panels.hpp>
#include <dcl/windows_categories.hpp>
#include <dcl/windows_popup_edits.hpp>
#include <dcl/windows_data_grid.hpp>
#include <dcl/windows_grid_editors.hpp>
#include <dcl/windows_media.hpp>
#include <dcl/windows_com_admin.hpp>
#include <dcl/windows_ole.hpp>
#include <dcl/windows_web_browser.hpp>
#include <dcl/windows_edge_browser.hpp>
#include <dcl/windows_gestures.hpp>
#include "../src/platform/windows/touch_keyboard_test_access.hpp"
#include "../src/platform/windows/gesture_messages.hpp"
#include <tpcshrd.h>
#include <WebView2.h>
#include <wincodec.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <mshtml.h>
#include "test_message_wait.hpp"
#include "private_desktop.hpp"
#include "../src/platform/windows/hint_text.hpp"
#include "clipboard_scope.hpp"
#include "native_menu_input.hpp"
#include <dcl/windows_dde.hpp>
#include <dde.h>
#include <wrl.h>
#include <ole2.h>
#include <mmsystem.h>
#include <aviriff.h>
#include <fstream>
#include <dcl/windows_band_controls.hpp>
#include <richedit.h>
#include <dcl/windows_color_lists.hpp>
#include "tree_png_fixtures.hpp"
#include "../src/platform/windows/fixed_list_row.hpp"
#include <dcl/form_fragments.hpp>
#include <dcl/designer_editing.hpp>
#include "async_process_pipe_fixture.hpp"
#include "scoped_keyboard_state.hpp"
#include <dcl/windows_async_process.hpp>
#include <windows.h>
#include <processsnapshot.h>
#include <cstring>
#include "../src/platform/windows/html_help_test_access.hpp"
#include <dcl/windows_scrolling.hpp>
#include <dcl/windows_timer.hpp>
#include <dcl/windows_application_events.hpp>
#include <dcl/windows_application_properties.hpp>
#include <dcl/windows_taskbar.hpp>
#include <dcl/windows_tray_icon.hpp>
#include <wrl/implements.h>
#include "../src/platform/windows/taskbar_test_access.hpp"
#include <dcl/windows_balloon_hint.hpp>
#include <dcl/windows_idle_timer.hpp>
#include "../src/platform/windows/tray_icon_test_access.hpp"
#include "../src/platform/windows/dock_test_access.hpp"
#include "../src/platform/windows/balloon_hint_test_access.hpp"
#include "../src/platform/windows/popup_notifier_test_access.hpp"
#include "../src/platform/windows/scroll_geometry.hpp"
#include "../examples/component-workbench/client_fit.hpp"
#include <dcl/windows_ranges.hpp>
#include <dcl/windows_graphics.hpp>
#include "shape_image_document.hpp"
#include "image_list_document.hpp"
#include "../src/platform/windows/image_test_access.hpp"
#include <dcl/windows_design.hpp>
#include "painted_memory_dc.hpp"
#include "toolbar_mnemonic_boundary.hpp"
#include "png_image_fixtures.hpp"
#include <dcl/windows_image_edit.hpp>
#include "desktop_policy.hpp"
#include "accessibility_event_client.hpp"
#include <map>
#include <tuple>
#include <typeinfo>
#include "accessibility_system_form.hpp"
#include "accessibility_combo_popup_tests.hpp"
#include "action_popup_input.hpp"
#include "../src/platform/windows/action_band_access.hpp"
#include <future>
#include "native_fixture.hpp"
#include "native_geometry_units.hpp"
#include "accessibility_text_modal_guard.hpp"
#include "../src/platform/windows/accessibility_protocol_values.hpp"
#include "../src/platform/windows/accessibility_native_peers.hpp"
#include "../src/platform/windows/button_installed_view.hpp"
#include "../src/platform/windows/button_content_layout.hpp"
#include "../src/platform/windows/form_mnemonics.hpp"
#include "../src/platform/windows/layout_access.hpp"
#include "../src/platform/windows/accessibility_native.hpp"
#include "../src/platform/windows/modal_publication.hpp"
#include "../src/platform/windows/accessibility_native_list.hpp"
#include "../src/platform/windows/accessibility_native_toolbar.hpp"
#include "../src/platform/windows/accessibility_native_list_view.hpp"
#include "../src/platform/windows/accessibility_native_combo.hpp"
#include "../src/platform/windows/accessibility_native_pages.hpp"
#include "../src/platform/windows/property_grid_button.hpp"
#include "../src/platform/windows/accessibility_native_property_grid.hpp"
#include "../src/platform/windows/tree_scroll.hpp"
#include "../src/platform/windows/component_modules.hpp"
#include "../src/platform/windows/startup_test_access.hpp"
#include "package_fixture_paths.hpp"
#include <dcl/component_packages.hpp>
#include <atomic>
#include <bit>
#include <cmath>
#include "../src/core/accessibility_access.hpp"
#include "../src/core/child_adoption.hpp"
#include <wrl/client.h>
#include <dcl/windows_dialogs.hpp>
#include <dcl/forms.hpp>
#include <dcl/form_components.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_list_view.hpp>
#include "../src/platform/windows/owned_forms_access.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include "../src/platform/windows/check_test_access.hpp"
#include <dcl/windows_bars.hpp>
#include <dcl/windows_menus.hpp>
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "../src/platform/windows/pump_storage.hpp"
#include "../src/core/modal_retirement.hpp"
#include "../src/platform/windows/question_test_access.hpp"
#include "../src/platform/windows/startup_test_access.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include "../src/platform/windows/widget_test_access.hpp"
#include "../src/platform/windows/layout_test_access.hpp"
#include "../src/platform/windows/drag_image.hpp"
#include "../src/platform/windows/string_list_dialog_test_access.hpp"
#include "../src/platform/windows/native_font.hpp"
#include "../src/platform/windows/native_color.hpp"
#include "../src/platform/windows/native_theme.hpp"
#include "../src/platform/windows/native_theme_test_access.hpp"
#include "../src/platform/windows/native_content_test_access.hpp"
#include <dcl_example/meter.hpp>
#include <dcl_example/provider.hpp>
#include <vssym32.h>
#include "../src/platform/windows/font_dialog_test_access.hpp"
#include "../src/platform/windows/font_editor_values.hpp"
#include "modal_completion.hpp"
#include "font_modal_guard.hpp"
#include "color_modal_guard.hpp"
#include <dcl/windows_colors.hpp>
#include "../src/platform/windows/color_editor_values.hpp"
#include <dcl/windows_custom.hpp>
#include <dcl/windows_accessibility.hpp>
#include <dcl/windows_property_grid.hpp>
#include <dcl/windows_layout.hpp>
#include "accessibility_splitter_tests.hpp"
#include <dcl/windows_pages.hpp>
#include "window_image_diagnostics.hpp"
#include "layout_custom_probe.hpp"
#include <functional>
#include "test_support.hpp"
#include <dcl/windows.hpp>
#include <commctrl.h>

#include <limits>
#include <set>
#include <array>
#include <cstdlib>
#include <thread>
#include <mutex>

namespace DclTests::Windows
{
	bool ScopedDisconnectionGate = false;

	void SetScopedDisconnectionGate()
	{
		ScopedDisconnectionGate = true;
	}

	bool ThemeContextGate = false;

	void SetThemeContextGate()
	{
		ThemeContextGate = true;
	}

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;

		std::wstring NativeText(HWND Window)
		{
			wchar_t Buffer[128]{};
			GetWindowTextW(Window, Buffer, 128);
			return Buffer;
		}

		struct TTeardownProbe
		{
			HWND Parent;
			unsigned Attempts = 0;
		};

		LRESULT CALLBACK TeardownProbe(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Probe = *reinterpret_cast<TTeardownProbe*>(Data);
			if (Message == WM_DESTROY)
			{
				++Probe.Attempts;
				SendMessageW(Probe.Parent, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(Window), BN_CLICKED), reinterpret_cast<LPARAM>(Window));
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, &TeardownProbe, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		struct TWrongTypes : TComponent
		{
			int GetInteger() const
			{
				return 0;
			}

			bool GetBoolean() const
			{
				return false;
			}

			std::string GetNarrow() const
			{
				return {};
			}

			void SetInteger(int)
			{
			}

			void SetBoolean(bool)
			{
			}

			void SetNarrow(std::string)
			{
			}
		};
		template<class V, auto Getter, auto Setter>
		concept TCanDescribe = requires { MakeProperty<TWrongTypes, V, Getter, Setter>("Value"); };
		static_assert(!TCanDescribe<bool, &TWrongTypes::GetInteger, &TWrongTypes::SetBoolean>);
		static_assert(!TCanDescribe<bool, &TWrongTypes::GetBoolean, &TWrongTypes::SetInteger>);
		static_assert(!TCanDescribe<std::wstring, &TWrongTypes::GetNarrow, &TWrongTypes::SetNarrow>);

		struct TShowObservation
		{
			inline static TShowObservation* Current = nullptr;
			HWND Window = nullptr;
			unsigned Shows = 0, Activations = 0;

			static LRESULT CALLBACK Observe(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0)
				{
					const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
					wchar_t Class[64]{};
					GetClassNameW(M.hwnd, Class, 64);
					if ((Current->Window ? M.hwnd == Current->Window
										 : !(GetWindowLongPtrW(M.hwnd, GWL_STYLE) & WS_CHILD) && std::wstring_view(Class) == L"Dcl.Native.Window"))
					{
						if (M.message == WM_SHOWWINDOW)
							++Current->Shows;
						if (M.message == WM_ACTIVATE && LOWORD(M.wParam) != WA_INACTIVE)
							++Current->Activations;
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}
		};

		struct TShowReentry
		{
			TForm& Form;
			bool Entered = false, VisibleBefore = false;

			static LRESULT CALLBACK Observe(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& O = *reinterpret_cast<TShowReentry*>(Data);
				if (Message == WM_SHOWWINDOW && W && !O.Entered)
				{
					O.Entered = true;
					O.VisibleBefore = O.Form.GetVisible();
					O.Form.Close();
					return 0;
				}
				if (Message == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Observe, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void ShowSemantics(TUiContext& Ui, HWND Anchor)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->Visible = false;
			TShowObservation Observation;
			TShowObservation::Current = &Observation;
			const auto Hook = SetWindowsHookExW(WH_CALLWNDPROC, TShowObservation::Observe, nullptr, GetCurrentThreadId());
			CHECK(Hook);

			struct TUnhook
			{
				HHOOK Hook;

				~TUnhook()
				{
					UnhookWindowsHookEx(Hook);
					TShowObservation::Current = nullptr;
				}
			} Scope{ Hook };

			Form->Realize();
			Observation.Window = Form->GetHandle();
			CHECK(!IsWindowVisible(Observation.Window) && !Form->Visible && Observation.Shows == 0);
			const TDesktopBoundary Desktop("form-no-activate-show");
			CHECK(GetActiveWindow() == Anchor);
			Form->Show(SW_SHOWNOACTIVATE);
			CHECK(Form->Visible && IsWindowVisible(Observation.Window) && !IsIconic(Observation.Window));
			CHECK(GetActiveWindow() == Anchor && Observation.Activations == 0);
			CHECK(Observation.Shows == 1);
			Form->Show(SW_SHOWMINNOACTIVE);
			WINDOWPLACEMENT Placement{ sizeof(Placement) };
			CHECK(GetWindowPlacement(Observation.Window, &Placement));
			CHECK(Form->Visible && IsIconic(Observation.Window) && Placement.showCmd == SW_SHOWMINIMIZED);
			CHECK(GetActiveWindow() == Anchor && Observation.Activations == 0);
			Form->Show(SW_SHOWNORMAL);
			CHECK(GetWindowPlacement(Observation.Window, &Placement));
			CHECK(Form->Visible && IsWindowVisible(Observation.Window) && !IsIconic(Observation.Window) && Placement.showCmd == SW_SHOWNORMAL);
			Form->Show(SW_HIDE);
			CHECK(!Form->Visible && !IsWindowVisible(Observation.Window));
			Form->Visible = true;
			CHECK(Form->Visible && IsWindowVisible(Observation.Window));
			Form->Show(SW_HIDE);
			TShowReentry Reentry{ *Form };
			CHECK(SetWindowSubclass(Form->GetHandle(), TShowReentry::Observe, 499, reinterpret_cast<DWORD_PTR>(&Reentry)));
			Form->Show(SW_SHOWNOACTIVATE);
			CHECK(Reentry.Entered && Reentry.VisibleBefore && !Form->HandleAllocated() && !Form->Visible);
		}

		std::function<void()> PrepareLifecycleAccessibleClient(TForm&);

		struct TLifecycleAccessibleTeardown
		{
			TForm& Form;
			TPanel& Panel;
			const std::function<void()>& Read;
			unsigned Calls = 0;

			static LRESULT CALLBACK Observe(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& P = *reinterpret_cast<TLifecycleAccessibleTeardown*>(Data);
				if (Message == WM_DESTROY)
				{
					++P.Calls;
					CHECK(!TComponentRef<TPanel>(P.Panel) && IsWindow(Window));
					CHECK(Detail::TAccessibilityAccess::Ready(P.Form) && IsWindow(P.Form.GetHandle()));
					P.Read();
					const auto Children = Detail::NativeAccessibleChildren(P.Form);
					CHECK(std::none_of(Children.begin(), Children.end(),
						[&](const auto& C)
						{
							return C.Owner.GetIdentity() == P.Panel.GetIdentity();
						}));
					std::puts("ACCESSIBILITY_CROSS_OWNER_TEARDOWN form_current=1 retiring_child_absent=1 msaa=1 uia=1");
				}
				if (Message == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Observe, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void Lifecycle()
		{
			TUiContext Context;
			TApplication Application(Context);
			auto Form = MakeComponent<TForm>(TConstructionContext(Context));
			auto Owner = MakeComponent<TComponent>(TConstructionContext(Context));
			auto& Panel = Form->Create<TPanel>();
			Panel.Parent = Form.get();
			auto& Button = Owner->Create<TButton>();
			Button.Parent = &Panel;
			Button.Caption = L"Before";
			unsigned Clicks = 0;
			Button.GetOnClick().BindRuntime(*Form,
				[&](TComponent& Sender)
				{
					CHECK(&Sender == &Button);
					++Clicks;
				});
			TComponentRef<TButton> ButtonRef(Button);
			const auto Identity = Button.GetIdentity();
			CHECK(!Form->HandleAllocated() && !Panel.HandleAllocated() && !Button.HandleAllocated());
			CHECK(Button.Owner == Owner.get() && Button.Parent == &Panel);
			ShowHost(*Form);
			CHECK(IsWindowVisible(Form->GetHandle()) && IsWindowVisible(Button.GetHandle()));
			ShowSemantics(Context, Form->GetHandle());

			Button.Caption = L"After \x03A9";
			Button.SetGeometry(Dcl::TChildGeometry{ { 12, 14 }, 120, 32 });
			CHECK(NativeText(Button.GetHandle()) == L"After \x03A9");
			RECT Bounds{};
			CHECK(GetWindowRect(Button.GetHandle(), &Bounds));
			const auto ExpectedButton = NativeBounds(Button, { 12, 14, 120, 32 });
			std::printf("LIFECYCLE_NATIVE_BOUNDS dpi=%u expected=%d,%d actual=%ld,%ld\n", Button.GetWindowDpi()->Value, ExpectedButton.Width,
				ExpectedButton.Height, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top);
			CHECK(Bounds.right - Bounds.left == ExpectedButton.Width && Bounds.bottom - Bounds.top == ExpectedButton.Height);
			Button.Enabled = false;
			CHECK(!IsWindowEnabled(Button.GetHandle()));
			Button.Enabled = true;
			Button.Visible = false;
			CHECK(!IsWindowVisible(Button.GetHandle()));
			Button.Visible = true;
			SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Clicks == 1);
			const auto Before = Button.GetNativeBounds().value();
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Button.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, -1, 10 });
				}));
			CHECK(Button.GetNativeBounds().value() == Before);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Panel.Parent = &Panel;
				}));
			auto& Nested = Owner->Create<TPanel>();
			Nested.Parent = &Panel;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Panel.Parent = &Nested;
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Panel.Parent = &Button;
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Form->Parent = &Panel;
				}));
			TUiContext ForeignContext;
			auto Foreign = MakeComponent<TForm>(TConstructionContext(ForeignContext));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Button.Parent = Foreign.get();
				}));
			CHECK(Button.Parent == &Panel);
			Button.Parent = &Nested;
			CHECK(Button.Owner == Owner.get() && GetParent(Button.GetHandle()) == Nested.GetHandle());

			TClassRegistry Registry;
			RegisterWindowsClasses(Registry);
			auto Registered = Registry.Create("TLabel", TConstructionContext(Context));
			CHECK(dynamic_cast<TLabel*>(Registered.get()) != nullptr);
			const auto& Type = Button.StaticClass();
			const auto& Caption = *Type.FindProperty("Caption");
			const auto& Enabled = *Type.FindProperty("Enabled");
			const auto& Geometry = *Type.FindProperty("Geometry");
			CHECK(Caption.GetKind() == TValueKind::Utf16String && Enabled.GetKind() == TValueKind::Boolean);
			Caption.Set(Button, std::wstring(L"Metadata"));
			CHECK(NativeText(Button.GetHandle()) == L"Metadata");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Caption.Set(Button, std::string("narrow"));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Enabled.Set(Button, std::int64_t{ 0 });
				}));
			CHECK(Geometry.GetKind() == TValueKind::Geometry);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Geometry.Set(Button, TControlGeometry(TChildGeometry{ { INT_MAX, 0 }, 1, 32 }));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Button.Caption = std::wstring(L"A\0B", 3);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Caption.Set(Button, std::wstring(1, L'\xD800'));
				}));
			CHECK(Button.Caption == L"Metadata");

			TTeardownProbe Probe{ Nested.GetHandle() };
			CHECK(SetWindowSubclass(Button.GetHandle(), &TeardownProbe, 0xCA, reinterpret_cast<DWORD_PTR>(&Probe)));
			Form->ReleaseHandle();
			CHECK(Probe.Attempts == 1 && Clicks == 1);
			CHECK(!Form->HandleAllocated() && !Button.HandleAllocated());
			CHECK(ButtonRef.Get() == &Button && Button.GetIdentity() == Identity);
			CHECK(Button.Parent == &Nested && Button.GetOnClick().GetBindingKind() == TEventBindingKind::Runtime);
			Form->RecreateHandle();
			SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Clicks == 2 && NativeText(Button.GetHandle()) == L"Metadata");
			MSG Message{};
			CHECK(!PeekMessageW(&Message, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE));
			// Disposing an owned visual parent preserves the different owner's entire visual subtree.
			TComponentRef<TPanel> NestedRef(Nested);
			{
				const auto Read = PrepareLifecycleAccessibleClient(*Form);
				TLifecycleAccessibleTeardown AccessibleTeardown{ *Form, Panel, Read };
				CHECK(SetWindowSubclass(
					Panel.GetHandle(), TLifecycleAccessibleTeardown::Observe, 0xCB, reinterpret_cast<DWORD_PTR>(&AccessibleTeardown)));
				Form->Erase(Panel);
				CHECK(AccessibleTeardown.Calls == 1 && !Application.GetLastException());
			}
			CHECK(NestedRef.Get() == &Nested && Nested.Parent == nullptr);
			CHECK(Button.Parent == &Nested && Button.Owner == Owner.get());
			CHECK(!Nested.HandleAllocated() && !Button.HandleAllocated());
			Nested.Parent = Form.get();
			Nested.Realize();
			CHECK(IsWindow(Button.GetHandle()));
			Form->Close();
			CHECK(!Form->HandleAllocated() && ButtonRef.Get() == &Button);
			CHECK(Button.Parent == &Nested && Nested.Parent == Form.get());
			if (const auto Error = Application.GetLastException())
			{
				try
				{
					std::rethrow_exception(Error);
				}
				catch (const std::exception& E)
				{
					std::printf("LIFECYCLE_FINAL_EXCEPTION message=[%s]\n", E.what());
				}
				catch (...)
				{
					std::printf("LIFECYCLE_FINAL_EXCEPTION message=[non-standard]\n");
				}
			}
			CHECK(!Application.GetLastException());
		}

		class TObservedForm final : public TForm
		{
		public:
			TObservedForm(TConstructionKey Key, unsigned& Destroyed, bool& InHandler)
				: TForm(Key)
				, Destroyed_(Destroyed)
				, InHandler_(InHandler)
			{
			}

		protected:
			~TObservedForm() noexcept override
			{
				CHECK(!InHandler_);
				CHECK(GetHandle() == nullptr);
				CHECK(GetControlCount() == 0);
				++Destroyed_;
			}

		private:
			unsigned& Destroyed_;
			bool& InHandler_;
		};

		class TLogical final : public TControl
		{
		public:
			TLogical(TConstructionKey Key, unsigned& Destroyed)
				: TControl(Key)
				, Destroyed_(Destroyed)
			{
			}

			TLogical(TConstructionKey Key, unsigned& Destroyed, TWinControl& ParentControl)
				: TLogical(Key, Destroyed)
			{
				Parent = &ParentControl;
			}

		protected:
			~TLogical() noexcept override
			{
				CHECK(GetParent() == nullptr);
				++Destroyed_;
			}

			void ApplyCaption(const std::wstring&) override
			{
			}

			void ApplyNativePixelBounds(TPixelBounds) override
			{
			}

			void ApplyVisible(bool) override
			{
			}

			void ApplyEnabled(bool) override
			{
			}

		private:
			unsigned& Destroyed_;
		};

		struct TLogicalConstructionFailure
		{
		};

		class TFailingLogical final : public TControl
		{
		public:
			TFailingLogical(TConstructionKey Key, TWinControl& Container)
				: TControl(Key)
			{
				Parent = &Container;
				throw TLogicalConstructionFailure{};
			}

		protected:
			void ApplyCaption(const std::wstring&) override
			{
			}

			void ApplyNativePixelBounds(TPixelBounds) override
			{
			}

			void ApplyVisible(bool) override
			{
			}

			void ApplyEnabled(bool) override
			{
			}
		};

		void LogicalOwnershipAndReferences()
		{
			TUiContext Context;
			TApplication Application(Context);
			auto Form = MakeComponent<TForm>(TConstructionContext(Context));
			Form->Visible = false;
			unsigned Destroyed = 0;
			auto Standalone = MakeComponent<TLogical>(TConstructionContext(Context), Destroyed);
			Standalone->Parent = Form.get();
			{
				TDispatchScope Dispatch(Context);
				Standalone.reset();
				CHECK(Form->GetControlCount() == 0 && Destroyed == 0);
				Form->Realize();
			}
			CHECK(Destroyed == 1 && Form->GetControlCount() == 0);
			auto& Owned = Form->Create<TLogical>(Destroyed);
			Owned.Parent = Form.get();
			Form->Erase(Owned);
			CHECK(Destroyed == 2 && Form->GetControlCount() == 0);
			CHECK(Throws<TLogicalConstructionFailure>(
				[&]
				{
					MakeComponent<TFailingLogical>(TConstructionContext(Context), *Form);
				}));
			CHECK(Form->GetControlCount() == 0);
			Form->ReleaseHandle();
			Form->Realize();

			auto Logical = MakeComponent<TLogical>(TConstructionContext(Context), Destroyed, *Form);
			CHECK(Logical->Parent == Form.get() && Form->GetLayoutPending());
			constexpr UINT LayoutWake = WM_APP + 0x4D2;
			MSG Wake{};
			const bool Posted = PeekMessageW(&Wake, Form->GetHandle(), LayoutWake, LayoutWake, PM_REMOVE) != FALSE;
			CHECK(Posted && Wake.hwnd == Form->GetHandle() && Wake.message == LayoutWake);
			if (Posted)
				DispatchMessageW(&Wake);
			CHECK(!Form->GetLayoutPending() && Form->GetLayoutStatus() == TLayoutStatus::Ready);
			auto Removed = MakeComponent<TPanel>(TConstructionContext(Context));
			const TComponentRef<TComponent> Expired(*Removed);
			Removed.reset();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Logical->SetParentReference(Expired);
				}));
			const auto& ParentProperty = *TControl::StaticClass().FindProperty("Parent");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					ParentProperty.Set(*Logical, Expired);
				}));
			CHECK(Logical->Parent == Form.get() && Form->GetControlCount() == 1);
			Logical->SetParentReference(TComponentRef<TComponent>{});
			CHECK(!Logical->Parent && Form->GetControlCount() == 0);
			bool ThreadRejected = false;
			std::thread Other(
				[&]
				{
					ThreadRejected = Throws<std::logic_error>(
						[&]
						{
							Logical->GetParentReference();
						});
				});
			Other.join();
			CHECK(ThreadRejected);
			Logical->Parent = Form.get();
			Form.reset();
			CHECK(Logical->Parent == nullptr);
			Logical.reset();
			CHECK(Destroyed == 3);
		}

		void RepeatedControlsAndRouting()
		{
			TUiContext Context;
			TApplication Application(Context);
			unsigned Created = 0;
			for (; Created < 70000; ++Created)
			{
				auto Temporary = MakeComponent<TButton>(TConstructionContext(Context));
			}
			CHECK(Created == 70000);
			auto Form = MakeComponent<TForm>(TConstructionContext(Context));
			auto& Panel = Form->Create<TPanel>();
			Panel.Parent = Form.get();
			auto& First = Form->Create<TButton>();
			auto& Second = Form->Create<TButton>();
			First.Parent = Form.get();
			Second.Parent = &Panel;
			unsigned FirstClicks = 0, SecondClicks = 0;
			First.GetOnClick().BindRuntime(*Form,
				[&](TComponent& Sender)
				{
					CHECK(&Sender == &First);
					++FirstClicks;
				});
			Second.GetOnClick().BindRuntime(*Form,
				[&](TComponent& Sender)
				{
					CHECK(&Sender == &Second);
					++SecondClicks;
				});
			ShowHost(*Form);
			CHECK(First.GetHandle() != Second.GetHandle());
			SendMessageW(First.GetHandle(), BM_CLICK, 0, 0);
			SendMessageW(Second.GetHandle(), BM_CLICK, 0, 0);
			CHECK(FirstClicks == 1 && SecondClicks == 1);
			// A genuine child association is still insufficient if the native/logical parent or ID is wrong.
			SendMessageW(Form->GetHandle(), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(Second.GetHandle()), BN_CLICKED),
				reinterpret_cast<LPARAM>(Second.GetHandle()));
			SendMessageW(Form->GetHandle(), WM_COMMAND, MAKEWPARAM(1, BN_CLICKED), reinterpret_cast<LPARAM>(First.GetHandle()));
			CHECK(FirstClicks == 1 && SecondClicks == 1);
			for (unsigned Index = 0; Index < 256; ++Index)
			{
				auto& Temporary = Form->Create<TButton>();
				Temporary.Parent = Form.get();
				Temporary.Realize();
				CHECK(IsWindow(Temporary.GetHandle()));
				Form->Erase(Temporary);
			}
			Second.RecreateHandle();
			SendMessageW(Second.GetHandle(), BM_CLICK, 0, 0);
			CHECK(FirstClicks == 1 && SecondClicks == 2);
		}

		struct TRunOrderProbe
		{
			unsigned Positions = 0;
			TForm* Form;
			TButton* Late = nullptr;

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& Probe = *reinterpret_cast<TRunOrderProbe*>(Data);
				if (Message == WM_WINDOWPOSCHANGING)
					++Probe.Positions;
				if (Message == WM_APP + 79)
				{
					if (Probe.Late)
					{
						CHECK(Probe.Late->HandleAllocated() && ::GetParent(Probe.Late->GetHandle()) == Window);
						CHECK(GetWindow(Window, GW_CHILD) == Probe.Late->GetHandle());
					}
					else
					{
						CHECK(Probe.Positions == 0);
					}
					Probe.Form->Close();
					return 0;
				}
				if (Message == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Procedure, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void RunRealization()
		{
			for (bool MissingChild : { false, true })
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
				auto& Existing = Form->Create<TButton>();
				Existing.Parent = Form.get();
				RealizeHost(*Form, TDesktopPolicy::Hidden);
				TRunOrderProbe Probe{ 0, Form.get() };
				CHECK(SetWindowSubclass(Form->GetHandle(), TRunOrderProbe::Procedure, 79, reinterpret_cast<DWORD_PTR>(&Probe)));
				CHECK(SetWindowSubclass(Existing.GetHandle(), TRunOrderProbe::Procedure, 79, reinterpret_cast<DWORD_PTR>(&Probe)));
				if (MissingChild)
				{
					Probe.Late = &Form->Create<TButton>();
					Probe.Late->Parent = Form.get();
					CHECK(!Probe.Late->HandleAllocated());
				}
				CHECK(PostMessageW(Form->GetHandle(), WM_APP + 79, 0, 0));
				CHECK(App.Run(*Form) == 0 && !App.GetLastException());
			}
		}

		void RunScenario(std::string_view Scenario)
		{
			TUiContext Context;
			TApplication Application(Context);
			unsigned Destroyed = 0, Clicks = 0;
			bool InHandler = false;
			auto Form = MakeComponent<TObservedForm>(TConstructionContext(Context), Destroyed, InHandler);
			auto& Button = Form->Create<TButton>();
			Button.Parent = Form.get();
			auto& Label = Form->Create<TLabel>();
			Label.Parent = Form.get();
			const auto Identity = Form->GetIdentity();
			TComponentRef<TObservedForm> RootRef(*Form);
			TComponentRef<TButton> ButtonRef(Button);
			Button.GetOnClick().BindRuntime(*Form,
				[&](TComponent&)
				{
					InHandler = true;
					++Clicks;
					if (Scenario == "dispose")
					{
						Form.reset();
						CHECK(!RootRef && !ButtonRef && Destroyed == 0);
					}
					else if (Scenario == "exception")
					{
						InHandler = false;
						throw std::runtime_error("native callback regression");
					}
					else if (Scenario == "recreate" && Clicks == 1)
					{
						Form->RecreateHandle();
						CHECK(RootRef.Get() == Form.get() && Form->GetIdentity() == Identity);
						CHECK(PostMessageW(ButtonRef.Get()->GetHandle(), BM_CLICK, 0, 0));
					}
					else
					{
						Form->Close();
					}
					InHandler = false;
				});
			ShowHost(*Form);
			if (Scenario == "close")
			{
				CHECK(PostMessageW(Form->GetHandle(), WM_CLOSE, 0, 0));
			}
			else
			{
				CHECK(PostMessageW(Button.GetHandle(), BM_CLICK, 0, 0));
			}
			const auto Result = Application.Run(*Form);
			if (Scenario == "dispose")
			{
				CHECK(Result == 0 && Destroyed == 1 && !RootRef);
			}
			else if (Scenario == "exception")
			{
				CHECK(Result != 0 && Application.GetLastException() != nullptr);
				CHECK(Throws<std::runtime_error>(
					[&]
					{
						std::rethrow_exception(Application.GetLastException());
					}));
				CHECK(RootRef && !Form->HandleAllocated() && Destroyed == 0);
			}
			else
			{
				CHECK(Result == 0 && RootRef && !Form->HandleAllocated() && Destroyed == 0);
				CHECK(Clicks == (Scenario == "recreate" ? 2u : Scenario == "close" ? 0u : 1u));
			}
			Form.reset();
			CHECK(Destroyed == 1);
		}

		void ConstructionState()
		{
			TUiContext Context;
			TApplication Application(Context);
			auto Host = MakeComponent<TForm>(TConstructionContext(Context));
			auto& LiveButton = Host->Create<TButton>();
			LiveButton.Parent = Host.get();
			unsigned LiveClicks = 0;
			LiveButton.GetOnClick().BindRuntime(*Host,
				[&](TComponent&)
				{
					++LiveClicks;
				});
			Host->Visible = false;
			Host->Realize();
			const auto LiveHandle = LiveButton.GetHandle();

			TLoadCoordinator Load(Context);
			auto Form = MakeComponent<TForm>(Load.GetConstructionContext());
			auto& Button = Form->Create<TButton>();
			Button.Parent = Form.get();
			unsigned Calls = 0;
			Button.GetOnClick().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Calls;
					LiveButton.GetOnClick().Invoke();
				});
			Form->Visible = false;
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Form->Realize();
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					ShowHost(*Form);
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Form->RecreateHandle();
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Application.Run(*Form);
				}));
			CHECK(!Form->Visible && !Form->HandleAllocated() && !Button.HandleAllocated());
			Button.GetOnClick().Invoke();
			CHECK(Calls == 0);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Button.Parent = Host.get();
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					LiveButton.Parent = Form.get();
				}));
			CHECK(LiveButton.Parent == Host.get() && LiveButton.GetHandle() == LiveHandle);
			CHECK(Button.Parent == Form.get() && Host->GetControlCount() == 1 && Form->GetControlCount() == 1);
			TLoadCoordinator Other(Context);
			auto OtherForm = MakeComponent<TForm>(Other.GetConstructionContext());
			auto& OtherButton = OtherForm->Create<TButton>();
			OtherButton.Parent = OtherForm.get();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Button.Parent = OtherForm.get();
				}));
			const auto* Parent = TButton::StaticClass().FindProperty("Parent");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Parent->Set(Button, TComponentRef<TComponent>(*Host));
				}));
			Parent->Set(Button, TComponentRef<TComponent>(*Form));
			CHECK(Button.Parent == Form.get());
			SendMessageW(LiveButton.GetHandle(), BM_CLICK, 0, 0);
			CHECK(LiveClicks == 1);
			Load.Commit();
			Form->Realize();
			CHECK(Form->HandleAllocated() && Button.HandleAllocated());
			SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Calls == 1 && LiveClicks == 2);
			Form->ReleaseHandle();
			CHECK(!Form->HandleAllocated());
			// Run realizes the committed form and dispatches a queued click to close it.
			Button.GetOnClick().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Calls;
					Form->Close();
				});
			Form->Realize();
			CHECK(PostMessageW(Button.GetHandle(), BM_CLICK, 0, 0));
			CHECK(Application.Run(*Form) == 0 && Calls == 2 && !Form->HandleAllocated());

			TLoadCoordinator Design(Context, TConstructionMode::Design());
			auto PreviewOwner = MakeComponent<TComponent>(Design.GetConstructionContext());
			auto& Panel = PreviewOwner->Create<TPanel>();
			auto& PreviewButton = Panel.Create<TButton>();
			PreviewButton.Parent = &Panel;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Panel.Parent = Host.get();
				}));
			CHECK(Panel.Parent == nullptr && !Panel.HandleAllocated());
			Design.Commit();
			Panel.Parent = Host.get();
			CHECK(Panel.GetMode() == TCreationMode::Design && Host->GetMode() == TCreationMode::Runtime);
			CHECK(Panel.Owner == PreviewOwner.get() && Panel.Parent == Host.get());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Host->Adopt(std::move(PreviewOwner));
				}));
			CHECK(PreviewOwner && PreviewOwner->Owner == nullptr);
			PreviewButton.GetOnClick().BindRuntime(*Host,
				[&](TComponent&)
				{
					++Calls;
				});
			LiveButton.GetOnClick().BindRuntime(Panel,
				[&](TComponent&)
				{
					++Calls;
				});
			Panel.Realize();
			CHECK(Panel.HandleAllocated() && PreviewButton.HandleAllocated());
			PreviewButton.GetOnClick().Invoke();
			LiveButton.GetOnClick().Invoke();
			SendMessageW(PreviewButton.GetHandle(), BM_CLICK, 0, 0);
			SendMessageW(LiveButton.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Calls == 2);
			LiveButton.GetOnClick().BindRuntime(*Host,
				[&](TComponent&)
				{
					++LiveClicks;
				});
			SendMessageW(LiveButton.GetHandle(), BM_CLICK, 0, 0);
			CHECK(LiveClicks == 3);
			auto DesignForm = MakeComponent<TForm>(TConstructionContext(Context, TConstructionMode::Design()));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Application.Run(*DesignForm);
				}));
			CHECK(!DesignForm->HandleAllocated());
			ShowHost(*DesignForm);
			CHECK(DesignForm->HandleAllocated() && !DesignForm->IsApplicationReady());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Application.Run(*DesignForm);
				}));
			DesignForm->Close();
			CHECK(!DesignForm->HandleAllocated());
			Host.reset();
			CHECK(Panel.Parent == nullptr && PreviewButton.Parent == &Panel);
			CHECK(!Panel.HandleAllocated() && !PreviewButton.HandleAllocated());

			Other.Abort();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					OtherButton.Parent = OtherForm.get();
				}));
			OtherButton.Parent = nullptr;
			CHECK(OtherButton.Parent == nullptr && OtherForm->GetControlCount() == 0);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					OtherForm->Realize();
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					ShowHost(*OtherForm);
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Application.Run(*OtherForm);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Panel.Parent = OtherForm.get();
				}));
			Button.Parent = nullptr;
			CHECK(Button.Parent == nullptr && !OtherForm->HandleAllocated());
		}

		void CheckOrder(TWinControl& Parent, std::span<TControl* const> Expected)
		{
			CHECK(Parent.GetControlCount() == Expected.size());
			std::vector<HWND> Native;
			for (std::size_t Index = 0; Index < Expected.size(); ++Index)
			{
				CHECK(&Parent.GetControl(Index) == Expected[Index]);
				if (auto* Window = dynamic_cast<TWinControl*>(Expected[Index]); Window && Window->HandleAllocated())
				{
					Native.push_back(Window->GetHandle());
				}
			}
			HWND Current = Parent.HandleAllocated() ? GetWindow(Parent.GetHandle(), GW_CHILD) : nullptr;
			for (auto Position = Native.rbegin(); Position != Native.rend(); ++Position)
			{
				CHECK(Current == *Position);
				Current = Current ? GetWindow(Current, GW_HWNDNEXT) : nullptr;
			}
			CHECK(Current == nullptr);
		}

		LRESULT CALLBACK OrderFailure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Triggered = *reinterpret_cast<bool*>(Data);
			if (Message == WM_WINDOWPOSCHANGING && !Triggered)
			{
				Triggered = true;
				CHECK(DestroyWindow(Window));
				return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, &OrderFailure, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void AccessibilityInput(TForm&, TButton&);
		void AccessibilityToolbarInput(TForm&, TButton&);
		void DisabledFocus(TForm&, TButton&, TButton&);
		void DisabledFocusHidden(TForm&, TButton&);

		void ZOrder()
		{
			TUiContext Ui;
			unsigned LogicalDestroyed = 0;
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& A = Form->Create<TButton>();
			auto& B = Form->Create<TButton>();
			auto& C = Form->Create<TLabel>();
			auto Logical = MakeComponent<TLogical>(TConstructionContext(Ui), LogicalDestroyed);
			std::puts("ORDER: parent assignment");
			A.Parent = Form.get();
			B.Parent = Form.get();
			C.Parent = Form.get();
			Logical->Parent = Form.get();
			for (auto* Control : std::array<TControl*, 3>{ &A, &B, &C })
			{
				Control->SetGeometry(Dcl::TChildGeometry{ { 20, 20 }, 100, 30 });
			}
			const std::array<TComponentRef<TControl>, 4> Order{ TComponentRef<TControl>(C), TComponentRef<TControl>(*Logical),
				TComponentRef<TControl>(A), TComponentRef<TControl>(B) };
			const std::array<TControl*, 4> Expected{ &C, Logical.get(), &A, &B };
			std::puts("ORDER: first reorder");
			Form->ReorderControls(Order);
			CHECK(!Form->HandleAllocated() && !A.HandleAllocated() && !B.HandleAllocated() && !C.HandleAllocated());
			CHECK(&Form->GetComponent(0) == &A && &Form->GetComponent(1) == &B && &Form->GetComponent(2) == &C);
			CHECK(Logical->Owner == nullptr);
			CheckOrder(*Form, Expected);
			std::puts("ORDER: invalid permutations");
			const std::array<TComponentRef<TControl>, 3> Missing{ Order[0], Order[1], Order[2] };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Form->ReorderControls(Missing);
				}));
			auto Duplicate = Order;
			Duplicate[3] = Duplicate[0];
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Form->ReorderControls(Duplicate);
				}));
			std::puts("ORDER: foreign/expired");
			auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Foreign = Other->Create<TButton>();
			Foreign.Parent = Other.get();
			auto Wrong = Order;
			Wrong[3] = TComponentRef<TControl>(Foreign);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Form->ReorderControls(Wrong);
				}));
			auto Gone = MakeComponent<TButton>(TConstructionContext(Ui));
			Wrong[3] = TComponentRef<TControl>(*Gone);
			Gone.reset();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Form->ReorderControls(Wrong);
				}));
			auto& Disposing = Form->Create<TButton>();
			Disposing.Parent = Form.get();
			Wrong[3] = TComponentRef<TControl>(Disposing);
			{
				TDispatchScope Retention(Ui);
				Form->Erase(Disposing);
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Form->ReorderControls(Wrong);
					}));
			}
			CheckOrder(*Form, Expected);

			Form->ReorderControls(Order);
			std::puts("ORDER: initial realization");
			ShowHost(*Form);
			CheckOrder(*Form, Expected);
			C.Visible = false;
			SetFocus(A.GetHandle());
			CHECK(GetFocus() == A.GetHandle());
			const auto Focus = GetFocus();
			std::array<RECT, 3> Rectangles{};
			const std::array<TWinControl*, 3> Windows{ &A, &B, &C };
			for (std::size_t Index = 0; Index < Windows.size(); ++Index)
			{
				CHECK(GetWindowRect(Windows[Index]->GetHandle(), &Rectangles[Index]));
			}
			const std::array<TComponentRef<TControl>, 4> NewOrder{ Order[2], Order[0], Order[3], Order[1] };
			const std::array<TControl*, 4> NewExpected{ &A, &C, &B, Logical.get() };
			Form->ReorderControls(NewOrder);
			CheckOrder(*Form, NewExpected);
			CHECK(GetFocus() == Focus && !IsWindowVisible(C.GetHandle()) && C.Visible == false);
			for (std::size_t Index = 0; Index < Windows.size(); ++Index)
			{
				RECT Actual{};
				CHECK(GetWindowRect(Windows[Index]->GetHandle(), &Actual));
				CHECK(EqualRect(&Actual, &Rectangles[Index]));
				const auto ActualBounds = Windows[Index]->GetNativeBounds().value();
				const auto ExpectedBounds = NativeBounds(*Windows[Index], { 20, 20, 100, 30 });
				std::printf("ORDER_NATIVE_BOUNDS index=%zu dpi=%u expected=%d,%d,%d,%d actual=%d,%d,%d,%d\n", Index,
					Windows[Index]->GetWindowDpi()->Value, ExpectedBounds.Left, ExpectedBounds.Top, ExpectedBounds.Width, ExpectedBounds.Height,
					ActualBounds.Left, ActualBounds.Top, ActualBounds.Width, ActualBounds.Height);
				CHECK(ActualBounds == ExpectedBounds);
			}
			AccessibilityInput(*Form, A);
			AccessibilityToolbarInput(*Form, A);
			DisabledFocus(*Form, A, B);
			Form->Visible = false; // The remaining checks concern native ordering and lifetime.
			DisabledFocusHidden(*Form, A);
			std::puts("ORDER: individual recreation");
			A.ReleaseHandle();
			CheckOrder(*Form, NewExpected);
			A.Realize();
			CheckOrder(*Form, NewExpected);
			B.RecreateHandle();
			CheckOrder(*Form, NewExpected);
			Form->RecreateHandle();
			CheckOrder(*Form, NewExpected);
			std::puts("ORDER: whole release/later realization");
			Form->ReleaseHandle();
			Form->ReorderControls(Order);
			CheckOrder(*Form, Expected);
			C.Realize();
			CheckOrder(*Form, Expected);
			std::puts("ORDER: reparent");
			auto& Existing = Other->Create<TLabel>();
			Existing.Parent = Other.get();
			Other->Realize();
			A.Parent = Other.get();
			const std::array<TControl*, 3> OldAfter{ &C, Logical.get(), &B };
			const std::array<TControl*, 3> NewAfter{ &Foreign, &Existing, &A };
			CheckOrder(*Form, OldAfter);
			CheckOrder(*Other, NewAfter);
			CHECK(A.Owner == Form.get() && A.Parent == Other.get());
			A.Parent = Form.get();
			const std::array<TControl*, 4> Appended{ &C, Logical.get(), &B, &A };
			CheckOrder(*Form, Appended);
			std::puts("ORDER: failure injection");
			bool Triggered = false;
			CHECK(SetWindowSubclass(B.GetHandle(), &OrderFailure, 0x3B2, reinterpret_cast<DWORD_PTR>(&Triggered)));
			CHECK(Throws<std::exception>(
				[&]
				{
					Form->ReorderControls(Order);
				}));
			CHECK(Triggered && !Form->HandleAllocated() && !A.HandleAllocated() && !B.HandleAllocated() && !C.HandleAllocated());
			CheckOrder(*Form, Expected);
			Form->Realize();
			CheckOrder(*Form, Expected);

			std::puts("ORDER: pending preview");
			TLoadCoordinator Pending(Ui, TConstructionMode::Design());
			auto Preview = MakeComponent<TPanel>(Pending.GetConstructionContext());
			auto& First = Preview->Create<TButton>();
			auto& Second = Preview->Create<TButton>();
			First.Parent = Preview.get();
			Second.Parent = Preview.get();
			const std::array<TComponentRef<TControl>, 2> PreviewOrder{ TComponentRef<TControl>(Second), TComponentRef<TControl>(First) };
			Preview->ReorderControls(PreviewOrder);
			CHECK(Preview->IsLoading() && !Preview->HandleAllocated());
			Pending.Commit();
			Preview->Parent = Form.get();
			Preview->Realize();
			const std::array<TControl*, 2> PreviewExpected{ &Second, &First };
			CheckOrder(*Preview, PreviewExpected);
			Preview->ReorderControls(PreviewOrder);
			CheckOrder(*Preview, PreviewExpected);
			TLoadCoordinator Aborted(Ui);
			auto AbortedPanel = MakeComponent<TPanel>(Aborted.GetConstructionContext());
			auto& AbortedChild = AbortedPanel->Create<TButton>();
			AbortedChild.Parent = AbortedPanel.get();
			const std::array<TComponentRef<TControl>, 1> AbortedOrder{ TComponentRef<TControl>(AbortedChild) };
			Aborted.Abort();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					AbortedPanel->ReorderControls(AbortedOrder);
				}));
			CHECK(&AbortedPanel->GetControl(0) == &AbortedChild && !AbortedPanel->HandleAllocated());
			Form->Close();
			Other->Close();
		}

#include "realization_recovery_tests.inc"
#include "native_dialog_prerequisites_tests.inc"
#include "application_clipboard_tests.inc"
#include "form_window_types_tests.inc"
#include "modal_abort_chain_tests.inc"
#include "pump_storage_tests.inc"
#include "deferred_failure_tests.inc"
#include "owned_modal_gate_tests.inc"
#include "modal_retirement_tests.inc"
#include "native_font_tests.inc"
#include "native_color_tests.inc"
#include "native_theme_tests.inc"
#include "native_theme_controls_tests.inc"
#include "native_content_colors_tests.inc"
#include "content_color_pair_tests.inc"
		Microsoft::WRL::ComPtr<IRawElementProviderSimple> NativeAccessibleRaw(TWinControl&);
#include "color_dialog_tests.inc"
#include "theme_context_tests.inc"
#include "font_dialog_tests.inc"
		void AccessibilityPropertyGridMembers(TPropertyGrid&);
		void AccessibilityPropertyGridDialogCancel(TPropertyGrid&);
#include "accessibility_text_dialog_tests.inc"
#include "accessibility_protocol_values_tests.inc"
#include "accessibility_native_peers_tests.inc"
#include "accessibility_native_shell_tests.inc"

		std::function<void()> PrepareLifecycleAccessibleClient(TForm& Form)
		{
			auto Client = std::make_shared<TAccessibilityDiagnosticClient>(Form.GetHandle());
			return [Client, &Form]
			{
				Microsoft::WRL::ComPtr<IAccessible> Legacy;
				CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(Form, IID_PPV_ARGS(&Legacy)) == S_OK && Legacy);
				Client->DiscoverIdentity(Form.GetHandle());
				std::printf("ACCESSIBILITY_LIFECYCLE_CLIENT hr=%08lx framework=[%ls] description=[%ls] runtime_size=%zu\n",
					static_cast<unsigned long>(Client->Code), Client->Framework.c_str(), Client->Description.c_str(), Client->ElementRuntime.size());
				CHECK(Client->Code == S_OK && Client->Framework == L"DCL" && !Client->ElementRuntime.empty() && !Client->Description.empty() &&
					Client->Description.find(L"MSAA Proxy") == std::wstring::npos);
			};
		}

#include "accessibility_native_button_tests.inc"
#include "accessibility_native_model_tests.inc"
#include "accessibility_native_edit_tests.inc"
#include "accessibility_native_list_tests.inc"
#include "accessibility_native_pages_tests.inc"
#include "accessibility_selection_fixture_tests.inc"
#include "accessibility_list_events_tests.inc"
#include "accessibility_publication_failure_tests.inc"
#include "accessibility_multiple_sources_tests.inc"
#include "accessibility_multiple_failure_tests.inc"
#include "accessibility_source_setup_tests.inc"
#include "accessibility_source_claim_tests.inc"
#include "accessibility_source_reentrancy_tests.inc"
#include "accessibility_publication_order_tests.inc"
#include "accessibility_identity_tests.inc"
#include "accessibility_runtime_item_tests.inc"
#include "accessibility_same_owner_tests.inc"
#include "accessibility_lazy_reference_tests.inc"
#include "accessibility_tree_tests.inc"
#include "accessibility_tree_activation_tests.inc"
#include "accessibility_list_view_tests.inc"
#include "accessibility_dialog_key_tests.inc"
#include "accessibility_list_view_scroll_tests.inc"
#include "accessibility_list_view_icon_tests.inc"
#include "accessibility_property_grid_tests.inc"
#include "accessibility_splitter_tests.inc"
#include "accessibility_toolbar_tests.hpp"
#include "accessibility_statusbar_tests.inc"
#include "accessibility_toolbar_tests.inc"
#include "accessibility_menu_tests.inc"
#include "accessibility_menu_lifetime_tests.inc"
#include "accessibility_menu_preparation_tests.inc"
#include "accessibility_menu_failure_tests.inc"
#include "accessibility_menu_reentrancy_tests.inc"
#include "accessibility_menu_layout_tests.inc"
#include "accessibility_toolbar_commands_tests.inc"
#include "accessibility_toolbar_invocation_tests.inc"
#include "accessibility_toolbar_mnemonic_tests.inc"
#include "accessibility_toolbar_counter_tests.inc"
#include "accessibility_toolbar_currentness_tests.inc"
#include "accessibility_toolbar_preparation_tests.inc"
#include "accessibility_toolbar_publication_tests.inc"
#include "accessibility_toolbar_track_tests.inc"
#include "accessibility_toggle_transport_tests.inc"
#include "accessibility_statusbar_visible_tests.inc"
#include "accessibility_toolbar_visible_tests.inc"
#include "accessibility_statusbar_publication_tests.inc"
#include "accessibility_statusbar_currentness_tests.inc"
#include "accessibility_statusbar_failure_tests.inc"
#include "accessibility_button_action_lifetime_tests.inc"
#include "accessibility_disposal_tests.inc"
#include "accessibility_scoped_disconnection_tests.inc"
#include "accessibility_sent_destruction_tests.inc"
#include "accessibility_passive_events_tests.inc"
#include "accessibility_focus_boundary_tests.inc"
#include "accessibility_input_tests.inc"
#include "accessibility_toolbar_input_tests.inc"
#include "accessibility_combo_tests.inc"
#include "accessibility_shared_selection_tests.inc"
#include "accessibility_selection_policy_tests.inc"
#include "accessibility_combo_activity_tests.inc"
#include "accessibility_combo_popup_tests.inc"
#include "accessibility_pages_publication_tests.inc"
#include "accessibility_pages_membership_tests.inc"
#include "accessibility_pages_scale_tests.inc"
#include "accessibility_pages_mnemonic_tests.inc"
#include "accessibility_pages_readoption_tests.inc"
#include "disabled_focus_tests.inc"
#include "accessibility_range_tests.inc"
#include "accessibility_meter_tests.inc"
#include "accessibility_action_projection_tests.inc"
#include "accessibility_meter_publication_tests.inc"
#include "accessibility_range_publication_tests.inc"
#include "accessibility_meter_lifetime_tests.inc"
#include "accessibility_meter_package_tests.inc"
#include "selection_modes_accessibility_tests.inc"
#include "checkbox_radio_accessibility_tests.inc"
#include "accessibility_system_form_tests.inc"
#include "accessibility_modal_publication_tests.inc"

	} // namespace

	void ValidateAccessibleSplitterInput(TSplitter& Split)
	{
		TestAccessibleSplitterInput(Split);
	}

	std::function<void()> PrepareToolbarInvocationListener(TWinControl& C)
	{
		auto Client = std::make_shared<TAccessibilityEventClient>(C.GetHandle());
		CHECK(Client->Code == S_OK && UiaClientsAreListening());
		return [Client]
		{
			Client->Close();
		};
	}

	void ValidateAccessibleStatusBarPresentation(TStatusBar& Bar)
	{
		TestAccessibleStatusBarPresentation(Bar);
	}

	std::function<void(unsigned)> PrepareToolbarTrackChecks(TToolBar& Bar)
	{
		auto TrackChecks = std::make_shared<TAccessibleToolbarTrackChecks>(Bar);
		return [TrackChecks](unsigned Phase)
		{
			TrackChecks->Phase(Phase);
		};
	}

	void ValidateAccessibleToolbarPresentation(TToolBar& Bar)
	{
		TestAccessibleToolbarGroupedPresentation(Bar);
	}

	void ValidateToolbarMnemonicAccessibility()
	{
		AccessibilityToolbarMnemonics();
	}

	void ValidateListViewAccessibilityHidden()
	{
		AccessibilityDialogKeyInvalidation();
		AccessibilityListViewHidden();
		AccessibilityListViewCommands();
		AccessibilityListViewScroll();
		AccessibilityListViewIconScroll();
	}

	void AccessibleSystemClose(TForm& Root, const std::function<void()>& Settle, bool Closes)
	{
		TestAccessibleSystemClose(Root, Settle, Closes);
	}

	std::function<void()> ObserveAccessibleComboPopup(TComboBox& C, bool ChangeSelection, TWinControl& FragmentRootOwner)
	{
		return TestAccessibleComboPopup(C, ChangeSelection, FragmentRootOwner);
	}

	std::function<void()> ObserveAccessibleComboActivity()
	{
		auto Counts = std::make_shared<TAccessibleComboActivity>();
		return [Counts]
		{
			Counts->Finish();
		};
	}

	void SelectAccessibleComboActivity(TComboBox& C)
	{
		TAccessibleComboActivity::Active->Select(C);
	}

	int AccessibilityPackageLifetime()
	{
		TAccessibilityDiagnosticScope Observation;
		const auto Before = Detail::TStartupTestAccess::Observe().ClassLeases;
		Run("package accessibility retained shell",
			[]
			{
				AccessibilityPackageShell();
			});
		CHECK(Detail::TStartupTestAccess::Observe().ClassLeases == Before);
		return Failures ? 1 : 0;
	}

	int AccessibilitySentSender(HWND Window, DWORD Server, UINT Message, WPARAM Operation, UINT Fence)
	{
		try
		{
			DWORD Owner = 0;
			const auto Thread = GetWindowThreadProcessId(Window, &Owner);
			if (!Thread || Owner != Server || Owner == GetCurrentProcessId())
				throw std::invalid_argument("Sent destruction requires another owned test process.");
			DWORD_PTR Reply = 0;
			SetLastError(0);
			if (!SendMessageTimeoutW(Window, Message, Operation, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 10000, &Reply))
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Sent destruction transport");
			if (Fence && IsWindow(Window))
			{
				const auto Posted = Fence == WM_QUIT ? PostThreadMessageW(Thread, Fence, 73, 0) : PostMessageW(Window, Fence, 0, 0);
				if (!Posted)
					throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Sent destruction fence");
			}
			std::printf(
				"SENT_DESTRUCTION_SENDER distinct_process=1 sent_completed=1 sender_pid=%lu server_pid=%lu message=%u operation=%llu reply=%llu",
				GetCurrentProcessId(), Server, Message, static_cast<unsigned long long>(Operation), static_cast<unsigned long long>(Reply));
			std::fputc(10, stdout);
			return 0;
		}
		catch (const std::exception& E)
		{
			std::fprintf(stderr, "FAIL sent destruction sender: %s", E.what());
			std::fputc(10, stderr);
			return 1;
		}
	}

	int AccessibilityIdentity(HWND Window, std::wstring_view Mode)
	{
		return ReadAccessibilityIdentity(Window, Mode);
	}

	int AccessibilityRuntimeItemLifetime()
	{
		TAccessibilityDiagnosticScope Observation;
		Run("runtime accessibility window retirement",
			[]
			{
				AccessibilityListWindowRetirement();
			});
		if (Failures)
			return 1;
		Run("native owner-data accessible text",
			[]
			{
				AccessibilityOwnerDataText();
				CheckRemoteItemEvents();
			});
		if (Failures)
			return 1;
		Run("runtime accessibility fresh process identity",
			[]
			{
				AccessibilityFreshProcessIdentity();
			});
		if (Failures)
			return 1;
		Run("runtime accessibility component disposal",
			[]
			{
				AccessibilityListWindowRetirement(TAccessibilityRetirementKind::Component);
				AccessibilityFreshProcessIdentity();
			});
		if (Failures)
			return 1;
		Run("runtime accessibility form disposal",
			[]
			{
				AccessibilityListWindowRetirement(TAccessibilityRetirementKind::Form);
				AccessibilityFreshProcessIdentity();
			});
		if (Failures)
			return 1;
		Run("runtime accessibility ancestor read during disposal",
			[]
			{
				AccessibilityDisposalPeerRead(false);
			});
		if (Failures)
			return 1;
		Run("runtime accessibility query violation memory safety",
			[]
			{
				AccessibilityDisposalPeerRead(true);
			});
		if (Failures)
			return 1;
		Run("runtime accessibility retained item",
			[]
			{
				AccessibilityRuntimeItemShell();
			});
		return Failures ? 1 : 0;
	}

#include "scroll_geometry_tests.inc"
#include "scrolling_controls_tests.inc"
#include "native_ranges_tests.inc"
#include "scroll_bar_tests.inc"
#include "page_scroller_tests.inc"
#include "tray_icon_tests.inc"
#include "taskbar_tests.inc"
#include "application_events_tests.inc"
#include "ui_dispatcher_tests.inc"
#include "application_hook_tests.inc"
#include "application_exception_tests.inc"
#include "application_properties_tests.inc"
#include "timer_tests.inc"
#include "idle_timer_tests.inc"
#include "balloon_hint_tests.inc"
#include "popup_notifier_tests.inc"
#include "html_help_tests.inc"
#include "async_process_tests.inc"
#include "date_time_picker_tests.inc"
#include "month_calendar_tests.inc"
#include "control_input_mouse_tests.inc"
#include "control_input_keyboard_tests.inc"
#include "painted_controls_tests.inc"
#include "button_variants_tests.inc"
#include "checked_items_tests.inc"
#include "edit_family_tests.inc"

	LRESULT CALLBACK CountFramePaint(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		if (Message == WM_NCPAINT)
			++*reinterpret_cast<unsigned*>(Data);
		return DefSubclassProc(Window, Message, W, L);
	}

#include "modern_controls_tests.inc"
#include "calendar_picker_tests.inc"
#include "classic_controls_tests.inc"
#include "trend_graph_tests.inc"
#include "sample_controls_tests.inc"
#include "web_browser_tests.inc"
#include "edge_browser_tests.inc"
#include "touch_tests.inc"
#include "gesture_controls_tests.inc"
#include "text_controls_tests.inc"
#include "layout_spacing_tests.inc"
#include "layout_panel_tests.inc"
#include "band_controls_tests.inc"
#include "docking_tests.inc"
#include "data_grid_tests.inc"
#include "grid_editor_tests.inc"
#include "media_tests.inc"
#include "ole_tests.inc"
#include "dde_tests.inc"
#include "com_admin_tests.inc"
#include "action_band_tests.inc"
#include "ribbon_tests.inc"
#include "button_collection_tests.inc"
#include "tab_family_tests.inc"
#include "picker_family_tests.inc"
#include "checked_items_accessibility_tests.inc"
#include "shape_image_tests.inc"

	int Entry(int Argc, char* Argv[])
	{
		if (Argc != 2 &&
			!(Argc == 3 &&
				(std::string_view(Argv[1]) == "classic-files" || std::string_view(Argv[1]) == "samples" ||
					std::string_view(Argv[1]) == "web-browser" || std::string_view(Argv[1]) == "edge-browser")) &&
			!(Argc == 5 && std::string_view(Argv[1]) == "trend-batch-memory"))
		{
			return 2;
		}
		const std::string_view Scenario = Argv[1];
		Run(Argv[1],
			[&]
			{
				if (Scenario == "scrolling-controls")
				{
					ScrollingModel();
					ScrollingRuntime();
					OnPrivateDesktop(
						[]
						{
							CheckScrollBoxPixels();
							return 0;
						});
					ScrollingInputAndFocus();
					ScrollingAccessibility();
					ScrollingNested();
					ScrollingDesignProtocol();
					ScrollingCompletionOwnership();
					ScrollingBarValues();
					ScrollingBarBehavior();
					ScrollingFormAutoScroll();
				}
				else if (Scenario == "painted-controls")
				{
					PaintedControls();
					ShapeImageRuntime();
				}
				else if (Scenario == "painted-invalidation-visible")
				{
					PaintedInvalidationVisible();
					ButtonFocusCues();
				}
				else if (Scenario == "control-input-mouse")
					ControlInputMouse();
				else if (Scenario == "control-input-keyboard-focus")
					ControlInputKeyboardFocus();
				else if (Scenario == "native-ranges")
					NativeRanges();
				else if (Scenario == "scroll-bar")
					ScrollBars();
				else if (Scenario == "balloon-hint")
				{
					BalloonHintRuntime();
					BalloonHintDocument();
				}
				else if (Scenario == "tray-icon")
				{
					OnPrivateDesktop(TaskbarButton);
					OnPrivateDesktop(TraySessionEnd);
					TrayIconRuntime();
					TrayIconFailures();
					TrayIconDocument();
					TrayIconReadiness();
				}
				else if (Scenario == "civil-value-codec")
					CivilValueCodec();
				else if (Scenario == "month-calendar")
					MonthCalendarNative();
				else if (Scenario == "month-calendar-day-state")
				{
					MonthCalendarDayState();
					MonthCalendarFailure();
				}
				else if (Scenario == "month-calendar-accessibility")
					MonthCalendarAccessibility();
				else if (Scenario == "date-time-picker")
				{
					DateTimePickerNative();
					DateTimePickerLifetime();
					DateTimePickerFailure();
				}
				else if (Scenario == "date-time-picker-accessibility")
					DateTimePickerAccessibility();
				else if (Scenario == "async-process")
				{
					AsyncProcessLifecycle();
					AsyncProcessDocument();
				}
				else if (Scenario == "async-process-pipes")
				{
					AsyncProcessPipes();
					AsyncProcessDocument(true);
				}
				else if (Scenario == "async-process-pipe-teardown")
					AsyncProcessPipeTeardown();
				else if (Scenario == "async-process-detach")
					AsyncProcessDetach();
				else if (Scenario == "html-help")
				{
					HtmlHelpRuntime();
					HtmlHelpDocument();
				}
				else if (Scenario == "popup-notifier")
				{
					PopupNotifierRuntime();
					PopupNotifierDocument();
				}
				else if (Scenario == "application-properties")
				{
					ApplicationPropertiesStartup();
					ApplicationPropertiesOwnership();
					ApplicationPropertiesDocument();
				}
				else if (Scenario == "ui-dispatcher")
					UiDispatcher();
				else if (Scenario == "application-events")
				{
					ApplicationEventsRuntime();
					ApplicationTitleAndHints();
					CHECK(OnPrivateDesktop(ApplicationWindowEvents) == 0);
					ApplicationEventsModal();
					ApplicationEventsLoading();
					ApplicationEventsDocument();
					ApplicationEventsSessionCycles();
					CHECK(OnPrivateDesktop(ApplicationFocusedButtons) == 0);
					CHECK(OnPrivateDesktop(ApplicationDialogKeys) == 0);
					CHECK(OnPrivateDesktop(ApplicationProcessMessages) == 0);
					ApplicationHookInput();
					ApplicationHookActions();
					ApplicationHookRetirement();
					ApplicationHookFailures();
					CHECK(OnPrivateDesktop(ApplicationExceptions) == 0);
				}
				else if (Scenario == "timer")
				{
					TimerRuntime();
					TimerConstruction();
					TimerLoading();
					TimerDocument();
				}
				else if (Scenario == "idle-timer")
				{
					IdleTimerManual();
					IdleTimerReadiness();
					IdleTimerPump();
					IdleTimerChunks();
					IdleTimerMatchingEdges();
					IdleTimerDocument();
				}
				else if (Scenario == "page-scroller")
					PageScrollers();
				else if (Scenario == "accessibility-sent-destruction")
					AccessibilitySentDestruction();
				else if (Scenario == "accessibility-presentation" && ScopedDisconnectionGate)
				{
					TAccessibilityDiagnosticScope Diagnostic;
					const auto Case = [](const char* Name, auto F)
					{
						Run(Name, F);
						if (Failures)
							throw TScenarioFailure{};
					};
					AccessibilityScopedDisconnection();
					Case("scoped existing list fragment lifecycle", AccessibilityListFragments);
					Case("scoped existing lazy disconnect", AccessibilityLazyDisconnect);
					Case("scoped existing disposal read",
						[]
						{
							AccessibilityDisposalPeerRead(false);
						});
					Case("scoped existing disposal sibling mutation robustness",
						[]
						{
							AccessibilityDisposalPeerRead(true);
						});
					Case("scoped existing combo owned lifetime", AccessibilityComboReadRecreation);
					Case("scoped existing publication disconnect order",
						[]
						{
							AccessibilityPublicationDisconnectOrder<false>();
							AccessibilityPublicationDisconnectOrder<true>();
						});
					std::puts("ACCESSIBILITY_SCOPED_DISCONNECTION_COMPLETE focused=1 full_suite=0");
				}
				else if (Scenario == "accessibility-presentation")
				{
					TAccessibilityDiagnosticScope Diagnostic;
					AccessibilityProtocolValues();
					AccessibilityComponentPartSources();
					AccessibilityNativeModel();
					AccessibilityPatternQueries();
					AccessibilityPassivePeers();
					AccessibilityMnemonicTargets();
					AccessibilityNativeButton();
					AccessibilityNativeEdit();
					AccessibilityListFragments();
					AccessibilityListScroll();
					AccessibilityPublicationRecovery();
					AccessibleTextDialogWindow();
					AccessibleTextMetadataBinding();
					AccessibilityScopedDisconnection();
				}
				else if (Scenario == "accessibility-modal-publication")
				{
					TAccessibilityDiagnosticScope Diagnostic;
					AccessibilityModalPublication();
				}
				else if (Scenario == "accessibility-splitter")
				{
					AccessibilitySplitterPeers();
				}
				else if (Scenario == "accessibility-action-projection")
				{
					AccessibilityActionProjection();
				}
				else if (Scenario == "accessibility-meter")
				{
					AccessibilityRangeTransport();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityCustomFloor();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMeterPeers();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMeterPublication();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityRangePublication();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMeterInputAndLifetime();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMeterReentrantCompletion();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMeterPackage();
				}
				else if (Scenario == "accessibility-menus")
				{
					TMenuPlatformRunReport PlatformReport;
					AccessibilityMenus();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMenuLazyServices();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMenuLifetimes();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMenuPreparedEdits();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMenuMembership();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMenuAnnotationFailures();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMenuAnnotationReentrancy();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityMenuLayoutCompletion();
					if (Failures)
						throw TScenarioFailure{};
				}
				else if (Scenario == "checkbox-radio")
				{
					CheckBoxRadioAccessibility();
					if (!Failures)
						CheckBoxRadioAccessibilityDesign();
					if (!Failures)
						CheckBoxRadioAccessibilityFailures();
				}
				else if (Scenario == "selection-modes")
				{
					SelectionModesAccessibility();
				}
				else if (Scenario == "selection-events-shared")
				{
					AccessibilityVirtualTablePublication();
					AccessibilityMultipleSelectionTransport();
					AccessibilitySelectionResultPolicy();
					AccessibilitySelectionNativeResultPolicy();
					AccessibilitySharedSelectionEvents();
					AccessibilityListSubscribedEvents();
				}
				else if (Scenario == "selection-events-tree")
				{
					AccessibilityLazyTree();
					CHECK(OnPrivateDesktop(TreeClickOnPrivateDesktop) == 0);
					CHECK(OnPrivateDesktop(FocusedTreeRemoval) == 0);
					AccessibilityTreeMembers();
					AccessibilityTreeSelectivePublication();
				}
				else if (Scenario == "selection-events-pages")
				{
					AccessibilityPageCommands();
				}
				else if (Scenario == "selection-events-combo")
				{
					AccessibilityComboClosed<false>();
					AccessibilityComboClosed<true>();
				}
				else if (Scenario == "selection-events-toolbar")
				{
					AccessibilityToolbarCommands();
					AccessibilityToolbarGroupPublication();
				}
				else if (Scenario == "selection-events-grid")
				{
					SelectionEventsGrid();
				}
				else if (Scenario == "selection-events-listview")
				{
					AccessibilityListViewHidden();
					AccessibilityListViewCommands();
					SelectionEventsListViewRegression();
				}
				else if (Scenario == "accessibility-edit-changes")
					OnPrivateDesktop(AccessibilityEditChanges);
				else if (Scenario == "accessibility-toolbar")
				{
					AccessibilityToolbarPeers();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityToggleTransport();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityToolbarPublication();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityToolbarCurrentness();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityToolbarQueryPurity();
					if (Failures)
						throw TScenarioFailure{};
					OnPrivateDesktop(AccessibilityToolbarPopupReentry);
					AccessibilityToolbarFreshInvocation();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityToolbarCounters();
				}
				else if (Scenario == "accessibility-statusbar")
				{
					AccessibilityStatusBarPeers();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityStatusBarPublication();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityStatusBarCurrentness();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityStatusBarNativeModes();
					if (Failures)
						throw TScenarioFailure{};
					AccessibilityStatusBarRecovery();
					if (Failures)
						throw TScenarioFailure{};

					AccessibilityButtonExpiredAction();
					AccessibilityButtonExpiredLabel();
				}
				else if (Scenario == "font-presentation")
				{
					NativeFontResources();
					NativeControlFonts();
					GridFontRecreation();
					FontEditorValues();
					FontDialogWindow();
					FontMetadataBinding();
				}
				else if (Scenario == "color-presentation")
				{
					if (ThemeContextGate)
						NativeThemeContextEquivalence();
					else
					{
						NativeColorProjection();
						NativeColorResources();
						NativeThemeResources();
						NativeCustomThemes();
						NativeContentColors();
						NativeContentDesignColors();
						ContentColorPairWrite();
						ColorEditorValues();
						ColorDialogWindow();
						ColorMetadataBinding();
					}
				}
				else if (Scenario == "deferred-failure")
				{
					DeferredEventContract();
					DeferredEventFatalContract();
					DeferredFrameworkViews();
					DeferredApplicationOrigin();
					DeferredVirtualOrigin();
					DeferredAdornment();
					DeferredRepeatedRecovery();
					DeferredLayout();
					DeferredLayoutRequeue();
					DeferredLayoutRetainedRequest();
					DeferredActionLinkLifetime();
				}
				else if (Scenario == "pump-storage")
				{
					PumpActionMembership();
				}
				else if (Scenario == "form-window-types")
					OnPrivateDesktop(FormWindowTypes);
				else if (Scenario == "application-clipboard")
					OnPrivateDesktop(ApplicationClipboard);
				else if (Scenario == "modal-setup")
				{
					ModalSetupFailure();
					ModalSetupEditorReuse();
					NativeDialogPrerequisites();
					ModalAbortChain();
					ModalRetirement();
				}

				else if (Scenario == "edit-family")
					EditFamily();
				else if (Scenario == "drag-drop")
					DragAndDrop();
				else if (Scenario == "dock-bar-transfer")
					DockBarTransfer();
				else if (Scenario == "value_list_editor")
					ValueListInteraction();
				else if (Scenario == "customize_actions")
					CustomizeActions();
				else if (Scenario == "com_admin_catalog")
					ComAdminCatalogScenario();
				else if (Scenario == "dde_conversations")
					DdeConversationScenario();
				else if (Scenario == "ole_container")
					OleContainerScenario();
				else if (Scenario == "ribbon")
					OnPrivateDesktop(
						[]
						{
							Ribbon();
							return 0;
						});
				else if (Scenario == "action_bands")
					OnPrivateDesktop(
						[]
						{
							ActionBands();
							ActionMenuModalFocus();
							return 0;
						});
				else if (Scenario == "button_collections")
					ButtonCollections();
				else if (Scenario == "media_controls")
					MediaControls();
				else if (Scenario == "header_sections")
					HeaderSectionsInteraction();
				else if (Scenario == "grid_interaction")
					GridInteraction();
				else if (Scenario == "grid_cells_roundtrip")
					GridCellsRoundtrip();
				else if (Scenario == "grid_accessibility")
					OnPrivateDesktop(
						[]
						{
							PropertyGridPresentations();
							VirtualGridPopupDisposal();
							CheckFirstGridScrollBar();
							VirtualGridCore();
							VirtualGridValues();
							VirtualGridSort();
							VirtualGridFilterAccess();
							VirtualGridConditions();
							VirtualGridFilter();
							LargeFilterChoices();
							VirtualGridTree();
							VirtualGridHeights();
							CellEditingControls();
							VirtualGridEditing();
							PopupEditingControls();
							VirtualGridHeadings();
							VirtualGridFrozenHeadings();
							GridResizeTracking();
							GridRefreshViewport();
							GridParentResizeTracking();
							VirtualGridRowAutomation();
							VirtualGridReportInput();
							VirtualGridReportRows();
							VirtualGridNativeImages();
							VirtualGridKeyboard();
							VirtualGridRowReveal();
							VirtualGridGraphics();
							VirtualGridFooter();
							VirtualGridAppearance();
							StoredDataGridRows();
							VirtualGridLook();
							GridAccessibility();
							GridSelectionAccessibility();
							return 0;
						});
				else if (Scenario == "dock-layout")
					DockLayout();
				else if (Scenario == "dock-guides")
				{
					DockGuides();
					DockActivation();
				}
				else if (Scenario == "dock-auto-hide")
					DockAutoHide();
				else if (Scenario == "band-controls")
					BandControls();
				else if (Scenario == "category-panels")
					CategoryPanelLayout();
				else if (Scenario == "flow-panel")
					FlowPanelLayout();
				else if (Scenario == "notebook")
					NotebookPages();
				else if (Scenario == "tab-control")
					SharedTabContent();
				else if (Scenario == "tab-set")
					OwnerDrawnTabs();
				else if (Scenario == "grid-panel")
					GridPanelLayout();
				else if (Scenario == "shared-controls")
					SharedControls();
				else if (Scenario == "layout-spacing")
					LayoutSpacing();
				else if (Scenario == "splitter-resize")
					SplitterResizeStyles();
				else if (Scenario == "link-label")
				{
					LinkLabel();
					NativeChildBackgrounds();
				}
				else if (Scenario == "modern-panels-numbers")
					ModernPanelsAndNumbers();
				else if (Scenario == "gesture-controls")
					GestureControls();
				else if (Scenario == "touch")
					TouchControls();
				else if (Scenario == "edge-browser")
					EdgeBrowserControl(Argv[2]);
				else if (Scenario == "web-browser")
					WebBrowserControl(Argv[2]);
				else if (Scenario == "trend-graph")
				{
					::DclTests::OnPrivateDesktop(
						[]
						{
							TrendGraph();
							return 0;
						});
					TrendFillEdges();
				}
				else if (Scenario == "trend-batch-memory")
					TrendBatchMemory(std::atoi(Argv[2]),
						std::string_view(Argv[3]) == "aliased" ? TTrendRendering::Aliased : TTrendRendering::Antialiased, TDpi(std::stoi(Argv[4])));
				else if (Scenario == "samples")
					SampleControls(Argv[2]);
				else if (Scenario == "classic-controls")
					ClassicControls();
				else if (Scenario == "classic-files")
					ClassicFiles(Argv[2]);
				else if (Scenario == "calendar-view-pickers")
				{
					OnPrivateDesktop(PickerColumnRows);
					CalendarViewAndPickers();
				}
				else if (Scenario == "modern-controls")
				{
					ModernControls();
					ActivityIndicatorFrames();
				}
				else if (Scenario == "rich-edit")
					RichEdit();
				else if (Scenario == "picker-family")
				{
					PickerFamily();
					OnPrivateDesktop(PickerDropdownInput);
				}
				else if (Scenario == "checked-items")
					CheckedItems();
				else if (Scenario == "checked-items-accessibility")
					CheckedItemsAccessibility();
				else if (Scenario == "button-variants")
					ButtonVariants();
				else if (Scenario == "speed-button-groups")
					SpeedButtonGroups();
				else if (Scenario == "owned-modal")
				{
					OwnedModalGate();
				}
				else if (Scenario == "lifecycle")
				{
					Lifecycle();
				}
				else if (Scenario == "order")
				{
					ZOrder();
					RunRealization();
				}
				else if (Scenario == "state")
				{
					ConstructionState();
				}
				else if (Scenario == "ownership")
				{
					LogicalOwnershipAndReferences();
				}
				else if (Scenario == "routing")
				{
					RepeatedControlsAndRouting();
				}
				else
				{
					RunScenario(Scenario);
				}
			});
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Windows
