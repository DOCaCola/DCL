namespace
{
	using TFooter = TDataGridFooter;

	// Keep one typed result per displayed column. Formatting stays local to the
	// current locale, independent of how many records contributed to the result.
	struct TFieldTotal
	{
		// Only null values can satisfy columns that request different kinds for the same field.
		std::optional<TDataGridColumnKind> Kind;
		bool Ready = false, NeedSum = false, NeedMinimum = false, NeedMaximum = false;
		std::int64_t Sum = 0;
		double Total = 0;
		int Used = 0;
		TDataGridValue Minimum, Maximum;

		explicit TFieldTotal(TDataGridColumnKind Expected)
			: Kind(Expected)
		{
		}

		void Read(const TDataGridSource& Source, int Field, int Count, const auto& SourceIndex, const auto& Check)
		{
			TDataGridValue V;
			using K = TDataGridColumnKind;
			for (int I = 0; I < Count; ++I)
			{
				V.Clear();
				Source.GetValue(SourceIndex(I), Field, V);
				Check();
				if (V.IsEmpty())
					continue;
				if (V.GetKind() != Kind)
					throw std::invalid_argument("Grid source value does not match the column kind.");
				++Used;
				if (NeedMinimum && (Minimum.IsEmpty() || V.Compare(Minimum) < 0))
					Minimum = V;
				if (NeedMaximum && (Maximum.IsEmpty() || V.Compare(Maximum) > 0))
					Maximum = V;
				if (!NeedSum)
					continue;
				if (Kind == K::Float)
					Total += V.GetFloat();
				else
				{
					const auto Term = Kind == K::Currency ? V.GetCurrency().GetCoefficient() : V.GetInteger();
					if ((Term > 0 && Sum > INT64_MAX - Term) || (Term < 0 && Sum < INT64_MIN - Term))
						throw std::overflow_error("Grid footer total is out of range.");
					Sum += Term;
				}
			}
		}

		TDataGridValue Value(const TDataGridColumn& Column) const
		{
			using K = TDataGridColumnKind;
			const auto Mode = Column.Footer;
			if (Mode == TFooter::Minimum)
				return Minimum;
			if (Mode == TFooter::Maximum)
				return Maximum;
			if (!Used)
				return {};
			TDataGridValue Result;
			if (Column.Kind == K::Currency)
			{
				auto Amount = Sum;
				if (Mode == TFooter::Average)
				{
					const auto R = Sum % Used;
					Amount = Sum / Used + (2 * std::abs(R) >= Used ? (R < 0 ? -1 : 1) : 0);
				}
				Result.SetCurrency(TDecimal(Amount, 4));
			}
			else if (Column.Kind == K::Float)
				Result.SetFloat(Mode == TFooter::Average ? Total / Used : Total);
			else if (Mode == TFooter::Average)
				Result.SetFloat(static_cast<double>(Sum) / Used);
			else
				Result.SetInteger(Sum);
			return Result;
		}
	};
}

std::vector<TDataGridValue> TDataGrid::TState::Summarize(
	const std::shared_ptr<TDataGridSource>& Records, int Count, const auto& SourceIndex, const auto& Check, std::span<const int> Changed) const
{
	std::vector<TDataGridValue> Results;
	const auto Definitions = Columns;
	std::map<int, TFieldTotal> Totals;
	std::vector<int> Calculate;
	for (int I = 0; I < X.Count; ++I)
	{
		const auto& C = Definitions.Get(Visible[I]);
		const auto Mode = C.Footer;
		if (Mode == TFooter::None)
			continue;
		if (Results.empty())
			Results.resize(X.Count);
		if (Mode == TFooter::Count)
			Results[I].SetInteger(Count);
		else if (Mode == TFooter::Text)
			Results[I].SetText(C.FooterText);
		else if (!Changed.empty() && !std::ranges::binary_search(Changed, Fields[I].first))
			Results[I] = Footer[I];
		else if (Count)
		{
			auto& Total = Totals.try_emplace(Fields[I].first, C.Kind).first->second;
			if (Total.Kind != C.Kind)
				Total.Kind.reset();
			Total.NeedSum |= Mode == TFooter::Average || Mode == TFooter::Sum;
			Total.NeedMinimum |= Mode == TFooter::Minimum;
			Total.NeedMaximum |= Mode == TFooter::Maximum;
			Calculate.push_back(I);
		}
	}
	for (int I : Calculate)
	{
		const auto& C = Definitions.Get(Visible[I]);
		const int Field = Fields[I].first;
		auto& Total = Totals.at(Field);
		if (!Total.Ready)
		{
			Total.Read(*Records, Field, Count, SourceIndex, Check);
			Total.Ready = true;
		}
		Results[I] = Total.Value(C);
	}
	return Results;
}

void TDataGrid::RefreshFooter(std::span<const int> Fields)
{
	auto& S = *Data_;
	if (!Fields.empty() && S.Footer.empty())
		return;
	const auto Source = S.Source;
	const TComponentRef<TDataGrid> Self(*this);
	const auto Revision = S.Revision;
	const auto Definitions = S.Columns;
	try
	{
		auto Results = S.Summarize(
			Source, GetRowCount() - int(S.NewId.has_value()),
			[&](int Row)
			{
				return GetSourceRow(Row);
			},
			[&]
			{
				if (!Self || S.Revision != Revision || S.Columns.GetValues().data() != Definitions.GetValues().data())
					throw TGridOrderSuperseded{};
			},
			Fields);
		S.Footer = std::move(Results);
		if (!Fields.empty() && GetHandle())
		{
			RECT R{};
			GetClientRect(GetHandle(), &R);
			R.top = DataArea().bottom;
			InvalidateRect(GetHandle(), &R, FALSE);
		}
	}
	catch (const TGridOrderSuperseded&)
	{
	}
}

std::wstring TDataGrid::GetFooterText(int Col) const
{
	GetContext().CheckThread();
	const auto& S = *Data_;
	S.X.Check(Col);
	if (S.Footer.empty())
		return {};
	const auto& V = S.Footer.at(Col);
	if (V.IsEmpty())
		return {};
	auto C = S.Column(Col);
	C.Kind = *V.GetKind();
	if (C.Footer == TFooter::Count || C.Footer == TFooter::Text)
		C.Format.clear();
	C.Presentation = TFace::Text;
	return std::wstring(TGridFormatter{}.Display(C, V));
}
