#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_custom.hpp>
#include <dcl/windows_tabs.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TPageState;
		struct TPreparedPages;
		struct TPageAccessibilityAccess;
	}

	namespace Detail
	{
		DCL_API void PreviewPages(std::span<const TComponentRef<TTabSheet>>);
	}

	class TTabSheet : public TCustomControl
	{
	public:
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;

		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		DCL_API explicit TTabSheet(TConstructionKey Key);
		DCL_API TEvent<>& GetOnShow() noexcept;
		DCL_API TEvent<>& GetOnHide() noexcept;
		DCL_API bool GetTabVisible() const;
		DCL_API void SetTabVisible(bool Value);
		__declspec(property(get = GetTabVisible, put = SetTabVisible)) bool TabVisible;
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;
		DCL_API TComponentRef<TPageControl> GetPageControl() const;
		using TIdentityClass = TTabSheet;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		virtual bool AvailableForNavigation() const
		{
			return true;
		}

		DCL_API ~TTabSheet() noexcept override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TThemeElement> GetThemeElement() const override;
		DCL_API void ValidateAlign(TAlign Value) const override;
		DCL_API void ValidateVisualParent(TWinControl* Value) const override;
		DCL_API void ValidateVisible(bool Value) const override;
		DCL_API void ApplyCaption(const std::wstring& Value) override;

	private:
		friend struct Detail::TCollectionAccess;
		friend class TPageControl;
		friend struct Detail::TPageAccessibilityAccess;
		friend struct Detail::TNativeAccessibilityTestAccess;
		TAccessiblePartId AccessibleTab_ = 0, AccessibleContent_ = 0;

	protected:
		virtual const TClassIdentity& PageFamily() const
		{
			return TTabSheet::StaticIdentity();
		}
	};

	class TPageControl : public TWinControl
	{
	public:
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;

		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		DCL_API explicit TPageControl(TConstructionKey Key);
		DCL_API TTabPosition GetTabPosition() const;
		DCL_API void SetTabPosition(TTabPosition Value);
		__declspec(property(get = GetTabPosition, put = SetTabPosition)) TTabPosition TabPosition;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;

		virtual bool HasPageTabs() const noexcept
		{
			return true;
		}

		DCL_API virtual TTabSheet& AddPage(std::wstring_view Caption);
		DCL_API void ErasePage(TTabSheet& Page);
		DCL_API std::size_t GetPageCount() const;
		DCL_API TTabSheet& GetPage(std::size_t Index) const;
		DCL_API TComponentRef<TTabSheet> GetActivePage() const;
		DCL_API void SetActivePage(TComponentRef<TTabSheet> Page);
		DCL_API void SelectNextPage(bool Forward);
		// Empty configuration means automatic first page at initial loading.
		// User navigation changes current selection only.
		DCL_API TComponentRef<TTabSheet> GetConfiguredActivePage() const;
		DCL_API void SetConfiguredActivePage(TComponentRef<TTabSheet> Page);
		DCL_API TEvent<bool&>& GetOnPageChanging() noexcept;
		DCL_API TEvent<>& GetOnPageChange() noexcept;
		using TIdentityClass = TPageControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		virtual void ActivePageChanged(TComponentRef<TTabSheet>, TComponentRef<TTabSheet>)
		{
		}

		DCL_API DWORD AdditionalWindowStyle() const noexcept override;

		virtual bool SupportsTabPosition() const noexcept
		{
			return true;
		}

		bool NeedsNativeLayoutMetrics() const override
		{
			return true;
		}

		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareImages(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API ~TPageControl() noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		// User changes only. Candidate is empty during a native pre-change notification
		// that does not identify its destination. SetActivePage remains unconditional.
		DCL_API virtual bool CanChangePage(TComponentRef<TTabSheet> Candidate);
		DCL_API TPixelSize GetContentMinimumPixelSize() const override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;
		DCL_API void OwnedComponentAdded(TComponent&) noexcept override;
		DCL_API void PrepareOwnedComponentRemoval(TComponent&) override;
		DCL_API void OwnedComponentRemoved(TComponent& Component) noexcept override;
		DCL_API void PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) override;
		DCL_API void OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>>) noexcept override;
		DCL_API void ValidatePreparedOwnedComponentAdoption(const TComponent&) const override;
		DCL_API void ValidatePreparedOwnedComponentRemoval(const TComponent&) const override;
		DCL_API void ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) const override;
		DCL_API const wchar_t* NativeCreationText() const override;
		DCL_API void ApplyCaption(const std::wstring&) override;

	private:
		friend struct Detail::TCollectionAccess;
		friend class TTabSheet;
		friend struct Detail::TLayoutAccess;
		friend struct Detail::TPageAccessibilityAccess;
		friend struct Detail::TLayoutTestAccess;
		friend void Detail::PreviewPages(std::span<const TComponentRef<TTabSheet>>);
		static TComponentRef<TTabSheet> InitialPage(std::span<const TComponentRef<TTabSheet>> Pages);
		std::shared_ptr<Detail::TPageState> Pages_;
		DCL_API void SizeNativeIntrinsic() override;
		DCL_API void ProjectNativeIntrinsic() override;
		DCL_API bool NativeIntrinsicLayoutActive() const override;
		DCL_API bool HasNativePresentationWork() const noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedControlPresentation> PrepareNativePresentation(TDpi) override;
		std::shared_ptr<Detail::TPreparedPages> PreparedMembership_;
		TEvent<bool&> OnPageChanging_;
		TEvent<> OnPageChange_;

	protected:
		DCL_API std::optional<SIZE> DesignPageChrome(const TControl&) const override;

		virtual const TClassIdentity& PageFamily() const
		{
			return TTabSheet::StaticIdentity();
		}
	};

	class TPage : public TTabSheet
	{
	public:
		DCL_API explicit TPage(TConstructionKey Key);
		using TIdentityClass = TPage;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		// Notebook pages have no tab pane, so they draw no tab body.
		DCL_API std::optional<TThemeElement> GetThemeElement() const override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	protected:
		const TClassIdentity& PageFamily() const override
		{
			return TPage::StaticIdentity();
		}
	};

	class TNotebook : public TPageControl
	{
	public:
		DCL_API explicit TNotebook(TConstructionKey);

		bool HasPageTabs() const noexcept override
		{
			return false;
		}

		DCL_API TPage& AddPage(std::wstring_view Caption) override;
		DCL_API TPage& GetPage(std::size_t Index) const;
		DCL_API TComponentRef<TPage> GetActivePage() const;
		DCL_API void SetActivePage(TComponentRef<TPage> Page);
		DCL_API int GetPageIndex() const;
		DCL_API void SetPageIndex(int Index);
		__declspec(property(get = GetPageIndex, put = SetPageIndex)) int PageIndex;
		__declspec(property(get = GetActivePage, put = SetActivePage)) TComponentRef<TPage> ActivePage;
		using TIdentityClass = TNotebook;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		bool SupportsTabPosition() const noexcept override
		{
			return false;
		}

		TResizeRedraw GetResizeRedraw() const noexcept override
		{
			return { false, false };
		}

		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API bool EraseNativeContentBackground(HDC Dc) override;

	protected:
		const TClassIdentity& PageFamily() const override
		{
			return TPage::StaticIdentity();
		}
	};

	class TCard : public TPage
	{
	public:
		using TPage::TPage;
		DCL_API bool GetCardVisible() const;
		DCL_API void SetCardVisible(bool Value);
		__declspec(property(get = GetCardVisible, put = SetCardVisible)) bool CardVisible;

		using TIdentityClass = TCard;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		bool AvailableForNavigation() const override
		{
			return CardVisible_ || GetMode() == TCreationMode::Design;
		}

		const TClassIdentity& PageFamily() const override
		{
			return TCard::StaticIdentity();
		}

	private:
		bool CardVisible_ = true;
		static void VisibilityChanged(TComponent& Owner);
	};

	struct TCardChangeArgs
	{
		TComponentRef<TCard> Previous;
		TComponentRef<TCard> Next;
	};

	template<>
	struct TEventCppType<TCardChangeArgs>
	{
		static constexpr std::string_view Name = "Dcl::TCardChangeArgs", Header = "dcl/windows_pages.hpp";
	};

	class TCardPanel : public TNotebook
	{
	public:
		DCL_API explicit TCardPanel(TConstructionKey);
		using TIdentityClass = TCardPanel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TCard& AddPage(std::wstring_view Caption) override;

		TCard& AddCard(std::wstring_view Caption = {})
		{
			return AddPage(Caption);
		}

		std::size_t GetCardCount() const
		{
			return GetPageCount();
		}

		TCard& GetCard(std::size_t Index) const
		{
			return static_cast<TCard&>(GetPage(Index));
		}

		DCL_API TComponentRef<TCard> GetActiveCard() const;
		DCL_API void SetActiveCard(TComponentRef<TCard>);
		__declspec(property(get = GetActiveCard, put = SetActiveCard)) TComponentRef<TCard> ActiveCard;
		DCL_API bool GetLoop() const;
		DCL_API void SetLoop(bool);
		__declspec(property(get = GetLoop, put = SetLoop)) bool Loop;
		DCL_API void NextCard();
		DCL_API void PreviousCard();

		TEvent<const TCardChangeArgs&>& GetOnCardChange() noexcept
		{
			return OnCardChange_;
		}

	private:
		bool Loop_ = true;
		TEvent<const TCardChangeArgs&> OnCardChange_;
		void Navigate(int Direction);

	protected:
		DCL_API void ActivePageChanged(TComponentRef<TTabSheet> Previous, TComponentRef<TTabSheet> Next) override;

		const TClassIdentity& PageFamily() const override
		{
			return TCard::StaticIdentity();
		}
	};
} // namespace Dcl
