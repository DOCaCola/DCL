namespace Detail
{
	namespace
	{
		void CheckImageSize(TPixelSize);

		struct TImageMemoryDc
		{
			HDC Handle = CreateCompatibleDC(nullptr);

			TImageMemoryDc()
			{
				ImageResult(Handle != nullptr, "CreateCompatibleDC image memory failed.");
				++ImageResourcesCreated[8];
			}

			~TImageMemoryDc()
			{
				if (!DeleteDC(Handle))
					FatalNativeCleanup();
				++ImageResourcesReleased[8];
			}
		};

		std::vector<std::byte> ReadImageBitmap(HBITMAP Bitmap, TPixelSize Size, unsigned Depth)
		{
			const auto Object = ImageBitmap(Bitmap);
			ImageDimensions(Object, Size, Depth == 1);
			const auto Stride = ((static_cast<std::size_t>(Size.Width) * Depth + 31) / 32) * 4;
			std::vector<std::byte> Raw(Stride * Size.Height);

			struct TInfo
			{
				BITMAPINFOHEADER Header{};
				RGBQUAD Colors[2]{};
			} Format;

			Format.Header.biSize = sizeof(BITMAPINFOHEADER);
			Format.Header.biWidth = Size.Width;
			Format.Header.biHeight = -Size.Height;
			Format.Header.biPlanes = 1;
			Format.Header.biBitCount = static_cast<WORD>(Depth);
			Format.Colors[1] = { 255, 255, 255, 0 };
			TImageMemoryDc Dc;
			if (GetDIBits(Dc.Handle, Bitmap, 0, Size.Height, Raw.data(), reinterpret_cast<BITMAPINFO*>(&Format), DIB_RGB_COLORS) != Size.Height)
				throw TImageError(
					TImageErrorCode::NativeProjectionFailed, "GetDIBits image bitmap readback failed.", static_cast<std::int32_t>(GetLastError()));
			const auto Tight = Depth == 1 ? (static_cast<std::size_t>(Size.Width) + 7) / 8 : static_cast<std::size_t>(Size.Width) * (Depth / 8);
			std::vector<std::byte> Result(Tight * Size.Height);
			for (int Y = 0; Y < Size.Height; ++Y)
				std::copy_n(Raw.data() + Y * Stride, Tight, Result.data() + Y * Tight);
			if (Depth == 1 && Size.Width % 8)
				for (int Y = 0; Y < Size.Height; ++Y)
					Result[Y * Tight + Tight - 1] &= static_cast<std::byte>(255u << (8 - Size.Width % 8));
			return Result;
		}

		TImageEntry SnapshotIcon(HICON Icon, TPixelSize Size)
		{
			CheckImageSize(Size);
			TIconInfo Info(Icon);
			if (!Info.Value.fIcon)
				PngError(TImageErrorCode::UnrepresentableSource, "Image source must be an icon.");
			if (Info.Value.hbmColor)
			{
				const auto Object = ImageBitmap(Info.Value.hbmColor);
				ImageDimensions(Object, Size);
				const auto Depth = Object.bmPlanes * Object.bmBitsPixel == 32 ? 32u : 24u;
				const auto Pixels = ReadImageBitmap(Info.Value.hbmColor, Size, Depth), Mask = ReadImageBitmap(Info.Value.hbmMask, Size, 1);
				return TImageEntry(
					TColorIconView{ Size.Width, Size.Height, Depth == 32 ? TImagePixelFormat::Bgra32 : TImagePixelFormat::Bgr24, Pixels, Mask });
			}
			if (Size.Height > INT_MAX / 2)
				PngError(TImageErrorCode::LimitExceeded, "Icon mask height exceeds the native bitmap range.");
			const TPixelSize MaskSize{ Size.Width, Size.Height * 2 };
			auto Mask = ReadImageBitmap(Info.Value.hbmMask, MaskSize, 1);
			const auto Half = Mask.size() / 2;
			return TImageEntry(TMonochromeIconView{ Size.Width, Size.Height, std::span(Mask).first(Half), std::span(Mask).subspan(Half) });
		}

		TImageEntry SnapshotBitmap(HBITMAP Bitmap, HBITMAP Mask, TBitmapAlphaMode Alpha, TPixelSize Size)
		{
			const auto Object = ImageBitmap(Bitmap);
			ImageDimensions(Object, Size);
			if (Alpha != TBitmapAlphaMode::Opaque && Object.bmPlanes * Object.bmBitsPixel != 32)
				throw TImageError(TImageErrorCode::DepthMismatch, "Alpha bitmap import requires 32-bit source data.");
			const auto Pixels = ReadImageBitmap(Bitmap, Size, Alpha == TBitmapAlphaMode::Opaque ? 24 : 32);
			std::optional<std::vector<std::byte>> Bits;
			if (Mask)
				Bits = ReadImageBitmap(Mask, Size, 1);
			return TImageEntry(
				TBitmapImageView{ Size.Width, Size.Height, Alpha, Pixels, Bits ? std::optional<std::span<const std::byte>>(*Bits) : std::nullopt });
		}

		struct TImageRaster
		{
			TDecodedImageReceipt Data;
			TBitmapAlphaMode Alpha;
			std::vector<std::byte> Mask;
		};

		TImageRaster SourceRaster(const TImageEntry& Entry)
		{
			const TPixelSize Size{ Entry.GetWidth(), Entry.GetHeight() };
			TImageRaster Result{ { Size, 32, {} }, TBitmapAlphaMode::Opaque, {} };
			const auto EmptyMask = [&]
			{
				return std::vector<std::byte>(static_cast<std::size_t>((static_cast<std::size_t>(Size.Width) + 7) / 8) * Size.Height);
			};
			const auto Copy = [&](std::span<const std::byte> Bytes)
			{
				return std::vector<std::byte>(Bytes.begin(), Bytes.end());
			};
			std::visit(
				[&](const auto& S)
				{
					using T = std::decay_t<decltype(S)>;
					if constexpr (std::same_as<T, TPngImageView>)
					{
						Result.Data = DecodeScannedPng(S.Png, TImageAccess::VerifiedPng(Entry));
						Result.Alpha = Result.Data.Depth == 32 ? TBitmapAlphaMode::Straight : TBitmapAlphaMode::Opaque;
						Result.Mask = EmptyMask();
					}
					else if constexpr (std::same_as<T, TColorIconView>)
					{
						Result.Data.Depth = S.Format == TImagePixelFormat::Bgr24 ? 24 : 32;
						Result.Data.Pixels = Copy(S.Pixels);
						Result.Mask = Copy(S.AndMask);
						if (Result.Data.Depth == 32)
							for (std::size_t I = 3; I < S.Pixels.size(); I += 4)
								if (S.Pixels[I] != std::byte{ 0 })
								{
									Result.Alpha = TBitmapAlphaMode::Straight;
									break;
								}
					}
					else if constexpr (std::same_as<T, TMonochromeIconView>)
					{
						Result.Data.Pixels.resize(static_cast<std::size_t>(Size.Width) * Size.Height * 4);
						Result.Mask = Copy(S.AndMask);
						for (int Y = 0; Y < Size.Height; ++Y)
							for (int X = 0; X < Size.Width; ++X)
							{
								const auto Bit =
									(PngByte(S.XorMask[static_cast<std::size_t>(Y) * ((static_cast<std::size_t>(Size.Width) + 7) / 8) + X / 8]) >>
										(7 - X % 8)) &
									1u;
								const auto Offset = (static_cast<std::size_t>(Y) * Size.Width + X) * 4;
								for (unsigned C = 0; C < 3; ++C)
									Result.Data.Pixels[Offset + C] = static_cast<std::byte>(Bit ? 255 : 0);
								Result.Data.Pixels[Offset + 3] = std::byte{ 255 };
							}
					}
					else
					{
						Result.Data.Depth = S.Alpha == TBitmapAlphaMode::Opaque ? 24 : 32;
						Result.Data.Pixels = Copy(S.Pixels);
						Result.Alpha = S.Alpha;
						Result.Mask = S.Mask ? Copy(*S.Mask) : EmptyMask();
					}
				},
				Entry.GetSource());
			return Result;
		}

		unsigned ImagePremultiply(unsigned Color, unsigned Alpha)
		{
			return (Color * Alpha + 128) / 255;
		}

		unsigned ImageStraight(unsigned Color, unsigned Alpha)
		{
			return Color && Alpha ? (255 * Color - 128 + Alpha - 1) / Alpha : 0;
		}

		TImageRaster ConsumerRaster(TImageRaster Source, TImageColorDepth Depth, TPixelSize Target)
		{
			const auto Original = Source.Data.Size;
			if (Original.Width != Target.Width || Original.Height != Target.Height)
			{
				const auto Channels = Source.Data.Depth / 8;
				const auto Stride = (static_cast<std::size_t>(Original.Width) + 7) / 8;
				std::vector<std::byte> Premultiplied(static_cast<std::size_t>(Original.Width) * Original.Height * 4);
				for (int Y = 0; Y < Original.Height; ++Y)
					for (int X = 0; X < Original.Width; ++X)
					{
						const auto Pixel = static_cast<std::size_t>(Y) * Original.Width + X, From = Pixel * Channels, To = Pixel * 4;
						const bool Masked = (PngByte(Source.Mask[static_cast<std::size_t>(Y) * Stride + X / 8]) & (128u >> (X % 8))) != 0;
						const auto Alpha = Masked ? 0u : Source.Alpha == TBitmapAlphaMode::Opaque ? 255u : PngByte(Source.Data.Pixels[From + 3]);
						for (unsigned C = 0; C < 3; ++C)
						{
							const auto Value = PngByte(Source.Data.Pixels[From + C]);
							Premultiplied[To + C] = static_cast<std::byte>(!Alpha     ? 0
									: Source.Alpha == TBitmapAlphaMode::Premultiplied ? Value
																					  : ImagePremultiply(Value, Alpha));
						}
						Premultiplied[To + 3] = static_cast<std::byte>(Alpha);
					}
				Source.Data = { Target, 32, ScaleImagePixels(Premultiplied, { Original.Width, Original.Height }, { Target.Width, Target.Height }) };
				Source.Alpha = TBitmapAlphaMode::Premultiplied;
				Source.Mask = std::vector<std::byte>(static_cast<std::size_t>((static_cast<std::size_t>(Target.Width) + 7) / 8) * Target.Height);
			}
			const auto Size = Source.Data.Size;
			TImageRaster Result{ { Size, Depth == TImageColorDepth::Color32 ? 32u : 24u, {} }, TBitmapAlphaMode::Straight, std::move(Source.Mask) };
			const auto Channels = Result.Data.Depth / 8, SourceChannels = Source.Data.Depth / 8;
			Result.Data.Pixels.resize(static_cast<std::size_t>(Size.Width) * Size.Height * Channels);
			const auto MaskStride = (static_cast<std::size_t>(Size.Width) + 7) / 8;
			for (int Y = 0; Y < Size.Height; ++Y)
				for (int X = 0; X < Size.Width; ++X)
				{
					const auto From = (static_cast<std::size_t>(Y) * Size.Width + X) * SourceChannels,
							   To = (static_cast<std::size_t>(Y) * Size.Width + X) * Channels;
					const auto Alpha = Source.Alpha == TBitmapAlphaMode::Opaque ? 255u : PngByte(Source.Data.Pixels[From + 3]);
					const auto MaskOffset = static_cast<std::size_t>(Y) * MaskStride + X / 8;
					const auto Bit = 128u >> (X % 8);
					const bool Masked = (PngByte(Result.Mask[MaskOffset]) & Bit) || (Channels == 4 ? Alpha == 0 : Alpha < 128);
					if (Masked)
						Result.Mask[MaskOffset] |= static_cast<std::byte>(Bit);
					for (unsigned C = 0; C < 3; ++C)
					{
						const auto Value = PngByte(Source.Data.Pixels[From + C]);
						Result.Data.Pixels[To + C] = static_cast<std::byte>(Masked ? 0
								: Source.Alpha == TBitmapAlphaMode::Premultiplied  ? ImageStraight(Value, Alpha)
																				   : Value);
					}
					if (Channels == 4)
						Result.Data.Pixels[To + 3] = static_cast<std::byte>(Masked ? 0 : Alpha);
				}
			return Result;
		}

		TImageRaster ConsumerRaster(const TImageEntry& Entry, TImageColorDepth Depth, TPixelSize Target)
		{
			return ConsumerRaster(SourceRaster(Entry), Depth, Target);
		}

		TImageBitmaps ImageColorBitmap(const TDecodedImageReceipt& Data)
		{
			TImageBitmaps Result;
			BITMAPINFO Format{};
			Format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			Format.bmiHeader.biWidth = Data.Size.Width;
			Format.bmiHeader.biHeight = -Data.Size.Height;
			Format.bmiHeader.biPlanes = 1;
			Format.bmiHeader.biBitCount = static_cast<WORD>(Data.Depth);
			const auto Stride = (static_cast<std::size_t>(Data.Size.Width) * (Data.Depth / 8) + 3) & ~std::size_t{ 3 };
			void* Address = nullptr;
			Result.Bitmap = CreateDIBSection(nullptr, &Format, DIB_RGB_COLORS, &Address, nullptr, 0);
			ImageResult(Result.Bitmap != nullptr, "CreateDIBSection image projection failed.");
			++ImageResourcesCreated[5];
			std::fill_n(static_cast<std::byte*>(Address), Stride * Data.Size.Height, std::byte{ 0 });
			for (int Y = 0; Y < Data.Size.Height; ++Y)
				std::copy_n(Data.Pixels.data() + static_cast<std::size_t>(Y) * Data.Size.Width * (Data.Depth / 8),
					static_cast<std::size_t>(Data.Size.Width) * (Data.Depth / 8), static_cast<std::byte*>(Address) + Y * Stride);
			return Result;
		}

		TImageBitmaps ImageBitmaps(const TImageRaster& Source)
		{
			const auto& Data = Source.Data;
			auto Result = ImageColorBitmap(Data);
			const auto Tight = (static_cast<std::size_t>(Data.Size.Width) + 7) / 8,
					   NativeStride = ((static_cast<std::size_t>(Data.Size.Width) + 15) / 16) * 2;
			std::vector<std::byte> Mask(static_cast<std::size_t>(NativeStride) * Data.Size.Height);
			for (int Y = 0; Y < Data.Size.Height; ++Y)
				std::copy_n(Source.Mask.data() + Y * Tight, Tight, Mask.data() + Y * NativeStride);
			Result.Mask = CreateBitmap(Data.Size.Width, Data.Size.Height, 1, 1, Mask.data());
			ImageResult(Result.Mask != nullptr, "CreateBitmap image mask failed.");
			++ImageResourcesCreated[6];
			return Result;
		}

	}

	TDecodedImageReceipt TImageTestAccess::Project(const TImageEntry& Entry, TPixelSize Target, TImageColorDepth Depth)
	{
		return ConsumerRaster(Entry, Depth, { Target.Width, Target.Height }).Data;
	}
}
