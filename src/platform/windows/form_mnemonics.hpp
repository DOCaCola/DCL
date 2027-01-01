#pragma once
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TFormMnemonicAccess
	{
		using TSequence = std::vector<TComponentRef<TWinControl>>;
		DCL_API static TSequence Sequence(const TWinControl&);
		static wchar_t NormalizeCaptionKey(wchar_t);
		DCL_API static wchar_t CaptionKey(const TWinControl&);
		DCL_API static wchar_t AccessKey(const TWinControl&);
		DCL_API static TComponentRef<TWinControl> Target(const TWinControl&);
		DCL_API static bool Dispatch(TForm&, wchar_t);

	private:
		friend struct TBarTestAccess;
		template<bool HiddenOwner>
		static bool DispatchCandidates(TForm&, wchar_t);
	};
}
