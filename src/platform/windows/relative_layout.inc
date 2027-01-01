static void PrepareRelativePlan(
	TRelativePanel& Panel, RECT Area, TLayoutWorkspace& Work, TDpi Dpi, const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
{
	std::unordered_map<const TControl*, TPixelBounds> Bounds;
	auto Resolve = [&](auto&& Self, TControl& Child) -> TPixelBounds
	{
		if (const auto It = Bounds.find(&Child); It != Bounds.end())
			return It->second;
		auto Geometry = Child.Geometry_;
		if (Overrides)
		{
			const auto It = Overrides->find(&Child);
			if (It != Overrides->end())
				Geometry = It->second.Geometry;
		}
		auto B = EffectiveBounds(Child, UnscrolledGeometry(Child, Geometry, Dpi));
		const auto Margin = Margins(Child, Dpi);
		auto Axis = [&](bool Y, int& Origin, int& Extent)
		{
			using E = TRelativeEdge;
			using R = TRelativeRelation;
			std::optional<int> First, Last, Center;
			const int Start = Y ? Area.top : Area.left, End = Y ? Area.bottom : Area.right;
			const int Before = Y ? Margin.Top : Margin.Left, After = Y ? Margin.Bottom : Margin.Right;
			if (Panel.GetAlignWithPanel(Child, Y ? E::Top : E::Left))
				First = Start + Before;
			if (Panel.GetAlignWithPanel(Child, Y ? E::Bottom : E::Right))
				Last = End - After;
			if (Panel.GetAlignWithPanel(Child, Y ? E::VerticalCenter : E::HorizontalCenter))
				Center = Start + (End - Start) / 2;
			const auto Target = [&](R Kind) -> std::optional<std::pair<int, int>>
			{
				auto* Control = Panel.GetRelation(Child, Kind);
				if (!Control)
					return {};
				const auto Box = Self(Self, *Control);
				return std::pair{ Y ? Box.Top : Box.Left, Y ? Box.Height : Box.Width };
			};
			const auto PlaceEdges = [&]
			{
				if (First && Last)
					Extent = std::max(0, *Last - *First);
				if (First)
					Origin = *First;
				else if (Last)
					Origin = *Last - Extent;
			};
			PlaceEdges();
			if (Center)
				Origin = *Center - Extent / 2;
			const auto Near = Target(Y ? R::AlignTopWith : R::AlignLeftWith);
			const auto Far = Target(Y ? R::AlignBottomWith : R::AlignRightWith);
			if (Near || Far)
			{
				if (Near)
					First = Near->first;
				if (Far)
					Last = Far->first + Far->second;
				PlaceEdges();
			}
			const auto Preceding = Y ? R::Above : R::LeftOf;
			const auto Following = Y ? R::Below : R::RightOf;
			if (auto* Control = Panel.GetRelation(Child, Preceding))
			{
				const auto Box = Self(Self, *Control);
				const auto Insets = Margins(*Control, Dpi);
				Origin = (Y ? Box.Top - Insets.Top : Box.Left - Insets.Left) - After - Extent;
			}
			else if (auto* Previous = Panel.GetRelation(Child, Following))
			{
				const auto Box = Self(Self, *Previous);
				const auto Insets = Margins(*Previous, Dpi);
				Origin = (Y ? Box.Top + Box.Height + Insets.Bottom : Box.Left + Box.Width + Insets.Right) + Before;
			}
			if (const auto Other = Target(Y ? R::AlignVerticalCenterWith : R::AlignHorizontalCenterWith))
				Origin = Other->first + (Other->second - Extent) / 2;
		};
		Axis(false, B.Left, B.Width);
		Axis(true, B.Top, B.Height);
		ValidatePixelBounds(B);
		Bounds.emplace(&Child, B);
		return B;
	};
	for (auto* Child : Work.Ordered)
	{
		auto Geometry = Child->Geometry_;
		if (Overrides)
		{
			auto It = Overrides->find(Child);
			if (It != Overrides->end())
				Geometry = It->second.Geometry;
		}
		const auto B = Resolve(Resolve, *Child);
		Work.Plan.push_back({ TComponentRef<TControl>(*Child), B, Geometry, B });
	}
}
