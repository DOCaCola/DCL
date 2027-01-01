#pragma once
#include <dcl/windows.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct THtmlHelpRequest;
	}

	class THTMLBrowserHelpViewer final : public TComponent
	{
	public:
		DCL_API explicit THTMLBrowserHelpViewer(TConstructionKey Key);
		using TIdentityClass = THTMLBrowserHelpViewer;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API ~THTMLBrowserHelpViewer() noexcept override;

	private:
		friend class THTMLHelpDatabase;
		void Open(HWND OwnerWindow, const std::wstring& Destination) const;
	};

	class THTMLHelpDatabase final : public TComponent
	{
	public:
		DCL_API explicit THTMLHelpDatabase(TConstructionKey Key);
		using TIdentityClass = THTMLHelpDatabase;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring_view GetBaseURL() const;
		DCL_API void SetBaseURL(std::wstring_view Value);
		DCL_API std::wstring_view GetKeywordPrefix() const;
		DCL_API void SetKeywordPrefix(std::wstring_view Value);
		DCL_API TComponentRef<THTMLBrowserHelpViewer> GetViewer() const;
		DCL_API void SetViewer(TComponentRef<THTMLBrowserHelpViewer> Value);
		__declspec(property(get = GetBaseURL, put = SetBaseURL)) std::wstring_view BaseURL;
		__declspec(property(get = GetKeywordPrefix, put = SetKeywordPrefix)) std::wstring_view KeywordPrefix;
		__declspec(property(get = GetViewer, put = SetViewer)) TComponentRef<THTMLBrowserHelpViewer> Viewer;

	protected:
		DCL_API ~THTMLHelpDatabase() noexcept override;

	private:
		friend struct Detail::THtmlHelpRequest;
		bool OpenTopic(HWND OwnerWindow, std::wstring_view Keyword) const;
		template<auto Field>
		static std::unique_ptr<TPreparedPropertyWrite> PrepareText(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		std::wstring BaseURL_, KeywordPrefix_;
		TComponentRef<THTMLBrowserHelpViewer> Viewer_;
	};
} // namespace Dcl
