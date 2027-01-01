#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_actions.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TTrayIconService;
		struct TPopupInvocation;
		struct TMenuState;
		struct TMenuActionRetirement;
		struct TMenuInputIdentity;
		struct TMenuInputChange;
		struct TPreparedCommandInvalidation;
	}

	enum class TPopupCloseReason
	{
		Selection,
		Cancelled,
		OwnerDestroyed
	};

	template<>
	struct TEventCppType<TPopupCloseReason>
	{
		static constexpr std::string_view Name = "Dcl::TPopupCloseReason", Header = "dcl/windows_menus.hpp";
	};

	enum class TMenuItemKind
	{
		Command,
		Separator,
		Submenu
	};
	// How a bar is painted. Normal keeps the system look. Flat paints the bar
	// with the command bar colors of the dock color scheme.
	enum class TBarDrawingStyle
	{
		Normal,
		Flat
	};

	class TMenuItem : public TComponent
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

		DCL_API TMenuItem(TConstructionKey Key, TMenuItemKind Kind = TMenuItemKind::Command);
		DCL_API std::int64_t GetGroupIndex() const;
		DCL_API void SetGroupIndex(std::int64_t Value);
		__declspec(property(get = GetGroupIndex, put = SetGroupIndex)) std::int64_t GroupIndex;
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;
		DCL_API int GetLocalImageIndex() const;
		DCL_API bool GetRadioItem() const;
		DCL_API void SetRadioItem(bool Value);
		__declspec(property(get = GetRadioItem, put = SetRadioItem)) bool RadioItem;
		DCL_API bool GetDefault() const;
		DCL_API void SetDefault(bool Value);
		__declspec(property(get = GetDefault, put = SetDefault)) bool Default;
		DCL_API TMenuItemKind GetKind() const;
		DCL_API void SetKind(TMenuItemKind Value);
		DCL_API std::wstring_view GetLocalCaption() const;
		DCL_API void SetLocalCaption(std::wstring_view Value);
		DCL_API bool GetLocalEnabled() const;
		DCL_API void SetLocalEnabled(bool Value);
		DCL_API bool GetVisible() const;
		DCL_API void SetVisible(bool Value);
		DCL_API bool GetLocalChecked() const;
		DCL_API void SetLocalChecked(bool Value);
		DCL_API void SetLocalPresentation(TMenuItemKind Kind, std::wstring_view Caption, bool Enabled, bool Checked);
		DCL_API std::wstring_view GetLocalHint() const;
		DCL_API void SetLocalHint(std::wstring_view Value);
		DCL_API std::wstring_view GetHint() const;
		DCL_API void SetHint(std::wstring_view Value);
		__declspec(property(get = GetHint, put = SetHint)) std::wstring_view Hint;
		DCL_API std::wstring_view GetCaption() const;
		DCL_API void SetCaption(std::wstring_view Value);
		DCL_API bool GetEnabled() const;
		DCL_API void SetEnabled(bool Value);
		DCL_API bool GetChecked() const;
		DCL_API void SetChecked(bool Value);
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction> Value);
		DCL_API TEvent<>& GetOnClick() noexcept;
		DCL_API TMenuItem& AddItem(TMenuItemKind Kind);
		DCL_API TMenuItem& InsertItem(std::size_t Index, TMenuItemKind Kind);
		DCL_API void MoveItem(TMenuItem& Item, std::size_t Index);
		DCL_API std::size_t GetItemCount() const;
		DCL_API TMenuItem& GetItem(std::size_t Index) const;
		DCL_API std::uint16_t GetNativeCommandId() const;
		using TIdentityClass = TMenuItem;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetCaption, put = SetCaption)) std::wstring_view Caption;
		__declspec(property(get = GetEnabled, put = SetEnabled)) bool Enabled;
		__declspec(property(get = GetChecked, put = SetChecked)) bool Checked;
		__declspec(property(get = GetVisible, put = SetVisible)) bool Visible;

	protected:
		DCL_API const Detail::TAuthoredAccessibility* GetAuthoredAccessibility() const override;
		DCL_API ~TMenuItem() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent& Component) override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;

	private:
		friend struct Detail::TNativeAccessibilityTestAccess;
		TAccessiblePartId AccessiblePart_ = 0;
		friend struct Detail::TAuthoredAccessibilityAccess;
		Detail::TAuthoredAccessibility Accessibility_;
		friend struct Detail::TCommandAccess;
		friend struct Detail::TPopupAccess;
		DCL_API void Changed(const Detail::TPreparedCommandInvalidation&) noexcept;
		DCL_API void CheckLocal() const;
		friend struct Detail::TMenuInputChange;
		std::shared_ptr<const Detail::TMenuInputIdentity> InputMeaning_;
		std::int64_t GroupIndex_ = 0;
		TMenuItemKind Kind_;
		int ImageIndex_ = -1;
		std::wstring Hint_;
		std::wstring Caption_ = L"";
		bool Enabled_ = true, Checked_ = false, Visible_ = true, Default_ = false, RadioItem_ = false;
		TComponentRef<TAction> Action_;
		std::shared_ptr<Detail::TActionConsumerLink> ActionLink_;
		std::shared_ptr<const Detail::TMenuActionRetirement> RetiredAction_;
		TEvent<> OnClick_;
	};

	class TMainMenu : public TComponent
	{
	public:
		DCL_API explicit TMainMenu(TConstructionKey Key);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API TMenuItem& AddItem(TMenuItemKind Kind);
		DCL_API TMenuItem& InsertItem(std::size_t Index, TMenuItemKind Kind);
		DCL_API void MoveItem(TMenuItem& Item, std::size_t Index);
		DCL_API std::size_t GetItemCount() const;
		DCL_API TMenuItem& GetItem(std::size_t Index) const;
		DCL_API TComponentRef<TForm> GetForm() const;
		DCL_API TEvent<>& GetOnOpening() noexcept;
		DCL_API HMENU GetHandle() const;
		DCL_API void Rebuild();
		DCL_API void ReleaseHandle();
		using TIdentityClass = TMainMenu;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		static std::unique_ptr<TPreparedPropertyWrite> PrepareImages(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API ~TMainMenu() noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent& Component) override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TCommandAccess;
		friend class TForm;
		std::shared_ptr<Detail::TMenuState> State_;
		TEvent<> OnOpening_;
	};

	class TContextMenu : public TComponent
	{
	public:
		DCL_API explicit TContextMenu(TConstructionKey Key);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API TMenuItem& AddItem(TMenuItemKind Kind);
		DCL_API TMenuItem& InsertItem(std::size_t Index, TMenuItemKind Kind);
		DCL_API void MoveItem(TMenuItem& Item, std::size_t Index);
		DCL_API std::size_t GetItemCount() const;
		DCL_API TMenuItem& GetItem(std::size_t Index) const;
		DCL_API TEvent<>& GetOnOpening() noexcept;
		DCL_API HMENU GetHandle() const;
		DCL_API TComponentRef<TComponent> GetPopupComponent() const;
		DCL_API TPixelPoint GetPopupPoint() const;
		__declspec(property(get = GetPopupComponent)) TComponentRef<TComponent> PopupComponent;
		__declspec(property(get = GetPopupPoint)) TPixelPoint PopupPoint;
		DCL_API void CancelOpening();
		DCL_API TEvent<TPopupCloseReason>& GetOnClose() noexcept;
		DCL_API bool Popup(TForm& Target, TPixelPoint ScreenPixelPoint);
		DCL_API void Rebuild();
		DCL_API void ReleaseHandle();
		using TIdentityClass = TContextMenu;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		static std::unique_ptr<TPreparedPropertyWrite> PrepareImages(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API ~TContextMenu() noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent& Component) override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TCommandAccess;
		friend struct Detail::TBarAccess;
		friend struct Detail::TPopupAccess;
		friend struct Detail::TTrayIconService;
		friend class TButton;
		friend class TButtonedEdit;

	protected:
		DCL_API virtual bool Track(TForm& Target, TComponent& Invoker, POINT Point, const std::function<bool()>& Current);

	private:
		std::shared_ptr<Detail::TMenuState> State_;
		TEvent<> OnOpening_;
		TEvent<TPopupCloseReason> OnClose_;
		friend struct Detail::TPopupInvocation;
		Detail::TPopupInvocation* Invocation_ = nullptr;
	};
}
