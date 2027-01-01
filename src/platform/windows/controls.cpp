#include "cold_code.hpp"
#include <dcl/compiled_forms.hpp>
#include <dcl/compiled_form_values.hpp>
#include "native_icon_asset.hpp"
#include "clipboard.hpp"
#include "grid_pick_edit.hpp"
#include "glyph_raster.hpp"
#include "tree_glyph.hpp"
#include "drag_image.hpp"
#include "trend_paint.hpp"
#include "color_mode.hpp"
#include <initguid.h>
#include "ole_host.hpp"
#include <dcl/windows_web_browser.hpp>
#include <dcl/windows_gestures.hpp>
#include <dcl/windows_gesture_controls.hpp>

namespace Dcl::Detail
{
	void GestureManagerChanged(TComponent&);
}

#include "gesture_messages.hpp"
#include <tpcshrd.h>
#include <ShellScalingApi.h>
#include <dcl/windows_edge_browser.hpp>
#include <dcl/windows_dde.hpp>
#include <dcl/windows_com_admin.hpp>

namespace Dcl::Detail
{
	bool RouteFindDialogMessage(MSG&);
}

#include "action_customization.hpp"
#include "action_band_access.hpp"
#include <dcl/windows_button_groups.hpp>
#include <dcl/windows_grids.hpp>
#include <dcl/windows_popup_edits.hpp>
#include <dcl/windows_data_grid.hpp>
#include <dcl/windows_grid_editors.hpp>
#include <dcl/windows_media.hpp>
#include <mmsystem.h>
#include <digitalv.h>
#include <aviriff.h>
#include "data_grid_access.hpp"
#include <filesystem>
#include <utility>
#include <dcl/windows_async_process.hpp>
#include <bitset>
#include <dcl/windows_colors.hpp>
#include <dcl/windows_tabs.hpp>
#include <dcl/windows_layout_panels.hpp>
#include <dcl/windows_categories.hpp>
#include <dcl/windows_band_controls.hpp>
#include "dock_layout_codec.hpp"
#include "dock_projection.hpp"
#include <dcl/form_components.hpp>
#include "../../core/grid_cells.hpp"
#include "../../core/form_publication.hpp"
#include <dcl/windows_timer.hpp>
#include <dcl/windows_application_events.hpp>
#include <dcl/windows_application_properties.hpp>
#include <dcl/windows_taskbar.hpp>
#include <dcl/windows_tray_icon.hpp>
#include <dcl/windows_balloon_hint.hpp>
#include <dcl/windows_idle_timer.hpp>
#include "html_help_test_access.hpp"
#include <winhttp.h>
#include "taskbar_test_access.hpp"
#include "tray_icon_test_access.hpp"
#include "dock_test_access.hpp"
#include "balloon_hint_test_access.hpp"
#include "popup_notifier_test_access.hpp"
#include "property_presentations.hpp"
#include "../../core/component_readiness.hpp"
#include "../../core/property_receiver.hpp"
#include "../../core/event_binding_access.hpp"
#include <dcl/windows_scrolling.hpp>
#include "scrolling_access.hpp"
#include <dcl/windows_graphics.hpp>
#include <dcl/windows_design.hpp>
#include "design_update.hpp"
#include <dcl/component_graph.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_modern.hpp>
#include <dcl/windows_pickers.hpp>
#include <dcl/windows_outline.hpp>
#include <dcl/windows_samples.hpp>
#include <dcl/windows_classic.hpp>
#include <dcl/windows_file_controls.hpp>
#include "calendar_math.hpp"
#include <shlobj.h>
#include <shlguid.h>
#include <shldisp.h>

#include <dcl/windows_edits.hpp>
#include <dcl/windows_accessibility.hpp>
#include <cmath>
#include <charconv>
#include <oleauto.h>
#include "relative_state.hpp"
#include <dcl/windows_color_lists.hpp>
#include "text_controls_access.hpp"
#include <richedit.h>
#include <tom.h>
#include <wrl/client.h>
#include <sstream>
#include "edit_access.hpp"
#include "mask_pattern.hpp"
#include "checked_item_rows.hpp"
#include "fixed_list_draw.hpp"
#include <dcl/windows_property_grid.hpp>
#include <dcl/windows_metadata_rows.hpp>
#include "property_grid_button.hpp"
#include "property_grid_choices.hpp"
#include <dcl/windows_menus.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_list_data_dialog.hpp>
#include "utf_conversion.hpp"
#include "../../core/container_capacity.hpp"
#include "../../core/property_topology.hpp"
#include "../../core/child_adoption.hpp"
#include "caption_text.hpp"
#include "hint_text.hpp"
#include "bar_counter_capacity.hpp"
#include "native_command_ids.hpp"
#include "button_installed_view.hpp"
#include "button_content_layout.hpp"
#include "check_access.hpp"
#include "choice_group_layout.hpp"
#include "control_input.hpp"
#include "graphic_access.hpp"
#include "range_access.hpp"
#include "date_picker_access.hpp"
#include "month_calendar_access.hpp"
#include <chrono>
#include "pager_access.hpp"
#include "check_test_access.hpp"
#include <tuple>
#include <cmath>
#include <numbers>
#include "paint_style_names.hpp"
#include <thread>
#include <condition_variable>
#include <deque>
#include "../../core/ui_dispatcher_state.hpp"
#include "form_mnemonics.hpp"
#include "editor_layout.hpp"
#include "window_geometry.hpp"
#include "geometry_planner.hpp"
#include "status_geometry.hpp"
#include "design_grid_geometry.hpp"
#include "list_geometry.hpp"
#include "grid_geometry.hpp"
#include "list_data_dialog_access.hpp"
#include <charconv>
#include <cstdio>
#include <dcl/windows_layout.hpp>
#include <dcl/windows_tree.hpp>
#include "tree_access.hpp"
#include "error_text.hpp"
#include "common_dialog_native.hpp"
#include <unordered_map>
#include <variant>
#include <bit>
#include <unordered_set>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_ribbon.hpp>
#include "layout_test_access.hpp"
#include "layout_access.hpp"
#include "../../core/anchored_geometry.hpp"
#include "layout_measure.hpp"
#include "native_presentation.hpp"
#include "native_font_access.hpp"
#include "popup_consumer.hpp"
#include "native_control_owner.hpp"
#include "action_consumer_link.hpp"
#include "native_image_delivery.hpp"
#include "native_thread.hpp"
#include "native_theme_access.hpp"
#include "native_paint.hpp"
#include "native_tooltip.hpp"
#include "native_content_colors.hpp"
#include "native_content_test_access.hpp"
#include "native_theme_test_access.hpp"
#include "../../core/presentation_values.hpp"
#include "../../core/accessibility_access.hpp"
#include "accessibility_native.hpp"
#include "modal_publication.hpp"
#include "accessibility_protocol_values.hpp"
#include "accessibility_native_peers.hpp"
#include "accessibility_grid_parts.hpp"
#include "accessibility_native_list.hpp"
#include "accessibility_native_status.hpp"
#include "accessibility_native_toolbar.hpp"
#include "accessibility_native_list_view.hpp"
#include "accessibility_native_combo.hpp"
#include "accessibility_native_tree.hpp"
#include "accessibility_native_pages.hpp"
#include "control_access.hpp"
#include "cell_editors.hpp"
#include "../../core/layout_metadata.hpp"
#include "../../core/component_metadata.hpp"
#include "../../core/prepared_edit_access.hpp"
#include "../../core/modal_retirement.hpp"
#include "../../core/geometry_value.hpp"
#include "../../core/list_data_validation.hpp"
#include "../../core/file_dialog_validation.hpp"
#include "file_dialog_configuration.hpp"
#include "design_test_access.hpp"
#include "widget_test_access.hpp"
#include "command_test_access.hpp"
#include "owned_forms_access.hpp"
#include "pump_storage.hpp"
#include "deferred_access.hpp"
#include "command_glyphs.hpp"
#include "image_edit_profile.hpp"
#include "owned_forms_test_access.hpp"
#include "question_test_access.hpp"
#include "string_list_dialog_test_access.hpp"
#include "font_dialog_test_access.hpp"
#include "font_editor_values.hpp"
#include "../../core/trend_numbers.hpp"
#include "color_editor_values.hpp"
#include "color_dialog_test_access.hpp"
#include "paint_style_dialog_test_access.hpp"
#include "accessibility_text_dialog_test_access.hpp"
#include "civil_dialog_test_access.hpp"
#include "status_bar_panels_dialog_test_access.hpp"
#include "file_filters_dialog_test_access.hpp"
#include "startup_test_access.hpp"
#include "bar_test_access.hpp"
#include "image_test_access.hpp"
#include "image_scaling.hpp"
#include "image_projection_info.hpp"
#include "image_projection_budget.hpp"
#include "image_revision.hpp"
#include "menu_images.hpp"
#include "image_dialog_test_access.hpp"
#include <wincodec.h>
#include "common_dialog_api.hpp"
#include <zlib.h>
#include <ranges>
#include <fstream>
#include <cstring>
#include <map>
#include <set>
#include <commctrl.h>
#include <commdlg.h>
#include <dcl/windows_list_view.hpp>
#include <windowsx.h>
#include <shobjidl.h>
#include <ole2.h>
#include <imm.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <vssym32.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <array>
#include <limits>
#include <system_error>

namespace Dcl
{
	namespace Detail
	{
#include "modal_publication.inc"

		static bool SetNativeEnabledIfChanged(HWND Window, bool Enabled)
		{
			const bool CurrentlyEnabled = (GetWindowLongPtrW(Window, GWL_STYLE) & WS_DISABLED) == 0;
			if (CurrentlyEnabled == Enabled)
				return false;
			EnableWindow(Window, Enabled);
			return true;
		}

		static void RequirePerMonitorV2Host()
		{
			const auto Awareness = GetThreadDpiAwarenessContext();
			if (!AreDpiAwarenessContextsEqual(Awareness, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
				throw TWindowHostingError(Awareness);
		}

		TPixelSize FormOuterPixelSize(TLogicalSize ClientSize, TDpi Dpi, DWORD Style, DWORD ExtendedStyle, bool HasMenu)
		{
			const auto Client = LogicalToPixels(ClientSize, Dpi);
			RECT Frame{ 0, 0, Client.Width, Client.Height };
			if (!AdjustWindowRectExForDpi(&Frame, Style, HasMenu, ExtendedStyle, Dpi.Value))
				throw std::system_error(GetLastError(), std::system_category(), "AdjustWindowRectExForDpi");
			const auto Width = static_cast<std::int64_t>(Frame.right) - Frame.left;
			const auto Height = static_cast<std::int64_t>(Frame.bottom) - Frame.top;
			if (Width < Client.Width || Height < Client.Height || Width > std::numeric_limits<int>::max() || Height > std::numeric_limits<int>::max())
				throw std::out_of_range("Form frame exceeds the integer geometry range.");
			return { static_cast<int>(Width), static_cast<int>(Height) };
		}

		TApplicationFailureScope*& TApplicationFailureScope::Current() noexcept
		{
			static thread_local TApplicationFailureScope* Value = nullptr;
			return Value;
		}

		TProjectionFailureScope*& TProjectionFailureScope::Current() noexcept
		{
			static thread_local TProjectionFailureScope* Value = nullptr;
			return Value;
		}

		TCallbackFailureScope*& TCallbackFailureScope::Current() noexcept
		{
			static thread_local TCallbackFailureScope* Value = nullptr;
			return Value;
		}

		TDialogHandoffScope*& TDialogHandoffScope::Current() noexcept
		{
			static thread_local TDialogHandoffScope* Value = nullptr;
			return Value;
		}
	}

	namespace
	{
		constexpr wchar_t NativeClass[] = L"Dcl.Native.Window";

		constexpr UINT CaptionAlignment(TTextAlignment Alignment)
		{
			return Alignment == TTextAlignment::Right ? DT_RIGHT : Alignment == TTextAlignment::Center ? DT_CENTER : DT_LEFT;
		}

		// Panel frame properties that classes with their own surface do not publish.
		constexpr std::array<std::string_view, 6> PanelFrameProperties{ "BevelOuter", "BevelInner", "BevelWidth", "ShowCaption", "Alignment",
			"VerticalAlignment" };
		constexpr UINT GridFocusMessage = WM_APP + 0x4E0;
		constexpr UINT WakeMessage = WM_APP + 0x4D1;
		constexpr UINT DpiCompletionMessage = WM_APP + 0x4D3;
		constexpr UINT_PTR SubclassId = 0xDC1;
		constexpr DWORD CommonControlClasses = ICC_ANIMATE_CLASS | ICC_COOL_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_TREEVIEW_CLASSES |
			ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_UPDOWN_CLASS | ICC_PROGRESS_CLASS | ICC_PAGESCROLLER_CLASS | ICC_DATE_CLASSES |
			ICC_INTERNET_CLASSES | ICC_HOTKEY_CLASS | ICC_USEREX_CLASSES | ICC_LINK_CLASS;
		std::atomic<unsigned> CommonControlCalls{ 0 };
		std::atomic<bool> CommonControlsSucceeded{ false };

		void EnsureCommonControls()
		{
			static const bool Initialized = []
			{
				const INITCOMMONCONTROLSEX Classes{ sizeof(Classes), CommonControlClasses };
				CommonControlCalls.fetch_add(1, std::memory_order_relaxed);
				const bool Result = InitCommonControlsEx(&Classes) != FALSE;
				CommonControlsSucceeded.store(Result, std::memory_order_release);
				return Result;
			}();
			if (!Initialized)
			{
				throw std::runtime_error("InitCommonControlsEx failed.");
			}
		}

		[[noreturn]] void NativeError(const char* Operation)
		{
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), Operation);
		}

		// Explorer runs at a lower integrity level than an elevated application.
		// Low-integrity processes cannot change these filters and do not need an exception for Explorer.
		bool AllowShellNotification(HWND Window, UINT Message)
		{
			return ChangeWindowMessageFilterEx(Window, Message, MSGFLT_ALLOW, nullptr) || GetLastError() == ERROR_ACCESS_DENIED;
		}

		[[noreturn]] void FatalNativeCleanup() noexcept
		{
			Detail::NativeCleanupFailure();
		}

		struct TWindowDc
		{
			const HWND Window;
			const HDC Value;

			explicit TWindowDc(HWND W, bool Whole = false)
				: Window(W)
				, Value(Whole ? GetWindowDC(W) : GetDC(W))
			{
				if (!Value)
					NativeError(Whole ? "GetWindowDC" : "GetDC");
			}

			// A nonclient print borrows the caller's DC.
			TWindowDc(HWND W, UINT Message, WPARAM Param)
				: Window(Message == WM_PRINT ? nullptr : W)
				, Value(Message == WM_PRINT ? reinterpret_cast<HDC>(Param) : GetWindowDC(W))
			{
				if (!Value)
					NativeError("Nonclient DC");
			}

			~TWindowDc() noexcept
			{
				if (Window && !ReleaseDC(Window, Value))
					FatalNativeCleanup();
			}

			TWindowDc(const TWindowDc&) = delete;
			TWindowDc& operator=(const TWindowDc&) = delete;
		};

		enum class TWindowClassKind : std::size_t
		{
			Control,
			Adornment,
			Splitter,
			Timer,
			TrayIcon,
			BalloonHint,
			PopupNotifier,
			DockGuide,
			DockSlide,
			RibbonPopup
		};

		struct TWindowClassRegistration
		{
			const wchar_t* Name;
			unsigned Leases = 0;
			HINSTANCE Module = nullptr;
			WNDPROC Procedure = nullptr;
		};

		std::mutex WindowClassMutex;
		std::array<TWindowClassRegistration, 10> WindowClasses{ { { NativeClass }, { L"Dcl.Native.DesignAdornment" },
			{ L"Dcl.Native.Splitter.Ghost" }, { L"Dcl.Native.Timer" }, { L"Dcl.Native.TrayIcon" }, { L"Dcl.Native.BalloonHint" },
			{ L"Dcl.Native.PopupNotifier" }, { L"Dcl.Native.DockGuide" }, { L"Dcl.Native.DockSlide" }, { L"Dcl.Native.RibbonPopup" } } };

		class TWindowClass final
		{
		public:
			TWindowClass(WNDPROC Procedure, TWindowClassKind Kind)
				: Registration_(WindowClasses[static_cast<std::size_t>(Kind)])
			{
				const std::lock_guard Lock(WindowClassMutex);
				if (!Registration_.Leases)
				{
					HMODULE Module;
					if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
							reinterpret_cast<LPCWSTR>(Procedure), &Module))
						NativeError("Window procedure module");
					WNDCLASSEXW Definition{};
					Definition.cbSize = sizeof(Definition);
					switch (Kind)
					{
						case TWindowClassKind::Control:
							Definition.style = CS_DBLCLKS;
							break;
						case TWindowClassKind::Adornment:
						case TWindowClassKind::Splitter:
						case TWindowClassKind::BalloonHint:
						case TWindowClassKind::PopupNotifier:
						case TWindowClassKind::DockSlide:
							Definition.style = CS_HREDRAW | CS_VREDRAW;
							break;
						default:
							break;
					}
					Definition.hInstance = Module;
					Definition.lpfnWndProc = Procedure;
					Definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
					if (!Definition.hCursor)
						NativeError("LoadCursorW");
					Definition.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
					Definition.lpszClassName = Registration_.Name;
					if (!RegisterClassExW(&Definition))
						NativeError("RegisterClassExW");
					Registration_.Module = Module;
					Registration_.Procedure = Procedure;
				}
				else if (Registration_.Procedure != Procedure)
				{
					throw std::logic_error("Native class procedure identity changed.");
				}
				++Registration_.Leases;
			}

			~TWindowClass() noexcept
			{
				Thread_.RequireCleanup();
				const std::lock_guard Lock(WindowClassMutex);
				if (!--Registration_.Leases)
				{
					if (!UnregisterClassW(Registration_.Name, Registration_.Module))
						FatalNativeCleanup();
					Registration_.Module = nullptr;
					Registration_.Procedure = nullptr;
				}
			}

			TWindowClass(const TWindowClass&) = delete;
			TWindowClass& operator=(const TWindowClass&) = delete;

			const wchar_t* Name() const noexcept
			{
				return Registration_.Name;
			}

			HINSTANCE Module() const noexcept
			{
				return Registration_.Module;
			}

		private:
			TWindowClassRegistration& Registration_;
			const Detail::TNativeThreadAffinity Thread_;
		};
	} // namespace

	namespace Detail
	{
		void EnsureOle(TUiContext& Ui)
		{
			if (Ui.ReleaseOle_)
				return;
			const auto Result = OleInitialize(nullptr);
			if (FAILED(Result))
				throw std::system_error(Result, std::system_category(), "OleInitialize");
			Ui.ReleaseOle_ = []() noexcept
			{
				OleUninitialize();
			};
		}

		TStartupObservation TStartupTestAccess::Observe()
		{
			const bool Succeeded = CommonControlsSucceeded.load(std::memory_order_acquire);
			const std::lock_guard Lock(WindowClassMutex);
			return { CommonControlCalls.load(std::memory_order_relaxed), CommonControlClasses, Succeeded,
				{ WindowClasses[0].Leases, WindowClasses[1].Leases, WindowClasses[2].Leases } };
		}
		struct TWidgetStamp;
		struct TNativeControlState;
		struct TDesignEpoch;
		bool DesignReadsHeld(const std::shared_ptr<TDesignAttachment>&);
		struct TNativeOwnerStamp;
		thread_local void (*NativeOwnerRetrieveHook)(HWND, UINT) = nullptr;
		thread_local std::exception_ptr NativeOwnerRetrieveFailure;
		struct TPopupStamp;
		struct TMenuState;

		struct TMDIMenu;

		struct TFormPresentation
		{
			TComponentRef<TForm> Root;
			std::shared_ptr<TFormAccess::TDpiTransition> Transition;
			std::uint64_t Generation = 0, NativeGeneration = 0;
			TFormAccess::TDpiTransition* Delivering = nullptr;
			std::size_t NotificationDepth = 0, FocusDepth = 0;
			TComponentRef<TWinControl> FocusToReveal;
			HWND MDIClient = nullptr, TaskbarOwner = nullptr;
			bool TaskbarReady = false;
			std::shared_ptr<TMDIMenu> MergedMenu;
			TComponentRef<TForm> DocumentFrame;
			TComponentRef<TWinControl> InitialFocus;
			bool ShowTitleBar = true;
			bool Showing = false, Shown = false, Active = false, Closing = false, Recreating = false;
			TEvent<> OnShow, OnShown, OnHide, OnActivate, OnDeactivate, OnClose;
			TEvent<TDpi, TDpi> OnBeforeDpiChange;
			std::optional<TDpi> AppliedDpi;

			explicit TFormPresentation(TForm& Form)
				: Root(Form)
				, OnShow(Form)
				, OnShown(Form)
				, OnHide(Form)
				, OnActivate(Form)
				, OnDeactivate(Form)
				, OnClose(Form)
				, OnBeforeDpiChange(Form)
			{
			}

			~TFormPresentation()
			{
				// The owner can predate a failed form window creation.
				if (TaskbarOwner)
					DestroyWindow(TaskbarOwner);
			}

			static void Notify(TEvent<>& Event)
			{
				if (Event.GetBindingKind() != TEventBindingKind::Empty)
					ApplicationCallback(
						[&]
						{
							Event.Invoke();
						});
			}

			struct TChange
			{
				bool& InProgress;
				bool Previous;

				explicit TChange(bool& Flag)
					: InProgress(Flag)
					, Previous(std::exchange(Flag, true))
				{
				}

				~TChange()
				{
					InProgress = Previous;
				}
			};
		};

		struct TFormEndpoint
		{
			TComponentRef<TForm> Self;
			std::weak_ptr<TNativeSession> Session;
			HWND Window = nullptr;
			std::uint64_t Generation = 0;
			std::uint64_t InputGeneration = 0;
			TPixelBounds PreparedBounds;
			bool UserGeometryActive = false, UserMoved = false, UserSized = false;
			bool NonRestored = false, RestoreGeometryPending = false;
			// Last focused child, including when minimize clears thread focus before deactivation.
			HWND FocusSave = nullptr;
			bool Activated = false;
			void (*DeferredWork)(TForm&) noexcept = nullptr;
			std::uint64_t DeferredWorkTurn = 0;

			explicit TFormEndpoint(TForm& Form)
				: Self(Form)
			{
			}
		};

		struct TEnableLease
		{
			std::shared_ptr<TFormEndpoint> Endpoint;
			HWND Window;
			std::uint64_t Generation;
			bool Disabled = false, LogicalEnabled = false;
		};

		struct TModalFrame
		{
			std::shared_ptr<TFormEndpoint> Dialog, Owner;
			HWND DialogWindow = nullptr, OwnerWindow = nullptr, Focus = nullptr;
			bool OwnerNativeEnabled = false, OwnerLogicalEnabled = false;
			std::uint64_t DialogGeneration = 0, OwnerGeneration = 0;
			TComponentRef<TWinControl> FocusControl;
			std::uint64_t FocusGeneration = 0;
			HWND FocusHandle = nullptr;
			std::vector<TComponentRef<TWinControl>> Inputs = std::vector<TComponentRef<TWinControl>>(0);
			std::optional<TModalResult> Result;
			std::vector<TEnableLease> Leases = std::vector<TEnableLease>(0);

			void PublishNativeWindow(HWND Window, void (&Cancel)(HWND, void*) noexcept, void* State) noexcept
			{
				NativeWindow_ = Window;
				CancelNative_ = Cancel;
				NativeState_ = State;
				if (DarkModeEnabled())
					ApplyWindowTreeColorMode(Window);
			}

			HWND NativeWindow() const noexcept
			{
				return NativeWindow_;
			}

			void ClearNativeWindow() noexcept
			{
				NativeWindow_ = nullptr;
				CancelNative_ = nullptr;
				NativeState_ = nullptr;
			}

			void CancelNativeWindow() noexcept
			{
				if (NativeWindow_)
					CancelNative_(NativeWindow_, NativeState_);
			}

		private:
			HWND NativeWindow_ = nullptr;
			void (*CancelNative_)(HWND, void*) noexcept = nullptr;
			void* NativeState_ = nullptr;
		};

		thread_local void (*NativeReportObserver)(std::exception_ptr, std::source_location) noexcept = nullptr;
		struct TMenuCommandRequest;

		struct TApplicationEventSource
		{
			std::vector<TComponentRef<TApplicationEvents>> Subscribers;
			bool* Cancellation = nullptr;
			unsigned Depth = 0;
			bool ExceptionPending = false;
			std::optional<bool> AppActive;
			bool AppMinimized = false;
			template<class Getter, class Invoke>
			void Dispatch(Getter, Invoke);
			template<class Getter, class Argument, class Current>
			bool Offer(Getter, Argument&, Current);
			void ObserveException(TNativeSession&) noexcept;
			template<class Getter>
			bool HasListener(Getter) const;
			template<class Getter, class... Args>
			void Publish(TNativeSession&, Getter, Args&...) noexcept;
			void Activation(TNativeSession&, bool);
			void WindowState(TNativeSession&, HWND);
			void SettingChange(TNativeSession&, UINT, LPCWSTR);
		};

		struct TSessionReadiness final : TComponentReadinessObserver
		{
			TSessionReadiness(TUiContext& Context, TNativeSession& Native)
				: TComponentReadinessObserver(Context)
				, Session(Native)
			{
			}

			void ReadinessChanged() noexcept override;
			TNativeSession& Session;
		};

		void CheckHintReadiness(TNativeSession&) noexcept;
		void StopIdleTimers(TNativeSession&) noexcept;
		void DetachProcesses(TNativeSession&) noexcept;
		void DispatchProcessWake(TNativeSession&, UINT_PTR, LPARAM);
		void CancelSessionHints(TNativeSession&) noexcept;
		void CancelAutomaticHint(TNativeSession&, const TControl&) noexcept;
		void RefreshNotifiers(TNativeSession&, TForm* Owner = nullptr, bool Realized = false);
		void WithdrawNotifiers(TNativeSession&, HWND Owner = nullptr) noexcept;

		struct TRichEditLibrary
		{
			HMODULE Module = nullptr;

			const wchar_t* WindowClass()
			{
				if (!Module)
				{
					Module = LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
					if (!Module)
						NativeError("Load Rich Edit");
				}
				return MSFTEDIT_CLASS;
			}

			~TRichEditLibrary()
			{
				if (Module)
					FreeLibrary(Module);
			}
		};
		struct TDragSession;

		struct TTransientHint
		{
			virtual bool Contains(const TControl&) const = 0;
			virtual bool Eligible() const = 0;
			virtual void Cancel() noexcept = 0;
		};

		struct TTaskbarClient
		{
			virtual void Refresh(TForm* Recreated) noexcept = 0;
			virtual void DpiChanged(TForm&) = 0;
		};

		struct TNotificationPopup
		{
			virtual void OwnerWithdrawn(HWND) noexcept = 0;
			virtual void OwnerChanged(TForm*, bool) = 0;
		};

		struct TDisplaySession
		{
			virtual ~TDisplaySession() = default;
			virtual void DisplayChanged(TWinControl&, HWND) = 0;
		};

		struct TFramePresentation
		{
			virtual bool IsMenu(const TControl&) const = 0;
			virtual bool MenuKey(TWinControl&, HWND, UINT, WPARAM, LPARAM) const = 0;
			virtual std::optional<LRESULT> Message(TForm&, HWND, UINT, WPARAM, LPARAM) const = 0;
			virtual void Refresh(TForm&) const = 0;
		};

		struct TMenuInteraction
		{
			virtual bool Route(TForm&, HWND, UINT, WPARAM, LPARAM) const = 0;
			virtual void ValidateParent(TControl&, TWinControl*) const = 0;
			virtual void ValidateMenu(TForm&) const = 0;
			virtual TWinControl* FindMenu(TForm&, bool IncludeHiddenDocumentMenu) const = 0;
		};

		struct TScreenTipText
		{
			std::wstring Title, Body;
		};

		struct TScreenTipProvider
		{
			virtual std::optional<TScreenTipText> ScreenTip(TControl&) const = 0;

			void Attach(TUiContext& Context) const noexcept
			{
				Context.ScreenTips_ = this;
			}

			static std::optional<TScreenTipText> Resolve(TControl& Target)
			{
				const auto* Provider = Target.GetContext().ScreenTips_;
				return Provider ? Provider->ScreenTip(Target) : std::nullopt;
			}
		};

		// Only Run and ShowModal own an exception queue. A nested modal loop
		// leaves the pending errors of the suspended dispatch with its caller.
		struct TExceptionLoop
		{
			TExceptionLoop*& Current;
			TExceptionLoop* Outer;
			std::vector<std::exception_ptr> Pending;
			bool IdleFailed = false;

			explicit TExceptionLoop(TExceptionLoop*& Loop)
				: Current(Loop)
				, Outer(std::exchange(Current, this))
			{
			}

			~TExceptionLoop()
			{
				Current = Outer;
			}
		};

		struct TNativeSession
		{
			const TMenuInteraction* Menus = nullptr;
			HWND ReverseTabTarget = nullptr;
			TScreen Screen{ *this };
			TClipboard Clipboard{ *this };
			HWND MessageWindow();
			void ColorModeChanged(UINT Message = ColorChangeMessage());
			void ApplyColorWindows(bool Refresh);
			unsigned long long ColorRevision = ApplicationColorRevision();
			bool ApplyingColors = false;
			HCURSOR CursorBeforeOverride = nullptr;
			TCursor ScreenCursor = TCursor::Default;
			std::optional<std::wstring> ApplicationTitle;
			bool HintShortCuts = true;
			int HintPause = 500, HintHidePause = 2500, HintShortPause = 0;
			TComponentRef<TForm> MenuHintOwner;
			std::vector<TComponentRef<TStatusBar>> StatusBars;
			TComponentPtr<TComponent> ApplicationEventSender;
			std::optional<TEvent<>> OnHint, OnColorModeChanged;
			std::optional<TEvent<std::wstring&, bool&>> OnShowHint;
			std::wstring Hint, ShortHint;
			TComponentRef<TControl> HintTarget;
			HWND HintSource = nullptr, HintWindow = nullptr;
			UINT_PTR HintTimer = 0;
			POINT HintPoint{};
			TComponentRef<TWinControl> HintInput;
			std::optional<TControlHint> HintArea;
			std::uint64_t HintRevision = 0;
			int HintDelay = 0;
			enum class THintPhase
			{
				Waiting,
				Suppressed,
				Visible,
				Native
			};
			THintPhase HintPhase = THintPhase::Waiting;
			bool HintActive = false;
			std::shared_ptr<TDragSession> Drag;
			std::weak_ptr<TDropTracking> ActiveDrop;
			std::optional<TPixelPoint> MouseScreenPosition;
			TRichEditLibrary RichEditLibrary;
			std::optional<TSessionReadiness> Readiness;

			void ObserveReadiness()
			{
				if (!Readiness)
					Readiness.emplace(Context, *this);
			}

			static std::shared_ptr<TNativeSession> Acquire(TUiContext&);
			TApplicationEventSource ApplicationEvents;
			TNativeFontPool Fonts;
			TNativeColorPool Colors;
			TNativeThemePool Themes;
			TDarkPartTheme DarkButtons{ Themes, L"DarkMode_Explorer::Button" };
			TDarkPartTheme DarkScrollBars{ Themes, L"DarkMode_Explorer::ScrollBar" };
			TNativeColorConsumer* ColorConsumers = nullptr;
			std::unordered_map<HWND, TWinControl*> SubclassedWindows;
			std::vector<std::weak_ptr<TFormPresentation>> Presentations;
			const TWindowClass WindowClass;
			std::array<std::optional<TWindowClass>, 9> AuxiliaryWindowClasses;
			TComponentRef<TWinControl> DockSlideSite;
			std::unique_ptr<TDisplaySession> Displays;
			const TFramePresentation* FramePresentation = nullptr;
			std::vector<TTransientHint*> ActiveHints;
			std::vector<TNotificationPopup*> Notifiers;
			std::vector<TTaskbarClient*> Taskbars;
			bool InIdleEpisode = false;
			std::unique_ptr<TIdleTimerService> IdleTimers;
			std::unique_ptr<TTimerService> Timers;
			std::unordered_map<UINT_PTR, TAsyncProcessState*> ProcessRuns;
			std::unique_ptr<TTrayIconService> TrayIcons;
			TUiContext& Context;
			const DWORD ThreadId = GetCurrentThreadId();
			TComponentId RunningId = 0;
			TPumpFrame* PumpFrames = nullptr;
			std::uint64_t PumpRevision = 0;
			std::vector<std::weak_ptr<TFormEndpoint>> Forms = std::vector<std::weak_ptr<TFormEndpoint>>(0);
			std::vector<std::shared_ptr<TModalFrame>> Modals = std::vector<std::shared_ptr<TModalFrame>>(0);
			std::vector<std::weak_ptr<TMenuState>> ContextMenus = std::vector<std::weak_ptr<TMenuState>>(0);
			const TPopupStamp* PendingPopup = nullptr;
			const MSG* PendingPopupMessage = nullptr;
			const TMenuCommandRequest* PendingMenuCommand = nullptr;
			const MSG* PendingMenuMessage = nullptr;
			unsigned FileDialogDepth = 0;
			bool Stopped = false;
			bool EndingSession = false;
			bool ReportingException = false;
			TExceptionLoop* Exceptions = nullptr;
			std::exception_ptr Error;
			void HandleExceptions(HWND Owner) noexcept;
			TDeferredFailureEvent DeferredFailure;
			std::optional<TDeferredFailure> LastDeferredFailure;
			std::array<std::optional<TDeferredFailure>, 11> PendingDeferred{};
			bool DeliveringDeferred = false;
			unsigned DeferredRecoveryDepth = 0, DeferredRetirementDepth = 0;
			std::uint64_t DeferredTurn = 0, DeferredNextTurn = 0, WakePosts = 0;
			bool (*DeferredRecoveryMessage)(HWND, UINT) noexcept = nullptr;
			void ReportDeferred(std::exception_ptr, TDeferredFailureSource) noexcept;
			void DeliverDeferred() noexcept;
			std::weak_ptr<TDesignAttachment> Design;
			std::vector<TComponentRef<TWinControl>> InputControls;
			TCommandViewSnapshot SingleCommandViews;
			std::vector<std::weak_ptr<TWidgetState>> Widgets = std::vector<std::weak_ptr<TWidgetState>>(0);
			std::shared_ptr<TNativeAccessibilityQueue> AccessibilityCommands;
			std::vector<std::weak_ptr<TNativeControlState>> Layouts = std::vector<std::weak_ptr<TNativeControlState>>(0);
			bool LayoutDraining = false;
			unsigned LayoutBatchDepth = 0;
			unsigned RealizeDepth = 0;
			const std::vector<TWidgetStamp>* PendingWidgets = nullptr;
			const MSG* PendingMessage = nullptr;
			const std::vector<TControlMouseStamp>* PendingMouse = nullptr;
			const std::shared_ptr<TDesignEpoch>* PendingDesign = nullptr;
			const MSG* PendingDesignMessage = nullptr;
			std::vector<std::weak_ptr<TNativeControlOwner>> NativeOwners;
			const std::vector<TNativeOwnerStamp>* PendingBars = nullptr;
			const MSG* PendingBarMessage = nullptr;
			TNativeDisconnectionBackend AccessibilityDisconnection;

			~TNativeSession()
			{
				if (HintWindow)
					DestroyWindow(HintWindow);
				DetachColorModeSession();
			}

			TNativeSession(TUiContext& Value, WNDPROC Procedure)
				: WindowClass(Procedure, TWindowClassKind::Control)
				, Context(Value)
				, DeferredFailure(Value)
				, AccessibilityDisconnection(Value)
			{
				AttachColorModeSession();
			}

			const TWindowClass& AuxiliaryWindowClass(WNDPROC Procedure, TWindowClassKind Kind)
			{
				// A class must outlive WM_NCDESTROY, not merely its window procedure.
				// The native session owns every custom registration until its windows close.
				auto& Class = AuxiliaryWindowClasses[static_cast<std::size_t>(Kind) - 1];
				if (!Class)
					Class.emplace(Procedure, Kind);
				return *Class;
			}

			void Wake() noexcept
			{
				if (DeferredRecoveryDepth && DeferredRetirementDepth && !Stopped && !Error)
					return;
				if ((RunningId || !Modals.empty()) && !PostThreadMessageW(ThreadId, WakeMessage, 0, 0))
				{
					FatalNativeCleanup();
				}
				if (RunningId || !Modals.empty())
					++WakePosts;
			}

			void Terminate() noexcept
			{
				if (std::exchange(Stopped, true))
					return;
				DetachProcesses(*this);
				StopIdleTimers(*this);
				CancelSessionHints(*this);
				WithdrawNotifiers(*this);
				Wake();
			}

			void Stop(TComponentId Id) noexcept
			{
				if (RunningId == Id)
					Terminate();
			}

			void ReportFatal(std::exception_ptr Value, std::source_location Site = std::source_location::current()) noexcept
			{
				if (NativeReportObserver)
					NativeReportObserver(Value, Site);
				if (!Error)
				{
					Error = Value;
					ApplicationEvents.ExceptionPending = ApplicationEvents.Depth && !ReportingException && !EndingSession;
				}
				OutputDebugStringW(L"DCL: terminal callback failure; inspect TApplication::GetLastException.\n");
				Terminate();
			}

			bool CanContinue() const noexcept
			{
				return Exceptions && !Context.StopOnException_;
			}

			bool AutomaticRecovery() const
			{
				// A deferred listener owns recovery. Unhandled failures instead
				// wait for the next source change or an explicit projection.
				return !CanContinue() || DeferredFailure.Acquire();
			}

			void Report(std::exception_ptr Value, std::source_location Site = std::source_location::current()) noexcept
			{
				if (!ReportingException && !CanContinue())
					return ReportFatal(Value, Site);
				if (NativeReportObserver)
					NativeReportObserver(Value, Site);
				if (ReportingException || Error || EndingSession)
				{
					OutputDebugStringW(L"DCL: callback failed while reporting an exception or shutting down.\n");
					return;
				}
				try
				{
					Exceptions->Pending.push_back(Value);
					if (Exceptions->Pending.size() == 1)
						Wake();
				}
				catch (...)
				{
					ReportFatal(Value, Site);
				}
			}
		};
	} // namespace Detail

	namespace Detail
	{
		void WithdrawNotifiers(TNativeSession& Session, HWND Owner) noexcept
		{
			for (auto* Popup : Session.Notifiers)
				Popup->OwnerWithdrawn(Owner);
		}

		void RefreshNotifiers(TNativeSession& Session, TForm* Owner, bool Realized)
		{
			for (auto* Popup : Session.Notifiers)
				Popup->OwnerChanged(Owner, Realized);
		}
	}

#include "deferred_failure.inc"

	namespace Detail
	{
		bool TNativeAccessibilityAccess::Ready(const TWinControl& C)
		{
			C.GetContext().CheckThread();
			return C.IsReady() && !C.IsLoading() && C.NativePublished_ && C.Handle_ && !DesignReadsHeld(C.Design_);
		}

		std::uint64_t TNativeAccessibilityAccess::Generation(const TWinControl& C)
		{
			C.GetContext().CheckThread();
			return C.NativeGeneration_;
		}

		std::weak_ptr<TNativeSession> TNativeAccessibilityAccess::Session(const TWinControl& C)
		{
			C.GetContext().CheckThread();
			return C.Session_;
		}

		void TNativeAccessibilityAccess::Report(const std::weak_ptr<TNativeSession>& S, std::exception_ptr Error) noexcept
		{
			if (const auto Session = S.lock())
				Session->ReportDeferred(std::move(Error), TDeferredFailureSource::ControlViews);
		}
	}

	namespace
	{
		thread_local std::vector<std::weak_ptr<Detail::TNativeSession>> NativeSessions(0);

		std::shared_ptr<Detail::TNativeSession> ExistingSession(TUiContext& Context)
		{
			for (const auto& Weak : NativeSessions)
				if (auto Session = Weak.lock(); Session && &Session->Context == &Context)
					return Session;
			return {};
		}
	} // namespace

	std::shared_ptr<Detail::TNativeSession> Detail::TNativeSession::Acquire(TUiContext& Ui)
	{
		Ui.CheckThread();
		Detail::EnsureOle(Ui);
		EnsureCommonControls();

		for (auto Position = NativeSessions.begin(); Position != NativeSessions.end();)
		{
			if (auto Existing = Position->lock())
			{
				if (&Existing->Context == &Ui)
				{
					return Existing;
				}
				++Position;
			}
			else
			{
				Position = NativeSessions.erase(Position);
			}
		}
		auto Result = std::make_shared<Detail::TNativeSession>(Ui, &TWinControl::WindowProcedure);
		NativeSessions.push_back(Result);
		return Result;
	}

	namespace Detail
	{
		std::shared_ptr<TNativeSession> TNativeAccessibilityAccess::SessionForContext(TUiContext& C) noexcept
		{
			return ExistingSession(C);
		}

		void TNativeDisconnectionBackend::DisconnectSubtree(TComponent& C) noexcept
		{
			TNativeAccessibilityAccess::DisconnectSubtree(C, Identity());
		}
	}

	namespace Detail
	{
		struct TChildPlacement
		{
			TStackHorizontalPosition Horizontal = TStackHorizontalPosition::Default;
			TStackVerticalPosition Vertical = TStackVerticalPosition::Default;
			TLogicalPoint BandPosition{ -1, -1 };
			std::optional<TGridCell> Cell;
			std::optional<TGridTracks> Columns, Rows;
		};

		// A fixed owner-draw child may request measurement during native creation, before the child subclass exists.
		struct TPendingItemMeasure
		{
			inline static thread_local TPendingItemMeasure* Active = nullptr;
			TPendingItemMeasure* Previous;
			TComponentRef<TWinControl> Source;
			HWND Parent;
			UINT Id;

			TPendingItemMeasure(TWinControl& C, HWND ParentWindow, UINT ControlId)
				: Previous(Active)
				, Source(C)
				, Parent(ParentWindow)
				, Id(ControlId)
			{
				Active = this;
			}

			~TPendingItemMeasure()
			{
				Active = Previous;
			}
		};

		struct TWindowMessage
		{
			HWND Window;
			UINT Id;
			WPARAM WParam;
			LPARAM LParam;
			bool Subclass;
			bool Defaulted = false;
			bool DesignHandled = false;
		};
	}

#include "collection_access.hpp"
#include "design_construction.inc"

	namespace Detail
	{
		struct TMenuPresentation
		{
			TComponentRef<TAction> Action;
			std::wstring_view Caption;
			bool Enabled, Checked, Available;
			std::wstring Shortcut;
		};

		TMenuPresentation DesignMenuPresentation(TMenuItem&);

		TMenuImageRequest MenuImageRequest(TComponentRef<TImageList> Images, TMenuItem& Item, const TMenuPresentation& View)
		{
			TMenuImageRequest Request;
			if (View.Action.GetIdentity())
			{
				if (!View.Available || !View.Action)
					return {};
				Request.Action = View.Action;
				auto List = View.Action.Get()->GetActionList();
				if (List)
					Request.Images = List.Get()->GetImages();
				Request.Index = View.Action.Get()->GetImageIndex();
			}
			else
			{
				Request.Index = Item.GetLocalImageIndex();
				if (Request.Index < 0)
					return {};
				Request.Images = Images;
			}
			Request.Disabled = !View.Enabled;
			if (View.Checked)
				Request.Frame = SystemColor(COLOR_HIGHLIGHT);
			return Request;
		}
	}

#include "timer.inc"
#include "ui_dispatcher.inc"
#include "idle_timer.inc"
	DCL_BEGIN_COLD_CODE
#include "idle_timer_metadata.inc"
	DCL_END_COLD_CODE
#include "application_events.inc"
#include "prepared_stored_field.inc"
#include "stored_reference.inc"
	DCL_BEGIN_COLD_CODE
#include "html_help_metadata.inc"
	DCL_END_COLD_CODE
#include "application_properties.inc"
#include "html_help.inc"
#include "design_menu.inc"
#include "design_surface.inc"
#include "design_popup.inc"
#include "accessibility_authored.inc"
	DCL_BEGIN_COLD_CODE
#include "layout_metadata.inc"
	DCL_END_COLD_CODE
#include "shell_widgets.inc"
#include "checked_list.inc"
#include "async_process.inc"
#include "control_input.inc"
#include "action_consumer_link.inc"
#include "string_list_lines.inc"
#include "command_root.hpp"
#include "button_content_state.inc"
#include "image_membership.hpp"
#include "button_access.inc"
#include "popup_access.hpp"
#include "popup_graph.inc"
#include "png_images.inc"
#include "image_state.inc"
#include "image_membership.inc"
#include "bound_images.inc"

#include "dock_palette.inc"
#include "commands.inc"
#include "command_root.inc"
#include "bars.inc"
#include "image_lists.inc"
#include "image_sources.inc"
#include "image_mutations.inc"
#include "image_views.inc"
#include "image_menu_views.inc"
	DCL_BEGIN_COLD_CODE
#include "image_metadata.inc"
	DCL_END_COLD_CODE
#include "image_references.inc"
#include "native_control_owner.inc"
#include "bar_components.inc"
#include "toolbar_presentation.inc"
#include "dock_state.inc"
#include "ribbon_access.hpp"
#include "layout.inc"
#include "window_annotations.inc"
#include "layout_panels.inc"
#include "grid_panel.inc"
#include "bar_native_owner.inc"
#include "bar_native_layout.inc"
#include "status_property_writes.inc"
#include "text_scroll.inc"
#include "button_modal_result.inc"
#include "bit_button_kind.inc"
#include "button_presentation.inc"
#include "bar_command_owner.inc"
#include "button_command_owner.inc"
#include "command_view_consumers.inc"
#include "action_property_writes.inc"
#include "button_property_writes.inc"
#include "menu_property_writes.inc"
#include "design_presentation.inc"
#include "custom_controls.inc"
#include "paint_canvas.inc"
#include "graphic_controls.inc"
#include "graphic_shape_image.inc"
#include "button_content_paint.inc"
#include "tray_icon.inc"
#include "taskbar.inc"
	DCL_BEGIN_COLD_CODE
#include "tray_icon_metadata.inc"
#include "taskbar_metadata.inc"
	DCL_END_COLD_CODE
#include "graphic_composition.inc"
#include "graphic_input.inc"
#include "splitters.inc"
#include "file_dialog_configuration.inc"
	DCL_BEGIN_COLD_CODE
#include "file_dialogs.inc"
	DCL_END_COLD_CODE
#include "tree.inc"
#include "combo.inc"
#include "pages.inc"
#include "drag_data.inc"
#include "drop_target.inc"
#include "ole_drop.inc"
#include "list_view.inc"
#include "image_control_presentations.inc"
#include "popup_access.inc"
#include "bar_popup_owner.inc"
#include "toolbar_property_writes.inc"
#include "form_command_property_writes.inc"
#include "action_images_property_write.inc"
#include "bar_image_stamp.inc"
#include "bar_image_owner.inc"
#include "image_property_writes.inc"
#include "image_source_publication.inc"
#include "image_source_controls.inc"
#include "virtual_grid_images.inc"
#include "button_content_writes.inc"
#include "popup_text.inc"
#include "balloon_hint.inc"
#include "popup_notifier.inc"
	DCL_BEGIN_COLD_CODE
#include "popup_notifier_metadata.inc"
#include "balloon_hint_metadata.inc"
	DCL_END_COLD_CODE
#include "image_remap.inc"
#include "pump_storage.inc"
#include "speed_button.inc"
#include "deferred_recovery.inc"
#include "form_mnemonics.inc"
#include "owned_forms.inc"

	namespace Detail
	{
		static bool PresentationTreeConstructed(const TControl& Control)
		{
			for (auto* C = &Control; C; C = C->GetParent())
			{
				if (!C->IsConstructionComplete())
					return false;
			}
			return true;
		}
	}

#include "native_font_controls.inc"
#include "native_theme_controls.inc"
#include "native_content_colors.inc"
#include "checked_list_native.inc"
#include "scrolling_controls.inc"
#include "scrolling_view.inc"
#include "scrolling_messages.inc"
#include "scrolling_accessibility.inc"
#include "owned_forms_dpi.inc"

	namespace Detail
	{
		std::span<const TAccessiblePartId> TListBoxAccessibilityAccess::Parts(const TListBox& C)
		{
			return TWidgetAccess::State(C)->ItemParts;
		}

		void TListBoxAccessibilityAccess::SelectCurrent(TListBox& C, std::optional<std::size_t> Index)
		{
			TWidgetAccess::SelectListInput(C, SingletonListIndex(Index));
		}

		void TListBoxAccessibilityAccess::SelectCurrent(TListBox& C, const TIndexSet& Indices)
		{
			TWidgetAccess::SelectListInput(C, Indices);
		}

		void TListBoxAccessibilityAccess::FocusCurrent(TListBox& C, std::size_t Index)
		{
			TWidgetAccess::FocusListInput(C, Index);
		}

		void TListBoxAccessibilityAccess::ScrollTop(TListBox& C, int Index)
		{
			TWidgetAccess::ScrollListInput(C, Index);
		}
	}

#include "accessibility_native_commands.inc"
#include "image_notifications.inc"
	DCL_BEGIN_COLD_CODE
#include "question_dialog.inc"
#include "string_list_dialog.inc"
#include "font_dialog.inc"
#include "color_dialog.inc"
#include "paint_style_dialog.inc"
#include "accessibility_text_dialog.inc"
#include "civil_dialog.inc"
#include "checked_items_dialog.inc"
#include "combo_ex_dialog.inc"
#include "grid_collection_dialog.inc"
#include "grid_cells_dialog.inc"
#include "grid_records_dialog.inc"
#include "image_list_dialog.inc"
#include "status_bar_panels_dialog.inc"
#include "file_filters_dialog.inc"
#include "list_data_dialog.inc"
	DCL_END_COLD_CODE
#include "control_property_writes.inc"
#include "shared_controls.inc"
#include "touch.inc"
#include "check_controls.inc"
#include "edit_components.inc"
#include "spin_edits.inc"
#include "ip_address.inc"
#include "path_suggestions.inc"
#include "edit_native.inc"
#include "path_edit.inc"
	DCL_BEGIN_COLD_CODE
#include "edit_metadata.inc"
#include "edit_descriptors.inc"
#include "modern_metadata.inc"
	DCL_END_COLD_CODE
#include "split_container.inc"
#include "modern_components.inc"
#include "modern_behavior.inc"
#include "relative_panel.inc"
#include "stack_panel.inc"
#include "cards.inc"
#include "number_box.inc"
#include "color_lists.inc"
#include "combo_ex.inc"
	DCL_BEGIN_COLD_CODE
#include "picker_metadata.inc"
	DCL_END_COLD_CODE
#include "tabs.inc"
	DCL_BEGIN_COLD_CODE
#include "tab_metadata.inc"
	DCL_END_COLD_CODE
#include "category_panels.inc"
#include "band_controls.inc"
#include "header_control.inc"
#include "media_controls.inc"
#include "button_list.inc"
#include "action_bands.inc"
#include "ribbon.inc"
#include "docking.inc"
#include "dock_tiles.inc"
#include "toolbar_drawing.inc"
#include "search_frame.inc"
#include "dock_autohide.inc"
#include "dock_guides.inc"
#include "drag_input.inc"
	DCL_BEGIN_COLD_CODE
#include "dock_metadata.inc"
	DCL_END_COLD_CODE
#include "dock_layout.inc"
#include "text_controls.inc"
	DCL_BEGIN_COLD_CODE
#include "text_controls_metadata.inc"
	DCL_END_COLD_CODE
#include "check_group.inc"
#include "range_state.inc"
#include "range_native.inc"
#include "range_property_writes.inc"
#include "range_components.inc"
#include "civil_native.inc"
#include "date_picker_state.inc"
#include "date_picker_native.inc"
#include "date_picker_writes.inc"
#include "date_picker_component.inc"
#include "month_calendar_state.inc"
#include "month_calendar_native.inc"
#include "month_calendar_writes.inc"
#include "month_calendar_component.inc"
#include "picker_format.inc"
#include "picker_components.inc"
	DCL_BEGIN_COLD_CODE
#include "modern_picker_metadata.inc"
#include "picker_descriptors.inc"
	DCL_END_COLD_CODE
#include "calendar_view.inc"
#include "picker_popup.inc"
#include "outline.inc"
#include "classic_header.inc"
#include "classic_notebook.inc"
#include "file_controls.inc"
	DCL_BEGIN_COLD_CODE
#include "file_controls_metadata.inc"
	DCL_END_COLD_CODE
#include "sample_paint.inc"
#include "sample_spin.inc"
#include "sample_calendar.inc"
#include "design_commands.inc"
#include "sample_directories.inc"
#include "sample_properties.inc"
	DCL_BEGIN_COLD_CODE
#include "sample_metadata.inc"
#include "sample_descriptors.inc"
	DCL_END_COLD_CODE
#include "gesture_views.inc"
#include "touch_keyboard.inc"
	DCL_BEGIN_COLD_CODE
#include "gesture_control_metadata.inc"
	DCL_END_COLD_CODE

#include "pager_controls.inc"

	void TControl::ValidateCaption(std::wstring_view Value)
	{
		if (Value.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
		{
			throw std::length_error("Caption exceeds the native text length range.");
		}
		for (std::size_t Index = 0; Index < Value.size(); ++Index)
		{
			const auto Character = static_cast<unsigned>(Value[Index]);
			if (Character == 0)
			{
				throw std::invalid_argument("Caption cannot contain embedded NUL.");
			}
			if (Character >= 0xD800 && Character <= 0xDBFF)
			{
				if (++Index == Value.size() || Value[Index] < 0xDC00 || Value[Index] > 0xDFFF)
				{
					throw std::invalid_argument("Caption must contain valid UTF-16.");
				}
			}
			else if (Character >= 0xDC00 && Character <= 0xDFFF)
			{
				throw std::invalid_argument("Caption must contain valid UTF-16.");
			}
		}
	}

	void TControl::ValidateGeometry(const TControlGeometry& Value)
	{
		Detail::ValidateControlGeometryValue(Value);
	}

	void TControl::ValidateSize(int Value)
	{
		if (Value < 0)
		{
			throw std::out_of_range("Control size cannot be negative.");
		}
	}

	TControl::TControl(TConstructionKey Key)
		: TComponent(Key)
		, Touch_(*this)
		, Input_(std::make_unique<Detail::TControlInputState>(*this))
		, Docking_(std::make_unique<Detail::TDockingState>(*this))
		, Geometry_(TChildGeometry{ { 0, 0 }, 80, 24 })
	{
	}

	TControl::~TControl() noexcept
	{
		// Also runs when a derived constructor throws after inserting its Parent link.
		DetachVisualParent();
	}

	void TControl::DetachVisualParent() noexcept
	{
		if (Parent_)
		{
			TRelativePanel::Detach(*this, Parent_, nullptr);
			std::erase(Parent_->NativeState_->TabList, this);
			auto& Siblings = Parent_->Controls_;
			Siblings.erase(std::find(Siblings.begin(), Siblings.end(), this));
			auto* Old = Parent_;
			Parent_ = nullptr;
			ParentRelation_ = TParentRelation::Ordinary;
			try
			{
				if (Docking_->AllowDrop && Old->IsReady())
					Detail::TDropTracking::Sync(*Old);
				Detail::TGraphicAccess::ParentChanged(*this, Old);
				if (Old->IsReady())
				{
					RefreshTabGroup(Old);
					Detail::TLayoutAccess::Request(*Old);
				}
			}
			catch (...)
			{
				Old->Session_->Report(std::current_exception());
			}
		}
	}

	void TControl::PrepareControlDisposal() noexcept
	{
	}

	void TControl::PrepareDisposal() noexcept
	{
		Detail::TControlInputAccess::Retire(*this);
		Detail::CancelTargetHints(*this);
		if (auto* Dock = Detail::TDockProjection::Get(*this))
			Dock->Disposing(*this);
		if (Parent_)
			Parent_->ChildDetached(*this);
		Detail::TRangeAccess::Disposing(*this);
		if (auto* View = Detail::TChildViewport::Get(Parent_))
			View->Disposing(*this);
		Detail::TPopupAccess::ConsumerDisposed(*this);
		PrepareControlDisposal();
		DetachVisualParent();
	}

	std::wstring_view TControl::GetCaption() const
	{
		GetContext().CheckThread();
		return EffectiveCaption();
	}

	const std::wstring& TControl::EffectiveCaption() const
	{
		return Caption_;
	}

	bool TControl::EffectiveEnabled() const
	{
		return Enabled_;
	}

	bool TControl::HasActionPresentation() const
	{
		return false;
	}

	std::wstring_view TControl::GetLocalCaption() const
	{
		GetContext().CheckThread();
		return Caption_;
	}

	bool TControl::GetLocalEnabled() const
	{
		GetContext().CheckThread();
		return Enabled_;
	}

	TControlGeometry TControl::GetGeometry() const
	{
		GetContext().CheckThread();
		return Geometry_;
	}

	std::optional<TPixelBounds> TControl::GetNativeBounds() const
	{
		GetContext().CheckThread();
		const auto* Native = WindowControl();
		if (!Native)
			return Detail::TGraphicAccess::Bounds(*this);
		if (!Native->Handle_)
			return {};
		Detail::RequirePerMonitorV2Host();
		RECT Rectangle{};
		if (!GetWindowRect(Native->Handle_, &Rectangle))
			NativeError("Native pixel bounds");
		if (GetWindowLongPtrW(Native->Handle_, GWL_STYLE) & WS_CHILD)
		{
			SetLastError(0);
			if (!MapWindowPoints(HWND_DESKTOP, ::GetParent(Native->Handle_), reinterpret_cast<POINT*>(&Rectangle), 2) && GetLastError())
				NativeError("Native parent pixel bounds");
		}
		const auto PixelWidth = static_cast<std::int64_t>(Rectangle.right) - Rectangle.left;
		const auto PixelHeight = static_cast<std::int64_t>(Rectangle.bottom) - Rectangle.top;
		if (PixelWidth < 0 || PixelHeight < 0 || PixelWidth > INT_MAX || PixelHeight > INT_MAX)
			throw std::out_of_range("Native bounds exceed the integer geometry range.");
		return TPixelBounds{ Rectangle.left, Rectangle.top, static_cast<int>(PixelWidth), static_cast<int>(PixelHeight) };
	}

	std::optional<TPixelBounds> Detail::TControlAccess::MeasureViewPixels(const TControl& Control, const TWinControl& Surface, bool Client)
	{
		Control.GetContext().CheckThread();
		Surface.GetContext().CheckThread();
		const auto* Native = Control.WindowControl();
		const auto* Transport = Native ? Native : Control.Parent_;
		if (!Transport)
			return {};
		const auto Window = Transport->Handle_, Canvas = Surface.Handle_;
		if (!Window || !Canvas)
			return {};
		const auto Generation = Transport->NativeGeneration_, CanvasGeneration = Surface.NativeGeneration_, Parent = Control.ParentRevision_;
		const auto Dpi = Surface.GetWindowDpi();
		if (!Dpi)
			return {};
		TPixelBounds Bounds;
		HWND From = Window;
		if (Client && Native)
		{
			RECT R{};
			if (!GetClientRect(Window, &R))
				NativeError("Measure Design client pixels");
			Bounds = { R.left, R.top, R.right - R.left, R.bottom - R.top };
		}
		else
		{
			const auto Actual = Control.GetNativeBounds();
			if (!Actual)
				return {};
			Bounds = *Actual;
			if (Native)
				From = (GetWindowLongPtrW(Window, GWL_STYLE) & WS_CHILD) ? ::GetParent(Window) : HWND_DESKTOP;
		}
		POINT Origin{ Bounds.Left, Bounds.Top };
		SetLastError(0);
		if (!MapWindowPoints(From, Canvas, &Origin, 1) && GetLastError())
			NativeError("Measure Design view pixels");
		if (Transport->Handle_ != Window || Surface.Handle_ != Canvas || Control.ParentRevision_ != Parent ||
			Transport->NativeGeneration_ != Generation || Surface.NativeGeneration_ != CanvasGeneration || Surface.GetWindowDpi() != Dpi)
			return {};
		Bounds.Left = Origin.x;
		Bounds.Top = Origin.y;
		return Bounds;
	}

	bool TControl::GetVisible() const
	{
		GetContext().CheckThread();
		return Visible_;
	}

	bool TControl::GetEnabled() const
	{
		GetContext().CheckThread();
		return EffectiveEnabled() && Detail::TControlAccess::ParentsEnabled(*this);
	}

	TWinControl* TControl::GetParent() const
	{
		GetContext().CheckThread();
		return Parent_;
	}

	void TControl::SynchronizeNativePixelBounds(TPixelBounds Value) noexcept
	{
		NativeBounds_ = Value;
	}

	void Detail::TControlAccess::SetViewPixelBounds(TWinControl& Control, TPixelBounds Bounds)
	{
		ValidatePixelBounds(Bounds);
		const TComponentRef<TWinControl> Self(Control);
		Control.ApplyNativePixelBounds(Bounds);
		if (Self && Control.Handle_)
			Control.NativeBounds_ = *Control.GetNativeBounds();
	}

	void TControl::SetCaption(std::wstring_view Value)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (HasActionPresentation())
			throw std::logic_error("Caption is supplied by the linked Action.");
		SetLocalCaption(Value);
	}

	void TControl::SetLocalCaption(std::wstring_view Value)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		ValidateCaption(Value);
		if (HasActionPresentation())
		{
			std::wstring Prepared(Value);
			if (CaptionRevision_ == UINT64_MAX)
				throw std::overflow_error("Control caption revision exhausted.");
			Detail::TControlAccess::AdvanceCaption(*this);
			Detail::TControlAccess::PublishCaption(*this, Prepared);
			return;
		}
		WriteLocalCaption(Value);
	}

	void TControl::WriteLocalCaption(std::wstring_view Value)
	{
		const auto Work = [&]
		{
			std::wstring Prepared(Value);
			if (CaptionRevision_ == UINT64_MAX)
				throw std::overflow_error("Control caption revision exhausted.");
			Detail::TAccessiblePublicationBatch Accessibility(GetContext());
			auto* Native = WindowControl();
			const auto PreviousCaptionKey = Native ? Detail::TFormMnemonicAccess::CaptionKey(*Native) : 0;
			const auto Revision = Detail::TControlAccess::AdvanceCaption(*this);
			const bool WasReady = IsReady();
			TComponentRef<TControl> Self(*this);
			ApplyCaption(Prepared);
			if (WasReady && !Self)
			{
				throw std::logic_error("Control disposed during caption update.");
			}
			CheckMutable();
			if (CaptionRevision_ != Revision)
				return;
			const bool Changed = Caption_ != Prepared;
			Detail::TControlAccess::PublishCaption(*this, Prepared);
			if (const auto* Dock = Detail::TDockProjection::Get(*this); Dock && Changed)
				Dock->CaptionChanged(*this);
			if (Changed)
				Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			if (Native && PreviousCaptionKey != Detail::TFormMnemonicAccess::CaptionKey(*Native))
				Detail::NativeAccessibleDialogChanged(*this);
		};
		if (auto* Button = Detail::TButtonAccess::LocalTarget(*this))
			Detail::TButtonAccess::LocalPublication(*Button, Work);
		else
			Work();
	}

	void TCompiledFormWrites::Geometry(TControl& Control, const TControlGeometry& Value)
	{
		Control.SetGeometry(Value);
	}

	void TControl::SetGeometry(const TControlGeometry& Value)
	{
		Detail::TLayoutAccess::SetGeometry(*this, Value);
	}

	void Detail::TLayoutAccess::SetGeometry(TControl& C, const TControlGeometry& Value)
	{
		TDispatchScope Dispatch(C.GetContext());
		C.CheckMutable();
		TControl::ValidateGeometry(Value);
		const auto& Geometry = C.GetClassIdentity().GetTraits().Geometry;
		if (Geometry)
			ValidateControlGeometryShape(Value, *Geometry);
		else if (!std::holds_alternative<TManagedGeometry>(Value))
			throw std::invalid_argument("This component's geometry is managed by its parent.");
		if (C.Geometry_ == Value)
			return;
		if (C.GeometryRevision_ == UINT64_MAX)
			throw std::overflow_error("Control geometry revision exhausted.");
		ValidateGeometryProjection(C, Value);
		auto LayoutPlan = PrepareChange(C);
		LayoutPlan.Install();
		const auto Revision = PublishGeometry(C, Value);
		CompleteGeometry(C, Revision, TLayoutChange::Geometry);
	}

	void TControl::SetVisible(bool Value)
	{
		TDispatchScope Dispatch(GetContext());
		Detail::TAccessiblePublicationBatch Accessibility(GetContext());
		CheckMutable();
		ValidateVisible(Value);
		if (Visible_ == Value)
			return;
		if (VisibleRevision_ == UINT64_MAX)
			throw std::overflow_error("Control visibility revision exhausted.");
		Detail::TLayoutAccess::ValidateClient(*this, Parent_, Align_, Value);
		auto LayoutPlan = Detail::TLayoutAccess::PrepareChange(*this);
		LayoutPlan.Install();
		const auto Revision = Detail::TControlAccess::AdvanceVisible(*this);
		if (GetMode() == TCreationMode::Design)
		{
			Detail::TControlAccess::PublishVisible(*this, Value);
			Detail::TLayoutAccess::ProjectChange(*this,
				[&]
				{
					ApplyVisible(Value);
					Detail::TLayoutAccess::Changed(*this);
					Detail::TLayoutAccess::Flush(*this);
				});
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			return;
		}
		if (!Detail::TControlAccess::ProjectVisible(*this, Value, Revision))
			return;
		Detail::TControlAccess::PublishVisible(*this, Value);
		if (!Value)
			Detail::TDropTracking::Changed(*this);
		if (Value)
			Detail::TControlAccess::RealizeIfShowing(*this);
		// A freely positioned child consumes no space in its parent's alignment layout.
		if (!Parent_ || Align_ != TAlign::None || Anchors_ != (TAnchors::Left | TAnchors::Top) || Detail::TLayoutAccess::ManagesChildren(Parent_) ||
			Parent_->NativeState_->Scrolling || GetHostDockSite())
		{
			Detail::TLayoutAccess::Changed(*this);
		}
		Detail::TLayoutAccess::Flush(*this);
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		Detail::NativeAccessibleDialogChanged(*this);
		Detail::TCheckAccess::EligibilityChanged(*this);
		Detail::TRangeAccess::EligibilityChanged(*this);
		if (GetHostDockSite())
			Detail::TDockProjection::Get(*this)->VisibleChanged(*this);
	}

	void TControl::SetEnabled(bool Value)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (HasActionPresentation())
			throw std::logic_error("Enabled is supplied by the linked Action.");
		SetLocalEnabled(Value);
	}

	void TControl::SetLocalEnabled(bool Value)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (Enabled_ == Value)
			return;
		const auto Work = [&]
		{
			if (HasActionPresentation())
			{
				if (EnabledRevision_ == UINT64_MAX)
					throw std::overflow_error("Control enabled revision exhausted.");
				Detail::TControlAccess::AdvanceEnabled(*this);
				Detail::TControlAccess::PublishEnabled(*this, Value);
				return;
			}
			if (EnabledRevision_ == UINT64_MAX)
				throw std::overflow_error("Control enabled revision exhausted.");
			if (Value != Enabled_)
				if (auto* Native = WindowControl())
				{
					if (Native->NativeOwner_)
						Native->NativeOwner_->Retire(*Native, false, true);
					else if (Native->Widget_ && Native->Widget_->SeparateInputMeaning)
					{
						Detail::TWidgetAccess::Reserve(*Native->Widget_, 2, 2);
						Detail::TWidgetAccess::Purge(Native->Widget_, Native->Handle_, Native->Widget_->Generation);
						Detail::TWidgetAccess::Advance(*Native->Widget_);
					}
				}
			Detail::TAccessiblePublicationBatch Accessibility(GetContext());
			const auto Revision = Detail::TControlAccess::AdvanceEnabled(*this);
			Detail::TControlAccess::PublishEnabled(*this, Value);
			const bool WasReady = IsReady();
			TComponentRef<TControl> Self(*this);
			ApplyEnabled(Value);
			if (!Value)
				Detail::TDropTracking::Changed(*this);
			if (WasReady && !Self)
			{
				throw std::logic_error("Control disposed during enabled update.");
			}
			CheckMutable();
			if (EnabledRevision_ != Revision)
				return;
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			Detail::NativeAccessibleDialogChanged(*this);
			Detail::TCheckAccess::EligibilityChanged(*this);
			Detail::TRangeAccess::EligibilityChanged(*this);
		};
		if (HasActionPresentation())
		{
			Work();
			return;
		}
		if (auto* Button = Detail::TButtonAccess::LocalTarget(*this))
			Detail::TButtonAccess::LocalPublication(*Button, Work);
		else
			Work();
	}

	TComponentRef<TComponent> TControl::GetParentReference() const
	{
		GetContext().CheckThread();
		return Parent_ ? TComponentRef<TComponent>(*Parent_) : TComponentRef<TComponent>{};
	}

	void TControl::SetParentReference(TComponentRef<TComponent> Value)
	{
		CheckMutable();
		auto* Component = Value.Get();
		if (Value.GetIdentity() != 0 && !Component)
		{
			throw std::invalid_argument("Requested Parent reference is expired or incomplete.");
		}
		if (Component && !Component->GetClassIdentity().IsA(TWinControl::StaticIdentity()))
		{
			throw std::invalid_argument("Parent must be a TWinControl.");
		}
		SetParent(static_cast<TWinControl*>(Component));
	}

	void TControl::SetParent(TWinControl* Value)
	{
		CheckMutable();
		if (ParentRelation_ == TParentRelation::Intrinsic)
			throw std::logic_error("A private editor's visual parent cannot be changed by application code.");
		const auto OldSite = Docking_->Host();
		SetParentCore(Value, TParentRelation::Ordinary);
		if (OldSite && GetHostDockSite() == OldSite.Get() && Parent_ != OldSite.Get())
			Detail::TDockProjection::Get(*this)->ParentChanged(*this);
	}

	void TControl::SetParentCore(TWinControl* Value, TParentRelation Relation)
	{
		TDispatchScope Dispatch(GetContext());
		Detail::TAccessiblePublicationBatch Accessibility(GetContext());
		CheckMutable();
		ValidateVisualParent(Value);
		if (Parent_ && Parent_ != Value)
			Parent_->ValidateChildParent(*this, Value);
		if (Relation == TParentRelation::Intrinsic && (GetMode() != TCreationMode::Runtime || (Value && Value->GetMode() != TCreationMode::Runtime)))
			throw std::invalid_argument("Intrinsic visual attachment requires Runtime controls.");
		if (Value && Value->Session_->Menus)
			Value->Session_->Menus->ValidateParent(*this, Value);
		Detail::TPopupAccess::ValidateParent(*this, Value);
		if (Value)
		{
			CheckRelationship(*Value);
			Value->ValidateChildParent(*this, Value);
			Detail::TCheckAccess::ValidateParent(*this, Value);
			if (GetMode() == TCreationMode::Design && Value->GetMode() == TCreationMode::Design)
			{
				const auto* Root = Detail::ComponentCommandRoot(*this);
				const auto* ParentRoot = Detail::ComponentCommandRoot(*Value);
				if (Root && ParentRoot && Root != ParentRoot)
					throw std::invalid_argument("Design visual parents require the same document form.");
			}
		}
		if (Value == Parent_)
		{
			return;
		}
		Detail::TChildPlacement Placement;
		if (Value)
			Value->PrepareChildPlacement(*this, Placement);
		auto* PreviousParent = Parent_;
		const auto PublishPlacement = [&]
		{
			TRelativePanel::Detach(*this, PreviousParent, Value);
			StackHorizontal_ = Placement.Horizontal;
			StackVertical_ = Placement.Vertical;
			BandPosition_ = Placement.BandPosition;
			GridCell_ = Placement.Cell;
			if (Value)
				Value->ApplyChildPlacement(Placement);
		};
		if (ParentRevision_ == UINT64_MAX)
			throw std::overflow_error("Control parent revision exhausted.");
		if (Value)
		{
			Value->CheckMutable();
			if (Relation == TParentRelation::Ordinary)
				GetClassIdentity().ValidateVisualParent(Value->GetClassIdentity());
			for (auto* Ancestor = Value; Ancestor; Ancestor = Ancestor->Parent_)
			{
				if (Ancestor == this)
				{
					throw std::invalid_argument("Visual parent cycle.");
				}
			}
			CheckRelationship(*Value);
			Detail::ReserveAppendCapacity(Value->Controls_);
			if (Relation != TParentRelation::Dock || !Value->GetUseDockManager())
				Detail::TLayoutAccess::ValidateClient(*this, Value, Align_);
		}
		auto* Native = WindowControl();
		if (Native && Value)
		{
			Native->ValidateControlId(Native->ControlId_, Value);
			Detail::ReserveAppendCapacity(Value->NativeState_->TabList);
		}
		Detail::TGraphicAccess::PrepareParent(*this, Value);
		auto ColorPlan = Detail::TNativeContentAccess::PrepareParent(*this, Value);
		auto LayoutPlan = Detail::TLayoutAccess::PrepareChange(*this, Value);
		LayoutPlan.Install();
		if (Windowless_)
		{
			const bool Complete = IsConstructionComplete();
			const TComponentRef<TControl> Self(*this);
			const auto Target = Value ? TComponentRef<TWinControl>(*Value) : TComponentRef<TWinControl>{};
			const bool TargetComplete = Value && Value->IsConstructionComplete();
			const auto Before = ParentRevision_;
			const auto OldIdentity = Parent_ ? Parent_->GetIdentity() : 0;
			const auto OldLayout = Parent_ ? Parent_->NativeState_->Revision : 0;
			const auto OldCount = Parent_ ? Parent_->Controls_.size() : 0;
			const auto TargetLayout = Value ? Value->NativeState_->Revision : 0;
			const auto TargetCount = Value ? Value->Controls_.size() : 0;
			Detail::TControlInputAccess::Retire(*this);
			if (Complete && !Self)
				throw std::logic_error("Graphic source was disposed during input retirement.");
			CheckMutable();
			if (ParentRevision_ != Before || (Parent_ ? Parent_->GetIdentity() : 0) != OldIdentity || (TargetComplete && !Target))
				throw std::logic_error("Graphic parent relationship changed during input retirement.");
			if (Value)
				Value->CheckMutable();
			if ((Parent_ && (Parent_->NativeState_->Revision != OldLayout || Parent_->Controls_.size() != OldCount)) ||
				(Value && (Value->NativeState_->Revision != TargetLayout || Value->Controls_.size() != TargetCount)))
				throw std::logic_error("Graphic parent layout changed during input retirement.");
		}
		Detail::CancelTargetHints(*this);
		Detail::TDropTracking::Changed(*this);
		const auto Revision = ++ParentRevision_;
		const bool WasRealized = Native && Native->HandleAllocated();
		const auto MoveTabEntry = [&]
		{
			if (!Native)
				return;
			if (Parent_)
				std::erase(Parent_->NativeState_->TabList, Native);
			if (Value)
				Value->NativeState_->TabList.push_back(Native);
		};
		if (GetMode() == TCreationMode::Design)
		{
			const auto OldParent = Parent_ ? TComponentRef<TWinControl>(*Parent_) : TComponentRef<TWinControl>{};
			if (Parent_)
			{
				auto& Children = Parent_->Controls_;
				Children.erase(std::find(Children.begin(), Children.end(), this));
			}
			MoveTabEntry();
			PublishPlacement();
			AnchorParentSize_.reset();
			AnchorDesignParent_.reset();
			Parent_ = Value;
			ParentRelation_ = Value ? Relation : TParentRelation::Ordinary;
			if (Value)
				Value->Controls_.push_back(this);
			if (OldParent.Get())
				OldParent.Get()->ChildDetached(*this);
			Detail::TGraphicAccess::ParentChanged(*this, OldParent.Get());
			Detail::TLayoutAccess::ProjectChange(*this,
				[&]
				{
					if (Native && WasRealized)
					{
						Native->ReleaseHandle();
						Detail::TNativeContentAccess::ParentPublished(ColorPlan);
						if (Value)
							Native->Realize();
					}
					if (auto* Old = OldParent.Get())
						Detail::TLayoutAccess::Request(*Old);
					if (Value)
						Detail::TLayoutAccess::Request(*Value);
					Detail::TLayoutAccess::Flush(*this);
				});
			RefreshTabGroup(OldParent.Get());
			RefreshTabGroup(Parent_);
			Detail::TRangeAccess::ChangedParent(*this, OldParent.Get());
			if (auto* View = Detail::TChildViewport::Get(OldParent.Get()))
				View->Detached(*this);
			return;
		}
		if (Native)
		{
			Native->ReleaseHandle();
		}
		CheckMutable();
		if (ParentRevision_ != Revision)
		{
			// An outer release may also destroy the nested call's realized view.
			Detail::TControlAccess::RealizeIfShowing(*this, WasRealized);
			return;
		}
		const auto OldParent = Parent_ ? TComponentRef<TWinControl>(*Parent_) : TComponentRef<TWinControl>{};
		if (Parent_)
		{
			auto& Children = Parent_->Controls_;
			Children.erase(std::find(Children.begin(), Children.end(), this));
		}
		MoveTabEntry();
		PublishPlacement();
		AnchorParentSize_.reset();
		AnchorDesignParent_.reset();
		Parent_ = Value;
		if (OldParent.Get())
			OldParent.Get()->ChildDetached(*this);
		ParentRelation_ = Value ? Relation : TParentRelation::Ordinary;
		if (Value)
		{
			Value->Controls_.push_back(this);
		}
		if (!Native && Docking_->AllowDrop)
		{
			if (OldParent)
				Detail::TDropTracking::Sync(*OldParent.Get());
			if (Value)
				Detail::TDropTracking::Sync(*Value);
		}
		Detail::TGraphicAccess::ParentChanged(*this, OldParent.Get());
		Detail::TNativeContentAccess::ParentPublished(ColorPlan);
		Detail::TControlAccess::RealizeIfShowing(*this, WasRealized);
		if (auto* Old = OldParent.Get())
			Detail::TLayoutAccess::Request(*Old);
		if (Value)
			Detail::TLayoutAccess::Request(*Value);
		Detail::TLayoutAccess::Flush(*this);
		if (auto* Old = OldParent.Get())
			Detail::NativeAccessibleDialogChanged(*Old);
		if (Parent_)
			Detail::NativeAccessibleDialogChanged(*Parent_);
		RefreshTabGroup(OldParent.Get());
		RefreshTabGroup(Parent_);
		Detail::TRangeAccess::ChangedParent(*this, OldParent.Get());
		if (auto* View = Detail::TChildViewport::Get(OldParent.Get()))
			View->Detached(*this);
	}

	bool TWinControl::HasNativePresentationWork() const noexcept
	{
		return false;
	}

	std::shared_ptr<Detail::TPreparedControlPresentation> TWinControl::PrepareNativePresentation(TDpi)
	{
		return {};
	}

	TWinControl* TWinControl::NativePopupSource(TWinControl& Candidate)
	{
		return &Candidate;
	}

	std::uint64_t TWinControl::NativePopupGeneration() const
	{
		if (Widget_)
			return Widget_->SeparateInputMeaning ? Widget_->InputMeaning : Widget_->Generation;
		return NativeOwner_ ? NativeOwner_->InputMeaning : 0;
	}

	std::optional<RECT> TWinControl::NativePopupAnchor() const
	{
		return {};
	}

	void TWinControl::SizeNativeIntrinsic()
	{
	}

	void TWinControl::ProjectNativeIntrinsic()
	{
	}

	bool TWinControl::NativeIntrinsicLayoutActive() const
	{
		return false;
	}

	bool TWinControl::NativeIntrinsicClientDependent() const
	{
		return false;
	}

	TWinControl::TWinControl(TConstructionKey Key, TNativeKind Kind, TConstructionModes Modes)
		: TControl(Key)
		, Kind_(
			  [&]
			  {
				  if (Modes == TConstructionModes::RuntimeOnly && GetMode() != TCreationMode::Runtime)
					  throw std::invalid_argument("Shell widgets require Runtime mode.");
				  return Kind;
			  }())
		, Session_(Detail::TNativeSession::Acquire(GetContext()))
		, NativeState_(std::make_shared<Detail::TNativeControlState>(*this))
		, TabStop_(Key.GetClassIdentity().GetTraits().TabStop)
		, Controls_(0)
	{
		if (Kind == TNativeKind::RichEdit || Kind == TNativeKind::ListBox || Kind == TNativeKind::TreeView || Kind == TNativeKind::ListView)
			NativeState_->ClientBorder = TBorderStyle::Single;
		if (Kind == TNativeKind::Button || Kind == TNativeKind::TextEdit || Kind == TNativeKind::ListBox || Kind == TNativeKind::TreeView ||
			Kind == TNativeKind::ListView || Kind == TNativeKind::ComboBox || Kind == TNativeKind::PageControl || Kind == TNativeKind::RadioGroup ||
			Kind == TNativeKind::Custom || Kind == TNativeKind::TrackBar || Kind == TNativeKind::ProgressBar || Kind == TNativeKind::UpDown ||
			Kind == TNativeKind::ScrollBar || Kind == TNativeKind::DateTimePicker || Kind == TNativeKind::MonthCalendar)
		{
			Widget_ = std::make_shared<Detail::TWidgetState>(*this, Kind == TNativeKind::TextEdit);
			Widget_->ListSource = Kind == TNativeKind::ListBox;
			Widget_->ButtonSource = Kind == TNativeKind::Button;
			Widget_->SeparateInputMeaning = Kind == TNativeKind::Button || Kind == TNativeKind::RadioGroup || Kind == TNativeKind::TreeView ||
				Kind == TNativeKind::ListView || Kind == TNativeKind::TrackBar || Kind == TNativeKind::ProgressBar || Kind == TNativeKind::UpDown ||
				Kind == TNativeKind::ScrollBar || Kind == TNativeKind::DateTimePicker || Kind == TNativeKind::MonthCalendar;
		}
		if (Kind == TNativeKind::Form || Kind == TNativeKind::Panel || Kind == TNativeKind::Custom || Kind == TNativeKind::GroupBox ||
			Kind == TNativeKind::RadioGroup || Kind == TNativeKind::PageScroller || Kind == TNativeKind::PageControl ||
			Kind == TNativeKind::TabControl)
		{
			Input_->ClickCapture = Detail::TClickCapture::AcquireOnPress;
		}
		if (Kind == TNativeKind::Custom)
			Custom_ = std::make_shared<Detail::TCustomState>();
		if (Widget_)
		{
			Detail::TPumpRegistration Registration(*Session_, Widget_);
			Registration.Commit();
		}
		else
		{
			Detail::TPumpRegistration Registration(*Session_, *this);
			Registration.Commit();
		}
	}

	bool TWinControl::Input(const TCustomInput&)
	{
		return false;
	}

	void TWinControl::PresentationChanged(const TPresentationChange& Change)
	{
		Detail::TGraphicAccess::ParentPresented(*this, Change.Flags);
	}

	UINT TWinControl::GetDialogCode() const
	{
		return 0;
	}

	TWinControl::~TWinControl() noexcept
	{
		Cleanup();
	}

	HWND TWinControl::GetHandle() const
	{
		GetContext().CheckThread();
		return Handle_;
	}

	bool TWinControl::HandleAllocated() const
	{
		return GetHandle() != nullptr;
	}

	std::optional<TDpi> TWinControl::GetWindowDpi() const
	{
		const auto Window = GetHandle();
		if (!Window)
			return {};
		const auto Dpi = GetDpiForWindow(Window);
		if (!Dpi)
			throw std::runtime_error("GetDpiForWindow did not return a window DPI.");
		return TDpi(Dpi);
	}

	TWindowHostingError::TWindowHostingError(DPI_AWARENESS_CONTEXT ActualContext)
		: std::runtime_error(
			  [&]
			  {
				  const char* Actual = "unknown";
				  if (AreDpiAwarenessContextsEqual(ActualContext, DPI_AWARENESS_CONTEXT_UNAWARE))
					  Actual = "Unaware";
				  else if (AreDpiAwarenessContextsEqual(ActualContext, DPI_AWARENESS_CONTEXT_SYSTEM_AWARE))
					  Actual = "SystemAware";
				  else if (AreDpiAwarenessContextsEqual(ActualContext, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE))
					  Actual = "PerMonitor";
				  else if (AreDpiAwarenessContextsEqual(ActualContext, DPI_AWARENESS_CONTEXT_UNAWARE_GDISCALED))
					  Actual = "UnawareGdiScaled";
				  return std::string("DCL native windows require a PerMonitorV2 host thread; actual context: ") + Actual + ".";
			  }())
		, ActualContext_(ActualContext)
	{
	}

	std::size_t TWinControl::GetControlCount() const
	{
		GetContext().CheckThread();
		return Controls_.size();
	}

	TControl& TWinControl::GetControl(std::size_t Index) const
	{
		GetContext().CheckThread();
		return *Controls_.at(Index);
	}

	namespace
	{
		std::span<TControl* const> NativeStackOrder(std::span<TControl* const> Order, std::vector<TControl*>& Overlays)
		{
			const auto IsOverlay = [](const TControl* Control)
			{
				return Detail::TControlAccess::IsStackOverlay(*Control);
			};
			if (std::ranges::none_of(Order, IsOverlay))
				return Order;
			Overlays.assign(Order.begin(), Order.end());
			std::stable_partition(Overlays.begin(), Overlays.end(),
				[&](const auto* C)
				{
					return !IsOverlay(C);
				});
			return Overlays;
		}
	}

	void TWinControl::ApplyZOrder(std::span<TControl* const> Order)
	{
		Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		const bool Complete = IsConstructionComplete();
		TComponentRef<TWinControl> Self(*this);
		const auto Unchanged = [&]
		{
			return std::equal(Order.begin(), Order.end(), Controls_.begin(), Controls_.end());
		};
		if (!Unchanged())
		{
			throw std::logic_error("Visual order changed during native preparation.");
		}
		Detail::TLayoutAccess::PrepareZOrder(*this);
		Detail::TGraphicAccess::OrderChanged(*this);
		const auto Layout = NativeState_;
		const auto Session = Session_;
		++Session->LayoutBatchDepth;

		struct TOrderBatch
		{
			Detail::TNativeSession& Session;

			~TOrderBatch()
			{
				--Session.LayoutBatchDepth;
			}
		} Batch{ *Session };

		Layout->ZOrderStale = true;
		++Suppressed_;
		try
		{
			std::vector<TControl*> OverlayOrder;
			const auto NativeOrder = NativeStackOrder(Order, OverlayOrder);
			HWND Previous = HWND_TOP;
			for (auto* Control : std::views::reverse(NativeOrder))
			{
				if (auto* Window = Control->WindowControl(); Window && Window->Handle_)
				{
					TComponentRef<TWinControl> Child(*Window);
					const HWND Handle = Window->Handle_;
					if (GetWindow(Handle, GW_HWNDPREV) == Previous)
					{
						Previous = Handle;
						continue;
					}
					if (!SetWindowPos(Handle, Previous, 0, 0, 0, 0,
							SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | (IsWindowVisible(Handle) ? SWP_DEFERERASE : SWP_NOREDRAW)))
					{
						NativeError("SetWindowPos visual order");
					}
					Previous = Handle;
					Detail::TLayoutAccess::OrderHook(*this, true);
					if ((Complete && !Self) || !Child || !Unchanged() || Window->Parent_ != this || Window->Handle_ != Handle)
					{
						throw std::logic_error("Visual composition changed during native ordering.");
					}
				}
			}
			if (const auto State = Session_->Design.lock())
				State->Projection.Restack(*this);
			Detail::TCallbackFailureScope::Check();
			if ((Complete && !Self) || !Unchanged())
			{
				throw std::logic_error("Visual composition changed during native ordering.");
			}
		}
		catch (...)
		{
			--Suppressed_;
			throw;
		}
		Layout->ZOrderStale = false;
		--Suppressed_;
	}

	void TWinControl::SynchronizeZOrder()
	{
		if (Design_)
		{
			ApplyZOrder(Controls_);
			return;
		}
		Detail::TLayoutAccess::OrderHook(*this, false);
		const auto Order = Controls_;
		ApplyZOrder(Order);
	}

	void TWinControl::ReorderControls(std::span<const TComponentRef<TControl>> Order)
	{
		TDispatchScope Dispatch(GetContext());
		Detail::TAccessiblePublicationBatch Accessibility(GetContext());
		CheckMutable();
		if (Order.size() != Controls_.size())
		{
			throw std::invalid_argument("Visual order requires every immediate child exactly once.");
		}
		std::vector<TControl*> Prepared(Order.size());
		std::size_t Index = 0;
		for (const auto& Reference : Order)
		{
			auto* Child = Reference.Get();
			if (!Child || Child->Parent_ != this || std::find(Controls_.begin(), Controls_.end(), Child) == Controls_.end() ||
				std::find(Prepared.begin(), Prepared.begin() + Index, Child) != Prepared.begin() + Index)
			{
				throw std::invalid_argument("Visual order contains an unavailable, foreign or duplicate child.");
			}
			CheckRelationship(*Child);
			Prepared[Index++] = Child;
		}
		const auto NativeOrder = Prepared;
		const auto Pages = Detail::TCollectionAccess::PreparePageOrder(*this, Prepared);
		const bool Complete = IsConstructionComplete();
		TComponentRef<TWinControl> Self(*this);
		if (Prepared == Controls_)
		{
			Detail::TCollectionAccess::PublishPageOrder(*this, Pages);
			Detail::TCollectionAccess::ProjectPageOrder(*this, Pages);
			return;
		}
		auto LayoutPlan = Detail::TLayoutAccess::PrepareChange(*this);
		LayoutPlan.Install();
		Controls_.swap(Prepared);
		Detail::TCollectionAccess::PublishPageOrder(*this, Pages);
		Detail::TCollectionAccess::ProjectPageOrder(*this, Pages);
		Detail::NativeAccessibleDialogChanged(*this);
		if (Kind_ == TNativeKind::PageControl)
			return;
		try
		{
			Detail::TLayoutAccess::ProjectChange(*this,
				[&]
				{
					ApplyZOrder(NativeOrder);
					Detail::TLayoutAccess::Changed(*this);
					Detail::TLayoutAccess::Flush(*this);
				});
		}
		catch (...)
		{
			if (!Complete || Self)
			{
				try
				{
					ReleaseHandle();
				}
				catch (...)
				{
					FatalNativeCleanup();
				}
			}
			throw;
		}
	}

	void TWinControl::MarkNativeSuppressed(int Delta) noexcept
	{
		Suppressed_ += Delta;
		for (auto* Child : Controls_)
		{
			if (auto* Window = Child->WindowControl())
			{
				Window->MarkNativeSuppressed(Delta);
			}
		}
	}

	void TWinControl::RetireDestroyedWindow()
	{
		NativePublished_ = false;
		Detail::TNativeAccessibilityAccess::Retire(*this);
		NativeState_->AccessibilityWindow.reset();
		NativeState_->AccessibilitySource.reset();
		if (NativeFont_)
			NativeFont_->Paint.Current = false;
		NativeFont_.reset();
		Detail::TNativeThemeAccess::Retire(*this);
		Detail::TNativeContentAccess::Retire(*this);
		DeferredRetired_ = false;
		if (NativeOwner_)
			NativeOwner_->CommandRetired = false;
		if (Widget_)
			Widget_->CommandRetired = false;
		if (Kind_ == TNativeKind::Form)
			Detail::TFormAccess::Destroyed(static_cast<TForm&>(*this));
		if (Kind_ == TNativeKind::Button)
			Detail::TButtonAccess::Release(static_cast<TButtonControl&>(*this));
		Detail::TCollectionAccess::Release(*this);
		Detail::TCheckAccess::Release(*this);
		if (NativeOwner_)
			NativeOwner_->Destroyed(*this);
		if (Custom_ && Handle_)
			Detail::TCustomAccess::Release(*static_cast<TCustomControl*>(this));
		if (Kind_ == TNativeKind::Form)
		{
			Detail::TCommandAccess::Release(static_cast<TForm&>(*this), true);
		}
		if (Widget_)
		{
			Detail::TWidgetAccess::Advance(*Widget_, true);
		}
		Detail::TCommandAccess::Advance(NativeGeneration_);
		NativeState_->PostedWake.reset();
		NativeState_->ResizePending = false;
		NativeState_->ResizeGeneration = 0;
		NativeState_->LastClient = { -1, -1 };
		NativeState_->MeasuredHeight = 0;
		NativeState_->ZOrderStale = false;
		Handle_ = nullptr;
	}

	void TWinControl::ReleaseNative()
	{
		Detail::TAccessiblePublicationBatch Accessibility(GetContext());
		if (NativeState_->DisposedWindowDestroyed)
		{
			NativeState_->DisposedWindowDestroyed = false;
			const auto Design = Design_;
			RetireDestroyedWindow();
			if (Design)
				Design->Projection.Destroyed(Design);
		}
		const auto PreviousParent = Parent_ ? TComponentRef<TWinControl>(*Parent_) : TComponentRef<TWinControl>{};
		const auto ReleasingWindow = Handle_;
		const auto ReleasingLifetime = NativeState_->AccessibilityWindow;
		const auto ReleasingGeneration = NativeGeneration_;
		const auto Current = [&]
		{
			return Handle_ == ReleasingWindow && NativeGeneration_ == ReleasingGeneration && NativeState_->AccessibilityWindow == ReleasingLifetime;
		};
		Detail::TNativeAccessibilityAccess::DisconnectForDestruction(*this);
		if (!Current())
			return;
		NativePublished_ = false;
		DeferredRetired_ = false;
		Detail::TNativeAccessibilityAccess::Retire(*this);
		if (NativeOwner_)
			NativeOwner_->CommandRetired = false;
		if (Widget_)
			Widget_->CommandRetired = false;
		if (Custom_ && Handle_)
			Detail::TCustomAccess::Release(*static_cast<TCustomControl*>(this));
		if (Handle_ && Kind_ == TNativeKind::Form && GetMode() == TCreationMode::Runtime && !Design_)
			Detail::TFormAccess::Retire(static_cast<TForm&>(*this));
		if (Handle_ && Kind_ == TNativeKind::Button)
			Detail::TButtonAccess::Release(static_cast<TButtonControl&>(*this));
		if (Handle_)
			Detail::TCollectionAccess::Release(*this);
		if (Handle_)
			Detail::TCheckAccess::Release(*this);
		if (!Current())
			return;
		Detail::TRangeAccess::Releasing(*this);
		NativeHandleReleasing();
		if (auto* View = Detail::TChildViewport::Get(Parent_))
			View->Releasing(*this);
		if (NativeOwner_)
			NativeOwner_->Release(*this);
		if (Handle_ && Kind_ == TNativeKind::Form)
		{
			Detail::TCommandAccess::Release(static_cast<TForm&>(*this));
		}
		if (Widget_ && Handle_)
		{
			Detail::TWidgetAccess::Release(*this);
		}
		if (const auto Hosted = Session_->Design.lock(); Hosted && Hosted->Surface.Get() == this && Hosted->Root)
		{
			Hosted->Projection.Release(*this, false);
		}
		for (auto Position = Controls_.rbegin(); Position != Controls_.rend(); ++Position)
		{
			if (auto* Window = (*Position)->WindowControl())
			{
				Window->ReleaseNative();
				if (!Current())
					return;
			}
		}
		const auto Successor = Detail::TFormAccess::ActivationSuccessor(Handle_);
		if (Handle_)
			DestroyWindowHandle(Handle_);
		Detail::TFormAccess::HandOffActivation(ReleasingWindow, Successor);
		if (NativeState_->DisposedWindowDestroyed)
		{
			NativeState_->DisposedWindowDestroyed = false;
			const auto Design = Design_;
			RetireDestroyedWindow();
			if (Design)
				Design->Projection.Destroyed(Design);
		}
		Detail::TNativeThemeAccess::Retire(*this);
		Detail::TNativeContentAccess::Retire(*this);
		if (PreviousParent)
			Detail::NativeAccessibleDialogChanged(*PreviousParent.Get());
	}

	void TWinControl::ReleaseHandle()
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (Design_)
		{
			if (Design_->Projection.ReleaseRetained(*this))
				return;
			Design_->Projection.Release(*this, false);
			return;
		}
		MarkNativeSuppressed(1);
		try
		{
			ReleaseNative();
		}
		catch (...)
		{
			MarkNativeSuppressed(-1);
			throw;
		}
		MarkNativeSuppressed(-1);
	}

	void TWinControl::Cleanup() noexcept
	{
		Detail::TControlInputAccess::Retire(*this);
		DeferredRetired_ = false;
		if (const auto Consumer = Detail::TCommandAccess::Consumer(*this))
			Detail::TCommandLinkAccess::Detach(*Consumer);
		Detail::UnregisterPumpControl(*Session_, GetIdentity(), Widget_.get(), NativeOwner_.get());
		Session_->LayoutBatchDepth -= NativeState_->Batch;
		NativeState_->Batch = 0;
		try
		{
			if (const auto State = Design_ ? Design_ : Session_->Design.lock();
				State && (Design_ || State->Surface.GetIdentity() == GetIdentity() || State->Shell.GetIdentity() == GetIdentity()))
				State->Projection.Release(*this, true);
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
		if (Kind_ == TNativeKind::Form)
		{
			Session_->Stop(GetIdentity());
		}
		MarkNativeSuppressed(1);
		try
		{
			ReleaseNative();
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
		MarkNativeSuppressed(-1);
		for (auto* Child : Controls_)
		{
			Child->Parent_ = nullptr;
		}
		Controls_.clear();
		NativeState_->TabList.clear();
	}

	void TWinControl::PrepareControlDisposal() noexcept
	{
		Cleanup();
	}

	namespace
	{
		DWORD StaticCaptionBits(const TLabel& Label)
		{
			const auto Alignment = Label.GetAlignment();
			DWORD Style = Alignment == TTextAlignment::Center ? SS_CENTER
				: Alignment == TTextAlignment::Right          ? SS_RIGHT
				: Label.GetWordWrap()                         ? SS_LEFT
															  : SS_LEFTNOWORDWRAP;
			if (!Label.GetShowAccelChar())
				Style |= SS_NOPREFIX;
			if (Label.GetLayout() == TTextLayout::Center && !Label.GetWordWrap())
				Style |= SS_CENTERIMAGE;
			if (!Label.GetAutoSize())
			{
				switch (Label.GetEllipsisPosition())
				{
					case TEllipsisPosition::None:
						break;
					case TEllipsisPosition::End:
						Style |= SS_ENDELLIPSIS;
						break;
					case TEllipsisPosition::Path:
						Style |= SS_PATHELLIPSIS;
						break;
					case TEllipsisPosition::Word:
						Style |= SS_WORDELLIPSIS;
						break;
				}
			}
			return Style;
		}

		DWORD StaticBorderBits(TStaticBorderStyle Border)
		{
			switch (Border)
			{
				case TStaticBorderStyle::None:
					return 0;
				case TStaticBorderStyle::Single:
					return WS_BORDER;
				case TStaticBorderStyle::Sunken:
					return SS_SUNKEN;
			}
			throw std::invalid_argument("Invalid static text border style.");
		}
	}

	void TWinControl::CreateHandle()
	{
		if (Creating_)
			throw std::logic_error("Native creation is already active.");
		NativeState_->AccessibilityWindow.reset();
		NativeState_->AccessibilitySource.reset();
		Creating_ = true;
		CreationFailure_ = nullptr;

		struct TCreating
		{
			bool& Value;
			std::exception_ptr& Failure;

			~TCreating()
			{
				Value = false;
				Failure = nullptr;
			}
		} Creating{ Creating_, CreationFailure_ };

		const TComponentRef<TWinControl> Self(*this);
		const auto Design = Design_;
		const auto Generation = Design ? Design->Generation : 0;
		TPixelBounds B{};
		if (const auto Dpi = Detail::TLayoutAccess::ProjectionDpi(*this))
		{
			B = Detail::TLayoutAccess::CreationBounds(*this, Detail::ProjectControlGeometry(*this, Geometry_, *Dpi));
		}
		else if (const auto* Form = std::get_if<TFormGeometry>(&Geometry_))
		{
			B.Left = Form->DesktopPosition.X;
			B.Top = Form->DesktopPosition.Y;
		}
		const bool Custom = (Kind_ == TNativeKind::PageControl && !static_cast<TPageControl*>(this)->HasPageTabs()) || Kind_ == TNativeKind::Form ||
			Kind_ == TNativeKind::Panel || Kind_ == TNativeKind::Custom || Kind_ == TNativeKind::CompoundEdit;
		NativeState_->PaintsClient = Custom || DrawsNativeClient();
		NativeState_->PaintsNativeClient = Kind_ == TNativeKind::GroupBox || Kind_ == TNativeKind::RadioGroup;
		using TEdge = Detail::TNativeControlState::TEdge;
		NativeState_->Edge = Custom || Kind_ == TNativeKind::RichEdit ? TEdge::Themed : TEdge::Native;
		const wchar_t* Class = NativeOwner_                                                                        ? NativeOwner_->NativeClass()
			: Custom                                                                                               ? NativeClass
			: (Kind_ == TNativeKind::Button || Kind_ == TNativeKind::GroupBox || Kind_ == TNativeKind::RadioGroup) ? L"BUTTON"
			: Kind_ == TNativeKind::Animate                                                                        ? ANIMATE_CLASSW
			: Kind_ == TNativeKind::Header                                                                         ? WC_HEADERW
			: Kind_ == TNativeKind::CoolBar                                                                        ? REBARCLASSNAMEW
			: Kind_ == TNativeKind::LinkLabel                                                                      ? WC_LINK
			: Kind_ == TNativeKind::RichEdit                                          ? Session_->RichEditLibrary.WindowClass()
			: Kind_ == TNativeKind::ColorBox                                          ? WC_COMBOBOXW
			: Kind_ == TNativeKind::ColorListBox                                      ? WC_LISTBOXW
			: Kind_ == TNativeKind::ComboBoxEx                                        ? WC_COMBOBOXEXW
			: Kind_ == TNativeKind::IPAddress                                         ? WC_IPADDRESSW
			: Kind_ == TNativeKind::HotKey                                            ? HOTKEY_CLASSW
			: Kind_ == TNativeKind::TextEdit                                          ? L"EDIT"
			: Kind_ == TNativeKind::ListBox                                           ? L"LISTBOX"
			: Kind_ == TNativeKind::ListView                                          ? WC_LISTVIEWW
			: Kind_ == TNativeKind::TreeView                                          ? WC_TREEVIEWW
			: Kind_ == TNativeKind::ComboBox                                          ? L"COMBOBOX"
			: Kind_ == TNativeKind::MonthCalendar                                     ? MONTHCAL_CLASSW
			: Kind_ == TNativeKind::DateTimePicker                                    ? DATETIMEPICK_CLASSW
			: Kind_ == TNativeKind::TrackBar                                          ? TRACKBAR_CLASSW
			: Kind_ == TNativeKind::ProgressBar                                       ? PROGRESS_CLASSW
			: Kind_ == TNativeKind::UpDown                                            ? UPDOWN_CLASSW
			: Kind_ == TNativeKind::ScrollBar                                         ? L"SCROLLBAR"
			: Kind_ == TNativeKind::PageScroller                                      ? WC_PAGESCROLLERW
			: (Kind_ == TNativeKind::PageControl || Kind_ == TNativeKind::TabControl) ? WC_TABCONTROLW
																					  : L"STATIC";
		DWORD Style = Kind_ == TNativeKind::Form ? WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN : WS_CHILD;
		if (GetMode() == TCreationMode::Runtime)
		{
			if ((Style & WS_CHILD) && EffectiveTabStop())
				Style |= WS_TABSTOP;
		}
		else if (Kind_ == TNativeKind::TextEdit || Kind_ == TNativeKind::PageControl || Kind_ == TNativeKind::TabControl ||
			Kind_ == TNativeKind::ListView || Kind_ == TNativeKind::TreeView || Kind_ == TNativeKind::ToolBar ||
			(Kind_ == TNativeKind::Button && !Design_))
		{
			Style |= WS_TABSTOP;
		}
		Style |= AdditionalWindowStyle();
		if (Kind_ == TNativeKind::Header)
			Style |= Detail::THeaderAccess::Style(static_cast<THeaderControl&>(*this));
		if (Kind_ == TNativeKind::CoolBar)
			Style |= Detail::TBandAccess::Style(static_cast<TCoolBar&>(*this));

		if (Kind_ == TNativeKind::LinkLabel)
			Style |= LWS_USEVISUALSTYLE;
		if (Kind_ == TNativeKind::RichEdit)
			Style |= Detail::TTextControlAccess::Style(static_cast<TRichEdit&>(*this));
		if (Kind_ == TNativeKind::ColorBox)
			Style |= CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL;
		if (Kind_ == TNativeKind::ColorListBox)
			Style |= LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER;
		if (Kind_ == TNativeKind::ComboBoxEx)
			Style |= static_cast<TComboBoxEx*>(this)->GetStyle() == TComboBoxStyle::DropDown ? CBS_DROPDOWN : CBS_DROPDOWNLIST;

		if (Kind_ == TNativeKind::CompoundEdit || Kind_ == TNativeKind::IPAddress || Kind_ == TNativeKind::HotKey || Kind_ == TNativeKind::Panel ||
			Kind_ == TNativeKind::Custom || Kind_ == TNativeKind::StatusBar)
			Style |= WS_CLIPCHILDREN;
		if (Kind_ == TNativeKind::Button)
			Style |= Detail::TCheckAccess::ButtonStyle(static_cast<TButtonControl&>(*this));
		if (Kind_ == TNativeKind::GroupBox || Kind_ == TNativeKind::RadioGroup)
			Style |= BS_GROUPBOX | WS_CLIPCHILDREN;
		if (Kind_ == TNativeKind::Label)
		{
			const auto& Label = static_cast<TLabel&>(*this);
			Style |= SS_NOTIFY | StaticCaptionBits(Label) | StaticBorderBits(Label.GetBorderStyle());
		}

		if (Kind_ == TNativeKind::TextEdit)
		{
			const auto& Edit = *static_cast<TTextEdit*>(this);
			Style |= Detail::TWidgetAccess::EditLines(Edit).Style();
			if (!Edit.GetMultiline() && Edit.GetPasswordChar())
				Style |= ES_PASSWORD;
			if (Edit.GetReadOnly())
				Style |= ES_READONLY;
		}
		if (Kind_ == TNativeKind::ListBox)
		{
			Style |= WS_HSCROLL | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT;

			switch (static_cast<TListBox&>(*this).GetSelectionMode())
			{
				case TSelectionMode::None:
					Style |= LBS_NOSEL;
					break;
				case TSelectionMode::One:
					break;
				case TSelectionMode::MultiSimple:
					Style |= LBS_MULTIPLESEL;
					break;
				case TSelectionMode::MultiExtended:
					Style |= LBS_EXTENDEDSEL;
					break;
			}
		}

		if (Kind_ == TNativeKind::ComboBox)
		{
			Style |= Detail::TCollectionAccess::ComboCreateStyle(*static_cast<TComboBox*>(this));
		}
		if (Kind_ == TNativeKind::TreeView && GetMode() == TCreationMode::Runtime && !static_cast<TTreeView&>(*this).GetReadOnly())
			Style |= TVS_EDITLABELS;
		if (Kind_ == TNativeKind::TreeView)
			Style |= Detail::TreeBranchStyle(static_cast<TTreeView&>(*this)) | TVS_SHOWSELALWAYS | TVS_DISABLEDRAGDROP;
		if (NativeOwner_)
			Style |= NativeOwner_->NativeStyle();
		if (Kind_ == TNativeKind::StatusBar && Parent_ &&
			Detail::TBarAccess::WantsGrip(static_cast<TStatusBar&>(*this), Parent_->Handle_, { B.Left + B.Width, B.Top + B.Height }))
			Style |= SBARS_SIZEGRIP;
		if (Detail::TRangeAccess::IsRange(*this))
			Style |= Detail::TRangeAccess::Style(*this);
		HWND NativeParent = Parent_ ? Parent_->Handle_ : nullptr;
		if (Design_ && Kind_ == TNativeKind::Form)
		{
			Style |= WS_CHILD;
			NativeParent = Design_->Surface.Get()->GetHandle();
		}
		if (Style & WS_CHILD)
		{
			Style |= WS_CLIPSIBLINGS;
		}
		if (GetMode() == TCreationMode::Runtime && !GetEnabled())
		{
			Style |= WS_DISABLED;
		}
#ifdef DCL_RUNTIME_INSTRUMENTED
		if (Design_)
		{
			Detail::Fault(Detail::TDesignFault::Create);
		}
#endif
		DWORD ExStyle = 0;
		if (HasClientEdge())
		{
			if (NativeState_->Scrolling && NativeState_->Scrolling->FrameLine)
				Style |= WS_BORDER;
			else
				ExStyle |= WS_EX_CLIENTEDGE;
		}
		const auto& Traits = GetClassIdentity().GetTraits();
		if ((Style & WS_CHILD) && GetMode() == TCreationMode::Runtime && (Traits.Visual.AcceptsChildren || Traits.HostsNativeChildren))
			ExStyle |= WS_EX_CONTROLPARENT;
		Detail::TCommandAccess::TCreationMenu CreationMenu;
		HMENU NativeMenu = reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ControlId_));
		if (Kind_ == TNativeKind::Form && GetMode() == TCreationMode::Runtime && !Design_)
		{
			auto& Form = static_cast<TForm&>(*this);
			Detail::TFormAccess::Creating(Form, Style, ExStyle, NativeParent);
			const bool DefaultPosition = Form.GetPlacement() == TFormPlacement::DefaultPosition;
			UINT DpiX = NativeParent ? GetDpiForWindow(NativeParent) : GetDpiForSystem();
			if (!DefaultPosition && Form.GetPlacement() != TFormPlacement::CenterOwner)
			{
				UINT DpiY;
				const auto Monitor = MonitorFromPoint({ B.Left, B.Top }, MONITOR_DEFAULTTONEAREST);
				const auto Result = GetDpiForMonitor(Monitor, MDT_EFFECTIVE_DPI, &DpiX, &DpiY);
				if (FAILED(Result))
					throw std::system_error(Result, std::system_category(), "Form monitor DPI");
			}
			const TDpi InitialDpi(DpiX);
			CreationMenu.Prepare(Form, InitialDpi);
			NativeMenu = CreationMenu.Handle();
			const auto Client = Detail::TLayoutAccess::ConstrainedClient(Form, std::get<TFormGeometry>(Geometry_).ClientSize);
			const auto Size = Detail::FormOuterPixelSize(Client, InitialDpi, Style, ExStyle, NativeMenu != nullptr);
			B.Width = Size.Width;
			B.Height = Size.Height;
			if (DefaultPosition)
			{
				B.Left = CW_USEDEFAULT;
				B.Top = CW_USEDEFAULT;
			}
		}
		const wchar_t* CreationText = NativeCreationText();
		Detail::TNativeContentAccess::Preparing(*this);
		Detail::TNativeThemeAccess::Preparing(*this);
		if (Widget_ && Widget_->SeparateInputMeaning)
			Detail::TWidgetAccess::ReserveCreation(*Widget_, Widget_->ButtonSource ? 2u : 1u);
		CREATESTRUCTW Params{};
		Params.lpszClass = Class;
		Params.lpszName = CreationText;
		Params.style = Style;
		Params.dwExStyle = ExStyle;
		Params.x = B.Left;
		Params.y = B.Top;
		Params.cx = B.Width;
		Params.cy = B.Height;
		Params.hwndParent = NativeParent;
		Params.hMenu = NativeMenu;
		Params.hInstance = Custom ? Session_->WindowClass.Module() : GetModuleHandleW(nullptr);
		Params.lpCreateParams = Custom ? this : nullptr;
		HWND Window = CreateWindowHandle(Params);
		const DWORD CreationError = GetLastError();
		CreationMenu.Window = Window;
		if (!Window)
		{
			if (CreationFailure_)
				std::rethrow_exception(CreationFailure_);
			throw std::system_error(static_cast<int>(CreationError), std::system_category(), "CreateWindowExW");
		}
		// A custom source is already associated during WM_NCCREATE. A standard
		// child is still this call's unassociated result until the block below.
		const bool Associated =
			Window && (!Custom || (Handle_ == Window && reinterpret_cast<TWinControl*>(GetWindowLongPtrW(Window, GWLP_USERDATA)) == this));
		if (CreationFailure_ || !Self || (Custom && !Associated) || (Design && !Design->Projection.IsValid(Design, Generation)))
		{
			const auto Failure = CreationFailure_;
			if (Associated && IsWindow(Window) && !DestroyWindow(Window))
				FatalNativeCleanup();
			if (Failure)
				std::rethrow_exception(Failure);
			throw std::logic_error("Native creation was superseded before association.");
		}
		CreationMenu.Publish();
		if (Custom_)
			Custom_->InteractionReleased = false;
		if (!Custom)
		{
			Handle_ = Window;
#ifdef DCL_RUNTIME_INSTRUMENTED
			if (Design)
			{
				try
				{
					Detail::Fault(Detail::TDesignFault::Subclass);
				}
				catch (...)
				{
					if (!DestroyWindow(Window))
					{
						FatalNativeCleanup();
					}
					Handle_ = nullptr;
					NativePublished_ = false;
					throw;
				}
			}
#endif
			if (!SetWindowSubclass(Window, &SubclassProcedure, SubclassId, reinterpret_cast<DWORD_PTR>(this)))
			{
				const DWORD Error = GetLastError();
				if (!DestroyWindow(Window))
				{
					FatalNativeCleanup();
				}
				Handle_ = nullptr;
				throw std::system_error(static_cast<int>(Error), std::system_category(), "SetWindowSubclass");
			}
			Session_->SubclassedWindows.emplace(Window, this);
		}
		if (Detail::TNativeAccessibilityAccess::DelegatesToSystemProxy(*this))
			Detail::TNativeAccessibilityAccess::UseSystemProxy(*this);
		const auto Dpi = *GetWindowDpi();
		B = Detail::TLayoutAccess::CreationBounds(*this, Detail::ProjectControlGeometry(*this, Geometry_, Dpi));
		const auto Actual = *GetNativeBounds();
		if (Kind_ == TNativeKind::Form && GetMode() == TCreationMode::Runtime && !Design_)
		{
			auto& Form = static_cast<TForm&>(*this);
			if (NativeMenu)
			{
				// A wrapped menu adds real nonclient rows beyond the single-row frame estimate.
				Detail::TFormAccess::CorrectClientSize(Form);
				const auto Sized = *GetNativeBounds();
				B.Width = Sized.Width;
				B.Height = Sized.Height;
			}
			Detail::TFormAccess::ApplyPlacement(Form, B, !NativeMenu);
		}
		else if (B != Actual || Kind_ == TNativeKind::ComboBox)
			ApplyNativePixelBounds(B);
		else if (Kind_ == TNativeKind::Form)
			Detail::TFormAccess::CorrectClientSize(static_cast<TForm&>(*this));
		if (!Self || Handle_ != Window)
			throw std::logic_error("Native creation geometry was superseded.");
		NativeBounds_ = B == Actual && Kind_ != TNativeKind::ComboBox && Kind_ != TNativeKind::Form ? Actual : *GetNativeBounds();
		Detail::TCommandAccess::Advance(NativeGeneration_);
		if (Kind_ == TNativeKind::Form)
			Detail::TFormAccess::NativePresentationCreated(static_cast<TForm&>(*this));
		NativeState_->ResizePending = Detail::TLayoutAccess::Ready(*this);
		NativeState_->ResizeGeneration = 0;
		NativeState_->LastClient = { -1, -1 };
		if (Kind_ == TNativeKind::Form && GetMode() == TCreationMode::Runtime && !Design_)
			Detail::TFormAccess::Created(static_cast<TForm&>(*this), Window);
		if (Design)
			Design->Projection.Created(*this);
		Detail::TNativeFontAccess::Created(*this);
		if (CreationFailure_)
			std::rethrow_exception(CreationFailure_);
		if (!Self || Handle_ != Window)
			throw std::logic_error("Native creation was superseded.");
		if (Detail::DarkModeEnabled())
			Detail::ApplyWindowTreeColorMode(Window);
		if (Widget_)
		{
			Detail::TWidgetAccess::Created(*this);
		}
		Detail::TRangeAccess::Created(*this);
		if (auto* View = Detail::TChildViewport::Get(Parent_))
			View->Created(*this);
		Detail::TCollectionAccess::Created(*this);
		Detail::TCheckAccess::Created(*this);
		if (NativeOwner_)
			NativeOwner_->Created(*this);
		NativeHandleCreated();
		Detail::TDropTracking::Sync(*this);
		if (Session_->Displays && GetMode() == TCreationMode::Runtime)
			Session_->Displays->DisplayChanged(*this, Window);
		if (Parent_)
			Parent_->NativeChildCreated(*this);
		if (Kind_ == TNativeKind::Button)
			Detail::TButtonAccess::Project(
				static_cast<TButtonControl&>(*this), Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
		if (Design)
		{
			Design->Projection.RequireValid(Design, Generation);
		}
	}

	void TWinControl::CheckRealizationReady() const
	{
		CheckMutable();
		if (IsLoading() || !IsReady())
		{
			throw std::logic_error("Realization requires committed, complete ownership ancestry.");
		}
		Detail::RequirePerMonitorV2Host();
	}

	void Detail::TControlAccess::RealizeIfShowing(TControl& Control, bool RestoreHandle)
	{
		auto* Child = Control.WindowControl();
		if (!Child || Child->Handle_ || !Child->IsApplicationReady())
			return;
		auto* Parent = Child->Parent_;
		if (!Parent || !Parent->Handle_)
			return;
		if (!Parent->NativePublished_)
		{
			// A child added by a creation callback may have missed the parent's child pass.
			Parent->NativeState_->ChildrenAwaitShowing = true;
			return;
		}
		if (RestoreHandle)
		{
			Child->Realize();
			return;
		}
		if (!Child->Visible_)
			return;
		if (IsWindowVisible(Parent->Handle_))
		{
			Child->RealizeTree(true, true);
			return;
		}
		// A native child can remain locally visible while an ancestor is hidden.
		for (; Parent && !IsWindowVisible(Parent->Handle_); Parent = Parent->Parent_)
			Parent->NativeState_->ChildrenAwaitShowing = true;
	}

	void Detail::TControlAccess::ReleaseHiddenPaintResources(TWinControl& Parent) noexcept
	{
		Parent.ReleaseHiddenPaintResources();
		for (auto* Child : Parent.NativeState_->TabList)
		{
			if (Child->Handle_)
				ReleaseHiddenPaintResources(*Child);
		}
	}

	void Detail::TControlAccess::RealizePendingChildren(TWinControl& Parent)
	{
		if (!Parent.NativeState_->ChildrenAwaitShowing || !IsWindowVisible(Parent.Handle_))
			return;
		Parent.NativeState_->ChildrenAwaitShowing = false;
		// Creation can call user code that removes or reparents siblings.
		std::vector<TComponentRef<TWinControl>> Pending;
		for (auto* Control : std::views::reverse(Parent.Controls_))
		{
			auto* Child = Control->WindowControl();
			if (Child && Child->Visible_ && (!Child->Handle_ || Child->NativeState_->ChildrenAwaitShowing))
				Pending.emplace_back(*Child);
		}
		for (const auto& Ref : Pending)
		{
			if (auto* Child = Ref.Get(); Child && Child->Parent_ == &Parent)
			{
				if (Child->Handle_)
					RealizePendingChildren(*Child);
				else
					RealizeIfShowing(*Child);
			}
		}
	}

	void TWinControl::Realize()
	{
		RealizeTree(true, false);
	}

	void TWinControl::RealizeNative(bool PublishCreated)
	{
		RealizeTree(PublishCreated, true);
	}

	void TWinControl::RealizeTree(bool PublishCreated, bool VisibleChildrenOnly)
	{
		Detail::TAccessiblePublicationBatch Accessibility(GetContext());
		Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
		const auto Session = Session_;
		++Session->RealizeDepth;

		struct TDepth
		{
			Detail::TNativeSession& Session;

			~TDepth()
			{
				--Session.RealizeDepth;
			}
		} Depth{ *Session };

		TDispatchScope Dispatch(GetContext());
		CheckRealizationReady();
		const auto Design = Design_;
		std::unique_ptr<Detail::TProjectionRealization> Retained;
		if (Design && Design->Projection.BeginRealization(*this, Retained))
			return;
		if (Kind_ != TNativeKind::Form && !Parent_)
		{
			throw std::logic_error("A child control requires a visual parent.");
		}
		const TComponentRef<TWinControl> Self(*this);
		bool OwnSuppression = !Suppressed_;
		if (OwnSuppression)
			MarkNativeSuppressed(1);
		bool Created = false;
		try
		{
			if (Parent_ && !Parent_->Handle_)
			{
				Parent_->Realize();
			}
			if (!Handle_)
			{
				Created = true;
				CreateHandle();
				if (Kind_ == TNativeKind::Form)
				{
					auto& Form = static_cast<TForm&>(*this);
					Detail::TCommandAccess::Realized(Form);
					if (!Design && GetMode() == TCreationMode::Runtime && Form.GetPlacement() == TFormPlacement::CenterOwner)
					{
						Detail::TFormAccess::ApplyPlacement(Form, *GetNativeBounds());
					}
				}
			}
			{
				// Native child creation appends at the bottom of the sibling stack.
				Detail::TChildCreationLayout Layout;
				auto& Slot = NativeState_->CreatingChildren;

				struct TChildren
				{
					Detail::TChildCreationLayout*& Slot;
					Detail::TChildCreationLayout* Previous;

					~TChildren()
					{
						Slot = Previous;
					}
				} Children{ Slot, std::exchange(Slot, Created ? &Layout : Slot) };

				std::vector<TControl*> Overlays;
				for (auto* Child : std::views::reverse(NativeStackOrder(Controls_, Overlays)))
				{
					if (auto* Window = Child->WindowControl())
					{
						if (GetMode() == TCreationMode::Runtime && !Window->GetVisible() &&
							((VisibleChildrenOnly && Window->ParentRelation_ != TParentRelation::Intrinsic) ||
								(Kind_ == TNativeKind::PageControl && Window->Sheet_)))
							continue;
						if (Created && Window->NativePublished_)
							continue;
						Window->RealizeTree(true, VisibleChildrenOnly);
					}
					else if (Child->Windowless_)
						Detail::TGraphicAccess::Project(static_cast<TGraphicControl&>(*Child));
				}
			}
			if (Created)
			{
				if (!Design && PublishCreated && GetVisible())
				{
					if (Kind_ == TNativeKind::Form)
						Detail::ShowFormWindow(Handle_, SW_SHOW);
					else if (PresentedByParent() && Detail::TDockProjection::IsShown(*this) && IsPresentationVisible())
						ShowWindow(Handle_, SW_SHOW);
				}
				if (Parent_ && !Parent_->NativeState_->CreatingChildren && !Parent_->Creating_)
					Parent_->SynchronizeZOrder();
				if (!Controls_.empty() || Design_)
					SynchronizeZOrder();
			}
			const auto Basis = Detail::TLayoutAccess::Basis(*this);
			if (OwnSuppression)
			{
				const auto Sizes = Detail::TLayoutAccess::PrepareSizes(*this);
				MarkNativeSuppressed(-1);
				OwnSuppression = false;
				Detail::TLayoutAccess::CompleteSizes(Sizes, *Session);
			}
			Detail::TCallbackFailureScope::Check();
			if (!Self || Handle_ != Basis.Window || NativeGeneration_ != Basis.Generation)
				return;
			if (Created && (!NativeState_->Pending || !NativeState_->Queued))
				Detail::TLayoutAccess::RequestProjection(*this);
			if (Session->RealizeDepth == 1)
			{
				Detail::TLayoutAccess::Drain(*Session);
				Detail::TCollectionAccess::Realized(*Session);
			}
			NativePublished_ = true;
			DeferredRetired_ = false;
			if (NativeState_->ChildrenAwaitShowing)
				Detail::TControlAccess::RealizePendingChildren(*this);
			if (Created)
				Detail::NativeAccessibleDialogChanged(*this);
			if (Retained)
				Retained->Finish();
			if (Self && Created)
				NativeHandleRealized();
			if (Self && Kind_ == TNativeKind::Form && !Design && GetMode() == TCreationMode::Runtime)
			{
				auto& Form = static_cast<TForm&>(*this);
				Detail::RefreshNotifiers(*Session_, &Form, true);
			}
		}
		catch (...)
		{
			try
			{
				if (Self && Created)
					ReleaseNative();
			}
			catch (...)
			{
				FatalNativeCleanup();
			}
			if (OwnSuppression)
				MarkNativeSuppressed(-1);
			throw;
		}
	}

	void TWinControl::RecreateHandle()
	{
		TDispatchScope Dispatch(GetContext());
		CheckRealizationReady();
		Detail::TDeferredAccess::ProjectCommandView(*this, TDeferredFailureSource::ControlViews,
			[&]
			{
				Detail::TControlAccess::RecreateHandle(*this, [] {});
			});
	}

	const wchar_t* TWinControl::NativeCreationText() const
	{
		return EffectiveCaption().c_str();
	}

	void TWinControl::ApplyCaption(const std::wstring& Value)
	{
		if (Kind_ == TNativeKind::Button)
		{
			Detail::TButtonAccess::ApplyLocalCaption(static_cast<TButtonControl&>(*this), Value);
			return;
		}
		if (Handle_ && !SetWindowTextW(Handle_, Value.c_str()))
		{
			NativeError("SetWindowTextW");
		}
	}

	void TWinControl::ApplyNativePixelBounds(TPixelBounds Value)
	{
		Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
		if (const auto State = Design_)
		{
			Value = State->Projection.Bounds(*this, Value, std::nullopt);
			State->Projection.Basis(*this, false);
		}
		const bool PreviousApplying = ApplyingBounds_;
		ApplyingBounds_ = true;

		struct TApplying
		{
			bool& Flag;
			bool Previous;

			~TApplying()
			{
				Flag = Previous;
			}
		} Applying{ ApplyingBounds_, PreviousApplying };

		if (Kind_ == TNativeKind::ComboBox && Handle_)
		{
			Detail::TCollectionAccess::ApplyComboBounds(static_cast<TComboBox&>(*this), Value, std::nullopt);
			Detail::TCallbackFailureScope::Check();
			return;
		}
		std::optional<Detail::TFormAccess::TClientFrameUpdate> Frame;
		if (Kind_ == TNativeKind::Form && Handle_)
			Frame.emplace(static_cast<TForm&>(*this));
		if (Handle_)
		{
			if (Kind_ == TNativeKind::Form)
				(void)Detail::TFormAccess::SetNativeBounds(static_cast<TForm&>(*this), Value, SWP_NOZORDER | SWP_NOACTIVATE);
			else
			{
				UINT Flags = SWP_NOZORDER | SWP_NOACTIVATE;
				if (!IsWindowVisible(Handle_))
					Flags |= SWP_NOREDRAW;
				if (Parent_ && Parent_->NativeState_->PendingMoves && !(NativeOwner_ && NativeOwner_->IsMeasured(*this)))
				{
					Parent_->NativeState_->PendingMoves->push_back({ Handle_, Value, Flags });
					return;
				}
				if (!Detail::CallbackNative(
						[&]
						{
							return SetWindowPos(Handle_, nullptr, Value.Left, Value.Top, Value.Width, Value.Height, Flags | SWP_DEFERERASE);
						}))
					NativeError("SetWindowPos");
			}
		}
		if (Frame)
			Frame->Complete();
	}

	void TWinControl::ApplyVisible(bool Value)
	{
		if (Handle_)
		{
			const bool Projected = Design_ ? Design_->Active && PresentedByParent() && Detail::DesignProjectionVisible(GetClassIdentity(), Value)
										   : Value && PresentedByParent() && Detail::TDockProjection::IsShown(*this) && IsPresentationVisible();
			const auto Successor = Projected ? nullptr : Detail::TFormAccess::ActivationSuccessor(Handle_);
			ShowWindow(Handle_, Projected ? SW_SHOW : SW_HIDE);
			Detail::TFormAccess::HandOffActivation(Handle_, Successor);
		}
	}

	void TWinControl::ApplyEnabled(bool Value)
	{
		if (Kind_ == TNativeKind::Button)
		{
			Detail::TButtonAccess::ApplyLocalEnabled(static_cast<TButtonControl&>(*this), Value);
			return;
		}
		if (Handle_)
		{
			if (!Value && GetMode() == TCreationMode::Runtime && !Detail::TFormAccess::DefocusDisabled(*this))
				return;
			const bool ProjectedEnabled = GetMode() == TCreationMode::Design ||
				(Value && Detail::TControlAccess::ParentsEnabled(*this) &&
					!(Kind_ == TNativeKind::Form && Detail::TFormAccess::Leased(static_cast<TForm&>(*this))));
			Detail::TControlAccess::ProjectNativeEnabled(*this, ProjectedEnabled);
		}
		if (Detail::TControlAccess::ParentsEnabled(*this))
			Detail::TControlAccess::ParentEnabledChanged(*this);
	}

	namespace Detail
	{
		bool HasScrollingFrame(HWND Window)
		{
			const auto* Control = TFormAccess::InputControl(Window);
			return Control && Control->GetHandle() == Window && TScrollingAccess::State(*Control);
		}

		constexpr wchar_t ThemedEdgeHot[] = L"Dcl.ThemedEdge.Hot";

		// Window classes that do not theme their client edge get the themed edit border in Light mode.
		static bool ThemedClientEdge(TNativeSession& Session, HWND Window)
		{
			return (GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) && !DarkModeEnabled() && !Session.Colors.GetEnvironment().HighContrast;
		}

		// Both native tracks end at the size box. Continue the same background across their intersection.
		static void PaintScrollCorner(TNativeSession& Session, HWND Window, HDC Dc)
		{
			SCROLLBARINFO Horizontal{ sizeof(Horizontal) }, Vertical{ sizeof(Vertical) };
			RECT Bounds{};
			if (!GetScrollBarInfo(Window, OBJID_HSCROLL, &Horizontal) || !GetScrollBarInfo(Window, OBJID_VSCROLL, &Vertical) ||
				!GetWindowRect(Window, &Bounds))
				return;
			RECT Corner{ Vertical.rcScrollBar.left, Horizontal.rcScrollBar.top, Vertical.rcScrollBar.right, Horizontal.rcScrollBar.bottom };
			OffsetRect(&Corner, -Bounds.left, -Bounds.top);
			const auto Theme = Session.DarkScrollBars.Prepare(GetDpiForWindow(Window));
			if (Theme)
				DrawThemeBackground(Theme->GetHandle(), Dc, SBP_LOWERTRACKVERT, SCRBS_NORMAL, &Corner, nullptr);
		}

		static void PaintThemedClientEdge(TNativeSession& Session, HWND Window, HDC Dc, bool Edit)
		{
			const auto Dpi = GetDpiForWindow(Window);
			const auto Theme = Session.Themes.Prepare(TDpi{ Dpi }, L"EDIT");
			if (!Theme)
				return;
			RECT Bounds{};
			if (!GetWindowRect(Window, &Bounds))
				NativeError("Client edge bounds");
			OffsetRect(&Bounds, -Bounds.left, -Bounds.top);
			const int Edge = GetSystemMetricsForDpi(SM_CXEDGE, Dpi);
			const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
			const int Part = EP_EDITBORDER_NOSCROLL + ((Style & WS_HSCROLL) ? 1 : 0) + ((Style & WS_VSCROLL) ? 2 : 0);
			const int State = !IsWindowEnabled(Window)                          ? EPSN_DISABLED
				: GetFocus() == Window || (Edit && IsChild(Window, GetFocus())) ? EPSN_FOCUSED
				: GetPropW(Window, ThemedEdgeHot)                               ? EPSN_HOT
																				: EPSN_NORMAL;
			TCanvasDcScope Saved(Dc);
			ExcludeClipRect(Dc, Bounds.left + Edge, Bounds.top + Edge, Bounds.right - Edge, Bounds.bottom - Edge);
			if (const auto Result = DrawThemeBackground(Theme->GetHandle(), Dc, Part, State, &Bounds, nullptr); FAILED(Result))
				throw std::system_error(Result, std::system_category(), "DrawThemeBackground");
		}

		// Hot, focus and enabled changes repaint the border.
		static void TrackThemedClientEdge(HWND Window, UINT Message)
		{
			bool Changed = Message == WM_SETFOCUS || Message == WM_KILLFOCUS || Message == WM_ENABLE;
			if (Message == WM_MOUSEMOVE || Message == WM_NCMOUSEMOVE)
			{
				TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE | (Message == WM_NCMOUSEMOVE ? TME_NONCLIENT : 0u), Window };
				TrackMouseEvent(&Track);
				if (!GetPropW(Window, ThemedEdgeHot))
				{
					SetPropW(Window, ThemedEdgeHot, reinterpret_cast<HANDLE>(1));
					Changed = true;
				}
			}
			else if (Message == WM_MOUSELEAVE || Message == WM_NCMOUSELEAVE)
			{
				if (PointerOutside(Window))
					Changed = RemovePropW(Window, ThemedEdgeHot) != nullptr;
			}
			else if (Message == WM_NCDESTROY)
				RemovePropW(Window, ThemedEdgeHot);
			if (Changed)
				RedrawWindow(Window, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_NOCHILDREN);
		}
	}

	bool TWinControl::NativeMessage(UINT, WPARAM, LPARAM, LRESULT&)
	{
		return false;
	}

	bool TWinControl::ReflectedMessage(UINT, WPARAM, LPARAM, LRESULT&)
	{
		return false;
	}

	TWinControl* TWinControl::NotificationSource(HWND Child) const
	{
		const auto Found = Session_->SubclassedWindows.find(Child);
		if (Found == Session_->SubclassedWindows.end())
			return nullptr;
		auto* Control = Found->second;
		return Control->Handle_ == Child && Control->Parent_ == this && ::GetParent(Child) == Handle_ ? Control : nullptr;
	}

	LRESULT TWinControl::DispatchWindowMessage(Detail::TWindowMessage& Event)
	{
		const TComponentRef<TWinControl> Self(*this);
		const bool WasLive = static_cast<bool>(Self);
		auto Result = HandleWindowMessage(Event);
		if (WasLive && !Self)
			return Result;
		if (Event.Id == WM_NCHITTEST)
			Result = Detail::TControlInputAccess::HitTest(*this, Event.Window, Event.LParam, Result);
		// Native cue updates can paint immediately while the parent is still updating the
		// themed background. Queue a normal paint after the new cue state has propagated.
		if (Event.Id == WM_UPDATEUISTATE && Self && Handle_ == Event.Window)
			InvalidateRect(Event.Window, nullptr, TRUE);
		if (Event.Id == WM_SETFONT && Self && Handle_ == Event.Window)
			Detail::TNativeFontAccess::Installed(*this, Event.Window, Event.Subclass);
		Detail::TFormAccess::DpiAfter(*this, Event.Id);
		return Result;
	}

	bool TWinControl::ReflectedQuery(UINT, WPARAM, LPARAM, LRESULT&)
	{
		return false;
	}

	bool TWinControl::NativeNotificationsEnabled() const
	{
		return !Suppressed_ && IsApplicationReady();
	}

	LRESULT TWinControl::ProcessMessage(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, bool Subclass)
	{
		if (Message == WM_NCCREATE && !Subclass)
		{
			SetLastError(0);
			if (!SetWindowLongPtrW(Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this)) && GetLastError() != 0)
			{
				NativeError("SetWindowLongPtrW");
			}
			Handle_ = Window;
		}
		Detail::TWindowMessage Event{ Window, Message, WParam, LParam, Subclass };
		return DispatchWindowMessage(Event);
	}

	LRESULT TWinControl::HandleWindowMessage(Detail::TWindowMessage& Event)
	{
		const auto Window = Event.Window;
		const auto Message = Event.Id;
		auto WParam = Event.WParam;
		const auto LParam = Event.LParam;
		const auto Subclass = Event.Subclass;
		// The dialog manager can restyle buttons after focus has moved. Its command
		// IDs need not be the control IDs of the form's configured buttons.
		if (Message == BM_SETSTYLE && Kind_ == TNativeKind::Button)
		{
			if (auto* Push = Detail::TComponentAccess::As<TButton>(this))
				WParam = Detail::TCheckAccess::ButtonStyle(*Push);
		}
		if (Message == WM_WINDOWPOSCHANGED && (reinterpret_cast<const WINDOWPOS*>(LParam)->flags & SWP_HIDEWINDOW) && !IsWindowVisible(Window))
			Detail::TControlAccess::ReleaseHiddenPaintResources(*this);
		if (Message == WM_WINDOWPOSCHANGED && NativeState_->ChildrenAwaitShowing && NativePublished_ &&
			(reinterpret_cast<const WINDOWPOS*>(LParam)->flags & SWP_SHOWWINDOW))
		{
			Detail::TControlAccess::RealizePendingChildren(*this);
		}
		if (Message == WM_WINDOWPOSCHANGED && !Session_->StatusBars.empty())
		{
			const auto Flags = reinterpret_cast<const WINDOWPOS*>(LParam)->flags;
			if (!(Flags & SWP_NOMOVE) || !(Flags & SWP_NOSIZE) || (Flags & SWP_FRAMECHANGED))
				Detail::TBarAccess::UpdateGrips(*Session_, Window);
		}
		Detail::TNativeFontDelivery FontDelivery{ Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Strict };
		Detail::TNativeImageDelivery ImageDelivery;
		Detail::TNativeColorConsumer* ColorDelivery = nullptr;
		const auto Default = [&]
		{
			Detail::TNativeCommandDrain::TNativeLoop Native(Detail::NativeCommandDrain);
			const auto Result = Message == WM_SETFONT
				? Detail::TNativeFontAccess::Default(*this, Window, Message, WParam, LParam, Subclass, FontDelivery)
				: ColorDelivery ? Detail::TNativeContentAccess::ColorDefault(*this, Window, Message, WParam, LParam, Subclass, *ColorDelivery)
								: Detail::TCollectionAccess::ImageDefault(*this, Window, Message, WParam, LParam, Subclass, ImageDelivery);
			Event.Defaulted = true;
			return Result;
		};
		if ((Message == WM_NCPAINT || (Message == WM_PRINT && (LParam & PRF_NONCLIENT))) && NativeState_->Scrolling && Detail::DarkModeEnabled() &&
			!Session_->Colors.GetEnvironment().HighContrast &&
			(GetWindowLongPtrW(Window, GWL_STYLE) & (WS_CHILD | WS_HSCROLL | WS_VSCROLL)) == (WS_CHILD | WS_HSCROLL | WS_VSCROLL))
		{
			const auto Result = Default();
			const TWindowDc Dc(Window, Message, WParam);
			Detail::PaintScrollCorner(*Session_, Window, Dc.Value);
			return Result;
		}
		using TEdge = Detail::TNativeControlState::TEdge;
		if (NativeState_->Edge != TEdge::Native && (Message == WM_NCDESTROY || Detail::ThemedClientEdge(*Session_, Window)))
		{
			if (Message == WM_NCPAINT || (Message == WM_PRINT && (LParam & PRF_NONCLIENT)))
			{
				LRESULT Result{};
				{
					Detail::TClientEdgeClip Clip(Window, Message, WParam);
					Result = Default();
				}
				const TWindowDc Dc(Window, Message, WParam);
				Detail::PaintThemedClientEdge(*Session_, Window, Dc.Value, NativeState_->Edge == TEdge::Edit);
				return Result;
			}
			if (!NativeState_->Scrolling)
				Detail::TrackThemedClientEdge(Window, Message);
		}
		if ((Message == WM_NOTIFY || Message == WM_DRAWITEM) && LParam)
		{
			const auto Child =
				Message == WM_NOTIFY ? reinterpret_cast<NMHDR*>(LParam)->hwndFrom : reinterpret_cast<DRAWITEMSTRUCT*>(LParam)->hwndItem;
			LRESULT Result{};
			if (auto* Source = NotificationSource(Child); Source && Source->ReflectedQuery(Message, WParam, LParam, Result))
				return Result;
		}
		if (Message == WM_MEASUREITEM && LParam)
		{
			const auto* Pending = Detail::TPendingItemMeasure::Active;
			LRESULT Result{};
			if (Pending && Pending->Parent == Window && Pending->Id == WParam && Pending->Source && Pending->Source.Get()->GetParent() == this &&
				Pending->Source.Get()->ReflectedQuery(Message, WParam, LParam, Result))
				return Result;
		}
		if (Message == WM_GETOBJECT)
		{
			if (Detail::TNativeAccessibilityAccess::DelegatesToSystemProxy(*this))
				return Default();
			if (const auto Result = Detail::TNativeAccessibilityAccess::Expose(*this, Window, WParam, LParam))
				return *Result;
		}
		if (Message == Detail::AccessibilityCommandMessage)
		{
			Detail::TNativeAccessibilityAccess::DrainCommands(*this);
			return 0;
		}
		if (Message == WM_NCDESTROY || (Message == WM_SHOWWINDOW && !WParam) ||
			(Message == WM_WINDOWPOSCHANGED && (reinterpret_cast<WINDOWPOS*>(LParam)->flags & SWP_HIDEWINDOW)))
			Detail::CancelTargetHints(*this);
		else if (Message == WM_WINDOWPOSCHANGED && !Session_->ActiveHints.empty())
			Detail::CheckHintReadiness(*Session_);
		if (Message == WM_NCDESTROY)
		{
			const auto Design = Design_;
			if (Session_->Displays)
				Session_->Displays->DisplayChanged(*this, nullptr);
			NativeHandleDestroyed();
			const auto FontLifetime = NativeFont_;
			RetireDestroyedWindow();
			if (Subclass)
			{
				if (!RemoveWindowSubclass(Window, &SubclassProcedure, SubclassId))
				{
					FatalNativeCleanup();
				}
			}
			else
			{
				SetLastError(0);
				if (!SetWindowLongPtrW(Window, GWLP_USERDATA, 0) && GetLastError() != 0)
				{
					FatalNativeCleanup();
				}
			}
			if (Session_->RunningId == GetIdentity())
			{
				Session_->Wake();
			}
			const auto Result = Default();
			if (Design)
				Design->Projection.Destroyed(Design);
			return Result;
		}
		if (Message >= 0xc000 && Message == Detail::ColorChangeMessage())
		{
			Session_->ColorModeChanged();
			return 0;
		}
		FontDelivery = Detail::TNativeFontAccess::Observe(*this, Window, Message, WParam, LParam);
		ImageDelivery = Detail::TCollectionAccess::ObserveImageDelivery(*this, Window, Message, WParam, LParam);
		ColorDelivery = Detail::TNativeContentAccess::ObserveColor(*this, Window, Message, WParam, LParam);
		if (Message == WM_GETFONT && NativeFont_)
		{
			const auto& State = *NativeFont_;
			return reinterpret_cast<LRESULT>(State.Override ? State.Borrowed : State.Managed->GetHandle());
		}
		if (Message == WM_ACTIVATEAPP)
		{
			const auto Session = Session_;
			if (!WParam)
				if (const auto State = Session->Design.lock())
					State->Projection.Deactivate(State, Window);
			const auto Result = Default();
			return Result;
		}
		if (Message == WM_SIZE && Handle_ == Window && Suppressed_ && Session_->RealizeDepth && Detail::TLayoutAccess::Ready(*this))
			NativeState_->ResizePending = true;
		LRESULT ScrollResult = 0;
		if (Detail::TScrollingAccess::Message(*this, Window, Message, WParam, LParam, ScrollResult))
			return ScrollResult;
		LRESULT DesignResult = 0;
		// A design preview suppresses user notifications but still renders native controls.
		if (Message == WM_NOTIFY && LParam && reinterpret_cast<const NMHDR*>(LParam)->code == NM_CUSTOMDRAW && Detail::DarkModeEnabled())
		{
			if (Detail::DarkNativeCustomDraw(LParam, DesignResult, &Session_->DarkButtons))
				return DesignResult;
		}
		if (Design_ && Design_->Projection.Message(*this, Window, Message, WParam, LParam, DesignResult))
		{
			Event.DesignHandled = true;
			return DesignResult;
		}
		const bool PaintMessage = Message == WM_PAINT || Message == WM_PRINT || Message == WM_PRINTCLIENT || Message == WM_ERASEBKGND;
		if (!Custom_ && PaintMessage && NativeMessage(Message, WParam, LParam, DesignResult))
			return DesignResult;
		if (const auto Composed = Detail::TGraphicAccess::Compose(*this, Window, Message, WParam, LParam, Subclass))
			return *Composed;
		if (Custom_ && Message == WM_PAINT)
		{
			if (IsReady() &&
				((!Suppressed_ && !Detail::TFormAccess::PresentationDeliveryHeld(*this)) || Detail::TFormAccess::PresentationPaint(*this)))
				return Detail::TCustomAccess::PaintWindow(*static_cast<TCustomControl*>(this), Window);
			return Default();
		}
		const bool PaintsClient = !Custom_ && (!Subclass || NativeState_->PaintsNativeClient);
		if (PaintsClient && NativeFont_)
		{
			if (Message == WM_PAINT)
				return Detail::TCustomAccess::PaintWindow(*this, Window);
			// Child theme requests and callers supplying a memory DC still receive
			// the complete background. Our own window DC is filled in WM_PAINT.
			if (Message == WM_ERASEBKGND && WindowFromDC(reinterpret_cast<HDC>(WParam)) == Window)
				return 1;
		}
		// Native peers print their own foreground. Framework windows that paint their
		// client during erase must also supply it when a themed child asks for it.
		if (Message == WM_ERASEBKGND || (Message == WM_PRINTCLIENT && PaintsClient))
		{
			const auto Dc = reinterpret_cast<HDC>(WParam);
			std::optional<Detail::TCanvasDcScope> PrintDc;
			if (Message == WM_PRINTCLIENT)
				PrintDc.emplace(Dc);
			if (Detail::TNativeContentAccess::PaintClient(*this, Dc))
				return Message == WM_ERASEBKGND ? 1 : 0;
			if (PaintsClient)
			{
				RECT Client{};
				GetClientRect(Window, &Client);
				Detail::TNativeContentAccess::PaintParentBackground(*this, Dc, Client);
				if (Design_)
					Design_->Projection.PaintGrid(*this, Dc, {});
				return Message == WM_ERASEBKGND ? 1 : 0;
			}
		}
		if (Message == WM_ERASEBKGND && Design_ && !Custom_)
		{
			const auto Result = Default();
			if (Result && Design_)
				Design_->Projection.PaintGrid(*this, reinterpret_cast<HDC>(WParam), {});
			return Result;
		}
		const bool NativeIntrinsicSize = Message == WM_SIZE && Detail::TCollectionAccess::ClientDependentIntrinsic(*this);
		LRESULT NativeSizeResult = 0;
		if (NativeIntrinsicSize)
		{
			const TComponentRef<TWinControl> Self(*this);
			NativeSizeResult = Default();
			if (!Self || Self.Get()->Handle_ != Window)
				return NativeSizeResult;
		}
		if (Custom_ && GetMode() == TCreationMode::Design && Detail::TCustomAccess::DesignInput(Message))
			return Default();

		if (GetMode() == TCreationMode::Runtime &&
			(Detail::WidgetUserInput(Message) || Message == BM_CLICK || Message == WM_COMMAND || Message == WM_NOTIFY) &&
			!Detail::TFormAccess::Input(*this))
			return 0;
		std::optional<Detail::TPopupAccess::TRequest> Request;
		if (Message == WM_CONTEXTMENU && Request.emplace().Message(*this, Window, WParam, LParam))
			return 0;
		if (Message == Detail::LayoutMessage)
		{
			Detail::TLayoutAccess::DeliverWake(*this, Window, WParam, LParam);
			return 0;
		}
		if (const auto* Design = Detail::TDesignConstruction::For(*this); Design &&
			(NativeOwner_ ? !NativeOwner_->Working : Widget_ && !Widget_->Suppression) &&
			Design->BlocksInput(*this, Message, Design_ != nullptr, ColorDelivery != nullptr))
			return 0;
		if (NativeOwner_ && Detail::TNativeControlOwnerAccess::Stale(*this, Window, Message))
			return 0;
		if (NativeOwner_ && NativeOwner_->Message(*this, Window, Message, WParam, LParam, DesignResult, FontDelivery))
			return DesignResult;
		if (Detail::TWidgetAccess::DispatchStale(*Session_, Window, Message, WParam, LParam))
		{
			return 0;
		}
		if (Detail::WidgetUserInput(Message) && !Detail::TCollectionAccess::InputActive(*this))
			return 0;
		if (Message == WM_SETFONT && NativeSetFont(WParam, LParam, DesignResult, FontDelivery))
			return DesignResult;
		if (!Custom_ && !PaintMessage && NativeMessage(Message, WParam, LParam, DesignResult))
			return DesignResult;
		if (Detail::TNativeContentAccess::ControlColor(*this, Message, WParam, LParam, DesignResult))
			return DesignResult;
		if (Detail::DarkModeEnabled() && Detail::DarkControlColor(Message, WParam, LParam, DesignResult))
			return DesignResult;
		if (Custom_ && Message == WM_SETFONT && NativeMessage(Message, WParam, LParam, DesignResult))
			return DesignResult;
		if (Custom_ && (Suppressed_ || Detail::TFormAccess::PresentationDeliveryHeld(*this)) && IsReady() &&
			(Message == WM_PRINTCLIENT || Message == WM_ERASEBKGND) && Detail::TFormAccess::PresentationPaint(*this) &&
			Detail::TCustomAccess::Message(*static_cast<TCustomControl*>(this), Window, Message, WParam, LParam, DesignResult))
			return DesignResult;
		if (!Suppressed_ && !Detail::TFormAccess::PresentationDeliveryHeld(*this, Message) && IsReady())
		{
			if (Custom_ && Detail::TCustomAccess::Message(*static_cast<TCustomControl*>(this), Window, Message, WParam, LParam, DesignResult))
				return DesignResult;
			if (Message == WM_SIZE && Detail::TLayoutAccess::Ready(*this) && !(NativeOwner_ && NativeOwner_->Working))
			{
				const auto Session = Session_;
				const auto Basis = Detail::TLayoutAccess::Basis(*this);
				if (Basis.Window != Window || !Detail::TLayoutAccess::NativeMessage(*this, true))
					return 0;
				if (!Detail::TLayoutAccess::Current(Basis))
					return 0;
			}
			if (Detail::TNativeControlOwnerAccess::NotifyParent(*this, Message, WParam, LParam, DesignResult))
				return DesignResult;
			if ((Message == WM_NOTIFY || Message == WM_HSCROLL || Message == WM_VSCROLL) && LParam)
			{
				auto* Source =
					NotificationSource(Message == WM_NOTIFY ? reinterpret_cast<const NMHDR*>(LParam)->hwndFrom : reinterpret_cast<HWND>(LParam));
				if (Source && Source->ReflectedMessage(Message, WParam, LParam, DesignResult))
					return DesignResult;
			}
			if (Message == WM_COMMAND && LParam)
			{
				const HWND Child = reinterpret_cast<HWND>(LParam);
				auto* Control = NotificationSource(Child);
				if (Control && static_cast<unsigned>(GetDlgCtrlID(Child)) == LOWORD(WParam) && Control->NativeNotificationsEnabled() &&
					(!Control->Widget_ || !Control->Widget_->Suppression) && Detail::TCollectionAccess::InputActive(*Control) &&
					Control->ReflectedMessage(Message, WParam, LParam, DesignResult))
					return DesignResult;
			}
			if ((Message == WM_MOVE || Message == WM_SIZE) && !ApplyingBounds_ && !Creating_ && !(Design_ && Design_->Root.Get() == this))
			{
				RECT Rectangle{};
				if (!GetWindowRect(Window, &Rectangle))
				{
					NativeError("GetWindowRect");
				}
				if (Parent_)
				{
					SetLastError(0);
					if (!MapWindowPoints(HWND_DESKTOP, Parent_->Handle_, reinterpret_cast<POINT*>(&Rectangle), 2) && GetLastError() != 0)
					{
						NativeError("MapWindowPoints");
					}
				}
				SynchronizeNativePixelBounds({ Rectangle.left, Rectangle.top, Rectangle.right - Rectangle.left, Rectangle.bottom - Rectangle.top });
			}
		}
		if (Message != WM_SETFONT && !Suppressed_ && !Detail::TFormAccess::PresentationDeliveryHeld(*this, Message) && IsReady() && Custom_)
		{
			if (NativeMessage(Message, WParam, LParam, DesignResult))
				return DesignResult;
			// A key-specific reply has priority over the control's general dialog flags.
			if (Message == WM_GETDLGCODE)
			{
				if (const auto Code = GetDialogCode())
					return Code;
			}
		}
		return NativeIntrinsicSize ? NativeSizeResult : Default();
	}

	LRESULT TWinControl::Callback(TWinControl& Control, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, bool Subclass)
	{
		if (Message == WM_DESTROY)
		{
			try
			{
				Detail::TDropTracking::Changed(Control);
				Detail::TDropTracking::Sync(Control, true);
			}
			catch (...)
			{
				Control.Session_->Report(std::current_exception());
			}
			Detail::TNativeFontAccess::Destroying(Control, Window);
			Detail::TNativeAccessibilityAccess::ClearAnnotations(Control, Window);
		}
		if (Subclass && !Control.NativeState_->Self)
		{
			const auto State = Control.NativeState_;
			if (Message == WM_DESTROY)
			{
				Detail::TNativeAccessibilityAccess::Destroyed(Window, State->AccessibilityWindow);
				DWORD_PTR Association = 0;
				if (!GetWindowSubclass(Window, &SubclassProcedure, SubclassId, &Association) || Association != reinterpret_cast<DWORD_PTR>(&Control))
					return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				State->DisposedWindowDestroyed = true;
				if (!RemoveWindowSubclass(Window, &SubclassProcedure, SubclassId))
					FatalNativeCleanup();
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}
		auto Session = Control.Session_;
		const auto FontLifetime = Detail::TNativeFontAccess::Pin(Control);
		const auto AccessibilityLifetime = Detail::TNativeAccessibilityAccess::WindowState(Control);
		const auto Design = Control.Design_;
		const bool Building = Design && Design->Building;
		// Creating callbacks have the enclosing Realize dispatch's physical lifetime.
		// Ordinary callbacks may reclaim their source before this catch executes.
		auto* CreationFailure = Control.Creating_ ? &Control.CreationFailure_ : nullptr;
		const TComponentRef<TWinControl> InputSource(Control);
		try
		{
			TDispatchScope Dispatch(Control.GetContext());
			TComponentRef<TWinControl> Self(Control);
			const bool InputLiveAtEntry = static_cast<bool>(Self);
			if ((Message == WM_ENABLE || Message == WM_SHOWWINDOW) && !WParam)
				Detail::TDropTracking::Changed(Control);
			if (Control.NativeState_->ThemeDeferred &&
				((Message == WM_SHOWWINDOW && WParam) ||
					((Message == WM_WINDOWPOSCHANGING || Message == WM_WINDOWPOSCHANGED) &&
						(reinterpret_cast<const WINDOWPOS*>(LParam)->flags & SWP_SHOWWINDOW))))
			{
				Detail::TFormAccess::ShowAppearance(Control);
				if (!Self || Control.Handle_ != Window)
					return 0;
			}
			if (Message == WM_SETFOCUS && GetFocus() == Window)
				Detail::TFormAccess::RememberFocus(Control, Window);
			if (Message == WM_KILLFOCUS)
				Detail::TNativeAccessibilityAccess::FocusLost(Control);
			const auto Result = [&]() -> LRESULT
			{
				Detail::TAccessiblePublicationBatch Accessibility(Control.GetContext());
				if (Message == WM_GETDLGCODE && WParam == VK_ESCAPE && Detail::GestureCaptured())
					return DLGC_WANTMESSAGE;
				if (Message == WM_DESTROY)
				{
					Control.NativeWindowDestroying();
					Detail::TNativeAccessibilityAccess::DisconnectForDestruction(Control);
					if (!Self || Control.Handle_ != Window || Detail::TNativeAccessibilityAccess::WindowState(Control) != AccessibilityLifetime)
					{
						Detail::TNativeAccessibilityAccess::Destroyed(Window, AccessibilityLifetime);
						return LRESULT{ 0 };
					}
					Control.NativePublished_ = false;
					Detail::TNativeAccessibilityAccess::Retire(Control);
					Detail::TNativeAccessibilityAccess::Destroyed(Window, AccessibilityLifetime);
				}
				Detail::TFormAccess::TPresentationNotification Notification(Control, Message);
				if (!Detail::TFormAccess::PrepareInput(Control, Window, Message, WParam, LParam))
					return 0;
				// Data retrieval can run application callbacks, but it does not dispatch input to the parent.
				if (Message == WM_NOTIFY && LParam)
				{
					auto& Notice = *reinterpret_cast<NMHDR*>(LParam);
					LRESULT Result{};
					if (auto* Source = Control.NotificationSource(Notice.hwndFrom); Source && Source->NativeDataRequest(Notice, Result))
						return Result;
				}
				Detail::TNativeColorConsumer Colors(Control);
				// Custom paint can publish accessibility changes and retire its source. It needs no input dispatch.
				if (Control.Custom_ && Message == WM_PAINT)
					return Control.ProcessMessage(Window, Message, WParam, LParam, Subclass);
#ifdef DCL_RUNTIME_INSTRUMENTED
				if (Building && Message == WM_NCCREATE)
				{
					Detail::Fault(Detail::TDesignFault::Association);
				}
#endif
				if (!Detail::TFormAccess::DpiBefore(Control, Message, WParam, LParam))
					return 0;
				if (InputLiveAtEntry && !Self)
					return 0;
				const auto InputNative = Control.NativeGeneration_;
				const auto InputHandle = Control.Handle_;
				if (InputLiveAtEntry && !Design && Control.GetMode() == TCreationMode::Runtime)
				{
					if (auto Result = Control.GetTouch().NativeMessage(Control, Window, Message, WParam, LParam))
						return *Result;
					if (!Self || Control.Handle_ != InputHandle)
						return 0;
				}
				Detail::TPointerMessagePosition Pointer(*Control.Session_, Window, Message, LParam);
				if (const auto* Dock = Detail::TDockProjection::Get(Control))
				{
					if (auto Drag = Dock->Message(Control, Window, Message, WParam, LParam))
						return *Drag;
				}
				else if (Message == WM_LBUTTONDOWN && Control.IsApplicationReady() && Control.GetEnabled() &&
					Control.BeginItemDrag({ GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) }))
					return 0;
				if (InputLiveAtEntry && (!Self || Control.Handle_ != InputHandle || Control.NativeGeneration_ != InputNative))
					return 0;
				if (InputLiveAtEntry && Control.Handle_ == Window &&
					Detail::TControlInputAccess::SharedPointer(Control, Window, Message, WParam, LParam))
					return TRUE;
				if (InputLiveAtEntry && (!Self || Control.Handle_ != InputHandle || Control.NativeGeneration_ != InputNative))
					return 0;
				if (const auto Routed = Detail::TGraphicAccess::Input(Control, Window, Message, WParam, LParam))
					return *Routed;
				Detail::TControlInputFrame Input(Control, Window, Message, WParam, LParam);
				if (InputLiveAtEntry && (!Self || Control.Handle_ != InputHandle || Control.NativeGeneration_ != InputNative))
					return 0;
				if (!Input.Before(WParam))
					return 0;
				auto Result = Control.ProcessMessage(Window, Message, WParam, LParam, Subclass);
				if (InputLiveAtEntry && !Self)
					return Result;
				Notification.Complete();
				if (Self && Self.Get()->GetHandle() == Window)
				{
					switch (Message)
					{
						case WM_SETFOCUS:
						case WM_KILLFOCUS:
							Detail::TNativeAccessibilityAccess::SourceChanged(*Self.Get(), TAccessibleChangeKind::State);
							break;
						case WM_SETTEXT:
						case WM_MOVE:
						case WM_SIZE:
						case WM_SHOWWINDOW:
						case WM_ENABLE:
						case WM_VSCROLL:
						case WM_HSCROLL:
						case WM_MOUSEWHEEL:
						case WM_MOUSEHWHEEL:
						case WM_SETFONT:
							Detail::TNativeAccessibilityAccess::PhysicalChanged(*Self.Get(), TAccessibleChangeKind::State);
							break;
					}
				}
				Input.After();
				if (Message == WM_LBUTTONDOWN && Self && Control.GetHandle() == Window && Control.NativeGeneration_ == InputNative &&
					Control.GetDragMode() == TDragMode::Automatic && Control.GetDragKind() != TDragKind::Dock && !Session->Drag)
					if (const auto* Dock = Detail::TDockProjection::Get(Control))
						Dock->AfterPress(Control, WParam, LParam, Input.NativeDrag);
				return Result;
			}();
			Detail::TNativeAccessibilityAccess::Drain();
			Detail::TNativeAccessibilityAccess::WakeCommands(Session);
			// ProcessMessage returns immediately after invoking application code.
			// Only the captured session/scope is used on an expired source.
			if (!Self)
			{
				return Result;
			}
			return Result;
		}
		catch (...)
		{
			if (auto* Live = InputSource.Get())
				Detail::TControlInputAccess::Retire(*Live);
			if (CreationFailure)
			{
				if (!*CreationFailure)
					*CreationFailure = std::current_exception();
			}
			else if (Building)
			{
				Design->CreationError = std::current_exception();
			}
			else if (Message == WM_DPICHANGED || Message == WM_DPICHANGED_BEFOREPARENT || Message == WM_DPICHANGED_AFTERPARENT ||
				Message == WM_THEMECHANGED || Message == WM_SETTINGCHANGE || Message == WM_SYSCOLORCHANGE || Message == WM_FONTCHANGE)
				Detail::TFormAccess::FailDpiTransition(Control, std::current_exception());
			else if (Detail::TCallbackFailureScope::Capture(std::current_exception()))
			{
			}
			else
			{
				Session->Report(std::current_exception());
			}

			return Message == WM_NCCREATE ? FALSE : Message == WM_CREATE ? -1 : 0;
		}
	}

	LRESULT CALLBACK TWinControl::WindowProcedure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
	{
		Detail::TModalPublicationCallback Publication(Message);
		auto* Control = reinterpret_cast<TWinControl*>(GetWindowLongPtrW(Window, GWLP_USERDATA));
		if (Message == WM_NCCREATE)
		{
			const auto& Creation = *reinterpret_cast<CREATESTRUCTW*>(LParam);
			Control = Creation.dwExStyle & WS_EX_MDICHILD
				? reinterpret_cast<TWinControl*>(static_cast<MDICREATESTRUCTW*>(Creation.lpCreateParams)->lParam)
				: static_cast<TWinControl*>(Creation.lpCreateParams);
		}
		return Control ? Callback(*Control, Window, Message, WParam, LParam, false) : DefWindowProcW(Window, Message, WParam, LParam);
	}

	LRESULT CALLBACK TWinControl::SubclassProcedure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR, DWORD_PTR Data)
	{
		Detail::TModalPublicationCallback Publication(Message);
		auto& Control = *reinterpret_cast<TWinControl*>(Data);
		if (Message == WM_NCDESTROY)
			Control.Session_->SubclassedWindows.erase(Window);
		// Native report queries do not change input, selection, layout or accessibility state.
		// A data request may call application code through the parent notification. Pin its dispatch lifetime.
		if (Message == WM_GETOBJECT && Control.NativeState_->AnnotateSystemProxy)
			return DefSubclassProc(Window, Message, WParam, LParam);
		LRESULT Result{};
		if (Control.NativeQuery(Window, Message, WParam, LParam, Result))
			return Result;
		return Callback(Control, Window, Message, WParam, LParam, true);
	}

	void TForm::DiscardCreationMenu(HWND Window, Detail::TNativeMenu& Menu) noexcept
	{
		const auto Handle = Menu.Handle();
		if (Window && GetMenu(Window) == Handle && !SetMenu(Window, nullptr))
			FatalNativeCleanup();
		if (!IsMenu(Handle))
			Menu.WindowDestroyed();
	}

	bool TForm::HasDirectMainMenu() const noexcept
	{
		return FormStyle_ != TFormStyle::MDIForm && FormStyle_ != TFormStyle::MDIChild;
	}

	bool TForm::NeedsMainMenuAttachment(HWND Window, HMENU Menu) const noexcept
	{
		return HasDirectMainMenu() && GetMenu(Window) != Menu;
	}

	void TForm::VerifyMainMenu(HWND Window, HMENU Menu) const
	{
		if (auto* Frame = Detail::TEmbeddedFrame::Get(Window); NeedsMainMenuAttachment(Window, Menu) && !(Frame && Frame->UsesMenu(Window, Menu)))
			throw std::logic_error("The main menu attachment changed outside its owner.");
	}

	void TForm::InstallMainMenu(HWND Window, HMENU Menu)
	{
		if (!HasDirectMainMenu())
		{
			RefreshMainMenu();
			return;
		}
		if (GetMenu(Window) != Menu &&
			!Detail::CallbackNative(
				[&]
				{
					return SetMenu(Window, Menu);
				}))
			NativeError("Attach form menu");
	}

	void TForm::ReleaseMainMenu(HWND Window, Detail::TNativeMenu* Menu, bool Destroyed)
	{
		if (HasDirectMainMenu() && Menu)
		{
			if (Destroyed)
				Menu->WindowDestroyed();
			else if (Window && GetMenu(Window) == Menu->Handle())
				InstallMainMenu(Window, nullptr);
		}
		else if (!Destroyed && Menu)
		{
			if (FormStyle_ == TFormStyle::MDIForm)
				Detail::TFormAccess::RefreshMDIMenu(*this, Menu);
			else if (auto* Frame = Presentation_->DocumentFrame.Get())
				Detail::TFormAccess::RefreshMDIMenu(*Frame, Menu);
		}
	}

	void TForm::RefreshMainMenu()
	{
		Detail::TFormAccess::MDIMenuPublished(*this);
	}

	void TForm::NativeWindowDestroying()
	{
		if (Presentation_->MergedMenu)
			Detail::TFormAccess::RemoveMDIMenu(*this);
		Detail::TCommandAccess::WindowDestroying(*this);
	}

	DWORD TDrawGrid::AdditionalWindowStyle() const noexcept
	{
		return WS_HSCROLL | WS_VSCROLL | WS_CLIPCHILDREN;
	}

	DWORD TCheckListBox::AdditionalWindowStyle() const noexcept
	{
		return LBS_OWNERDRAWFIXED | LBS_HASSTRINGS;
	}

	DWORD TPageControl::AdditionalWindowStyle() const noexcept
	{
		return Detail::TTabAccess::Placement(Pages_->Position);
	}

	DWORD TTabbedNotebook::AdditionalWindowStyle() const noexcept
	{
		return TNotebook::AdditionalWindowStyle() | TCS_MULTILINE | TCS_FIXEDWIDTH | TCS_OWNERDRAWFIXED;
	}

	void TCustomTabs::NativeHandleCreated()
	{
		TWinControl::NativeHandleCreated();
		if (Position_ != TTabPosition::Top || (AdditionalWindowStyle() & TCS_OWNERDRAWFIXED))
			SetWindowTheme(GetHandle(), L"", L"");
		Detail::TTabAccess::Project(*this);
	}

	void TLinkLabel::NativeHandleCreated()
	{
		TWinControl::NativeHandleCreated();
		Detail::TTextControlAccess::Created(*this);
	}

	void TRichEdit::NativeHandleCreated()
	{
		TWinControl::NativeHandleCreated();
		Detail::TTextControlAccess::Created(*this);
	}

	void THeaderControl::NativeHandleCreated()
	{
		TWinControl::NativeHandleCreated();
		Detail::THeaderAccess::Project(*this);
	}

	void TCoolBar::NativeHandleCreated()
	{
		TPanel::NativeHandleCreated();
		Detail::TBandAccess::Project(*this);
	}

	void TRichEdit::NativeHandleReleasing()
	{
		if (HandleAllocated() && TComponentRef<TRichEdit>(*this))
			Detail::TTextControlAccess::Retain(*this);
		TWinControl::NativeHandleReleasing();
	}

	void TCoolBar::NativeChildCreated(TWinControl&)
	{
		Detail::TBandAccess::Project(*this);
	}

	void TWinControl::NativeHandleCreated()
	{
	}

	void TWinControl::NativeHandleReleasing()
	{
	}

	void TWinControl::NativeHandleRealized()
	{
	}

	void TWinControl::NativeHandleDestroyed()
	{
	}

	bool TWinControl::PaintBufferedClient(HDC)
	{
		return false;
	}

	HWND TWinControl::CreateWindowHandle(CREATESTRUCTW P)
	{
		return CreateWindowExW(
			P.dwExStyle, P.lpszClass, P.lpszName, P.style, P.x, P.y, P.cx, P.cy, P.hwndParent, P.hMenu, P.hInstance, P.lpCreateParams);
	}

	void TWinControl::DestroyWindowHandle(HWND Window)
	{
		if (!DestroyWindow(Window))
			NativeError("DestroyWindow");
	}

	LRESULT TWinControl::DefaultWindowMessage(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, bool Subclass)
	{
		return Subclass ? DefSubclassProc(Window, Message, WParam, LParam) : DefWindowProcW(Window, Message, WParam, LParam);
	}

	HWND TForm::CreateWindowHandle(CREATESTRUCTW P)
	{
		if (Design_)
		{
			P.style = (P.style & ~WS_OVERLAPPEDWINDOW) | (Detail::TFormAccess::FrameStyle(*this) & ~WS_POPUP);
			P.dwExStyle |= Detail::TFormAccess::FrameExStyle(*this) & (WS_EX_CONTEXTHELP | WS_EX_DLGMODALFRAME);
		}
		else if (GetMode() == TCreationMode::Runtime && FormStyle_ == TFormStyle::MDIChild)
			return CreateMDIWindowW(
				P.lpszClass, P.lpszName, P.style, P.x, P.y, P.cx, P.cy, P.hwndParent, P.hInstance, reinterpret_cast<LPARAM>(this));
		return TWinControl::CreateWindowHandle(P);
	}

	void TForm::AlignClientArea(const RECT& R)
	{
		const HWND Client = Presentation_->MDIClient;
		if (!Client)
			return;
		RECT Current{};
		GetWindowRect(Client, &Current);
		MapWindowPoints(nullptr, Handle_, reinterpret_cast<POINT*>(&Current), 2);
		if (!EqualRect(&R, &Current))
			SetWindowPos(
				Client, HWND_BOTTOM, R.left, R.top, std::max(0L, R.right - R.left), std::max(0L, R.bottom - R.top), SWP_NOACTIVATE | SWP_DEFERERASE);
	}

	void TForm::DestroyWindowHandle(HWND Window)
	{
		if (GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_MDICHILD)
			SendMessageW(::GetParent(Window), WM_MDIDESTROY, reinterpret_cast<WPARAM>(Window), 0);
		else
			TWinControl::DestroyWindowHandle(Window);
	}

	LRESULT TForm::DefaultWindowMessage(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, bool Subclass)
	{
		if (!Design_ && GetMode() == TCreationMode::Runtime)
		{
			if (FormStyle_ == TFormStyle::MDIChild)
				return DefMDIChildProcW(Window, Message, WParam, LParam);
			// The layout pass arranges the document client after the aligned controls.
			if (FormStyle_ == TFormStyle::MDIForm && Message != WM_SIZE)
				return DefFrameProcW(Window, Presentation_->MDIClient, Message, WParam, LParam);
		}
		return TWinControl::DefaultWindowMessage(Window, Message, WParam, LParam, Subclass);
	}

	LRESULT TForm::DispatchWindowMessage(Detail::TWindowMessage& Event)
	{
		const auto Window = Event.Window;
		const auto Message = Event.Id;
		const auto WParam = Event.WParam;
		const auto LParam = Event.LParam;
		const TComponentRef<TForm> GeometryForm(*this);
		if (Message == WM_NCCREATE && GetMode() == TCreationMode::Runtime && !GetShowTitleBar())
			Detail::TFormAccess::SetTitleStyle(*this, Window);
		const auto ExternalGeometry = GeometryForm && Message == WM_WINDOWPOSCHANGED
			? Detail::TFormAccess::BeginExternalGeometry(*GeometryForm.Get(), *reinterpret_cast<WINDOWPOS*>(LParam))
			: std::optional<Detail::TFormAccess::TExternalGeometry>{};
		if (GeometryForm && (Message == WM_WINDOWPOSCHANGING || Message == WM_WINDOWPOSCHANGED))
			Detail::TFormAccess::ObserveGeometry(*GeometryForm.Get(), Window, *reinterpret_cast<WINDOWPOS*>(LParam),
				Message == WM_WINDOWPOSCHANGING ? Detail::TFormAccess::TGeometryObservation::Entry
												: Detail::TFormAccess::TGeometryObservation::Changed);
		if ((Design_ || (FormStyle_ == TFormStyle::MDIChild && !IsZoomed(Window) && !IsIconic(Window))) && Detail::DarkModeEnabled() &&
			(Message == WM_NCPAINT || Message == WM_NCACTIVATE || (Message == WM_PRINT && (LParam & PRF_NONCLIENT))))
		{
			Detail::TNativeCommandDrain::TNativeLoop Native(Detail::NativeCommandDrain);
			const auto Result = DefaultWindowMessage(Window, Message, WParam, LParam, Event.Subclass);
			const TWindowDc Dc(Window, Message, WParam);
			Detail::PaintChildFrame(Window, Dc.Value);
			return Result;
		}
		if ((Message == 0x0091 || Message == 0x0092 || Message == WM_NCACTIVATE || Message == WM_NCPAINT) && Detail::DarkModeEnabled() &&
			GeometryForm && !Design_ && FormStyle_ != TFormStyle::MDIChild && GetMenu(Window))
		{
			const auto Document = Message == 0x0092 && Presentation_->MDIClient ? GetActiveMDIChild() : TComponentRef<TForm>{};
			if (Detail::DrawDarkMenu(Window, Message, LParam, Document ? Document.Get()->GetHandle() : nullptr))
				return 0;
			if ((Message == WM_NCACTIVATE || Message == WM_NCPAINT))
			{
				Detail::TNativeCommandDrain::TNativeLoop Native(Detail::NativeCommandDrain);
				const auto Result = DefaultWindowMessage(Window, Message, WParam, LParam, Event.Subclass);
				Detail::PaintDarkMenuEdge(Window);
				return Result;
			}
		}
		if (!Session_->Notifiers.empty())
		{
			if (Message == WM_NCDESTROY || (Message == WM_SHOWWINDOW && !WParam) ||
				(Message == WM_WINDOWPOSCHANGED && (reinterpret_cast<WINDOWPOS*>(LParam)->flags & SWP_HIDEWINDOW)))
				Detail::WithdrawNotifiers(*Session_, Window);
			else if (Message == WM_WINDOWPOSCHANGED || Message == WM_SETTINGCHANGE || Message == WM_DISPLAYCHANGE)
				Detail::RefreshNotifiers(*Session_, this);
		}
		if (Message == WM_HELP)
		{
			if (Suppressed_ || !IsApplicationReady() || Detail::TFormAccess::PresentationDeliveryHeld(*this, Message))
				return FALSE;
			return Detail::THtmlHelpRequest::Dispatch(Session_, {}, this) ? TRUE : FALSE;
		}

		const auto Session = Session_;
		if (Message == WM_QUERYENDSESSION || Message == WM_ENDSESSION)
			Session->EndingSession = Message == WM_QUERYENDSESSION || WParam != 0;
		const auto Result = TScrollingWinControl::DispatchWindowMessage(Event);
		if (Message == WM_QUERYENDSESSION && !Result)
			Session->EndingSession = false;
		if (Event.Defaulted)
		{
			if (GeometryForm && ExternalGeometry)
				Detail::TFormAccess::CompleteExternalGeometry(*GeometryForm.Get(), *ExternalGeometry);
			if (GeometryForm && Message == WM_WINDOWPOSCHANGING)
				Detail::TFormAccess::ObserveGeometry(
					*GeometryForm.Get(), Window, *reinterpret_cast<WINDOWPOS*>(LParam), Detail::TFormAccess::TGeometryObservation::DefaultProcessing);
		}
		else if (Event.DesignHandled && GeometryForm && Message == WM_WINDOWPOSCHANGING)
			Detail::TFormAccess::ObserveGeometry(
				*this, Window, *reinterpret_cast<WINDOWPOS*>(LParam), Detail::TFormAccess::TGeometryObservation::DesignHandled);
		if ((Message == WM_ACTIVATE || Message == WM_MDIACTIVATE) && GeometryForm && GetHandle() == Window && NativeNotificationsEnabled())
		{
			if (Message == WM_ACTIVATE)
				NotifyActivation(LOWORD(WParam) != WA_INACTIVE && !HIWORD(WParam));
			else if (FormStyle_ == TFormStyle::MDIChild)
				NotifyActivation(reinterpret_cast<HWND>(LParam) == Window);
		}
		if (Message == WM_WINDOWPOSCHANGED && GeometryForm && GetHandle() == Window && NativeNotificationsEnabled())
		{
			const auto Flags = reinterpret_cast<WINDOWPOS*>(LParam)->flags;
			if (Flags & (SWP_SHOWWINDOW | SWP_HIDEWINDOW))
				NotifyVisibility(IsWindowVisible(Window) != FALSE);
		}
		if ((Message == WM_SIZE || Message == WM_SETTINGCHANGE) && GeometryForm && GetHandle() == Window && Session->RunningId == GetIdentity())
		{
			if (Message == WM_SIZE)
				Session->ApplicationEvents.WindowState(*Session, Window);
			else
				Session->ApplicationEvents.SettingChange(*Session, static_cast<UINT>(WParam), reinterpret_cast<LPCWSTR>(LParam));
		}
		if (Message == WM_ACTIVATEAPP)
		{
			if (Session->Menus && GeometryForm && GeometryForm.Get()->GetHandle() == Window &&
				GeometryForm.Get()->GetMode() == TCreationMode::Runtime)
				Session->Menus->Route(*GeometryForm.Get(), Window, Message, WParam, LParam);
			if (GeometryForm && GeometryForm.Get()->GetHandle() == Window && !GeometryForm.Get()->Design_ && GeometryForm.Get()->IsApplicationReady())
				Session->ApplicationEvents.Activation(*Session, WParam != 0);
		}
		return Result;
	}

	bool TForm::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
	{
		const auto Window = GetHandle();
		const TComponentRef<TForm> GeometryForm(*this);
		if (Message == WM_SIZE && WParam != SIZE_MINIMIZED && !Creating_)
			if (auto* Frame = Detail::TEmbeddedFrame::Get(Window))
				Frame->Resized();
		if (GetMode() == TCreationMode::Runtime && !Design_ && Session_->FramePresentation)
		{
			if (const auto Framed = Session_->FramePresentation->Message(*this, Window, Message, WParam, LParam))
			{
				Result = *Framed;
				return true;
			}
		}
		if (GeometryForm && GetMode() == TCreationMode::Runtime)
		{
			if ((Session_->Menus && Session_->Menus->Route(*GeometryForm.Get(), Window, Message, WParam, LParam)) || !GeometryForm ||
				GeometryForm.Get()->GetHandle() != Window)
			{
				Result = 0;
				return true;
			}
		}
		if (Detail::TFormAccess::PresentationMessage(*this, Message, WParam, LParam, Result))
			return true;
		if (GetMode() == TCreationMode::Runtime && !Design_ && Detail::TFormAccess::Message(*this, Message, WParam, LParam, Result))
			return true;
		if (Message == WM_GETICON && (WParam == ICON_SMALL || WParam == ICON_SMALL2) && GetMode() == TCreationMode::Runtime && !Design_ &&
			GetBorderStyle() == TFormBorderStyle::Dialog)
		{
			Result = 0;
			return true;
		}
		if (Message == WM_GETMINMAXINFO && GetMode() == TCreationMode::Runtime && !Design_)
		{
			auto& Info = *reinterpret_cast<MINMAXINFO*>(LParam);
			if (FormStyle_ == TFormStyle::MDIChild)
				DefaultWindowMessage(Window, Message, WParam, LParam, false);
			Detail::TFormAccess::WindowTracking(*this, Window, Info);
			Result = 0;
			return true;
		}
		if (!Suppressed_ && IsReady() && !Detail::TFormAccess::PresentationDeliveryHeld(*this, Message))
		{
			if ((Message == WM_MENUCOMMAND && Detail::TFormAccess::MDICommand(*this, reinterpret_cast<HMENU>(LParam), static_cast<UINT>(WParam))) ||
				Detail::TCommandAccess::Message(*this, Message, WParam, LParam))
			{
				Result = 0;
				return true;
			}
			if (Message == WM_CLOSE)
			{
				Close();
				Result = 0;
				return true;
			}
		}
		return TScrollingWinControl::NativeMessage(Message, WParam, LParam, Result);
	}

	bool Detail::TOwnedPopupForm::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
	{
		if (Message == WM_MOUSEACTIVATE)
		{
			Result = MA_NOACTIVATE;
			return true;
		}
		return TForm::NativeMessage(Message, WParam, LParam, Result);
	}

	TForm::TForm(TConstructionKey Key)
		: TScrollingWinControl(Key, TNativeKind::Form, TConstructionModes::RuntimeAndDesign, false)
		, OnMenuStart_(*this)
		, OnMenuComplete_(*this)
		, OnCloseQuery_(*this)
	{
		Font_ = TSystemMessageFont{};
		Detail::TCommandAccess::Initialize(*this, Session_);
		Detail::TFormAccess::Initialize(*this, Session_);
		SetGeometry(TFormGeometry{ { 100, 100 }, { 640, 480 } });
	}

	void TForm::SetGeometry(const TFormGeometry& Value)
	{
		TControl::SetGeometry(Value);
	}

	TPanel::TPanel(TConstructionKey Key)
		: TPanel(Key, TNativeKind::Panel)
	{
	}

	TPanel::TPanel(TConstructionKey Key, TNativeKind Kind)
		: TWinControl(Key, Kind, TConstructionModes::RuntimeAndDesign)
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 200, 100 });
		SetBackgroundColor(TParentColor{});
	}

	bool TButtonControl::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
	{
		if (Message == WM_COMMAND && HIWORD(WParam) == BN_DBLCLK)
		{
			Result = 0;
			return Detail::TControlInputAccess::NativeDoubleClick(*this);
		}
		if (Message == WM_COMMAND && HIWORD(WParam) == BN_CLICKED)
		{
			Detail::TButtonAccess::Click(*this);
			Result = 0;
			return true;
		}
		return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
	}

	bool TButtonControl::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
	{
		return Query.Blocks(*this);
	}

	TButtonControl::TButtonControl(TConstructionKey Key, TNativeKind Kind)
		: TWinControl(Key, Kind, TConstructionModes::RuntimeAndDesign)
	{
		Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Command);
	}

	bool TButtonControl::HasNativePresentationWork() const noexcept
	{
		return Detail::TCheckAccess::CheckedControl(*this) || Action_.GetIdentity() || !GetLocalHint().empty();
	}

	std::shared_ptr<Detail::TPreparedControlPresentation> TButtonControl::PrepareNativePresentation(TDpi Dpi)
	{
		if (!HasNativePresentationWork())
			return {};

		struct TPresentation final : Detail::TPreparedControlPresentation
		{
			TComponentRef<TButtonControl> Source;
			std::shared_ptr<Detail::TButtonView> View;
			HWND Window;
			std::uint64_t Generation;

			TPresentation(TButtonControl& C, std::shared_ptr<Detail::TButtonView> V)
				: Source(C)
				, View(std::move(V))
				, Window(C.GetHandle())
				, Generation(Detail::TButtonAccess::Generation(C))
			{
			}

			bool IsCurrent() const override
			{
				return Source && Source.Get()->GetHandle() == Window && Detail::TButtonAccess::Generation(*Source.Get()) == Generation &&
					Detail::TButtonAccess::CurrentValues(*Source.Get(), *View);
			}

			bool Complete(Detail::TNativePresentationMode Mode) override
			{
				if (!Detail::NativePresentationCurrent(IsCurrent(), Mode, "Button DPI presentation was superseded."))
					return false;
				Detail::TButtonAccess::Dirty(*Source.Get());
				Detail::TButtonAccess::Project(*Source.Get(), Detail::TNativePublicationPurpose::Presentation, Mode);
				return IsCurrent();
			}

			void Abandon() noexcept override
			{
				if (Source)
					Detail::TButtonAccess::AbandonCarry(*Source.Get(), View);
			}

			void FinishSourceChange() override
			{
			}

			Detail::TNativePresentationPhase GetPhase() const noexcept override
			{
				return Detail::TNativePresentationPhase::Button;
			}

			void Publish() noexcept override
			{
				Detail::TButtonAccess::Carry(*Source.Get(), View);
			}
		};

		auto View = std::make_shared<Detail::TButtonView>();
		Detail::TButtonAccess::PrepareInto(*this, GetAction(), *View, Dpi);
		return std::make_shared<TPresentation>(*this, std::move(View));
	}

	bool TButton::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
	{
		if (Message == WM_NOTIFY && reinterpret_cast<NMHDR*>(LParam)->code == BCN_DROPDOWN)
		{
			if (NativeNotificationsEnabled() && GetMode() == TCreationMode::Runtime && ::IsWindowEnabled(GetHandle()) && GetEnabled() &&
				GetStyle() == TButtonStyle::SplitButton && Detail::TFormAccess::Input(*this))
				DropDown(reinterpret_cast<const NMBCDROPDOWN*>(LParam)->rcButton);
			Result = 0;
			return true;
		}
		return TButtonControl::ReflectedMessage(Message, WParam, LParam, Result);
	}

	TButton::TButton(TConstructionKey Key)
		: TButtonControl(Key, TNativeKind::Button)
		, OnDropDownClick_(*this)
	{
	}

	DWORD TButtonControl::NativeButtonType() const
	{
		return BS_PUSHBUTTON;
	}

	bool TButtonControl::UsesActionImage() const
	{
		return true;
	}

	DWORD TButton::NativeButtonType() const
	{
		const auto* Form = Detail::TFormAccess::Physical(*this);
		const bool Default = Form && Detail::TFormAccess::ActiveButton(*Form) == this;
		if (Style_ == TButtonStyle::CommandLink)
			return Default ? BS_DEFCOMMANDLINK : BS_COMMANDLINK;
		if (Style_ == TButtonStyle::SplitButton)
			return Default ? BS_DEFSPLITBUTTON : BS_SPLITBUTTON;
		return Default ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON;
	}

	bool TButton::UsesActionImage() const
	{
		return !ElevationRequired_;
	}

	void TButton::NativeHandleCreated()
	{
		TButtonControl::NativeHandleCreated();
		if (ElevationRequired_)
			SendMessageW(GetHandle(), BCM_SETSHIELD, 0, TRUE);
		if (Style_ == TButtonStyle::CommandLink && !CommandLinkHint_.empty())
			SendMessageW(GetHandle(), BCM_SETNOTE, 0, reinterpret_cast<LPARAM>(CommandLinkHint_.c_str()));
	}

	std::wstring_view TButton::GetCommandLinkHint() const
	{
		GetContext().CheckThread();
		return CommandLinkHint_;
	}

	void TButton::SetCommandLinkHint(std::wstring_view Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		ValidateCaption(Value);
		if (Value == CommandLinkHint_)
			return;
		CommandLinkHint_ = Value;
		ProjectNote();
	}

	bool TButton::GetElevationRequired() const
	{
		GetContext().CheckThread();
		return ElevationRequired_;
	}

	void TButton::SetElevationRequired(bool Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (Value == ElevationRequired_)
			return;
		ElevationRequired_ = Value;
		Refresh();
	}

	void TButton::ProjectNote()
	{
		const auto Window = GetHandle();
		if (!Window || Style_ != TButtonStyle::CommandLink)
			return;
		const TComponentRef<TButton> Self(*this);
		SendMessageW(Window, BCM_SETNOTE, 0, reinterpret_cast<LPARAM>(CommandLinkHint_.c_str()));
		if (Self && GetHandle() == Window)
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
	}

	void TButton::Refresh()
	{
		const auto Window = GetHandle();
		if (!Window)
			return;
		const TComponentRef<TButton> Self(*this);
		// Detach the action image before showing the shield. Remove the shield before restoring the image.
		if (!ElevationRequired_)
			SendMessageW(Window, BCM_SETSHIELD, 0, FALSE);
		if (Self && GetHandle() == Window && GetAction())
		{
			Detail::TButtonAccess::Dirty(*this);
			Detail::TButtonAccess::Project(*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
		}
		if (Self && GetHandle() == Window && ElevationRequired_)
			SendMessageW(Window, BCM_SETSHIELD, 0, TRUE);
		if (Self && GetHandle() == Window)
			ProjectNote();
	}

	TButtonStyle TButton::GetStyle() const
	{
		GetContext().CheckThread();
		return Style_;
	}

	void TButton::SetStyle(TButtonStyle Value)
	{
		CheckMutable();
		if (Value != TButtonStyle::PushButton && Value != TButtonStyle::SplitButton && Value != TButtonStyle::CommandLink)
			throw std::invalid_argument("Unknown button style.");
		if (Style_ == Value)
			return;
		Style_ = Value;
		ProjectStyle(*this);
	}

	void TButton::ProjectStyle(TComponent& Target)
	{
		auto& Button = static_cast<TButton&>(Target);
		if (Button.HandleAllocated())
			Button.RecreateHandle();
	}

	TComponentRef<TContextMenu> TButton::GetDropDownMenu() const
	{
		GetContext().CheckThread();
		return DropDownMenu_;
	}

	void TButton::SetDropDownMenu(TComponentRef<TContextMenu> Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		Detail::TPopupAccess::SetControlMenu(*this, DropDownMenu_, Value);
	}

	TEvent<>& TButton::GetOnDropDownClick() noexcept
	{
		return OnDropDownClick_;
	}

	void TButton::DropDown(const RECT& Bounds)
	{
		auto* OwnerForm = Detail::TFormAccess::Physical(*this);
		if (OwnerForm && Detail::MenuPopupActive(Detail::TCommandAccess::State(*OwnerForm)))
			return;
		const TComponentRef<TButton> Self(*this);
		const auto Window = GetHandle();
		POINT P{ Bounds.left, Bounds.bottom };
		ClientToScreen(Window, &P);
		Detail::ApplicationCallback(
			[&]
			{
				OnDropDownClick_.Invoke();
			});
		if (Self && GetHandle() == Window && GetEnabled() && Style_ == TButtonStyle::SplitButton && DropDownMenu_ &&
			Detail::TFormAccess::Input(*this))
		{
			auto* Form = Detail::TFormAccess::Physical(*this);
			const auto Menu = DropDownMenu_;
			Menu.Get()->Track(*Form, *this, P,
				[&]
				{
					return Self && GetHandle() == Window && GetEnabled() && Style_ == TButtonStyle::SplitButton &&
						DropDownMenu_.Get() == Menu.Get() && Detail::TFormAccess::Physical(*this) == Form;
				});
		}
	}

	bool TLabel::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
	{
		if (Message == WM_COMMAND)
		{
			Result = 0;
			if (HIWORD(WParam) == STN_DBLCLK)
				return Detail::TControlInputAccess::NativeDoubleClick(*this);
			if (HIWORD(WParam) == STN_CLICKED)
			{
				Detail::TControlInputAccess::Click(*this);
				return true;
			}
		}
		return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
	}

	TLabel::TLabel(TConstructionKey Key)
		: TWinControl(Key, TNativeKind::Label, TConstructionModes::RuntimeAndDesign)
	{
		SetBackgroundColor(TParentColor{});
		Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Command);
	}

	TEvent<>& TButtonControl::GetOnClick() noexcept
	{
		return TControl::GetOnClick();
	}

	TEvent<>& TForm::GetOnShow() noexcept
	{
		return Presentation_->OnShow;
	}

	TEvent<TDpi, TDpi>& TForm::GetOnBeforeDpiChange() noexcept
	{
		return Presentation_->OnBeforeDpiChange;
	}

	TEvent<>& TForm::GetOnShown() noexcept
	{
		return Presentation_->OnShown;
	}

	TEvent<>& TForm::GetOnHide() noexcept
	{
		return Presentation_->OnHide;
	}

	TEvent<>& TForm::GetOnActivate() noexcept
	{
		return Presentation_->OnActivate;
	}

	TEvent<>& TForm::GetOnDeactivate() noexcept
	{
		return Presentation_->OnDeactivate;
	}

	TEvent<>& TForm::GetOnClose() noexcept
	{
		return Presentation_->OnClose;
	}

	void TForm::NotifyActivation(bool Active)
	{
		auto& State = *Presentation_;
		if (State.Active == Active || (Active && !State.Showing))
			return;
		State.Active = Active;
		State.Notify(Active ? State.OnActivate : State.OnDeactivate);
	}

	void TForm::NotifyVisibility(bool Showing)
	{
		const auto State = Presentation_;
		if (State->Showing == Showing)
			return;
		State->Showing = Showing;
		Visible_ = Showing;
		const auto Window = GetHandle();
		const auto Current = [&]
		{
			return State->Root && State->Root.Get()->GetHandle() == Window && State->Showing == Showing;
		};
		if (!Showing)
		{
			NotifyActivation(false);
			if (Current())
				State->Notify(State->OnHide);
			return;
		}
		State->Notify(State->OnShow);
		if (Current() && GetActiveWindow() == Window && !IsIconic(Window))
			NotifyActivation(true);
		if (Current() && !std::exchange(State->Shown, true))
			State->Notify(State->OnShown);
	}

	void TForm::NativeHandleRealized()
	{
		TScrollingWinControl::NativeHandleRealized();
		if (IsApplicationReady() && IsWindowVisible(GetHandle()))
			NotifyVisibility(true);
	}

	void TForm::Show(int Command)
	{
		TDispatchScope Dispatch(GetContext());
		CheckRealizationReady();
		if (Design_)
		{
			throw std::logic_error("Use RefreshView for an attached Design form.");
		}
		TComponentRef<TForm> Self(*this);
		Visible_ = Command != SW_HIDE;
		RealizeNative(false);
		if (!Self)
		{
			throw std::logic_error("Form disposed while realizing for show.");
		}
		const auto Window = GetHandle();
		if (Command == SW_SHOWNORMAL && WindowState_ != TWindowState::Normal)
			Command = Detail::StateShowCommand(WindowState_);
		Detail::ShowFormWindow(Window, Command);
		if (Self && GetHandle() == Window && Presentation_->DocumentFrame && Command != SW_HIDE && Command != SW_SHOWNOACTIVATE &&
			Command != SW_SHOWNA && Command != SW_SHOWMINNOACTIVE && Command != SW_MINIMIZE)
			SendMessageW(::GetParent(Window), WM_MDIACTIVATE, reinterpret_cast<WPARAM>(Window), 0);
		if (!Self)
		{
			throw std::logic_error("Form disposed while showing.");
		}
		if (GetHandle() == Window)
			Visible_ = IsWindowVisible(Window) != FALSE;
	}

	void TForm::RecreateHandle()
	{
		TDispatchScope Dispatch(GetContext());
		const TComponentRef<TForm> Self(*this);
		const auto Documents = GetMDIChildren();
		const auto Active = GetActiveMDIChild();
		const auto State = WindowState_;
		const auto Presentation = Presentation_;
		{
			const Detail::TFormPresentation::TChange Recreating(Presentation->Recreating);
			TWinControl::RecreateHandle();
		}
		if (!Self || GetMode() != TCreationMode::Runtime)
			return;
		if (Visible_ && State != TWindowState::Normal)
			Show(Detail::StateShowCommand(State));
		if (FormStyle_ != TFormStyle::MDIForm)
			return;
		for (const auto& Document : Documents)
			if (Document && Document.Get() != Active.Get() && Document.Get()->GetVisible())
				Document.Get()->Show();
		if (Active && Active.Get()->GetVisible())
			Active.Get()->Show();
	}

	bool TForm::CloseQuery()
	{
		TDispatchScope Dispatch(GetContext());
		const TComponentRef<TForm> Self(*this);
		for (const auto& Child : GetMDIChildren())
		{
			if (Child && !Child.Get()->CloseQuery())
				return false;
			if (!Self)
				return false;
		}
		bool Allow = true;
		if (OnCloseQuery_.GetBindingKind() != TEventBindingKind::Empty)
			Detail::ApplicationCallback(
				[&]
				{
					OnCloseQuery_.Invoke(Allow);
				});
		return Self && Allow;
	}

	void TForm::Close()
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (CloseCompanion())
			return;
		if (Design_)
		{
			ReleaseHandle();
			return;
		}
		const auto State = Presentation_;
		if (State->Closing)
			return;
		const Detail::TFormPresentation::TChange Closing(State->Closing);
		if (!CloseQuery())
			return;
		if (const auto* Dock = Detail::TDockProjection::Get(*this); Dock && Dock->HideFloatingClient(*this))
			return;
		for (const auto& Frame : Session_->Modals)
			if (Frame->Dialog == Endpoint_)
			{
				FinishModal(TModalResult::Cancelled);
				return;
			}
		const auto Window = GetHandle();
		if (Window && IsApplicationReady())
			State->Notify(State->OnClose);
		if (!State->Root || GetHandle() != Window)
			return;
		Session_->Stop(GetIdentity());
		SetVisible(false);
		if (State->Root && GetHandle() == Window)
			ReleaseHandle();
	}

	TApplication::TApplication(TUiContext& Context)
		: Context_(Context)
		, Session_(Detail::TNativeSession::Acquire(Context))
	{
	}

	HWND Detail::TNativeSession::MessageWindow()
	{
		if (!Timers)
			Timers = std::make_unique<Detail::TTimerService>(*this);
		return Timers->EnsureWindow();
	}

	TClipboard& TApplication::GetClipboard() const
	{
		Context_.CheckThread();
		return Session_->Clipboard;
	}

	HWND TClipboard::OwnerWindow() const
	{
		Session_.Context.CheckThread();
		if (HWND Active = GetActiveWindow())
			return Active;
		return Session_.MessageWindow();
	}

	UINT TClipboard::RegisterFormat(std::wstring_view Name) const
	{
		Session_.Context.CheckThread();
		if (Name.empty() || Name.find(L'\0') != Name.npos)
			throw std::invalid_argument("A clipboard format requires a nonempty name without embedded nulls.");
		return Detail::ClipboardFormat(Name);
	}

	bool TClipboard::ContainsFormat(UINT Format) const
	{
		Session_.Context.CheckThread();
		return Detail::ClipboardAvailable(Format);
	}

	TColorMode TApplication::GetColorMode() const
	{
		return Detail::ApplicationColorMode();
	}

	bool TApplication::IsDarkModeEnabled() const
	{
		return Detail::DarkModeEnabled();
	}

	TEvent<>& TApplication::GetOnColorModeChanged()
	{
		Context_.CheckThread();
		Detail::EnsureApplicationEvents(*Session_);
		return *Session_->OnColorModeChanged;
	}

	void TApplication::SetColorMode(TColorMode Value)
	{
		Context_.CheckThread();
		if (!Detail::UpdateApplicationColorMode(Value))
			return;
		Session_->ColorModeChanged();
	}

	void Detail::TNativeSession::ColorModeChanged(UINT Message)
	{
		const auto Revision = ApplicationColorRevision();
		if (Revision == ColorRevision || ApplyingColors)
			return;
		TDispatchScope Scope(Context);
		ColorRevision = Revision;
		ApplyColorWindows(false);
		TFormAccess::RefreshSettings(*this, Message);
		if (OnColorModeChanged)
			OnColorModeChanged->Invoke();
	}

	void Detail::TNativeSession::ApplyColorWindows(bool Refresh)
	{
		struct TApplyScope
		{
			bool& Active;

			explicit TApplyScope(bool& Flag)
				: Active(Flag)
			{
				Active = true;
			}

			~TApplyScope()
			{
				Active = false;
			}
		} Apply(ApplyingColors);

		const auto Endpoints = Forms;
		for (const auto& Ref : Endpoints)
			if (auto Form = Ref.lock(); Form && Form->Window)
			{
				ApplyWindowTreeColorMode(Form->Window, Refresh, Refresh ? nullptr : TFormAccess::DeferAppearance);
				RefreshCommonDialogColors(Form->Window);
				if (!Refresh && Form->Self)
					TImageAccess::RefreshColors(*Form->Self.Get());
				if (Form->Window)
					RedrawWindow(Form->Window, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
			}
		for (const auto& Modal : Modals)
			if (auto Window = Modal->NativeWindow())
				ApplyWindowTreeColorMode(Window);
		if (HintWindow)
			ApplyWindowColorMode(HintWindow);
	}

	std::exception_ptr TApplication::GetLastException() const
	{
		Context_.CheckThread();
		return Session_->Error;
	}

	void TApplication::ProcessMessages()
	{
		Context_.CheckThread();
		const auto Session = Session_;
		Detail::TPumpFrame Pump(*Session);
		Detail::TApplicationEventScope Events(*Session);
		const auto Modal = Session->Modals.empty() || !Session->Modals.back()->Dialog ? nullptr : Session->Modals.back();
		TComponentRef<TForm> Loop;
		if (Modal)
			Loop = Modal->Dialog->Self;
		else if (Session->RunningId)
		{
			for (const auto& Weak : Session->Forms)
				if (const auto Endpoint = Weak.lock(); Endpoint && Endpoint->Self.GetIdentity() == Session->RunningId)
				{
					Loop = Endpoint->Self;
					break;
				}
		}
		int QuitCode = 0;
		try
		{
			while (Detail::TFormAccess::Step(Session, Loop, QuitCode, Pump, Modal, Detail::TFormAccess::TPumpMode::Drain))
			{
			}
		}
		catch (...)
		{
			Session->ReportFatal(std::current_exception());
		}
	}

	int TApplication::Run(TForm& Form)
	{
		Detail::TCallbackLoopBarrier CallbackBarrier;
		Context_.CheckThread();
		if (InSendMessageEx(nullptr) != ISMEX_NOSEND)
			throw std::logic_error("Run requires an execution boundary outside sent messages.");
		if (&Form.GetContext() != &Context_ || Session_->ApplicationEvents.Depth || Session_->RunningId || !Session_->Modals.empty())
		{
			throw std::logic_error("Run requires an idle application and a local form.");
		}
		if (Form.GetMode() != TCreationMode::Runtime || !Form.IsApplicationReady())
		{
			throw std::logic_error("Run requires an application-ready Runtime form.");
		}
		TComponentRef<TForm> Root(Form);
		Detail::TProcessPumpLifetime ProcessLifetime{ Session_.get() };
		Detail::TPumpFrame Pump(*Session_);
		std::optional<Detail::TApplicationEventScope> EventScope(std::in_place, *Session_);
		Session_->Stopped = false;
		const auto* Settings = Detail::FindApplicationProperties(Form);
		const bool ShowMain = !Settings || Settings->GetShowMainForm();
		if (Settings)
		{
			if (Settings->GetStopOnException())
				SetStopOnException(true);
			Session_->HintPause = Settings->GetHintPause();
			Session_->HintHidePause = Settings->GetHintHidePause();
			Session_->HintShortPause = Settings->GetHintShortPause();
			Session_->HintShortCuts = Settings->GetHintShortCuts();
			if (!Settings->GetTitle().empty())
				SetTitle(Settings->GetTitle());
		}
		// Realization is synchronous. Show and activation belong to the running loop.
		const bool Show = ShowMain && Root && !Root.Get()->HandleAllocated();
		if (Root && !Session_->Stopped)
			Root.Get()->RealizeNative(false);
		Detail::TExceptionLoop Exceptions(Session_->Exceptions);
		Session_->RunningId = Root.GetIdentity();
		int Result = 0;
		try
		{
			if (Show && Root && Root.Get()->HandleAllocated() && Root.Get()->GetVisible() && !Session_->Stopped)
				Detail::ShowFormWindow(Root.Get()->GetHandle(), SW_SHOW);
			if (Root && Root.Get()->HandleAllocated())
				Session_->ApplicationEvents.WindowState(*Session_, Root.Get()->GetHandle());
			while (!Session_->Stopped && !Session_->Error && Root && Root.Get()->HandleAllocated())
			{
				Session_->HandleExceptions(Root.Get()->GetHandle());
				if (Session_->Stopped || !Root || !Root.Get()->HandleAllocated() || !Detail::TFormAccess::Step(Session_, Root, Result, Pump))
					break;
			}
		}
		catch (...)
		{
			Session_->ReportFatal(std::current_exception());
		}
		// Closing the main window stops retrieval. The last dispatch and
		// destruction still belong to this loop, including their errors.
		Session_->HandleExceptions(Root && Root.Get()->HandleAllocated() ? Root.Get()->GetHandle() : nullptr);
		Session_->ApplicationEvents.ObserveException(*Session_);
		Detail::StopIdleTimers(*Session_);
		Detail::WithdrawNotifiers(*Session_);
		Session_->RunningId = 0;
		if (Root)
		{
			Root.Get()->ReleaseHandle();
		}
		MSG Wake{};
		while (PeekMessageW(&Wake, nullptr, WakeMessage, WakeMessage, PM_REMOVE))
		{
		}
		Detail::TNativeAccessibilityAccess::Drain();
		Session_->HandleExceptions(nullptr);
		EventScope.reset();
		return Session_->Error ? 1 : Result;
	}

	const Dcl::TClassIdentity& TControl::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TControl", &TComponent::StaticIdentity(),
			[]
			{
				auto Traits = TComponent::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Abstract;
				Traits.Visual = { true, false, false, false, false };
				Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 80, 24 };
				Traits.PublishesVisible = true;
				return Traits;
			}());
		return Identity;
	}

	const TClassDescriptor& TControl::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			constexpr auto Persistent = TPropertyRole::PersistentValue;
			const std::array Properties{ MakeProperty<TControl, TInsets, &TControl::GetPadding, &TControl::SetPadding>("Padding", nullptr, Persistent,
											 nullptr, L"Space inside the container reserved around aligned children.", {},
											 Detail::PrepareControlPadding)
											 .WithCategory(TPropertyCategory::Layout)
											 .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Insets)),
				MakeProperty<TControl, TInsets, &TControl::GetMargins, &TControl::SetMargins>("Margins", nullptr, Persistent, nullptr,
					L"Space around the control when aligned with margins.", {}, Detail::PrepareControlMargins)
					.WithCategory(TPropertyCategory::Layout)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Insets)),
				MakeProperty<TControl, bool, &TControl::GetAllowDrop, &TControl::SetAllowDrop>("AllowDrop", nullptr, Persistent, nullptr,
					L"Receive drag events from controls and other applications.", {},
					[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& C = Detail::DescriptorReceiver<TControl>(O);
						return std::make_unique<Detail::TPreparedStoredField<bool, Detail::TDropTracking::ApplyAllowDrop>>(
							C, Detail::TDockingState::PropertiesOf(C).AllowDrop, std::get<bool>(V.front()));
					})
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::DragDrop),
				MakeProperty<TControl, bool, &TControl::GetAlignWithMargins, &TControl::SetAlignWithMargins>("AlignWithMargins", nullptr, Persistent,
					nullptr, L"Include the control margins in parent alignment.", {}, Detail::PrepareControlAlignWithMargins)
					.WithCategory(TPropertyCategory::Layout),
				TPropertyDescriptor(
					"ContextMenu", TValueKind::ComponentReference,
					[](const TComponent& C) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<TControl>(C).GetContextMenu());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TControl>(C).SetContextMenu(Detail::StoredReferenceValue<TContextMenu>(V));
					},
					&TContextMenu::StaticIdentity(), Persistent, nullptr, nullptr,
					[](TComponent& C)
					{
						(void)Detail::DescriptorReceiver<TControl>(C);
					},
					L"Explicit context menu. None inherits the nearest visual parent's menu within this Form; no effective menu retains native defaults.",
					{}, TReferenceLoadPhase::Attachments, nullptr, Detail::TPopupAccess::PrepareControl)
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<TControl, std::wstring, &TControl::GetLocalCaption, &TControl::SetLocalCaption>(
					"Caption", nullptr, Persistent,
					[](const TPropertyValue& Value)
					{
						ValidateCaption(std::get<std::wstring>(Value));
					},
					L"The control's caption or window title.", {}, Detail::TControlAccess::PrepareCaption)
					.WithCompiledRead("GetLocalCaption")
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<TControl, TControlGeometry, &TControl::GetGeometry, &TControl::SetGeometry>(
					"Geometry", nullptr, Persistent, nullptr, L"Position and size of the control.", {}, Detail::PrepareControlGeometry)
					.WithCompiledWrite(TCompiledFormWrite::Operation)
					.WithCategory(TPropertyCategory::Layout)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Geometry)),
				MakeProperty<TControl, TFontValue, &TControl::GetFont, &TControl::SetFont>("Font", nullptr, Persistent, nullptr,
					L"Authored font. Parent follows the visual parent. Explicit sizes are in typographic points, in exact 1/64 pt steps.", {},
					Detail::TNativeFontAccess::PrepareWrite)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Font)),
				MakeProperty<TControl, bool, &TControl::GetVisible, &TControl::SetVisible>(
					"Visible", nullptr, Persistent, nullptr, L"Whether the control is visible.", {}, Detail::TControlAccess::PrepareVisible)
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<TControl, bool, &TControl::GetLocalEnabled, &TControl::SetLocalEnabled>(
					"Enabled", nullptr, Persistent, nullptr, L"Whether the control accepts interaction.", {}, Detail::TControlAccess::PrepareEnabled)
					.WithCompiledRead("GetLocalEnabled")
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<TControl, TComponentRef<TComponent>, &TControl::GetParentReference, &TControl::SetParentReference>(
					"Parent", nullptr, TPropertyRole::Structural, nullptr, L"The visual parent of this control.")
					.WithCategory(TPropertyCategory::Design) };
			const std::array<TPropertyAssignment, 28> Defaults{ { { "AllowDrop", false }, { "GestureManager", TComponentRef<TComponent>{} },
				{ "InteractiveGestures", std::int64_t{ 16 } }, { "InteractiveGestureOptions", std::int64_t{ 16 } },
				{ "TabletOptions", std::int64_t{ 1 } }, { "ParentTabletOptions", true }, { "Anchors", std::int64_t{ 3 } },
				{ "MaxWidth", std::int64_t{ 0 } }, { "MaxHeight", std::int64_t{ 0 } }, { "Cursor", std::int64_t{ 0 } }, { "Hint", std::wstring{} },
				{ "ShowHint", false }, { "ParentShowHint", true }, { "DragMode", std::int64_t{ 0 } }, { "DragKind", std::int64_t{ 0 } },
				{ "UndockWidth", std::int64_t{ 0 } }, { "UndockHeight", std::int64_t{ 0 } }, { "LRDockWidth", std::int64_t{ 0 } },
				{ "TBDockHeight", std::int64_t{ 0 } }, { "Padding", TInsets{} }, { "Margins", TInsets{ 3, 3, 3, 3 } }, { "AlignWithMargins", false },
				{ "Font", TFontValue{ TParentFont{} } }, { "Caption", TPropertyValue(std::in_place_type<std::wstring>, L"") },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 80, 24 } } }, { "Visible", true }, { "Enabled", true },
				{ "ContextMenu", TComponentRef<TComponent>{} } } };

			return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
				Detail::TGestureAccess::Properties(Detail::TSharedControlAccess::Properties(
					Detail::TDockingState::Properties<TControl>(Detail::AccessibilityProperties<TControl>(Properties)))),
				{ MakeEvent<TControl, &TControl::GetOnMouseWheel>("OnMouseWheel", L"Handle a wheel delta before native scrolling.")
						.WithCategory(TPropertyCategory::Mouse),
					MakeEvent<TControl, &TControl::GetOnContextPopup>(
						"OnContextPopup", L"Handle a keyboard or pointer request before the context menu opens.")
						.WithCategory(TPropertyCategory::Mouse),
					MakeEvent<TControl, &TControl::GetOnDpiChanged>("OnDpiChanged", L"After the control has been laid out at a new DPI.")
						.WithCategory(TPropertyCategory::Layout),
					MakeEvent<TControl, &TControl::GetOnResize>("OnResize", L"When the effective client size changes.")
						.WithCategory(TPropertyCategory::Layout),
					MakeEvent<TControl, &TControl::GetOnGesture>("OnGesture", L"Handle a recognized stroke or an interactive touch gesture.")
						.WithCategory(TPropertyCategory::Action),
					MakeEvent<TControl, &TControl::GetOnStartDrag>("OnStartDrag", L"Customize the drag object when dragging starts.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TControl, &TControl::GetOnDragEnter>("OnDragEnter", L"Inspect the data and choose the initial drop effect.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TControl, &TControl::GetOnDragLeave>("OnDragLeave", L"The drag left without a drop.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TControl, &TControl::GetOnDragOver>("OnDragOver", L"Choose a drop effect at the pointer position.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TControl, &TControl::GetOnDragDrop>("OnDragDrop", L"Handle the accepted drop.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TControl, &TControl::GetOnEndDrag>("OnEndDrag", L"After a drag ends, including cancellation.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TControl, &TControl::GetOnStartDock>("OnStartDock", L"Customize the dock drag when dragging starts.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TControl, &TControl::GetOnEndDock>("OnEndDock", L"After the dock drag finishes.")
						.WithCategory(TPropertyCategory::DragDrop) },
				Dcl::TClassConstruction::Abstract, Detail::AccessibilityDefaults(Defaults, true),
				Detail::AccessibilityGroups<TControl>(
					std::array{ Detail::TSharedControlAccess::HintVisibility(), Detail::TGestureAccess::TabletGroup() }),
				TVisualCapabilities{ true, false, false }, nullptr, nullptr, &Detail::ValidateControlGraph);
		}();
		return Type;
	}

	bool TWinControl::HasClientEdge() const
	{
		if (Kind_ == TNativeKind::TextEdit)
			return static_cast<const TTextEdit&>(*this).GetBorder();
		if (const auto& Scroll = NativeState_->Scrolling)
			return Scroll->Border == TBorderStyle::Single;
		return NativeState_->ClientBorder == TBorderStyle::Single;
	}

	TBorderStyle TWinControl::GetClientBorderStyle() const
	{
		GetContext().CheckThread();
		return NativeState_->ClientBorder;
	}

	void TWinControl::SetClientBorderStyle(TBorderStyle Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (Value != TBorderStyle::Single && Value != TBorderStyle::None)
			throw std::invalid_argument("Invalid border style.");
		if (NativeState_->ClientBorder == Value)
			return;
		NativeState_->ClientBorder = Value;
		ProjectClientBorder(*this);
	}

	void TWinControl::ProjectClientBorder(TComponent& Owner)
	{
		auto& Control = static_cast<TWinControl&>(Owner);
		const auto Window = Control.Handle_;
		if (!Window)
			return;
		const auto Generation = Control.NativeGeneration_;
		const auto Border = Control.NativeState_->ClientBorder;
		const TComponentRef<TWinControl> Self(Control);
		const auto Current = [&]
		{
			return Self && Control.Handle_ == Window && Control.NativeGeneration_ == Generation && Control.NativeState_->ClientBorder == Border;
		};
		Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
		Detail::ApplyClientEdge(Window, Border, false, Current);
		if (Current())
			Detail::TLayoutAccess::Request(Control);
		if (Current())
			Detail::TLayoutAccess::Flush(Control);
		Detail::TCallbackFailureScope::Check();
	}

	TPropertyDescriptor TWinControl::ClientBorderProperty(void (*CheckReceiver)(TComponent&))
	{
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Single" } };
		return TPropertyDescriptor(
			"BorderStyle", TValueKind::Integer,
			[](const TComponent& C) -> TPropertyValue
			{
				return static_cast<std::int64_t>(static_cast<const TWinControl&>(C).GetClientBorderStyle());
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				static_cast<TWinControl&>(C).SetClientBorderStyle(static_cast<TBorderStyle>(std::get<std::int64_t>(V)));
			},
			nullptr, TPropertyRole::PersistentValue,
			[](const TPropertyValue& V)
			{
				const auto I = std::get<std::int64_t>(V);
				if (I != 0 && I != 1)
					throw std::invalid_argument("Invalid border style.");
			},
			nullptr, CheckReceiver, L"Draws a border around the control.", Choices, TReferenceLoadPhase::References, nullptr,
			[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Slot = static_cast<TWinControl&>(C).NativeState_->ClientBorder;
				return std::make_unique<Detail::TPreparedStoredField<TBorderStyle, &TWinControl::ProjectClientBorder>>(
					C, Slot, static_cast<TBorderStyle>(std::get<std::int64_t>(V.front())));
			})
			.WithCategory(TPropertyCategory::Appearance);
	}

	std::int64_t TWinControl::GetTabOrder() const
	{
		GetContext().CheckThread();
		if (!Parent_)
			return -1;
		const auto& List = Parent_->NativeState_->TabList;
		return std::ranges::find(List, this) - List.begin();
	}

	void TWinControl::SetTabOrder(std::int64_t Value)
	{
		CheckMutable();
		if (!Parent_)
			return;
		if (!Parent_->NativeState_->MoveTab(*this, Value))
			return;
		const TComponentRef<TWinControl> Self(*this);
		RefreshTabGroup(Parent_);
		if (Self)
			Detail::NativeAccessibleDialogChanged(*this);
	}

	bool TWinControl::GetTabStop() const
	{
		GetContext().CheckThread();
		return TabStop_;
	}

	void TWinControl::SetTabStop(bool Value)
	{
		CheckMutable();
		if (TabStop_ == Value)
			return;
		TabStop_ = Value;
		ProjectTabStop(*this);
	}

	void TWinControl::ProjectTabStop(TComponent& Owner)
	{
		auto& Control = static_cast<TWinControl&>(Owner);
		if (!Control.Handle_ || Control.GetMode() != TCreationMode::Runtime)
			return;
		// On a top-level window the same style bit controls the maximize button.
		if (!(GetWindowLongPtrW(Control.Handle_, GWL_STYLE) & WS_CHILD))
			return;
		Detail::TAccessiblePublicationBatch Accessibility(Control.GetContext());
		const TComponentRef<TWinControl> Self(Control);
		const auto Window = Control.Handle_;
		const bool Stop = Control.EffectiveTabStop();
		const auto SetBit = [&](int Index, LONG_PTR Bit, bool Set)
		{
			const auto Before = GetWindowLongPtrW(Window, Index);
			const auto After = Set ? Before | Bit : Before & ~Bit;
			if (Before == After)
				return;
			SetLastError(ERROR_SUCCESS);
			if (SetWindowLongPtrW(Window, Index, After))
				return;
			// A zero previous style is valid. Synchronous style notifications can set last error.
			const auto Error = GetLastError();
			if (Error && Self && Control.Handle_ == Window && Control.EffectiveTabStop() == Stop &&
				(GetWindowLongPtrW(Window, Index) & Bit) != (After & Bit))
				throw std::system_error(Error, std::system_category(), "Set tab navigation style");
		};
		if (!Control.RefreshTabGroup(Control.GetParent()))
		{
			SetBit(GWL_STYLE, WS_TABSTOP, Stop);
		}
		if (Self && Control.Handle_ == Window)
		{
			Detail::NativeAccessibleDialogChanged(Control);
			Detail::TAccessibilityAccess::Changed(Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		}
	}

	const Dcl::TClassIdentity& TWinControl::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TWinControl", &TControl::StaticIdentity());
		return Identity;
	}

	const TClassDescriptor& TWinControl::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const std::array Properties{ MakeProperty<TWinControl, std::int64_t, &TWinControl::GetTabOrder, &TWinControl::SetTabOrder>("TabOrder",
											 nullptr, TPropertyRole::PersistentValue, nullptr, L"Position in the parent's keyboard navigation order.",
											 {}, Detail::TFormAccess::PrepareTabOrder)
											 .WithCategory(TPropertyCategory::Focus),
				MakeProperty<TWinControl, bool, &TWinControl::GetTabStop, &TWinControl::SetTabStop>("TabStop", nullptr,
					TPropertyRole::PersistentValue, nullptr, L"Include this control in keyboard Tab navigation.", {},
					[](TComponent& Owner, std::span<const TPropertyValue>,
						std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& Control = Detail::DescriptorReceiver<TWinControl>(Owner);
						return std::make_unique<Detail::TPreparedStoredField<bool, ProjectTabStop>>(
							Control, Control.TabStop_, std::get<bool>(Values.front()));
					})
					.WithCategory(TPropertyCategory::Focus),
				MakeProperty<TWinControl, std::int64_t, &TWinControl::GetControlId, &TWinControl::SetControlId>("ControlId", nullptr,
					TPropertyRole::RuntimeOnly,
					[](const TPropertyValue& V)
					{
						const auto Id = std::get<std::int64_t>(V);
						if (Id < 0 || Id > 0x0fff)
							throw std::out_of_range("Control ID is outside the native child range.");
					}) };

			return TClassDescriptor(StaticIdentity(), &TControl::StaticClass(),
				Detail::TDockingState::Properties<TWinControl>(std::vector(Properties.begin(), Properties.end())),
				{ MakeEvent<TWinControl, &TWinControl::GetOnGetSiteInfo>("OnGetSiteInfo", L"Adjust the docking influence rectangle and eligibility.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TWinControl, &TWinControl::GetOnDockOver>("OnDockOver", L"Accept or reject a dock drag over this site.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TWinControl, &TWinControl::GetOnDockDrop>("OnDockDrop", L"After a client docks here.")
						.WithCategory(TPropertyCategory::DragDrop),
					MakeEvent<TWinControl, &TWinControl::GetOnUnDock>("OnUnDock", L"Allow or refuse removal of a dock client.")
						.WithCategory(TPropertyCategory::DragDrop) },
				Dcl::TClassConstruction::Abstract,
				{ { "TabOrder", std::int64_t{ -1 } }, { "TabStop", false }, { "DockSite", false }, { "UseDockManager", false } });
		}();
		return Type;
	}

	const Dcl::TClassIdentity& TForm::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TForm", &TScrollingWinControl::StaticIdentity(),
			[]
			{
				auto Traits = TScrollingWinControl::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				Traits.Visual = { true, true, true, false, false };
				Traits.Layout = { 0, false, true, true, false };
				Traits.Geometry = Dcl::TFormGeometry{ { 100, 100 }, { 640, 480 } };
				Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown |
					Dcl::Detail::InputMouseUp | Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave |
					Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
				return Traits;
			}());
		return Identity;
	}

	template<Detail::TFormAccess::TAuthoredProperty Property, int Maximum = -1>
	static TPropertyDescriptor FormOption(
		std::string_view Name, TValueKind Kind, std::wstring_view Description, std::span<const TPropertyChoice> Choices = {})
	{
		using Access = Detail::TFormAccess;
		constexpr bool Reference = Property == Access::TAuthoredProperty::WindowMenu;
		TPropertyDescriptor::TValidator Validate = nullptr;
		if constexpr (Maximum >= 0)
			Validate = [](const TPropertyValue& Value)
			{
				const auto N = std::get<std::int64_t>(Value);
				if (N < 0 || N > Maximum)
					throw std::invalid_argument("Form option outside its accepted range.");
			};
		return TPropertyDescriptor(
			Name, Kind,
			[](const TComponent& C)
			{
				return Access::OptionValue(Detail::DescriptorReceiver<TForm>(C), Property);
			},
			[](TComponent& C, const TPropertyValue& Value)
			{
				Access::SetOption(Detail::DescriptorReceiver<TForm>(C), Property, Value);
			},
			Reference ? &TMenuItem::StaticIdentity() : nullptr, TPropertyRole::PersistentValue, Validate, nullptr,
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TForm>(C);
			},
			Description, Choices, Reference ? TReferenceLoadPhase::Attachments : TReferenceLoadPhase::References, nullptr,
			Access::PrepareAuthored<Property>, {}, Reference ? TReferenceDeletion::Clear : TReferenceDeletion::Refuse)
			.WithCategory(TPropertyCategory::Appearance);
	}

	const TClassDescriptor& TForm::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			constexpr auto Persistent = TPropertyRole::PersistentValue;
			const auto Receiver = +[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TForm>(C);
			};
			const std::array BorderChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Window" }, TPropertyChoice{ std::int64_t{ 1 }, L"Dialog" },
				TPropertyChoice{ std::int64_t{ 2 }, L"ToolWindow" }, TPropertyChoice{ std::int64_t{ 3 }, L"None" },
				TPropertyChoice{ std::int64_t{ 4 }, L"Single" }, TPropertyChoice{ std::int64_t{ 5 }, L"SizeToolWindow" } };
			const std::array PlacementChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Manual" }, TPropertyChoice{ std::int64_t{ 1 }, L"CenterOwner" },
				TPropertyChoice{ std::int64_t{ 2 }, L"DefaultPosition" }, TPropertyChoice{ std::int64_t{ 3 }, L"CenterScreen" } };
			const std::array OwnProperties{
				FormOption<Detail::TFormAccess::TAuthoredProperty::FormStyle, 3>("FormStyle", TValueKind::Integer,
					L"How the form participates in the desktop or its document frame.",
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Normal" }, TPropertyChoice{ std::int64_t{ 1 }, L"MDIForm" },
						TPropertyChoice{ std::int64_t{ 2 }, L"MDIChild" }, TPropertyChoice{ std::int64_t{ 3 }, L"StayOnTop" } }),
				FormOption<Detail::TFormAccess::TAuthoredProperty::BorderIcons, 15>(
					"BorderIcons", TValueKind::Integer, L"Commands available in the window caption.")
					.WithSetMembers({ "SystemMenu", "Minimize", "Maximize", "Help" }),
				FormOption<Detail::TFormAccess::TAuthoredProperty::WindowState, 2>("WindowState", TValueKind::Integer,
					L"Restored, minimized or maximized window state.",
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Normal" }, TPropertyChoice{ std::int64_t{ 1 }, L"Minimized" },
						TPropertyChoice{ std::int64_t{ 2 }, L"Maximized" } }),
				FormOption<Detail::TFormAccess::TAuthoredProperty::TileMode, 1>("TileMode", TValueKind::Integer,
					L"Direction used when tiling document windows.",
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Horizontal" }, TPropertyChoice{ std::int64_t{ 1 }, L"Vertical" } }),
				FormOption<Detail::TFormAccess::TAuthoredProperty::ShowInTaskbar>(
					"ShowInTaskbar", TValueKind::Boolean, L"Show an ordinary application window on the taskbar."),
				FormOption<Detail::TFormAccess::TAuthoredProperty::AlphaBlend>("AlphaBlend", TValueKind::Boolean, L"Apply uniform opacity to the window."),
				FormOption<Detail::TFormAccess::TAuthoredProperty::AlphaBlendValue, 255>(
					"AlphaBlendValue", TValueKind::Integer, L"Window opacity from 0 to 255."),
				FormOption<Detail::TFormAccess::TAuthoredProperty::TransparentColor>(
					"TransparentColor", TValueKind::Boolean, L"Make pixels matching the transparent color invisible."),
				FormOption<Detail::TFormAccess::TAuthoredProperty::TransparentColorValue>(
					"TransparentColorValue", TValueKind::Color, L"Color made transparent on the window.")
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				FormOption<Detail::TFormAccess::TAuthoredProperty::WindowMenu>(
					"WindowMenu", TValueKind::ComponentReference, L"Submenu that lists the open document windows."),
				MakeProperty<TForm, bool, &TForm::GetShowTitleBar, &TForm::SetShowTitleBar>("ShowTitleBar", nullptr,
												Persistent, nullptr, L"Show the window title bar and its system buttons.", {},
												Detail::TFormAccess::PrepareTitleBar)
												.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<TForm, bool, &TForm::GetKeyPreview, &TForm::SetKeyPreview>("KeyPreview", nullptr, Persistent, nullptr,
					L"Preview ordinary native key and character input on the containing form before the target control.", {},
					Detail::TFormAccess::PrepareKeyPreview)
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<TForm, TImageCollection, &TForm::GetIcon, &TForm::SetIcon>(
					"Icon", nullptr, Persistent,
					[](const TPropertyValue& V)
					{
						Detail::ValidateSingleIcon(std::get<TImageCollection>(V));
					},
					L"Icon shown in the window caption, the taskbar and the task switcher. Without an image the application icon is used.", {},
					Detail::TFormAccess::PrepareIcon)
					.WithCategory(TPropertyCategory::Appearance)
					.WithWireFormat(TPropertyWireFormat::SingleImage)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)),
				TPropertyDescriptor(
					"BorderStyle", TValueKind::Integer,
					[](const TComponent& C) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<TForm>(C).GetBorderStyle());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TForm>(C).SetBorderStyle(static_cast<TFormBorderStyle>(std::get<std::int64_t>(V)));
					},
					nullptr, Persistent,
					[](const TPropertyValue& V)
					{
						const auto N = std::get<std::int64_t>(V);
						if (N < 0 || N > 5)
							throw std::invalid_argument("Unknown form border style.");
					},
					nullptr, Receiver, L"Authored Runtime window style; Design hosting retains its own native presentation.", BorderChoices,
					TReferenceLoadPhase::References, nullptr,
					Detail::TFormAccess::PrepareAuthored<Detail::TFormAccess::TAuthoredProperty::BorderStyle>).WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Appearance),
				TPropertyDescriptor(
					"Placement", TValueKind::Integer,
					[](const TComponent& C) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<TForm>(C).GetPlacement());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TForm>(C).SetPlacement(static_cast<TFormPlacement>(std::get<std::int64_t>(V)));
					},
					nullptr, Persistent,
					[](const TPropertyValue& V)
					{
						const auto N = std::get<std::int64_t>(V);
						if (N < 0 || N > 3)
							throw std::invalid_argument("Unknown form placement.");
					},
					nullptr, Receiver, L"Initial window location: authored position, centered on the owner or monitor, or chosen by Windows.", PlacementChoices,
					TReferenceLoadPhase::References, nullptr, Detail::TFormAccess::PrepareAuthored<Detail::TFormAccess::TAuthoredProperty::Placement>)
					.WithCategory(TPropertyCategory::Behavior),
				TPropertyDescriptor(
					"ActiveControl", TValueKind::ComponentReference,
					[](const TComponent& C) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<TForm>(C).GetConfiguredActiveControl());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TForm>(C).SetActiveControl(Detail::StoredReferenceValue<TWinControl>(V));
					},
					&TWinControl::StaticIdentity(), Persistent, nullptr, nullptr, Receiver,
					L"Child to focus on first activation. When unavailable, focus follows tab order.", {}, TReferenceLoadPhase::Attachments,
					nullptr, Detail::TFormAccess::PrepareAuthored<Detail::TFormAccess::TAuthoredProperty::ActiveControl>)
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCompiledRead("GetConfiguredActiveControl")
					.WithCategory(TPropertyCategory::Focus),
				TPropertyDescriptor(
					"DefaultButton", TValueKind::ComponentReference,
					[](const TComponent& C) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<TForm>(C).GetDefaultButton());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TForm>(C).SetDefaultButton(Detail::StoredReferenceValue<TButton>(V));
					},
					&TButton::StaticIdentity(), Persistent, nullptr, nullptr, Receiver,
					L"Button invoked for the form's default command; must belong to its visual ancestry.", {}, TReferenceLoadPhase::Attachments,
					nullptr, Detail::TFormAccess::PrepareAuthored<Detail::TFormAccess::TAuthoredProperty::DefaultButton>)
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				TPropertyDescriptor(
					"CancelButton", TValueKind::ComponentReference,
					[](const TComponent& C) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<TForm>(C).GetCancelButton());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TForm>(C).SetCancelButton(Detail::StoredReferenceValue<TButton>(V));
					},
					&TButton::StaticIdentity(), Persistent, nullptr, nullptr, Receiver,
					L"Button invoked for the form's cancel command; must belong to its visual ancestry.", {}, TReferenceLoadPhase::Attachments,
					nullptr, Detail::TFormAccess::PrepareAuthored<Detail::TFormAccess::TAuthoredProperty::CancelButton>).WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				TPropertyDescriptor(
					"ActionList", TValueKind::ComponentReference,
					[](const TComponent& C) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<TForm>(C).GetActionList());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TForm>(C).SetActionList(Detail::StoredReferenceValue<TActionList>(V));
					},
					&TActionList::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& C)
					{
						(void)Detail::DescriptorReceiver<TForm>(C);
					},
					L"The action list used by this form; none clears the reference.", {}, TReferenceLoadPhase::References, nullptr,
					Detail::TCommandAccess::PrepareFormActions).WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Action),
				TPropertyDescriptor(
					"MainMenu", TValueKind::ComponentReference,
					[](const TComponent& C) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<TForm>(C).GetMainMenu());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TForm>(C).SetMainMenu(Detail::StoredReferenceValue<TMainMenu>(V));
					},
					&TMainMenu::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& C)
					{
						(void)Detail::DescriptorReceiver<TForm>(C);
					},
					L"The main menu attached to this form; none detaches it.", {}, TReferenceLoadPhase::Attachments, nullptr,
					Detail::TCommandAccess::PrepareFormMenu).WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior) };
			const std::array<TPropertyAssignment, 22> OwnDefaults{ { { "FormStyle", static_cast<std::int64_t>(TFormStyle::Normal) },
				{ "BorderIcons", static_cast<std::int64_t>(TBorderIcons::SystemMenu | TBorderIcons::Minimize | TBorderIcons::Maximize) },
				{ "WindowState", static_cast<std::int64_t>(TWindowState::Normal) }, { "TileMode", static_cast<std::int64_t>(TTileMode::Horizontal) },
				{ "ShowInTaskbar", true }, { "AlphaBlend", false }, { "AlphaBlendValue", std::int64_t{ 255 } }, { "TransparentColor", false },
				{ "TransparentColorValue", TColorValue{ TSystemColor::ControlFace } }, { "WindowMenu", TComponentRef<TComponent>{} },

				{ "ShowTitleBar", true }, { "Icon", TImageCollection{} }, { "Font", TFontValue{ TSystemMessageFont{} } },
				{ "Geometry", TControlGeometry{ TFormGeometry{ { 100, 100 }, { 640, 480 } } } }, { "ActionList", TComponentRef<TComponent>{} },
				{ "MainMenu", TComponentRef<TComponent>{} }, { "BorderStyle", std::int64_t{ 0 } }, { "Placement", std::int64_t{ 0 } },
				{ "KeyPreview", false }, { "ActiveControl", TComponentRef<TComponent>{} }, { "DefaultButton", TComponentRef<TComponent>{} },
				{ "CancelButton", TComponentRef<TComponent>{} } } };
			const auto Properties = Detail::WithLayoutProperties<0>(OwnProperties);
			const auto Defaults = Detail::WithLayoutDefaults<0>(OwnDefaults);

			auto Colors = MakeContentColorMetadata(ColorDefaults_);
			for (const auto& Property : Properties)
				Colors.Properties.push_back(Property);
			Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
			return TClassDescriptor(StaticIdentity(), &TScrollingWinControl::StaticClass(), std::move(Colors.Properties),
				Detail::ControlInputEvents<TForm,
					Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
						Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputKeyDown | Detail::InputKeyPress |
						Detail::InputKeyUp>(std::array{
					MakeEvent<TForm, &TForm::GetOnBeforeDpiChange>("OnBeforeDpiChange", L"Before applying the form's new DPI and suggested bounds.")
						.WithCategory(TPropertyCategory::Layout),
					MakeEvent<TForm, &TForm::GetOnShow>("OnShow", L"When the form becomes visible.").WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnShown>("OnShown", L"Once on the first presentation of the form.")
						.WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnHide>("OnHide", L"When the form becomes hidden.").WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnActivate>("OnActivate", L"When the form becomes active.").WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnDeactivate>("OnDeactivate", L"When the form loses activation.")
						.WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnClose>("OnClose", L"When a close is accepted, before the window is released.")
						.WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnCloseQuery>("OnCloseQuery", L"Set Allow to false to keep the form open.")
						.WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnMenuStart>("OnMenuStart", L"When menu tracking begins.").WithCategory(TPropertyCategory::Action),
					MakeEvent<TForm, &TForm::GetOnMenuComplete>("OnMenuComplete", L"When menu tracking ends.")
						.WithCategory(TPropertyCategory::Action) }),
				Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, true, true },
				nullptr, Detail::ValidateFormSettings, &Detail::ValidateFormMenuGraph, {}, Detail::RootLayout);
		}();
		return Type;
	}

	const TClassIdentity& TFrame::StaticIdentity()
	{
		static const TClassIdentity Identity("TFrame", &TPanel::StaticIdentity(),
			[]
			{
				auto Traits = TPanel::StaticIdentity().GetTraits();
				Traits.Visual = { true, true, false, false, true };
				return Traits;
			}());
		return Identity;
	}

	const TClassDescriptor& TFrame::StaticClass()
	{
		static const TClassDescriptor Descriptor(StaticIdentity(), &TPanel::StaticClass(), {}, {}, TClassConstruction::Concrete, {}, {},
			TVisualCapabilities{ true, true, false, false, true }, nullptr, nullptr, nullptr, PanelFrameProperties);
		return Descriptor;
	}

	TFrame::TFrame(TConstructionKey Key)
		: TPanel(Key)
	{
		InitializeShowCaption(false);
	}

	const TClassIdentity& TFrame::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const Dcl::TClassIdentity& TPanel::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TPanel", &TWinControl::StaticIdentity(),
			[]
			{
				auto Traits = TWinControl::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				Traits.Visual = { true, true, false, false, false };
				Traits.Layout = { 63, true, true, true, false };
				Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 100 };
				Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown |
					Dcl::Detail::InputMouseUp | Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave |
					Dcl::Detail::InputEnter | Dcl::Detail::InputExit;
				return Traits;
			}());
		return Identity;
	}

	namespace
	{
		const auto& CaptionAlignments()
		{
			static const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"Left" }, TPropertyChoice{ std::int64_t{ 1 }, L"Center" },
				TPropertyChoice{ std::int64_t{ 2 }, L"Right" } };
			return Choices;
		}

		const auto& CaptionLayouts()
		{
			static const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"Top" }, TPropertyChoice{ std::int64_t{ 1 }, L"Center" },
				TPropertyChoice{ std::int64_t{ 2 }, L"Bottom" } };
			return Choices;
		}
	}

	TTextAlignment TPanel::GetAlignment() const
	{
		GetContext().CheckThread();
		return Alignment_;
	}

	void TPanel::SetAlignment(TTextAlignment Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (static_cast<unsigned>(Value) > static_cast<unsigned>(TTextAlignment::Right))
			throw std::invalid_argument("Invalid Alignment value.");
		if (Alignment_ == Value)
			return;
		Alignment_ = Value;
		Refresh();
	}

	TTextLayout TPanel::GetVerticalAlignment() const
	{
		GetContext().CheckThread();
		return VerticalAlignment_;
	}

	void TPanel::SetVerticalAlignment(TTextLayout Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (static_cast<unsigned>(Value) > static_cast<unsigned>(TTextLayout::Bottom))
			throw std::invalid_argument("Invalid VerticalAlignment value.");
		if (VerticalAlignment_ == Value)
			return;
		VerticalAlignment_ = Value;
		Refresh();
	}

	void TPanel::Refresh()
	{
		if (GetHandle())
			InvalidateRect(GetHandle(), nullptr, TRUE);
	}

	const TClassDescriptor& TPanel::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			using C = TPanel;
			constexpr auto Persistent = TPropertyRole::PersistentValue;
			const std::array Bevels{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Lowered" },
				TPropertyChoice{ std::int64_t{ 2 }, L"Raised" } };
			const auto Receiver = [](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			};
			const std::array<TPropertyAssignment, 8> OwnDefaults{ { TPropertyAssignment{
																		"Alignment", static_cast<std::int64_t>(TTextAlignment::Center) },
				TPropertyAssignment{ "VerticalAlignment", static_cast<std::int64_t>(TTextLayout::Center) },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 100 } } }, { "FullRepaint", true },
				{ "BevelOuter", static_cast<std::int64_t>(TPanelBevel::None) }, { "BevelInner", static_cast<std::int64_t>(TPanelBevel::None) },
				{ "BevelWidth", std::int64_t{ 1 } }, { "ShowCaption", true } } };
			const std::array OwnProperties{ TPropertyDescriptor(
												"BevelOuter", TValueKind::Integer,
												[](const TComponent& O) -> TPropertyValue
												{
													return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetBevelOuter());
												},
												[](TComponent& O, const TPropertyValue& V)
												{
													Detail::DescriptorReceiver<C>(O).SetBevelOuter(
														static_cast<TPanelBevel>(std::get<std::int64_t>(V)));
												},
												nullptr, Persistent, nullptr, nullptr, Receiver, L"Outer edge drawn around the panel.", Bevels,
												TReferenceLoadPhase::References, nullptr, Detail::TPanelWrite<C, &C::BevelOuter_>::Prepare)
												.WithCategory(TPropertyCategory::Appearance),
				TPropertyDescriptor(
					"BevelInner", TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetBevelInner());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetBevelInner(static_cast<TPanelBevel>(std::get<std::int64_t>(V)));
					},
					nullptr, Persistent, nullptr, nullptr, Receiver, L"Inner edge drawn inside the outer edge.", Bevels,
					TReferenceLoadPhase::References, nullptr, Detail::TPanelWrite<C, &C::BevelInner_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				TPropertyDescriptor(
					"BevelWidth", TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return std::int64_t{ Detail::DescriptorReceiver<C>(O).GetBevelWidth() };
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetBevelWidth(static_cast<int>(std::get<std::int64_t>(V)));
					},
					nullptr, Persistent, nullptr,
					[](const TPropertyValue& V)
					{
						const auto Width = std::get<std::int64_t>(V);
						if (Width < 1 || Width > 32767)
							throw std::out_of_range("BevelWidth must be in 1..32767.");
					},
					Receiver, L"Width of each edge.", {}, TReferenceLoadPhase::References, nullptr, Detail::TPanelWrite<C, &C::BevelWidth_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, bool, &C::GetFullRepaint, &C::SetFullRepaint>("FullRepaint", nullptr, Persistent, nullptr,
					L"Redraw the entire panel when its size changes.", {},
					[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& Panel = Detail::DescriptorReceiver<C>(O);
						return std::make_unique<Detail::TPreparedStoredField<bool>>(Panel, Panel.FullRepaint_, std::get<bool>(V.front()));
					})
					.WithCategory(TPropertyCategory::Appearance),
				Detail::TModernControlAccess::Property<C, &C::Alignment_, &C::SetAlignment>(
					"Alignment", L"Horizontal alignment of the panel caption.", Detail::ModernInteger<0, 2>, CaptionAlignments())
					.WithCategory(TPropertyCategory::Appearance),
				Detail::TModernControlAccess::Property<C, &C::VerticalAlignment_, &C::SetVerticalAlignment>(
					"VerticalAlignment", L"Vertical position of the panel caption.", Detail::ModernInteger<0, 2>, CaptionLayouts())
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, bool, &C::GetShowCaption, &C::SetShowCaption>(
					"ShowCaption", nullptr, Persistent, nullptr, L"Draw the panel caption.", {}, Detail::TPanelWrite<C, &C::ShowCaption_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance) };
			const auto Properties = Detail::WithLayoutProperties<63>(OwnProperties);
			const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);

			auto Colors = Detail::ParentBackgroundMetadata(ColorDefaults_);
			for (const auto& Property : Properties)
				Colors.Properties.push_back(Property);
			Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
			return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
				Detail::ControlInputEvents<TPanel,
					Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
						Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit>(),
				Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, true, false },
				nullptr, nullptr, nullptr, {}, Detail::OrdinaryLayout);
		}();
		return Type;
	}

	TTextAlignment TLabel::GetAlignment() const
	{
		GetContext().CheckThread();
		return Alignment_;
	}

	void TLabel::SetAlignment(TTextAlignment Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (static_cast<unsigned>(Value) > static_cast<unsigned>(TTextAlignment::Right))
			throw std::invalid_argument("Invalid Alignment value.");
		if (Alignment_ == Value)
			return;
		Alignment_ = Value;
		Refresh();
	}

	TTextLayout TLabel::GetLayout() const
	{
		GetContext().CheckThread();
		return Layout_;
	}

	void TLabel::SetLayout(TTextLayout Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (static_cast<unsigned>(Value) > static_cast<unsigned>(TTextLayout::Bottom))
			throw std::invalid_argument("Invalid Layout value.");
		if (Layout_ == Value)
			return;
		Layout_ = Value;
		Refresh();
	}

	TEllipsisPosition TLabel::GetEllipsisPosition() const
	{
		GetContext().CheckThread();
		return EllipsisPosition_;
	}

	void TLabel::SetEllipsisPosition(TEllipsisPosition Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (static_cast<unsigned>(Value) > static_cast<unsigned>(TEllipsisPosition::Word))
			throw std::invalid_argument("Invalid EllipsisPosition value.");
		if (EllipsisPosition_ == Value)
			return;
		EllipsisPosition_ = Value;
		Refresh();
	}

	bool TLabel::GetShowAccelChar() const
	{
		GetContext().CheckThread();
		return ShowAccelChar_;
	}

	void TLabel::SetShowAccelChar(bool Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (ShowAccelChar_ == Value)
			return;
		ShowAccelChar_ = Value;
		Refresh();
	}

	bool TLabel::GetWordWrap() const
	{
		GetContext().CheckThread();
		return WordWrap_;
	}

	void TLabel::SetWordWrap(bool Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (WordWrap_ == Value)
			return;
		WordWrap_ = Value;
		Refresh();
	}

	bool TLabel::GetAutoSize() const
	{
		GetContext().CheckThread();
		return AutoSize_;
	}

	void TLabel::SetAutoSize(bool Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (AutoSize_ == Value)
			return;
		AutoSize_ = Value;
		Refresh();
	}

	void TLabel::ProjectAutoSize(TComponent& Target)
	{
		auto& Label = static_cast<TLabel&>(Target);
		if (Label.GetHandle())
			Detail::TLayoutAccess::ChangeAlignment(Label, Detail::TLayoutAccess::TLayoutChange::Geometry);
	}

	void TLabel::Refresh()
	{
		const auto Window = GetHandle();
		if (!Window)
			return;
		const TComponentRef<TLabel> Self(*this);
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		const auto Desired = (Style & ~(SS_TYPEMASK | SS_CENTERIMAGE | SS_ELLIPSISMASK | SS_NOPREFIX)) | StaticCaptionBits(*this);
		if (Desired != Style && !SetWindowLongPtrW(Window, GWL_STYLE, Desired))
			NativeError("Set label caption style");
		if (!Self || GetHandle() != Window)
			return;
		InvalidateRect(Window, nullptr, TRUE);
		if ((Style ^ Desired) & SS_NOPREFIX)
		{
			Detail::NativeAccessibleDialogChanged(*this);
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		}
		if (Self && GetHandle() == Window)
			ProjectAutoSize(*this);
	}

	UINT TLabel::CaptionFlags() const
	{
		UINT Flags = CaptionAlignment(Alignment_);
		if (!ShowAccelChar_)
			Flags |= DT_NOPREFIX;
		if (WordWrap_)
			Flags |= DT_WORDBREAK;
		if (AutoSize_ || EllipsisPosition_ == TEllipsisPosition::None)
			return Flags | DT_EXPANDTABS;
		if (!WordWrap_)
			Flags |= DT_SINGLELINE;
		if (EllipsisPosition_ == TEllipsisPosition::Path)
			return Flags | DT_PATH_ELLIPSIS;
		return Flags | (EllipsisPosition_ == TEllipsisPosition::Word ? DT_WORD_ELLIPSIS : DT_END_ELLIPSIS);
	}

	void TLabel::PaintCaption(HDC Dc) const
	{
		const auto Window = GetHandle();
		const auto Lifetime = Detail::TNativeFontAccess::PaintLifetime(*this);
		Detail::TNativeDcState Save(Dc, Lifetime);
		RECT Bounds{};
		GetClientRect(Window, &Bounds);
		const auto Brush = reinterpret_cast<HBRUSH>(
			SendMessageW(::GetParent(Window), WM_CTLCOLORSTATIC, reinterpret_cast<WPARAM>(Dc), reinterpret_cast<LPARAM>(Window)));
		if (!Lifetime->Current)
			return;
		FillRect(Dc, &Bounds, Brush);
		const auto Selected = Detail::TNativeFontAccess::Select(*this, Dc, Lifetime);
		SetBkMode(Dc, TRANSPARENT);
		if (!IsWindowEnabled(Window))
			::SetTextColor(Dc, SystemColor(COLOR_GRAYTEXT));
		std::wstring Text(GetWindowTextLengthW(Window) + 1, L' ');
		const auto Length = GetWindowTextW(Window, Text.data(), static_cast<int>(Text.size()));
		auto Flags = CaptionFlags();
		if (ShowAccelChar_ && (SendMessageW(Window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL))
			Flags |= DT_HIDEPREFIX;
		if (Layout_ != TTextLayout::Top)
		{
			auto Measured = Bounds;
			DrawTextW(Dc, Text.data(), Length, &Measured, Flags | DT_CALCRECT);
			const auto Free = std::max(0L, Bounds.bottom - Measured.bottom);
			Bounds.top += Layout_ == TTextLayout::Center ? Free / 2 : Free;
		}
		DrawTextW(Dc, Text.data(), Length, &Bounds, Flags);
	}

	bool TLabel::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
	{
		// STATIC centers only a single line vertically and wraps centered and right-aligned text by default.
		if ((Message == WM_PAINT || Message == WM_PRINTCLIENT) &&
			(Layout_ == TTextLayout::Bottom ||
				(WordWrap_ && (Layout_ == TTextLayout::Center || (!AutoSize_ && EllipsisPosition_ != TEllipsisPosition::None))) ||
				(!WordWrap_ && Layout_ == TTextLayout::Top && Alignment_ != TTextAlignment::Left) ||
				(!IsWindowEnabled(GetHandle()) && Detail::DarkModeEnabled())))
		{
			if (Message == WM_PAINT && !WParam)
			{
				Detail::TNativePaintScope Paint(GetHandle(), Detail::TNativeFontAccess::PaintLifetime(*this));
				PaintCaption(Paint.GetDc());
			}
			else
				PaintCaption(reinterpret_cast<HDC>(WParam));
			Result = 0;
			return true;
		}
		return TWinControl::NativeMessage(Message, WParam, LParam, Result);
	}

	std::optional<TPixelSize> TLabel::MeasureAutomaticSize(int AvailableWidth) const
	{
		if (!AutoSize_)
			return {};
		const auto Placement = GetAlign();
		if (Placement != TAlign::None && Placement != TAlign::Top && Placement != TAlign::Bottom)
			return {};
		const auto Window = GetHandle();
		if (!Window || !Detail::TNativeFontAccess::HasView(*this))
			return {};
		if (WordWrap_ && (GetMinWidth() || GetMaxWidth()))
		{
			const auto Dpi = *GetWindowDpi();
			const int Minimum = LogicalToPixels(TLogicalSize{ GetMinWidth(), 0 }, Dpi).Width;
			const int Maximum = GetMaxWidth() ? LogicalToPixels(TLogicalSize{ GetMaxWidth(), 0 }, Dpi).Width : INT_MAX;
			AvailableWidth = std::clamp(AvailableWidth, Minimum, Maximum);
		}
		// The caption is projected before the model write completes. Measure the text the static actually displays.
		std::wstring Text(GetWindowTextLengthW(Window) + 1, L' ');
		const int Length = GetWindowTextW(Window, Text.data(), static_cast<int>(Text.size()));
		const auto Edge = Detail::TLayoutAccess::Insets(*this);
		RECT Bounds{ 0, 0, WordWrap_ ? std::max(1L, AvailableWidth - Edge.cx) : 0L, 0 };
		const auto Dc = GetDC(Window);
		if (!Dc)
			NativeError("Measure label text");

		struct TRelease
		{
			HWND Window;
			HDC Dc;

			~TRelease()
			{
				ReleaseDC(Window, Dc);
			}
		} Release{ Window, Dc };

		const auto Selected = Detail::TNativeFontAccess::Select(*this, Dc);
		DrawTextW(Dc, Length ? Text.data() : L" ", Length ? Length : 1, &Bounds, DT_CALCRECT | (CaptionFlags() & ~(DT_CENTER | DT_RIGHT)));
		return TPixelSize{ WordWrap_ || Placement != TAlign::None ? AvailableWidth : static_cast<int>(Bounds.right + Edge.cx),
			static_cast<int>(Bounds.bottom + Edge.cy) };
	}

	void TLabel::NativeHandleCreated()
	{
		TWinControl::NativeHandleCreated();
		if (AutoSize_)
			ProjectAutoSize(*this);
	}

	void TLabel::ApplyCaption(const std::wstring& Value)
	{
		const TComponentRef<TLabel> Self(*this);
		TWinControl::ApplyCaption(Value);
		if (Self && AutoSize_)
			ProjectAutoSize(*this);
	}

	void TLabel::PresentationChanged(const TPresentationChange& Change)
	{
		TWinControl::PresentationChanged(Change);
		if (AutoSize_ && (Change.Flags & (TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Font)) != TPresentationChangeFlags::None)
			ProjectAutoSize(*this);
	}

	TStaticBorderStyle TLabel::GetBorderStyle() const
	{
		GetContext().CheckThread();
		return BorderStyle_;
	}

	void TLabel::SetBorderStyle(TStaticBorderStyle Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		(void)StaticBorderBits(Value);
		if (BorderStyle_ == Value)
			return;
		BorderStyle_ = Value;
		ProjectBorder(*this);
	}

	void TLabel::ProjectBorder(TComponent& Target)
	{
		auto& Label = static_cast<TLabel&>(Target);
		const auto Window = Label.GetHandle();
		if (!Window)
			return;
		const auto Border = Label.GetBorderStyle();
		const TComponentRef<TLabel> Self(Label);
		const auto Current = [&]
		{
			return Self && Label.GetHandle() == Window && Label.GetBorderStyle() == Border;
		};
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		if (!SetWindowLongPtrW(Window, GWL_STYLE, (Style & ~(WS_BORDER | SS_SUNKEN)) | StaticBorderBits(Border)))
			NativeError("Set static text border");
		if (!Current())
			return;
		// STATIC adds the extended edge for SS_SUNKEN only when the window is created.
		const auto Extended = GetWindowLongPtrW(Window, GWL_EXSTYLE);
		const auto Desired = Border == TStaticBorderStyle::Sunken ? Extended | WS_EX_STATICEDGE : Extended & ~WS_EX_STATICEDGE;
		if (Extended != Desired)
		{
			SetWindowLongPtrW(Window, GWL_EXSTYLE, Desired);
			if (!Current())
				return;
			if ((GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_STATICEDGE) != (Desired & WS_EX_STATICEDGE))
				throw std::runtime_error("Static text edge was not applied.");
		}
		if (!SetWindowPos(Window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE))
			NativeError("Apply static text frame");
		if (Current() && Label.AutoSize_)
			ProjectAutoSize(Label);
	}

	const Dcl::TClassIdentity& TLabel::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TLabel", &TWinControl::StaticIdentity(),
			[]
			{
				auto Traits = TWinControl::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				Traits.Layout = { 63, true, true, true, false };
				Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown |
					Dcl::Detail::InputMouseUp | Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave;
				return Traits;
			}());
		return Identity;
	}

	const TClassDescriptor& TLabel::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			using C = TLabel;
			using A = Detail::TModernControlAccess;
			const std::array Ellipses{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Path" },
				TPropertyChoice{ std::int64_t{ 2 }, L"End" }, TPropertyChoice{ std::int64_t{ 3 }, L"Word" } };
			const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Single" },
				TPropertyChoice{ std::int64_t{ 2 }, L"Sunken" } };
			const std::array OwnProperties{ A::Property<C, &C::Alignment_, &C::SetAlignment>("Alignment", L"Horizontal alignment of the caption.",
												Detail::ModernInteger<0, 2>, CaptionAlignments())
												.WithCategory(TPropertyCategory::Appearance),
				A::Property<C, &C::Layout_, &C::SetLayout>(
					"Layout", L"Vertical position of the caption.", Detail::ModernInteger<0, 2>, CaptionLayouts())
					.WithCategory(TPropertyCategory::Appearance),
				A::Property<C, &C::EllipsisPosition_, &C::SetEllipsisPosition>(
					"EllipsisPosition", L"Shorten text that does not fit a fixed-size label.", Detail::ModernInteger<0, 3>, Ellipses)
					.WithCategory(TPropertyCategory::Appearance),
				A::Property<C, &C::ShowAccelChar_, &C::SetShowAccelChar>(
					"ShowAccelChar", L"Interpret an ampersand as a mnemonic prefix.", nullptr, {})
					.WithCategory(TPropertyCategory::Appearance),
				A::Property<C, &C::WordWrap_, &C::SetWordWrap>(
					"WordWrap", L"Wraps the caption at word boundaries within the label width.", nullptr, {})
					.WithCategory(TPropertyCategory::Behavior),
				A::Property<C, &C::AutoSize_, &C::SetAutoSize>(
					"AutoSize", L"Fits the caption. A wrapped label keeps its width and fits its height.", nullptr, {})
					.WithCategory(TPropertyCategory::Layout),
				TPropertyDescriptor(
					"BorderStyle", TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetBorderStyle());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetBorderStyle(static_cast<TStaticBorderStyle>(std::get<std::int64_t>(V)));
					},
					nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"Draws a flat or sunken border around the text.", Choices, TReferenceLoadPhase::References, nullptr,
					[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& Label = Detail::DescriptorReceiver<C>(O);
						return std::make_unique<Detail::TPreparedStoredField<TStaticBorderStyle, &C::ProjectBorder>>(
							Label, Label.BorderStyle_, static_cast<TStaticBorderStyle>(std::get<std::int64_t>(V.front())));
					})
					.WithCategory(TPropertyCategory::Appearance),
				Detail::StoredReferenceProperty<C, TWinControl, &C::GetFocusControl, &C::SetFocusControl,
					[](C& Label) -> auto&
					{
						return Label.FocusControl_;
					},
					&C::FocusControlChanged>("FocusControl", L"Control focused by the caption mnemonic. When empty, focus follows tab order.")
					.WithCategory(TPropertyCategory::Focus) };
			const std::array OwnDefaults{ TPropertyAssignment{ "WordWrap", false },
				TPropertyAssignment{ "Alignment", static_cast<std::int64_t>(TTextAlignment::Left) },
				TPropertyAssignment{ "Layout", static_cast<std::int64_t>(TTextLayout::Top) },
				TPropertyAssignment{ "EllipsisPosition", static_cast<std::int64_t>(TEllipsisPosition::None) },
				TPropertyAssignment{ "ShowAccelChar", true }, TPropertyAssignment{ "AutoSize", false },
				TPropertyAssignment{ "BorderStyle", std::int64_t{ 0 } }, TPropertyAssignment{ "FocusControl", TComponentRef<TComponent>{} } };
			const auto Properties = Detail::WithLayoutProperties<63>(OwnProperties);
			const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);

			auto Colors = Detail::ParentBackgroundMetadata(ColorDefaults_);
			for (const auto& Property : Properties)
				Colors.Properties.push_back(Property);
			Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
			return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
				Detail::ControlInputEvents<TLabel,
					Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
						Detail::InputMouseEnter | Detail::InputMouseLeave>(),
				Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), std::nullopt, nullptr, nullptr, nullptr, {},
				Detail::OrdinaryLayout);
		}();
		return Type;
	}

	const Dcl::TClassIdentity& TButtonControl::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TButtonControl", &TWinControl::StaticIdentity(),
			[]
			{
				auto Traits = TWinControl::StaticIdentity().GetTraits();
				Traits.Layout = { 63, true, true, true, false };
				Traits.TabStop = true;
				Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
					Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
					Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
				return Traits;
			}());
		return Identity;
	}

	const TClassDescriptor& TButtonControl::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const std::array OwnProperties{
				TPropertyDescriptor(
					"Action", TValueKind::ComponentReference,
					[](const TComponent& C) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<TButtonControl>(C).GetAction());
					},
					[](TComponent& C, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<TButtonControl>(C).SetAction(Detail::StoredReferenceValue<TAction>(V));
					},
					&TAction::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& C)
					{
						(void)Detail::DescriptorReceiver<TButtonControl>(C);
					},
					L"Uses the linked action list for execution and images. Stored Caption, Enabled, Hint and OnClick remain local; Check state is supplied only to checked-control capabilities.",
					{}, TReferenceLoadPhase::References, nullptr, Detail::TButtonAccess::PrepareActionWrite)
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Action),
				MakeProperty<TButtonControl, bool, &TButtonControl::GetWordWrap, &TButtonControl::SetWordWrap>("WordWrap", nullptr,
					TPropertyRole::PersistentValue, nullptr, L"Wrap the caption onto several lines and show its line breaks.", {},
					Detail::TButtonAccess::PrepareWordWrapWrite)
					.WithCategory(TPropertyCategory::Behavior)
			};
			const std::array<TPropertyAssignment, 3> OwnDefaults{ { { "TabStop", true }, { "Action", TComponentRef<TComponent>{} },
				{ "WordWrap", false } } };
			const std::array Events{ MakeEvent<TButtonControl, &TButtonControl::GetOnClick>(
				"OnClick", L"The handler called when this button is clicked.")
					.WithCategory(TPropertyCategory::Action) };
			const auto Properties = Detail::WithLayoutProperties<63>(OwnProperties);
			const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);

			return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
				Detail::ControlInputEvents<TButtonControl,
					Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove | Detail::InputMouseEnter | Detail::InputMouseLeave |
						Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown | Detail::InputKeyPress | Detail::InputKeyUp>(Events),
				Dcl::TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), {}, std::nullopt, nullptr, nullptr,
				&Detail::ValidateLinkedControlGraph, {}, Detail::OrdinaryLayout);
		}();
		return Type;
	}

	const TClassIdentity& TButton::StaticIdentity()
	{
		static const TClassIdentity I("TButton", &TButtonControl::StaticIdentity(),
			[]
			{
				auto Traits = TButtonControl::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return I;
	}

	const TClassDescriptor& TButton::StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"PushButton" }, TPropertyChoice{ std::int64_t{ 1 }, L"SplitButton" },
				TPropertyChoice{ std::int64_t{ 2 }, L"CommandLink" } };
			auto Style = TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TButton>(C).GetStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TButton>(C).SetStyle(static_cast<TButtonStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					auto I = std::get<std::int64_t>(V);
					if (I < 0 || I > 2)
						throw std::invalid_argument("Unknown button style.");
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TButton>(C);
				},
				L"Show a push button, split button or command link.", Choices, TReferenceLoadPhase::References, nullptr,
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& B = Detail::DescriptorReceiver<TButton>(C);
					return std::make_unique<Detail::TPreparedStoredField<TButtonStyle, &TButton::ProjectStyle>>(
						B, B.Style_, static_cast<TButtonStyle>(std::get<std::int64_t>(V.front())));
				}).WithCategory(TPropertyCategory::Appearance);
			auto Menu = TPropertyDescriptor(
				"DropDownMenu", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TButton>(C).GetDropDownMenu());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TButton>(C).SetDropDownMenu(Detail::StoredReferenceValue<TContextMenu>(V));
				},
				&TContextMenu::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TButton>(C);
				},
				L"Menu shown below the split button.", {}, TReferenceLoadPhase::References, nullptr, Detail::TPopupAccess::PrepareButtonDropDown, {},
				TReferenceDeletion::Clear)
							.WithCategory(TPropertyCategory::Behavior);
			using A = Detail::TModernControlAccess;
			const auto Hint = A::Property<TButton, &TButton::CommandLinkHint_, &TButton::SetCommandLinkHint>("CommandLinkHint",
				L"Note displayed below the command link caption.",
				[](const TPropertyValue& Value)
				{
					ValidateCaption(std::get<std::wstring>(Value));
				},
				{})
								  .WithCategory(TPropertyCategory::Appearance);
			const auto Shield = A::Property<TButton, &TButton::ElevationRequired_, &TButton::SetElevationRequired>(
				"ElevationRequired", L"Show the elevation shield. The application remains responsible for requesting elevation.", nullptr, {})
									.WithCategory(TPropertyCategory::Appearance);
			return TClassDescriptor(StaticIdentity(), &TButtonControl::StaticClass(),
				{ Detail::TButtonAccess::ModalResultDescriptor(), Style, Menu, Hint, Shield },
				{ MakeEvent<TButton, &TButton::GetOnDropDownClick>("OnDropDownClick", L"Before the button opens its drop-down menu.") },
				TClassConstruction::Concrete,
				{ { "ModalResult", std::string("None") }, { "Style", std::int64_t{ 0 } }, { "DropDownMenu", TComponentRef<TComponent>{} },
					{ "CommandLinkHint", std::wstring{} }, { "ElevationRequired", false } });
		}();
		return Type;
	}

	const TClassIdentity& TButtonControl::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassIdentity& TControl::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassIdentity& TWinControl::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassIdentity& TForm::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassIdentity& TPanel::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassIdentity& TButton::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassIdentity& TLabel::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	void RegisterWindowsClasses(TClassRegistry& Registry)
	{
		Registry.Register(TComponent::StaticClass(), Dcl::MakeComponentFactory<TComponent>());
		Registry.Register(TControl::StaticClass(), nullptr);
		Registry.Register(TWinControl::StaticClass(), nullptr);
		Registry.Register(TScrollingWinControl::StaticClass(), nullptr);
		Registry.Register(TCustomControl::StaticClass(), nullptr);
		Registry.Register(TGraphicControl::StaticClass(), nullptr);
		Registry.Register(TPaintBox::StaticClass(), Dcl::MakeComponentFactory<TPaintBox>());
		Registry.Register(TBevel::StaticClass(), Dcl::MakeComponentFactory<TBevel>());
		Registry.Register(TShape::StaticClass(), Dcl::MakeComponentFactory<TShape>());
		Registry.Register(TImage::StaticClass(), Dcl::MakeComponentFactory<TImage>());
		Registry.Register(TDataModule::StaticClass(), Dcl::MakeComponentFactory<TDataModule>());
		Registry.Register(TForm::StaticClass(), Dcl::MakeComponentFactory<TForm>());
		Registry.Register(TPanel::StaticClass(), Dcl::MakeComponentFactory<TPanel>());
		Registry.Register(TActivityIndicator::StaticClass(), MakeComponentFactory<TActivityIndicator>());
		Registry.Register(TToggleSwitch::StaticClass(), MakeComponentFactory<TToggleSwitch>());
		Registry.Register(TSplitView::StaticClass(), MakeComponentFactory<TSplitView>());
		Registry.Register(TRelativePanel::StaticClass(), MakeComponentFactory<TRelativePanel>());
		Registry.Register(TFrame::StaticClass(), MakeComponentFactory<TFrame>());
		Registry.Register(TCustomButtonList::StaticClass(), nullptr);
		Registry.Register(TButtonItem::StaticClass(), MakeComponentFactory<TButtonItem>());
		Registry.Register(TButtonCategory::StaticClass(), MakeComponentFactory<TButtonCategory>());
		Registry.Register(TButtonGroup::StaticClass(), MakeComponentFactory<TButtonGroup>());
		Registry.Register(TCategoryButtons::StaticClass(), MakeComponentFactory<TCategoryButtons>());
		Registry.Register(TAnimate::StaticClass(), MakeComponentFactory<TAnimate>());
		Registry.Register(TGestureManager::StaticClass(), MakeComponentFactory<TGestureManager>());
		Registry.Register(TGestureBinding::StaticClass(), MakeComponentFactory<TGestureBinding>());
		Registry.Register(TCOMAdminCatalog::StaticClass(), MakeComponentFactory<TCOMAdminCatalog>());
		Registry.Register(TDdeClientConv::StaticClass(), MakeComponentFactory<TDdeClientConv>());
		Registry.Register(TDdeClientItem::StaticClass(), MakeComponentFactory<TDdeClientItem>());
		Registry.Register(TDdeServerConv::StaticClass(), MakeComponentFactory<TDdeServerConv>());
		Registry.Register(TDdeServerItem::StaticClass(), MakeComponentFactory<TDdeServerItem>());
		Registry.Register(TOleContainer::StaticClass(), MakeComponentFactory<TOleContainer>());
		Registry.Register(TMediaPlayer::StaticClass(), MakeComponentFactory<TMediaPlayer>());
		Registry.Register(THeaderControl::StaticClass(), MakeComponentFactory<THeaderControl>());
		Registry.Register(TDrawGrid::StaticClass(), MakeComponentFactory<TDrawGrid>());
		Registry.Register(TCustomPopupEdit::StaticClass(), nullptr);
		Registry.Register(TCheckComboBox::StaticClass(), MakeComponentFactory<TCheckComboBox>());
		Registry.Register(TLookupComboBox::StaticClass(), MakeComponentFactory<TLookupComboBox>());
		Registry.Register(TPopupMemoEdit::StaticClass(), MakeComponentFactory<TPopupMemoEdit>());
		Registry.Register(TDataGrid::StaticClass(), MakeComponentFactory<TDataGrid>());
		Registry.Register(TStringGrid::StaticClass(), MakeComponentFactory<TStringGrid>());
		Registry.Register(TValueListEditor::StaticClass(), MakeComponentFactory<TValueListEditor>());
		Registry.Register(TGridPanel::StaticClass(), MakeComponentFactory<TGridPanel>());
		Registry.Register(TFlowPanel::StaticClass(), MakeComponentFactory<TFlowPanel>());
		Registry.Register(TScrollBox::StaticClass(), Dcl::MakeComponentFactory<TScrollBox>());
		Registry.Register(TCategoryPanelGroup::StaticClass(), MakeComponentFactory<TCategoryPanelGroup>());
		Registry.Register(TCoolBand::StaticClass(), MakeComponentFactory<TCoolBand>());
		Registry.Register(TCoolBar::StaticClass(), MakeComponentFactory<TCoolBar>());
		Registry.Register(TControlBar::StaticClass(), MakeComponentFactory<TControlBar>());
		Registry.Register(TCategoryPanel::StaticClass(), MakeComponentFactory<TCategoryPanel>());
		Registry.Register(TButtonControl::StaticClass(), nullptr);
		Registry.Register(TButton::StaticClass(), Dcl::MakeComponentFactory<TButton>());
		Registry.Register(TCheckBox::StaticClass(), Dcl::MakeComponentFactory<TCheckBox>());
		Registry.Register(TBitBtn::StaticClass(), Dcl::MakeComponentFactory<TBitBtn>());
		Registry.Register(TSpeedButton::StaticClass(), Dcl::MakeComponentFactory<TSpeedButton>());
		Registry.Register(TToggleBox::StaticClass(), Dcl::MakeComponentFactory<TToggleBox>());
		Registry.Register(TRadioButton::StaticClass(), Dcl::MakeComponentFactory<TRadioButton>());
		Registry.Register(TGroupBox::StaticClass(), Dcl::MakeComponentFactory<TGroupBox>());
		Registry.Register(TCustomEditBox::StaticClass(), nullptr);
		Registry.Register(TSearchBox::StaticClass(), MakeComponentFactory<TSearchBox>());
		Registry.Register(TMaskEdit::StaticClass(), Dcl::MakeComponentFactory<TMaskEdit>());
		Registry.Register(TCustomColorList::StaticClass(), nullptr);
		Registry.Register(TLinkLabel::StaticClass(), MakeComponentFactory<TLinkLabel>());
		Registry.Register(TRichEdit::StaticClass(), MakeComponentFactory<TRichEdit>());
		Registry.Register(TColorBox::StaticClass(), MakeComponentFactory<TColorBox>());
		Registry.Register(TColorListBox::StaticClass(), MakeComponentFactory<TColorListBox>());
		Registry.Register(TComboBoxEx::StaticClass(), MakeComponentFactory<TComboBoxEx>());
		Registry.Register(TIPAddress::StaticClass(), Dcl::MakeComponentFactory<TIPAddress>());
		Registry.Register(THotKey::StaticClass(), Dcl::MakeComponentFactory<THotKey>());
		Registry.Register(TLabeledEdit::StaticClass(), Dcl::MakeComponentFactory<TLabeledEdit>());
		Registry.Register(TButtonedEdit::StaticClass(), Dcl::MakeComponentFactory<TButtonedEdit>());
		Registry.Register(TPathEdit::StaticClass(), Dcl::MakeComponentFactory<TPathEdit>());
		Registry.Register(TNumericUpDown::StaticClass(), Dcl::MakeComponentFactory<TNumericUpDown>());
		Registry.Register(TDomainUpDown::StaticClass(), Dcl::MakeComponentFactory<TDomainUpDown>());
		Registry.Register(TCheckGroup::StaticClass(), Dcl::MakeComponentFactory<TCheckGroup>());
		Registry.Register(TRadioGroup::StaticClass(), Dcl::MakeComponentFactory<TRadioGroup>());
		Registry.Register(TTrackBar::StaticClass(), Dcl::MakeComponentFactory<TTrackBar>());
		Registry.Register(TProgressBar::StaticClass(), Dcl::MakeComponentFactory<TProgressBar>());
		Registry.Register(TUpDown::StaticClass(), Dcl::MakeComponentFactory<TUpDown>());
		Registry.Register(TMonthCalendar::StaticClass(), Dcl::MakeComponentFactory<TMonthCalendar>());
		Registry.Register(TDateTimePicker::StaticClass(), Dcl::MakeComponentFactory<TDateTimePicker>());
		Registry.Register(TScrollBar::StaticClass(), Dcl::MakeComponentFactory<TScrollBar>());
		Registry.Register(TPageScroller::StaticClass(), Dcl::MakeComponentFactory<TPageScroller>());
		Registry.Register(TLabel::StaticClass(), Dcl::MakeComponentFactory<TLabel>());
		Registry.Register(TTextEdit::StaticClass(), Dcl::MakeComponentFactory<TTextEdit>());
		Registry.Register(TComboBox::StaticClass(), Dcl::MakeComponentFactory<TComboBox>());
		Registry.Register(TListBox::StaticClass(), Dcl::MakeComponentFactory<TListBox>());
		Registry.Register(TCheckListBox::StaticClass(), Dcl::MakeComponentFactory<TCheckListBox>());
		Registry.Register(TActionList::StaticClass(), Dcl::MakeComponentFactory<TActionList>());
		Registry.Register(TAction::StaticClass(), Dcl::MakeComponentFactory<TAction>());
		Registry.Register(TMainMenu::StaticClass(), Dcl::MakeComponentFactory<TMainMenu>());
		Registry.Register(TContextMenu::StaticClass(), Dcl::MakeComponentFactory<TContextMenu>());
		Registry.Register(TCustomizeDlg::StaticClass(), MakeComponentFactory<TCustomizeDlg>());
		Registry.Register(TActionManager::StaticClass(), MakeComponentFactory<TActionManager>());
		Registry.Register(TActionClients::StaticClass(), nullptr);
		Registry.Register(TActionClientItem::StaticClass(), MakeComponentFactory<TActionClientItem>());
		Registry.Register(TActionBarItem::StaticClass(), MakeComponentFactory<TActionBarItem>());
		Registry.Register(TActionBarColorMap::StaticClass(), nullptr);
		Registry.Register(TStandardColorMap::StaticClass(), MakeComponentFactory<TStandardColorMap>());
		Registry.Register(TXPColorMap::StaticClass(), MakeComponentFactory<TXPColorMap>());
		Registry.Register(TTwilightColorMap::StaticClass(), MakeComponentFactory<TTwilightColorMap>());
		Registry.Register(TFlatLightColorMap::StaticClass(), MakeComponentFactory<TFlatLightColorMap>());
		Registry.Register(TCustomActionBar::StaticClass(), nullptr);
		Registry.Register(TActionToolBar::StaticClass(), MakeComponentFactory<TActionToolBar>());
		Registry.Register(TActionMainMenuBar::StaticClass(), MakeComponentFactory<TActionMainMenuBar>());
		Registry.Register(TPopupActionBar::StaticClass(), MakeComponentFactory<TPopupActionBar>());
		Registry.Register(TMenuItem::StaticClass(), Dcl::MakeComponentFactory<TMenuItem>());
		Registry.Register(TBalloonHint::StaticClass(), Dcl::MakeComponentFactory<TBalloonHint>());
		Registry.Register(TTaskbar::StaticClass(), Dcl::MakeComponentFactory<TTaskbar>());
		Registry.Register(TTrayIcon::StaticClass(), Dcl::MakeComponentFactory<TTrayIcon>());
		Registry.Register(THTMLBrowserHelpViewer::StaticClass(), Dcl::MakeComponentFactory<THTMLBrowserHelpViewer>());
		Registry.Register(TAsyncProcess::StaticClass(), Dcl::MakeComponentFactory<TAsyncProcess>());
		Registry.Register(THTMLHelpDatabase::StaticClass(), Dcl::MakeComponentFactory<THTMLHelpDatabase>());
		Registry.Register(TPopupNotifier::StaticClass(), Dcl::MakeComponentFactory<TPopupNotifier>());
		Registry.Register(TApplicationEvents::StaticClass(), Dcl::MakeComponentFactory<TApplicationEvents>());
		Registry.Register(TApplicationProperties::StaticClass(), Dcl::MakeComponentFactory<TApplicationProperties>());
		Registry.Register(TIdleTimer::StaticClass(), Dcl::MakeComponentFactory<TIdleTimer>());
		Registry.Register(TTimer::StaticClass(), Dcl::MakeComponentFactory<TTimer>());
		Registry.Register(TImageList::StaticClass(), Dcl::MakeComponentFactory<TImageList>());
		Registry.Register(TToolBar::StaticClass(), Dcl::MakeComponentFactory<TToolBar>());
		Registry.Register(TToolBarButton::StaticClass(), Dcl::MakeComponentFactory<TToolBarButton>());
		Registry.Register(TStatusBar::StaticClass(), Dcl::MakeComponentFactory<TStatusBar>());
		Registry.Register(TCustomTabs::StaticClass(), nullptr);
		Registry.Register(TTabControl::StaticClass(), MakeComponentFactory<TTabControl>());
		Registry.Register(TTabSet::StaticClass(), MakeComponentFactory<TTabSet>());
		Registry.Register(TDockTabSet::StaticClass(), MakeComponentFactory<TDockTabSet>());
		Registry.Register(TPageControl::StaticClass(), Dcl::MakeComponentFactory<TPageControl>());
		Registry.Register(TTabSheet::StaticClass(), Dcl::MakeComponentFactory<TTabSheet>());
		Registry.Register(TNotebook::StaticClass(), MakeComponentFactory<TNotebook>());
		Registry.Register(TPage::StaticClass(), MakeComponentFactory<TPage>());
		Registry.Register(TRibbonApplicationMenuBar::StaticClass(), MakeComponentFactory<TRibbonApplicationMenuBar>());
		Registry.Register(TRibbonQuickAccessToolbar::StaticClass(), MakeComponentFactory<TRibbonQuickAccessToolbar>());
		Registry.Register(TRibbonComboBox::StaticClass(), MakeComponentFactory<TRibbonComboBox>());
		Registry.Register(TScreenTipsManager::StaticClass(), MakeComponentFactory<TScreenTipsManager>());
		Registry.Register(TScreenTipsPopup::StaticClass(), MakeComponentFactory<TScreenTipsPopup>());
		Registry.Register(TScreenTipItem::StaticClass(), MakeComponentFactory<TScreenTipItem>());
		Registry.Register(TRibbon::StaticClass(), MakeComponentFactory<TRibbon>());
		Registry.Register(TRibbonPage::StaticClass(), MakeComponentFactory<TRibbonPage>());
		Registry.Register(TRibbonGroup::StaticClass(), MakeComponentFactory<TRibbonGroup>());
		Registry.Register(TCard::StaticClass(), MakeComponentFactory<TCard>());
		Registry.Register(TCardPanel::StaticClass(), MakeComponentFactory<TCardPanel>());
		Registry.Register(TStackPanel::StaticClass(), MakeComponentFactory<TStackPanel>());
		Registry.Register(TCustomCalendarControl::StaticClass(), nullptr);
		Registry.Register(TOutline::StaticClass(), MakeComponentFactory<TOutline>());
		Registry.Register(THeader::StaticClass(), MakeComponentFactory<THeader>());
		Registry.Register(TTabbedNotebook::StaticClass(), MakeComponentFactory<TTabbedNotebook>());
		Registry.Register(TFileListBox::StaticClass(), MakeComponentFactory<TFileListBox>());
		Registry.Register(TDirectoryListBox::StaticClass(), MakeComponentFactory<TDirectoryListBox>());
		Registry.Register(TDriveComboBox::StaticClass(), MakeComponentFactory<TDriveComboBox>());
		Registry.Register(TFilterComboBox::StaticClass(), MakeComponentFactory<TFilterComboBox>());
		Registry.Register(TTrendGraph::StaticClass(), MakeComponentFactory<TTrendGraph>());
		Registry.Register(TSpinButton::StaticClass(), MakeComponentFactory<TSpinButton>());
		Registry.Register(TRibbonSpinEdit::StaticClass(), MakeComponentFactory<TRibbonSpinEdit>());
		Registry.Register(TCalendar::StaticClass(), MakeComponentFactory<TCalendar>());
		Registry.Register(TColorGrid::StaticClass(), MakeComponentFactory<TColorGrid>());
		Registry.Register(TEdgeBrowser::StaticClass(), MakeComponentFactory<TEdgeBrowser>());
		Registry.Register(TWebBrowser::StaticClass(), MakeComponentFactory<TWebBrowser>());
		Registry.Register(TDirectoryOutline::StaticClass(), MakeComponentFactory<TDirectoryOutline>());
		Registry.Register(TCalendarView::StaticClass(), MakeComponentFactory<TCalendarView>());
		Registry.Register(TCustomPicker::StaticClass(), nullptr);
		Registry.Register(TDatePicker::StaticClass(), MakeComponentFactory<TDatePicker>());
		Registry.Register(TCalendarPicker::StaticClass(), MakeComponentFactory<TCalendarPicker>());
		Registry.Register(TTimePicker::StaticClass(), MakeComponentFactory<TTimePicker>());
		Registry.Register(TNumberBox::StaticClass(), MakeComponentFactory<TNumberBox>());
		Registry.Register(TSplitContainer::StaticClass(), MakeComponentFactory<TSplitContainer>());
		Registry.Register(TSplitter::StaticClass(), Dcl::MakeComponentFactory<TSplitter>());
		Registry.Register(TTreeView::StaticClass(), Dcl::MakeComponentFactory<TTreeView>());
		Registry.Register(TTreeNode::StaticClass(), Dcl::MakeComponentFactory<TTreeNode>());
		Registry.Register(TListView::StaticClass(), Dcl::MakeComponentFactory<TListView>());
		Registry.Register(TGestureListView::StaticClass(), MakeComponentFactory<TGestureListView>());
		Registry.Register(TGestureRecorder::StaticClass(), MakeComponentFactory<TGestureRecorder>());
		Registry.Register(TGesturePreview::StaticClass(), MakeComponentFactory<TGesturePreview>());
		Registry.Register(TTouchKeyboard::StaticClass(), MakeComponentFactory<TTouchKeyboard>());
		Registry.Register(TCommonDialog::StaticClass(), nullptr);
		Registry.Register(TOpenDialog::StaticClass(), MakeComponentFactory<TOpenDialog>());
		Registry.Register(TSaveDialog::StaticClass(), MakeComponentFactory<TSaveDialog>());
		Registry.Register(TOpenPictureDialog::StaticClass(), MakeComponentFactory<TOpenPictureDialog>());
		Registry.Register(TSavePictureDialog::StaticClass(), MakeComponentFactory<TSavePictureDialog>());
		Registry.Register(TOpenTextFileDialog::StaticClass(), MakeComponentFactory<TOpenTextFileDialog>());
		Registry.Register(TSaveTextFileDialog::StaticClass(), MakeComponentFactory<TSaveTextFileDialog>());
		Registry.Register(TFontDialog::StaticClass(), MakeComponentFactory<TFontDialog>());
		Registry.Register(TColorDialog::StaticClass(), MakeComponentFactory<TColorDialog>());
		Registry.Register(TPrinterSetupDialog::StaticClass(), MakeComponentFactory<TPrinterSetupDialog>());
		Registry.Register(TPrintDialog::StaticClass(), MakeComponentFactory<TPrintDialog>());
		Registry.Register(TPageSetupDialog::StaticClass(), MakeComponentFactory<TPageSetupDialog>());
		Registry.Register(TFindDialog::StaticClass(), MakeComponentFactory<TFindDialog>());
		Registry.Register(TReplaceDialog::StaticClass(), MakeComponentFactory<TReplaceDialog>());
		Registry.Register(TTaskDialog::StaticClass(), MakeComponentFactory<TTaskDialog>());
		Registry.Register(TFileDialog::StaticClass(), nullptr);
		Registry.Register(TFileOpenDialog::StaticClass(), Dcl::MakeComponentFactory<TFileOpenDialog>());
		Registry.Register(TFileSaveDialog::StaticClass(), Dcl::MakeComponentFactory<TFileSaveDialog>());
		Registry.Register(TPropertyGrid::StaticClass(), Dcl::MakeComponentFactory<TPropertyGrid>());
	}

	std::array<TAccessiblePartId, 5> Detail::TNativeAccessibilityTestAccess::ComponentParts(
		const TTreeNode& Node, const TMenuItem& Menu, const TToolBarButton& Tool, const TTabSheet& Page)
	{
		Node.GetContext().CheckThread();
		Menu.GetContext().CheckThread();
		Tool.GetContext().CheckThread();
		Page.GetContext().CheckThread();
		return { Node.AccessiblePart_, Menu.AccessiblePart_, Tool.AccessiblePart_, Page.AccessibleTab_, Page.AccessibleContent_ };
	}
} // namespace Dcl

namespace Dcl
{
	void TControl::ValidateVisualParent(TWinControl*) const
	{
	}

	void TControl::ValidateVisible(bool) const
	{
	}
}

namespace Dcl
{
#include "grid_choice_editor.inc"
#include "cell_editors.inc"
}

#include "property_grid.inc"
