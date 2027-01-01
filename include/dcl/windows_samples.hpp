#pragma once
#include <dcl/windows_outline.hpp>
#include <dcl/windows_edits.hpp>
#include <dcl/windows_month_calendar.hpp>
#include <filesystem>
#include <map>
#include <set>

namespace Dcl
{
	enum class TGridOrdering
	{
		SixteenByOne,
		EightByTwo,
		FourByFour,
		TwoByEight,
		OneBySixteen
	};
	enum class TDirectoryTextCase
	{
		Lower,
		Upper,
		AsIs
	};

	namespace Detail
	{
		struct TSampleAccess;
	}

	class TColorGrid : public TCustomControl
	{
	public:
		DCL_API explicit TColorGrid(TConstructionKey);
		using TIdentityClass = TColorGrid;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TGridOrdering GetGridOrdering() const;
		DCL_API void SetGridOrdering(TGridOrdering);
		__declspec(property(get = GetGridOrdering, put = SetGridOrdering)) TGridOrdering GridOrdering;
		DCL_API int GetForegroundIndex() const;
		DCL_API void SetForegroundIndex(int);
		__declspec(property(get = GetForegroundIndex, put = SetForegroundIndex)) int ForegroundIndex;
		DCL_API int GetBackgroundIndex() const;
		DCL_API void SetBackgroundIndex(int);
		__declspec(property(get = GetBackgroundIndex, put = SetBackgroundIndex)) int BackgroundIndex;
		DCL_API bool GetForegroundEnabled() const;
		DCL_API void SetForegroundEnabled(bool);
		__declspec(property(get = GetForegroundEnabled, put = SetForegroundEnabled)) bool ForegroundEnabled;
		DCL_API bool GetBackgroundEnabled() const;
		DCL_API void SetBackgroundEnabled(bool);
		__declspec(property(get = GetBackgroundEnabled, put = SetBackgroundEnabled)) bool BackgroundEnabled;
		DCL_API bool GetClickEnablesColor() const;
		DCL_API void SetClickEnablesColor(bool);
		__declspec(property(get = GetClickEnablesColor, put = SetClickEnablesColor)) bool ClickEnablesColor;

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

		DCL_API COLORREF GetPaletteColor(int) const;

	protected:
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void CancelInteraction() override;
		DCL_API bool Input(const TCustomInput&) override;

		UINT GetDialogCode() const override
		{
			return DLGC_WANTARROWS | DLGC_WANTCHARS;
		}

	private:
		friend struct Detail::TSampleAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		int Selection_ = 0;
		TPointerButton DragButton_ = TPointerButton::None;
		void Choose(bool);
		TGridOrdering GridOrdering_ = TGridOrdering::FourByFour;
		int ForegroundIndex_ = 0;
		int BackgroundIndex_ = 0;
		bool ForegroundEnabled_ = true;
		bool BackgroundEnabled_ = true;
		bool ClickEnablesColor_ = false;
		TEvent<> OnChange_;
	};

	class TSpinButton : public TCustomControl
	{
	public:
		DCL_API explicit TSpinButton(TConstructionKey);
		using TIdentityClass = TSpinButton;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TImageCollection GetUpGlyph() const;
		DCL_API void SetUpGlyph(const TImageCollection&);
		__declspec(property(get = GetUpGlyph, put = SetUpGlyph)) TImageCollection UpGlyph;
		DCL_API TImageCollection GetDownGlyph() const;
		DCL_API void SetDownGlyph(const TImageCollection&);
		__declspec(property(get = GetDownGlyph, put = SetDownGlyph)) TImageCollection DownGlyph;
		DCL_API TComponentRef<TWinControl> GetFocusControl() const;
		DCL_API void SetFocusControl(TComponentRef<TWinControl>);
		__declspec(property(get = GetFocusControl, put = SetFocusControl)) TComponentRef<TWinControl> FocusControl;

		TEvent<>& GetOnUpClick() noexcept
		{
			return OnUpClick_;
		}

		TEvent<>& GetOnDownClick() noexcept
		{
			return OnDownClick_;
		}

	protected:
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;

		UINT GetDialogCode() const override
		{
			return DLGC_WANTARROWS;
		}

	private:
		friend struct Detail::TSampleAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		std::array<std::optional<TNativeImageView>, 2> Views_;
		std::array<TImageCollection, 2> Pictures_;
		UINT_PTR Timer_ = 0;
		int Pressed_ = 0, FocusedDirection_ = 1;
		bool Armed_ = false;
		int DirectionAt(TPixelPoint) const;
		void ClickDirection(int);
		void Repeat();
		TImageCollection UpGlyph_ = {};
		TImageCollection DownGlyph_ = {};
		TComponentRef<TWinControl> FocusControl_ = {};
		TEvent<> OnUpClick_;
		TEvent<> OnDownClick_;
	};

	class TCalendar : public TDrawGrid
	{
	public:
		DCL_API explicit TCalendar(TConstructionKey);
		using TIdentityClass = TCalendar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TCalendarWeekStart GetStartOfWeek() const;
		DCL_API void SetStartOfWeek(TCalendarWeekStart);
		__declspec(property(get = GetStartOfWeek, put = SetStartOfWeek)) TCalendarWeekStart StartOfWeek;
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

		DCL_API TCivilDate GetCalendarDate() const;
		DCL_API void SetCalendarDate(TCivilDate);
		__declspec(property(get = GetCalendarDate, put = SetCalendarDate)) TCivilDate CalendarDate;
		DCL_API void NextMonth();
		DCL_API void PrevMonth();
		DCL_API void NextYear();
		DCL_API void PrevYear();
		DCL_API int GetDay() const;
		DCL_API void SetDay(int);
		__declspec(property(get = GetDay, put = SetDay)) int Day;
		DCL_API int GetMonth() const;
		DCL_API void SetMonth(int);
		__declspec(property(get = GetMonth, put = SetMonth)) int Month;
		DCL_API int GetYear() const;
		DCL_API void SetYear(int);
		__declspec(property(get = GetYear, put = SetYear)) int Year;
		DCL_API bool GetUseCurrentDate() const;
		DCL_API void SetUseCurrentDate(bool);
		__declspec(property(get = GetUseCurrentDate, put = SetUseCurrentDate)) bool UseCurrentDate;

		DCL_API bool SelectCell(TGridCoord, bool Extend = false) override;

	protected:
		DCL_API std::wstring CellText(TGridCoord) const override;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TSampleAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		TCivilDate Date_;
		bool Current_ = true;
		int CellDay(TGridCoord) const;
		void MoveMonth(int);
		TCalendarWeekStart StartOfWeek_ = TCalendarWeekStart::Sunday;
		bool ReadOnly_ = false;
		TEvent<> OnChange_;
	};

	class TDirectoryOutline : public TOutline
	{
	public:
		DCL_API explicit TDirectoryOutline(TConstructionKey);
		using TIdentityClass = TDirectoryOutline;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TStringList GetLines() const override;
		DCL_API TDirectoryTextCase GetTextCase() const;
		DCL_API void SetTextCase(TDirectoryTextCase);
		__declspec(property(get = GetTextCase, put = SetTextCase)) TDirectoryTextCase TextCase;

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

		DCL_API std::filesystem::path GetDirectory() const;
		DCL_API void SetDirectory(const std::filesystem::path&);
		__declspec(property(get = GetDirectory, put = SetDirectory)) std::filesystem::path Directory;
		DCL_API wchar_t GetDrive() const;
		DCL_API void SetDrive(wchar_t);
		__declspec(property(get = GetDrive, put = SetDrive)) wchar_t Drive;
		DCL_API bool SelectCell(TGridCoord, bool Extend = false) override;
		DCL_API void SetExpanded(int, bool) override;

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API bool Branch(int) const override;

	private:
		DCL_API void SetLines(const TStringList&) override;
		friend struct Detail::TSampleAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		std::filesystem::path Directory_;
		std::vector<std::filesystem::path> Paths_;
		std::set<std::filesystem::path> Expanded_;
		std::map<std::filesystem::path, std::vector<std::filesystem::path>> Listings_;
		bool Building_ = false;
		void Build();
		TDirectoryTextCase TextCase_ = TDirectoryTextCase::Lower;
		TEvent<> OnChange_;
	};
} // namespace Dcl
