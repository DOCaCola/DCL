struct TPackageIconBytes
{
	std::array<std::uint32_t, 256> Pixels;
	std::array<bool, 256> Mask;
};

TPackageIconBytes PackageIconFileBytes(const Fs::path& Path)
{
	struct TMap
	{
		HMODULE Value;

		~TMap()
		{
			if (Value)
				CHECK(FreeLibrary(Value));
		}
	} Map{ LoadLibraryExW(Path.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE) };

	ImageRequire(Map.Value != nullptr, "Package icon resource mapping");
	const auto Bytes = [&](LPCWSTR Name, LPCWSTR Type)
	{
		const auto R = FindResourceW(Map.Value, Name, Type);
		ImageRequire(R != nullptr, "Package icon resource lookup");
		const auto Count = SizeofResource(Map.Value, R);
		const auto Loaded = LoadResource(Map.Value, R);
		ImageRequire(Loaded != nullptr && Count != 0, "Package icon resource load");
		const auto Data = static_cast<const unsigned char*>(LockResource(Loaded));
		ImageRequire(Data != nullptr, "Package icon resource bytes");
		return std::span(Data, Count);
	};
	const auto U16 = [](std::span<const unsigned char> Data, std::size_t At)
	{
		ImageRequire(At + 2 <= Data.size(), "ICO WORD bounds");
		return static_cast<unsigned>(Data[At]) | (static_cast<unsigned>(Data[At + 1]) << 8);
	};
	const auto U32 = [](std::span<const unsigned char> Data, std::size_t At)
	{
		ImageRequire(At + 4 <= Data.size(), "ICO DWORD bounds");
		return static_cast<std::uint32_t>(Data[At]) | (static_cast<std::uint32_t>(Data[At + 1]) << 8) |
			(static_cast<std::uint32_t>(Data[At + 2]) << 16) | (static_cast<std::uint32_t>(Data[At + 3]) << 24);
	};
	const auto Group = Bytes(MAKEINTRESOURCEW(1001), RT_GROUP_ICON);
	ImageRequire(U16(Group, 0) == 0 && U16(Group, 2) == 1, "ICO group header");
	unsigned Id = 0;
	for (unsigned I = 0; I < U16(Group, 4); ++I)
	{
		const std::size_t At = 6 + 14 * I;
		ImageRequire(At + 14 <= Group.size(), "ICO group entry bounds");
		if (Group[At] == 16 && Group[At + 1] == 16 && U16(Group, At + 6) == 32)
		{
			Id = U16(Group, At + 12);
			break;
		}
	}
	ImageRequire(Id != 0, "ICO 16px BGRA frame");
	const auto Dib = Bytes(MAKEINTRESOURCEW(Id), RT_ICON);
	ImageRequire(U32(Dib, 0) == 40 && U32(Dib, 4) == 16 && U32(Dib, 8) == 32 && U16(Dib, 12) == 1 && U16(Dib, 14) == 32 && U32(Dib, 16) == BI_RGB &&
			U32(Dib, 32) == 0,
		"ICO uncompressed BGRA fixture header");
	ImageRequire(Dib.size() >= 40 + 1024 + 64, "ICO pixel and mask bounds");
	TPackageIconBytes Result;
	for (unsigned Y = 0; Y < 16; ++Y)
		for (unsigned X = 0; X < 16; ++X)
		{
			const auto I = Y * 16 + X;
			Result.Pixels[I] = U32(Dib, 40 + 4 * ((15 - Y) * 16 + X));
			Result.Mask[I] = (Dib[40 + 1024 + (15 - Y) * 4 + X / 8] & (0x80u >> (X % 8))) != 0;
		}
	return Result;
}

struct TPackageStoredBitmap
{
	int Width, Height;
	std::vector<std::uint32_t> Pixels;
};

TPackageStoredBitmap PackageStoredBitmap(HBITMAP Handle, HDC Dc, const char* Kind)
{
	BITMAP Object{};
	ImageRequire(GetObjectW(Handle, sizeof(Object), &Object) == static_cast<int>(sizeof(Object)), "Image-list bitmap descriptor");
	ImageRequire(Object.bmWidth > 0 && Object.bmHeight > 0, "Image-list bitmap dimensions");
	TPackageStoredBitmap Result{ Object.bmWidth, Object.bmHeight,
		std::vector<std::uint32_t>(static_cast<std::size_t>(Object.bmWidth) * Object.bmHeight) };
	BITMAPINFO Info{};
	Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	Info.bmiHeader.biWidth = Result.Width;
	Info.bmiHeader.biHeight = -Result.Height;
	Info.bmiHeader.biPlanes = 1;
	Info.bmiHeader.biBitCount = 32;
	const auto Lines = GetDIBits(Dc, Handle, 0, Result.Height, Result.Pixels.data(), &Info, DIB_RGB_COLORS);
	if (Lines != Result.Height)
		std::printf("PACKAGE_ICON_BITMAP kind=%s width=%d height=%d stored_bpp=%u read_lines=%d\n", Kind, Result.Width, Result.Height,
			Object.bmBitsPixel, Lines);
	ImageRequire(Lines == Result.Height, "Image-list bitmap GetDIBits");
	return Result;
}

void CheckPackageIconPixels(
	const Fs::path& Path, HIMAGELIST Images, int Index, const std::array<COLORREF, 256>& Direct, const std::array<COLORREF, 256>& Drawn)
{
	const auto Source = PackageIconFileBytes(Path);
	IMAGEINFO Info{};
	ImageRequire(ImageList_GetImageInfo(Images, Index, &Info) != FALSE, "Image-list slot descriptor");
	TImageBitmap Dc(16, 16);
	const auto Color = PackageStoredBitmap(Info.hbmImage, Dc.Dc, "color");
	const auto Mask = PackageStoredBitmap(Info.hbmMask, Dc.Dc, "mask");
	ImageRequire(Info.rcImage.right - Info.rcImage.left == 16 && Info.rcImage.bottom - Info.rcImage.top == 16 && Info.rcImage.left >= 0 &&
			Info.rcImage.top >= 0 && Info.rcImage.right <= Color.Width && Info.rcImage.bottom <= Color.Height && Info.rcImage.right <= Mask.Width &&
			Info.rcImage.bottom <= Mask.Height,
		"Image-list slot rectangle");
	constexpr std::array<unsigned, 4> Alphas{ 0, 48, 128, 255 };
	std::array<unsigned, 5> SourceCounts{}, StorageCounts{}, RenderCounts{};
	unsigned Formula = 0, Alpha = 0, MaskMismatch = 0, OpaqueRender = 0, TransparentRender = 0, Samples = 0;
	for (unsigned Y = 0; Y < 16; ++Y)
		for (unsigned X = 0; X < 16; ++X)
		{
			const auto I = Y * 16 + X;
			const auto SourcePixel = Source.Pixels[I];
			const auto Stored = Color.Pixels[(Info.rcImage.top + Y) * Color.Width + Info.rcImage.left + X];
			const bool StoredMask = (Mask.Pixels[(Info.rcImage.top + Y) * Mask.Width + Info.rcImage.left + X] & 0xffffffu) != 0;
			const auto A = SourcePixel >> 24;
			const auto Found = std::find(Alphas.begin(), Alphas.end(), A);
			const auto Bucket = static_cast<std::size_t>(Found - Alphas.begin());
			++SourceCounts[Bucket];
			std::uint32_t Expected = A << 24;
			for (unsigned Shift : { 0u, 8u, 16u })
				Expected |= ((((SourcePixel >> Shift) & 255u) * A + 127u) / 255u) << Shift;
			const bool PixelMismatch = Expected != Stored, MaskDiff = Source.Mask[I] != StoredMask;
			const auto SourceRgb = RGB((SourcePixel >> 16) & 255u, (SourcePixel >> 8) & 255u, SourcePixel & 255u);
			const bool OpaqueDiff = A == 255 && Drawn[I] != SourceRgb;
			const bool BackgroundDiff = A == 0 && Drawn[I] != RGB(0x35, 0x46, 0x5a);
			Formula += PixelMismatch;
			Alpha += (SourcePixel >> 24) != (Stored >> 24);
			MaskMismatch += MaskDiff;
			OpaqueRender += OpaqueDiff;
			TransparentRender += BackgroundDiff;
			if (PixelMismatch)
				++StorageCounts[Bucket];
			if (Direct[I] != Drawn[I])
				++RenderCounts[Bucket];
			if ((PixelMismatch || MaskDiff || OpaqueDiff || BackgroundDiff) && Samples < 16)
			{
				++Samples;
				std::printf(
					"PACKAGE_ICON_SAMPLE file=%s x=%u y=%u source=%08x expected_premultiplied=%08x stored=%08x source_alpha=%u stored_alpha=%u source_mask=%d stored_mask=%d direct=%06lx drawn=%06lx\n",
					Path.filename().string().c_str(), X, Y, SourcePixel, Expected, Stored, A, Stored >> 24, Source.Mask[I], StoredMask, Direct[I],
					Drawn[I]);
			}
		}
	if (Formula || Alpha || MaskMismatch || OpaqueRender || TransparentRender)
	{
		std::printf(
			"PACKAGE_ICON_STORAGE file=%s index=%d formula_mismatch=%u alpha_mismatch=%u mask_mismatch=%u opaque_render_mismatch=%u background_mismatch=%u samples=%u\n",
			Path.filename().string().c_str(), Index, Formula, Alpha, MaskMismatch, OpaqueRender, TransparentRender, Samples);
		for (std::size_t I = 0; I < SourceCounts.size(); ++I)
			std::printf("PACKAGE_ICON_ALPHA file=%s source_alpha=%u source_pixels=%u stored_mismatches=%u render_mismatches=%u\n",
				Path.filename().string().c_str(), I < Alphas.size() ? Alphas[I] : 999u, SourceCounts[I], StorageCounts[I], RenderCounts[I]);
	}
	CHECK(Formula == 0);
	CHECK(Alpha == 0);
	CHECK(MaskMismatch == 0);
	CHECK(OpaqueRender == 0);
	CHECK(TransparentRender == 0);
}
