#pragma once
#include <dcl/windows_application_events.hpp>

#include <dcl/windows_html_help.hpp>

namespace Dcl
{
	class TApplicationProperties final : public TApplicationEvents
	{
	public:
		DCL_API explicit TApplicationProperties(TConstructionKey Key);
		using TIdentityClass = TApplicationProperties;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<THTMLHelpDatabase> GetHelpDatabase() const;
		DCL_API void SetHelpDatabase(TComponentRef<THTMLHelpDatabase> Value);
		__declspec(property(get = GetHelpDatabase, put = SetHelpDatabase)) TComponentRef<THTMLHelpDatabase> HelpDatabase;
		DCL_API std::wstring_view GetTitle() const;
		DCL_API void SetTitle(std::wstring_view Value);
		__declspec(property(get = GetTitle, put = SetTitle)) std::wstring_view Title;
		DCL_API bool GetStopOnException() const;
		DCL_API void SetStopOnException(bool Value);
		__declspec(property(get = GetStopOnException, put = SetStopOnException)) bool StopOnException;
		DCL_API bool GetHintShortCuts() const;
		DCL_API void SetHintShortCuts(bool Value);
		__declspec(property(get = GetHintShortCuts, put = SetHintShortCuts)) bool HintShortCuts;
		DCL_API int GetHintPause() const;
		DCL_API void SetHintPause(int Value);
		__declspec(property(get = GetHintPause, put = SetHintPause)) int HintPause;
		DCL_API int GetHintHidePause() const;
		DCL_API void SetHintHidePause(int Value);
		__declspec(property(get = GetHintHidePause, put = SetHintHidePause)) int HintHidePause;
		DCL_API int GetHintShortPause() const;
		DCL_API void SetHintShortPause(int Value);
		__declspec(property(get = GetHintShortPause, put = SetHintShortPause)) int HintShortPause;
		DCL_API bool GetShowMainForm() const;
		DCL_API void SetShowMainForm(bool Value);
		__declspec(property(get = GetShowMainForm, put = SetShowMainForm)) bool ShowMainForm;

	protected:
		DCL_API ~TApplicationProperties() noexcept override;

	private:
		std::wstring Title_;
		bool HintShortCuts_ = true;
		int HintPause_ = 500, HintHidePause_ = 2500, HintShortPause_ = 0;
		bool ShowMainForm_ = true;
		bool StopOnException_ = false;
	};
}
