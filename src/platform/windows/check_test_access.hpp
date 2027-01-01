#pragma once
#include <dcl/windows_buttons.hpp>
#include <utility>
#ifdef DCL_RUNTIME_INSTRUMENTED
namespace Dcl::Detail
{
	struct TCheckTestAccess
	{
		DCL_API static void Arrow(TRadioButton&, bool Previous);
		DCL_API static void Arrow(TRadioGroup&, TAccessiblePartId, bool Previous);
		DCL_API static std::pair<std::uint64_t, std::uint64_t> Generations(const TWinControl&);
		DCL_API static void SetGenerations(TWinControl&, std::uint64_t Content, std::uint64_t Meaning);
		DCL_API static std::vector<TAccessiblePartId> Parts(const TRadioGroup&);
	};
}
#endif
