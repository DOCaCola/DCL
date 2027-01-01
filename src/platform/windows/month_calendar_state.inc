namespace Detail
{
	namespace
	{
		enum TCalendarField : unsigned
		{
			CalDate,
			CalEndDate,
			CalMinDate,
			CalMaxDate,
			CalMultiSelect,
			CalMaxSelectRange,
			CalFirstDayOfWeek,
			CalWeekNumbers,
			CalShowToday,
			CalShowTodayCircle,
			CalFieldCount
		};

		constexpr std::array<std::string_view, CalFieldCount> CalendarFields{ "Date", "EndDate", "MinDate", "MaxDate", "MultiSelect",
			"MaxSelectRange", "FirstDayOfWeek", "WeekNumbers", "ShowToday", "ShowTodayCircle" };
		constexpr std::array<std::string_view, 8> WeekStarts{ "LocaleDefault", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
			"Sunday" };

		struct TCalendarOptions
		{
			TCalendarDateSetting Date;
			TCalendarEndSetting EndDate;
			TCivilDate MinDate{ 1753, 1, 1 }, MaxDate{ 9998, 12, 31 };
			bool MultiSelect = false;
			int MaxSelectRange = 31;
			TCalendarWeekStart FirstDayOfWeek = TCalendarWeekStart::LocaleDefault;
			bool WeekNumbers = false, ShowToday = true, ShowTodayCircle = true;
			bool operator==(const TCalendarOptions&) const = default;
		};

		std::chrono::sys_days CalendarDayNumber(TCivilDate D)
		{
			return std::chrono::sys_days{ std::chrono::year{ D.GetYear() } / D.GetMonth() / D.GetDay() };
		}

		TCivilDate CalendarLastAllowed(TCivilDate Start, int Limit, TCivilDate Max)
		{
			const auto Day = std::min(CalendarDayNumber(Max), CalendarDayNumber(Start) + std::chrono::days{ Limit - 1 });
			const std::chrono::year_month_day Ymd{ Day };
			return { int(Ymd.year()), int(unsigned(Ymd.month())), int(unsigned(Ymd.day())) };
		}

		void ValidateCalendarPair(const TCalendarOptions& O, TCivilDate Start, TCivilDate End)
		{
			if (Start < O.MinDate || End > O.MaxDate || End < Start || (!O.MultiSelect && End != Start) ||
				CalendarDayNumber(End) - CalendarDayNumber(Start) >= std::chrono::days{ O.MaxSelectRange })
				throw std::invalid_argument("Invalid inclusive calendar selection.");
		}

		void ValidateCalendar(const TCalendarOptions& O)
		{
			if (O.MinDate > O.MaxDate)
				throw std::invalid_argument("MinDate exceeds MaxDate.");
			const auto* Start = std::get_if<TCivilDate>(&O.Date);
			const auto* End = std::get_if<TCivilDate>(&O.EndDate);
			if (End && (!Start || !O.MultiSelect))
				throw std::invalid_argument("An explicit EndDate requires MultiSelect and an explicit Date.");
			if (Start)
				ValidateCalendarPair(O, *Start, End ? *End : *Start);
		}

		void NormalizeCalendar(TCalendarOptions& O, std::string_view Field)
		{
			if (O.MinDate > O.MaxDate)
				throw std::invalid_argument("MinDate exceeds MaxDate.");
			auto* Start = std::get_if<TCivilDate>(&O.Date);
			auto* End = std::get_if<TCivilDate>(&O.EndDate);
			if (Field == "MinDate" || Field == "MaxDate")
			{
				if (Start)
					*Start = std::clamp(*Start, O.MinDate, O.MaxDate);
				if (End)
					*End = std::clamp(*End, O.MinDate, O.MaxDate);
			}
			else if (Field == "MultiSelect" && !O.MultiSelect)
				O.EndDate = TCivilSameAsStart{};
			else if (Field == "MaxSelectRange" && Start && End)
				*End = std::min(*End, CalendarLastAllowed(*Start, O.MaxSelectRange, O.MaxDate));
		}

		template<class Sentinel>
		std::variant<Sentinel, TCivilDate> CalendarSetting(const TPropertyValue& V)
		{
			const auto& Value = std::get<TCivilPropertyValue>(V);
			if (const auto* D = std::get_if<TCivilDate>(&Value))
				return *D;
			if (std::holds_alternative<Sentinel>(Value))
				return Sentinel{};
			throw std::invalid_argument("Unexpected calendar date mode.");
		}

		template<class T>
		TCivilPropertyValue CalendarCivil(const T& Value)
		{
			return std::visit(
				[](auto D) -> TCivilPropertyValue
				{
					return D;
				},
				Value);
		}

		void CalendarAssign(TCalendarOptions& O, std::size_t Field, const TPropertyValue& V)
		{
			switch (Field)
			{
				case CalDate:
					O.Date = CalendarSetting<TCivilAutomatic>(V);
					break;
				case CalEndDate:
					O.EndDate = CalendarSetting<TCivilSameAsStart>(V);
					break;
				case CalMinDate:
					O.MinDate = CivilDateBound(V);
					break;
				case CalMaxDate:
					O.MaxDate = CivilDateBound(V);
					break;
				case CalMaxSelectRange:
				{
					const auto Count = std::get<std::int64_t>(V);
					if (Count < 1 || Count > 3011789)
						throw std::invalid_argument("MaxSelectRange exceeds the civil date domain.");
					O.MaxSelectRange = static_cast<int>(Count);
					break;
				}
				case CalFirstDayOfWeek:
				{
					const auto It = std::ranges::find(WeekStarts, std::get<std::string>(V));
					if (It == WeekStarts.end())
						throw std::invalid_argument("Unknown FirstDayOfWeek.");
					O.FirstDayOfWeek = static_cast<TCalendarWeekStart>(It - WeekStarts.begin());
					break;
				}
				case CalMultiSelect:
					O.MultiSelect = std::get<bool>(V);
					break;
				case CalWeekNumbers:
					O.WeekNumbers = std::get<bool>(V);
					break;
				case CalShowToday:
					O.ShowToday = std::get<bool>(V);
					break;
				case CalShowTodayCircle:
					O.ShowTodayCircle = std::get<bool>(V);
					break;
				default:
					throw std::logic_error("Unknown calendar field.");
			}
		}

		TCalendarOptions CalendarOptions(std::span<const TPropertyValue> V)
		{
			if (V.size() != CalFieldCount)
				throw std::invalid_argument("Incomplete calendar settings.");
			TCalendarOptions O;
			for (std::size_t I = 0; I < V.size(); ++I)
				CalendarAssign(O, I, V[I]);
			return O;
		}

		using TCalendarPair = std::pair<TCivilDate, TCivilDate>;

		TCalendarPair ResolveCalendar(const TCalendarOptions& O, std::optional<TCivilDate> Seed)
		{
			const auto* Start = std::get_if<TCivilDate>(&O.Date);
			const auto* End = std::get_if<TCivilDate>(&O.EndDate);
			const auto First = Start ? *Start : std::clamp(Seed.value(), O.MinDate, O.MaxDate);
			return { First, End ? *End : First };
		}
	} // namespace

	struct TCalendarState
	{
		TCalendarOptions Options;
		std::optional<TCivilDate> Seed;
		std::optional<TCalendarPair> Current;
		std::uint64_t Period = 0;
		std::array<int, 3> DaySpan{};
		bool FollowingSeed = true;
	};

	TCalendarPair TCalendarAccess::Effective(const TMonthCalendar& C)
	{
		auto& S = *C.Calendar_;
		if (!S.Current)
		{
			if (std::holds_alternative<TCivilAutomatic>(S.Options.Date) && !S.Seed)
				S.Seed = LocalCivilSeed(C.GetMode()).GetDate();
			S.Current = ResolveCalendar(S.Options, S.Seed);
		}
		return *S.Current;
	}
} // namespace Detail

std::string TCompiledFormReads::FirstDayOfWeek(const TMonthCalendar& C)
{
	return std::string(Detail::WeekStarts.at(static_cast<std::size_t>(C.GetFirstDayOfWeek())));
}
