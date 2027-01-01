namespace
{
	// One set belongs to one column. Keep comparisons independent of rounding,
	// locale and display formats. Text views live only for the lookup.
	using TFilterKey = std::variant<std::monostate, std::wstring_view, std::int64_t, double>;

	TFilterKey FilterKey(const TDataGridValue& V)
	{
		if (V.IsEmpty())
			return {};
		const auto DateKey = [](TCivilDate D) -> std::int64_t
		{
			return (D.GetYear() * 13 + D.GetMonth()) * 32 + D.GetDay();
		};
		using K = TDataGridColumnKind;
		switch (*V.GetKind())
		{
			case K::Text:
				return V.GetText();
			case K::Integer:
				return V.GetInteger();
			case K::Currency:
				return V.GetCurrency().GetCoefficient();
			case K::Float:
				return V.GetFloat();
			case K::Time:
				return V.GetTime().count();
			case K::Date:
				return DateKey(V.GetDate());
			case K::DateTime:
			{
				const auto D = V.GetDateTime();
				return (((DateKey(D.GetDate()) * 24 + D.GetHour()) * 60 + D.GetMinute()) * 60 + D.GetSecond()) * 1000 + D.GetMillisecond();
			}
		}
		throw std::invalid_argument("Invalid column kind.");
	}

	struct TFilterHash
	{
		size_t operator()(const TDataGridValue& V) const
		{
			return std::hash<TFilterKey>{}(FilterKey(V));
		}
	};

	struct TFilterEqual
	{
		bool operator()(const TDataGridValue& A, const TDataGridValue& B) const
		{
			return FilterKey(A) == FilterKey(B);
		}
	};

	using TFilterValues = std::unordered_set<TDataGridValue, TFilterHash, TFilterEqual>;

	bool MatchesGridText(std::wstring_view Text, std::wstring_view Term, bool Whole, bool MatchCase)
	{
		if (Whole && Term.size() != Text.size())
			return false;
		if (Term.empty())
			return true;
		if (Term.size() > Text.size())
			return false;
		if (MatchCase)
			return Text.find(Term) != std::wstring_view::npos;
		return FindStringOrdinal(FIND_FROMSTART, Text.data(), static_cast<int>(Text.size()), Term.data(), static_cast<int>(Term.size()), TRUE) >= 0;
	}

	using TFilterOp = TDataGridFilterOp;

	bool DatePreset(TFilterOp Op)
	{
		return Op >= TFilterOp::Today && Op <= TFilterOp::ThisYear;
	}

	void ValidateCondition(TDataGridColumnKind Kind, const TDataGridFilterCondition& C)
	{
		using K = TDataGridColumnKind;
		using O = TFilterOp;
		const bool Date = Kind == K::Date || Kind == K::DateTime;
		const bool Number = Kind == K::Integer || Kind == K::Float || Kind == K::Currency;
		if (DatePreset(C.Op))
		{
			if (Date && C.First.IsEmpty() && C.Last.IsEmpty() && !C.MatchCase)
				return;
		}
		else if (C.Op == O::Contains)
		{
			if (Kind == K::Text && C.First.GetKind() == Kind && C.Last.IsEmpty())
				return;
		}
		else if (!C.MatchCase && C.First.GetKind() == Kind)
		{
			if (C.Op == O::Between && (Date || Number) && C.Last.GetKind() == Kind && C.First.Compare(C.Last) <= 0)
				return;
			if (Number && C.Op >= O::Equal && C.Op <= O::LessEqual && C.Last.IsEmpty())
				return;
		}
		throw std::invalid_argument("Invalid filter condition or bounds for this column.");
	}

	std::pair<TCivilDate, TCivilDate> GridDateWindow(TFilterOp Op, TCivilDate Today)
	{
		using namespace Detail::Calendar;
		const auto Day = [&](int Offset)
		{
			return AddDays(Today, Offset, 1, 9999);
		};
		switch (Op)
		{
			case TFilterOp::Yesterday:
				return { Day(-1), Day(-1) };
			case TFilterOp::Tomorrow:
				return { Day(1), Day(1) };
			case TFilterOp::ThisWeek:
			{
				DWORD MondayBased = 0;
				if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
						reinterpret_cast<wchar_t*>(&MondayBased), sizeof(MondayBased) / sizeof(wchar_t)))
					throw std::system_error(GetLastError(), std::system_category(), "Read first day of week");
				const int Offset = (Weekday(Today) + 6 - static_cast<int>(MondayBased)) % 7;
				return { Day(-Offset), Day(6 - Offset) };
			}
			case TFilterOp::ThisMonth:
				return { TCivilDate(Today.GetYear(), Today.GetMonth(), 1), InMonth(Today.GetYear(), Today.GetMonth(), 31) };
			case TFilterOp::ThisYear:
				return { TCivilDate(Today.GetYear(), 1, 1), TCivilDate(Today.GetYear(), 12, 31) };
			default:
				return { Today, Today };
		}
	}

	struct TColumnFilter
	{
		int Column, Field;
		TDataGridColumnKind Kind;
		bool Exclude = false;
		std::shared_ptr<const TFilterValues> Values;
		std::optional<TDataGridFilterCondition> Condition;
		std::optional<std::pair<TCivilDate, TCivilDate>> Dates;

		bool Matches(const TDataGridValue& V) const
		{
			if (Values)
				return Values->contains(V) != Exclude;
			if (V.IsEmpty())
				return false;
			if (Dates)
			{
				const auto Date = Kind == TDataGridColumnKind::Date ? V.GetDate() : V.GetDateTime().GetDate();
				return Dates->first <= Date && Date <= Dates->second;
			}
			const auto& C = *Condition;
			if (C.Op == TFilterOp::Contains)
				return MatchesGridText(V.GetText(), C.First.GetText(), false, C.MatchCase);
			const int Order = V.Compare(C.First);
			switch (C.Op)
			{
				case TFilterOp::Equal:
					return Order == 0;
				case TFilterOp::Greater:
					return Order > 0;
				case TFilterOp::GreaterEqual:
					return Order >= 0;
				case TFilterOp::Less:
					return Order < 0;
				case TFilterOp::LessEqual:
					return Order <= 0;
				case TFilterOp::Between:
					return Order >= 0 && V.Compare(C.Last) <= 0;
				default:
					throw std::logic_error("Unprepared grid filter.");
			}
		}
	};

}

struct TDataGrid::TFilters
{
	std::shared_ptr<const TDataGridRowFilter> Predicate;
	std::vector<TColumnFilter> Columns;

	// Resolve relative dates once per view, before any source callback can cross midnight.
	void ResolveDates()
	{
		std::optional<TCivilDate> Today;
		for (auto& F : Columns)
		{
			if (!F.Condition || !DatePreset(F.Condition->Op))
				continue;
			if (!Today)
			{
				SYSTEMTIME T{};
				GetLocalTime(&T);
				Today.emplace(T.wYear, T.wMonth, T.wDay);
			}
			F.Dates = GridDateWindow(F.Condition->Op, *Today);
		}
	}

	void Replace(TColumnFilter Filter)
	{
		std::erase_if(Columns,
			[&](const auto& K)
			{
				return K.Column == Filter.Column;
			});
		Columns.push_back(std::move(Filter));
	}

	bool Active() const
	{
		return Predicate || !Columns.empty();
	}

	const TColumnFilter* Find(int Col) const
	{
		auto I = std::ranges::find(Columns, Col, &TColumnFilter::Column);
		return I == Columns.end() ? nullptr : &*I;
	}

	bool Accept(const TDataGridSource& Source, int Row, TDataGridValue& V, const auto& Check, int Skip = -1) const
	{
		if (Predicate)
		{
			const bool Include = (*Predicate)(Source, Row);
			Check();
			if (!Include)
				return false;
		}
		for (const auto& Filter : Columns)
		{
			if (Filter.Column == Skip)
				continue;
			V.Clear();
			Source.GetValue(Row, Filter.Field, V);
			Check();
			if (!V.IsEmpty() && V.GetKind() != Filter.Kind)
				throw std::invalid_argument("Grid source value does not match the column kind.");
			if (!Filter.Matches(V))
				return false;
		}
		return true;
	}
};
