struct TCapabilityIcon
{
	HICON Handle = nullptr;

	explicit TCapabilityIcon(const ICONINFO& Source)
	{
		auto Info = Source;
		Handle = CreateIconIndirect(&Info);
		PNG_CHECK(Handle);
	}

	explicit TCapabilityIcon(HICON Value)
		: Handle(Value)
	{
		PNG_CHECK(Handle);
	}

	~TCapabilityIcon()
	{
		if (Handle)
			CHECK(DestroyIcon(Handle));
	}
};

struct TCapabilityList
{
	HIMAGELIST Handle;

	explicit TCapabilityList(UINT Depth)
		: Handle(ImageList_Create(16, 16, ILC_MASK | Depth, 0, 1))
	{
		PNG_CHECK(Handle);
	}

	~TCapabilityList()
	{
		if (Handle)
			CHECK(ImageList_Destroy(Handle));
	}
};

struct TCapabilityBits
{
	HBITMAP Handle = nullptr;

	explicit TCapabilityBits(HBITMAP Value)
		: Handle(Value)
	{
		PNG_CHECK(Handle);
	}

	~TCapabilityBits()
	{
		if (Handle)
			CHECK(DeleteObject(Handle));
	}
};

struct TCapabilityPlane
{
	struct TFormat
	{
		BITMAPINFOHEADER Header{};
		RGBQUAD Colors[256]{};
	} Format;

	int Width, Height, Depth, Stride;
	std::vector<BYTE> Bytes;

	TCapabilityPlane(HBITMAP Bitmap, HDC Dc)
	{
		BITMAP Object{};
		PNG_CHECK(GetObjectW(Bitmap, sizeof(Object), &Object) == sizeof(Object));
		Width = Object.bmWidth;
		Height = Object.bmHeight;
		Format.Header.biSize = sizeof(BITMAPINFOHEADER);
		PNG_CHECK(GetDIBits(Dc, Bitmap, 0, Height, nullptr, reinterpret_cast<BITMAPINFO*>(&Format), DIB_RGB_COLORS));
		Depth = Format.Header.biBitCount;
		Stride = ((Width * Depth + 31) / 32) * 4;
		Format.Header.biHeight = -Height;
		Bytes.resize(static_cast<std::size_t>(Stride) * Height);
		PNG_CHECK(GetDIBits(Dc, Bitmap, 0, Height, Bytes.data(), reinterpret_cast<BITMAPINFO*>(&Format), DIB_RGB_COLORS) == Height);
	}

	unsigned Value(unsigned X, unsigned Y) const
	{
		const auto* P = Bytes.data() + Y * Stride;
		if (Depth == 1)
			return (P[X / 8] >> (7 - X % 8)) & 1;
		P += X * (Depth / 8);
		unsigned Result = 0;
		for (int C = 0; C < Depth / 8; ++C)
			Result |= static_cast<unsigned>(P[C]) << (C * 8);
		return Result;
	}
};

HBITMAP CapabilityColor(int Depth, void** Address)
{
	BITMAPINFO Info{};
	Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	Info.bmiHeader.biWidth = 16;
	Info.bmiHeader.biHeight = -16;
	Info.bmiHeader.biPlanes = 1;
	Info.bmiHeader.biBitCount = static_cast<WORD>(Depth);
	return CreateDIBSection(nullptr, &Info, DIB_RGB_COLORS, Address, nullptr, 0);
}

unsigned CapabilityBias = 0;

unsigned CapabilityPremultiply(unsigned Straight, unsigned Alpha)
{
	return (Straight * Alpha + CapabilityBias) / 255;
}

unsigned CapabilityStraight(unsigned Premultiplied, unsigned Alpha)
{
	return Alpha && Premultiplied ? (Premultiplied * 255 - CapabilityBias + Alpha - 1) / Alpha : 0;
}

unsigned CapabilityRgb555(unsigned Color)
{
	unsigned Result = 0;
	for (unsigned C = 0; C < 3; ++C)
	{
		const auto V = (Color >> (C * 8 + 3)) & 31u;
		Result |= ((V << 3) | (V >> 2)) << (C * 8);
	}
	return Result;
}

template<class TReceive>
void CapabilityChannelPass(const std::vector<std::pair<unsigned, unsigned>>& Cases, unsigned Pass, HDC Dc, TReceive Receive)
{
	for (std::size_t Begin = 0; Begin < Cases.size(); Begin += 255)
	{
		void* Address = nullptr;
		TCapabilityBits Input(CapabilityColor(32, &Address));
		auto* Pixels = static_cast<DWORD*>(Address);
		std::fill_n(Pixels, 256, 0);
		Pixels[255] = 0xff173565;
		const auto Count = (std::min)(std::size_t{ 255 }, Cases.size() - Begin);
		const auto At = [&](std::size_t I)
		{
			return Pass ? (I * 73 + Pass * 17) % 255 : I;
		};
		const auto Source = [&](unsigned A, unsigned C)
		{
			const unsigned Other = (C * 73 + 17) % 256;
			const unsigned B = Pass == 3 ? Other : Pass == 2 ? 255 - C : C;
			const unsigned G = Pass == 1 ? Other : C;
			const unsigned R = Pass == 1 ? 255 - C : Pass == 2 ? Other : C;
			return (A << 24) | (R << 16) | (G << 8) | B;
		};
		for (std::size_t I = 0; I < Count; ++I)
		{
			const auto [A, C] = Cases[Begin + I];
			Pixels[At(I)] = Source(A, C);
		}
		TCapabilityList Images(ILC_COLOR32);
		PNG_CHECK(ImageList_Add(Images.Handle, Input.Handle, nullptr) == 0);
		IMAGEINFO Info{};
		PNG_CHECK(ImageList_GetImageInfo(Images.Handle, 0, &Info));
		const TCapabilityPlane Stored(Info.hbmImage, Dc);
		for (std::size_t I = 0; I < Count; ++I)
		{
			const auto [A, C] = Cases[Begin + I];
			const auto Location = At(I);
			const auto Actual =
				Stored.Value(Info.rcImage.left + static_cast<unsigned>(Location % 16), Info.rcImage.top + static_cast<unsigned>(Location / 16));
			Receive(Begin + I, Source(A, C), Actual, Location);
		}
	}
}

void NativePremultipliedCapability(HDC Dc)
{
	std::vector<std::pair<unsigned, unsigned>> Cases;
	for (unsigned A = 0; A <= 255; ++A)
		for (unsigned C = 0; C <= 255; ++C)
			Cases.emplace_back(A, C);
	std::vector<unsigned> Map(65536);
	CapabilityChannelPass(Cases, 0, Dc,
		[&](std::size_t I, unsigned Source, unsigned Actual, std::size_t Position)
		{
			const auto Alpha = Source >> 24, B = Actual & 255u, G = (Actual >> 8) & 255u, R = (Actual >> 16) & 255u;
			if ((Actual >> 24) != Alpha || B != G || G != R)
				std::fprintf(
					stderr, "NATIVE_ALPHA_CONTEXT_STOP pass=0 index=%zu position=%zu source=%08x actual=%08x\n", I, Position, Source, Actual);
			PNG_CHECK((Actual >> 24) == Alpha && B == G && G == R);
			Map[I] = B;
		});
	int Low = 0, High = 254;
	for (unsigned A = 0; A <= 255; ++A)
		for (unsigned C = 0; C <= 255; ++C)
		{
			const int P = Map[A * 256 + C], Product = A * C;
			Low = (std::max)(Low, 255 * P - Product);
			High = (std::min)(High, 255 * (P + 1) - 1 - Product);
		}
	if (Low > High)
		std::fprintf(stderr, "NATIVE_ALPHA_FORMULA_STOP bias_min=%d bias_max=%d\n", Low, High);
	PNG_CHECK(Low <= High);
	CapabilityBias = static_cast<unsigned>(Low);
	for (unsigned Pass = 1; Pass <= 3; ++Pass)
		CapabilityChannelPass(Cases, Pass, Dc,
			[&](std::size_t I, unsigned Source, unsigned Actual, std::size_t Position)
			{
				const auto Alpha = Source >> 24;
				unsigned Expected = Alpha << 24;
				for (unsigned C = 0; C < 3; ++C)
					Expected |= Map[Alpha * 256 + ((Source >> (C * 8)) & 255u)] << (C * 8);
				if (Actual != Expected)
					std::fprintf(stderr, "NATIVE_ALPHA_CONTEXT_STOP pass=%u index=%zu position=%zu source=%08x stored=%08x expected=%08x\n", Pass, I,
						Position, Source, Actual, Expected);
				PNG_CHECK(Actual == Expected);
			});
	for (unsigned A = 0; A <= 255; ++A)
	{
		std::printf("NATIVE_ALPHA_MAP alpha=%u values=", A);
		for (unsigned C = 0; C <= 255; ++C)
		{
			PNG_CHECK(Map[A * 256 + C] == CapabilityPremultiply(C, A));
			std::printf("%02x", Map[A * 256 + C]);
		}
		std::printf("\n");
	}
	std::vector<std::pair<unsigned, unsigned>> Desired, Input;
	unsigned Unreachable = 0;
	for (unsigned A = 0; A <= 255; ++A)
		for (unsigned C = 0; C <= A; ++C)
		{
			const auto Straight = CapabilityStraight(C, A);
			const bool Reachable = Straight <= 255 && Map[A * 256 + Straight] == C;
			if (!Reachable)
				++Unreachable;
			Desired.emplace_back(A, C);
			Input.emplace_back(A, Straight);
		}
	std::printf("NATIVE_ALPHA_FUNCTION pairs=65536 context_passes=4 channels=3 bias_min=%d bias_max=%d selected_bias=%u unreachable=%u\n", Low, High,
		CapabilityBias, Unreachable);
	PNG_CHECK(!Unreachable);
	CapabilityChannelPass(Input, 0, Dc,
		[&](std::size_t I, unsigned Source, unsigned Actual, std::size_t Position)
		{
			const auto [A, C] = Desired[I];
			const auto Expected = (A << 24) | (C << 16) | (C << 8) | C;
			if (Actual != Expected)
				std::fprintf(stderr, "NATIVE_PREMULTIPLIED_STOP index=%zu position=%zu alpha=%u cp=%u straight=%u stored=%08x expected=%08x\n", I,
					Position, A, C, Source & 255u, Actual, Expected);
			PNG_CHECK(Actual == Expected);
			const auto S = Source & 255u;
			PNG_CHECK(S == 0 || Map[A * 256 + S - 1] < C);
		});
	std::printf("NATIVE_PREMULTIPLIED_CAPABILITY alpha_values=256 valid_channel_pairs=32896 channels=3 native_storage_exact=1 minimal_inverse=1\n");
}

void NativeImageCapability()
{
	const auto Before = TImageGateInventory::Take("native-capability-before");
	unsigned Compared = 0;
	{
		TImageGateRender Direct({ 16, 16 }), Restored({ 16, 16 }), Listed({ 16, 16 }), Transparent({ 16, 16 }), ManagedOutput({ 16, 16 });
		TUiContext Ui;
		NativePremultipliedCapability(Direct.Dc);
		for (unsigned Kind = 0; Kind < 7; ++Kind)
		{
			const bool Mono = Kind == 0, Alpha = Kind == 2 || Kind == 3 || Kind == 5;
			const char* Name = Mono ? "mono"
				: Kind == 1         ? "color-xor"
				: Kind == 2         ? "bitmap-straight"
				: Kind == 3         ? "bitmap-premultiplied"
				: Kind == 4         ? "icon-zero-alpha"
				: Kind == 5         ? "icon-alpha"
									: "bitmap-opaque";
			std::array<BYTE, 64> Planes{};
			for (unsigned Y = 0; Y < 16; ++Y)
				for (unsigned X = 0; X < 16; ++X)
				{
					if ((!Alpha && X % 4 >= 2) || (Alpha && X % 4 == 3))
						Planes[Y * 2 + X / 8] |= static_cast<BYTE>(128u >> (X % 8));
					if (Mono && X % 2)
						Planes[32 + Y * 2 + X / 8] |= static_cast<BYTE>(128u >> (X % 8));
				}
			TCapabilityBits Mask(CreateBitmap(16, Mono ? 32 : 16, 1, 1, Planes.data()));
			void* Address = nullptr;
			std::optional<TCapabilityBits> Color;
			if (!Mono)
				Color.emplace(CapabilityColor(Kind == 1 ? 24 : 32, &Address));
			std::array<DWORD, 4> Source{};
			constexpr std::array<DWORD, 4> AlphaSource{ 0xff653515u, 0x80ad255bu, 0x005b3511u, 0x404785c9u };
			constexpr std::array<DWORD, 4> MaskSource{ 0x00173565u, 0x00d19f47u, 0u, 0x004335adu };
			for (unsigned X = 0; X < 4; ++X)
			{
				DWORD Pixel = Alpha ? AlphaSource[X] : MaskSource[X];
				if (Mono)
					Pixel = X % 2 ? 0xffffffu : 0;
				if (Kind == 3)
					for (unsigned C = 0; C < 3; ++C)
					{
						const auto Channel = CapabilityPremultiply((Pixel >> (C * 8)) & 255, Pixel >> 24);
						Pixel = (Pixel & ~(255u << (C * 8))) | (Channel << (C * 8));
					}
				if (Kind == 3 && X == 1)
					Pixel = 0xfe7f7f7f;
				Source[X] = Pixel;
			}
			if (!Mono)
				for (unsigned Y = 0; Y < 16; ++Y)
					for (unsigned X = 0; X < 16; ++X)
					{
						auto* P = static_cast<BYTE*>(Address) + (Y * 16 + X) * (Kind == 1 ? 3 : 4);
						for (unsigned C = 0; C < (Kind == 1 ? 3u : 4u); ++C)
							P[C] = static_cast<BYTE>(Source[X % 4] >> (C * 8));
					}
			const ICONINFO OriginalInfo{ TRUE, 0, 0, Mask.Handle, Color ? Color->Handle : nullptr };
			TCapabilityIcon Original(OriginalInfo);
			ICONINFO Snapshot{};
			PNG_CHECK(GetIconInfo(Original.Handle, &Snapshot));
			TCapabilityBits SnapshotMask(Snapshot.hbmMask);
			std::optional<TCapabilityBits> SnapshotColor;
			if (Snapshot.hbmColor)
				SnapshotColor.emplace(Snapshot.hbmColor);
			TCapabilityIcon Reconstructed(Snapshot);
			for (const auto Depth : { ILC_COLOR16, ILC_COLOR24, ILC_COLOR32 })
			{
				std::array<BYTE, 32> MaskBits{};
				std::array<DWORD, 4> NativePixels{}, Premultiplied{};
				std::array<bool, 4> Masked{};
				for (unsigned X = 0; X < 4; ++X)
				{
					const auto S = Source[X];
					const unsigned A = Alpha ? S >> 24 : 255;
					const bool ExplicitMask = Alpha ? X == 3 : X >= 2;
					Masked[X] = ExplicitMask || (Alpha && (Depth == 32 ? A == 0 : A < 128));
					unsigned Straight = 0, Premul = 0;
					for (unsigned C = 0; C < 3; ++C)
					{
						const unsigned V = (S >> (C * 8)) & 255;
						Straight |= (Kind == 3 ? CapabilityStraight(V, A) : V) << (C * 8);
						Premul |= (Kind == 3 ? V : CapabilityPremultiply(V, A)) << (C * 8);
					}
					NativePixels[X] = Masked[X] ? 0u : Straight | (Depth == 32 ? A << 24 : 0u);
					Premultiplied[X] = Masked[X] ? 0u : Premul | (A << 24);
				}
				void* Data = nullptr;
				TCapabilityBits Projected(CapabilityColor(Depth == 32 ? 32 : 24, &Data));
				for (unsigned Y = 0; Y < 16; ++Y)
					for (unsigned X = 0; X < 16; ++X)
					{
						auto* P = static_cast<BYTE*>(Data) + (Y * 16 + X) * (Depth == 32 ? 4 : 3);
						for (unsigned C = 0; C < (Depth == 32 ? 4u : 3u); ++C)
							P[C] = static_cast<BYTE>(NativePixels[X % 4] >> (C * 8));
						if (Masked[X % 4])
							MaskBits[Y * 2 + X / 8] |= static_cast<BYTE>(128u >> (X % 8));
					}
				TCapabilityBits NativeMask(CreateBitmap(16, 16, 1, 1, MaskBits.data()));
				auto Managed = MakeComponent<TImageList>(TConstructionContext(Ui), (TPixelSize{ 16, 16 }),
					Depth == 16       ? TImageColorDepth::Color16
						: Depth == 24 ? TImageColorDepth::Color24
									  : TImageColorDepth::Color32);
				if (Kind == 1)
				{
					const auto BeforeView = Managed->AcquireNativeView(TDpi(96));
					const auto BeforeHandle = BeforeView.GetHandle();
					PNG_CHECK(Throws<TImageError>(
						[&]
						{
							Managed->AddBitmap(Color->Handle, TBitmapAlphaMode::Straight);
						}));
					PNG_CHECK(Throws<std::runtime_error>(
						[&]
						{
							Managed->AddIcon(nullptr);
						}));
					PNG_CHECK(Managed->GetCount() == 0 && Managed->AcquireNativeView(TDpi(96)).GetHandle() == BeforeHandle);
				}
				const auto Import = [&]
				{
					if (Kind == 2 || Kind == 3 || Kind == 6)
						return Managed->AddBitmap(Color->Handle,
							Kind == 2       ? TBitmapAlphaMode::Straight
								: Kind == 3 ? TBitmapAlphaMode::Premultiplied
											: TBitmapAlphaMode::Opaque,
							Mask.Handle);
					return Managed->AddIcon(Original.Handle);
				};
				PNG_CHECK(Import() == 0);
				const auto Canonical = Managed->GetImages();
				PNG_CHECK(Canonical.GetCount() == 1);
				const auto& SourceEntry = Canonical.GetAsset(0).GetVariant(0);
				PNG_CHECK(SourceEntry.GetDestinationDependentPixelCount() == ((Kind == 0 || Kind == 1 || Kind == 4) ? 64u : 0u));
				if (Mono)
				{
					const auto View = std::get<TMonochromeIconView>(SourceEntry.GetSource());
					PNG_CHECK(std::equal(View.AndMask.begin(), View.AndMask.end(), reinterpret_cast<const std::byte*>(Planes.data())));
					PNG_CHECK(std::equal(View.XorMask.begin(), View.XorMask.end(), reinterpret_cast<const std::byte*>(Planes.data() + 32)));
				}
				else if (Kind == 2 || Kind == 3 || Kind == 6)
				{
					const auto View = std::get<TBitmapImageView>(SourceEntry.GetSource());
					const auto Channels = Kind == 6 ? 3u : 4u;
					for (unsigned I = 0; I < 256; ++I)
						for (unsigned C = 0; C < Channels; ++C)
							PNG_CHECK(std::to_integer<unsigned>(View.Pixels[I * Channels + C]) == ((Source[I % 4] >> (C * 8)) & 255u));
				}
				else
				{
					const auto View = std::get<TColorIconView>(SourceEntry.GetSource());
					const TCapabilityPlane SourcePixels(Snapshot.hbmColor, Direct.Dc);
					PNG_CHECK(View.Format == TImagePixelFormat::Bgra32);
					for (unsigned Y = 0; Y < 16; ++Y)
						for (unsigned X = 0; X < 16; ++X)
							for (unsigned C = 0; C < 4; ++C)
								PNG_CHECK(
									std::to_integer<unsigned>(View.Pixels[(Y * 16 + X) * 4 + C]) == ((SourcePixels.Value(X, Y) >> (C * 8)) & 255u));
				}
				TCapabilityList Images(Depth);
				PNG_CHECK(ImageList_Add(Images.Handle, Projected.Handle, NativeMask.Handle) == 0);
				IMAGEINFO Info{};
				PNG_CHECK(ImageList_GetImageInfo(Images.Handle, 0, &Info));
				const TCapabilityPlane Stored(Info.hbmImage, Direct.Dc), StoredMask(Info.hbmMask, Direct.Dc);
				PNG_CHECK(Stored.Depth == Depth);
				for (unsigned Y = 0; Y < 16; ++Y)
					for (unsigned X = 0; X < 16; ++X)
					{
						const auto S = NativePixels[X % 4] & 0xffffffu;
						const auto Expected = Depth == 32 ? Premultiplied[X % 4]
							: Depth == 24                 ? S
														  : (((S >> 19) & 31) << 10) | (((S >> 11) & 31) << 5) | ((S >> 3) & 31);
						const auto Actual = Stored.Value(Info.rcImage.left + X, Info.rcImage.top + Y);
						const auto MaskValue = StoredMask.Value(Info.rcImage.left + X, Info.rcImage.top + Y);
						const unsigned ExpectedMask = Masked[X % 4] ? 1u : 0u;
						if (Actual != Expected || MaskValue != ExpectedMask)
							std::fprintf(stderr,
								"NATIVE_PROJECTION_STORAGE_STOP kind=%s depth=%u x=%u y=%u input=%08lx stored=%08x expected=%08lx mask=%u expected_mask=%u\n",
								Name, Depth, X, Y, NativePixels[X % 4], Actual, Expected, MaskValue, static_cast<unsigned>(Masked[X % 4]));
						PNG_CHECK(Actual == Expected && MaskValue == ExpectedMask);
					}
				for (const auto Background : { 0x000000u, 0xffffffu, 0x173b65u, 0xd19f47u })
				{
					for (auto* Output : { &Direct, &Restored, &Listed, &Transparent, &ManagedOutput })
						std::fill_n(Output->Pixels, 256, Background);
					PNG_CHECK(DrawIconEx(Direct.Dc, 0, 0, Original.Handle, 16, 16, 0, nullptr, DI_NORMAL));
					PNG_CHECK(DrawIconEx(Restored.Dc, 0, 0, Reconstructed.Handle, 16, 16, 0, nullptr, DI_NORMAL));
					PNG_CHECK(ImageList_Draw(Images.Handle, 0, Listed.Dc, 0, 0, ILD_NORMAL));
					PNG_CHECK(ImageList_Draw(Images.Handle, 0, Transparent.Dc, 0, 0, ILD_TRANSPARENT));
					PNG_CHECK(ImageList_Draw(Managed->AcquireNativeView(TDpi(96)).GetHandle(), 0, ManagedOutput.Dc, 0, 0, ILD_NORMAL));
					PNG_CHECK(GdiFlush());
					for (unsigned Y = 0; Y < 16; ++Y)
						for (unsigned X = 0; X < 16; ++X)
						{
							const auto Offset = Y * 16 + X;
							const auto A = Direct.Pixels[Offset] & 0xffffffu, B = Restored.Pixels[Offset] & 0xffffffu;
							const auto C = Listed.Pixels[Offset] & 0xffffffu, T = Transparent.Pixels[Offset] & 0xffffffu;
							unsigned Expected = Background;
							if (!Masked[X % 4])
							{
								if (Depth == 16)
									Expected = CapabilityRgb555(NativePixels[X % 4]);
								else if (Depth == 24)
									Expected = NativePixels[X % 4] & 0xffffffu;
								else
								{
									Expected = 0;
									const auto P = Premultiplied[X % 4];
									const auto AlphaValue = P >> 24;
									for (unsigned Channel = 0; Channel < 3; ++Channel)
									{
										const unsigned Dest = (Background >> (Channel * 8)) & 255u;
										const unsigned Contribution = (Dest * (255 - AlphaValue) + 127) / 255;
										const unsigned Rounded = ((P >> (Channel * 8)) & 255u) + Contribution;
										Expected |= Rounded << (Channel * 8);
									}
								}
							}
							if (A != B || C != Expected || T != Expected)
								std::fprintf(stderr,
									"NATIVE_PROJECTION_DRAW_STOP kind=%s depth=%u x=%u y=%u masked=%u background=%06x original=%06lx reconstructed=%06lx normal=%06lx transparent=%06lx expected=%06x\n",
									Name, Depth, X, Y, static_cast<unsigned>(Masked[X % 4]), Background, A, B, C, T, Expected);
							const auto Product = ManagedOutput.Pixels[Offset] & 0xffffffu;
							if (Product != Expected)
								std::fprintf(stderr, "MANAGED_IMAGE_PIXEL_STOP kind=%s depth=%u x=%u y=%u actual=%06lx expected=%06x\n", Name, Depth,
									X, Y, Product, Expected);
							PNG_CHECK(A == B && C == Expected && T == Expected && Product == Expected);
							++Compared;
						}
				}
				std::printf("NATIVE_PROJECTION_ORACLE kind=%s depth=%u storage_mask_exact=1 backgrounds=4 rendering_exact=1\n", Name, Depth);
			}
		}
	}
	const auto After = TImageGateInventory::Take("native-capability-after");
	PNG_CHECK(Before.Gdi == After.Gdi && Before.User == After.User && Before.Windows == After.Windows);
	PNG_CHECK(Compared == 7 * 3 * 4 * 256);
	std::printf(
		"NATIVE_PROJECTION_ORACLE_TOTAL compared=%u source_reconstruction_exact=1 resource_balanced=1 consumer_rule=transparent_xor\n", Compared);
}
