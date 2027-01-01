#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_images.hpp>
#include <functional>
#include <dcl/windows_menus.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TPreparedBarChange;
	}

	namespace Detail
	{
		struct TBarAccess;
	}
	enum class TToolBarButtonStyle
	{
		Push,
		Separator,
		Check,
		CheckGroup,
		DropDown
	};

	class TToolBarButton : public TComponent
	{
	public:
		DCL_API TAccessibleText GetAccessibleName() const;
		DCL_API void SetAccessibleName(const TAccessibleText& Value);
		DCL_API TAccessibleText GetAccessibleDescription() const;
		DCL_API void SetAccessibleDescription(const TAccessibleText& Value);
		DCL_API TAccessibleRole GetAccessibleRole() const;
		DCL_API void SetAccessibleRole(TAccessibleRole Value);
		__declspec(property(get = GetAccessibleName, put = SetAccessibleName)) TAccessibleText AccessibleName;
		__declspec(property(get = GetAccessibleDescription, put = SetAccessibleDescription)) TAccessibleText AccessibleDescription;
		__declspec(property(get = GetAccessibleRole, put = SetAccessibleRole)) TAccessibleRole AccessibleRole;

		DCL_API TToolBarButton(TConstructionKey Key, TToolBarButtonStyle Kind = TToolBarButtonStyle::Push);
		DCL_API void SetStyle(TToolBarButtonStyle);
		DCL_API std::wstring_view GetLocalCaption() const;
		DCL_API std::wstring_view GetLocalHint() const;
		DCL_API bool GetLocalEnabled() const;
		DCL_API bool GetLocalChecked() const;
		DCL_API int GetLocalImageIndex() const;
		DCL_API void SetLocalPresentation(TToolBarButtonStyle, std::wstring_view, std::wstring_view, int, bool, bool);
		DCL_API void SetLocalCaption(std::wstring_view);
		DCL_API void SetLocalHint(std::wstring_view);
		DCL_API void SetLocalImageIndex(int);
		DCL_API void SetLocalEnabled(bool);
		DCL_API void SetLocalChecked(bool);
		DCL_API std::wstring_view GetCaption() const;
		DCL_API std::wstring_view GetHint() const;
		DCL_API bool GetEnabled() const;
		DCL_API bool GetChecked() const;
		DCL_API int GetImageIndex() const;
		DCL_API TEvent<>& GetOnClick() noexcept;
		DCL_API TToolBarButtonStyle GetStyle() const;
		__declspec(property(get = GetStyle, put = SetStyle)) TToolBarButtonStyle Style;
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction> Value);
		DCL_API TComponentRef<TContextMenu> GetDropDownMenu() const;
		DCL_API void SetDropDownMenu(TComponentRef<TContextMenu> Value);
		DCL_API std::uint16_t GetNativeCommandId() const;
		using TIdentityClass = TToolBarButton;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API const Detail::TAuthoredAccessibility* GetAuthoredAccessibility() const override;
		DCL_API ~TToolBarButton() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		friend struct Detail::TNativeAccessibilityTestAccess;
		TAccessiblePartId AccessiblePart_ = 0;
		std::shared_ptr<Detail::TActionConsumerLink> ActionLink_;
		friend struct Detail::TAuthoredAccessibilityAccess;
		Detail::TAuthoredAccessibility Accessibility_;
		friend struct Detail::TBarAccess;
		friend struct Detail::TPopupAccess;
		TToolBarButtonStyle Kind_;
		std::wstring Caption_ = L"", Hint_ = L"";
		int ImageIndex_ = -1;
		bool Enabled_ = true, Checked_ = false;
		TEvent<> OnClick_;
		TComponentRef<TAction> Action_;
		TComponentRef<TContextMenu> Popup_;
	};

	class TToolBar : public TWinControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;

		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		DCL_API explicit TToolBar(TConstructionKey Key);
		DCL_API TToolBarButton& AddItem(TToolBarButtonStyle Kind);
		DCL_API std::size_t GetItemCount() const;
		DCL_API TToolBarButton& GetItem(std::size_t Index) const;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API void SetActionAvailability(std::function<bool(const TAction&)> Predicate);
		DCL_API bool GetShowCaptions() const;
		DCL_API void SetShowCaptions(bool Value);
		__declspec(property(get = GetShowCaptions, put = SetShowCaptions)) bool ShowCaptions;
		DCL_API TBarDrawingStyle GetDrawingStyle() const;
		DCL_API void SetDrawingStyle(TBarDrawingStyle Value);
		__declspec(property(get = GetDrawingStyle, put = SetDrawingStyle)) TBarDrawingStyle DrawingStyle;
		DCL_API std::optional<std::size_t> GetHotItem() const;
		DCL_API TEvent<>& GetOnHotItemChange() noexcept;
		DCL_API std::optional<TPixelBounds> GetItemRect(std::size_t Index) const;
		DCL_API void AutoSize();
		DCL_API void Rebuild();
		using TIdentityClass = TToolBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::uint64_t NativePopupGeneration() const override;
		DCL_API ~TToolBar() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;
		DCL_API void ValidatePreparedOwnedComponentAdoption(const TComponent&) const override;
		DCL_API void OwnedComponentAdded(TComponent&) noexcept override;
		DCL_API void PrepareOwnedComponentRemoval(TComponent&) override;
		DCL_API void PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) override;
		DCL_API void OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>>) noexcept override;
		DCL_API void ValidatePreparedOwnedComponentRemoval(const TComponent&) const override;
		DCL_API void ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) const override;
		DCL_API void OwnedComponentRemoved(TComponent& Component) noexcept override;

	private:
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		friend struct Detail::TBarAccess;
		friend struct Detail::TPopupAccess;
		DCL_API bool HasNativePresentationWork() const noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedControlPresentation> PrepareNativePresentation(TDpi Dpi) override;
		TComponentRef<TImageList> Images_;
		std::shared_ptr<const std::function<bool(const TAction&)>> ActionAvailability_;
		bool ShowCaptions_ = false;
		TBarDrawingStyle DrawingStyle_ = TBarDrawingStyle::Normal;
		std::shared_ptr<Detail::TPreparedBarChange> PreparedRemoval_, PreparedAdoption_;
		TEvent<> OnHotItemChange_;
	};

	class TStatusBar : public TWinControl
	{
	public:
		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		DCL_API explicit TStatusBar(TConstructionKey Key);
		DCL_API bool GetSizeGrip() const;
		DCL_API void SetSizeGrip(bool Value);
		DCL_API bool GetSimplePanel() const;
		DCL_API void SetSimplePanel(bool Value);
		DCL_API std::wstring_view GetSimpleText() const;
		DCL_API void SetSimpleText(std::wstring_view Value);
		DCL_API TStatusBarPanelBevel GetSimpleBevel() const;
		DCL_API void SetSimpleBevel(TStatusBarPanelBevel Value);
		__declspec(property(get = GetSizeGrip, put = SetSizeGrip)) bool SizeGrip;
		__declspec(property(get = GetSimplePanel, put = SetSimplePanel)) bool SimplePanel;
		__declspec(property(get = GetSimpleText, put = SetSimpleText)) std::wstring_view SimpleText;
		__declspec(property(get = GetSimpleBevel, put = SetSimpleBevel)) TStatusBarPanelBevel SimpleBevel;
		DCL_API void SetPanels(std::span<const TStatusBarPanel> Panels);
		DCL_API TStatusBarPanelCollection GetPanels() const;
		DCL_API std::size_t GetPanelCount() const;
		DCL_API TStatusBarPanel GetPanel(std::size_t Index) const;
		DCL_API void SetPanelText(std::size_t Index, std::wstring_view Text);
		DCL_API void SetPanel(std::size_t Index, const TStatusBarPanel& Panel);
		DCL_API void SetPanelKind(std::size_t Index, TStatusBarPanelKind Kind);
		DCL_API void SetPanelWidth(std::size_t Index, int Width);
		DCL_API std::optional<TPixelBounds> GetPanelRect(std::size_t Index) const;
		DCL_API std::optional<std::size_t> GetClickedPanel() const;
		DCL_API TEvent<>& GetOnPanelDoubleClick() noexcept;
		DCL_API void AutoSize();
		DCL_API void Rebuild();
		using TIdentityClass = TStatusBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void ChildDetached(TControl&) noexcept override;
		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void ValidateChildParent(const TControl& Child, TWinControl* Parent) const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API ~TStatusBar() noexcept override;

		bool PresentsChild(const TWinControl&) const override
		{
			return !SimplePanel_;
		}

		DCL_API const wchar_t* NativeCreationText() const override;
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API void ValidateAlign(TAlign) const override;

	private:
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		DCL_API bool NativeQuery(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		friend struct Detail::TBarAccess;
		friend struct Detail::TPopupAccess;
		bool SizeGrip_ = true;
		bool SimplePanel_ = false;
		std::wstring SimpleText_;
		TStatusBarPanelBevel SimpleBevel_ = TStatusBarPanelBevel::Lowered;
		TStatusBarPanelCollection Panels_;
		TEvent<> OnPanelDoubleClick_;
	};
}
