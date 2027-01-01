#pragma once
#include <dcl/windows_custom.hpp>
#include <dcl/windows_edits.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TModernControlAccess;
	}
	enum class TActivityIndicatorType
	{
		MomentumDots,
		RotatingSector,
		SectorRing
	};
	enum class TActivityIndicatorSize
	{
		Small,
		Medium,
		Large,
		XLarge
	};
	enum class TActivityIndicatorColor
	{
		Black,
		White
	};
	enum class TToggleSwitchState
	{
		Off,
		On
	};
	enum class TSwitchAlignment
	{
		Left,
		Right
	};
	enum class TSearchBoxIndicator
	{
		Text,
		Audio
	};
	enum class TSplitViewDisplayMode
	{
		Docked,
		Overlay
	};
	enum class TSplitViewCloseStyle
	{
		Collapse,
		Compact
	};
	enum class TSplitViewPlacement
	{
		Left,
		Right
	};
	enum class TRelativeEdge
	{
		Left,
		Top,
		Right,
		Bottom,
		HorizontalCenter,
		VerticalCenter
	};
	enum class TRelativeRelation
	{
		AlignLeftWith,
		AlignTopWith,
		AlignRightWith,
		AlignBottomWith,
		AlignHorizontalCenterWith,
		AlignVerticalCenterWith,
		LeftOf,
		RightOf,
		Above,
		Below
	};

	class TActivityIndicator : public TCustomControl
	{
	public:
		DCL_API explicit TActivityIndicator(TConstructionKey);
		using TIdentityClass = TActivityIndicator;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TActivityIndicatorType GetIndicatorType() const;
		DCL_API void SetIndicatorType(TActivityIndicatorType);
		__declspec(property(get = GetIndicatorType, put = SetIndicatorType)) TActivityIndicatorType IndicatorType;
		DCL_API TActivityIndicatorSize GetIndicatorSize() const;
		DCL_API void SetIndicatorSize(TActivityIndicatorSize);
		__declspec(property(get = GetIndicatorSize, put = SetIndicatorSize)) TActivityIndicatorSize IndicatorSize;
		DCL_API TActivityIndicatorColor GetIndicatorColor() const;
		DCL_API void SetIndicatorColor(TActivityIndicatorColor);
		__declspec(property(get = GetIndicatorColor, put = SetIndicatorColor)) TActivityIndicatorColor IndicatorColor;
		DCL_API bool GetAnimate() const;
		DCL_API void SetAnimate(bool);
		__declspec(property(get = GetAnimate, put = SetAnimate)) bool Animate;
		DCL_API int GetFrameDelay() const;
		DCL_API void SetFrameDelay(int);
		__declspec(property(get = GetFrameDelay, put = SetFrameDelay)) int FrameDelay;

	protected:
		DCL_API void ReleaseHiddenPaintResources() noexcept override;
		DCL_API void ReleaseInteraction() override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	private:
		DCL_API ~TActivityIndicator() noexcept override;
		void Paint(HDC, const RECT&) override;
		void Refresh();
		void EnsureAnimation();
		unsigned Frame_ = 0;
		UINT_PTR Timer_ = 0;

	private:
		friend struct Detail::TModernControlAccess;
		TActivityIndicatorType IndicatorType_;
		TActivityIndicatorSize IndicatorSize_;
		TActivityIndicatorColor IndicatorColor_;
		bool Animate_;
		int FrameDelay_;
	};

	class TToggleSwitch : public TCustomControl
	{
	public:
		DCL_API explicit TToggleSwitch(TConstructionKey);
		using TIdentityClass = TToggleSwitch;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TToggleSwitchState GetState() const;
		DCL_API void SetState(TToggleSwitchState);
		__declspec(property(get = GetState, put = SetState)) TToggleSwitchState State;
		DCL_API const TStringList& GetStateCaptions() const;
		DCL_API void SetStateCaptions(const TStringList&);
		__declspec(property(get = GetStateCaptions, put = SetStateCaptions)) TStringList StateCaptions;
		DCL_API bool GetShowStateCaption() const;
		DCL_API void SetShowStateCaption(bool);
		__declspec(property(get = GetShowStateCaption, put = SetShowStateCaption)) bool ShowStateCaption;
		DCL_API TSwitchAlignment GetAlignment() const;
		DCL_API void SetAlignment(TSwitchAlignment);
		__declspec(property(get = GetAlignment, put = SetAlignment)) TSwitchAlignment Alignment;
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API const TColorValue& GetFrameColor() const;
		DCL_API void SetFrameColor(const TColorValue&);
		__declspec(property(get = GetFrameColor, put = SetFrameColor)) TColorValue FrameColor;
		DCL_API const TColorValue& GetThumbColor() const;
		DCL_API void SetThumbColor(const TColorValue&);
		__declspec(property(get = GetThumbColor, put = SetThumbColor)) TColorValue ThumbColor;
		DCL_API const TColorValue& GetDisabledColor() const;
		DCL_API void SetDisabledColor(const TColorValue&);
		__declspec(property(get = GetDisabledColor, put = SetDisabledColor)) TColorValue DisabledColor;
		DCL_API int GetSwitchHeight() const;
		DCL_API void SetSwitchHeight(int);
		__declspec(property(get = GetSwitchHeight, put = SetSwitchHeight)) int SwitchHeight;
		DCL_API int GetSwitchWidth() const;
		DCL_API void SetSwitchWidth(int);
		__declspec(property(get = GetSwitchWidth, put = SetSwitchWidth)) int SwitchWidth;
		DCL_API int GetThumbWidth() const;
		DCL_API void SetThumbWidth(int);
		__declspec(property(get = GetThumbWidth, put = SetThumbWidth)) int ThumbWidth;

		TEvent<>& GetOnClick() noexcept
		{
			return OnClick_;
		}

		DCL_API void Toggle();

	protected:
		bool Input(const TCustomInput&) override;
		void Paint(HDC, const RECT&) override;
		std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		TEvent<> OnClick_;
		bool Pressed_ = false;
		void Refresh();

	private:
		friend struct Detail::TModernControlAccess;
		TToggleSwitchState State_;
		TStringList StateCaptions_;
		bool ShowStateCaption_;
		TSwitchAlignment Alignment_;
		bool ReadOnly_;
		TColorValue FrameColor_;
		TColorValue ThumbColor_;
		TColorValue DisabledColor_;
		int SwitchHeight_;
		int SwitchWidth_;
		int ThumbWidth_;
	};

	class TSearchBox : public TCustomEditBox
	{
	public:
		DCL_API explicit TSearchBox(TConstructionKey);
		using TIdentityClass = TSearchBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TSearchBoxIndicator GetSearchIndicator() const;
		DCL_API void SetSearchIndicator(TSearchBoxIndicator);
		__declspec(property(get = GetSearchIndicator, put = SetSearchIndicator)) TSearchBoxIndicator SearchIndicator;
		DCL_API bool GetClearButton() const;
		DCL_API void SetClearButton(bool);
		__declspec(property(get = GetClearButton, put = SetClearButton)) bool ClearButton;
		DCL_API std::optional<TControlHint> GetHintAt(TPixelPoint) const override;
		DCL_API int GetButtonWidth() const;
		DCL_API void SetButtonWidth(int);
		__declspec(property(get = GetButtonWidth, put = SetButtonWidth)) int ButtonWidth;

		TEvent<>& GetOnInvokeSearch() noexcept
		{
			return OnInvokeSearch_;
		}

		DCL_API void InvokeSearch();
		DCL_API std::wstring_view GetText() const;
		DCL_API void SetText(std::wstring_view);
		__declspec(property(get = GetText, put = SetText)) std::wstring_view Text;

	protected:
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API void RefreshParts() override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API LRESULT EditPartProcedure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam) override;
		DCL_API bool NativeEditorMessage(HWND Editor, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		void Refresh();

	private:
		friend struct Detail::TModernControlAccess;
		TSearchBoxIndicator SearchIndicator_;
		int ButtonWidth_;
		bool ClearButton_ = false;
		TEvent<> OnInvokeSearch_;
	};

	class TSplitView : public TPanel
	{
	public:
		DCL_API explicit TSplitView(TConstructionKey);
		using TIdentityClass = TSplitView;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API bool GetOpened() const;
		DCL_API void SetOpened(bool);
		__declspec(property(get = GetOpened, put = SetOpened)) bool Opened;
		DCL_API TSplitViewDisplayMode GetDisplayMode() const;
		DCL_API void SetDisplayMode(TSplitViewDisplayMode);
		__declspec(property(get = GetDisplayMode, put = SetDisplayMode)) TSplitViewDisplayMode DisplayMode;
		DCL_API TSplitViewCloseStyle GetCloseStyle() const;
		DCL_API void SetCloseStyle(TSplitViewCloseStyle);
		__declspec(property(get = GetCloseStyle, put = SetCloseStyle)) TSplitViewCloseStyle CloseStyle;
		DCL_API TSplitViewPlacement GetPlacement() const;
		DCL_API void SetPlacement(TSplitViewPlacement);
		__declspec(property(get = GetPlacement, put = SetPlacement)) TSplitViewPlacement Placement;
		DCL_API int GetOpenedWidth() const;
		DCL_API void SetOpenedWidth(int);
		__declspec(property(get = GetOpenedWidth, put = SetOpenedWidth)) int OpenedWidth;
		DCL_API int GetCompactWidth() const;
		DCL_API void SetCompactWidth(int);
		__declspec(property(get = GetCompactWidth, put = SetCompactWidth)) int CompactWidth;
		DCL_API int GetAnimationDelay() const;
		DCL_API void SetAnimationDelay(int);
		__declspec(property(get = GetAnimationDelay, put = SetAnimationDelay)) int AnimationDelay;
		DCL_API int GetAnimationStep() const;
		DCL_API void SetAnimationStep(int);
		__declspec(property(get = GetAnimationStep, put = SetAnimationStep)) int AnimationStep;
		DCL_API bool GetUseAnimation() const;
		DCL_API void SetUseAnimation(bool);
		__declspec(property(get = GetUseAnimation, put = SetUseAnimation)) bool UseAnimation;

		TEvent<>& GetOnOpening() noexcept
		{
			return OnOpening_;
		}

		TEvent<>& GetOnOpened() noexcept
		{
			return OnOpened_;
		}

		TEvent<>& GetOnClosing() noexcept
		{
			return OnClosing_;
		}

		TEvent<>& GetOnClosed() noexcept
		{
			return OnClosed_;
		}

		DCL_API ~TSplitView() noexcept override;
		DCL_API void Open();
		DCL_API void Close();

	private:
		DCL_API std::optional<TAlignedWidths> AlignedWidths(int Available, int Margin, TDpi Dpi) const override;
		DCL_API void NativeHandleDestroyed() override;
		DCL_API void NativeHandleReleasing() override;
		void FinishAnimation();
		int TargetExtent() const noexcept;

		bool IsStackOverlay() const override
		{
			return GetDisplayMode() == TSplitViewDisplayMode::Overlay;
		}
		friend struct Detail::TLayoutAccess;
		int Extent_ = 200;
		bool ProjectedOpened_ = true;
		UINT_PTR Timer_ = 0;
		void Refresh();
		void Step();
		void Relayout();

	private:
		friend struct Detail::TModernControlAccess;
		bool Opened_;
		TSplitViewDisplayMode DisplayMode_;
		TSplitViewCloseStyle CloseStyle_;
		TSplitViewPlacement Placement_;
		int OpenedWidth_;
		int CompactWidth_;
		int AnimationDelay_ = 15;
		int AnimationStep_ = 20;
		bool UseAnimation_;
		TEvent<> OnOpening_;
		TEvent<> OnOpened_;
		TEvent<> OnClosing_;
		TEvent<> OnClosed_;
	};

	class TRelativePanel : public TPanel
	{
	public:
		DCL_API explicit TRelativePanel(TConstructionKey);
		using TIdentityClass = TRelativePanel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TControl* GetRelation(const TControl&, TRelativeRelation) const;
		DCL_API void SetRelation(TControl&, TRelativeRelation, TControl*);
		DCL_API bool GetAlignWithPanel(const TControl&, TRelativeEdge) const;
		DCL_API void SetAlignWithPanel(TControl&, TRelativeEdge, bool);

	protected:
		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API std::vector<TPropertyAssignment> SaveChildPlacement(const TControl& Child) const override;
		DCL_API void RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement) override;

	private:
		friend class TControl;
		static const TClassDescriptor& ChildPlacement();
		static void Detach(TControl&, TWinControl*, TWinControl*);
	};
	enum class TStackOrientation
	{
		Vertical,
		Horizontal
	};

	class TStackPanel : public TPanel
	{
	public:
		DCL_API explicit TStackPanel(TConstructionKey);
		using TIdentityClass = TStackPanel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::size_t InsertionIndex(TPixelPoint Point, const TControl* Moving = nullptr) const;
		DCL_API TStackOrientation GetOrientation() const;
		DCL_API void SetOrientation(TStackOrientation Value);
		__declspec(property(get = GetOrientation, put = SetOrientation)) TStackOrientation Orientation;
		DCL_API int GetSpacing() const;
		DCL_API void SetSpacing(int Value);
		__declspec(property(get = GetSpacing, put = SetSpacing)) int Spacing;
		DCL_API TStackHorizontalPosition GetHorizontalPositioning() const;
		DCL_API void SetHorizontalPositioning(TStackHorizontalPosition Value);
		__declspec(property(get = GetHorizontalPositioning, put = SetHorizontalPositioning)) TStackHorizontalPosition HorizontalPositioning;
		DCL_API TStackVerticalPosition GetVerticalPositioning() const;
		DCL_API void SetVerticalPositioning(TStackVerticalPosition Value);
		__declspec(property(get = GetVerticalPositioning, put = SetVerticalPositioning)) TStackVerticalPosition VerticalPositioning;
		DCL_API TStackHorizontalPosition GetControlHorizontalPositioning(const TControl& Child) const;
		DCL_API void SetControlHorizontalPositioning(TControl& Child, TStackHorizontalPosition Value);
		DCL_API TStackVerticalPosition GetControlVerticalPositioning(const TControl& Child) const;
		DCL_API void SetControlVerticalPositioning(TControl& Child, TStackVerticalPosition Value);

	protected:
		std::optional<std::size_t> ChildInsertionIndex(TPixelPoint At, const TControl* Moving) const override
		{
			return InsertionIndex(At, Moving);
		}

		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void PrepareChildPlacement(const TControl& Child, Detail::TChildPlacement& Placement) const override;
		DCL_API std::vector<TPropertyAssignment> SaveChildPlacement(const TControl& Child) const override;
		DCL_API void RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement) override;

	private:
		friend struct Detail::TModernControlAccess;
		void Refresh();
		static const TClassDescriptor& ChildPlacement();
		TStackOrientation Orientation_ = TStackOrientation::Vertical;
		int Spacing_ = 2;
		TStackHorizontalPosition HorizontalPositioning_ = TStackHorizontalPosition::Left;
		TStackVerticalPosition VerticalPositioning_ = TStackVerticalPosition::Center;
	};
	enum class TNumberBoxMode
	{
		Integer,
		Float,
		Currency
	};
	enum class TNumberSpinPlacement
	{
		None,
		Compact,
		Inline
	};

	class TNumberBox : public TCustomEditBox
	{
		friend struct TCompiledFormWrites;

	public:
		DCL_API explicit TNumberBox(TConstructionKey);
		using TIdentityClass = TNumberBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API void Step(int Direction, bool Large = false);

		TEvent<>& GetOnChangeValue() noexcept
		{
			return OnChangeValue_;
		}

		DCL_API TNumberBoxMode GetNumberMode() const;
		DCL_API void SetMode(TNumberBoxMode Value);
		__declspec(property(get = GetNumberMode, put = SetMode)) TNumberBoxMode Mode;
		DCL_API double GetMinValue() const;
		DCL_API void SetMinValue(double Value);
		__declspec(property(get = GetMinValue, put = SetMinValue)) double MinValue;
		DCL_API double GetMaxValue() const;
		DCL_API void SetMaxValue(double Value);
		__declspec(property(get = GetMaxValue, put = SetMaxValue)) double MaxValue;
		DCL_API double GetValue() const;
		DCL_API void SetValue(double Value);
		__declspec(property(get = GetValue, put = SetValue)) double Value;
		DCL_API double GetSmallStep() const;
		DCL_API void SetSmallStep(double Value);
		__declspec(property(get = GetSmallStep, put = SetSmallStep)) double SmallStep;
		DCL_API double GetLargeStep() const;
		DCL_API void SetLargeStep(double Value);
		__declspec(property(get = GetLargeStep, put = SetLargeStep)) double LargeStep;
		DCL_API int GetDecimal() const;
		DCL_API void SetDecimal(int Value);
		__declspec(property(get = GetDecimal, put = SetDecimal)) int Decimal;
		DCL_API TNumberSpinPlacement GetSpinButtonPlacement() const;
		DCL_API void SetSpinButtonPlacement(TNumberSpinPlacement Value);
		__declspec(property(get = GetSpinButtonPlacement, put = SetSpinButtonPlacement)) TNumberSpinPlacement SpinButtonPlacement;
		DCL_API bool GetUseUpDownKeys() const;
		DCL_API void SetUseUpDownKeys(bool Value);
		__declspec(property(get = GetUseUpDownKeys, put = SetUseUpDownKeys)) bool UseUpDownKeys;
		DCL_API bool GetUseMouseWheel() const;
		DCL_API void SetUseMouseWheel(bool Value);
		__declspec(property(get = GetUseMouseWheel, put = SetUseMouseWheel)) bool UseMouseWheel;
		DCL_API bool GetAcceptExpressions() const;
		DCL_API void SetAcceptExpressions(bool Value);
		__declspec(property(get = GetAcceptExpressions, put = SetAcceptExpressions)) bool AcceptExpressions;
		DCL_API const std::wstring& GetDisplayFormat() const;
		DCL_API void SetDisplayFormat(const std::wstring& Value);
		__declspec(property(get = GetDisplayFormat, put = SetDisplayFormat)) std::wstring DisplayFormat;

	protected:
		DCL_API void CreateEditParts() override;
		DCL_API void ArrangeEditParts(RECT& Bounds, UINT Dpi) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeEditorMessage(HWND Editor, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::wstring DisplayText() const override;
		DCL_API bool CommitText(std::wstring_view Text) override;

	private:
		friend struct Detail::TEditAccess;
		friend struct Detail::TModernControlAccess;
		struct TNumberWrite;
		std::wstring EditableText() const;
		void Refresh();
		TEvent<> OnChangeValue_;
		TNumberBoxMode Mode_ = TNumberBoxMode::Integer;
		double MinValue_ = 0;
		double MaxValue_ = 0;
		double Value_ = 0;
		double SmallStep_ = 1;
		double LargeStep_ = 10;
		int Decimal_;
		TNumberSpinPlacement SpinButtonPlacement_ = TNumberSpinPlacement::None;
		bool AcceptExpressions_ = false;
		bool UseUpDownKeys_ = true;
		bool UseMouseWheel_ = false;
		int WheelResidual_ = 0;
		std::optional<double> ReadValue(std::wstring_view Text) const;
		std::wstring DisplayFormat_ = {};
	};
} // namespace Dcl
