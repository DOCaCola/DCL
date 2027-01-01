#pragma once
#include <filesystem>
#include <dcl/windows_custom.hpp>
#include <dcl/windows_menus.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TCustomizeState;
		struct TActionCustomization;
		struct TActionPopupLoop;
		struct TActionBandUI;
		struct TActionBandAccess;
		struct TActionBarView;
		class TActionBarPeer;
	} // namespace Detail
	class TCustomizeDlg;
	class TActionManager;
	class TActionClients;
	class TActionClientItem;
	class TActionBarItem;
	class TActionBarColorMap;
	class TStandardColorMap;
	class TXPColorMap;
	class TTwilightColorMap;
	class TFlatLightColorMap;
	class TCustomActionBar;
	class TActionToolBar;
	class TActionMainMenuBar;
	class TPopupActionBar;

	class TActionManager : public TActionList
	{
	public:
		DCL_API explicit TActionManager(TConstructionKey Key);
		using TIdentityClass = TActionManager;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TActionList> GetActionList() const;
		DCL_API void SetActionList(TComponentRef<TActionList> Value);
		__declspec(property(get = GetActionList, put = SetActionList)) TComponentRef<TActionList> ActionList;
		DCL_API TComponentRef<TActionBarColorMap> GetColorMap() const;
		DCL_API void SetColorMap(TComponentRef<TActionBarColorMap> Value);
		__declspec(property(get = GetColorMap, put = SetColorMap)) TComponentRef<TActionBarColorMap> ColorMap;
		DCL_API TActionBarItem& AddActionBar();
		DCL_API TActionBarItem& GetActionBar(std::size_t Index) const;
		DCL_API std::size_t GetActionBarCount() const;
		DCL_API std::wstring_view GetFileName() const;
		DCL_API void SetFileName(std::wstring_view);
		__declspec(property(get = GetFileName, put = SetFileName)) std::wstring_view FileName;
		DCL_API void LoadFromFile(const std::filesystem::path&);
		DCL_API void SaveToFile(const std::filesystem::path&) const;
		DCL_API void ResetActionBar(std::size_t Index);
		DCL_API TStringList GetPrioritySchedule() const;
		DCL_API void SetPrioritySchedule(const TStringList& Value);
		__declspec(property(get = GetPrioritySchedule, put = SetPrioritySchedule)) TStringList PrioritySchedule;
		DCL_API bool RecentlyUsed(const TActionClientItem&) const;
		DCL_API TActionClients& GetDisplayedBar(std::size_t Index) const;
		DCL_API TActionList& EffectiveActions();

	protected:
		DCL_API void PrepareDisposal() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;
		DCL_API void OwnedComponentAdded(TComponent&) noexcept override;
		DCL_API void OwnedComponentRemoved(TComponent&) noexcept override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;

	private:
		DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareClientImageIndices(TComponentRef<TImageList>, Detail::TImageSourceChange*) override;
		friend struct Detail::TActionBandAccess;
		friend class TCustomizeDlg;
		friend struct Detail::TActionCustomization;
		friend struct Detail::TCustomizeState;
		std::weak_ptr<Detail::TCustomizeState> CustomizeWindow_;
		TStringList Schedule_;
		int Session_ = 0;
		bool SessionLoaded_ = false;
		std::wstring FileName_;
		std::shared_ptr<Detail::TActionCustomization> Customization_;
		TComponentRef<TActionList> ActionList_ = {};
		TComponentRef<TActionBarColorMap> ColorMap_ = {};
	};

	class TCustomizeDlg : public TComponent
	{
	public:
		DCL_API explicit TCustomizeDlg(TConstructionKey);
		using TIdentityClass = TCustomizeDlg;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TActionManager> GetActionManager() const;
		DCL_API void SetActionManager(TComponentRef<TActionManager>);
		__declspec(property(get = GetActionManager, put = SetActionManager)) TComponentRef<TActionManager> ActionManager;
		DCL_API TEvent<>& GetOnShow() noexcept;
		DCL_API TEvent<>& GetOnClose() noexcept;
		DCL_API void Show();
		DCL_API void Close();
		DCL_API TForm* GetWindow() const;

	protected:
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TActionBandAccess;
		friend struct Detail::TCustomizeState;
		TComponentRef<TActionManager> Manager_;
		std::shared_ptr<Detail::TCustomizeState> State_;
		TEvent<> OnShow_, OnClose_;
	};

	class TActionClients : public TComponent
	{
	public:
		using TIdentityClass = TActionClients;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TActionClientItem& AddItem();
		DCL_API TActionClientItem& GetItem(std::size_t Index) const;
		DCL_API void MoveItem(TActionClientItem& Item, std::size_t Position);
		DCL_API virtual TActionManager* GetManager() const;

	protected:
		DCL_API TActionClients(TConstructionKey Key, TOwnerPredicate Predicate);
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;
		DCL_API void OwnedComponentAdded(TComponent&) noexcept override;
		DCL_API void OwnedComponentRemoved(TComponent&) noexcept override;
	};

	class TActionClientItem : public TActionClients
	{
	public:
		DCL_API explicit TActionClientItem(TConstructionKey Key);
		using TIdentityClass = TActionClientItem;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring_view GetCaption() const;
		DCL_API void SetCaption(std::wstring_view Value);
		__declspec(property(get = GetCaption, put = SetCaption)) std::wstring_view Caption;
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction> Value);
		__declspec(property(get = GetAction, put = SetAction)) TComponentRef<TAction> Action;
		DCL_API std::int64_t GetGroupIndex() const;
		DCL_API void SetGroupIndex(std::int64_t Value);
		__declspec(property(get = GetGroupIndex, put = SetGroupIndex)) std::int64_t GroupIndex;
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;
		DCL_API bool GetShowGlyph() const;
		DCL_API void SetShowGlyph(bool Value);
		__declspec(property(get = GetShowGlyph, put = SetShowGlyph)) bool ShowGlyph;
		DCL_API bool GetShowCaption() const;
		DCL_API void SetShowCaption(bool Value);
		__declspec(property(get = GetShowCaption, put = SetShowCaption)) bool ShowCaption;
		DCL_API bool GetVisible() const;
		DCL_API void SetVisible(bool Value);
		__declspec(property(get = GetVisible, put = SetVisible)) bool Visible;
		DCL_API std::wstring_view GetKeyTip() const;
		DCL_API void SetKeyTip(std::wstring_view Value);
		__declspec(property(get = GetKeyTip, put = SetKeyTip)) std::wstring_view KeyTip;
		DCL_API TComponentRef<TWinControl> GetControl() const;
		DCL_API void SetControl(TComponentRef<TWinControl> Value);
		__declspec(property(get = GetControl, put = SetControl)) TComponentRef<TWinControl> Control;
		DCL_API std::wstring_view EffectiveCaption() const;
		DCL_API int EffectiveImageIndex() const;
		// A client without an action whose caption is "-" or "|" draws a separator line.
		DCL_API bool GetSeparator() const;
		__declspec(property(get = GetSeparator)) bool Separator;
		DCL_API int GetUsageCount() const;
		DCL_API void SetUsageCount(int Value);
		__declspec(property(get = GetUsageCount, put = SetUsageCount)) int UsageCount;
		DCL_API int GetLastSession() const;
		__declspec(property(get = GetLastSession)) int LastSession;
		DCL_API bool CanExecute() const;
		DCL_API bool Execute();

	private:
		friend struct Detail::TActionBandAccess;
		friend struct Detail::TActionBandUI;
		friend struct Detail::TActionCustomization;
		int UsageCount_ = 0;
		int LastSession_ = 0;
		std::wstring Caption_ = {};
		TComponentRef<TWinControl> Control_;
		std::wstring KeyTip_;
		TComponentRef<TAction> Action_ = {};
		std::int64_t GroupIndex_ = 0;
		int ImageIndex_ = -1;
		bool ShowGlyph_ = true;
		bool ShowCaption_ = true;
		bool Visible_ = true;
	};

	class TActionBarItem : public TActionClients
	{
	public:
		DCL_API explicit TActionBarItem(TConstructionKey Key);
		using TIdentityClass = TActionBarItem;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	class TActionBarColorMap : public TComponent
	{
	public:
		DCL_API explicit TActionBarColorMap(TConstructionKey Key);
		using TIdentityClass = TActionBarColorMap;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TColorValue GetColor() const;
		DCL_API void SetColor(TColorValue Value);
		__declspec(property(get = GetColor, put = SetColor)) TColorValue Color;
		DCL_API TColorValue GetFontColor() const;
		DCL_API void SetFontColor(TColorValue Value);
		__declspec(property(get = GetFontColor, put = SetFontColor)) TColorValue FontColor;
		DCL_API TColorValue GetMenuColor() const;
		DCL_API void SetMenuColor(TColorValue Value);
		__declspec(property(get = GetMenuColor, put = SetMenuColor)) TColorValue MenuColor;
		DCL_API TColorValue GetSelectedColor() const;
		DCL_API void SetSelectedColor(TColorValue Value);
		__declspec(property(get = GetSelectedColor, put = SetSelectedColor)) TColorValue SelectedColor;
		DCL_API TColorValue GetSelectedFontColor() const;
		DCL_API void SetSelectedFontColor(TColorValue Value);
		__declspec(property(get = GetSelectedFontColor, put = SetSelectedFontColor)) TColorValue SelectedFontColor;
		DCL_API TColorValue GetDisabledFontColor() const;
		DCL_API void SetDisabledFontColor(TColorValue Value);
		__declspec(property(get = GetDisabledFontColor, put = SetDisabledFontColor)) TColorValue DisabledFontColor;
		DCL_API TColorValue GetBtnFrameColor() const;
		DCL_API void SetBtnFrameColor(TColorValue Value);
		__declspec(property(get = GetBtnFrameColor, put = SetBtnFrameColor)) TColorValue BtnFrameColor;
		DCL_API TColorValue GetHotColor() const;
		DCL_API void SetHotColor(TColorValue Value);
		__declspec(property(get = GetHotColor, put = SetHotColor)) TColorValue HotColor;
		DCL_API TColorValue GetMenuBorderColor() const;
		DCL_API void SetMenuBorderColor(TColorValue Value);
		__declspec(property(get = GetMenuBorderColor, put = SetMenuBorderColor)) TColorValue MenuBorderColor;
		DCL_API TColorValue GetSeparatorColor() const;
		DCL_API void SetSeparatorColor(TColorValue Value);
		__declspec(property(get = GetSeparatorColor, put = SetSeparatorColor)) TColorValue SeparatorColor;
		DCL_API TColorValue GetGutterColor() const;
		DCL_API void SetGutterColor(TColorValue Value);
		__declspec(property(get = GetGutterColor, put = SetGutterColor)) TColorValue GutterColor;
		DCL_API TColorValue GetGlyphColor() const;
		DCL_API void SetGlyphColor(TColorValue Value);
		__declspec(property(get = GetGlyphColor, put = SetGlyphColor)) TColorValue GlyphColor;
		DCL_API TColorValue GetSelectedGlyphColor() const;
		DCL_API void SetSelectedGlyphColor(TColorValue Value);
		__declspec(property(get = GetSelectedGlyphColor, put = SetSelectedGlyphColor)) TColorValue SelectedGlyphColor;
		DCL_API TColorValue GetCheckedColor() const;
		DCL_API void SetCheckedColor(TColorValue Value);
		__declspec(property(get = GetCheckedColor, put = SetCheckedColor)) TColorValue CheckedColor;
		DCL_API TColorValue GetCheckedFrameColor() const;
		DCL_API void SetCheckedFrameColor(TColorValue Value);
		__declspec(property(get = GetCheckedFrameColor, put = SetCheckedFrameColor)) TColorValue CheckedFrameColor;
		DCL_API TColorValue GetCheckMarkColor() const;
		DCL_API void SetCheckMarkColor(TColorValue Value);
		__declspec(property(get = GetCheckMarkColor, put = SetCheckMarkColor)) TColorValue CheckMarkColor;
		DCL_API TColorValue GetSelectedCheckMarkColor() const;
		DCL_API void SetSelectedCheckMarkColor(TColorValue Value);
		__declspec(property(get = GetSelectedCheckMarkColor, put = SetSelectedCheckMarkColor)) TColorValue SelectedCheckMarkColor;
		DCL_API TColorValue GetSelectedCheckedColor() const;
		DCL_API void SetSelectedCheckedColor(TColorValue Value);
		__declspec(property(get = GetSelectedCheckedColor, put = SetSelectedCheckedColor)) TColorValue SelectedCheckedColor;
		DCL_API TColorValue GetSeparatorAccentColor() const;
		DCL_API void SetSeparatorAccentColor(TColorValue Value);
		__declspec(property(get = GetSeparatorAccentColor, put = SetSeparatorAccentColor)) TColorValue SeparatorAccentColor;

	private:
		friend struct Detail::TActionBandAccess;
		TColorValue Color_ = {};
		TColorValue FontColor_ = {};
		TColorValue MenuColor_ = {};
		TColorValue SelectedColor_ = {};
		TColorValue SelectedFontColor_ = {};
		TColorValue DisabledFontColor_ = {};
		TColorValue BtnFrameColor_ = {};
		TColorValue HotColor_ = {};
		TColorValue MenuBorderColor_ = {};
		TColorValue SeparatorColor_ = {};
		TColorValue GutterColor_ = {};
		TColorValue GlyphColor_ = {};
		TColorValue SelectedGlyphColor_ = {};
		TColorValue CheckedColor_ = {};
		TColorValue CheckedFrameColor_ = {};
		TColorValue CheckMarkColor_ = {};
		TColorValue SelectedCheckMarkColor_ = {};
		TColorValue SelectedCheckedColor_ = {};
		TColorValue SeparatorAccentColor_ = {};
	};

	class TStandardColorMap : public TActionBarColorMap
	{
	public:
		DCL_API explicit TStandardColorMap(TConstructionKey Key);
		using TIdentityClass = TStandardColorMap;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	class TXPColorMap : public TActionBarColorMap
	{
	public:
		DCL_API explicit TXPColorMap(TConstructionKey Key);
		using TIdentityClass = TXPColorMap;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	class TTwilightColorMap : public TActionBarColorMap
	{
	public:
		DCL_API explicit TTwilightColorMap(TConstructionKey Key);
		using TIdentityClass = TTwilightColorMap;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	// The flat light command bar colors of the docked tool chrome.
	class TFlatLightColorMap : public TActionBarColorMap
	{
	public:
		DCL_API explicit TFlatLightColorMap(TConstructionKey Key);
		using TIdentityClass = TFlatLightColorMap;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	class TCustomActionBar : public TCustomControl
	{
	public:
		DCL_API explicit TCustomActionBar(TConstructionKey Key);
		using TIdentityClass = TCustomActionBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TActionBarItem> GetActionBar() const;
		DCL_API void SetActionBar(TComponentRef<TActionBarItem> Value);
		__declspec(property(get = GetActionBar, put = SetActionBar)) TComponentRef<TActionBarItem> ActionBar;
		DCL_API bool GetShowHint() const override;
		DCL_API std::wstring_view GetHint() const override;
		DCL_API RECT GetItemRect(const TActionClientItem&) const;
		DCL_API TActionClientItem* GetHotItem() const;

	protected:
		DCL_API bool IsPresentationVisible() const override;
		DCL_API bool BeginItemDrag(TPixelPoint) override;
		DCL_API bool UpdateHintAction(TPixelPoint, TComponentRef<TAction>&) override;
		DCL_API virtual bool IsBarShown() const;

		struct TButtonGroupLayout
		{
			int Rows;
			bool Across;
			LONG Height;
		};

		virtual std::optional<TButtonGroupLayout> ButtonGroupLayout() const
		{
			return {};
		}

		virtual void ItemsResized() const noexcept
		{
		}

		// Called before an action is executed from the bar or one of its submenus.
		virtual void CommandChosen()
		{
		}

		DCL_API int MeasureItemsWidth() const;
		DCL_API virtual bool OpensMenuOnPress() const noexcept;

		DCL_API virtual std::vector<TActionClientItem*> GetDisplayedItems() const;
		DCL_API virtual bool HasExtraPopupItems(const TActionClientItem&) const;
		DCL_API virtual void PopulatePopup(const TActionClients&, Detail::TActionBarView&) const;
		DCL_API virtual std::optional<RECT> GetHeadingArea(RECT, UINT) const;
		DCL_API ~TCustomActionBar() noexcept override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API TPixelSize GetContentMinimumPixelSize() const override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TActionBarView;
		friend struct Detail::TCustomizeState;
		friend struct Detail::TActionCustomization;
		friend struct Detail::TActionPopupLoop;
		friend struct Detail::TActionBandUI;
		std::shared_ptr<Detail::TActionBarView> View_;
		friend struct Detail::TActionBandAccess;
		TComponentRef<TActionBarItem> ActionBar_ = {};
	};

	class TActionToolBar : public TCustomActionBar
	{
	public:
		DCL_API explicit TActionToolBar(TConstructionKey Key);
		using TIdentityClass = TActionToolBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	class TActionMainMenuBar : public TCustomActionBar
	{
	public:
		DCL_API explicit TActionMainMenuBar(TConstructionKey Key);
		DCL_API TComponentRef<TActionClientItem> GetWindowMenu() const;
		DCL_API void SetWindowMenu(TComponentRef<TActionClientItem> Value);
		__declspec(property(get = GetWindowMenu, put = SetWindowMenu)) TComponentRef<TActionClientItem> WindowMenu;
		DCL_API bool GetUseSystemFont() const;
		DCL_API void SetUseSystemFont(bool Value);
		__declspec(property(get = GetUseSystemFont, put = SetUseSystemFont)) bool UseSystemFont;
		// Raised with the heading before the bar opens its dropdown.
		DCL_API TEvent<TActionClientItem&>& GetOnPopup() noexcept;

	protected:
		bool OpensMenuOnPress() const noexcept override
		{
			return true;
		}

		DCL_API bool IsBarShown() const override;
		DCL_API std::vector<TActionClientItem*> GetDisplayedItems() const override;
		DCL_API bool HasExtraPopupItems(const TActionClientItem&) const override;
		DCL_API void PopulatePopup(const TActionClients&, Detail::TActionBarView&) const override;
		DCL_API std::optional<RECT> GetHeadingArea(RECT, UINT) const override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API void ValidateVisible(bool Value) const override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;

	public:
		using TIdentityClass = TActionMainMenuBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		friend struct Detail::TActionBandAccess;
		TComponentRef<TForm> MaximizedDocument() const;
		WORD PressedDocumentButton_ = 0;
		WORD HotDocumentButton_ = 0;
		TComponentRef<TActionClientItem> WindowMenu_;
		TEvent<TActionClientItem&> OnPopup_;
	};

	class TPopupActionBar : public TContextMenu
	{
	public:
		DCL_API explicit TPopupActionBar(TConstructionKey Key);
		using TIdentityClass = TPopupActionBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TActionBarItem> GetActionBar() const;
		DCL_API void SetActionBar(TComponentRef<TActionBarItem> Value);
		__declspec(property(get = GetActionBar, put = SetActionBar)) TComponentRef<TActionBarItem> ActionBar;

	protected:
		DCL_API bool Track(TForm&, TComponent&, POINT, const std::function<bool()>&) override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		friend struct Detail::TActionBandAccess;
		TComponentRef<TActionBarItem> ActionBar_ = {};
	};
} // namespace Dcl
