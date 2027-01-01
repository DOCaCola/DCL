static void PrepareBandPlan(
	TControlBar& Bar, RECT Area, TLayoutWorkspace& Work, TDpi Dpi, const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
{
	struct TEntry
	{
		TComponentRef<TControl> Child;
		TControlGeometry Geometry;
		TPixelBounds Bounds;
		TLogicalPoint Position;
		int Grip, Height;
	};

	std::vector<TEntry> Entries;
	const auto Row = Bar.GetRowSize();
	std::vector<TComponentRef<TControl>> Children;
	for (auto* Child : Work.Ordered)
		Children.emplace_back(*Child);
	const TComponentRef<TControlBar> Parent(Bar);
	for (const auto& Ref : Children)
	{
		auto* Child = Ref.Get();
		if (!Child || Child->GetParent() != &Bar)
			continue;
		auto Geometry = Child->Geometry_;
		if (Overrides)
		{
			const auto It = Overrides->find(Child);
			if (It != Overrides->end())
				Geometry = It->second.Geometry;
		}
		auto Bounds = EffectiveBounds(*Child, UnscrolledGeometry(*Child, Geometry, Dpi));
		// Include nonclient edges when a hosted control measures its content.
		if (const auto* Window = Child->WindowControl(); Window && Window->NativeOwner_ && Window->NativeOwner_->IsMeasured(*Window))
		{
			const auto Content = Window->NativeOwner_->RequiredClientSize();
			if (Content.Width > 0)
			{
				const auto Frame = Insets(*Window);
				Bounds.Width = Checked(std::int64_t{ Content.Width } + Frame.cx);
				Bounds.Height = std::max(
					LogicalToPixels(TLogicalSize{ 0, Child->GetMinHeight() }, Dpi).Height, Checked(std::int64_t{ Content.Height } + Frame.cy));
			}
		}
		auto Position = Bar.GetBandPosition(*Child);
		const auto Authored = std::get<TChildGeometry>(Geometry).Position;
		if (Position.X < 0)
			Position.X = std::max(0, Authored.X);
		if (Position.Y < 0)
			Position.Y = std::max(0, Authored.Y);
		const auto Size = PixelsToLogical(TPixelSize{ Bounds.Width, Bounds.Height }, Dpi);
		TBandInfoArgs Info{ *Child, 9, Size.Width, std::max(1, Checked((std::int64_t{ Size.Height } + Row - 1) / Row)) };
		if (Bar.GetMode() == TCreationMode::Runtime && Bar.GetOnBandInfo().GetBindingKind() != TEventBindingKind::Empty)
			ApplicationCallback(
				[&]
				{
					Bar.GetOnBandInfo().Invoke(Info);
				});
		if (!Parent)
			return;
		if (!Ref || Child->GetParent() != &Bar)
			continue;
		if (Info.GripWidth < 0 || Info.PreferredWidth < 0 || Info.RowCount < 1)
			throw std::invalid_argument("Invalid band dimensions from OnBandInfo.");
		const auto Grip = LogicalToPixels(TLogicalSize{ Info.GripWidth, 0 }, Dpi).Width;
		const int Height = Bar.GetRowSnap() ? Checked(std::int64_t{ Row } * Info.RowCount) : Size.Height;
		if (Bar.GetRowSnap())
			Position.Y = Checked((std::int64_t{ Position.Y } + Row / 2) / Row * Row);
		// Keep the exact pixel width unless the handler changed it.
		if (Info.PreferredWidth != Size.Width)
			Bounds.Width = LogicalToPixels(TLogicalSize{ Info.PreferredWidth, 0 }, Dpi).Width;
		Entries.push_back(
			{ TComponentRef<TControl>(*Child), Geometry, Bounds, Position, Grip, LogicalToPixels(TLogicalSize{ 0, Height }, Dpi).Height });
	}
	std::stable_sort(Entries.begin(), Entries.end(),
		[](const auto& A, const auto& B)
		{
			return std::tie(A.Position.Y, A.Position.X) < std::tie(B.Position.Y, B.Position.X);
		});
	if (!Overrides)
	{
		Bar.GripWidths_.clear();
		for (const auto& E : Entries)
			Bar.GripWidths_.emplace_back(E.Child.GetIdentity(), E.Grip);
	}
	std::vector<RECT> Occupied;
	for (auto& E : Entries)
	{
		const auto Pt = LogicalToPixels(E.Position, Dpi);
		auto& B = E.Bounds;
		auto X = Checked(std::int64_t{ Area.left } + Pt.X);
		const int Y = Checked(std::int64_t{ Area.top } + Pt.Y);
		const int Bottom = Checked(std::int64_t{ Y } + E.Height);
		for (const auto& R : Occupied)
		{
			if (Y < R.bottom && R.top < Bottom)
				X = std::max<int>(X, R.right);
		}
		B.Left = Checked(std::int64_t{ X } + E.Grip);
		// A band ends at the edge of the bar; a toolbar clipped there shows its
		// overflow button.
		B.Width = std::max(0, std::min(B.Width, static_cast<int>(Area.right - B.Left)));
		B.Top = Checked(std::int64_t{ Y } + std::max(0, E.Height - B.Height) / 2);
		Occupied.push_back({ X, Y, Checked(std::int64_t{ B.Left } + B.Width), Bottom });
		Work.Plan.push_back({ E.Child, B, E.Geometry, B });
	}
}
