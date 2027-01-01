#pragma once
#include <dcl/windows_pages.hpp>
#include <dcl/windows_grid_editors.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TModernControlAccess;
		struct TClassicTabAccess;
		struct TClassicHeaderAccess;
	} // namespace Detail

	class TTabbedNotebook : public TNotebook
	{
	public:
		DCL_API explicit TTabbedNotebook(TConstructionKey);
		using TIdentityClass = TTabbedNotebook;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

		bool HasPageTabs() const noexcept override
		{
			return true;
		}

		DCL_API TStringList GetPages() const;
		DCL_API void SetPages(const TStringList&);
		__declspec(property(get = GetPages, put = SetPages)) TStringList Pages;
		DCL_API int GetTabsPerRow() const;
		DCL_API void SetTabsPerRow(int);
		__declspec(property(get = GetTabsPerRow, put = SetTabsPerRow)) int TabsPerRow;
		DCL_API TFontValue GetTabFont() const;
		DCL_API void SetTabFont(const TFontValue&);
		__declspec(property(get = GetTabFont, put = SetTabFont)) TFontValue TabFont;

	protected:
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void SizeNativeIntrinsic() override;

	private:
		friend struct Detail::TModernControlAccess;
		friend struct Detail::TClassicTabAccess;
		int TabsPerRow_ = 3;
		TFontValue TabFont_ = TSystemMessageFont{};
		void Refresh();
	};

	class THeader : public TCustomControl
	{
	public:
		DCL_API explicit THeader(TConstructionKey);
		using TIdentityClass = THeader;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TStringList GetSections() const;
		DCL_API void SetSections(const TStringList&);
		__declspec(property(get = GetSections, put = SetSections)) TStringList Sections;
		DCL_API int GetSectionWidth(int) const;
		DCL_API void SetSectionWidth(int, int);
		__declspec(property(get = GetSectionWidth, put = SetSectionWidth)) int SectionWidth[];
		DCL_API bool GetAllowResize() const;
		DCL_API void SetAllowResize(bool);
		__declspec(property(get = GetAllowResize, put = SetAllowResize)) bool AllowResize;

		TEvent<const THeaderSectionArgs&>& GetOnSizing() noexcept
		{
			return OnSizing_;
		}

		TEvent<const THeaderSectionArgs&>& GetOnSized() noexcept
		{
			return OnSized_;
		}

	protected:
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API void CancelInteraction() override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TModernControlAccess;
		void Refresh();
		friend struct Detail::TClassicHeaderAccess;
		TStringList Sections_;
		bool AllowResize_ = true;
		std::vector<int> Widths_;
		int Resizing_ = -1, StartX_ = 0, StartWidth_ = 0;
		TEvent<const THeaderSectionArgs&> OnSizing_, OnSized_;
	};
} // namespace Dcl
