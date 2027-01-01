struct TGridGeometry
{
	std::vector<int> Columns, Rows;
};

static std::vector<int> GridAxis(const TGridPanel& Panel, bool Horizontal, int Start, int Extent, TDpi Dpi,
	const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
{
	const auto Tracks = (Horizontal ? Panel.GetColumnCollection() : Panel.GetRowCollection()).GetValues();
	std::vector<int> Sizes(Tracks.size());
	double Weights = 0;
	int PercentCount = 0;
	for (std::size_t I = 0; I < Tracks.size(); ++I)
	{
		if (Tracks[I].SizeStyle == TGridSizeStyle::Absolute)
			Sizes[I] = Checked(std::llround(Tracks[I].Value * Dpi.Value / 96.0));
		else if (Tracks[I].SizeStyle == TGridSizeStyle::Percent)
		{
			Weights += Tracks[I].Value;
			++PercentCount;
		}
	}
	for (std::size_t I = 0; I < Panel.GetControlCount(); ++I)
	{
		const auto& Child = Panel.GetControl(I);
		if (!LayoutVisible(Child))
			continue;
		const auto Cell = Panel.GetCell(Child);
		const int First = Horizontal ? Cell.Column : Cell.Row;
		const int Count = Horizontal ? Cell.ColumnSpan : Cell.RowSpan;
		int Target = -1;
		int Occupied = 0;
		for (int J = First; J < First + Count; ++J)
		{
			if (Tracks[J].SizeStyle == TGridSizeStyle::Auto)
				Target = J;
			Occupied = Checked(static_cast<std::int64_t>(Occupied) + Sizes[J]);
		}
		if (Target < 0)
			continue;
		auto Geometry = Child.Geometry_;
		if (Overrides)
		{
			const auto It = Overrides->find(&Child);
			if (It != Overrides->end())
				Geometry = It->second.Geometry;
		}
		const auto B = EffectiveBounds(Child, UnscrolledGeometry(Child, Geometry, Dpi));
		const auto M = Margins(Child, Dpi);
		const auto Min = OuterMinimumMeasure(Child);
		const auto Need = Horizontal ? std::max(B.Width, Min.Width.Pixels()) + M.Width() : std::max(B.Height, Min.Height.Pixels()) + M.Height();
		Sizes[Target] += std::max(0, Need - Occupied);
	}
	std::int64_t Fixed = 0;
	for (auto Size : Sizes)
		Fixed += Size;
	const auto Free = std::max<std::int64_t>(0, Extent - Fixed);
	std::vector<int> Edges{ Start };
	double Weight = 0;
	int Allocated = 0;
	for (std::size_t I = 0; I < Tracks.size(); ++I)
	{
		if (Tracks[I].SizeStyle == TGridSizeStyle::Percent)
		{
			Weight += Weights > 0 ? Tracks[I].Value : 1;
			const int Next = static_cast<int>(std::llround(Free * (Weight / (Weights > 0 ? Weights : PercentCount))));
			Sizes[I] = Next - Allocated;
			Allocated = Next;
		}
		Edges.push_back(Checked(static_cast<std::int64_t>(Edges.back()) + Sizes[I]));
	}
	return Edges;
}

static TGridGeometry GridGeometry(
	const TGridPanel& Panel, RECT R, TDpi Dpi, const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
{
	return { GridAxis(Panel, true, R.left, R.right - R.left, Dpi, Overrides), GridAxis(Panel, false, R.top, R.bottom - R.top, Dpi, Overrides) };
}

static void PrepareGridPlan(
	TGridPanel& Panel, RECT R, TLayoutWorkspace& Work, TDpi Dpi, const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
{
	const auto Edges = GridGeometry(Panel, R, Dpi, Overrides);
	for (auto* Child : Work.Ordered)
	{
		const auto Cell = Panel.GetCell(*Child);
		const auto M = Margins(*Child, Dpi);
		TPixelBounds B{ Edges.Columns[Cell.Column] + M.Left, Edges.Rows[Cell.Row] + M.Top,
			std::max(0, Edges.Columns[Cell.Column + Cell.ColumnSpan] - Edges.Columns[Cell.Column] - M.Width()),
			std::max(0, Edges.Rows[Cell.Row + Cell.RowSpan] - Edges.Rows[Cell.Row] - M.Height()) };
		auto Geometry = Child->Geometry_;
		if (Overrides)
		{
			const auto It = Overrides->find(Child);
			if (It != Overrides->end())
				Geometry = It->second.Geometry;
		}
		const auto Natural = EffectiveBounds(*Child, UnscrolledGeometry(*Child, Geometry, Dpi));
		const auto Align = Child->Align_;
		if (Align == TAlign::Bottom)
			B.Top += B.Height - Natural.Height;
		if (Align == TAlign::Right)
			B.Left += B.Width - Natural.Width;
		if (Align == TAlign::None || Align == TAlign::Top || Align == TAlign::Bottom)
			B.Height = Natural.Height;
		if (Align == TAlign::None || Align == TAlign::Left || Align == TAlign::Right)
			B.Width = Natural.Width;
		if (Child->MaxWidth_ || Child->MaxHeight_)
			B = EffectiveBounds(*Child, B);
		ValidatePixelBounds(B);
		Work.Plan.push_back({ TComponentRef<TControl>(*Child), B, Geometry, B });
	}
}
