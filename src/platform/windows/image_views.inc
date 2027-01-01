namespace Detail
{
	struct TProjectedImageRaster
	{
		TImageProjectionReservation Storage;
		TImageRaster Raster;
		const TImageProjectionInfo Selection;

		TProjectedImageRaster(std::shared_ptr<TImageProjectionBudget> Budget, std::uint64_t Bytes, TImageProjectionInfo Info)
			: Storage(std::move(Budget), Bytes)
			, Selection(Info)
		{
		}
	};

	namespace
	{
		std::uint64_t RasterBytes(const TImageRaster& Raster)
		{
			return Raster.Data.Pixels.capacity() + Raster.Mask.capacity();
		}

		std::uint64_t SourceRasterBytes(const TImageEntry& Entry)
		{
			return ImagePixelBytes({ Entry.GetWidth(), Entry.GetHeight() }, 32, 1);
		}

		std::uint64_t ScalingWorkBytes(TPixelSize Source, TPixelSize Target)
		{
			if (Source == Target)
				return ImagePixelBytes(Source, 32, 1);
			using namespace ImageScaling;
			return ImagePixelBytes(Source, 32, 1) + static_cast<std::uint64_t>(Source.Width) * Source.Height * 4 +
				static_cast<std::uint64_t>(Target.Width) * Target.Height * 4 +
				(std::uint64_t(Source.Width) + Source.Height + 2 * (std::uint64_t(Target.Width) + Target.Height)) * sizeof(TTap) +
				(std::uint64_t(Target.Width) + Target.Height) * sizeof(TRange);
		}

		std::uint64_t NativeBitmapWorkBytes(TPixelSize Size, unsigned Bits)
		{
			const auto ColorStride = (static_cast<std::uint64_t>(Size.Width) * (Bits / 8) + 3) & ~3ull;
			const auto MaskStride = ((static_cast<std::uint64_t>(Size.Width) + 15) / 16) * 2;
			return static_cast<std::uint64_t>(Size.Height) * (ColorStride + 2 * MaskStride);
		}
	}

	struct TImageAccess::TViewSource
	{
		struct TDecoded
		{
			const TImageEntry* Entry;
			TImageProjectionReservation Storage;
			TImageRaster Raster;

			TDecoded(const TImageEntry& Value, const std::shared_ptr<TImageProjectionBudget>& Budget)
				: Entry(&Value)
				, Storage(Budget, SourceRasterBytes(Value))
			{
				// Adam7 visits every source pixel once and has fewer than 2H+7
				// filter bytes. The decoded pixel reservation covers the payload.
				TImageProjectionReservation Work(Budget, Value.GetKind() == TImageKind::Png ? 2ull * Value.GetHeight() + 7 : 0);
				Raster = SourceRaster(Value);
				Storage.SetMeasuredBytes(RasterBytes(Raster));
			}
		};

		TComponentRef<TImageList> Self;
		std::shared_ptr<TImageState> State;
		std::uint64_t Revision, TargetRevision;
		TPixelSize Size;
		TLogicalSize Display;
		TImageColorDepth Depth;
		TEntries Entries, Before;
		std::vector<TCachedImageView> Previous, Views;
		std::vector<std::shared_ptr<TImageProjection>> Prepared;
		std::vector<std::unique_ptr<TDecoded>> Decoded;

		enum class TMode
		{
			Existing,
			Candidate,
			Append
		};

		TViewSource(
			const TImageList& C, TEntries Values, TPixelSize Source, TLogicalSize Display, TImageColorDepth Color, TMode Mode = TMode::Existing)
			: Self(*const_cast<TImageList*>(&C))
			, State(C.State_)
			, Revision(State->Revision)
			, TargetRevision(Revision + static_cast<unsigned>(Mode == TMode::Candidate))
			, Size(Source)
			, Display(Display)
			, Depth(Color)
			, Entries(std::move(Values))
		{
			// Appending prepares just the new slot. No existing image needs remapping.
			if (Mode != TMode::Append)
			{
				Before = State->Entries;
				Previous = State->Views;
			}
			CheckImageProfile(Size, Display, Depth);
			CheckImageEntries(Entries, Size, Mode == TMode::Append ? State->Entries.size() : 0);
			if (Mode == TMode::Candidate)
				for (const auto& Asset : Entries)
					for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
					{
						const auto& Entry = Asset.GetVariant(I);
						const bool Known = std::any_of(Before.begin(), Before.end(),
							[&](const auto& Old)
							{
								for (std::size_t J = 0; J < Old.GetVariantCount(); ++J)
									if (Old.GetVariant(J) == Entry)
										return true;
								return false;
							});
						if (!Known)
							(void)Decode(Entry);
					}
			RequireCurrent();
		}

		void RequireCurrent() const
		{
			if (!Current(Self, State, Revision))
				throw TImageError(TImageErrorCode::Superseded, "Image view preparation was superseded.");
		}

		const TImageRaster& Decode(const TImageEntry& Entry)
		{
			for (const auto& Value : Decoded)
				if (*Value->Entry == Entry)
					return Value->Raster;
			auto Value = std::make_unique<TDecoded>(Entry, State->Budget);
			RequireCurrent();
			Decoded.push_back(std::move(Value));
			return Decoded.back()->Raster;
		}

		std::shared_ptr<const TProjectedImageRaster> Frame(std::size_t Index, TPixelSize Pixels)
		{
			const auto& Asset = Entries.at(Index);
			for (const auto& Cached : Previous)
				if (Cached.Revision == Revision)
					if (auto P = Cached.Projection.lock(); P && P->Pixels == Pixels && P->Depth == Depth)
					{
						const auto First = Cached.Slot < 0 ? 0 : static_cast<std::size_t>(Cached.Slot);
						for (std::size_t J = 0; J < P->Rasters.size(); ++J)
							if (Asset == Before.at(First + J))
								return P->Rasters[J];
					}
			for (std::size_t I = 0; I < Prepared.size(); ++I)
			{
				const auto& P = Prepared[I];
				if (P->Pixels != Pixels || P->Depth != Depth)
					continue;
				const auto First = Views[I].Slot < 0 ? 0 : static_cast<std::size_t>(Views[I].Slot);
				for (std::size_t J = 0; J < P->Rasters.size(); ++J)
					if (Asset == Entries.at(First + J))
						return P->Rasters[J];
			}
			const auto& Entry = SelectImageVariant(Asset, Pixels);
			const auto& Source = Decode(Entry);
			auto Result = std::make_shared<TProjectedImageRaster>(State->Budget,
				ImagePixelBytes(Pixels, Depth == TImageColorDepth::Color32 ? 32 : 24, 1),
				TImageProjectionInfo{ { Entry.GetWidth(), Entry.GetHeight() }, Pixels, Entry.GetKind(), Entry.GetDestinationDependentPixelCount() });
			TImageProjectionReservation Work(State->Budget, ScalingWorkBytes(Source.Data.Size, Pixels));
			Result->Raster = ConsumerRaster(Source, Depth, Pixels);
			Result->Storage.SetMeasuredBytes(RasterBytes(Result->Raster));
			RequireCurrent();
			return Result;
		}
	};

	TImageProjectionInfo TImageTestAccess::Describe(const TNativeImageView& View, std::size_t Slot)
	{
		return TImageAccess::Describe(View, Slot);
	}

	TImageProjectionInfo TImageAccess::Describe(const TNativeImageView& View, std::size_t Slot)
	{
		(void)View.GetHandle();
		return View.Projection_->Rasters.at(Slot)->Selection;
	}

	std::shared_ptr<TImageProjection> TImageAccess::PrepareView(TViewSource& Source, TDpi Dpi, int Slot)
	{
		Source.RequireCurrent();
		const auto Pixels = LogicalToPixels(Source.Display, Dpi);
		CheckProjectionSize(Pixels);
		if (Slot < -1 || (Slot >= 0 && static_cast<std::size_t>(Slot) >= Source.Entries.size()))
			throw std::out_of_range("Image view slot is outside its source.");
		const auto Count = Slot < 0 ? Source.Entries.size() : 1;
		const auto Remember = [&](std::shared_ptr<TImageProjection> P)
		{
			ValidateProjection(*P);
			Source.RequireCurrent();
			Source.Views.push_back({ Source.TargetRevision, Dpi, Slot, P });
			Source.Prepared.push_back(P);
			return P;
		};
		const auto SameAssets = [&](const TCachedImageView& Cached, const TEntries& Original)
		{
			if ((Slot < 0) != (Cached.Slot < 0))
				return false;
			const auto First = Cached.Slot < 0 ? 0 : static_cast<std::size_t>(Cached.Slot);
			for (std::size_t I = 0; I < Count; ++I)
				if (Source.Entries.at(Slot < 0 ? I : static_cast<std::size_t>(Slot)) != Original.at(First + I))
					return false;
			return true;
		};
		for (const auto& V : Source.Views)
			if (auto P = V.Projection.lock();
				P && P->Pixels == Pixels && P->Depth == Source.Depth && P->Count == Count && SameAssets(V, Source.Entries))
				return Remember(P);
		for (const auto& V : Source.Previous)
			if (V.Revision == Source.Revision)
				if (auto P = V.Projection.lock();
					P && P->Pixels == Pixels && P->Depth == Source.Depth && P->Count == Count && SameAssets(V, Source.Before))
					return Remember(P);
		// An empty list's real atlas is measured through an unpublished query cell.
		TImageProjectionReservation Native(Source.State->Budget, ImagePixelBytes(Pixels, ImageBits(Source.Depth), std::max<std::size_t>(Count, 1)));
		std::vector<std::shared_ptr<const TProjectedImageRaster>> Frames;
		Frames.reserve(Count);
		for (std::size_t I = 0; I < Count; ++I)
			Frames.push_back(Source.Frame(Slot < 0 ? I : static_cast<std::size_t>(Slot), Pixels));
		auto Result = Create(std::move(Native), Pixels, Source.Depth, Count);
		for (const auto& Frame : Frames)
		{
			TImageProjectionReservation Work(Source.State->Budget, NativeBitmapWorkBytes(Pixels, Frame->Raster.Data.Depth));
			auto Bitmap = ImageBitmaps(Frame->Raster);
			const auto Added = ConsumeImageFault(TImageFault::Add) ? -1 : ImageList_Add(Result->Handle, Bitmap.Bitmap, Bitmap.Mask);
			ImageResult(Added >= 0, "ImageList_Add failed.");
			MeasureProjection(*Result, ImagePixelBytes(Pixels, ImageBits(Source.Depth), Count));
			Source.RequireCurrent();
		}
		Result->Rasters = std::move(Frames);
		ValidateProjection(*Result);
		Source.RequireCurrent();
		Source.Views.push_back({ Source.TargetRevision, Dpi, Slot, Result });
		Source.Prepared.push_back(Result);
		return Result;
	}

	// A toolbar borrows both atlases as one DPI-specific projection. Other image-list users need only the normal atlas.
	void AddDisabledToolbarImage(TImageProjection& Disabled, const TImageRaster& Raster, const std::shared_ptr<TImageProjectionBudget>& Budget)
	{
		const auto Size = Disabled.Pixels;
		TImageProjectionReservation Work(Budget, ImagePixelBytes(Size, 32, 1) + NativeBitmapWorkBytes(Size, 32));
		TImageRaster Gray{ { Size, 32, std::vector<std::byte>(static_cast<std::size_t>(Size.Width) * Size.Height * 4) }, TBitmapAlphaMode::Straight,
			Raster.Mask };
		const auto Channels = Raster.Data.Depth / 8;
		for (int Y = 0; Y < Size.Height; ++Y)
			for (int X = 0; X < Size.Width; ++X)
			{
				const auto Index = static_cast<std::size_t>(Y) * Size.Width + X;
				const auto* Pixel = Raster.Data.Pixels.data() + Index * Channels;
				auto& Mask = Gray.Mask[static_cast<std::size_t>(Y) * ((Size.Width + 7) / 8) + X / 8];
				const auto Bit = static_cast<std::byte>(128u >> (X % 8));
				const bool Masked = (Mask & Bit) != std::byte{};
				const auto Alpha = Masked ? 0u : Channels == 4 ? PngByte(Pixel[3]) : 255u;
				if (Alpha)
				{
					const auto Value = DisabledImagePixel(PngByte(Pixel[2]), PngByte(Pixel[1]), PngByte(Pixel[0]), Alpha, TBitmapAlphaMode::Straight);
					if (Value >> 24)
						std::memcpy(Gray.Data.Pixels.data() + Index * 4, &Value, sizeof(Value));
					else
						Mask |= Bit;
				}
			}
		auto Bitmap = ImageBitmaps(Gray);
		ImageResult(ImageList_Add(Disabled.Handle, Bitmap.Bitmap, Bitmap.Mask) >= 0, "Adding disabled toolbar image failed.");
	}

	std::shared_ptr<TImageProjection> TImageAccess::ToolbarImages(const TImageList& Images, TDpi Dpi, TViewSource* Source)
	{
		auto View = Source ? PrepareView(*Source, Dpi) : Acquire(Images, Dpi);
		if (!View->Disabled)
		{
			const auto& Budget = Images.State_->Budget;
			TImageProjectionReservation Storage(Budget, ImagePixelBytes(View->Pixels, 32, std::max<std::size_t>(1, View->Count)));
			auto Disabled = Create(std::move(Storage), View->Pixels, TImageColorDepth::Color32, View->Count);
			for (const auto& Frame : View->Rasters)
				AddDisabledToolbarImage(*Disabled, Frame->Raster, Budget);
			if (View->Count)
				MeasureProjection(*Disabled);
			View->Disabled = std::move(Disabled);
		}
		return View;
	}

	void TImageAccess::Append(TImageList& Images, const TImageAsset& Entry)
	{
		const auto State = Images.State_;
		if (State->Revision == UINT64_MAX)
			throw std::overflow_error("Image revision exhausted.");
		const auto Index = State->Entries.size();
		TViewSource Source(Images, { Entry }, Images.Size_, Images.DisplaySize_, Images.Depth_, TViewSource::TMode::Append);
		const auto& Asset = Source.Entries.front();
		for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
			Source.Decode(Asset.GetVariant(I));

		// Once native insertion succeeds, publishing both vectors must not allocate.
		const auto ReserveSlot = [](auto& Values)
		{
			if (Values.size() == Values.capacity())
				Values.reserve(Values.size() + Values.size() / 2 + 1);
		};
		ReserveSlot(State->Entries);

		struct TAppend
		{
			std::shared_ptr<TImageProjection> View;
			std::shared_ptr<const TProjectedImageRaster> Raster;
		};

		std::vector<TAppend> Appends;
		for (const auto& Cached : State->Views)
		{
			if (Cached.Revision != Source.Revision || Cached.Slot >= 0)
				continue;
			auto View = Cached.Projection.lock();
			if (!View ||
				std::ranges::any_of(Appends,
					[&](const auto& Entry)
					{
						return Entry.View == View;
					}))
				continue;
			ValidateProjection(*View);
			ReserveSlot(View->Rasters);
			Appends.push_back({ View, Source.Frame(0, View->Pixels) });
		}
		Source.RequireCurrent();
		std::size_t Added = 0;
		try
		{
			for (const auto& [View, Frame] : Appends)
			{
				TImageProjectionReservation Work(State->Budget, NativeBitmapWorkBytes(View->Pixels, Frame->Raster.Data.Depth));
				auto Bitmap = ImageBitmaps(Frame->Raster);
				ImageResult(
					!ConsumeImageFault(TImageFault::Add) && ImageList_Add(View->Handle, Bitmap.Bitmap, Bitmap.Mask) >= 0, "ImageList_Add failed.");
				++Added;
				MeasureProjection(*View);
				if (View->Disabled)
				{
					AddDisabledToolbarImage(*View->Disabled, Frame->Raster, State->Budget);
					++View->Disabled->Count;
					MeasureProjection(*View->Disabled);
				}
			}
		}
		catch (...)
		{
			while (Added)
			{
				const auto& View = Appends[--Added].View;
				if (View->Disabled && View->Disabled->Count > Index)
				{
					if (!ImageList_Remove(View->Disabled->Handle, static_cast<int>(Index)))
						FatalNativeCleanup();
					--View->Disabled->Count;
					if (Index)
						MeasureProjection(*View->Disabled);
				}
				if (!ImageList_Remove(View->Handle, static_cast<int>(Index)))
					FatalNativeCleanup();
				if (Index)
					MeasureProjection(*View);
			}
			throw;
		}
		for (auto& [View, Frame] : Appends)
		{
			View->Rasters.push_back(std::move(Frame));
			++View->Count;
		}
		State->Entries.push_back(std::move(Source.Entries.front()));
		++State->Revision;
		std::erase_if(State->Views,
			[&](const auto& V)
			{
				return V.Revision != Source.Revision || V.Projection.expired();
			});
		for (auto& V : State->Views)
			V.Revision = State->Revision;
	}

	std::shared_ptr<TImageProjection> TImageAccess::Acquire(const TImageList& C, TDpi Dpi, int Slot)
	{
		const auto State = C.State_;
		State->Budget->CheckThread();
		std::erase_if(State->Views,
			[&](const auto& V)
			{
				return V.Revision != State->Revision || V.Projection.expired();
			});
		for (const auto& V : State->Views)
			if (V.Dpi == Dpi && V.Slot == Slot)
				if (auto P = V.Projection.lock())
				{
					ValidateProjection(*P);
					return P;
				}
		TViewSource Source(C, State->Entries, C.Size_, C.DisplaySize_, C.Depth_);
		auto Result = PrepareView(Source, Dpi, Slot);
		Source.RequireCurrent();
		State->Views.insert(State->Views.end(), Source.Views.begin(), Source.Views.end());
		return Result;
	}
}
