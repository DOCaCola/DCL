const TClassIdentity& TCustomCalendarControl::StaticIdentity()
{
	static const TClassIdentity Id("TCustomCalendarControl", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.InputEvents |= Detail::InputClick;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCustomCalendarControl::GetClassIdentity() const
{
	return StaticIdentity();
}

const TColorValue& TCustomCalendarControl::GetHighlightColor() const
{
	GetContext().CheckThread();
	return HighlightColor_;
}

void TCustomCalendarControl::SetHighlightColor(const TColorValue& Value)
{
	CheckMutable();
	HighlightColor_ = Value;
	Refresh();
}

const TColorValue& TCustomCalendarControl::GetSelectionColor() const
{
	GetContext().CheckThread();
	return SelectionColor_;
}

void TCustomCalendarControl::SetSelectionColor(const TColorValue& Value)
{
	CheckMutable();
	SelectionColor_ = Value;
	Refresh();
}

const TColorValue& TCustomCalendarControl::GetSelectionFontColor() const
{
	GetContext().CheckThread();
	return SelectionFontColor_;
}

void TCustomCalendarControl::SetSelectionFontColor(const TColorValue& Value)
{
	CheckMutable();
	SelectionFontColor_ = Value;
	Refresh();
}

TCalendarWeekStart TCalendarView::GetFirstDayOfWeek() const
{
	GetContext().CheckThread();
	return FirstDayOfWeek_;
}

void TCalendarView::SetFirstDayOfWeek(TCalendarWeekStart Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 7>(static_cast<std::int64_t>(Value));
	if (FirstDayOfWeek_ == Value)
		return;
	FirstDayOfWeek_ = Value;
	Refresh();
}

const TClassIdentity& TCalendarView::StaticIdentity()
{
	static const TClassIdentity Id("TCalendarView", &TCustomCalendarControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomCalendarControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 280, 260 };

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCalendarView::GetClassIdentity() const
{
	return StaticIdentity();
}

const TColorValue& TCalendarView::GetTodayColor() const
{
	GetContext().CheckThread();
	return TodayColor_;
}

void TCalendarView::SetTodayColor(const TColorValue& Value)
{
	CheckMutable();
	TodayColor_ = Value;
	Refresh();
}

const TClassIdentity& TCustomPicker::StaticIdentity()
{
	static const TClassIdentity Id("TCustomPicker", &TCustomCalendarControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomCalendarControl::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 32 };

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCustomPicker::GetClassIdentity() const
{
	return StaticIdentity();
}

const TColorValue& TCustomPicker::GetPopupColor() const
{
	GetContext().CheckThread();
	return PopupColor_;
}

void TCustomPicker::SetPopupColor(const TColorValue& Value)
{
	CheckMutable();
	PopupColor_ = Value;
	Refresh();
}

const TClassIdentity& TDatePicker::StaticIdentity()
{
	static const TClassIdentity Id("TDatePicker", &TCustomPicker::StaticIdentity(),
		[]
		{
			auto Traits = TCustomPicker::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TDatePicker::GetClassIdentity() const
{
	return StaticIdentity();
}

TCalendarWeekStart TCalendarPicker::GetFirstDayOfWeek() const
{
	GetContext().CheckThread();
	return FirstDayOfWeek_;
}

void TCalendarPicker::SetFirstDayOfWeek(TCalendarWeekStart Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 7>(static_cast<std::int64_t>(Value));
	if (FirstDayOfWeek_ == Value)
		return;
	FirstDayOfWeek_ = Value;
	Refresh();
}

const TClassIdentity& TCalendarPicker::StaticIdentity()
{
	static const TClassIdentity Id("TCalendarPicker", &TDatePicker::StaticIdentity());
	return Id;
}

const TClassIdentity& TCalendarPicker::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TTimePicker::StaticIdentity()
{
	static const TClassIdentity Id("TTimePicker", &TCustomPicker::StaticIdentity(),
		[]
		{
			auto Traits = TCustomPicker::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TTimePicker::GetClassIdentity() const
{
	return StaticIdentity();
}

TCustomCalendarControl::TCustomCalendarControl(TConstructionKey Key)
	: TCustomControl(Key)
	, Effective_(Detail::LocalCivilSeed(GetMode()))
	, HighlightColor_(TSystemColor::ControlFace)
	, SelectionColor_(TSystemColor::Highlight)
	, SelectionFontColor_(TSystemColor::HighlightText)
	, OnChange_(*this)
{
}

std::optional<TContentColorDefaults> TCustomCalendarControl::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
}

UINT TCustomCalendarControl::GetDialogCode() const
{
	return DLGC_WANTARROWS | DLGC_WANTCHARS;
}

TCivilDate TCustomCalendarControl::GetDate() const
{
	GetContext().CheckThread();
	return Effective_.GetDate();
}

TCivilDateTime TCustomCalendarControl::GetTime() const
{
	GetContext().CheckThread();
	return Effective_;
}

int TCustomCalendarControl::GetMinYear() const
{
	GetContext().CheckThread();
	return MinYear_;
}

int TCustomCalendarControl::GetMaxYear() const
{
	GetContext().CheckThread();
	return MaxYear_;
}

void TCustomCalendarControl::SetCurrentDate(TCivilDate Value)
{
	if (Value.GetYear() < MinYear_ || Value.GetYear() > MaxYear_)
		throw std::out_of_range("Date is outside year limits.");
	Effective_ = TCivilDateTime(Value);
	Setting_ = Value;
}

void TCustomCalendarControl::SetDate(TCivilDate Value)
{
	CheckMutable();
	const bool Changed = GetDate() != Value;
	SetCurrentDate(Value);
	ValueChanged();
	if (Changed)
		NotifyChange();
}

void TCustomCalendarControl::SetTime(TCivilDateTime Value)
{
	CheckMutable();
	const TCivilDateTime ClockValue({ 2000, 1, 1 }, Value.GetHour(), Value.GetMinute(), Value.GetSecond(), Value.GetMillisecond());
	const bool Changed = Effective_.GetHour() != ClockValue.GetHour() || Effective_.GetMinute() != ClockValue.GetMinute() ||
		Effective_.GetSecond() != ClockValue.GetSecond() || Effective_.GetMillisecond() != ClockValue.GetMillisecond();
	Effective_ = ClockValue;
	Setting_ = ClockValue;
	ValueChanged();
	if (Changed)
		NotifyChange();
}

void TCustomCalendarControl::SetYearRange(int Min, int Max)
{
	if (Min < 1753 || Max > 9998 || Min > Max)
		throw std::out_of_range("Invalid calendar year range.");
	MinYear_ = Min;
	MaxYear_ = Max;
	const auto Value = GetDate();
	if (Value.GetYear() < Min || Value.GetYear() > Max)
	{
		Effective_ = TCivilDateTime(Value.GetYear() < Min ? TCivilDate(Min, 1, 1) : TCivilDate(Max, 12, 31));
		if (!std::holds_alternative<TCivilAutomatic>(Setting_))
			Setting_ = Effective_.GetDate();
		ValueChanged();
		NotifyChange();
	}
	else
		Refresh();
}

void TCustomCalendarControl::SetMinYear(int Value)
{
	CheckMutable();
	SetYearRange(Value, std::max(Value, MaxYear_));
}

void TCustomCalendarControl::SetMaxYear(int Value)
{
	CheckMutable();
	SetYearRange(std::min(MinYear_, Value), Value);
}

void TCustomCalendarControl::ValueChanged()
{
	Refresh();
}

void TCustomCalendarControl::Refresh()
{
	if (HandleAllocated())
		Invalidate();
}

TAccessibleChangeKind TCustomCalendarControl::ValueChangeKind() const noexcept
{
	return TAccessibleChangeKind::Properties;
}

TAccessibleChangeKind TCalendarView::ValueChangeKind() const noexcept
{
	return TAccessibleChangeKind::Selection;
}

void TCustomCalendarControl::NotifyChange()
{
	const TComponentRef<TCustomCalendarControl> Self(*this);
	if (HandleAllocated())
	{
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, ValueChangeKind() } });
	}
	if (Self && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				OnChange_.Invoke();
			});
}

bool TCalendarView::GetHighlightToday() const
{
	GetContext().CheckThread();
	return HighlightToday_;
}

void TCalendarView::SetHighlightToday(bool Value)
{
	CheckMutable();
	HighlightToday_ = Value;
	Refresh();
}

int TCustomPicker::GetDropDownCount() const
{
	GetContext().CheckThread();
	return DropDownCount_;
}

void TCustomPicker::SetDropDownCount(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 4096>(static_cast<std::int64_t>(Value));
	DropDownCount_ = Value;
}

bool TCustomPicker::GetShowOkCancel() const
{
	GetContext().CheckThread();
	return ShowOkCancel_;
}

void TCustomPicker::SetShowOkCancel(bool Value)
{
	CheckMutable();
	ShowOkCancel_ = Value;
}

TCustomPicker::TCustomPicker(TConstructionKey Key)
	: TCustomCalendarControl(Key)
	, PopupColor_(TSystemColor::Window)
	, OnCloseUp_(*this)
{
	Detail::TControlInputAccess::SetClickCapture(*this, Detail::TClickCapture::Independent);
	SetGeometry(TChildGeometry{ { 0, 0 }, 150, 32 });
}

const std::wstring& TCustomPicker::GetFormat() const
{
	GetContext().CheckThread();
	return Format_;
}

void TCustomPicker::SetFormat(const std::wstring& Value)
{
	CheckMutable();
	(void)Detail::TPickerFormat(UsesTimeFormat(), Value);
	Format_ = Value;
	Refresh();
}

bool TCustomPicker::UsesTimeFormat() const
{
	return false;
}

bool TTimePicker::UsesTimeFormat() const
{
	return true;
}

int TCustomPicker::GetMinuteIncrement() const
{
	return 1;
}

void TCustomPicker::AcceptDropDown(const TCivilDateTime& Candidate)
{
	SetDate(Candidate.GetDate());
}

void TTimePicker::AcceptDropDown(const TCivilDateTime& Candidate)
{
	SetTime(Candidate);
}

TDatePicker::TDatePicker(TConstructionKey Key)
	: TCustomPicker(Key)
{
	SetYearRange(1900, 3000);
}

TCalendarPicker::TCalendarPicker(TConstructionKey Key)
	: TDatePicker(Key)
{
}

TTimePicker::TTimePicker(TConstructionKey Key)
	: TCustomPicker(Key)
{
}

int TTimePicker::GetMinuteIncrement() const
{
	GetContext().CheckThread();
	return MinuteIncrement_;
}

void TTimePicker::SetMinuteIncrement(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 30>(static_cast<std::int64_t>(Value));
	MinuteIncrement_ = Value;
	Refresh();
}
