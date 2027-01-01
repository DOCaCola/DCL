#pragma once
#include <dcl/windows_custom.hpp>
#include <dcl/list_view_data.hpp>

namespace Dcl
{
	class TCustomPopupEdit : public TCustomControl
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
		using TIdentityClass = TCustomPopupEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool Value);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API bool GetDroppedDown() const;
		DCL_API void DropDown();
		DCL_API void CloseUp(bool Accept);
		DCL_API TWinControl* GetPopupControl() const;
		DCL_API std::int64_t GetDropDownWidth() const;
		DCL_API void SetDropDownWidth(std::int64_t);
		__declspec(property(get = GetDropDownWidth, put = SetDropDownWidth)) std::int64_t DropDownWidth;
		DCL_API TEvent<>& GetOnChange() noexcept;
		DCL_API TEvent<>& GetOnDropDown() noexcept;
		DCL_API TEvent<bool>& GetOnCloseUp() noexcept;
		virtual std::wstring GetText() const = 0;

	protected:
		DCL_API explicit TCustomPopupEdit(TConstructionKey);
		DCL_API ~TCustomPopupEdit() noexcept override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API void ReleaseInteraction() override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void RefreshFace();
		DCL_API void Changed();
		virtual TWinControl& CreateContent(TForm& Form) = 0;
		virtual bool AcceptContent(TWinControl& Content) = 0;
		DCL_API virtual void ActivateContent(TWinControl& Content);
		DCL_API virtual bool Step(int Direction);
		DCL_API virtual bool Multiline() const;

	private:
		struct TPopup;
		std::shared_ptr<TPopup> Popup_;
		std::int64_t Width_ = 0;
		bool ReadOnly_ = false;
		static void ReadOnlyChanged(TComponent&);
		TEvent<> Change_, Open_;
		TEvent<bool> Close_;
	};

	class TCheckComboBox : public TCustomPopupEdit
	{
	public:
		using TIdentityClass = TCheckComboBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API explicit TCheckComboBox(TConstructionKey);
		DCL_API TStringList GetItems() const;
		DCL_API void SetItems(const TStringList&);
		DCL_API void SetChecks(const TStringList&, const TIndexSet& Checked, const TIndexSet& Disabled = {});
		DCL_API TIndexSet GetCheckedIndices() const;
		DCL_API void SetCheckedIndices(const TIndexSet&);
		DCL_API TIndexSet GetDisabledIndices() const;
		DCL_API void SetDisabledIndices(const TIndexSet&);
		DCL_API std::wstring GetText() const override;
		DCL_API void SetText(std::wstring_view);
		__declspec(property(get = GetItems, put = SetItems)) TStringList Items;
		__declspec(property(get = GetCheckedIndices, put = SetCheckedIndices)) TIndexSet CheckedIndices;
		__declspec(property(get = GetDisabledIndices, put = SetDisabledIndices)) TIndexSet DisabledIndices;
		__declspec(property(get = GetText, put = SetText)) std::wstring Text;

	private:
		struct TChecks
		{
			TStringList Items;
			TIndexSet Checked, Disabled;
			bool operator==(const TChecks&) const = default;
		} Data_;

		DCL_API TWinControl& CreateContent(TForm&) override;
		DCL_API bool AcceptContent(TWinControl&) override;
	};

	class TLookupSource
	{
	public:
		virtual ~TLookupSource() = default;
		virtual TListColumnCollection GetColumns() const = 0;
		virtual int GetRowCount() const = 0;
		virtual std::wstring GetKey(int Row) const = 0;
		virtual std::wstring GetText(int Row, int Column) const = 0;
		DCL_API virtual int FindKey(std::wstring_view Key) const;
	};

	class TLookupComboBox : public TCustomPopupEdit
	{
	public:
		using TIdentityClass = TLookupComboBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API explicit TLookupComboBox(TConstructionKey);
		DCL_API void SetSource(std::shared_ptr<const TLookupSource>);
		DCL_API std::shared_ptr<const TLookupSource> GetSource() const;
		DCL_API std::wstring GetKeyValue() const;
		DCL_API void SetKeyValue(const std::wstring&);
		DCL_API std::int64_t GetListFieldIndex() const;
		DCL_API void SetListFieldIndex(std::int64_t);
		DCL_API std::wstring GetText() const override;
		__declspec(property(get = GetKeyValue, put = SetKeyValue)) std::wstring KeyValue;
		__declspec(property(get = GetListFieldIndex, put = SetListFieldIndex)) std::int64_t ListFieldIndex;
		__declspec(property(get = GetText)) std::wstring Text;

	private:
		std::shared_ptr<const TLookupSource> Source_;
		std::wstring Key_;
		std::int64_t Field_ = 0;
		DCL_API TWinControl& CreateContent(TForm&) override;
		DCL_API void ActivateContent(TWinControl&) override;
		DCL_API bool AcceptContent(TWinControl&) override;
		DCL_API bool Step(int Direction) override;
		bool Choose(int Row);
		int CurrentRow() const;
		mutable int Row_ = -1;
	};

	class TPopupMemoEdit : public TCustomPopupEdit
	{
	public:
		using TIdentityClass = TPopupMemoEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API explicit TPopupMemoEdit(TConstructionKey);
		DCL_API std::wstring GetText() const override;
		DCL_API void SetText(const std::wstring&);
		__declspec(property(get = GetText, put = SetText)) std::wstring Text;

	private:
		std::wstring Text_;
		DCL_API TWinControl& CreateContent(TForm&) override;
		DCL_API bool AcceptContent(TWinControl&) override;
		DCL_API bool Multiline() const override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
	};
}
