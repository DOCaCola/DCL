#pragma once
#include <dcl/windows.hpp>
#include <dcl/windows_input.hpp>
#include <dcl/civil.hpp>
#include <cstdint>

namespace Dcl
{
	namespace Detail
	{
		struct TCalendarAccess;
		struct TCalendarState;
	} // namespace Detail

	using TCalendarDateSetting = std::variant<TCivilAutomatic, TCivilDate>;
	using TCalendarEndSetting = std::variant<TCivilSameAsStart, TCivilDate>;

	class TMonthCalendar final : public TWinControl
	{
	public:
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		DCL_API explicit TMonthCalendar(TConstructionKey);
		DCL_API TCivilDate GetDate() const;
		DCL_API void SetDate(TCivilDate);
		__declspec(property(get = GetDate, put = SetDate)) TCivilDate Date;
		DCL_API TCivilDate GetEndDate() const;
		DCL_API void SetEndDate(TCivilDate);
		__declspec(property(get = GetEndDate, put = SetEndDate)) TCivilDate EndDate;
		DCL_API TCivilDate GetMinDate() const;
		DCL_API void SetMinDate(TCivilDate);
		__declspec(property(get = GetMinDate, put = SetMinDate)) TCivilDate MinDate;
		DCL_API TCivilDate GetMaxDate() const;
		DCL_API void SetMaxDate(TCivilDate);
		__declspec(property(get = GetMaxDate, put = SetMaxDate)) TCivilDate MaxDate;
		DCL_API bool GetMultiSelect() const;
		DCL_API void SetMultiSelect(bool);
		__declspec(property(get = GetMultiSelect, put = SetMultiSelect)) bool MultiSelect;
		DCL_API int GetMaxSelectRange() const;
		DCL_API void SetMaxSelectRange(int);
		__declspec(property(get = GetMaxSelectRange, put = SetMaxSelectRange)) int MaxSelectRange;
		DCL_API TCalendarWeekStart GetFirstDayOfWeek() const;
		DCL_API void SetFirstDayOfWeek(TCalendarWeekStart);
		__declspec(property(get = GetFirstDayOfWeek, put = SetFirstDayOfWeek)) TCalendarWeekStart FirstDayOfWeek;
		DCL_API bool GetWeekNumbers() const;
		DCL_API void SetWeekNumbers(bool);
		__declspec(property(get = GetWeekNumbers, put = SetWeekNumbers)) bool WeekNumbers;
		DCL_API bool GetShowToday() const;
		DCL_API void SetShowToday(bool);
		__declspec(property(get = GetShowToday, put = SetShowToday)) bool ShowToday;
		DCL_API bool GetShowTodayCircle() const;
		DCL_API void SetShowTodayCircle(bool);
		__declspec(property(get = GetShowTodayCircle, put = SetShowTodayCircle)) bool ShowTodayCircle;
		DCL_API TCalendarDateSetting GetConfiguredDate() const;
		DCL_API TCalendarEndSetting GetConfiguredEndDate() const;
		DCL_API void ResetDate();
		DCL_API void ResetEndDate();
		DCL_API void SetSelectionRange(TCalendarDateSetting Start, TCalendarEndSetting End);
		DCL_API void SetRange(TCivilDate Min, TCivilDate Max, TCalendarDateSetting Start, TCalendarEndSetting End);
		DCL_API void RefreshBoldDays();

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

		TEvent<>& GetOnSelect() noexcept
		{
			return OnSelect_;
		}

		TEvent<unsigned, unsigned, std::uint32_t&>& GetOnGetMonthBoldInfo() noexcept
		{
			return OnGetMonthBoldInfo_;
		}

		using TIdentityClass = TMonthCalendar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API HWND CreateWindowHandle(CREATESTRUCTW Params) override;
		DCL_API void NativeHandleRealized() override;

		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

		const wchar_t* NativeCreationText() const override
		{
			return L"";
		}

		void ApplyCaption(const std::wstring&) override
		{
		}

		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API TPixelSize GetContentMinimumPixelSize() const override;

	private:
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		friend struct Detail::TCalendarAccess;
		std::shared_ptr<Detail::TCalendarState> Calendar_;
		TEvent<> OnChange_, OnSelect_;
		TEvent<unsigned, unsigned, std::uint32_t&> OnGetMonthBoldInfo_;
	};
} // namespace Dcl
