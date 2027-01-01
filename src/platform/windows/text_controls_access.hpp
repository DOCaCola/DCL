#pragma once
#include <dcl/windows_text_controls.hpp>

namespace Dcl::Detail
{
	std::wstring JoinRichLines(const TStringList& Lines);
	TStringList SplitRichLines(std::wstring_view Text);
} // namespace Dcl::Detail
