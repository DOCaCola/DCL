#pragma once
#include <dcl/windows.hpp>
#include <dcl/windows_input.hpp>
#include <dcl/civil.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TDatePickerAccess;
		struct TDatePickerState;
	} // namespace Detail
	enum class TDateTimeKind
	{
		Date,
		Time
	};
	enum class TDateFormat
	{
		Short,
		Long
	};
	enum class TDateMode
	{
		ComboBox,
		UpDown
	};
	using TDateTimeSetting = std::variant<TCivilAutomatic, TCivilDateTime>;

	struct TDateUserInput
	{
		std::wstring_view Text;
		TCivilDateTime Value;
		bool Accept;
	};

	template<>
	struct TEventCppType<TDateUserInput>
	{
		static constexpr std::string_view Name = "Dcl::TDateUserInput";
		static constexpr std::string_view Header = "dcl/windows_date_time_picker.hpp";
	};

	class TDateTimePicker final : public TWinControl
	{
	public:
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		DCL_API explicit TDateTimePicker(TConstructionKey);
		DCL_API TDateTimeKind GetKind() const;
		DCL_API void SetKind(TDateTimeKind);
		DCL_API TDateFormat GetDateFormat() const;
		DCL_API void SetDateFormat(TDateFormat);
		DCL_API std::wstring GetFormat() const;
		DCL_API void SetFormat(std::wstring_view);
		DCL_API TDateMode GetDateMode() const;
		DCL_API void SetDateMode(TDateMode);
		DCL_API TCivilDate GetMinDate() const;
		DCL_API void SetMinDate(TCivilDate);
		DCL_API TCivilDate GetMaxDate() const;
		DCL_API void SetMaxDate(TCivilDate);
		DCL_API TCivilDateTime GetDateTime() const;
		DCL_API TDateTimeSetting GetConfiguredDateTime() const;
		DCL_API void SetDateTime(TCivilDateTime);
		DCL_API void ResetDateTime();
		DCL_API void SetRange(TCivilDate Min, TCivilDate Max, TDateTimeSetting Selection);
		DCL_API bool GetChecked() const;
		DCL_API bool GetConfiguredChecked() const;
		DCL_API void SetChecked(bool);
		DCL_API bool GetShowCheckBox() const;
		DCL_API void SetShowCheckBox(bool);
		DCL_API bool GetParseInput() const;
		DCL_API void SetParseInput(bool);
		__declspec(property(get = GetParseInput, put = SetParseInput)) bool ParseInput;

		TEvent<TDateUserInput&>& GetOnUserInput() noexcept
		{
			return UserInput_;
		}

		DCL_API bool GetDroppedDown() const;
		__declspec(property(get = GetKind, put = SetKind)) TDateTimeKind Kind;
		__declspec(property(get = GetDateFormat, put = SetDateFormat)) TDateFormat DateFormat;
		__declspec(property(get = GetDateMode, put = SetDateMode)) TDateMode DateMode;
		__declspec(property(get = GetFormat, put = SetFormat)) std::wstring Format;
		__declspec(property(get = GetDateTime, put = SetDateTime)) TCivilDateTime DateTime;
		__declspec(property(get = GetMinDate, put = SetMinDate)) TCivilDate MinDate;
		__declspec(property(get = GetMaxDate, put = SetMaxDate)) TCivilDate MaxDate;
		__declspec(property(get = GetChecked, put = SetChecked)) bool Checked;
		__declspec(property(get = GetShowCheckBox, put = SetShowCheckBox)) bool ShowCheckBox;
		__declspec(property(get = GetDroppedDown)) bool DroppedDown;

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

		TEvent<>& GetOnDropDown() noexcept
		{
			return OnDropDown_;
		}

		TEvent<>& GetOnCloseUp() noexcept
		{
			return OnCloseUp_;
		}

		using TIdentityClass = TDateTimePicker;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void NativeHandleCreated() override;
		DCL_API HWND CreateWindowHandle(CREATESTRUCTW Params) override;
		DCL_API void NativeHandleReleasing() override;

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
		friend struct Detail::TDatePickerAccess;
		std::shared_ptr<Detail::TDatePickerState> Picker_;
		TEvent<TDateUserInput&> UserInput_;
		TEvent<> OnChange_, OnDropDown_, OnCloseUp_;
	};
} // namespace Dcl
