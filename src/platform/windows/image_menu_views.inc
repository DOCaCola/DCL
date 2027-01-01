namespace Detail
{
	TMenuImage::~TMenuImage() noexcept
	{
		Storage.RequireCleanup();
		if (!DeleteObject(Bitmap))
			FatalNativeCleanup();
		++ImageResourcesReleased[5];
	}

	bool TMenuImage::Current() const noexcept
	{
		return Source && TImageAccess::State(*Source.Get())->ContentRevision == Revision;
	}

	std::shared_ptr<const TMenuImage> TImageAccess::CreateMenuImage(TViewSource& Source, TDpi Dpi, const TMenuImageRequest& Request)
	{
		const auto Projection = PrepareView(Source, Dpi, Request.Index);
		const auto Size = Projection->Pixels;
		const int Border = Request.Frame != CLR_NONE ? 2 : 0;
		const TPixelSize BitmapSize{ Size.Width + Border, Size.Height + Border };
		TImageProjectionReservation Storage(Source.State->Budget, static_cast<std::uint64_t>(BitmapSize.Width) * BitmapSize.Height * 4);
		TImageProjectionReservation Work(Source.State->Budget, ImagePixelBytes(BitmapSize, 32, 2) + NativeBitmapWorkBytes(BitmapSize, 32));
		auto Raster = [&]
		{
			if (Source.Depth == TImageColorDepth::Color32)
				return Projection->Rasters.front()->Raster;
			TResourceIcon Icon{ ImageList_GetIcon(Projection->Handle, 0, ILD_NORMAL) };
			ImageResult(Icon.Handle != nullptr, "ImageList_GetIcon menu projection failed.");
			++ImageResourcesCreated[9];
			TIconInfo Info(Icon.Handle);
			auto Pixels = ReadImageBitmap(Info.Value.hbmColor, Size, 24);
			auto Mask = ReadImageBitmap(Info.Value.hbmMask, Size, 1);
			return ConsumerRaster(
				TImageRaster{ { Size, 24, std::move(Pixels) }, TBitmapAlphaMode::Opaque, std::move(Mask) }, TImageColorDepth::Color32, Size);
		}();
		for (std::size_t I = 0; I < Raster.Data.Pixels.size(); I += 4)
		{
			auto* Pixel = Raster.Data.Pixels.data() + I;
			const auto Alpha = PngByte(Pixel[3]);
			if (Request.Disabled)
			{
				const auto Gray = DisabledImagePixel(PngByte(Pixel[2]), PngByte(Pixel[1]), PngByte(Pixel[0]), Alpha);
				std::memcpy(Pixel, &Gray, sizeof(Gray));
			}
			else
			{
				for (unsigned Channel = 0; Channel < 3; ++Channel)
					Pixel[Channel] = static_cast<std::byte>(ImagePremultiply(PngByte(Pixel[Channel]), Alpha));
			}
		}
		if (Request.Frame != CLR_NONE)
		{
			std::vector<std::byte> Framed(static_cast<std::size_t>(BitmapSize.Width) * BitmapSize.Height * 4);
			const auto Color = 0xff000000u | GetRValue(Request.Frame) << 16 | GetGValue(Request.Frame) << 8 | GetBValue(Request.Frame);
			for (int Y = 0; Y < BitmapSize.Height; ++Y)
			{
				auto* Row = Framed.data() + static_cast<std::size_t>(Y) * BitmapSize.Width * 4;
				if (Y == 0 || Y == BitmapSize.Height - 1)
				{
					for (int X = 0; X < BitmapSize.Width; ++X)
						std::memcpy(Row + X * 4, &Color, 4);
				}
				else
				{
					std::memcpy(Row, &Color, 4);
					std::memcpy(Row + 4, Raster.Data.Pixels.data() + static_cast<std::size_t>(Y - 1) * Size.Width * 4, Size.Width * 4);
					std::memcpy(Row + (BitmapSize.Width - 1) * 4, &Color, 4);
				}
			}
			Raster.Data.Size = BitmapSize;
			Raster.Data.Pixels.swap(Framed);
		}
		auto Bitmap = ImageColorBitmap(Raster.Data);
		Storage.SetMeasuredBytes(ImagePlaneBytes(Bitmap.Bitmap));
		Source.RequireCurrent();
		auto Result = std::make_shared<const TMenuImage>(Bitmap.Bitmap, Source.Self,
			Source.TargetRevision == Source.Revision ? Source.State->ContentRevision : Source.TargetRevision, Request, Dpi, Projection,
			std::move(Storage));
		Bitmap.Bitmap = nullptr;
		return Result;
	}

	std::shared_ptr<const TMenuImage> TImageAccess::MenuImage(
		const TMenuImageRequest& Request, TDpi Dpi, const std::shared_ptr<const TMenuImage>& Existing)
	{
		const auto Source = Request.Images;
		if (!Source || Request.Index < 0 || static_cast<std::size_t>(Request.Index) >= Source.Get()->GetCount())
			return {};
		const auto Revision = Source.Get()->State_->ContentRevision;
		if (Existing && Existing->Matches(Request, Dpi) && Existing->Revision == Revision)
			return Existing;
		if (const auto& Cached = Source.Get()->State_->PreparedMenus)
			for (const auto& Image : *Cached)
				if (Image->Matches(Request, Dpi) && Image->Revision == Revision)
					return Image;
		const auto List = Request.Action ? Request.Action.Get()->GetActionList() : TComponentRef<TActionList>{};
		TViewSource Prepared(*Source.Get(), Source.Get()->State_->Entries, Source.Get()->Size_, Source.Get()->DisplaySize_, Source.Get()->Depth_);
		auto Result = CreateMenuImage(Prepared, Dpi, Request);
		if (!Result->Current() ||
			(Request.Action.GetIdentity() &&
				(!Request.Action || !List || Request.Action.Get()->GetActionList().Get() != List.Get() ||
					List.Get()->GetImages().Get() != Source.Get() || Request.Action.Get()->GetImageIndex() != Request.Index)))
			throw TImageError(TImageErrorCode::Superseded, "Menu image preparation was superseded.");
		Source.Get()->State_->Views.insert(Source.Get()->State_->Views.end(), Prepared.Views.begin(), Prepared.Views.end());
		return Result;
	}

	std::shared_ptr<const TMenuImage> PrepareMenuImage(const TMenuImageRequest& Request, TDpi Dpi, const std::shared_ptr<const TMenuImage>& Existing)
	{
		return TImageAccess::MenuImage(Request, Dpi, Existing);
	}
}
