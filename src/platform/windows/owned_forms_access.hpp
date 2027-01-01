#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include "callback_failure.hpp"
#include "geometry_planner.hpp"

namespace Dcl::Detail
{
	struct TNativeSession;
	struct TFormEndpoint;
	struct TFormPresentation;
	struct TModalFrame;
	struct TPumpFrame;

	class TDialogHandoffScope
	{
	public:
		TDialogHandoffScope(TForm& Owner, void (*Callback)(void*) noexcept, void* Data) noexcept
			: Previous_(Current())
			, Owner_(Owner)
			, Callback_(Callback)
			, Data_(Data)
		{
			Current() = this;
		}

		~TDialogHandoffScope() noexcept
		{
			Current() = Previous_;
		}

		TDialogHandoffScope(const TDialogHandoffScope&) = delete;
		TDialogHandoffScope& operator=(const TDialogHandoffScope&) = delete;

		bool Entered() const noexcept
		{
			return Entered_;
		}

		static void Enter(TForm& Owner) noexcept
		{
			auto* Scope = Current();
			if (!Scope || Scope->Entered_ || Scope->Owner_.Get() != &Owner)
				return;
			Scope->Entered_ = true;
			Scope->Callback_(Scope->Data_);
		}

	private:
		DCL_API static TDialogHandoffScope*& Current() noexcept;
		TDialogHandoffScope* Previous_;
		TComponentRef<TForm> Owner_;
		void (*Callback_)(void*) noexcept;
		void* Data_;
		bool Entered_ = false;
	};

	struct TFormAccess
	{
		struct TDpiTransition;

		class TPresentationNotification
		{
		public:
			TPresentationNotification(TWinControl&, UINT);
			~TPresentationNotification() noexcept(false);
			void Complete();

		private:
			std::shared_ptr<TFormPresentation> Presentation_;
			bool Active_ = false;
			int Uncaught_ = 0;
		};

		static HWND TaskbarButton(const TForm&);
		static void WithdrawTaskbarButton(TForm&);
		static bool PresentationNotificationMessage(UINT);
		static bool PresentationInputMessage(UINT);
		static bool PresentationInputReady(const TForm&);
		static bool PresentationDeliveryHeld(const TWinControl&);
		static bool PresentationDeliveryHeld(const TWinControl&, UINT);
		static bool InputHostEligible(const TForm&);
		static bool PrepareInputTarget(TWinControl&, HWND Window, UINT Message = WM_NULL, LPARAM L = 0);
		static bool PrepareInput(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		static TWinControl* InputControl(HWND);
		static void RememberFocus(TWinControl&, HWND);
		static bool ReverseTabEntry(const TWinControl&);
		static HWND NextTabStop(TWinControl& Root, HWND Focused, bool Reverse, const TWinControl* SkipSubtree = nullptr);
		static std::shared_ptr<TFormPresentation> BeginFocusDelivery(TWinControl&);
		static void RevealFocus(TWinControl&);
		static void NotePresentationInput(TWinControl&);
		static bool CompletePresentation(TForm&, const std::shared_ptr<TDpiTransition>&);
		static TForm* DpiRoot(TWinControl&);
		static std::shared_ptr<TDpiTransition> BeginDpiTransition(TForm&);
		static bool DpiBefore(TWinControl&, UINT, WPARAM, LPARAM);
		static void DpiAfter(TWinControl&, UINT);
		static bool CompleteDpiMessage(TForm&, UINT, WPARAM, LPARAM, LRESULT&);
		static bool PresentationMessage(TForm&, UINT, WPARAM, LPARAM, LRESULT&);
		static bool PresentationPaint(TWinControl&);
		static bool PresentationLayoutHeld(TWinControl&);
		static void NativePresentationCreated(TForm&);
		static bool PresentationReady(const TForm&);
		static void CancelDpiTransition(TForm&) noexcept;
		static void FailDpiTransition(TWinControl&, std::exception_ptr) noexcept;
		static std::optional<std::uint64_t> AdvancePresentation(TForm&, TPresentationChangeFlags Change);
		static void SettingsChanged(TWinControl&, UINT, WPARAM, LPARAM);
		static void RefreshSettings(TNativeSession&, UINT);
		static bool DeferAppearance(HWND, HWND);
		static void ShowAppearance(TWinControl&);

		static std::uint64_t NativeGeneration(const TForm& Form) noexcept
		{
			return Form.NativeGeneration_;
		}
		struct TTitleBarWrite;
		static void ProjectTitleBar(TForm&);
		static DWORD FrameStyle(const TForm&);
		static DWORD FrameExStyle(const TForm&);
		static bool SetTitleStyle(const TForm&, HWND);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareTitleBar(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		struct TTabOrderWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareTabOrder(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		struct TKeyPreviewWrite;
		struct TIconWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareIcon(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		// Projects the form icon at the window DPI into the big and small window icons.
		static void ApplyIcon(TForm&, UINT Dpi);
		static bool HasRuntimeWindow(const TForm& Form) noexcept;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareKeyPreview(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		enum class TAuthoredProperty
		{
			BorderStyle,
			Placement,
			ActiveControl,
			DefaultButton,
			CancelButton,
			FormStyle,
			BorderIcons,
			WindowState,
			TileMode,
			ShowInTaskbar,
			AlphaBlend,
			AlphaBlendValue,
			TransparentColor,
			TransparentColorValue,
			WindowMenu
		};
		struct TAuthoredWrite;
		static void SetOption(TForm&, TAuthoredProperty, const TPropertyValue&);
		static void ProjectOption(TForm&, TAuthoredProperty);
		static TPropertyValue OptionValue(const TForm&, TAuthoredProperty);
		static void ProjectFrame(TForm&);
		static void RefreshFrame(TForm&);
		static void ProjectLayer(TForm&);
		static void SetMDIClient(TForm&);
		static TForm* MDIFrame(const TForm&);
		static HWND TaskbarOwner(TForm&);
		static void RefreshMDIMenu(TForm&, const TNativeMenu* Retiring = nullptr);
		static void RemoveMDIMenu(TForm&);
		static bool MDICommand(TForm&, HMENU, UINT);
		static void MDIMenuPublished(TForm&);
		static void ValidateMDIMenus(TForm&, TForm&);

		static const TButton* ActiveButton(const TForm&);
		static void ProjectDefaultButtons(TForm&, const TComponentRef<TButton>& Previous);

		class TClientFrameUpdate
		{
		public:
			enum class TPreserve
			{
				ClientSize,
				WindowBounds
			};
			explicit TClientFrameUpdate(TForm&);
			~TClientFrameUpdate() noexcept;
			void Complete(TPreserve Preserve = TPreserve::ClientSize);

		private:
			TDispatchScope Dispatch_;
			TForm* Form_;
			TComponentRef<TForm> Target_;
			HWND Window_;
			std::uint64_t Generation_;
		};

		static void CorrectClientSize(TForm&);
		// GetClientRect plus the scroll bar area: the extent ClientSize describes.
		static BOOL FormClientRect(HWND, RECT*);
		static std::optional<TNativeGeometryReceipt> SetNativeBounds(TForm&, TPixelBounds, UINT Flags);
		enum class TGeometryObservation
		{
			Entry,
			DesignHandled,
			DefaultProcessing,
			Changed
		};
		static void ObserveGeometry(TForm&, HWND, const WINDOWPOS&, TGeometryObservation);

		struct TExternalGeometry
		{
			TNativeGeometryIdentity Identity;
			bool Moved, Sized;
		};

		static std::optional<TExternalGeometry> BeginExternalGeometry(TForm&, const WINDOWPOS&);
		static void CompleteExternalGeometry(TForm&, const TExternalGeometry&);
		static void CaptureNativeGeometry(TForm&, bool Moved, bool Sized);
		static bool DeferRestoreGeometry(TForm&);
		static bool CanConfigureAuthored(const TForm&);
		static void ValidateAuthored(TForm&, TAuthoredProperty, const TPropertyValue&);
		static void PublishAuthored(TForm&, TAuthoredProperty, const TPropertyValue&) noexcept;
		template<TAuthoredProperty Kind>
		static std::unique_ptr<TPreparedPropertyWrite> PrepareAuthored(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API static void Initialize(TForm& Form, const std::shared_ptr<TNativeSession>& Session);
		DCL_API static TForm* Physical(const TWinControl& Control);
		DCL_API static TForm* CommandRoot(TForm& Form);
		DCL_API static bool Eligible(const TForm& Form);
		DCL_API static bool Input(const TWinControl& Control);
		DCL_API static void Focus(const TWinControl& Control, HWND Target);
		static bool DefocusDisabled(TWinControl&);
		DCL_API static bool Leased(const TForm& Form);
		DCL_API static void Configure(TForm& Form);
		DCL_API static void ConfigureAuthored(TForm& Form);
		DCL_API static TPixelBounds Placement(TForm& Form, TPixelBounds Bounds);
		static void ApplyPlacement(TForm&, TPixelBounds Requested, bool CorrectUnchangedClient = false);

		// The frame of a form window and the client size range its layout needs.
		struct TTracking
		{
			DWORD Style;
			DWORD ExStyle;
			bool Menu;
			TDpi Dpi;
			bool Layout = false;
			SIZE Minimum{};
			TLogicalSize Maximum{};
		};

		// The window style of every bordered owned form, including floating dock hosts.
		static constexpr DWORD FramedStyle = WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN;
		static TPixelSize ConstrainMinimum(const TForm&, TPixelSize Size);
		static void WindowTracking(const TForm&, HWND, MINMAXINFO&);
		static TTracking Tracking(const TForm& Form, HWND Window);
		static void Track(MINMAXINFO& Info, const TTracking& Tracking);
		static TPixelBounds Tracked(TPixelBounds Bounds, const TTracking& Tracking);
		static TPixelBounds OnWorkArea(TPixelBounds Bounds, bool FitEntireWindow = false);
		DCL_API static void ReapplyGeometry(TForm&);
		DCL_API static void Creating(TForm& Form, DWORD& Style, DWORD& ExStyle, HWND& Owner);
		DCL_API static void Created(TForm& Form, HWND Window);
		DCL_API static void Retire(TForm& Form);
		DCL_API static HWND ActivationSuccessor(HWND Window);
		DCL_API static void HandOffActivation(HWND Departed, HWND Successor);
		DCL_API static void AbortModal(TForm& Form);
		DCL_API static void Destroyed(TForm& Form);
		DCL_API static std::shared_ptr<TModalFrame> BeginNativeDialog(TForm& Owner);
		DCL_API static void EndNativeDialog(const std::shared_ptr<TModalFrame>& Frame);
		DCL_API static void PrepareInputs(TWinControl& Control, TModalFrame& Frame);
		DCL_API static void Barrier(const std::shared_ptr<TNativeSession>& Session, const std::shared_ptr<TModalFrame>& Frame);
		DCL_API static bool Message(TForm& Form, UINT Message, WPARAM W, LPARAM L, LRESULT& Result);
		enum class TPumpMode
		{
			Wait,
			Drain
		};
		DCL_API static bool Step(const std::shared_ptr<TNativeSession>& Session, TComponentRef<TForm> Loop, int& QuitCode, TPumpFrame& Pump,
			const std::shared_ptr<TModalFrame>& Modal = {}, TPumpMode Mode = TPumpMode::Wait);
		DCL_API static void Report(TForm&, std::exception_ptr) noexcept;
		DCL_API static void ReportDeferred(TForm&, std::exception_ptr, TDeferredFailureSource) noexcept;
		DCL_API static void ConfigureDeferred(TForm&, void (*)(TForm&) noexcept, bool (*)(HWND, UINT) noexcept);
		DCL_API static void UpdateCommands(TForm& Form, TProjectionContext Context);
		DCL_API static void UpdateCommandsNoThrow(TForm& Form) noexcept;
	};
}
