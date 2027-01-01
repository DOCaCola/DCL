#pragma once
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_graphics.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TCheckAccess;
		struct TRadioGroupState;
	}
	class TImageList;

	namespace Detail
	{
		struct TBitButtonAccess;
		struct TButtonContent;
	}
	enum class TButtonLayout
	{
		Left,
		Right,
		Top,
		Bottom
	};
	enum class TBitButtonKind
	{
		Custom,
		OK,
		Cancel,
		Help,
		Yes,
		No,
		Close,
		Abort,
		Retry,
		Ignore,
		All
	};

	class TBitBtn : public TButton
	{
	public:
		DCL_API explicit TBitBtn(TConstructionKey Key);
		DCL_API TBitButtonKind GetKind() const;
		DCL_API void SetKind(TBitButtonKind Value);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		DCL_API TButtonLayout GetLayout() const;
		DCL_API void SetLayout(TButtonLayout Value);
		DCL_API int GetMargin() const;
		DCL_API void SetMargin(int Value);
		DCL_API int GetSpacing() const;
		DCL_API void SetSpacing(int Value);
		using TIdentityClass = TBitBtn;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetKind, put = SetKind)) TBitButtonKind Kind;
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;
		__declspec(property(get = GetLayout, put = SetLayout)) TButtonLayout Layout;
		__declspec(property(get = GetMargin, put = SetMargin)) int Margin;
		__declspec(property(get = GetSpacing, put = SetSpacing)) int Spacing;

	protected:
		DCL_API void FinishButtonClick(TForm& Form, bool Modal) override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API const std::wstring& EffectiveCaption() const override;

	private:
		friend struct Detail::TBitButtonAccess;
		friend struct Detail::TButtonContent;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		TBitButtonKind Kind_ = TBitButtonKind::Custom;
		std::shared_ptr<Detail::TButtonContent> Content_;
		std::wstring StockCaption_;
	};

	namespace Detail
	{
		struct TSpeedButtonState;
	}

	class TSpeedButton : public TGraphicControl
	{
	public:
		DCL_API explicit TSpeedButton(TConstructionKey Key);
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseUp;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		DCL_API TButtonLayout GetLayout() const;
		DCL_API void SetLayout(TButtonLayout Value);
		DCL_API int GetMargin() const;
		DCL_API void SetMargin(int Value);
		DCL_API int GetSpacing() const;
		DCL_API void SetSpacing(int Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;
		__declspec(property(get = GetLayout, put = SetLayout)) TButtonLayout Layout;
		__declspec(property(get = GetMargin, put = SetMargin)) int Margin;
		__declspec(property(get = GetSpacing, put = SetSpacing)) int Spacing;
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction> Value);
		DCL_API std::wstring_view GetHint() const override;
		DCL_API void SetHint(std::wstring_view Value) override;
		DCL_API void SetLocalHint(std::wstring_view Value) override;
		DCL_API bool GetFlat() const;
		DCL_API void SetFlat(bool Value);
		DCL_API int GetGroupIndex() const;
		DCL_API void SetGroupIndex(int Value);
		DCL_API bool GetDown() const;
		DCL_API void SetDown(bool Value);
		DCL_API bool GetLocalDown() const;
		DCL_API void SetLocalDown(bool Value);
		DCL_API bool GetAllowAllUp() const;
		DCL_API void SetAllowAllUp(bool Value);
		DCL_API TEvent<>& GetOnChange() noexcept;
		using TIdentityClass = TSpeedButton;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetAction, put = SetAction)) TComponentRef<TAction> Action;
		using TControl::Hint;
		__declspec(property(get = GetFlat, put = SetFlat)) bool Flat;
		__declspec(property(get = GetGroupIndex, put = SetGroupIndex)) int GroupIndex;
		__declspec(property(get = GetDown, put = SetDown)) bool Down;
		__declspec(property(get = GetAllowAllUp, put = SetAllowAllUp)) bool AllowAllUp;

	protected:
		void PointerStateChanged() override
		{
			Invalidate();
		}

		DCL_API void DispatchInputClick(const Detail::TControlInputFrame& Input) override;
		DCL_API void Paint(TPaintCanvas&) override;
		DCL_API const std::wstring& EffectiveCaption() const override;
		DCL_API bool EffectiveEnabled() const override;
		DCL_API bool HasActionPresentation() const override;
		DCL_API void ValidateVisualParent(TWinControl*) const override;
		DCL_API void PrepareControlDisposal() noexcept override;

	private:
		friend struct Detail::TButtonContent;
		friend struct Detail::TSpeedButtonState;
		friend struct Detail::TGraphicAccess;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		std::shared_ptr<Detail::TButtonContent> Content_;
		std::shared_ptr<Detail::TSpeedButtonState> Speed_;
	};
	enum class TCheckBoxState
	{
		Unchecked,
		Checked,
		Grayed
	};

	class TRadioButton;

	namespace Detail
	{
		struct TButtonCheckState
		{
			TCheckBoxState State = TCheckBoxState::Unchecked;
			bool AllowGrayed = false, AutoCheck = true;
			TRadioButton* Radio;
			TEvent<> Change;

			explicit TButtonCheckState(TButtonControl& Owner, TRadioButton* Member = nullptr)
				: Radio(Member)
				, Change(Owner)
			{
			}
		};
	}

	class TCheckBox : public TButtonControl
	{
	public:
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TCheckBox(TConstructionKey);
		DCL_API TCheckBoxState GetState() const;
		DCL_API void SetState(TCheckBoxState);
		DCL_API TCheckBoxState GetLocalState() const;
		DCL_API void SetLocalState(TCheckBoxState);
		DCL_API bool GetChecked() const;
		DCL_API void SetChecked(bool);
		DCL_API bool GetAllowGrayed() const;
		DCL_API void SetAllowGrayed(bool);
		DCL_API bool GetAutoCheck() const;
		DCL_API void SetAutoCheck(bool);
		DCL_API TEvent<>& GetOnChange() noexcept;
		using TIdentityClass = TCheckBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetState, put = SetState)) TCheckBoxState State;
		__declspec(property(get = GetChecked, put = SetChecked)) bool Checked;
		__declspec(property(get = GetAllowGrayed, put = SetAllowGrayed)) bool AllowGrayed;
		__declspec(property(get = GetAutoCheck, put = SetAutoCheck)) bool AutoCheck;

	protected:
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	private:
		DCL_API DWORD NativeButtonType() const override;
		friend struct Detail::TCheckAccess;

		Detail::TButtonCheckState* ButtonCheck() noexcept override
		{
			return &Check_;
		}

		const Detail::TButtonCheckState* ButtonCheck() const noexcept override
		{
			return &Check_;
		}

		Detail::TButtonCheckState Check_;
	};

	class TToggleBox : public TCheckBox
	{
	public:
		DCL_API explicit TToggleBox(TConstructionKey Key);
		using TIdentityClass = TToggleBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		DCL_API DWORD NativeButtonType() const override;
	};

	class TRadioButton : public TButtonControl
	{
	public:
		using Dcl::TControl::GetOnDblClick;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TRadioButton(TConstructionKey);
		DCL_API bool GetChecked() const;
		DCL_API void SetChecked(bool);
		DCL_API bool GetLocalChecked() const;
		DCL_API void SetLocalChecked(bool);
		DCL_API bool GetAutoCheck() const;
		DCL_API void SetAutoCheck(bool);
		DCL_API TEvent<>& GetOnChange() noexcept;
		using TIdentityClass = TRadioButton;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetChecked, put = SetChecked)) bool Checked;
		__declspec(property(get = GetAutoCheck, put = SetAutoCheck)) bool AutoCheck;

	protected:
		DCL_API bool RefreshTabGroup(TWinControl* Parent) const override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	private:
		DCL_API DWORD NativeButtonType() const override;
		friend struct Detail::TCheckAccess;

		Detail::TButtonCheckState* ButtonCheck() noexcept override
		{
			return &Check_;
		}

		const Detail::TButtonCheckState* ButtonCheck() const noexcept override
		{
			return &Check_;
		}

		Detail::TButtonCheckState Check_;
	};

	class TGroupBox : public TWinControl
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
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TGroupBox(TConstructionKey);
		using TIdentityClass = TGroupBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API RECT ContentInsets() const override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API TGroupBox(TConstructionKey, TNativeKind);
		DCL_API bool EraseNativeContentBackground(HDC Dc) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;

	private:
		DCL_API bool NativeSetFont(WPARAM WParam, LPARAM LParam, LRESULT& Result, const Detail::TNativeFontDelivery& Delivery) override;
		DCL_API wchar_t CaptionMnemonic() const override;
		DCL_API TComponentRef<TWinControl> MnemonicTarget(std::span<const TComponentRef<TWinControl>>) const override;
		DCL_API void ExecuteMnemonic(TWinControl&) override;
	};

	class TRadioGroup : public TGroupBox
	{
	public:
		DCL_API explicit TRadioGroup(TConstructionKey);
		DCL_API TStringList GetItems() const;
		DCL_API void SetItems(std::span<const std::wstring_view>, std::optional<std::size_t> Index = std::nullopt);
		DCL_API std::optional<std::size_t> GetItemIndex() const;
		DCL_API void SetItemIndex(std::optional<std::size_t>);
		DCL_API int GetColumns() const;
		DCL_API void SetColumns(int);
		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		DCL_API TEvent<>& GetOnClick() noexcept;
		using TIdentityClass = TRadioGroup;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetItemIndex, put = SetItemIndex)) std::optional<std::size_t> ItemIndex;
		__declspec(property(get = GetColumns, put = SetColumns)) int Columns;

	protected:
		DCL_API std::shared_ptr<Detail::TRadioGroupState> ChoiceItems() const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TCheckAccess;
		DCL_API void SizeNativeIntrinsic() override;
		DCL_API void ProjectNativeIntrinsic() override;
		DCL_API bool NativeIntrinsicLayoutActive() const override;
		DCL_API bool NativeIntrinsicClientDependent() const override;
		std::shared_ptr<Detail::TRadioGroupState> Group_;
		TEvent<> OnSelectionChange_;
	};
}
