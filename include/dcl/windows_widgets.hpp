#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <optional>

namespace Dcl
{
	enum class TEditCharCase
	{
		Normal,
		UpperCase,
		LowerCase
	};

	enum class TTextEditStatus
	{
		Ready,
		Composing,
		Invalid,
		InputLimited
	};

	struct TTextSelection
	{
		std::size_t Start = 0, End = 0;
		bool operator==(const TTextSelection&) const = default;
	};

	class TTextEdit : public TWinControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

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
		DCL_API explicit TTextEdit(TConstructionKey Key);
		DCL_API TEditCharCase GetCharCase() const;
		DCL_API void SetCharCase(TEditCharCase Value);
		__declspec(property(get = GetCharCase, put = SetCharCase)) TEditCharCase CharCase;
		DCL_API std::wstring_view GetTextHint() const;
		DCL_API void SetTextHint(std::wstring_view Value);
		__declspec(property(get = GetTextHint, put = SetTextHint)) std::wstring_view TextHint;
		DCL_API std::size_t GetMaxLength() const;
		DCL_API void SetMaxLength(std::size_t Value);
		__declspec(property(get = GetMaxLength, put = SetMaxLength)) std::size_t MaxLength;
		DCL_API std::wstring_view GetText() const;
		DCL_API void SetText(std::wstring_view Text);
		__declspec(property(get = GetText, put = SetText)) std::wstring_view Text;
		DCL_API bool GetMultiline() const;
		DCL_API void SetMultiline(bool Value);
		__declspec(property(get = GetMultiline, put = SetMultiline)) bool Multiline;
		DCL_API wchar_t GetPasswordChar() const;
		DCL_API void SetPasswordChar(wchar_t Value);
		__declspec(property(get = GetPasswordChar, put = SetPasswordChar)) wchar_t PasswordChar;
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool Value);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API bool GetWordWrap() const;
		DCL_API void SetWordWrap(bool Value);
		__declspec(property(get = GetWordWrap, put = SetWordWrap)) bool WordWrap;
		DCL_API bool GetHorizontalScroll() const;
		DCL_API void SetHorizontalScroll(bool Value);
		__declspec(property(get = GetHorizontalScroll, put = SetHorizontalScroll)) bool HorizontalScroll;
		DCL_API bool GetVerticalScroll() const;
		DCL_API void SetVerticalScroll(bool Value);
		__declspec(property(get = GetVerticalScroll, put = SetVerticalScroll)) bool VerticalScroll;
		DCL_API bool GetAutoHideVerticalScroll() const;
		DCL_API void SetAutoHideVerticalScroll(bool Value);
		__declspec(property(get = GetAutoHideVerticalScroll, put = SetAutoHideVerticalScroll)) bool AutoHideVerticalScroll;
		DCL_API bool GetBorder() const;
		DCL_API void SetBorder(bool Value);
		__declspec(property(get = GetBorder, put = SetBorder)) bool Border;
		DCL_API std::wstring GetEditText() const;
		DCL_API TTextEditStatus GetEditStatus() const;
		DCL_API bool IsEditModified() const;
		DCL_API TTextSelection GetSelection() const;
		DCL_API void SetSelection(TTextSelection Selection);
		DCL_API void SelectAll();
		DCL_API void RequestAccept();
		DCL_API void CancelEdit();
		DCL_API TEvent<>& GetOnEditChange() noexcept;
		DCL_API TEvent<>& GetOnAccept() noexcept;
		DCL_API TEvent<>& GetOnCancel() noexcept;
		using TIdentityClass = TTextEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		~TTextEdit() noexcept override = default;
		DCL_API const wchar_t* NativeCreationText() const override;

	private:
		DCL_API void WriteLocalCaption(std::wstring_view) override;
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
		friend struct Detail::TWidgetAccess;
		DCL_API void SizeNativeIntrinsic() override;
		DCL_API void ProjectNativeIntrinsic() override;
		DCL_API bool NativeIntrinsicLayoutActive() const override;
		DCL_API bool NativeIntrinsicClientDependent() const override;
		bool Multiline_ = false, ReadOnly_ = false, VerticalScroll_ = false, Border_ = true, AutoHideVerticalScroll_ = false;
		bool WordWrap_ = true, HorizontalScroll_ = false;
		static void ProjectInput(TComponent&);
		TEditCharCase CharCase_ = TEditCharCase::Normal;
		std::wstring TextHint_;
		std::size_t MaxLength_ = 32767;
		TEvent<> OnEditChange_, OnAccept_, OnCancel_;
	};
	enum class TSelectionMode
	{
		None,
		One,
		MultiSimple,
		MultiExtended
	};

	class TListBox : public TWinControl
	{
	public:
		TBorderStyle GetBorderStyle() const
		{
			return GetClientBorderStyle();
		}

		void SetBorderStyle(TBorderStyle Value)
		{
			SetClientBorderStyle(Value);
		}

		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TBorderStyle BorderStyle;
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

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
		DCL_API explicit TListBox(TConstructionKey Key);
		DCL_API int GetHorizontalExtent() const;
		DCL_API void SetHorizontalExtent(int Value);
		__declspec(property(get = GetHorizontalExtent, put = SetHorizontalExtent)) int HorizontalExtent;
		DCL_API TSelectionMode GetSelectionMode() const;
		DCL_API void SetSelectionMode(TSelectionMode Value);
		__declspec(property(get = GetSelectionMode, put = SetSelectionMode)) TSelectionMode SelectionMode;
		DCL_API TIndexSet GetSelectedIndices() const;
		DCL_API void SetSelectedIndices(const TIndexSet& Values);
		DCL_API std::size_t GetSelectedCount() const;
		DCL_API bool IsSelected(std::size_t Index) const;
		DCL_API void SetSelected(std::size_t Index, bool Value);
		DCL_API TIndexSet GetCurrentIndices() const;
		DCL_API std::size_t GetCurrentSelectedCount() const;
		DCL_API bool IsCurrentSelected(std::size_t Index) const;
		DCL_API virtual void SetItems(std::span<const std::wstring_view> Labels, const TIndexSet& Selection);
		DCL_API TStringList GetItems() const;
		DCL_API void SetItems(std::span<const std::wstring_view> Labels, std::optional<std::size_t> Selection = std::nullopt);
		DCL_API std::size_t GetItemCount() const;
		DCL_API std::wstring_view GetItem(std::size_t Index) const;
		DCL_API std::optional<std::size_t> GetSelectedIndex() const;
		DCL_API std::optional<std::size_t> GetCurrentIndex() const;
		DCL_API void SetSelectedIndex(std::optional<std::size_t> Index);
		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		using TIdentityClass = TListBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		virtual void SelectionChanged()
		{
		}

		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API void PresentationChanged(const TPresentationChange& Change) override;
		~TListBox() noexcept override = default;

	private:
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
		friend struct Detail::TWidgetAccess;
		static void ProjectHorizontalExtent(TComponent& Owner);
		int HorizontalExtent_ = 0;
		TStringList Items_, NativeItems_;
		TIndexSet SelectedIndices_;
		TSelectionMode SelectionMode_ = TSelectionMode::One;
		HWND RowsWindow_ = nullptr;
		TEvent<> OnSelectionChange_;
	};
}

namespace Dcl
{
	namespace Detail
	{
		struct TComboState;
		struct TComboAccessibilityAccess;

		struct TComboDropDown
		{
			explicit TComboDropDown(TWinControl& Owner)
				: DropDown(Owner)
				, CloseUp(Owner)
			{
			}

			TEvent<> DropDown;
			TEvent<bool> CloseUp;
			HWND Window = nullptr;
			bool Accepted = false;

			bool Notify(TWinControl& Owner, UINT Code);
			void Show(TWinControl& Owner, HWND Combo, bool Value);
		};
	}

	enum class TComboBoxStyle
	{
		DropDownList,
		DropDown
	};
	enum class TComboDropDownSizing
	{
		Rows,
		Height
	};

	// Geometry authors position and width in logical units. Closed height is intrinsic
	// to the native style/font/DPI and is available through GetNativeBounds.
	// The list extent is configured separately.
	class TComboBox : public TWinControl
	{
	public:
		DCL_API int GetDropDownWidth() const;
		DCL_API void SetDropDownWidth(int Value);
		__declspec(property(get = GetDropDownWidth, put = SetDropDownWidth)) int DropDownWidth;
		DCL_API int GetMaxLength() const;
		DCL_API void SetMaxLength(int Value);
		__declspec(property(get = GetMaxLength, put = SetMaxLength)) int MaxLength;
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TComboBox(TConstructionKey Key);
		DCL_API TComboBoxStyle GetStyle() const;
		DCL_API void SetStyle(TComboBoxStyle Value);
		__declspec(property(get = GetStyle, put = SetStyle)) TComboBoxStyle Style;
		DCL_API TStringList GetItems() const;
		DCL_API void SetItems(std::span<const std::wstring_view> Labels, std::optional<std::size_t> Selection = std::nullopt);
		DCL_API std::size_t GetItemCount() const;
		DCL_API std::wstring_view GetItem(std::size_t Index) const;
		DCL_API std::optional<std::size_t> GetSelectedIndex() const;
		DCL_API std::optional<std::size_t> GetCurrentIndex() const;
		DCL_API void SetSelectedIndex(std::optional<std::size_t> Index);
		DCL_API std::wstring_view GetText() const;
		DCL_API void SetText(std::wstring_view Value);
		DCL_API std::wstring GetEditText() const;
		DCL_API TTextEditStatus GetEditStatus() const;
		DCL_API TTextSelection GetEditSelection() const;
		DCL_API void SetEditSelection(TTextSelection Value);
		DCL_API bool GetAutoComplete() const;
		DCL_API void SetAutoComplete(bool Value);
		__declspec(property(get = GetAutoComplete, put = SetAutoComplete)) bool AutoComplete;
		DCL_API int GetAutoCompleteDelay() const;
		DCL_API void SetAutoCompleteDelay(int Value);
		__declspec(property(get = GetAutoCompleteDelay, put = SetAutoCompleteDelay)) int AutoCompleteDelay;
		DCL_API int GetDropDownHeight() const;
		DCL_API void SetDropDownHeight(int Value);
		DCL_API int GetDropDownCount() const;
		DCL_API void SetDropDownCount(int Value);
		__declspec(property(get = GetDropDownCount, put = SetDropDownCount)) int DropDownCount;
		DCL_API TComboDropDownSizing GetDropDownSizing() const;
		DCL_API void SetDropDownSizing(TComboDropDownSizing Value);
		__declspec(property(get = GetDropDownSizing, put = SetDropDownSizing)) TComboDropDownSizing DropDownSizing;

		TEvent<>& GetOnDropDown() noexcept
		{
			return DropDown_.DropDown;
		}

		TEvent<bool>& GetOnCloseUp() noexcept
		{
			return DropDown_.CloseUp;
		}

		DCL_API bool GetDroppedDown() const;
		DCL_API void SetDroppedDown(bool Value);
		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		DCL_API TEvent<>& GetOnEditChange() noexcept;
		using TIdentityClass = TComboBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		virtual void SelectionChanged()
		{
		}

		bool ExactNativeHeight() const override
		{
			return true;
		}

		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API ~TComboBox() noexcept override;
		DCL_API void Resize(TPixelSize ClientSize) override;
		DCL_API TPixelSize GetContentMinimumPixelSize() const override;
		DCL_API void ValidateAlign(TAlign) const override;

	private:
		int DropDownWidth_ = 0;
		static void ProjectDropDownWidth(TComponent& Owner);
		int MaxLength_ = 0;
		static void ProjectMaxLength(TComponent& Owner);
		DCL_API bool NativeSetFont(WPARAM WParam, LPARAM LParam, LRESULT& Result, const Detail::TNativeFontDelivery& Delivery) override;
		DCL_API void WriteLocalCaption(std::wstring_view) override;
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
		friend struct Detail::TCollectionAccess;
		friend struct Detail::TComboAccessibilityAccess;
		DCL_API void ApplyNativeContentColors(const Detail::TNativeContentColors&) override;
		TComboBoxStyle Style_ = TComboBoxStyle::DropDownList;
		std::shared_ptr<Detail::TComboState> Combo_;
		Detail::TComboDropDown DropDown_;
		TEvent<> OnSelectionChange_, OnEditChange_;
	};
}
