static void PrepareFlowPlan(
	TFlowPanel& Panel, RECT Area, TLayoutWorkspace& Work, TDpi Dpi, const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
{
	const auto Style = static_cast<unsigned>(Panel.GetFlowStyle());
	const bool Vertical = Style >= 4;
	const bool ReverseMajor = (Style & 1) != 0;
	const bool ReverseCross = (Style & 2) != 0;
	const int Limit = Vertical ? Area.bottom - Area.top : Area.right - Area.left;
	int Major = 0;
	int Cross = 0;
	int Line = 0;
	for (auto* Child : Work.Ordered)
	{
		auto Geometry = Child->Geometry_;
		if (Overrides)
		{
			const auto It = Overrides->find(Child);
			if (It != Overrides->end())
				Geometry = It->second.Geometry;
		}
		auto Bounds = EffectiveBounds(*Child, UnscrolledGeometry(*Child, Geometry, Dpi));
		const auto Minimum = OuterMinimumMeasure(*Child);
		Bounds.Width = std::max(Bounds.Width, Minimum.Width.Pixels());
		Bounds.Height = std::max(Bounds.Height, Minimum.Height.Pixels());
		const auto Margin = Margins(*Child, Dpi);
		const int Width = Checked(static_cast<std::int64_t>(Bounds.Width) + Margin.Width());
		const int Height = Checked(static_cast<std::int64_t>(Bounds.Height) + Margin.Height());
		const int Extent = Vertical ? Height : Width;
		if (Panel.GetAutoWrap() && Line && static_cast<std::int64_t>(Major) + Extent >= Limit)
		{
			Cross = Checked(static_cast<std::int64_t>(Cross) + Line);
			Major = 0;
			Line = 0;
		}
		const int X = Vertical ? Cross : Major;
		const int Y = Vertical ? Major : Cross;
		Bounds.Left = ((Vertical ? ReverseCross : ReverseMajor) ? Area.right - X - Width : Area.left + X) + Margin.Left;
		Bounds.Top = ((Vertical ? ReverseMajor : ReverseCross) ? Area.bottom - Y - Height : Area.top + Y) + Margin.Top;
		ValidatePixelBounds(Bounds);
		Work.Plan.push_back({ TComponentRef<TControl>(*Child), Bounds, Geometry, Bounds });
		Major = Checked(static_cast<std::int64_t>(Major) + Extent);
		Line = std::max(Line, Vertical ? Width : Height);
	}
}
