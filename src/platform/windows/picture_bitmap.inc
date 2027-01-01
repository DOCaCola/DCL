namespace Detail
{
	struct TPictureBitmap
	{
		TImageBitmaps Image;
		TImageMemoryDc Source;
		const TPixelSize Size;
		std::span<std::byte> Pixels;

		explicit TPictureBitmap(TPixelSize Dimensions)
			: Size(Dimensions)
		{
			// A top-down 32-bit DIB has a LONG byte stride. Verify the actual
			// allocation before exposing it as a contiguous pixel span.
			const std::uint64_t Stride = static_cast<std::uint64_t>(Size.Width) * 4;
			if (Stride > LONG_MAX || Stride * Size.Height > PTRDIFF_MAX)
				PngError(TImageErrorCode::LimitExceeded, "Picture does not fit a bitmap.");
			BITMAPINFO Info{};
			Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			Info.bmiHeader.biWidth = Size.Width;
			Info.bmiHeader.biHeight = -Size.Height;
			Info.bmiHeader.biPlanes = 1;
			Info.bmiHeader.biBitCount = 32;
			void* Address{};
			Image.Bitmap = CreateDIBSection(nullptr, &Info, DIB_RGB_COLORS, &Address, nullptr, 0);
			ImageResult(Image.Bitmap != nullptr, "Create picture DIB.");
			++ImageResourcesCreated[5];
			const auto Actual = ImageBitmap(Image.Bitmap);
			ImageResult(Actual.bmWidth == Size.Width && Actual.bmHeight == Size.Height && Actual.bmWidthBytes == static_cast<LONG>(Stride),
				"Picture DIB size mismatch.");
			Pixels = { static_cast<std::byte*>(Address), static_cast<std::size_t>(Stride) * Size.Height };
		}

		void Draw(HDC Dc, TPixelBounds Bounds) const
		{
			ValidatePixelBounds(Bounds);
			TCanvasDcScope Saved(Source.Handle);
			CanvasSelect(Source.Handle, Image.Bitmap);
			ImageResult(GdiAlphaBlend(Dc, Bounds.Left, Bounds.Top, Bounds.Width, Bounds.Height, Source.Handle, 0, 0, Size.Width, Size.Height,
							{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }) != FALSE,
				"Paint picture.");
		}
	};

	namespace
	{
		// Read rows in increasing order. WIC needs only a strip, and an
		// uncompressed bitmap can be read directly from the immutable entry.
		template<typename F>
		void ProjectPictureRows(TPixelSize Source, unsigned Channels, TBitmapAlphaMode Alpha, std::span<const std::byte> Mask, bool Opaque, F&& Read,
			TPictureBitmap& Target)
		{
			const auto Width = static_cast<std::size_t>(Source.Width);
			std::vector<std::byte> Row(Width * 4);
			ImageScaling::ScaleRows(Source, Target.Size, Target.Pixels,
				[&](int Y) -> std::span<const std::byte>
				{
					const auto Bytes = Read(Y);
					if (!Opaque && Mask.empty() && Alpha == TBitmapAlphaMode::Premultiplied)
						return Bytes;
					for (std::size_t X = 0; X < Width; ++X)
					{
						const bool Hidden = !Opaque && !Mask.empty() && (PngByte(Mask[Y * ((Width + 7) / 8) + X / 8]) & (128u >> (X % 8)));
						const auto A = Alpha == TBitmapAlphaMode::Opaque ? 255u : PngByte(Bytes[X * Channels + 3]);
						for (unsigned C = 0; C < 3; ++C)
						{
							const auto V = PngByte(Bytes[X * Channels + C]);
							const auto Color = Opaque && Alpha == TBitmapAlphaMode::Premultiplied ? ImageStraight(V, A)
								: !Opaque && Alpha == TBitmapAlphaMode::Straight                  ? ImagePremultiply(V, A)
																								  : V;
							Row[X * 4 + C] = static_cast<std::byte>(Hidden ? 0u : Color);
						}
						Row[X * 4 + 3] = static_cast<std::byte>(Hidden ? 0u : Opaque ? 255u : A);
					}
					return Row;
				});
		}

		void RenderPicture(const TImageEntry& Entry, bool Transparent, TPictureBitmap& Target)
		{
			const TPixelSize Size{ Entry.GetWidth(), Entry.GetHeight() };
			const auto Source = Entry.GetSource();
			if (const auto* Png = std::get_if<TPngImageView>(&Source))
			{
				const auto Info = TImageAccess::VerifiedPng(Entry);
				WithPngFrame(Png->Png, Info,
					[&](IWICBitmapFrameDecode& Frame)
					{
						const auto Channels = Info.Bits / 8;
						const auto Stride = static_cast<UINT>(Size.Width) * Channels;
						const int Rows = std::min(Size.Height, static_cast<int>(std::min(32u, UINT_MAX / Stride)));
						std::vector<std::byte> Block(static_cast<std::size_t>(Stride) * Rows);
						ProjectPictureRows(
							Size, Channels, Channels == 3 ? TBitmapAlphaMode::Opaque : TBitmapAlphaMode::Straight, {}, false,
							[&](int Y)
							{
								if (Y % Rows == 0)
								{
									const WICRect Rect{ 0, Y, Size.Width, std::min(Rows, Size.Height - Y) };
									PngResult(Frame.CopyPixels(&Rect, Stride, static_cast<UINT>(Block.size()), reinterpret_cast<BYTE*>(Block.data())),
										"WIC picture strip decode failed.");
								}
								return std::span(Block).subspan(static_cast<std::size_t>(Y % Rows) * Stride, Stride);
							},
							Target);
					});
			}
			else if (const auto* Bitmap = std::get_if<TBitmapImageView>(&Source))
			{
				const unsigned Channels = Bitmap->Alpha == TBitmapAlphaMode::Opaque ? 3 : 4;
				const auto Stride = static_cast<std::size_t>(Size.Width) * Channels;
				ProjectPictureRows(
					Size, Channels, Bitmap->Alpha, Bitmap->Mask.value_or(std::span<const std::byte>{}), !Transparent,
					[&](int Y)
					{
						return Bitmap->Pixels.subspan(Stride * Y, Stride);
					},
					Target);
			}
			else
			{
				const auto Icon = SourceRaster(Entry);
				const auto Stride = static_cast<std::size_t>(Size.Width) * (Icon.Data.Depth / 8);
				ProjectPictureRows(
					Size, Icon.Data.Depth / 8, Icon.Alpha, Icon.Mask, false,
					[&](int Y)
					{
						return std::span(Icon.Data.Pixels).subspan(Stride * Y, Stride);
					},
					Target);
			}
		}

		std::shared_ptr<TPictureBitmap> PictureBitmap(const TImageEntry& Entry, bool Transparent, TPixelSize Size)
		{
			auto Bitmap = std::make_shared<TPictureBitmap>(Size);
			RenderPicture(Entry, Transparent, *Bitmap);
			return Bitmap;
		}
	}
}
