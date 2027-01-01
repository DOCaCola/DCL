#pragma once
#include <dcl/windows_images.hpp>
#include <dcl/windows_widgets.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TTabAccess;
	}
	enum class TTabPosition
	{
		Top,
		Bottom,
		Left,
		Right
	};
	enum class TTabControlStyle
	{
		Tabs,
		Buttons,
		FlatButtons
	};
	enum class TTabSetStyle
	{
		Standard,
		OwnerDraw,
		SoftTabs,
		ModernTabs,
		ModernPopout,
		IDETabs
	};

	struct TTabChangingArgs
	{
		int Previous;
		int Proposed;
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TTabChangingArgs>
	{
		static constexpr std::string_view Name = "Dcl::TTabChangingArgs", Header = "dcl/windows_tabs.hpp";
	};

	class TCustomTabs : public TWinControl
	{
	public:
		using TIdentityClass = TCustomTabs;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override = 0;
		DCL_API const TStringList& GetTabs() const;
		DCL_API void SetTabs(const TStringList&);
		DCL_API int GetTabIndex() const;
		DCL_API void SetTabIndex(int);
		DCL_API TTabPosition GetTabPosition() const;
		DCL_API void SetTabPosition(TTabPosition);
		__declspec(property(get = GetTabs, put = SetTabs)) TStringList Tabs;
		__declspec(property(get = GetTabIndex, put = SetTabIndex)) int TabIndex;
		__declspec(property(get = GetTabPosition, put = SetTabPosition)) TTabPosition TabPosition;

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		using TControl::GetOnClick;
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API const wchar_t* NativeCreationText() const override;

	private:
		friend struct Detail::TTabAccess;
		friend class TTabControl;
		friend class TTabSet;
		DCL_API TCustomTabs(TConstructionKey, TTabPosition);
		TStringList Tabs_;
		int Index_ = -1;
		TTabPosition Position_;
		TEvent<TTabChangingArgs&> Changing_;
		virtual void TabChanged() = 0;

		virtual void PreparePosition(TTabPosition)
		{
		}

		virtual size_t InstallTabImages()
		{
			return 0;
		}

		virtual bool ValidateSelectedIndex() const noexcept
		{
			return false;
		}
	};

	class TTabControl : public TCustomTabs
	{
	public:
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		DCL_API explicit TTabControl(TConstructionKey);
		DCL_API int GetMinTabWidth() const;
		DCL_API void SetMinTabWidth(int Value);
		DCL_API bool GetShowPaneBorder() const;
		DCL_API void SetShowPaneBorder(bool Value);
		__declspec(property(get = GetMinTabWidth, put = SetMinTabWidth)) int MinTabWidth;
		__declspec(property(get = GetShowPaneBorder, put = SetShowPaneBorder)) bool ShowPaneBorder;
		DCL_API bool GetMultiline() const;
		DCL_API void SetMultiline(bool);
		DCL_API TTabControlStyle GetStyle() const;
		DCL_API void SetStyle(TTabControlStyle);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList>);
		DCL_API TEvent<>& GetOnChange();
		DCL_API TEvent<TTabChangingArgs&>& GetOnChanging();
		__declspec(property(get = GetMultiline, put = SetMultiline)) bool Multiline;
		__declspec(property(get = GetStyle, put = SetStyle)) TTabControlStyle Style;
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		using TIdentityClass = TTabControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API void TabChanged() override;
		DCL_API void PreparePosition(TTabPosition) override;
		DCL_API size_t InstallTabImages() override;
		DCL_API void NativeHandleCreated() override;

		bool NeedsNativeLayoutMetrics() const override
		{
			return true;
		}

		DCL_API void AdjustLayoutClient(RECT&) const override;
		DCL_API ~TTabControl() noexcept override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;

	private:
		friend struct Detail::TTabAccess;
		friend class TCustomTabs;
		int MinTabWidth_ = -1;
		bool ShowPaneBorder_ = true;
		bool Multiline_ = false;
		TTabControlStyle Style_ = TTabControlStyle::Tabs;
		TComponentRef<TImageList> Images_;
		std::optional<TNativeImageView> View_;
		TEvent<> Change_;
	};

	class TTabSet : public TCustomTabs
	{
	public:
		using TCustomTabs::GetOnClick;
		DCL_API explicit TTabSet(TConstructionKey);
		DCL_API bool GetSoftTop() const;
		DCL_API void SetSoftTop(bool);
		DCL_API TTabSetStyle GetStyle() const;
		DCL_API void SetStyle(TTabSetStyle);
		DCL_API TEvent<TTabChangingArgs&>& GetOnChange();
		__declspec(property(get = GetSoftTop, put = SetSoftTop)) bool SoftTop;
		__declspec(property(get = GetStyle, put = SetStyle)) TTabSetStyle Style;
		using TIdentityClass = TTabSet;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API void TabChanged() override;

		bool ValidateSelectedIndex() const noexcept override
		{
			return true;
		}

		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API virtual void DrawTab(HDC Dc, RECT Bounds, int Index, bool Selected, bool Focused);

	private:
		friend struct Detail::TTabAccess;
		bool SoftTop_ = false;
		TTabSetStyle Style_ = TTabSetStyle::Standard;
	};

	class TDockTabSet : public TTabSet
	{
	public:
		DCL_API explicit TDockTabSet(TConstructionKey);
		using TIdentityClass = TDockTabSet;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API Detail::TDockSitePolicy DockSitePolicy() const override;

		TCustomTabs* DockTabs() override
		{
			return this;
		}

		const TCustomTabs* DockTabs() const override
		{
			return this;
		}
	};
} // namespace Dcl
