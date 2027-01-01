#pragma once
#include <dcl/windows_text_controls.hpp>
#include <dcl/windows_common_dialogs.hpp>

namespace Gallery
{
	inline unsigned MatchDocument(Dcl::TRichEdit& edit, Dcl::TFindDialog& dialog, bool replace)
	{
		using Dcl::TReplaceDialog;
		const auto& term = dialog.GetFindText();
		if (term.empty())
			return 0;
		const bool all = replace && (dialog.Options & FR_REPLACEALL);
		DWORD flags = static_cast<DWORD>(dialog.Options) & (FR_MATCHCASE | FR_WHOLEWORD | FR_DOWN);
		if (all)
			flags |= FR_DOWN;
		const bool down = flags & FR_DOWN;
		auto selection = edit.GetSelection();
		long start = all ? 0 : static_cast<long>(down ? (replace ? selection.Start : selection.End) : selection.Start);
		unsigned matches = 0;
		const auto length = [&]
		{
			return GetWindowTextLengthW(edit.GetHandle());
		};
		for (;;)
		{
			long position = edit.FindText(term, start, down ? length() - start : start, flags);
			if (position < 0 && !all)
			{
				auto edge = down ? 0 : length();
				position = edit.FindText(term, edge, length(), flags);
			}
			if (position < 0)
				break;
			auto index = static_cast<std::size_t>(position);
			edit.SetSelection({ index, index + term.size() });
			++matches;
			if (replace && !edit.ReadOnly)
			{
				const auto& replacement = static_cast<TReplaceDialog&>(dialog).GetReplaceText();
				SendMessageW(edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(replacement.c_str()));
				start = static_cast<long>(edit.GetSelection().End);
			}
			if (!all || edit.ReadOnly)
				break;
		}
		return matches;
	}
} // namespace Gallery
