#pragma once
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_actions.hpp>
#include <commctrl.h>

namespace Dcl
{
	namespace Detail
	{
		struct TEditAccess;
	}

	class TDecimal
	{
	public:
		DCL_API TDecimal(std::int64_t Coefficient = 0, unsigned Scale = 0);

		std::int64_t GetCoefficient() const noexcept
		{
			return Coefficient_;
		}

		unsigned GetScale() const noexcept
		{
			return Scale_;
		}

		DCL_API static TDecimal Parse(std::wstring_view Text);
		DCL_API std::wstring ToString() const;
		DCL_API TDecimal Rescale(unsigned Scale) const;
		bool operator==(const TDecimal&) const = default;

	private:
		std::int64_t Coefficient_;
		unsigned Scale_;
	};

	enum class TLabelPosition
	{
		Above,
		Below,
		Left,
		Right
	};

	class TCustomEditBox : public TWinControl
	{
	public:
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseUp;
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		DCL_API std::wstring GetEditText() const;
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool Value);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API TEditCharCase GetCharCase() const;
		DCL_API void SetCharCase(TEditCharCase Value);
		__declspec(property(get = GetCharCase, put = SetCharCase)) TEditCharCase CharCase;
		DCL_API std::size_t GetMaxLength() const;
		DCL_API void SetMaxLength(std::size_t Value);
		__declspec(property(get = GetMaxLength, put = SetMaxLength)) std::size_t MaxLength;
		DCL_API std::wstring_view GetTextHint() const;
		DCL_API void SetTextHint(std::wstring_view Value);
		__declspec(property(get = GetTextHint, put = SetTextHint)) std::wstring_view TextHint;
		DCL_API TEvent<>& GetOnChange() noexcept;
		using TIdentityClass = TCustomEditBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();

	protected:
		static void ProjectInput(TComponent&);
		DCL_API virtual void ApplyInputOptions(HWND Editor);
		DCL_API virtual void CreateEditParts();
		DCL_API virtual void ArrangeEditParts(RECT& Bounds, UINT Dpi);
		// The embedded EDIT receives input on its own window, separate from host notifications.
		DCL_API virtual bool NativeEditorMessage(HWND Editor, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result);
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API explicit TCustomEditBox(TConstructionKey Key);
		DCL_API ~TCustomEditBox() noexcept override;
		DCL_API void NativeHandleCreated() override;
		DCL_API void NativeHandleReleasing() override;
		DCL_API void NativeHandleDestroyed() override;
		DCL_API virtual LRESULT EditPartProcedure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam);
		DCL_API void Resize(TPixelSize) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API virtual std::wstring DisplayText() const;
		DCL_API virtual bool CommitText(std::wstring_view Text);
		DCL_API void RefreshText();
		DCL_API virtual void RefreshParts();
		DCL_API void AssignText(std::wstring_view);
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TEditAccess;
		struct TParts;
		std::unique_ptr<TParts> Parts_;
		TEvent<> OnChange_;
		bool ReadOnly_ = false;

		TEditCharCase CharCase_ = TEditCharCase::Normal;
		std::size_t MaxLength_ = 32767;
		std::wstring TextHint_;
	};

	class TMaskEdit : public TCustomEditBox
	{
	public:
		DCL_API explicit TMaskEdit(TConstructionKey Key);
		DCL_API std::wstring_view GetEditMask() const;
		DCL_API void SetEditMask(std::wstring_view Value);
		DCL_API bool GetMaskCompleted() const;
		DCL_API std::wstring_view GetText() const;
		DCL_API void SetText(std::wstring_view Value);
		__declspec(property(get = GetEditMask, put = SetEditMask)) std::wstring_view EditMask;
		__declspec(property(get = GetMaskCompleted)) bool MaskCompleted;
		__declspec(property(get = GetText, put = SetText)) std::wstring_view Text;
		using TIdentityClass = TMaskEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void ApplyInputOptions(HWND Editor) override;
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeEditorMessage(HWND Editor, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API ~TMaskEdit() noexcept override;
		DCL_API bool CommitText(std::wstring_view Text) override;
		DCL_API std::wstring DisplayText() const override;

	private:
		friend struct Detail::TEditAccess;
		std::wstring FormatText(std::wstring_view) const;
		struct TMask;
		std::unique_ptr<TMask> Mask_;
	};

	struct TIPAddressRange
	{
		int Minimum = 0;
		int Maximum = 255;
		bool operator==(const TIPAddressRange&) const = default;
	};

	class TIPAddress : public TWinControl
	{
		friend struct TCompiledFormWrites;

	protected:
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

	public:
		DCL_API explicit TIPAddress(TConstructionKey Key);
		DCL_API std::wstring GetAddress() const;
		DCL_API void SetAddress(std::wstring_view Value);
		__declspec(property(get = GetAddress, put = SetAddress)) std::wstring Address;
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool Value);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API int GetFilledFieldCount() const;
		__declspec(property(get = GetFilledFieldCount)) int FilledFieldCount;
		DCL_API TIPAddressRange GetFieldRange(std::size_t Index) const;
		DCL_API void SetFieldRange(std::size_t Index, TIPAddressRange Range);
		DCL_API TEvent<>& GetOnChange() noexcept;
		using TIdentityClass = TIPAddress;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void NativeHandleCreated() override;

	private:
		friend struct Detail::TEditAccess;

		struct TSettings
		{
			std::array<int, 4> Fields{ -1, -1, -1, -1 };
			std::array<TIPAddressRange, 4> Ranges{};
			bool operator==(const TSettings&) const = default;
		} Settings_;

		static void Project(TComponent& Target);
		static void ProjectReadOnly(TComponent& Target);
		void ReadEdits();
		void FieldChanged(NMIPADDRESS& Change);
		static void Validate(const TSettings& Value);
		static TSettings ReadSettings(std::span<const TPropertyValue> Values);
		template<std::size_t Index, bool Maximum>
		static TPropertyDescriptor RangeLimit(const char* Name);
		TEvent<> OnChange_;
		bool Projecting_ = false;
		bool ReadOnly_ = false;
	};

	class THotKey : public TWinControl
	{
	public:
		DCL_API explicit THotKey(TConstructionKey Key);
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseUp;
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		DCL_API std::optional<TShortcut> GetHotKey() const;
		DCL_API void SetHotKey(std::optional<TShortcut> Value);
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool Value);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API int GetInvalidKeys() const;
		DCL_API void SetInvalidKeys(int Value);
		DCL_API int GetModifiers() const;
		DCL_API void SetModifiers(int Value);
		__declspec(property(get = GetHotKey, put = SetHotKey)) std::optional<TShortcut> HotKey;
		__declspec(property(get = GetInvalidKeys, put = SetInvalidKeys)) int InvalidKeys;
		__declspec(property(get = GetModifiers, put = SetModifiers)) int Modifiers;
		DCL_API TEvent<>& GetOnChange() noexcept;
		using TIdentityClass = THotKey;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		~THotKey() noexcept override = default;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TEditAccess;
		friend struct TCompiledFormReads;
		std::wstring GetHotKeyText() const;
		void SetHotKeyText(std::wstring_view);
		void SetPackedHotKey(int Value);
		void ReadOnlyChanged();
		int HotKey_ = MAKEWORD('A', HOTKEYF_ALT), InvalidKeys_ = HKCOMB_NONE | HKCOMB_S, Modifiers_ = HOTKEYF_ALT;
		bool ReadOnly_ = false;
		TEvent<> OnChange_;
	};

	class TLabeledEdit : public TMaskEdit
	{
	public:
		DCL_API explicit TLabeledEdit(TConstructionKey Key);
		DCL_API std::wstring_view GetLabelCaption() const;
		DCL_API void SetLabelCaption(std::wstring_view Value);
		DCL_API TLabelPosition GetLabelPosition() const;
		DCL_API void SetLabelPosition(TLabelPosition Value);
		DCL_API int GetLabelSpacing() const;
		DCL_API void SetLabelSpacing(int Value);
		__declspec(property(get = GetLabelCaption, put = SetLabelCaption)) std::wstring_view LabelCaption;
		__declspec(property(get = GetLabelPosition, put = SetLabelPosition)) TLabelPosition LabelPosition;
		__declspec(property(get = GetLabelSpacing, put = SetLabelSpacing)) int LabelSpacing;
		using TIdentityClass = TLabeledEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void CreateEditParts() override;
		DCL_API void ArrangeEditParts(RECT& Bounds, UINT Dpi) override;
		~TLabeledEdit() noexcept override = default;

	private:
		friend struct Detail::TEditAccess;
		std::wstring LabelCaption_ = L"Label";
		TLabelPosition Position_ = TLabelPosition::Above;
		int Spacing_ = 3;
	};

	enum class TPathKind
	{
		File,
		Folder
	};

	enum class TAutoCompleteMode
	{
		None,
		Suggest,
		Append,
		SuggestAppend
	};

	class TPathEdit : public TCustomEditBox
	{
	public:
		DCL_API explicit TPathEdit(TConstructionKey Key);
		DCL_API std::wstring_view GetText() const;
		DCL_API void SetText(std::wstring_view Value);
		DCL_API TPathKind GetPathKind() const;
		DCL_API void SetPathKind(TPathKind Value);
		DCL_API TAutoCompleteMode GetAutoCompleteMode() const;
		DCL_API void SetAutoCompleteMode(TAutoCompleteMode Value);
		DCL_API std::wstring_view GetDialogTitle() const;
		DCL_API void SetDialogTitle(std::wstring_view Value);
		DCL_API bool Browse();
		__declspec(property(get = GetText, put = SetText)) std::wstring_view Text;
		__declspec(property(get = GetPathKind, put = SetPathKind)) TPathKind PathKind;
		__declspec(property(get = GetAutoCompleteMode, put = SetAutoCompleteMode)) TAutoCompleteMode AutoCompleteMode;
		__declspec(property(get = GetDialogTitle, put = SetDialogTitle)) std::wstring_view DialogTitle;
		using TIdentityClass = TPathEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API ~TPathEdit() noexcept override;
		DCL_API virtual std::optional<std::wstring> PickPath();
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API void CreateEditParts() override;
		DCL_API void ArrangeEditParts(RECT& Bounds, UINT Dpi) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API void NativeHandleDestroyed() override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API bool NativeEditorMessage(HWND, UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TEditAccess;
		struct TCompletion;
		std::unique_ptr<TCompletion> Completion_;
		TPathKind Kind_ = TPathKind::File;
		TAutoCompleteMode Mode_ = TAutoCompleteMode::Suggest;
		std::wstring DialogTitle_;
		void UpdateCompletion();
	};

	class TButtonedEdit : public TCustomEditBox
	{
	public:
		DCL_API explicit TButtonedEdit(TConstructionKey Key);
		DCL_API std::wstring_view GetText() const;
		DCL_API void SetText(std::wstring_view Value);
		DCL_API bool GetLeftButtonVisible() const;
		DCL_API void SetLeftButtonVisible(bool Value);
		DCL_API bool GetRightButtonVisible() const;
		DCL_API void SetRightButtonVisible(bool Value);
		DCL_API std::wstring_view GetLeftButtonCaption() const;
		DCL_API void SetLeftButtonCaption(std::wstring_view Value);
		DCL_API std::wstring_view GetRightButtonCaption() const;
		DCL_API void SetRightButtonCaption(std::wstring_view Value);
		DCL_API bool GetLeftButtonEnabled() const;
		DCL_API void SetLeftButtonEnabled(bool Value);
		__declspec(property(get = GetLeftButtonEnabled, put = SetLeftButtonEnabled)) bool LeftButtonEnabled;
		DCL_API int GetLeftButtonImageIndex() const;
		DCL_API void SetLeftButtonImageIndex(int Value);
		__declspec(property(get = GetLeftButtonImageIndex, put = SetLeftButtonImageIndex)) int LeftButtonImageIndex;
		DCL_API TComponentRef<TContextMenu> GetLeftButtonDropDownMenu() const;
		DCL_API void SetLeftButtonDropDownMenu(TComponentRef<TContextMenu> Value);
		__declspec(property(get = GetLeftButtonDropDownMenu, put = SetLeftButtonDropDownMenu)) TComponentRef<TContextMenu> LeftButtonDropDownMenu;
		DCL_API bool GetRightButtonEnabled() const;
		DCL_API void SetRightButtonEnabled(bool Value);
		__declspec(property(get = GetRightButtonEnabled, put = SetRightButtonEnabled)) bool RightButtonEnabled;
		DCL_API int GetRightButtonImageIndex() const;
		DCL_API void SetRightButtonImageIndex(int Value);
		__declspec(property(get = GetRightButtonImageIndex, put = SetRightButtonImageIndex)) int RightButtonImageIndex;
		DCL_API TComponentRef<TContextMenu> GetRightButtonDropDownMenu() const;
		DCL_API void SetRightButtonDropDownMenu(TComponentRef<TContextMenu> Value);
		__declspec(property(get = GetRightButtonDropDownMenu, put = SetRightButtonDropDownMenu)) TComponentRef<TContextMenu> RightButtonDropDownMenu;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API TEvent<>& GetOnLeftButtonClick() noexcept;
		DCL_API TEvent<>& GetOnRightButtonClick() noexcept;
		__declspec(property(get = GetText, put = SetText)) std::wstring_view Text;
		__declspec(property(get = GetLeftButtonVisible, put = SetLeftButtonVisible)) bool LeftButtonVisible;
		__declspec(property(get = GetRightButtonVisible, put = SetRightButtonVisible)) bool RightButtonVisible;
		__declspec(property(get = GetLeftButtonCaption, put = SetLeftButtonCaption)) std::wstring_view LeftButtonCaption;
		__declspec(property(get = GetRightButtonCaption, put = SetRightButtonCaption)) std::wstring_view RightButtonCaption;
		using TIdentityClass = TButtonedEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API void CreateEditParts() override;
		DCL_API void ArrangeEditParts(RECT& Bounds, UINT Dpi) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::span<const TComponentRef<TContextMenu>> DropDownMenus() const override;
		DCL_API LRESULT EditPartProcedure(HWND, UINT, WPARAM, LPARAM) override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		~TButtonedEdit() noexcept override = default;

	private:
		friend struct Detail::TEditAccess;
		bool LeftEnabled_ = true, RightEnabled_ = true;
		int LeftImageIndex_ = -1, RightImageIndex_ = -1;
		std::array<TComponentRef<TContextMenu>, 2> Menus_;
		TComponentRef<TImageList> Images_;
		void PressButton(int Side);
		static void RefreshImages(TButtonedEdit&);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareImages(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		bool LeftVisible_ = false, RightVisible_ = false;
		std::wstring LeftCaption_ = L"…", RightCaption_ = L"…";
		TEvent<> OnLeft_, OnRight_;
	};

	class TNumericUpDown : public TCustomEditBox
	{
	public:
		DCL_API explicit TNumericUpDown(TConstructionKey Key);
		DCL_API unsigned GetDecimalPlaces() const;
		DCL_API void SetDecimalPlaces(unsigned Value);
		DCL_API bool GetThousandsSeparator() const;
		DCL_API void SetThousandsSeparator(bool Value);
		__declspec(property(get = GetThousandsSeparator, put = SetThousandsSeparator)) bool ThousandsSeparator;
		DCL_API TEvent<>& GetOnValueChanged() noexcept;
		DCL_API TDecimal GetMinimum() const;
		DCL_API void SetMinimum(TDecimal Value);
		DCL_API TDecimal GetMaximum() const;
		DCL_API void SetMaximum(TDecimal Value);
		DCL_API TDecimal GetIncrement() const;
		DCL_API void SetIncrement(TDecimal Value);
		DCL_API TDecimal GetValue() const;
		DCL_API void SetValue(TDecimal Value);
		DCL_API void SetRange(TDecimal Minimum, TDecimal Maximum, TDecimal Value);
		DCL_API void Step(int Direction);
		__declspec(property(get = GetDecimalPlaces, put = SetDecimalPlaces)) unsigned DecimalPlaces;
		__declspec(property(get = GetMinimum, put = SetMinimum)) TDecimal Minimum;
		__declspec(property(get = GetMaximum, put = SetMaximum)) TDecimal Maximum;
		__declspec(property(get = GetIncrement, put = SetIncrement)) TDecimal Increment;
		__declspec(property(get = GetValue, put = SetValue)) TDecimal Value;
		using TIdentityClass = TNumericUpDown;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void CreateEditParts() override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeEditorMessage(HWND Editor, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		~TNumericUpDown() noexcept override = default;
		DCL_API std::wstring DisplayText() const override;
		DCL_API bool CommitText(std::wstring_view Text) override;

	private:
		friend struct Detail::TEditAccess;
		TEvent<> OnValueChanged_;
		unsigned Scale_ = 0;
		std::int64_t Min_ = 0, Max_ = 100, Increment_ = 1, Value_ = 0;
		bool ThousandsSeparator_ = false;
	};

	class TDomainUpDown : public TCustomEditBox
	{
	public:
		DCL_API explicit TDomainUpDown(TConstructionKey Key);
		DCL_API const TStringList& GetItems() const;
		DCL_API void SetItems(const TStringList& Value);
		DCL_API int GetItemIndex() const;
		DCL_API void SetItemIndex(int Value);
		DCL_API bool GetWrap() const;
		DCL_API void SetWrap(bool Value);
		DCL_API void Step(int Direction);
		__declspec(property(get = GetItems, put = SetItems)) TStringList Items;
		__declspec(property(get = GetItemIndex, put = SetItemIndex)) int ItemIndex;
		__declspec(property(get = GetWrap, put = SetWrap)) bool Wrap;
		using TIdentityClass = TDomainUpDown;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void CreateEditParts() override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeEditorMessage(HWND Editor, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		~TDomainUpDown() noexcept override = default;
		DCL_API std::wstring DisplayText() const override;
		DCL_API bool CommitText(std::wstring_view Text) override;

	private:
		friend struct Detail::TEditAccess;
		int FindPrefix(std::wstring_view Text, int Start) const;
		TStringList Items_;
		int Index_ = -1;
		bool Wrap_ = false;
	};
} // namespace Dcl
