namespace Detail
{
	namespace
	{
		constexpr std::array<std::string_view, 6> ImageMembers{ "SourceWidth", "SourceHeight", "DisplayWidth", "DisplayHeight", "ColorDepth",
			"Images" };

		int ImageDimension(std::int64_t Value)
		{
			if (Value < 1 || Value > INT_MAX)
				throw std::out_of_range("Image dimensions must be positive integers.");
			return static_cast<int>(Value);
		}

		TPixelSize ImageSourceValues(std::span<const TPropertyValue> Values)
		{
			return { ImageDimension(std::get<std::int64_t>(Values[0])), ImageDimension(std::get<std::int64_t>(Values[1])) };
		}

		TLogicalSize ImageDisplayValues(std::span<const TPropertyValue> Values)
		{
			const auto Pair = ImageSourceValues(Values.subspan(2));
			return { Pair.Width, Pair.Height };
		}

		void ValidateImageData(std::span<const TPropertyValue> Values)
		{
			const auto Size = ImageSourceValues(Values);
			const auto Display = ImageDisplayValues(Values);
			const auto Depth = ImageDepth(std::get<std::int64_t>(Values[4]));
			CheckImageProfile(Size, Display, Depth);
			const auto& Images = std::get<TImageCollection>(Values[5]);
			TImageAccess::TEntries Entries;
			Entries.reserve(Images.GetCount());
			for (std::size_t I = 0; I < Images.GetCount(); ++I)
				Entries.emplace_back(Images.GetAsset(I));
			CheckImageEntries(Entries, Size);
			for (const auto& Asset : Entries)
				for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
					(void)SourceRaster(Asset.GetVariant(I));
		}
	}

	void TImageAccess::ApplyData(TImageList& Images, std::span<const TPropertyValue> Values)
	{
		TCompiledFormWrites::ImageData(Images, std::get<std::int64_t>(Values[0]), std::get<std::int64_t>(Values[1]),
			std::get<std::int64_t>(Values[2]), std::get<std::int64_t>(Values[3]), std::get<std::int64_t>(Values[4]),
			std::get<TImageCollection>(Values[5]));
	}
}

void TCompiledFormWrites::ImageData(TImageList& Images, std::int64_t SourceWidth, std::int64_t SourceHeight, std::int64_t DisplayWidth,
	std::int64_t DisplayHeight, std::int64_t DepthValue, const TImageCollection& Data)
{
	const TPixelSize Size{ Detail::ImageDimension(SourceWidth), Detail::ImageDimension(SourceHeight) };
	const TLogicalSize Display{ Detail::ImageDimension(DisplayWidth), Detail::ImageDimension(DisplayHeight) };
	const auto Depth = Detail::ImageDepth(DepthValue);
	Detail::TImageAccess::ReplaceData(Images, Size, Display, Depth, Data);
}

void Detail::TImageAccess::ReplaceData(
	TImageList& Images, TPixelSize Size, TLogicalSize Display, TImageColorDepth Depth, const TImageCollection& Data)
{
	TDispatchScope Scope(Images.GetContext());
	Images.CheckMutable();
	if (Size == Images.Size_ && Display == Images.DisplaySize_ && Depth == Images.Depth_ && SameImages(Images.State_->Entries, Data))
		return;
	Detail::TImageAccess::TEntries Entries;
	Entries.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
		Entries.emplace_back(Data.GetAsset(I));
	Detail::TImageAccess::Commit(Images, std::move(Entries), Size, Display, Depth);
}

void TImageList::PrepareOwnedComponentAdoption(TComponent&)
{
	throw std::invalid_argument("An Image List cannot own components.");
}

const Dcl::TClassIdentity& TImageList::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TImageList", &TComponent::StaticIdentity());
	return Identity;
}

const TClassDescriptor& TImageList::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		const auto Dimension = [](const TPropertyValue& V)
		{
			(void)Detail::ImageDimension(std::get<std::int64_t>(V));
		};
		const std::array DepthChoices{ TPropertyChoice{ std::int64_t{ 16 }, L"RGB16" }, TPropertyChoice{ std::int64_t{ 24 }, L"RGB24" },
			TPropertyChoice{ std::int64_t{ 32 }, L"RGBA32" } };
		const std::array Properties{
			TPropertyDescriptor(
				"SourceWidth", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::int64_t{ Detail::DescriptorReceiver<TImageList>(C).GetSourceSize().Width };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& L = Detail::DescriptorReceiver<TImageList>(C);
					L.SetSourceSize({ static_cast<int>(std::get<std::int64_t>(V)), L.GetSourceSize().Height });
				},
				nullptr, Persistent, Dimension, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TImageList>(C);
				},
				L"Nominal source width in exact pixels; every final asset must contain that size. Use the Image List Editor for a coupled profile change.")
				.WithCompiledRead("Dcl::TCompiledFormReads::SourceWidth")
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageProfile)),
			TPropertyDescriptor(
				"SourceHeight", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::int64_t{ Detail::DescriptorReceiver<TImageList>(C).GetSourceSize().Height };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& L = Detail::DescriptorReceiver<TImageList>(C);
					L.SetSourceSize({ L.GetSourceSize().Width, static_cast<int>(std::get<std::int64_t>(V)) });
				},
				nullptr, Persistent, Dimension, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TImageList>(C);
				},
				L"Nominal source height in exact pixels; every final asset must contain that size. Use the Image List Editor for a coupled profile change.")
				.WithCompiledRead("Dcl::TCompiledFormReads::SourceHeight")
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageProfile)),
			TPropertyDescriptor(
				"DisplayWidth", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::int64_t{ Detail::DescriptorReceiver<TImageList>(C).GetDisplaySize().Width };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& L = Detail::DescriptorReceiver<TImageList>(C);
					L.SetDisplaySize({ static_cast<int>(std::get<std::int64_t>(V)), L.GetDisplaySize().Height });
				},
				nullptr, Persistent, Dimension, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TImageList>(C);
				},
				L"Displayed image width. The height follows the source aspect ratio.")
				.WithCompiledRead("Dcl::TCompiledFormReads::DisplayWidth")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageProfile)),
			TPropertyDescriptor(
				"DisplayHeight", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::int64_t{ Detail::DescriptorReceiver<TImageList>(C).GetDisplaySize().Height };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& L = Detail::DescriptorReceiver<TImageList>(C);
					L.SetDisplaySize({ L.GetDisplaySize().Width, static_cast<int>(std::get<std::int64_t>(V)) });
				},
				nullptr, Persistent, Dimension, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TImageList>(C);
				},
				L"Displayed image height. The width follows the source aspect ratio.")
				.WithCompiledRead("Dcl::TCompiledFormReads::DisplayHeight")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageProfile)),
			TPropertyDescriptor(
				"ColorDepth", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return TCompiledFormReads::ColorDepth(Detail::DescriptorReceiver<TImageList>(C));
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TImageList>(C).SetColorDepth(Detail::ImageDepth(std::get<std::int64_t>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					(void)Detail::ImageDepth(std::get<std::int64_t>(V));
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TImageList>(C);
				},
				L"Native projection depth; RGB16/RGB24 use alpha threshold 128. Source data stay exact.", DepthChoices)
				.WithCompiledRead("Dcl::TCompiledFormReads::ColorDepth")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageProfile)),
			MakeProperty<TImageList, TImageCollection, &TImageList::GetImages, &TImageList::SetImages>(
				"Images", nullptr, Persistent, nullptr, L"Ordered image assets with exact source variants; use the separate Image List Editor.")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageCollection))
		};
		const std::array<TPropertyAssignment, 6> Defaults{ { { "SourceWidth", std::int64_t{ 16 } }, { "SourceHeight", std::int64_t{ 16 } },
			{ "DisplayWidth", std::int64_t{ 16 } }, { "DisplayHeight", std::int64_t{ 16 } }, { "ColorDepth", std::int64_t{ 32 } },
			{ "Images", TImageCollection{} } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"ImageData", Detail::ImageMembers, Detail::ValidateImageData,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::TImageAccess::ApplyData(Detail::DescriptorReceiver<TImageList>(C), V);
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TImageList>(C);
			},
			nullptr, TPropertyGroupLoadPhase::BeforeOwnership, Detail::TImageAccess::PrepareData) };

		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
			Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()),
			TVisualCapabilities{}, nullptr,
			[](std::span<const TOwnedComponentValues> Children, const TComponentGraphView&)
			{
				if (!Children.empty())
					throw std::invalid_argument("An Image List cannot own components.");
			});
	}();
	return Type;
}

int TCompiledFormReads::SourceWidth(const TImageList& C)
{
	return C.GetSourceSize().Width;
}

int TCompiledFormReads::SourceHeight(const TImageList& C)
{
	return C.GetSourceSize().Height;
}

int TCompiledFormReads::DisplayWidth(const TImageList& C)
{
	return C.GetDisplaySize().Width;
}

int TCompiledFormReads::DisplayHeight(const TImageList& C)
{
	return C.GetDisplaySize().Height;
}

std::int64_t TCompiledFormReads::ColorDepth(const TImageList& C)
{
	return Detail::ImageDepthValue(C.GetColorDepth());
}
