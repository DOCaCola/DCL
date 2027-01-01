#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_widgets.hpp>

namespace Dcl::Detail
{
	enum class TWidgetFault
	{
		None,
		ReadText,
		ApplyText,
		AddRow,
		SelectRow,
		ScrollTop,
		ComboDropCount
	};

	struct TWidgetTestAccess
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		using TMediaCommand = DWORD(WINAPI*)(UINT, UINT, DWORD_PTR, DWORD_PTR);
		DCL_API static TMediaCommand ExchangeMediaCommand(TMediaCommand Command);
		DCL_API static UINT_PTR AnimationTimer(TWinControl& Control);
		DCL_API static std::size_t TakeButtonCellCount() noexcept;
		DCL_API static std::uint64_t ListGeneration(const TListBox&);
		DCL_API static void SetListGeneration(TListBox&, std::uint64_t);
#endif
		DCL_API static std::exception_ptr TakeRetrievedFailure() noexcept;
		DCL_API static void Fail(TWidgetFault Fault, int After = 0);
		DCL_API static void AfterRetrieve(void (*Hook)());
	};
}
