void DesignGridProjection()
{
	for (const auto Dpi : { 1u, 96u, 120u, 144u, 192u, 9599u, 9600u })
		for (int Spacing = 1; Spacing <= 256; ++Spacing)
		{
			const auto Grid = Detail::ProjectDesignGrid(Spacing, TDpi(Dpi));
			CHECK(Grid.Count > 0 && Grid.Count <= 96 && Grid.PeriodPixels > 0);
			CHECK(std::is_sorted(Grid.Dots.begin(), Grid.Dots.begin() + Grid.Count));
			CHECK(Grid.Dots[0] == 0 && Grid.Dots[Grid.Count - 1] < Grid.PeriodPixels);
			for (int K = 0; K < 288; ++K)
			{
				const auto Edge = LogicalToPixels(TLogicalPoint{ K * Spacing, 0 }, TDpi(Dpi)).X;
				CHECK(std::binary_search(Grid.Dots.begin(), Grid.Dots.begin() + Grid.Count, Edge % Grid.PeriodPixels));
			}
		}
	CHECK(Throws<std::out_of_range>(
		[]
		{
			Detail::ProjectDesignGrid(0, TDpi(96));
		}));
	CHECK(Throws<std::out_of_range>(
		[]
		{
			Detail::ProjectDesignGrid(257, TDpi(96));
		}));
	for (const auto [Spacing, Dpi] :
		std::array<std::pair<int, unsigned>, 6>{ { { 7, 96 }, { 7, 120 }, { 7, 144 }, { 7, 192 }, { 256, 384 }, { 1, 1025 } } })
	{
		const auto Grid = Detail::ProjectDesignGrid(Spacing, TDpi(Dpi));
		const auto Resource = Detail::TDesignTestAccess::PrepareGridPixels(Spacing, TDpi(Dpi));
		const auto Extent = Grid.PeriodPixels;
		TImageBitmap Pattern(Extent + 5, Extent + 7), Sparse(Extent + 5, Extent + 7);
		constexpr std::uint32_t Background = 0x00335577;
		const auto Count = static_cast<std::size_t>(Pattern.Width) * Pattern.Height;
		std::fill_n(Pattern.Pixels, Count, Background);
		std::fill_n(Sparse.Pixels, Count, Background);
		for (const auto Dc : { Pattern.Dc, Sparse.Dc })
		{
			CHECK(SetViewportOrgEx(Dc, 5, 7, nullptr) && SetWindowOrgEx(Dc, 3, 4, nullptr));
			CHECK(SetBrushOrgEx(Dc, 11, 13, nullptr));
			CHECK(IntersectClipRect(Dc, 0, 0, Extent, Extent) != ERROR);
		}
		const auto Brush = GetCurrentObject(Pattern.Dc, OBJ_BRUSH);

		try
		{
			Detail::TDesignTestAccess::PaintGridPixels(Resource, Pattern.Dc, { 0, 0, Extent, Extent }, false);
			Detail::TDesignTestAccess::PaintGridPixels(Resource, Sparse.Dc, { 0, 0, Extent, Extent }, true);
		}
		catch (...)
		{
			throw;
		}

		CHECK(GdiFlush());
		CHECK(std::equal(Pattern.Pixels, Pattern.Pixels + Count, Sparse.Pixels));
		POINT Origin{};
		CHECK(GetBrushOrgEx(Pattern.Dc, &Origin) && Origin.x == 11 && Origin.y == 13);
		CHECK(GetCurrentObject(Pattern.Dc, OBJ_BRUSH) == Brush);
		bool Exact = true;
		for (int Y = 0; Y < Pattern.Height; ++Y)
			for (int X = 0; X < Pattern.Width; ++X)
			{
				const int Px = X - 2, Py = Y - 3;
				const bool Dot = Px >= 0 && Px < Extent && Py >= 0 && Py < Extent &&
					std::binary_search(Grid.Dots.begin(), Grid.Dots.begin() + Grid.Count, Px) &&
					std::binary_search(Grid.Dots.begin(), Grid.Dots.begin() + Grid.Count, Py);
				if (Pattern.Pixels[static_cast<std::size_t>(Y) * Pattern.Width + X] != (Background ^ (Dot ? 0x00808080 : 0)))
					Exact = false;
			}
		CHECK(Exact);
		if (Spacing == 256 && Dpi == 384)
			CHECK(Extent == Detail::DesignGridPatternPeriodLimitPixels);
		std::printf(
			"DESIGN_GRID_PIXELS spacing=%d dpi=%u period=%d automatic_matches_sparse=1 pattern=%d one_physical_pixel=1 translated_clip=1 paint_allocations=0\n",
			Spacing, Dpi, Extent, Extent <= Detail::DesignGridPatternPeriodLimitPixels);
	}
	const auto Extreme = Detail::TDesignTestAccess::PrepareGridPixels(256, TDpi(9600));
	TImageBitmap Image(128, 64);
	std::fill_n(Image.Pixels, 128 * 64, std::uint32_t{ 0 });
	Detail::TDesignTestAccess::PaintGridPixels(Extreme, Image.Dc, { 0, 0, 128, 64 }, false);
	CHECK(GdiFlush());
	CHECK(Image.Pixels[0] == 0x00808080);
	CHECK(std::all_of(Image.Pixels + 1, Image.Pixels + 128 * 64,
		[](auto Pixel)
		{
			return Pixel == 0;
		}));
}

class TGridTestSurface final : public TDesignSurface
{
public:
	explicit TGridTestSurface(TConstructionKey Key)
		: TDesignSurface(Key)
	{
	}

	using TDesignSurface::PrepareGrid;
	using TDesignSurface::SetGrid;
};

void DesignGridPublication()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
	Shell->Visible = false;
	auto& Surface = Shell->Create<TGridTestSurface>();
	Surface.Parent = Shell.get();
	auto BeforeWindow = Surface.PrepareGrid(TDesignGrid(true, 7));
	Shell->Realize();
	CHECK(!BeforeWindow.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				BeforeWindow.Apply();
			}));
	auto First = Surface.PrepareGrid(TDesignGrid(true, 7));
	auto Superseded = Surface.PrepareGrid(TDesignGrid(true, 17));
	CHECK(First.IsCurrent() && Superseded.IsCurrent());

	try
	{
		First.Apply();
	}
	catch (...)
	{
		throw;
	}

	CHECK(!First.IsCurrent() && !Superseded.IsCurrent());
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  First.Apply();
			  }) &&
		Throws<std::logic_error>(
			[&]
			{
				Superseded.Apply();
			}));
	auto View = Detail::TDesignTestAccess::GridPresentation(Surface);
	CHECK(View.Window == Surface.GetHandle() && View.Dpi == Surface.GetWindowDpi() && View.Spacing == 7);
	auto Recreated = Surface.PrepareGrid(TDesignGrid(true, 8));
	Surface.RecreateHandle();
	CHECK(!Recreated.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Recreated.Apply();
			}));
	auto Old = Surface.PrepareGrid(TDesignGrid(true, 9));
	auto Moved = std::move(Old);
	CHECK(!Old.IsCurrent() && Moved.IsCurrent());
	Moved.Apply();
	Surface.SetGrid(TDesignGrid(false, 9));
	CHECK(!Detail::TDesignTestAccess::GridPresentation(Surface).Dpi && !App.GetLastException());
}
