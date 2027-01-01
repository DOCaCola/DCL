#pragma once
#include <dcl/windows_images.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/combo_ex_items.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TPickerAccess;
	}

	class TCustomColorList : public TWinControl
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
		DCL_API TColorValue GetSelected() const;
		DCL_API void SetSelected(const TColorValue&);
		__declspec(property(get = GetSelected, put = SetSelected)) TColorValue Selected;
		DCL_API bool GetStandardColors() const;
		DCL_API bool GetExtendedColors() const;
		DCL_API bool GetSystemColors() const;
		DCL_API bool GetShowCustomColor() const;
		DCL_API void SetStandardColors(bool);
		DCL_API void SetExtendedColors(bool);
		DCL_API void SetSystemColors(bool);
		DCL_API void SetShowCustomColor(bool);
		__declspec(property(get = GetStandardColors, put = SetStandardColors)) bool StandardColors;
		__declspec(property(get = GetExtendedColors, put = SetExtendedColors)) bool ExtendedColors;
		__declspec(property(get = GetSystemColors, put = SetSystemColors)) bool SystemColors;
		__declspec(property(get = GetShowCustomColor, put = SetShowCustomColor)) bool ShowCustomColor;
		DCL_API const TStringList& GetCustomColors() const;
		DCL_API void SetCustomColors(const TStringList&);
		__declspec(property(get = GetCustomColors, put = SetCustomColors)) TStringList CustomColors;
		DCL_API std::size_t GetColorCount() const;
		DCL_API TColorValue GetColor(std::size_t) const;
		DCL_API std::wstring_view GetColorName(std::size_t) const;
		DCL_API TEvent<>& GetOnChange() noexcept;
		using TIdentityClass = TCustomColorList;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API TCustomColorList(TConstructionKey, bool List);
		DCL_API ~TCustomColorList() noexcept override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		bool IsList() const noexcept;
		friend struct Detail::TPickerAccess;
		struct TState;
		std::unique_ptr<TState> State_;
		TEvent<> OnChange_;
	};

	class TColorBox : public TCustomColorList
	{
	public:
		DCL_API int GetDropDownWidth() const;
		DCL_API void SetDropDownWidth(int Value);
		__declspec(property(get = GetDropDownWidth, put = SetDropDownWidth)) int DropDownWidth;
		DCL_API int GetDropDownCount() const;
		DCL_API void SetDropDownCount(int Value);
		__declspec(property(get = GetDropDownCount, put = SetDropDownCount)) int DropDownCount;
		DCL_API explicit TColorBox(TConstructionKey);
		DCL_API bool GetDroppedDown() const;
		DCL_API void SetDroppedDown(bool Value);

		TEvent<>& GetOnDropDown() noexcept
		{
			return DropDown_.DropDown;
		}

		TEvent<bool>& GetOnCloseUp() noexcept
		{
			return DropDown_.CloseUp;
		}

		using TIdentityClass = TColorBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API void NativeHandleCreated() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

	private:
		int DropDownWidth_ = 0;
		static void ProjectDropDownWidth(TComponent& Owner);
		int DropDownCount_ = 8;
		static void ProjectDropDownCount(TComponent& Owner);
		Detail::TComboDropDown DropDown_;
	};

	class TColorListBox : public TCustomColorList
	{
	protected:
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

	public:
		DCL_API explicit TColorListBox(TConstructionKey);
		using TIdentityClass = TColorListBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	class TComboBoxEx : public TWinControl
	{
	public:
		DCL_API int GetDropDownWidth() const;
		DCL_API void SetDropDownWidth(int Value);
		__declspec(property(get = GetDropDownWidth, put = SetDropDownWidth)) int DropDownWidth;
		DCL_API int GetDropDownCount() const;
		DCL_API void SetDropDownCount(int Value);
		__declspec(property(get = GetDropDownCount, put = SetDropDownCount)) int DropDownCount;
		DCL_API int GetMaxLength() const;
		DCL_API void SetMaxLength(int Value);
		__declspec(property(get = GetMaxLength, put = SetMaxLength)) int MaxLength;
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
		DCL_API explicit TComboBoxEx(TConstructionKey);
		DCL_API const TComboExItems& GetItems() const;
		DCL_API void SetItems(const TComboExItems&);
		DCL_API int GetItemIndex() const;
		DCL_API void SetItemIndex(int);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList>);
		DCL_API TComboBoxStyle GetStyle() const;
		DCL_API void SetStyle(TComboBoxStyle);
		DCL_API std::wstring GetEditText() const;
		DCL_API bool GetDroppedDown() const;
		DCL_API void SetDroppedDown(bool Value);

		TEvent<>& GetOnDropDown() noexcept
		{
			return DropDown_.DropDown;
		}

		TEvent<bool>& GetOnCloseUp() noexcept
		{
			return DropDown_.CloseUp;
		}

		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		DCL_API TEvent<>& GetOnEditChange() noexcept;
		__declspec(property(get = GetItems, put = SetItems)) TComboExItems Items;
		__declspec(property(get = GetItemIndex, put = SetItemIndex)) int ItemIndex;
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		__declspec(property(get = GetStyle, put = SetStyle)) TComboBoxStyle Style;
		using TIdentityClass = TComboBoxEx;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API void NativeHandleReleasing() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API ~TComboBoxEx() noexcept override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		int DropDownWidth_ = 0;
		static void ProjectDropDownWidth(TComponent& Owner);
		int DropDownCount_ = 8;
		static void ProjectDropDownCount(TComponent& Owner);
		int MaxLength_ = 0;
		static void ProjectMaxLength(TComponent& Owner);
		friend struct Detail::TPickerAccess;
		struct TState;
		std::unique_ptr<TState> State_;
		Detail::TComboDropDown DropDown_;
		void ReleaseImages();
		HWND ComboWindow() const;
		TEvent<> SelectionChange_, EditChange_;
	};
} // namespace Dcl
