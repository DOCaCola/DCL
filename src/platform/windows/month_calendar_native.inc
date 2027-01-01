namespace Detail
{
	std::uint64_t TCalendarAccess::Period(const TMonthCalendar& C)
	{
		return C.Calendar_->Period;
	}

	DWORD TCalendarAccess::Style(const TMonthCalendar& C)
	{
		const auto& O = C.Calendar_->Options;
		return MCS_DAYSTATE | (O.MultiSelect ? MCS_MULTISELECT : 0) | (O.WeekNumbers ? MCS_WEEKNUMBERS : 0) | (O.ShowToday ? 0 : MCS_NOTODAY) |
			(O.ShowTodayCircle ? 0 : MCS_NOTODAYCIRCLE);
	}

	void TCalendarAccess::Project(TMonthCalendar& C)
	{
		const auto Window = C.GetHandle();
		if (!Window)
			return;
		const TComponentRef<TMonthCalendar> Self(C);
		const auto State = C.Widget_;
		const auto Revision = State->Generation, Native = C.NativeGeneration_;
		auto Send = [&](UINT Msg, WPARAM W, LPARAM L)
		{
			const auto Result = CallbackSendMessage(Window, Msg, W, L);
			TWidgetAccess::Require(State, Revision, Window);
			if (!Self || C.NativeGeneration_ != Native)
				throw std::logic_error("Calendar projection was superseded.");
			return Result;
		};
		TWidgetSuppression Quiet(State);
		const auto O = C.Calendar_->Options;
		const auto [First, Last] = Effective(C);
		SYSTEMTIME Bounds[]{ CivilSystemTime({ O.MinDate }), CivilSystemTime({ O.MaxDate }) };
		SYSTEMTIME Pair[]{ CivilSystemTime({ First }), CivilSystemTime({ Last }) };
		if (!Send(MCM_SETRANGE, GDTR_MIN | GDTR_MAX, reinterpret_cast<LPARAM>(Bounds)) ||
			(O.MultiSelect && !Send(MCM_SETMAXSELCOUNT, O.MaxSelectRange, 0)))
			throw std::runtime_error("Calendar rejected its range.");
		if (O.FirstDayOfWeek != TCalendarWeekStart::LocaleDefault)
		{
			const auto Day = static_cast<int>(O.FirstDayOfWeek) - 1;
			Send(MCM_SETFIRSTDAYOFWEEK, 0, Day);
			if (LOWORD(Send(MCM_GETFIRSTDAYOFWEEK, 0, 0)) != Day)
				throw std::runtime_error("Calendar rejected its first weekday.");
		}
		if (!Send(O.MultiSelect ? MCM_SETSELRANGE : MCM_SETCURSEL, 0, reinterpret_cast<LPARAM>(Pair)))
			throw std::runtime_error("Calendar rejected its selection.");
		if (Send(MCM_GETRANGE, 0, reinterpret_cast<LPARAM>(Bounds)) != (GDTR_MIN | GDTR_MAX) || CivilNativeDay(Bounds[0]) != O.MinDate ||
			CivilNativeDay(Bounds[1]) != O.MaxDate || !Send(O.MultiSelect ? MCM_GETSELRANGE : MCM_GETCURSEL, 0, reinterpret_cast<LPARAM>(Pair)) ||
			CivilNativeDay(Pair[0]) != First ||
			(O.MultiSelect && (CivilNativeDay(Pair[1]) != Last || Send(MCM_GETMAXSELCOUNT, 0, 0) != O.MaxSelectRange)))
			throw std::runtime_error("Calendar range or selection readback failed.");
	}

	void TCalendarAccess::Select(TMonthCalendar& C, TCivilDate Start, TCivilDate End, bool Final, bool ProjectNative)
	{
		if (!RangeEligible(C))
			throw std::logic_error("Calendar cannot accept input.");
		ValidateCalendarPair(C.Calendar_->Options, Start, End);
		const TComponentRef<TMonthCalendar> Self(C);
		const auto Window = C.Handle_;
		const auto State = C.Widget_;
		const auto Before = Effective(C);
		const TCalendarPair Pair{ Start, End };
		const bool Changed = Before != Pair;
		if (Changed)
		{
			TWidgetAccess::Advance(*State);
			C.Calendar_->FollowingSeed = false;
			C.Calendar_->Current = Pair;
		}
		const auto Revision = State->Generation, Native = C.NativeGeneration_;
		const auto Current = [&]
		{
			return Self && State->Generation == Revision && C.Handle_ == Window && C.NativeGeneration_ == Native;
		};
		TAccessiblePublicationBatch Batch(C.GetContext());
		if (Changed)
		{
			if (ProjectNative)
			{
				try
				{
					Project(C);
				}
				catch (...)
				{
					TWidgetAccess::RemoveInconsistent(State, Revision);
					throw;
				}
			}
			if (!Current())
				return;
			TAccessibilityAccess::Changed(C,
				std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties }, TAccessibleChange{ 0, TAccessibleChangeKind::Selection },
					TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
			if (Current())
				ApplicationCallback(
					[&]
					{
						C.GetOnChange().Invoke();
					});
		}
		if (Final && Current())
			ApplicationCallback(
				[&]
				{
					C.GetOnSelect().Invoke();
				});
	}

	namespace
	{
		template<class IsCurrent>
		bool CalendarBoldMasks(TMonthCalendar& C, const SYSTEMTIME& Start, std::span<MONTHDAYSTATE> Result, IsCurrent Current)
		{
			if (C.GetOnGetMonthBoldInfo().GetBindingKind() == TEventBindingKind::Empty)
				return true;
			std::chrono::year_month Month = std::chrono::year{ Start.wYear } / Start.wMonth;
			for (auto& Mask : Result)
			{
				const auto Year = int(Month.year());
				if (Year >= 1753 && Year <= 9998)
				{
					std::uint32_t Days = 0;
					ApplicationCallback(
						[&]
						{
							C.GetOnGetMonthBoldInfo().Invoke(static_cast<unsigned>(Year), unsigned(Month.month()), Days);
						});
					if (!Current())
						return false;
					const auto Last = unsigned((Month / std::chrono::last).day());
					Mask = Days & ((std::uint32_t{ 1 } << Last) - 1);
				}
				Month += std::chrono::months{ 1 };
			}
			return true;
		}
	} // namespace

	void TCalendarAccess::RefreshLocale(TMonthCalendar& C)
	{
		const auto Widget = C.Widget_;
		const auto Revision = Widget->Generation;
		const auto Window = C.Handle_;
		TWidgetSuppression Quiet(Widget);
		CallbackSendMessage(Window, MCM_SETFIRSTDAYOFWEEK, 0, -1);
		TWidgetAccess::Require(Widget, Revision, Window);
	}

	void TCalendarAccess::Refresh(TMonthCalendar& C)
	{
		if (!C.HandleAllocated() || !C.IsApplicationReady() || C.GetMode() != TCreationMode::Runtime)
			return;
		const TComponentRef<TMonthCalendar> Self(C);
		const auto Window = C.Handle_;
		const auto Widget = C.Widget_;
		const auto Revision = Widget->Generation;
		const auto Native = C.NativeGeneration_, Period = C.Calendar_->Period;
		const auto Current = [&]
		{
			return Self && C.Handle_ == Window && Widget->Generation == Revision && C.NativeGeneration_ == Native && C.Calendar_->Period == Period;
		};
		SYSTEMTIME Range[2]{};
		const auto Count = CallbackSendMessage(Window, MCM_GETMONTHRANGE, GMR_DAYSTATE, reinterpret_cast<LPARAM>(Range));
		if (!Current())
			return;
		if (Count <= 0)
			throw std::runtime_error("Calendar failed to report its day-state range.");
		std::vector<MONTHDAYSTATE> Masks(static_cast<std::size_t>(Count));
		if (CalendarBoldMasks(C, Range[0], Masks, Current) && Current() &&
			!CallbackSendMessage(Window, MCM_SETDAYSTATE, Count, reinterpret_cast<LPARAM>(Masks.data())))
			throw std::runtime_error("Calendar rejected its bold-day information.");
	}

	bool TCalendarAccess::Notify(TMonthCalendar& Control, const NMHDR& H)
	{
		if (H.code != MCN_GETDAYSTATE && H.code != MCN_SELCHANGE && H.code != MCN_SELECT && H.code != MCN_VIEWCHANGE)
			return false;
		auto* C = &Control;
		if (H.code == MCN_GETDAYSTATE)
		{
			const auto& N = reinterpret_cast<const NMDAYSTATE&>(H);
			if (N.cDayState <= 0 || !N.prgDayState)
				return true;
			std::span<MONTHDAYSTATE> Answer(N.prgDayState, static_cast<std::size_t>(N.cDayState));
			std::ranges::fill(Answer, 0u);
			const auto Span = std::array<int, 3>{ N.stStart.wYear, N.stStart.wMonth, N.cDayState };
			const bool SpanChanged = C->Calendar_->DaySpan != Span;
			if (SpanChanged)
			{
				C->Calendar_->DaySpan = Span;
				++C->Calendar_->Period;
			}
			if (C->Widget_->Suppression || !C->IsApplicationReady() || C->GetMode() != TCreationMode::Runtime)
				return true;
			const TComponentRef<TMonthCalendar> Self(*C);
			const auto Widget = C->Widget_;
			const auto Revision = Widget->Generation, Native = C->NativeGeneration_;
			const auto Period = C->Calendar_->Period;
			const auto Current = [&]
			{
				return Self && C->Handle_ == H.hwndFrom && C->NativeGeneration_ == Native && Widget->Generation == Revision &&
					C->Calendar_->Period == Period;
			};
			if (C->GetOnGetMonthBoldInfo().GetBindingKind() != TEventBindingKind::Empty)
			{
				std::vector<MONTHDAYSTATE> Masks(Answer.size());
				if (!CalendarBoldMasks(*C, N.stStart, Masks, Current))
					return true;
				std::ranges::copy(Masks, Answer.begin());
			}
			if (SpanChanged && Current())
				TAccessibilityAccess::Changed(*C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
			return true;
		}
		if (H.code == MCN_VIEWCHANGE)
		{
			++C->Calendar_->Period;
			TAccessibilityAccess::Changed(*C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
			return true;
		}
		if (C->Widget_->Suppression || !RangeEligible(*C))
			return true;
		const auto& N = reinterpret_cast<const NMSELCHANGE&>(H);
		const auto Start = CivilNativeDay(N.stSelStart);
		Select(*C, Start, C->GetMultiSelect() ? CivilNativeDay(N.stSelEnd) : Start, H.code == MCN_SELECT, false);
		return true;
	}
} // namespace Detail

bool TMonthCalendar::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

bool TMonthCalendar::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && Detail::TCalendarAccess::Notify(*this, *reinterpret_cast<const NMHDR*>(LParam)))
	{
		Result = 0;
		return true;
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

bool TMonthCalendar::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && reinterpret_cast<const NMHDR*>(LParam)->code == MCN_GETDAYSTATE)
		return ReflectedMessage(Message, WParam, LParam, Result);
	return TWinControl::ReflectedQuery(Message, WParam, LParam, Result);
}
