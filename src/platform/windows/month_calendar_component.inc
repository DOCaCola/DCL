HWND TMonthCalendar::CreateWindowHandle(CREATESTRUCTW Params)
{
	Params.style |= Detail::TCalendarAccess::Style(*this);
	return TWinControl::CreateWindowHandle(Params);
}

void TMonthCalendar::NativeHandleCreated()
{
	Detail::TCalendarAccess::Project(*this);
}

void TMonthCalendar::NativeHandleRealized()
{
	if (GetOnGetMonthBoldInfo().GetBindingKind() != TEventBindingKind::Empty)
		Detail::TCalendarAccess::Refresh(*this);
}

TMonthCalendar::TMonthCalendar(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::MonthCalendar, TConstructionModes::RuntimeAndDesign)
	, Calendar_(std::make_shared<Detail::TCalendarState>())
	, OnChange_(*this)
	, OnSelect_(*this)
	, OnGetMonthBoldInfo_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 240, 180 });
	if (!IsLoading())
		Detail::TCalendarAccess::Effective(*this);
}

const TClassIdentity& TMonthCalendar::StaticIdentity()
{
	static const TClassIdentity Id("TMonthCalendar", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 240, 180 };
			Traits.InputEvents |=
				Dcl::Detail::InputEnter | Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TMonthCalendar::GetClassIdentity() const
{
	return StaticIdentity();
}

TCivilDate TMonthCalendar::GetDate() const
{
	GetContext().CheckThread();
	return Detail::TCalendarAccess::Effective(*this).first;
}

void TMonthCalendar::SetDate(TCivilDate V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalDate, TCivilPropertyValue{ V }, true);
}

TCivilDate TMonthCalendar::GetEndDate() const
{
	GetContext().CheckThread();
	return Detail::TCalendarAccess::Effective(*this).second;
}

void TMonthCalendar::SetEndDate(TCivilDate V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalEndDate, TCivilPropertyValue{ V }, true);
}

TCivilDate TMonthCalendar::GetMinDate() const
{
	GetContext().CheckThread();
	return Calendar_->Options.MinDate;
}

void TMonthCalendar::SetMinDate(TCivilDate V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalMinDate, TCivilPropertyValue{ V });
}

TCivilDate TMonthCalendar::GetMaxDate() const
{
	GetContext().CheckThread();
	return Calendar_->Options.MaxDate;
}

void TMonthCalendar::SetMaxDate(TCivilDate V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalMaxDate, TCivilPropertyValue{ V });
}

bool TMonthCalendar::GetMultiSelect() const
{
	GetContext().CheckThread();
	return Calendar_->Options.MultiSelect;
}

void TMonthCalendar::SetMultiSelect(bool V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalMultiSelect, V);
}

int TMonthCalendar::GetMaxSelectRange() const
{
	GetContext().CheckThread();
	return Calendar_->Options.MaxSelectRange;
}

void TMonthCalendar::SetMaxSelectRange(int V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalMaxSelectRange, std::int64_t{ V });
}

TCalendarWeekStart TMonthCalendar::GetFirstDayOfWeek() const
{
	GetContext().CheckThread();
	return Calendar_->Options.FirstDayOfWeek;
}

void TMonthCalendar::SetFirstDayOfWeek(TCalendarWeekStart V)
{
	if (static_cast<unsigned>(V) >= Detail::WeekStarts.size())
		throw std::invalid_argument("Unknown FirstDayOfWeek.");
	Detail::TCalendarAccess::Set(*this, Detail::CalFirstDayOfWeek, std::string(Detail::WeekStarts.at(static_cast<std::size_t>(V))));
}

bool TMonthCalendar::GetWeekNumbers() const
{
	GetContext().CheckThread();
	return Calendar_->Options.WeekNumbers;
}

void TMonthCalendar::SetWeekNumbers(bool V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalWeekNumbers, V);
}

bool TMonthCalendar::GetShowToday() const
{
	GetContext().CheckThread();
	return Calendar_->Options.ShowToday;
}

void TMonthCalendar::SetShowToday(bool V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalShowToday, V);
}

bool TMonthCalendar::GetShowTodayCircle() const
{
	GetContext().CheckThread();
	return Calendar_->Options.ShowTodayCircle;
}

void TMonthCalendar::SetShowTodayCircle(bool V)
{
	Detail::TCalendarAccess::Set(*this, Detail::CalShowTodayCircle, V);
}

TCalendarDateSetting TMonthCalendar::GetConfiguredDate() const
{
	GetContext().CheckThread();
	return Calendar_->Options.Date;
}

TCalendarEndSetting TMonthCalendar::GetConfiguredEndDate() const
{
	GetContext().CheckThread();
	return Calendar_->Options.EndDate;
}

void TMonthCalendar::ResetDate()
{
	Detail::TCalendarAccess::Set(*this, Detail::CalDate, TCivilPropertyValue{ TCivilAutomatic{} }, true);
}

void TMonthCalendar::ResetEndDate()
{
	Detail::TCalendarAccess::Set(*this, Detail::CalEndDate, TCivilPropertyValue{ TCivilSameAsStart{} }, true);
}

void TMonthCalendar::SetSelectionRange(TCalendarDateSetting Start, TCalendarEndSetting End)
{
	SetRange(GetMinDate(), GetMaxDate(), Start, End);
}

void TMonthCalendar::SetRange(TCivilDate Min, TCivilDate Max, TCalendarDateSetting Start, TCalendarEndSetting End)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto O = Calendar_->Options;
	O.MinDate = Min;
	O.MaxDate = Max;
	O.Date = Start;
	O.EndDate = End;
	Detail::TCalendarAccess::TWrite Write(*this, std::move(O), true);
	Detail::TAccessiblePublicationBatch Batch(GetContext());
	Write.Publish();
	Write.Complete();
}

void TMonthCalendar::RefreshBoldDays()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCalendarAccess::Refresh(*this);
}

void TMonthCalendar::PresentationChanged(const TPresentationChange& Change)
{
	const TComponentRef<TMonthCalendar> Self(*this);
	TWinControl::PresentationChanged(Change);
	constexpr auto Metrics = TPresentationChangeFlags::Font | TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Theme;
	if (!Self || !HandleAllocated() || (Change.Flags & Metrics) == TPresentationChangeFlags::None)
		return;
	if ((Change.Flags & TPresentationChangeFlags::Theme) != TPresentationChangeFlags::None &&
		GetFirstDayOfWeek() == TCalendarWeekStart::LocaleDefault)
		Detail::TCalendarAccess::RefreshLocale(*this);
	if (Self && HandleAllocated())
		Detail::TLayoutAccess::RequestProjection(*this, true);
}

TPixelSize TMonthCalendar::GetContentMinimumPixelSize() const
{
	if (!HandleAllocated())
		return {};
	RECT Rect{};
	const TComponentRef<TMonthCalendar> Self(*const_cast<TMonthCalendar*>(this));
	const auto Window = GetHandle();
	const auto Dpi = *GetWindowDpi();
	const auto FooterShown = GetShowToday();
	if (!Detail::CallbackSendMessage(Window, MCM_GETMINREQRECT, 0, reinterpret_cast<LPARAM>(&Rect)))
		throw std::runtime_error("Could not measure month calendar.");
	if (!Self || GetHandle() != Window)
		throw std::logic_error("Calendar measurement was superseded.");
	const auto Footer = FooterShown ? Detail::CallbackSendMessage(Window, MCM_GETMAXTODAYWIDTH, 0, 0) : 0;
	const int Width = std::max(static_cast<int>(Rect.right - Rect.left), static_cast<int>(Footer));
	if (!Self || GetHandle() != Window)
		throw std::logic_error("Calendar measurement was superseded.");
	const TLogicalSize Minimum{ Detail::MinimumExtent(Width, Dpi), Detail::MinimumExtent(static_cast<int>(Rect.bottom - Rect.top), Dpi) };
	return LogicalToPixels(Minimum, Dpi);
}

namespace Detail
{
	template<std::size_t Field>
	TPropertyDescriptor CalendarDescriptor(TValueKind Kind, std::wstring_view Description, std::span<const TPropertyChoice> Choices = {})
	{
		const auto Validate = +[](const TPropertyValue& V)
		{
			TCalendarOptions O;
			CalendarAssign(O, Field, V);
		};
		return TPropertyDescriptor(
			CalendarFields[Field], Kind,
			+[](const TComponent& C)
			{
				return TCalendarAccess::Read(DescriptorReceiver<TMonthCalendar>(C), Field);
			},
			+[](TComponent& C, const TPropertyValue& V)
			{
				TCalendarAccess::Set(DescriptorReceiver<TMonthCalendar>(C), Field, V);
			},
			nullptr, TPropertyRole::PersistentValue, Validate, nullptr,
			+[](TComponent& C)
			{
				(void)DescriptorReceiver<TMonthCalendar>(C);
			},
			Description, Choices, TReferenceLoadPhase::References, nullptr, nullptr,
			Kind == TValueKind::Civil ? StockPropertyPresentation(TStockPropertyPresentation::Civil) : nullptr)
			.WithCategory(TPropertyCategory::Behavior);
	}
} // namespace Detail

const TClassDescriptor& TMonthCalendar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using namespace Detail;
		std::vector<TPropertyChoice> Choices;
		for (const auto Name : WeekStarts)
			Choices.push_back({ std::string(Name), Wide(Name) });
		const std::array Own{
			CalendarDescriptor<CalDate>(TValueKind::Civil, L"Initial first day of the selection.").WithCompiledRead("Dcl::TCompiledFormReads::Date"),
			CalendarDescriptor<CalEndDate>(TValueKind::Civil, L"Initial last day of the inclusive selection.")
				.WithCompiledRead("Dcl::TCompiledFormReads::EndDate"),
			CalendarDescriptor<CalMinDate>(TValueKind::Civil, L"Earliest selectable day, inclusive."),
			CalendarDescriptor<CalMaxDate>(TValueKind::Civil, L"Latest selectable day, inclusive."),
			CalendarDescriptor<CalMultiSelect>(TValueKind::Boolean, L"Allow a contiguous range of dates."),
			CalendarDescriptor<CalMaxSelectRange>(TValueKind::Integer, L"Maximum number of selected days, including both ends."),
			CalendarDescriptor<CalFirstDayOfWeek>(TValueKind::String, L"First weekday in each calendar row.", Choices)
				.WithCompiledRead("Dcl::TCompiledFormReads::FirstDayOfWeek"),
			CalendarDescriptor<CalWeekNumbers>(TValueKind::Boolean, L"Show the week number beside each row."),
			CalendarDescriptor<CalShowToday>(TValueKind::Boolean, L"Show the current date in the footer."),
			CalendarDescriptor<CalShowTodayCircle>(TValueKind::Boolean, L"Mark the current day in the calendar.")
		};
		const std::array<TPropertyAssignment, 12> Defaults{ { { "TabStop", true }, { "Date", TCivilPropertyValue{ TCivilAutomatic{} } },
			{ "EndDate", TCivilPropertyValue{ TCivilSameAsStart{} } }, { "MinDate", TCivilPropertyValue{ TCivilDate{ 1753, 1, 1 } } },
			{ "MaxDate", TCivilPropertyValue{ TCivilDate{ 9998, 12, 31 } } }, { "MultiSelect", false }, { "MaxSelectRange", std::int64_t{ 31 } },
			{ "FirstDayOfWeek", std::string("LocaleDefault") }, { "WeekNumbers", false }, { "ShowToday", true }, { "ShowTodayCircle", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 240, 180 } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"CalendarSettings", CalendarFields,
			+[](std::span<const TPropertyValue> V)
			{
				ValidateCalendar(CalendarOptions(V));
			},
			TCalendarAccess::Apply,
			+[](TComponent& C)
			{
				(void)DescriptorReceiver<TMonthCalendar>(C);
			},
			+[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Names)
			{
				if (Names.size() != 1)
					return;
				auto O = CalendarOptions(V);
				NormalizeCalendar(O, Names.front());
				V[CalDate] = CalendarCivil(O.Date);
				V[CalEndDate] = CalendarCivil(O.EndDate);
			},
			TPropertyGroupLoadPhase::Ordinary, TCalendarAccess::Prepare) };
		const std::array Events{ MakeEvent<TMonthCalendar, &TMonthCalendar::GetOnChange>(
									 "OnChange", L"After the current selection changes through input.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TMonthCalendar, &TMonthCalendar::GetOnSelect>("OnSelect", L"After the user confirms a selection.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TMonthCalendar, &TMonthCalendar::GetOnGetMonthBoldInfo>(
				"OnGetMonthBoldInfo", L"Supply the bold-day mask for the requested year and month.")
				.WithCategory(TPropertyCategory::Behavior) };
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), WithLayoutProperties<63>(Own),
			ControlInputEvents<TMonthCalendar, InputEnter | InputExit | InputKeyDown | InputKeyPress | InputKeyUp>(Events),
			TClassConstruction::Concrete, WithLayoutDefaults<63>(Defaults), std::vector(Groups.begin(), Groups.end()),
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {}, OrdinaryLayout);
	}();
	return Type;
}

void TCompiledFormWrites::CalendarSettings(TMonthCalendar& Control, const TCivilPropertyValue& Date, const TCivilPropertyValue& EndDate,
	const TCivilPropertyValue& MinDate, const TCivilPropertyValue& MaxDate, bool MultiSelect, std::int64_t MaxSelectRange,
	const std::string& FirstDayOfWeek, bool WeekNumbers, bool ShowToday, bool ShowTodayCircle)
{
	using namespace Detail;
	const std::array<TPropertyValue, 10> Values{ Date, EndDate, MinDate, MaxDate, MultiSelect, MaxSelectRange, FirstDayOfWeek, WeekNumbers, ShowToday,
		ShowTodayCircle };
	TCalendarAccess::Apply(Control, Values);
}

TCivilPropertyValue TCompiledFormReads::Date(const TMonthCalendar& Control)
{
	return Detail::CalendarCivil(Control.GetConfiguredDate());
}

TCivilPropertyValue TCompiledFormReads::EndDate(const TMonthCalendar& Control)
{
	return Detail::CalendarCivil(Control.GetConfiguredEndDate());
}
