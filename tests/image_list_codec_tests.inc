void ImageCodec()
{
	const auto Catalog = Builtins();
	auto Source = ImageFixture::Document();
	auto Normal = NormalizeForm(Source, Catalog);
	const auto Text = WriteForm(Source, Catalog);
	CHECK(ReadForm(Text, Catalog) == Normal && Text.find("\"variants\"") != std::string::npos);
	CHECK(std::get<TImageCollection>(Property(Node(Normal, ImageFixture::Images), "Images").Value) == ImageFixture::Collection());
	const auto Defaults = TImageList::StaticClass().PreparePersistentValues();
	CHECK(std::get<std::int64_t>(Defaults.Get("SourceWidth")) == 16 && std::get<std::int64_t>(Defaults.Get("SourceHeight")) == 16 &&
		std::get<std::int64_t>(Defaults.Get("ColorDepth")) == 32 && !std::get<TImageCollection>(Defaults.Get("Images")).GetCount());
	CHECK(!TImageList::StaticClass().GetVisualCapabilities().Visual);
	for (const auto Version : { 1, 2, 3, 4 })
		Error(
			[&]
			{
				ReadForm(Replace(Text, "\"version\": 10", "\"version\": " + std::to_string(Version)), Catalog);
			},
			E::UnsupportedVersion, "/version");
	const auto Location = "/root/components/0/properties/Images/0/variants/0/png";
	auto BadBase64 = Replace(Text, "iVBOR", "iVB R");
	try
	{
		ReadForm(BadBase64, Catalog);
		CHECK(false);
	}
	catch (const TFormError& Failure)
	{
		CHECK(Failure.GetDiagnostic().Code == E::InvalidValue && Failure.GetDiagnostic().Path == Location);
		CHECK(Failure.GetDiagnostic().Cause != nullptr);
		try
		{
			std::rethrow_exception(Failure.GetDiagnostic().Cause);
		}
		catch (const TImageError& Cause)
		{
			CHECK(Cause.GetCode() == TImageErrorCode::InvalidBase64);
		}
		CHECK(Failure.GetDiagnostic().Actual.empty());
	}
	Error(
		[&]
		{
			ReadForm(Replace(Text, "\"variants\": [", "\"extra\":0,\"variants\": ["), Catalog);
		},
		E::UnknownField, "/root/components/0/properties/Images/0/extra");
	auto WrongSize = Source;
	Node(WrongSize, ImageFixture::Images).Properties.emplace_back("SourceWidth", std::int64_t{ 17 });
	Error(
		[&]
		{
			NormalizeForm(WrongSize, Catalog);
		},
		E::InvalidGroup, "/root/components/0/properties");
	auto WrongDepth = Source;
	Node(WrongDepth, ImageFixture::Images).Properties.emplace_back("ColorDepth", std::int64_t{ 24 });
	auto Lower = NormalizeForm(WrongDepth, Catalog);
	CHECK(std::get<TImageCollection>(Property(Node(Lower, ImageFixture::Images), "Images").Value) == ImageFixture::Collection());
	auto OutOfRange = Source;
	Property(Node(OutOfRange, ImageFixture::First), "ImageIndex").Value = std::int64_t{ 3 };
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(OutOfRange, Catalog);
		}));
	auto Dangling = Source;
	Property(Node(Dangling, ImageFixture::Actions), "Images").Value = TDocumentReference("00000000000000000000000000000099");
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Dangling, Catalog);
		}));
	auto Unbound = OutOfRange;
	Property(Node(Unbound, ImageFixture::Actions), "Images").Value = TDocumentReference{};
	auto UnboundNormal = NormalizeForm(Unbound, Catalog);
	CHECK(std::get<std::int64_t>(Property(Node(UnboundNormal, ImageFixture::First), "ImageIndex").Value) == 3);
	TFormLimits Limits;
	Limits.ImageDimension = 15;
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Text, Catalog, Limits);
		}));
	Limits = {};
	Limits.PngBytes = 1000;
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Text, Catalog, Limits);
		}));
	TFormFragment Fragment;
	Fragment.OwnershipRoots = { ImageFixture::Images };
	Fragment.SelectionRoots = { ImageFixture::Images };
	Fragment.Nodes.push_back(Node(Normal, ImageFixture::Images));
	const auto FragmentText = WriteFragment(Fragment, Catalog);
	CHECK(ReadFragment(FragmentText, Catalog) == NormalizeFragment(Fragment, Catalog));
	auto Read = ReadFragment(FragmentText, Catalog);
	CHECK(std::get<TImageCollection>(Property(Read.Nodes.front(), "Images").Value) == ImageFixture::Collection());
}

void ImageVariantCodec()
{
	const auto Catalog = Builtins();
	auto Source = ImageFixture::Document();
	const auto Images = ImageFixture::VariantCollection();
	Property(Node(Source, ImageFixture::Images), "Images").Value = Images;
	const auto Text = WriteForm(Source, Catalog);
	auto Read = ReadForm(Text, Catalog);
	CHECK(std::get<TImageCollection>(Property(Node(Read, ImageFixture::Images), "Images").Value) == Images);
	CHECK(Images.GetAsset(0).GetVariantCount() == 3);
	CHECK(Images.GetAsset(0).GetVariant(0).GetWidth() == 8 && Images.GetAsset(0).GetVariant(2).GetWidth() == 32);
	auto Limits = TFormLimits{};
	TFormFragment Fragment;
	Fragment.OwnershipRoots = { ImageFixture::Images };
	Fragment.SelectionRoots = { ImageFixture::Images };
	Fragment.Nodes.push_back(Node(Read, ImageFixture::Images));
	CHECK(ReadFragment(WriteFragment(Fragment, Catalog), Catalog) == NormalizeFragment(Fragment, Catalog));
	constexpr auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto OpaqueText = Replace(Text, "\"class\": \"TImageList\"", "\"class\": \"UnavailableImageBank\"");
	const auto Opaque = ReadForm(OpaqueText, Catalog, {}, Policy);
	CHECK(WriteForm(Opaque, Catalog, {}, Policy) == OpaqueText);
	Limits.ImageDimension = 31;
	CHECK(Throws<TFormError>(
		[&]
		{
			WriteForm(Opaque, Catalog, Limits, Policy);
		}));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Replace(Text, "\"variants\"", "\"resolutions\""), Catalog);
		}));
	std::puts("IMAGE_VARIANT_CODEC slots=3 sources=5 form_fragment=exact opaque_bytes=exact legacy_envelope_refused=1");
}

void NativeImageCodec()
{
	const auto Catalog = Builtins();
	auto Source = ImageFixture::Document();
	const auto Images = ImageFixture::NativeCollection();
	Property(Node(Source, ImageFixture::Images), "Images").Value = Images;
	CHECK(Images.GetCount() == 9 && Images.GetAsset(5) != Images.GetAsset(6));
	for (const auto Depth : { 16, 24, 32 })
	{
		auto Candidate = Source;
		Node(Candidate, ImageFixture::Images).Properties.emplace_back("ColorDepth", std::int64_t{ Depth });
		const auto Normal = NormalizeForm(Candidate, Catalog);
		const auto Text = WriteForm(Candidate, Catalog);
		CHECK(ReadForm(Text, Catalog) == Normal);
		TFormFragment Fragment;
		Fragment.OwnershipRoots = { ImageFixture::Images };
		Fragment.SelectionRoots = { ImageFixture::Images };
		Fragment.Nodes.push_back(Node(Candidate, ImageFixture::Images));
		CHECK(ReadFragment(WriteFragment(Fragment, Catalog), Catalog) == NormalizeFragment(Fragment, Catalog));
	}
	const auto Text = WriteForm(Source, Catalog);
	const auto UnknownText = Replace(Text, "\"class\": \"TImageList\"", "\"class\": \"UnavailableImageBank\"");
	constexpr auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Unknown = ReadForm(UnknownText, Catalog, {}, Policy);
	CHECK(WriteForm(Unknown, Catalog, {}, Policy) == UnknownText);
	auto Limits = TFormLimits{};
	std::vector<TImageAsset> NativeOnly;
	for (std::size_t I = 1; I < Images.GetCount(); ++I)
		NativeOnly.push_back(Images.GetAsset(I));
	auto NativeSource = Source;
	Property(Node(NativeSource, ImageFixture::Images), "Images").Value = TImageCollection(NativeOnly);
	Limits = {};
	Limits.PngBytes = 1;
	const auto NativeText = WriteForm(NativeSource, Catalog, Limits);
	CHECK(ReadForm(NativeText, Catalog, Limits) == NormalizeForm(NativeSource, Catalog, Limits));
	std::array<std::byte, 1> And{ std::byte{ 128 } }, Xor{ std::byte{ 128 } };
	const TImageEntry Mono(TMonochromeIconView{ 1, 1, And, Xor });
	And[0] = std::byte{ 0 };
	CHECK(Mono.GetDestinationDependentPixelCount() == 1 && Mono.GetSourceBytes() == 2 && Mono.GetDecodedBytes() == 6);
	And[0] = std::byte{ 1 };
	CHECK(Throws<TImageError>(
		[&]
		{
			TImageEntry(TMonochromeIconView{ 1, 1, And, Xor });
		}));
	const std::array<std::byte, 4> BadPremultiplied{ std::byte{ 128 }, std::byte{ 0 }, std::byte{ 0 }, std::byte{ 127 } };
	CHECK(Throws<TImageError>(
		[&]
		{
			TImageEntry(TBitmapImageView{ 1, 1, TBitmapAlphaMode::Premultiplied, BadPremultiplied, std::nullopt });
		}));
	CHECK(Throws<TImageError>(
		[&]
		{
			TImageEntry(TColorIconView{ 1, 1, TImagePixelFormat::Bgr24, {}, Xor });
		}));
	const auto NoKind = Replace(Text, "\"png\":", "\"kind\": \"png\", \"png\":");
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(NoKind, Catalog);
		}));
	Error(
		[&]
		{
			ReadForm(Replace(Text, "\"version\": 10", "\"version\": 3"), Catalog);
		},
		E::UnsupportedVersion, "/version");
	std::printf("7T_NATIVE_IMAGE_CODEC kinds=4 variants=9 depths=3 exact_payloads=1 opaque_bytes=exact old_schema=refused\n");
}
