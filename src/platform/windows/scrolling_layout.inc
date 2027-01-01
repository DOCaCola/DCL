static void PreparePlan(TWinControl& C, RECT Client, TLayoutWorkspace& Work,
	std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides = nullptr, bool Runtime = false,
	const TScrollConfiguration* Configuration = nullptr, std::optional<TLogicalPoint> Offset = {})
{
	Work.Scroll.reset();
	Work.Assignment = TLayoutStatus::Ready;
	if (!C.NativeState_->Scrolling)
	{
		PrepareUnscrolledPlan(C, Client, Work, Overrides, Runtime);
		return;
	}
	const auto Dpi = *C.GetWindowDpi();
	const auto& Config = Configuration ? *Configuration : C.NativeState_->Scrolling->Configuration;
	const auto Axes = Config.Axes();
	const bool Active = Axes.Horizontal || Axes.Vertical;
	const auto GeometryOf = [&](TControl& Child)
	{
		if (Overrides)
			if (const auto At = Overrides->find(&Child); At != Overrides->end())
				return At->second.Geometry;
		return Child.Geometry_;
	};
	// AutoScroll measures the content on each engaged axis. An explicit
	// Range sets the extent while AutoScroll is off.
	TPixelSize Extent{};
	if (Config.AutoScroll && Axes.Vertical && C.GetClassIdentity().IsA(TCategoryPanelGroup::StaticIdentity()))
	{
		const auto& Group = static_cast<const TCategoryPanelGroup&>(C);
		const auto Padding = PixelInsets(C.Padding_, Dpi);
		std::int64_t Height = Padding.Height();
		for (auto* Child : C.Controls_)
		{
			if (LayoutVisible(*Child))
				Height += CategoryHeight(static_cast<const TCategoryPanel&>(*Child), Group, GeometryOf(*Child), Dpi);
		}
		Extent.Height = Checked(Height);
	}
	else if (Config.AutoScroll && Active)
	{
		const auto Required = ContentMinimum(C, nullptr, true, Overrides);
		if (Axes.Horizontal)
			Extent.Width = Required.cx;
		if (Axes.Vertical)
			Extent.Height = Required.cy;
		for (auto* Child : C.Controls_)
			if (LayoutVisible(*Child) && Child->Align_ == TAlign::None && Child->GetHostDockSite() != &C)
			{
				const auto Bounds = EffectiveBounds(*Child, UnscrolledGeometry(*Child, GeometryOf(*Child), Dpi));
				if (Axes.Horizontal)
					Extent.Width = std::max(Extent.Width, Checked(std::max<std::int64_t>(0, static_cast<std::int64_t>(Bounds.Left) + Bounds.Width)));
				if (Axes.Vertical)
					Extent.Height =
						std::max(Extent.Height, Checked(std::max<std::int64_t>(0, static_cast<std::int64_t>(Bounds.Top) + Bounds.Height)));
			}
	}
	const auto Range = LogicalToPixels(TLogicalSize{ Axes.Horizontal ? Config.Horizontal.Range : 0, Axes.Vertical ? Config.Vertical.Range : 0 }, Dpi);
	Extent = { std::max(Extent.Width, Range.Width), std::max(Extent.Height, Range.Height) };
	Work.Scroll = TScrollingAccess::PrepareLayout(C, Extent, { Client.right, Client.bottom }, Offset);
	const auto Viewport = Work.Scroll->Geometry.ViewportPixels;
	Work.Assignment = AssignmentStatus(C, { 0, 0, Viewport.Width, Viewport.Height }, Axes);
	// An inactive viewport lays out like a plain container: overflow assigns no child rectangles.
	if (!Active && Work.Assignment != TLayoutStatus::Ready)
	{
		Work.Ordered.clear();
		Work.Plan.clear();
		return;
	}
	const RECT Virtual{ 0, 0, std::max(Viewport.Width, Extent.Width), std::max(Viewport.Height, Extent.Height) };
	if (Work.Assignment == TLayoutStatus::Ready)
		PrepareUnscrolledPlan(C, Virtual, Work, Overrides, Runtime);
	else
	{
		Work.Ordered.clear();
		Work.Plan.clear();
	}
	if (Runtime)
		Work.Plan.reserve(C.Controls_.size());
	// The dock site places its docked clients; the other children keep their geometry.
	for (auto* Child : C.Controls_)
		if (Child->GetHostDockSite() != &C && ((!ManagesChildren(&C) && Child->Align_ == TAlign::None) || Work.Assignment != TLayoutStatus::Ready))
		{
			const auto Geometry = GeometryOf(*Child);
			const auto Bounds = AnchoredBounds(*Child, Geometry, { Virtual.right, Virtual.bottom }, Dpi);
			Work.Plan.push_back({ TComponentRef<TControl>(*Child), Bounds, Geometry, Bounds });
		}
	const auto Displacement = LogicalToPixels(Work.Scroll->Offset, Dpi);
	const auto Translate = [&](TPixelBounds B)
	{
		const auto X = static_cast<std::int64_t>(B.Left) - Displacement.X;
		const auto Y = static_cast<std::int64_t>(B.Top) - Displacement.Y;
		if (X < INT_MIN || X > INT_MAX || Y < INT_MIN || Y > INT_MAX)
			throw std::overflow_error("The scrolled layout cannot be represented.");
		B.Left = static_cast<int>(X);
		B.Top = static_cast<int>(Y);
		ValidatePixelBounds(B);
		return B;
	};
	OffsetRect(&Work.Remaining, -Displacement.X, -Displacement.Y);
	for (auto& Item : Work.Plan)
	{
		Item.Bounds = Translate(Item.Bounds);
		Item.Projected = Translate(Item.Projected);
	}
}

static void ValidateScrollingProjection(TWinControl& C, const TScrollConfiguration& Configuration, TBorderStyle Border)
{
	if (!C.Handle_)
		return;
	const auto Dpi = *C.GetWindowDpi();
	const auto State = C.NativeState_->Scrolling;
	RECT Client{};
	if (!GetClientRect(C.Handle_, &Client))
		NativeError("Scroll edit client rectangle");
	const int FrameChange = (State->Border == TBorderStyle::Single ? 1 : 0) - (Border == TBorderStyle::Single ? 1 : 0);
	const int FrameX = State->FrameLine ? SM_CXBORDER : SM_CXEDGE, FrameY = State->FrameLine ? SM_CYBORDER : SM_CYEDGE;
	Client.right = Checked(std::max<std::int64_t>(
		0, static_cast<std::int64_t>(Client.right) + static_cast<std::int64_t>(FrameChange) * 2 * GetSystemMetricsForDpi(FrameX, Dpi.Value)));
	Client.bottom = Checked(std::max<std::int64_t>(
		0, static_cast<std::int64_t>(Client.bottom) + static_cast<std::int64_t>(FrameChange) * 2 * GetSystemMetricsForDpi(FrameY, Dpi.Value)));
	auto Work = PrepareDesignLayout(C);
	PreparePlan(C, Client, *Work, nullptr, false, &Configuration);
}
