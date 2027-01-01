std::wstring GridRecordString(const TRaw& V, const TFormLimits& Limits)
{
	Kind(V, RKind::String);
	Text(V.String, V.Path, Limits);
	return DecodeUtf8(V.String, V.Path);
}

int GridRecordNumber(const TRaw& Entry, const char* Name)
{
	const auto& V = Required(Entry, Name);
	Kind(V, RKind::Integer);
	if (!std::in_range<int>(V.Integer))
		Fail(E::InvalidValue, V.Path, "32-bit integer");
	return static_cast<int>(V.Integer);
}

bool GridRecordBool(const TRaw& Entry, const char* Name)
{
	const auto& V = Required(Entry, Name);
	Kind(V, RKind::Boolean);
	return V.Boolean;
}

TGestureDefinitions ReadGestureDefinitions(const TRaw& Raw, const TFormLimits& Limits)
{
	Kind(Raw, RKind::Array);
	Bound(Raw.Children.size(), Limits.ContainerEntries, Raw.Path);
	std::vector<TGestureDefinition> Definitions;
	for (const auto& Entry : Raw.Children)
	{
		Fields(*Entry, { "id", "name", "deviation", "errorMargin", "points" });
		TGestureDefinition G;
		G.GestureID = GridRecordNumber(*Entry, "id");
		G.Name = GridRecordString(Required(*Entry, "name"), Limits);
		if (Find(*Entry, "deviation"))
			G.Deviation = GridRecordNumber(*Entry, "deviation");
		if (Find(*Entry, "errorMargin"))
			G.ErrorMargin = GridRecordNumber(*Entry, "errorMargin");
		const auto& Points = Required(*Entry, "points");
		Kind(Points, RKind::Array);
		Bound(Points.Children.size(), Limits.ContainerEntries, Points.Path);
		for (const auto& Pair : Points.Children)
		{
			Kind(*Pair, RKind::Array);
			if (Pair->Children.size() != 2)
				Fail(E::InvalidValue, Pair->Path, "Gesture point must contain x and y");
			auto Coordinate = [&](int I)
			{
				const auto& N = *Pair->Children[I];
				Kind(N, RKind::Integer);
				if (!std::in_range<int>(N.Integer))
					Fail(E::InvalidValue, N.Path, "32-bit gesture coordinate");
				return static_cast<int>(N.Integer);
			};
			G.Points.push_back({ Coordinate(0), Coordinate(1) });
		}
		Definitions.push_back(std::move(G));
	}
	return TGestureDefinitions(Definitions);
}
