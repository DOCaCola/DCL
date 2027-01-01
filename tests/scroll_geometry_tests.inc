void ScrollGeometryModel()
{
	const auto Before = Failures;
	using Detail::SolveScrollGeometry;
	const Detail::TScrollBarMetrics Bars{ 17, 17 };
	const auto Both = SolveScrollGeometry({ 100, 100 }, { 90, 101 }, Bars, TDpi(96));
	CHECK(Both.Horizontal.Visible && Both.Vertical.Visible);
	CHECK(Both.ViewportPixels == (TPixelSize{ 83, 83 }));
	CHECK(Both.Horizontal.Last == 7 && Both.Vertical.Last == 18);
	const auto Horizontal = SolveScrollGeometry({ 100, 100 }, { 200, 80 }, Bars, TDpi(96));
	CHECK(Horizontal.Horizontal.Visible && !Horizontal.Vertical.Visible);
	CHECK(Horizontal.ViewportPixels == (TPixelSize{ 100, 83 }));
	const auto Empty = SolveScrollGeometry({ 100, 100 }, {}, Bars, TDpi(96));
	CHECK(!Empty.Horizontal.Visible && !Empty.Vertical.Visible);
	CHECK(Empty.Horizontal.Last == 0 && Empty.Vertical.Last == 0);
	const auto Exact = SolveScrollGeometry({ 101, 200 }, { 101, 10 }, Bars, TDpi(120));
	CHECK(!Exact.Horizontal.Visible && Exact.Horizontal.Last == 0);
	const auto Fractional = SolveScrollGeometry({ 101, 200 }, { 102, 10 }, Bars, TDpi(120));
	CHECK(Fractional.Horizontal.Visible && Fractional.Horizontal.Last == 2);
	CHECK(LogicalToPixels(TLogicalPoint{ Fractional.Horizontal.Last, 0 }, TDpi(120)).X + Fractional.ViewportPixels.Width >= 102);
	for (const unsigned Scale : { 96u, 120u, 144u, 192u, 240u })
	{
		const TDpi Dpi(Scale);
		const auto Client = LogicalToPixels(TLogicalSize{ 1000, 702 }, Dpi);
		const auto Content = LogicalToPixels(TLogicalSize{ 1000, 1070 }, Dpi);
		const auto Metrics = LogicalToPixels(TLogicalSize{ 17, 17 }, Dpi);
		const auto Geometry = SolveScrollGeometry(Client, Content, { Metrics.Width, Metrics.Height }, Dpi);
		CHECK(Geometry.Horizontal.Visible && Geometry.Vertical.Visible);
		const auto Last = LogicalToPixels(TLogicalPoint{ Geometry.Horizontal.Last, Geometry.Vertical.Last }, Dpi);
		CHECK(Last.X + Geometry.ViewportPixels.Width >= Content.Width);
		CHECK(Last.Y + Geometry.ViewportPixels.Height >= Content.Height);
		CHECK(Geometry.ViewportPixels.Width < Client.Width && Geometry.ViewportPixels.Height < Client.Height);
	}
	for (const int WorkHeight : { 1040, 960 })
		for (const unsigned Scale : { 96u, 120u, 144u, 192u, 240u })
		{
			const TDpi Dpi(Scale);
			const auto Frame = LogicalToPixels(TLogicalSize{ 16, 62 }, Dpi);
			const auto Fit = DclWorkbench::FitClientToWorkArea({ 1000, 760 }, { 1920, WorkHeight }, Frame, Dpi);
			const auto Client = LogicalToPixels(Fit, Dpi);
			CHECK(Client.Width + Frame.Width <= 1920 && Client.Height + Frame.Height <= WorkHeight);
			const auto Chrome = LogicalToPixels(TLogicalSize{ 0, 58 }, Dpi);
			const auto Metrics = LogicalToPixels(TLogicalSize{ 17, 17 }, Dpi);
			const auto Content = LogicalToPixels(TLogicalSize{ 1000, 1070 }, Dpi);
			const auto View = SolveScrollGeometry({ Client.Width, Client.Height - Chrome.Height }, Content, { Metrics.Width, Metrics.Height }, Dpi);
			CHECK(View.Vertical.Visible);
			if (Scale >= 192)
				CHECK(View.Horizontal.Visible);
			const auto Last = LogicalToPixels(TLogicalPoint{ View.Horizontal.Last, View.Vertical.Last }, Dpi);
			CHECK(Last.X + View.ViewportPixels.Width >= Content.Width && Last.Y + View.ViewportPixels.Height >= Content.Height);
			const auto Small = SolveScrollGeometry(LogicalToPixels(TLogicalSize{ 320, 180 }, Dpi), Content, { Metrics.Width, Metrics.Height }, Dpi);
			CHECK(Small.Horizontal.Visible && Small.Vertical.Visible);
		}
	CHECK(
		Detail::ScrollWheelDistance(0, 100, 8) == 0 && Detail::ScrollWheelDistance(3, 100, 8) == 24 && Detail::ScrollWheelDistance(3, 100, 20) == 60);
	CHECK(Detail::ScrollWheelDistance(UINT_MAX, 100, 8) == 100 && Detail::ScrollWheelDistance(UINT_MAX, 0, 8) == 1);
	const auto Half = Detail::AccumulateScrollWheel(60, 0), Full = Detail::AccumulateScrollWheel(60, Half.Residual);
	CHECK(Half.Notches == 0 && Half.Residual == 60 && Full.Notches == 1 && Full.Residual == 0);
	const auto Reverse = Detail::AccumulateScrollWheel(-60, Half.Residual);
	CHECK(Reverse.Notches == 0 && Reverse.Residual == 0);
	const auto Negative = Detail::AccumulateScrollWheel(-180, 0);
	CHECK(Negative.Notches == -1 && Negative.Residual == -60);
	const auto Tiny = SolveScrollGeometry({ 1, 1 }, { 100, 100 }, Bars, TDpi(96));
	CHECK(Tiny.Horizontal.Visible && Tiny.Vertical.Visible && Tiny.Horizontal.Page == 0 && Tiny.Horizontal.Last == 99);
	const auto Zero = SolveScrollGeometry({ 0, 100 }, { 100, 100 }, Bars, TDpi(96));
	CHECK(!Zero.Horizontal.Visible && !Zero.Vertical.Visible && Zero.ViewportPixels == TPixelSize{});
	const Detail::TScrollAxisGeometry Axis{ 1000, 100, 900, true };
	CHECK(Detail::RevealScrollAxis(400, Axis, 350, 550) == 350);
	CHECK(Detail::RevealScrollAxis(0, Axis, 350, 550) == 350);
	CHECK(Detail::RevealScrollAxis(400, Axis, 400, 450) == 400);
	CHECK(Detail::RevealScrollAxis(400, Axis, 550, 575) == 475);
	CHECK(Detail::RevealScrollAxis(400, Axis, -50, 50) == 0);
	CHECK(Detail::RevealScrollAxis(400, Axis, 1200, 1250) == 900);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			SolveScrollGeometry({ -1, 100 }, {}, Bars, TDpi(96));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Detail::RevealScrollAxis(0, Axis, 2, 1);
		}));
	CHECK(Throws<std::overflow_error>(
		[]
		{
			Detail::ScrollExtent(INT_MAX, TDpi(1));
		}));
	if (Failures == Before)
		std::puts("SCROLL_GEOMETRY controlled=1 physical=0 axes_interdependent=1 trailing_edge=reachable minimal_reveal=1 oversized_leading=1");
}
