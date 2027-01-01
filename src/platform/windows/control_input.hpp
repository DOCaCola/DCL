#pragma once
#include <dcl/windows.hpp>
#include "callback_failure.hpp"

namespace Dcl::Detail
{
	// A captured press or drag cancels through WM_CAPTURECHANGED before normal Escape routing.
	void CaptureGesture(HWND Window);

	struct TControlInputFrame;
	enum class TControlInputRetirement
	{
		Pointer,
		Source
	};
	enum class TControlClickRoute
	{
		Gesture,
		Command,
		Selection,
		Composite,
		Notification
	};

	enum class TClickCapture
	{
		ObserveNative,
		NativeGesture,
		AcquireOnPress,
		Independent
	};

	struct TControlFocusEntry
	{
		TComponentRef<TWinControl> Source;
		std::uint64_t Native, Parent;
	};

	struct TControlInputState
	{
		TEvent<> Click, DoubleClick, MouseEnter, MouseLeave, Enter, Exit;
		TEvent<const TMouseEventArgs&> MouseDown, MouseUp;
		TEvent<const TMouseMoveArgs&> MouseMove;
		TEvent<const TMouseWheelArgs&, bool&> MouseWheel;
		TEvent<const TContextPopupArgs&, bool&> ContextPopup;
		TEvent<> Resize;
		TEvent<TDpi, TDpi> DpiChanged;
		bool ForwardingContext = false;
		TEvent<TKeyEventArgs&> KeyDown, KeyUp;
		TEvent<TKeyPressArgs&> KeyPress;
		TControlInputFrame* Frame = nullptr;
		std::uint64_t Epoch = 1, Revision = 1, PressToken = 0, CompletedUpToken = 0;
		bool KeyPreview = false;
		std::uint64_t KeyPreviewRevision = 0;
		HWND PointerWindow = nullptr, CaptureWindow = nullptr, GestureFocus = nullptr;
		std::vector<HWND> InputWindows;
		// Remembered logical focus path and its serial; kept on the physical root only.
		std::vector<TControlFocusEntry> FocusPath;
		std::uint64_t FocusRevision = 0;
		TControlClickRoute ClickRoute = TControlClickRoute::Gesture;
		TClickCapture ClickCapture = TClickCapture::ObserveNative;
		TPixelPoint PressPoint{};
		bool DragRelease = false;
		bool ClientHit = false, Pressed = false, DoubleUp = false;
		bool CaptureOwned = false, Releasing = false, Inside = false, Retiring = false;

		explicit TControlInputState(TComponent& Source)
			: Click(Source)
			, DoubleClick(Source)
			, MouseEnter(Source)
			, MouseLeave(Source)
			, Enter(Source)
			, Exit(Source)
			, MouseDown(Source)
			, MouseUp(Source)
			, MouseMove(Source)
			, MouseWheel(Source)
			, ContextPopup(Source)
			, Resize(Source)
			, DpiChanged(Source)
			, KeyDown(Source)
			, KeyUp(Source)
			, KeyPress(Source)
		{
		}
	};

	struct TControlMouseStamp
	{
		TComponentRef<TWinControl> Source, Root;
		HWND Window = nullptr;
		std::uint64_t Native = 0, Parent = 0, Revision = 0, RootNative = 0, RootRevision = 0;
	};

	struct TControlInputAccess
	{
		static void Route(TControl&, TControlClickRoute);
		static void SetClickCapture(TControl&, TClickCapture);
		static bool SharedPointer(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		static void ClientHit(TControl&);
		static void AddInputWindow(TControl&, HWND);
		static void RemoveInputWindow(TControl&, HWND) noexcept;
		static bool Reset(TControl&, HWND, bool, TControlInputRetirement) noexcept;
		static void Retire(TControl&, bool ResetPointer = true, TControlInputRetirement = TControlInputRetirement::Source) noexcept;
		static void Capture(TNativeSession&, std::vector<TControlMouseStamp>&) noexcept;
		static HWND PopupRoot(const std::vector<TControlMouseStamp>&, HWND);
		static bool Stale(const std::vector<TControlMouseStamp>&, const MSG&);
		static bool StaleMouse(const TComponentRef<TWinControl>&, HWND, std::uint64_t, std::uint64_t, std::uint64_t,
			const TComponentRef<TWinControl>&, std::uint64_t, std::uint64_t);
		static bool Eligible(const TWinControl&);
		static bool Eligible(const TControl&);
		static TWinControl* Transport(TControl&) noexcept;
		static bool NativeDrag(TWinControl&);
		static std::uint64_t Meaning(const TControl&);
		static void Focus(TWinControl&, UINT, WPARAM, std::uint64_t);
		static bool Continue(TWinControl&);
		static bool NativeClick(TWinControl&);
		static bool NativeDoubleClick(TWinControl&);
		static TMouseMoveArgs LeftReleaseAt(TPixelPoint);
		static void NativeButtonCompletion(TWinControl&, const TMouseMoveArgs&);
		static void NativeClickNotification(TWinControl&, const TMouseMoveArgs&);
		static bool CompleteClick(TWinControl&);
		static bool CompleteDouble(TWinControl&);
		static void Resized(TControl&);
		static void Click(TWinControl&);
		static LRESULT HitTest(TWinControl&, HWND, LPARAM, LRESULT);
	};

	struct TControlInputFrame
	{
		friend struct TControlInputAccess;
		TComponentRef<TControl> Source;
		TComponentRef<TWinControl> Transport, Root;
		HWND Window = nullptr, OwnerWindow = nullptr, Focus = nullptr;
		UINT Message = 0;
		bool Wheel = false, KeyMessage = false, Repeat = false, FocusMessage = false, FocusNotification = false, AltContext = false;

		struct TFocusDelivery
		{
			std::shared_ptr<TFormPresentation> Presentation;
			~TFocusDelivery();
		} FocusDelivery;

		std::uint64_t FocusSerial = 0;
		WPARAM WParam = 0;
		TPixelPoint Point{};
		TShiftState Shift = TShiftState::None;
		std::optional<TMouseButton> Button;
		std::uint64_t Native = 0, Parent = 0, Meaning = 0, Epoch = 0, Press = 0, RootEpoch = 0, RootNative = 0;
		TControlInputFrame* Previous = nullptr;
		const void* SourceCookie = nullptr;
		bool (*SourceCurrent)(const void*) = nullptr;
		unsigned ApplicationDepth = 0;
		bool Relevant = false, Retired = false, NativePhase = false, Double = false, FocusTracked = false;
		bool ClickPublished = false, DoublePublished = false, SuppressClick = false, PendingClick = false;
		bool NativeDrag = false, DragRelease = false;
		bool NativeReleased = false, NativeClickCompleted = false, NativeCompleted = false, SuppressUp = false;
		std::optional<TMouseMoveArgs> NativeCompletion;
		std::optional<TApplicationFailureScope> Applications;
		TControlInputFrame(
			TControl&, HWND, UINT&, WPARAM, LPARAM, const void* Cookie = nullptr, bool (*Current)(const void*) = nullptr, bool FocusEvent = false);
		~TControlInputFrame() noexcept;
		TControlInputFrame(const TControlInputFrame&) = delete;
		bool Current(bool CheckMeaning = true) const;
		bool Before(WPARAM&);
		void After();
		static void BeforeApplication(void*) noexcept;
		static void AfterApplication(void*) noexcept;

	private:
		bool BeforeWheel();
		bool Published(unsigned Mask) const;
		bool DoubleSupported() const;
		bool GestureClick() const;
		void ObserveNativeCapture() noexcept;
		void ReleaseCaptureClaim();
		void ArmNativeCompletion();
		void CompleteNativeUp();
		void PublishDouble();
		void ObserveMove();
		void ObserveLeave();
	};
}
