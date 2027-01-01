struct TPngPayload
{
	int Width, Height;
	std::vector<std::byte> Bytes;
};

TPngPayload ReadPngPayload(const TRaw& R, const TFormLimits& Limits)
{
	const auto* Png = &Required(R, "png");
	Fields(R, { "png" });
	Kind(*Png, RKind::String);
	auto Bytes = DecodeImageBase64(Png->String, Limits, Png->Path, Limits.PngBytes);
	// IHDR precedes every pixel payload. Bound its allocation before handing the stream to the decoder.
	constexpr unsigned char Header[]{ 137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82 };
	if (Bytes.size() < 33 || std::memcmp(Bytes.data(), Header, sizeof(Header)) != 0)
		Fail(E::InvalidValue, Png->Path, "PNG header");
	const auto Dimension = [&](std::size_t Offset)
	{
		std::uint32_t N = 0;
		for (auto Byte : std::span(Bytes).subspan(Offset, 4))
			N = (N << 8) | std::to_integer<unsigned>(Byte);
		if (!N)
			Fail(E::InvalidValue, Png->Path, "Positive PNG dimensions");
		Bound(N, Limits.ImageDimension, Png->Path);
		return static_cast<int>(N);
	};
	const int W = Dimension(16), H = Dimension(20);
	return { W, H, std::move(Bytes) };
}

TImageEntry RawImageResolution(const TRaw& R, const TFormLimits& Limits)
{
	if (const auto* Png = Find(R, "png"))
	{
		const auto [W, H, Bytes] = ReadPngPayload(R, Limits);
		try
		{
			return TImageEntry(TPngImageView{ W, H, Bytes });
		}
		catch (const TImageError&)
		{
			Fail(E::InvalidValue, Png->Path, "Valid PNG image", {}, {}, std::current_exception());
		}
	}
	const auto& W = Required(R, "width");
	const auto& H = Required(R, "height");
	Kind(W, RKind::Integer);
	Kind(H, RKind::Integer);
	if (W.Integer < 1 || H.Integer < 1)
		Fail(E::InvalidValue, R.Path, "Positive image dimensions");
	Bound(static_cast<std::size_t>(W.Integer), Limits.ImageDimension, W.Path);
	Bound(static_cast<std::size_t>(H.Integer), Limits.ImageDimension, H.Path);
	const int Width = static_cast<int>(W.Integer), Height = static_cast<int>(H.Integer);
	const auto& Tag = Required(R, "kind");
	Kind(Tag, RKind::String);
	const auto Read = [&](std::string_view Key, std::size_t Limit)
	{
		const auto& Value = Required(R, Key);
		Kind(Value, RKind::String);
		return DecodeImageBase64(Value.String, Limits, Value.Path, Limit);
	};
	try
	{
		const auto MaskBytes = static_cast<std::size_t>((static_cast<std::size_t>(Width) + 7) / 8) * Height;
		if (Tag.String == "monoIcon")
		{
			Fields(R, { "width", "height", "kind", "and", "xor" });
			const auto And = Read("and", MaskBytes), Xor = Read("xor", MaskBytes);
			return TImageEntry(TMonochromeIconView{ Width, Height, And, Xor });
		}
		if (Tag.String == "colorIcon")
		{
			Fields(R, { "width", "height", "kind", "format", "pixels", "and" });
			const auto& Format = Required(R, "format");
			Kind(Format, RKind::String);
			if (Format.String != "bgr24" && Format.String != "bgra32")
				Fail(E::InvalidValue, Format.Path, "bgr24 or bgra32");
			const auto Channels = Format.String == "bgr24" ? 3 : 4;
			const auto Pixels = Read("pixels", static_cast<std::size_t>(Width) * Height * Channels), Mask = Read("and", MaskBytes);
			return TImageEntry(TColorIconView{ Width, Height, Channels == 3 ? TImagePixelFormat::Bgr24 : TImagePixelFormat::Bgra32, Pixels, Mask });
		}
		if (Tag.String == "bitmap")
		{
			Fields(R, { "width", "height", "kind", "alpha", "pixels", "mask" });
			const auto& Mode = Required(R, "alpha");
			Kind(Mode, RKind::String);
			if (Mode.String != "opaque" && Mode.String != "straight" && Mode.String != "premultiplied")
				Fail(E::InvalidValue, Mode.Path, "opaque, straight or premultiplied");
			const auto Alpha = Mode.String == "opaque" ? TBitmapAlphaMode::Opaque
				: Mode.String == "straight"            ? TBitmapAlphaMode::Straight
													   : TBitmapAlphaMode::Premultiplied;
			const auto Pixels = Read("pixels", static_cast<std::size_t>(Width) * Height * (Alpha == TBitmapAlphaMode::Opaque ? 3 : 4));
			std::optional<std::vector<std::byte>> Bits;
			if (Find(R, "mask"))
				Bits = Read("mask", MaskBytes);
			return TImageEntry(
				TBitmapImageView{ Width, Height, Alpha, Pixels, Bits ? std::optional<std::span<const std::byte>>(*Bits) : std::nullopt });
		}
		Fail(E::InvalidValue, Tag.Path, "Known image source kind");
	}
	catch (const TImageError&)
	{
		Fail(E::InvalidValue, R.Path, "Valid bounded image source planes", {}, {}, std::current_exception());
	}
}

TImageCollection RawImages(const TRaw& Raw, const TFormLimits& Limits, bool Single = false)
{
	if (Single && Raw.Kind == RKind::Null)
		return {};
	Kind(Raw, Single ? RKind::Object : RKind::Array);
	const auto CountImages = Single ? std::size_t{ 1 } : Raw.Children.size();
	std::vector<TImageAsset> Assets;
	Assets.reserve(CountImages);
	for (std::size_t I = 0; I < CountImages; ++I)
	{
		const auto* Image = Single ? &Raw : Raw.Children[I].get();
		Fields(*Image, { "variants" });
		const auto& Variants = Required(*Image, "variants");
		Kind(Variants, RKind::Array);
		if (Variants.Children.empty())
			Fail(E::InvalidValue, Variants.Path, "At least one image variant");
		std::vector<TImageEntry> Entries;
		Entries.reserve(Variants.Children.size());
		for (const auto& Variant : Variants.Children)
			Entries.push_back(RawImageResolution(*Variant, Limits));
		try
		{
			Assets.emplace_back(Entries);
		}
		catch (const TImageError&)
		{
			Fail(E::InvalidValue, Variants.Path, "Unique same-aspect image variants", {}, {}, std::current_exception());
		}
	}
	return TImageCollection(Assets);
}

void ValidateDocumentImages(const TImageCollection& Images, std::string_view Path, const TFormLimits& Limits)
{
	for (std::size_t I = 0; I < Images.GetCount(); ++I)
	{
		const auto& Asset = Images.GetAsset(I);
		for (std::size_t J = 0; J < Asset.GetVariantCount(); ++J)
		{
			const auto RP = PathIndex(PathKey(PathIndex(Path, I), "variants"), J);
			const auto& Entry = Asset.GetVariant(J);
			Bound(Entry.GetWidth(), Limits.ImageDimension, PathKey(RP, "width"));
			Bound(Entry.GetHeight(), Limits.ImageDimension, PathKey(RP, "height"));
			const auto Check = [&](std::span<const std::byte> Data, std::string_view Key)
			{
				Bound(((Data.size() + 2) / 3) * 4, Limits.StringBytes, PathKey(RP, Key));
			};
			std::visit(
				[&](const auto& S)
				{
					using T = std::decay_t<decltype(S)>;
					if constexpr (std::same_as<T, TPngImageView>)
					{
						Bound(S.Png.size(), Limits.PngBytes, PathKey(RP, "png"));
						Check(S.Png, "png");
					}
					else if constexpr (std::same_as<T, TColorIconView>)
					{
						Check(S.Pixels, "pixels");
						Check(S.AndMask, "and");
					}
					else if constexpr (std::same_as<T, TMonochromeIconView>)
					{
						Check(S.AndMask, "and");
						Check(S.XorMask, "xor");
					}
					else
					{
						Check(S.Pixels, "pixels");
						if (S.Mask)
							Check(*S.Mask, "mask");
					}
				},
				Entry.GetSource());
		}
	}
}
