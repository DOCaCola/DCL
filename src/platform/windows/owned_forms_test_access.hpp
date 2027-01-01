#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include "geometry_planner.hpp"
#include <source_location>
#include <array>

namespace Dcl::Detail
{
	struct TPumpFrame;

	struct TPumpObservation
	{
		std::size_t Forms, Widgets, Bars, FormCapacity, WidgetCapacity, BarCapacity;
		const void* Ready;
		const void* Published;
		const void* WidgetData;
		const void* BarData;
		const void* EndpointData;
		std::size_t WidgetCount, BarCount, EndpointCount;
		bool operator==(const TPumpObservation&) const = default;
	};

	struct TFormCounts
	{
		std::size_t Endpoints, ModalFrames, EnableLeases;
	};

	struct TPresentationRootObservation
	{
		TComponentId Identity;
		HWND Window;
		std::uint64_t Generation, NativeGeneration;
		bool Runtime, Pending;
		std::size_t HeldNodes;
	};

	struct TPresentationSessionObservation
	{
		unsigned LayoutHolds;
		std::vector<TPresentationRootObservation> Roots;
	};

	struct TFormTestAccess
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		DCL_API static TPixelBounds ProjectAnchors(TControl&, TPixelSize, TDpi);
		DCL_API static void SubstituteErrorDialog(int (*)(const TASKDIALOGCONFIG&));
#endif
		DCL_API static void GeometryReceipts(void (*Observer)(const TNativeGeometryReceipt&) noexcept);
		enum class TExternalGeometryEvent
		{
			Classified,
			Refused,
			Completed,
			Adopted
		};
		DCL_API static void ExternalGeometry(void (*Observer)(TExternalGeometryEvent) noexcept);
		DCL_API static void QueueProjectionAtCurrentDpi(TForm&);
		DCL_API static void SetPreviousDpi(TForm&, TDpi);
		DCL_API static void SetPendingDpi(TForm&, TDpi);
		DCL_API static UINT DpiCompletionMessageId();
		DCL_API static std::uint64_t PresentationGeneration(const TForm&);
		DCL_API static std::uint64_t NativeInputGeneration(const TWinControl&);
#ifdef DCL_RUNTIME_INSTRUMENTED
		DCL_API static std::array<std::uint64_t, 2> WidgetInputCounters(const TWinControl&);
		DCL_API static void AdvanceWidgetInputCounters(TWinControl&, std::uint64_t Content, std::uint64_t Meaning);
#endif
		DCL_API static std::array<const void*, 3> NativeFontOwnership(const TWinControl&);
		DCL_API static std::uint64_t NativeWindowGeneration(const TWinControl&);
		DCL_API static void SendManagedFontAtGeneration(TWinControl&, std::uint64_t, HFONT);
		DCL_API static TPresentationSessionObservation PresentationSession(const TForm&);
		DCL_API static void InvalidateCommandContext(TForm&);
		DCL_API static std::uint64_t WakePosts(const TForm&) noexcept;
		DCL_API static std::uint64_t CurrentTurn(const TForm&) noexcept;
		DCL_API static void ProjectButton(TButton&) noexcept;
		DCL_API static void RaiseDeferred(TForm&, std::exception_ptr, TDeferredFailureSource) noexcept;
		DCL_API static void DeliverDeferred(TForm&) noexcept;
		DCL_API static void WithPump(TForm&, void (*)(TForm&, TPumpFrame&, void*), void*);
		DCL_API static bool PumpStep(TForm&, TPumpFrame&, int&);
		DCL_API static TPumpObservation ObservePump(TForm&, TPumpFrame&);
		DCL_API static void PrepareRegistration(TForm&, TWinControl&);

		DCL_API static void SubstituteFormShow(void (*Show)(HWND, int)) noexcept;
		DCL_API static void BeforeModalLoop(void (*)(TForm&));
		DCL_API static TFormCounts Counts(TForm& Form);
		DCL_API static std::optional<TModalResult> ModalResult(const TForm&);
		DCL_API static bool DeliverQueuedMessage(TForm& Form, int& QuitCode);
		DCL_API static void Reports(void (*Observer)(std::exception_ptr, std::source_location) noexcept);
	};
}
