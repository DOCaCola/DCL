#pragma once
#include <dcl/windows_custom.hpp>
#include <dcl/civil.hpp>
#include <array>

namespace Dcl
{
	namespace Detail
	{
		struct TModernControlAccess;
		struct TCalendarPickerAccess;
		struct TPickerPopup;
	} // namespace Detail
	enum class TCalendarDisplayMode
	{
		Month,
		Year,
		Decade
	};

	template<>
	struct TEventCppType<TCalendarDisplayMode>
	{
		static constexpr std::string_view Name = "Dcl::TCalendarDisplayMode", Header = "dcl/windows_pickers.hpp";
	};
	enum class TCalendarSelectionMode
	{
		None,
		Single,
		Multiple
	};

	class TCustomCalendarControl : public TCustomControl
	{
	public:
		using TIdentityClass = TCustomCalendarControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		using TControl::BackgroundColor;
		using TControl::GetBackgroundColor;
		using TControl::GetOnClick;
		using TControl::GetTextColor;
		using TControl::SetBackgroundColor;
		using TControl::SetTextColor;
		using TControl::TextColor;
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

		DCL_API const TColorValue& GetHighlightColor() const;
		DCL_API void SetHighlightColor(const TColorValue& Value);
		__declspec(property(get = GetHighlightColor, put = SetHighlightColor)) TColorValue HighlightColor;
		DCL_API const TColorValue& GetSelectionColor() const;
		DCL_API void SetSelectionColor(const TColorValue& Value);
		__declspec(property(get = GetSelectionColor, put = SetSelectionColor)) TColorValue SelectionColor;
		DCL_API const TColorValue& GetSelectionFontColor() const;
		DCL_API void SetSelectionFontColor(const TColorValue& Value);
		__declspec(property(get = GetSelectionFontColor, put = SetSelectionFontColor)) TColorValue SelectionFontColor;

	protected:
		DCL_API explicit TCustomCalendarControl(TConstructionKey);
		DCL_API UINT GetDialogCode() const override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API TCivilDate GetDate() const;
		DCL_API void SetDate(TCivilDate);
		DCL_API void SetCurrentDate(TCivilDate);
		DCL_API TCivilDateTime GetTime() const;
		DCL_API void SetTime(TCivilDateTime);
		DCL_API int GetMinYear() const;
		DCL_API void SetMinYear(int);
		DCL_API int GetMaxYear() const;
		DCL_API void SetMaxYear(int);
		__declspec(property(get = GetDate, put = SetDate)) TCivilDate Date;
		__declspec(property(get = GetTime, put = SetTime)) TCivilDateTime Time;
		__declspec(property(get = GetMinYear, put = SetMinYear)) int MinYear;
		__declspec(property(get = GetMaxYear, put = SetMaxYear)) int MaxYear;
		DCL_API virtual void Refresh();
		DCL_API virtual void ValueChanged();
		DCL_API virtual TAccessibleChangeKind ValueChangeKind() const noexcept;
		DCL_API void NotifyChange();
		DCL_API void SetYearRange(int Min, int Max);
		TCivilDateTime Effective_;

	private:
		friend struct Detail::TModernControlAccess;
		friend struct TCompiledFormReads;
		friend struct Detail::TCalendarPickerAccess;
		friend struct Detail::TPickerPopup;
		TCivilPropertyValue Setting_{ TCivilAutomatic{} };
		int MinYear_ = 1753, MaxYear_ = 9998;
		TColorValue HighlightColor_, SelectionColor_, SelectionFontColor_;
		TEvent<> OnChange_;
	};

	class TCalendarView : public TCustomCalendarControl
	{
	public:
		DCL_API explicit TCalendarView(TConstructionKey);
		using TIdentityClass = TCalendarView;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		using TCustomCalendarControl::GetDate;
		using TCustomCalendarControl::SetDate;
		using TCustomCalendarControl::Date;
		using TCustomCalendarControl::GetMinYear;
		using TCustomCalendarControl::SetMinYear;
		using TCustomCalendarControl::MinYear;
		using TCustomCalendarControl::GetMaxYear;
		using TCustomCalendarControl::SetMaxYear;
		using TCustomCalendarControl::MaxYear;

		DCL_API TCalendarWeekStart GetFirstDayOfWeek() const;
		DCL_API void SetFirstDayOfWeek(TCalendarWeekStart Value);
		__declspec(property(get = GetFirstDayOfWeek, put = SetFirstDayOfWeek)) TCalendarWeekStart FirstDayOfWeek;

		TEvent<TCalendarDisplayMode, TCalendarDisplayMode>& GetOnChangeView() noexcept
		{
			return OnChangeView_;
		}

		DCL_API std::wstring GetWeekdayCaption(int Column) const;
		DCL_API TCalendarDisplayMode GetDisplayMode() const;
		DCL_API void SetDisplayMode(TCalendarDisplayMode Value);
		__declspec(property(get = GetDisplayMode, put = SetDisplayMode)) TCalendarDisplayMode DisplayMode;
		DCL_API TCalendarSelectionMode GetSelectionMode() const;
		DCL_API void SetSelectionMode(TCalendarSelectionMode Value);
		__declspec(property(get = GetSelectionMode, put = SetSelectionMode)) TCalendarSelectionMode SelectionMode;
		DCL_API const TColorValue& GetTodayColor() const;
		DCL_API void SetTodayColor(const TColorValue& Value);
		__declspec(property(get = GetTodayColor, put = SetTodayColor)) TColorValue TodayColor;
		DCL_API bool GetHighlightToday() const;
		DCL_API void SetHighlightToday(bool Value);
		__declspec(property(get = GetHighlightToday, put = SetHighlightToday)) bool HighlightToday;
		DCL_API const std::vector<TCivilDate>& GetSelectedDates() const;
		DCL_API TCivilDate GetDisplayDate() const;
		DCL_API void SetDisplayDate(TCivilDate Value);
		DCL_API void Navigate(int Periods);
		DCL_API void SelectDate(TCivilDate Value);
		DCL_API void ActivateCell(int Row, int Column);
		DCL_API std::optional<TCivilDate> GetCellDate(int Row, int Column) const;
		DCL_API std::wstring GetCellCaption(int Row, int Column) const;
		DCL_API RECT GetCellBounds(int Row, int Column) const;
		DCL_API int GetGridRows() const;
		DCL_API int GetGridColumns() const;

	protected:
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void Refresh() override;
		DCL_API void ValueChanged() override;
		DCL_API TAccessibleChangeKind ValueChangeKind() const noexcept override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;

	private:
		friend struct Detail::TModernControlAccess;
		friend struct Detail::TCalendarPickerAccess;
		void SelectRange(TCivilDate End);
		std::array<int, 6> PublishedPage_{};
		TCalendarWeekStart FirstDayOfWeek_ = TCalendarWeekStart::Sunday;
		TEvent<TCalendarDisplayMode, TCalendarDisplayMode> OnChangeView_{ *this };

		TCalendarDisplayMode DisplayMode_ = TCalendarDisplayMode::Month;
		TCalendarSelectionMode SelectionMode_ = TCalendarSelectionMode::Single;
		std::optional<TPixelPoint> Hover_;
		int WheelResidual_ = 0;
		TCivilDate Display_;
		std::vector<TCivilDate> Selected_;
		TColorValue TodayColor_;
		bool HighlightToday_ = true;
	};

	class TCustomPicker : public TCustomCalendarControl
	{
	public:
		using TIdentityClass = TCustomPicker;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

		TEvent<>& GetOnCloseUp() noexcept
		{
			return OnCloseUp_;
		}

		DCL_API const TColorValue& GetPopupColor() const;
		DCL_API void SetPopupColor(const TColorValue& Value);
		__declspec(property(get = GetPopupColor, put = SetPopupColor)) TColorValue PopupColor;
		DCL_API void DropDown();
		DCL_API void CloseUp(bool Accept);
		DCL_API bool GetDroppedDown() const;
		DCL_API HWND GetPopupHandle() const;
		DCL_API std::wstring GetDisplayText() const;

	protected:
		DCL_API virtual TLogicalSize CreateDropDownView(Detail::TPickerPopup& Popup);
		DCL_API virtual bool UsesTimeFormat() const;
		DCL_API virtual int GetMinuteIncrement() const;
		DCL_API virtual void AcceptDropDown(const TCivilDateTime& Candidate);
		DCL_API explicit TCustomPicker(TConstructionKey);
		DCL_API ~TCustomPicker() noexcept override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void ReleaseInteraction() override;
		DCL_API const std::wstring& GetFormat() const;
		DCL_API void SetFormat(const std::wstring&);
		DCL_API int GetDropDownCount() const;
		DCL_API void SetDropDownCount(int Value);
		__declspec(property(get = GetDropDownCount, put = SetDropDownCount)) int DropDownCount;
		DCL_API bool GetShowOkCancel() const;
		DCL_API void SetShowOkCancel(bool Value);
		__declspec(property(get = GetShowOkCancel, put = SetShowOkCancel)) bool ShowOkCancel;

	private:
		friend struct Detail::TPickerPopup;
		friend struct Detail::TCalendarPickerAccess;
		friend struct Detail::TModernControlAccess;
		std::shared_ptr<Detail::TPickerPopup> Popup_;
		TColorValue PopupColor_;
		std::wstring Format_;
		TEvent<> OnCloseUp_;
		int DropDownCount_ = 7;
		bool ShowOkCancel_ = true;
	};

	class TDatePicker : public TCustomPicker
	{
	public:
		DCL_API explicit TDatePicker(TConstructionKey);
		using TIdentityClass = TDatePicker;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		using TCustomCalendarControl::GetMinYear;
		using TCustomCalendarControl::SetMinYear;
		using TCustomCalendarControl::MinYear;
		using TCustomCalendarControl::GetMaxYear;
		using TCustomCalendarControl::SetMaxYear;
		using TCustomCalendarControl::MaxYear;
		using TCustomCalendarControl::GetDate;
		using TCustomCalendarControl::SetDate;
		using TCustomCalendarControl::Date;

		using TCustomPicker::GetDropDownCount;
		using TCustomPicker::SetDropDownCount;
		using TCustomPicker::DropDownCount;
		using TCustomPicker::GetShowOkCancel;
		using TCustomPicker::SetShowOkCancel;
		using TCustomPicker::ShowOkCancel;

		const std::wstring& GetDateFormat() const
		{
			return GetFormat();
		}

		void SetDateFormat(const std::wstring& Value)
		{
			SetFormat(Value);
		}

		__declspec(property(get = GetDateFormat, put = SetDateFormat)) std::wstring DateFormat;
	};

	class TTimePicker : public TCustomPicker
	{
	public:
		DCL_API explicit TTimePicker(TConstructionKey);
		using TIdentityClass = TTimePicker;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		using TCustomCalendarControl::GetTime;
		using TCustomCalendarControl::SetTime;
		using TCustomCalendarControl::Time;
		DCL_API int GetMinuteIncrement() const override;
		DCL_API void SetMinuteIncrement(int Value);
		__declspec(property(get = GetMinuteIncrement, put = SetMinuteIncrement)) int MinuteIncrement;

		using TCustomPicker::GetDropDownCount;
		using TCustomPicker::SetDropDownCount;
		using TCustomPicker::DropDownCount;
		using TCustomPicker::GetShowOkCancel;
		using TCustomPicker::SetShowOkCancel;
		using TCustomPicker::ShowOkCancel;

		const std::wstring& GetTimeFormat() const
		{
			return GetFormat();
		}

		void SetTimeFormat(const std::wstring& Value)
		{
			SetFormat(Value);
		}

		__declspec(property(get = GetTimeFormat, put = SetTimeFormat)) std::wstring TimeFormat;

	protected:
		DCL_API bool UsesTimeFormat() const override;
		DCL_API void AcceptDropDown(const TCivilDateTime& Candidate) override;

	private:
		friend struct Detail::TModernControlAccess;
		int MinuteIncrement_ = 1;
	};

	class TCalendarPicker : public TDatePicker
	{
	public:
		DCL_API explicit TCalendarPicker(TConstructionKey);
		using TIdentityClass = TCalendarPicker;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

		DCL_API TCalendarWeekStart GetFirstDayOfWeek() const;
		DCL_API void SetFirstDayOfWeek(TCalendarWeekStart Value);
		__declspec(property(get = GetFirstDayOfWeek, put = SetFirstDayOfWeek)) TCalendarWeekStart FirstDayOfWeek;

		TEvent<TCalendarDisplayMode, TCalendarDisplayMode>& GetOnChangeView() noexcept
		{
			return OnChangeView_;
		}

	protected:
		DCL_API TLogicalSize CreateDropDownView(Detail::TPickerPopup& Popup) override;
		DCL_API void Refresh() override;

	private:
		friend struct Detail::TModernControlAccess;
		friend struct Detail::TCalendarPickerAccess;
		using TCustomPicker::GetDropDownCount;
		using TCustomPicker::SetDropDownCount;
		using TCustomPicker::DropDownCount;
		using TCustomPicker::GetShowOkCancel;
		using TCustomPicker::SetShowOkCancel;
		using TCustomPicker::ShowOkCancel;
		TComponentRef<TCalendarView> DropDownCalendar_;
		TCalendarWeekStart FirstDayOfWeek_ = TCalendarWeekStart::Sunday;
		TEvent<TCalendarDisplayMode, TCalendarDisplayMode> OnChangeView_{ *this };
	};
} // namespace Dcl
