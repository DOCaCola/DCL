static void PrepareStackPlan(
	TStackPanel& Panel, RECT Area, TLayoutWorkspace& Work, TDpi Dpi, const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
{
	const bool Vertical = Panel.GetOrientation() == TStackOrientation::Vertical;
	const int Gap = LogicalToPixels(TLogicalPoint{ Panel.GetSpacing(), 0 }, Dpi).X;
	std::int64_t Major = Vertical ? Area.top : Area.left;
	for (auto* Child : Work.Ordered)
	{
		auto Geometry = Child->Geometry_;
		if (Overrides)
		{
			const auto It = Overrides->find(Child);
			if (It != Overrides->end())
				Geometry = It->second.Geometry;
		}
		auto B = EffectiveBounds(*Child, UnscrolledGeometry(*Child, Geometry, Dpi));
		const auto Minimum = OuterMinimumMeasure(*Child);
		B.Width = std::max(B.Width, Minimum.Width.Pixels());
		B.Height = std::max(B.Height, Minimum.Height.Pixels());
		const auto Margin = Margins(*Child, Dpi);
		const int CrossStart = Vertical ? Area.left + Margin.Left : Area.top + Margin.Top;
		const int CrossEnd = Vertical ? Area.right - Margin.Right : Area.bottom - Margin.Bottom;
		auto PlaceAcross = [&](auto Position, int& Cross, int& Extent, int Min)
		{
			using P = decltype(Position);
			if (Position == P::Fill)
			{
				Extent = std::max(Min, CrossEnd - CrossStart);
				B = EffectiveBounds(*Child, B);
			}
			Cross = CrossStart;
			if (Position == P::Center)
				Cross += (CrossEnd - CrossStart - Extent) / 2;
		};
		if (Vertical)
		{
			auto Position = Child->StackHorizontal_;
			if (Position == TStackHorizontalPosition::Default)
				Position = Panel.GetHorizontalPositioning();
			PlaceAcross(Position, B.Left, B.Width, Minimum.Width.Pixels());
			if (Position == TStackHorizontalPosition::Right)
				B.Left = CrossEnd - B.Width;
		}
		else
		{
			auto Position = Child->StackVertical_;
			if (Position == TStackVerticalPosition::Default)
				Position = Panel.GetVerticalPositioning();
			PlaceAcross(Position, B.Top, B.Height, Minimum.Height.Pixels());
			if (Position == TStackVerticalPosition::Bottom)
				B.Top = CrossEnd - B.Height;
		}
		(Vertical ? B.Top : B.Left) = Checked(Major + (Vertical ? Margin.Top : Margin.Left));
		Major += (Vertical ? static_cast<std::int64_t>(B.Height) + Margin.Height() : static_cast<std::int64_t>(B.Width) + Margin.Width()) + Gap;
		ValidatePixelBounds(B);
		Work.Plan.push_back({ TComponentRef<TControl>(*Child), B, Geometry, B });
	}
}
