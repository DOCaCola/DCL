#pragma once
#include <dcl/windows_action_bands.hpp>
#include <dcl/windows_samples.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_pages.hpp>

namespace Dcl
{
	enum class TRibbonGroupAlign
	{
		Vertical,
		Horizontal
	};
	class TRibbonGroup;

	namespace Detail
	{
		struct TRibbonAccess;
		struct TRibbonPopup;
	}

	class TRibbonComboBox : public TComboBox
	{
	public:
		using TComboBox::TComboBox;
		using TIdentityClass = TRibbonComboBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void ValidateVisualParent(TWinControl* Parent) const override;
	};

	class TRibbonSpinEdit : public TNumericUpDown
	{
	public:
		using TNumericUpDown::TNumericUpDown;
		using TIdentityClass = TRibbonSpinEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void ValidateVisualParent(TWinControl* Parent) const override;
	};

	class TRibbonApplicationMenuBar : public TCustomActionBar
	{
	public:
		DCL_API explicit TRibbonApplicationMenuBar(TConstructionKey Key);
		using TIdentityClass = TRibbonApplicationMenuBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		bool OpensMenuOnPress() const noexcept override
		{
			return true;
		}

		DCL_API void Paint(HDC Dc, const RECT& Clip) override;
		DCL_API void ValidateVisualParent(TWinControl* Parent) const override;
	};

	class TRibbonQuickAccessToolbar : public TCustomActionBar
	{
	public:
		DCL_API explicit TRibbonQuickAccessToolbar(TConstructionKey Key);
		using TIdentityClass = TRibbonQuickAccessToolbar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void Paint(HDC Dc, const RECT& Clip) override;
		DCL_API void ValidateVisualParent(TWinControl* Parent) const override;
	};

	class TScreenTipItem : public TComponent
	{
	public:
		using TComponent::TComponent;
		using TIdentityClass = TScreenTipItem;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction> Value);
		__declspec(property(get = GetAction, put = SetAction)) TComponentRef<TAction> Action;
		DCL_API std::wstring_view GetHeader() const;
		DCL_API void SetHeader(std::wstring_view Value);
		__declspec(property(get = GetHeader, put = SetHeader)) std::wstring_view Header;
		DCL_API std::wstring_view GetDescription() const;
		DCL_API void SetDescription(std::wstring_view Value);
		__declspec(property(get = GetDescription, put = SetDescription)) std::wstring_view Description;

	private:
		TComponentRef<TAction> Action_;
		std::wstring Header_;
		std::wstring Description_;
	};

	class TScreenTipsManager : public TComponent
	{
	public:
		using TComponent::TComponent;
		using TIdentityClass = TScreenTipsManager;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TScreenTipItem& AddScreenTip();
		DCL_API std::wstring_view GetFooter() const;
		DCL_API void SetFooter(std::wstring_view Value);
		__declspec(property(get = GetFooter, put = SetFooter)) std::wstring_view Footer;

	private:
		std::wstring Footer_;
	};

	class TScreenTipsPopup : public TComponent
	{
	public:
		DCL_API explicit TScreenTipsPopup(TConstructionKey Key);
		using TIdentityClass = TScreenTipsPopup;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TControl> GetAssociate() const;
		DCL_API void SetAssociate(TComponentRef<TControl> Value);
		__declspec(property(get = GetAssociate, put = SetAssociate)) TComponentRef<TControl> Associate;
		DCL_API TComponentRef<TScreenTipsManager> GetScreenTipManager() const;
		DCL_API void SetScreenTipManager(TComponentRef<TScreenTipsManager> Value);
		__declspec(property(get = GetScreenTipManager, put = SetScreenTipManager)) TComponentRef<TScreenTipsManager> ScreenTipManager;
		DCL_API TComponentRef<TScreenTipItem> GetScreenTip() const;
		DCL_API void SetScreenTip(TComponentRef<TScreenTipItem> Value);
		__declspec(property(get = GetScreenTip, put = SetScreenTip)) TComponentRef<TScreenTipItem> ScreenTip;

	private:
		TComponentRef<TControl> Associate_;
		TComponentRef<TScreenTipsManager> ScreenTipManager_;
		TComponentRef<TScreenTipItem> ScreenTip_;
	};

	class TRibbonPage : public TTabSheet
	{
	public:
		using TTabSheet::TTabSheet;
		using TIdentityClass = TRibbonPage;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TRibbonGroup& AddGroup(std::wstring_view Caption);
		DCL_API std::wstring_view GetKeyTip() const;
		DCL_API void SetKeyTip(std::wstring_view Value);
		__declspec(property(get = GetKeyTip, put = SetKeyTip)) std::wstring_view KeyTip;

	protected:
		DCL_API HWND NativeParentWindow() const override;
		DCL_API void ApplyNativePixelBounds(TPixelBounds) override;
		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void AlignClientArea(const RECT&) override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API void NativeHandleReleasing() override;

	private:
		std::wstring KeyTip_;

	protected:
		const TClassIdentity& PageFamily() const override
		{
			return TRibbonPage::StaticIdentity();
		}
	};

	class TRibbonGroup : public TCustomActionBar
	{
	public:
		DCL_API explicit TRibbonGroup(TConstructionKey Key);
		using TIdentityClass = TRibbonGroup;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TRibbonGroupAlign GetGroupAlign() const;
		DCL_API void SetGroupAlign(TRibbonGroupAlign Value);
		__declspec(property(get = GetGroupAlign, put = SetGroupAlign)) TRibbonGroupAlign GroupAlign;
		DCL_API int GetRows() const;
		DCL_API void SetRows(int Value);
		DCL_API std::wstring_view GetKeyTip() const;
		DCL_API void SetKeyTip(std::wstring_view Value);
		DCL_API TComponentRef<TAction> GetDialogAction() const;
		DCL_API void SetDialogAction(TComponentRef<TAction> Value);
		__declspec(property(get = GetRows, put = SetRows)) int Rows;
		__declspec(property(get = GetKeyTip, put = SetKeyTip)) std::wstring_view KeyTip;
		__declspec(property(get = GetDialogAction, put = SetDialogAction)) TComponentRef<TAction> DialogAction;
		// A collapsed group stays in the page layout while its commands are open in a popup.
		DCL_API bool GetCollapsed() const;
		DCL_API bool GetDroppedDown() const;
		DCL_API void SetDroppedDown(bool Value);
		__declspec(property(get = GetCollapsed)) bool Collapsed;
		__declspec(property(get = GetDroppedDown, put = SetDroppedDown)) bool DroppedDown;

	protected:
		DCL_API HWND NativeParentWindow() const override;
		DCL_API void ApplyNativePixelBounds(TPixelBounds) override;
		DCL_API std::optional<TAlignedWidths> AlignedWidths(int, int, TDpi) const override;
		DCL_API bool PresentsChild(const TWinControl&) const override;
		DCL_API std::vector<TActionClientItem*> GetDisplayedItems() const override;
		DCL_API void CommandChosen() override;
		DCL_API void NativeHandleReleasing() override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TButtonGroupLayout> ButtonGroupLayout() const override;
		DCL_API void ItemsResized() const noexcept override;

		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void Paint(HDC Dc, const RECT& Clip) override;
		DCL_API bool Input(const TCustomInput& Input) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void ValidateVisualParent(TWinControl* Parent) const override;

	private:
		friend struct Detail::TRibbonAccess;
		TRibbonGroupAlign GroupAlign_ = TRibbonGroupAlign::Vertical;
		int Rows_ = 3;
		std::wstring KeyTip_;
		TComponentRef<TAction> DialogAction_;
		bool LauncherPressed_ = false;
		friend class TRibbonPage;
		int ExpandedWidth_ = 0, SlotWidth_ = 0;
		bool Compact_ = false, Open_ = false, ButtonHot_ = false, ButtonDown_ = false;
		void PresentGroup(bool Compact, bool Open);
	};

	class TRibbon : public TPageControl
	{
	public:
		DCL_API explicit TRibbon(TConstructionKey Key);
		using TIdentityClass = TRibbon;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TRibbonPage& AddPage(std::wstring_view Caption) override;
		DCL_API TComponentRef<TActionManager> GetActionManager() const;
		DCL_API void SetActionManager(TComponentRef<TActionManager> Value);
		__declspec(property(get = GetActionManager, put = SetActionManager)) TComponentRef<TActionManager> ActionManager;
		DCL_API TComponentRef<TScreenTipsManager> GetScreenTipsManager() const;
		DCL_API void SetScreenTipsManager(TComponentRef<TScreenTipsManager> Value);
		__declspec(property(get = GetScreenTipsManager, put = SetScreenTipsManager)) TComponentRef<TScreenTipsManager> ScreenTipsManager;
		DCL_API bool GetUseCustomFrame() const;
		DCL_API void SetUseCustomFrame(bool Value);
		__declspec(property(get = GetUseCustomFrame, put = SetUseCustomFrame)) bool UseCustomFrame;
		DCL_API bool GetKeyTipsVisible() const;
		// While minimized only the heading and tabs occupy space. Choosing a tab shows its page temporarily.
		DCL_API bool GetMinimized() const;
		DCL_API void SetMinimized(bool Value);
		__declspec(property(get = GetMinimized, put = SetMinimized)) bool Minimized;
		DCL_API bool GetPagePopupVisible() const;

	protected:
		bool SupportsTabPosition() const noexcept override
		{
			return false;
		}

		DCL_API void NativeHandleCreated() override;
		DCL_API void NativeHandleReleasing() override;
		DCL_API bool PresentsChild(const TWinControl&) const override;
		DCL_API std::optional<TPixelSize> MeasureAutomaticSize(int AvailableWidth) const override;
		DCL_API TPixelSize GetContentMinimumPixelSize() const override;
		DCL_API void ActivePageChanged(TComponentRef<TTabSheet>, TComponentRef<TTabSheet>) override;

		std::optional<SIZE> DesignPageChrome(const TControl&) const override
		{
			return {};
		}

		bool DrawsNativeClient() const noexcept override
		{
			return true;
		}

		DCL_API bool PaintBufferedClient(HDC Dc) override;

		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void ValidateVisible(bool Value) const override;

	private:
		friend struct Detail::TRibbonAccess;
		friend class TRibbonPage;
		friend class TRibbonGroup;
		enum class TLevel
		{
			Off,
			Tabs,
			Groups,
			Commands
		};
		TComponentRef<TActionManager> ActionManager_;
		TComponentRef<TScreenTipsManager> ScreenTipsManager_;
		bool UseCustomFrame_ = true;
		bool FrameApplied_ = false;
		TLevel Level_ = TLevel::Off;
		TComponentRef<TComponent> Current_;
		TComponentRef<TRibbonGroup> CommandGroup_;
		std::wstring Prefix_;
		bool AltChord_ = false;
		bool Minimized_ = false;
		std::shared_ptr<Detail::TRibbonPopup> GroupPopup_, PagePopup_;

	protected:
		const TClassIdentity& PageFamily() const override
		{
			return TRibbonPage::StaticIdentity();
		}
	};
}
