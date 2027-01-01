#pragma once
#include <dcl/api.hpp>
#include "bar_counter_capacity.hpp"
#include <dcl/windows_bars.hpp>

namespace Dcl::Detail
{
	enum class TBarFault
	{
		None,
		ImageCreate,
		ImageAdd,
		ToolBarPublish,
		StatusPublish
	};

	struct TBarCounts
	{
		std::uint64_t ImagesCreated, ImagesDestroyed, ImageDetaches, StatusIconsCreated, StatusIconsDestroyed;
	};

	struct TStatusViewObservation
	{
		HWND Window;
		std::uint64_t Generation;
		bool Failed, Dirty, Working;
		std::exception_ptr ReportedError;
		const void* Applied = nullptr;
	};

	struct TToolbarInstalledObservation
	{
		HWND Window;
		std::uint64_t NativeGeneration;
		const void* Entries;
		const void* InstalledMembers;
		const void* CanonicalMembers;
		const void* Completing;
	};

	struct TToolbarNativeStateObservation
	{
		bool Known = false, Working = false, Suppressed = false, NativeWindowMatches = false;
		bool HasPreparedView = false, PreparedCommandsKnown = false;
		std::uint64_t PreparedCommandRevision = 0, CurrentCommandRevision = 0;
		const void* PreparedView = nullptr;
		const void* PreparedEntries = nullptr;
		const void* PublishedEntries = nullptr;
	};

	struct TToolbarFontObservation
	{
		HWND Window;
		HFONT Requested, Native;
		LOGFONTW Font;
		int FontBytes;
		SIZE Maximum;
		LRESULT MaximumResult, ButtonSize;
	};

	using TToolbarFontObserver = void (*)(const TToolbarFontObservation&) noexcept;

	struct TBarTestAccess
	{
		DCL_API static TBarCounterCapacity Counters(const TWinControl&);
		DCL_API static TToolbarInstalledObservation InstalledView(const TToolBar&);
		DCL_API static void AdvanceCountersForTesting(
			TWinControl&, std::uint64_t Generation, std::uint64_t Meaning, std::optional<std::uint64_t> CommandMeaning = {});
		DCL_API static TToolbarNativeStateObservation NativeState(HWND) noexcept;
		DCL_API static std::exception_ptr TakeRetrievedFailure() noexcept;
#ifdef DCL_RUNTIME_INSTRUMENTED
		DCL_API static TDpi InstallStaleStatus(TStatusBar&, TDpi);
		DCL_API static bool DispatchMnemonic(TForm&, wchar_t);
		DCL_API static void Fail(TBarFault Fault);
		DCL_API static void FailAfter(TBarFault Fault, unsigned SuccessfulCalls);
#endif
		DCL_API static TBarCounts Counts();
		DCL_API static TStatusViewObservation View(const TStatusBar&);
		DCL_API static void BeforeImageDestroy(void (*Callback)(HIMAGELIST));
		DCL_API static void Retrieved(void (*Callback)(HWND, UINT));
#ifdef DCL_RUNTIME_INSTRUMENTED
		DCL_API static TToolbarFontObserver ObserveFonts(TToolbarFontObserver);
#endif
	};
}
