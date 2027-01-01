struct TDesignGridData
{
	TDesignGridPixels Pixels;
	HWND SurfaceWindow;
	std::uint64_t NativeGeneration;
	HBRUSH Pattern = nullptr, Dot = nullptr;

	TDesignGridData(TDesignGridPixels Value, HWND Window, std::uint64_t Generation)
		: Pixels(Value)
		, SurfaceWindow(Window)
		, NativeGeneration(Generation)
	{
	}

	~TDesignGridData() noexcept
	{
		if (Pattern && !DeleteObject(Pattern))
			FatalNativeCleanup();
		if (Dot && !DeleteObject(Dot))
			FatalNativeCleanup();
	}
};

std::shared_ptr<const TDesignGridData> PrepareDesignGrid(int Spacing, TDpi Dpi, HWND Window, std::uint64_t Generation)
{
	auto Data = std::make_shared<TDesignGridData>(ProjectDesignGrid(Spacing, Dpi), Window, Generation);
	Data->Dot = CreateSolidBrush(RGB(128, 128, 128));
	if (!Data->Dot)
		NativeError("Design grid dot brush");
	const auto& Grid = Data->Pixels;
	const auto Period = Grid.PeriodPixels;
	if (Period <= DesignGridPatternPeriodLimitPixels)
	{
		BITMAPINFO Info{};
		Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		Info.bmiHeader.biWidth = Period;
		Info.bmiHeader.biHeight = -Period;
		Info.bmiHeader.biPlanes = 1;
		Info.bmiHeader.biBitCount = 32;
		Info.bmiHeader.biCompression = BI_RGB;
		void* Bits = nullptr;
		const auto Bitmap = CreateDIBSection(nullptr, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0);
		if (!Bitmap)
			NativeError("Design grid bitmap");

		struct TBitmap
		{
			HBITMAP Value;

			~TBitmap()
			{
				if (!DeleteObject(Value))
					FatalNativeCleanup();
			}
		} Guard{ Bitmap };

		auto* Pixels = static_cast<DWORD*>(Bits);
		std::fill_n(Pixels, static_cast<std::size_t>(Period) * Period, DWORD{ 0 });
		for (std::size_t Y = 0; Y < Grid.Count; ++Y)
			for (std::size_t X = 0; X < Grid.Count; ++X)
				Pixels[static_cast<std::size_t>(Grid.Dots[Y]) * Period + Grid.Dots[X]] = 0x00808080;
		Data->Pattern = CreatePatternBrush(Bitmap);
		if (!Data->Pattern)
			NativeError("Design grid pattern brush");
	}
	return Data;
}

void PaintDesignGrid(const TDesignGridData& Data, HDC Dc, RECT Client, bool Sparse = false, TNativePaintLease Paint = {})
{
	TNativeDcState Guard(Dc, std::move(Paint));
	RECT Clip{};
	const auto Kind = GetClipBox(Dc, &Clip);
	if (Kind == ERROR)
		NativeError("Design grid clip");
	if (Kind == NULLREGION || !IntersectRect(&Clip, &Clip, &Client))
		return;
	if (!Sparse && Data.Pattern)
	{
		POINT Origin{};
		if (!LPtoDP(Dc, &Origin, 1) || !SetBrushOrgEx(Dc, Origin.x, Origin.y, nullptr) || !SelectObject(Dc, Data.Pattern) ||
			!PatBlt(Dc, Clip.left, Clip.top, Clip.right - Clip.left, Clip.bottom - Clip.top, PATINVERT))
			NativeError("Design grid pattern painting");
		return;
	}
	if (!SelectObject(Dc, Data.Dot))
		NativeError("Design grid dot selection");
	const auto& Grid = Data.Pixels;
	const auto Period = Grid.PeriodPixels;
	for (std::int64_t Y = (Clip.top / Period) * static_cast<std::int64_t>(Period); Y < Clip.bottom; Y += Period)
		for (std::size_t Row = 0; Row < Grid.Count; ++Row)
		{
			const auto Py = Y + Grid.Dots[Row];
			if (Py < Clip.top || Py >= Clip.bottom)
				continue;
			for (std::int64_t X = (Clip.left / Period) * static_cast<std::int64_t>(Period); X < Clip.right; X += Period)
				for (std::size_t Column = 0; Column < Grid.Count; ++Column)
				{
					const auto Px = X + Grid.Dots[Column];
					if (Px < Clip.left || Px >= Clip.right)
						continue;
					if (!PatBlt(Dc, static_cast<int>(Px), static_cast<int>(Py), 1, 1, PATINVERT))
						NativeError("Design grid sparse painting");
				}
		}
}
