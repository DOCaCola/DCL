void ImageCodecEdges()
{
	const auto Catalog = Builtins();
	const std::array<std::uint8_t, 16> TwoPadChunk{ 0, 0, 0, 4, 116, 69, 88, 116, 67, 0, 120, 121, 240, 26, 27, 253 };
	const std::array<std::uint8_t, 17> OnePadChunk{ 0, 0, 0, 5, 116, 69, 88, 116, 67, 0, 120, 121, 122, 161, 46, 227, 21 };
	for (unsigned Padding : { 1, 2 })
	{
		const auto Original = ImageFixture::Bytes(PngFixtures::Rgba);
		std::vector<std::byte> Png(Original.begin(), Original.end());
		const auto Chunk = Padding == 2 ? ImageFixture::Bytes(TwoPadChunk) : ImageFixture::Bytes(OnePadChunk);
		Png.insert(Png.end() - 12, Chunk.begin(), Chunk.end());
		auto Source = ImageFixture::Document();
		auto& Image = Node(Source, ImageFixture::Images);
		const auto Entry = ImageFixture::Entry(Png);
		Property(Image, "Images").Value = SingleVariantImages(std::span(&Entry, 1));
		Property(Node(Source, ImageFixture::First), "ImageIndex").Value = std::int64_t{ 0 };
		const auto Text = WriteForm(Source, Catalog);
		auto Read = ReadForm(Text, Catalog);
		const auto& Retained = std::get<TImageCollection>(Property(Node(Read, ImageFixture::Images), "Images").Value);
		CHECK(Retained.GetAsset(0).GetVariant(0) == Entry);
		const auto Name = Text.find("\"png\""), Begin = Text.find('"', Text.find(':', Name)) + 1, End = Text.find('"', Begin);
		CHECK(Name != Text.npos && Begin != Text.npos && End != Text.npos);
		const auto Encoded = Text.substr(Begin, End - Begin);
		CHECK(Encoded.ends_with(Padding == 2 ? "==" : "="));
		const auto Refuse = [&](std::string Candidate)
		{
			try
			{
				ReadForm(Replace(Text, Encoded, Candidate), Catalog);
				CHECK(false);
			}
			catch (const TFormError& Error)
			{
				CHECK(Error.GetDiagnostic().Code == E::InvalidValue &&
					Error.GetDiagnostic().Path == "/root/components/0/properties/Images/0/variants/0/png" && Error.GetDiagnostic().Actual.empty() &&
					Error.GetDiagnostic().Cause);
				try
				{
					std::rethrow_exception(Error.GetDiagnostic().Cause);
				}
				catch (const TImageError& Cause)
				{
					CHECK(Cause.GetCode() == TImageErrorCode::InvalidBase64);
				}
			}
		};
		Refuse(Encoded.substr(0, Encoded.size() - 1));
		auto Space = Encoded;
		Space[4] = ' ';
		Refuse(Space);
		auto Url = Encoded;
		Url[4] = '_';
		Refuse(Url);
		auto Pad = Encoded;
		Pad[4] = '=';
		Refuse(Pad);
		auto Bits = Encoded;
		Bits[Bits.size() - Padding - 1] = Padding == 2 ? 'h' : 'J';
		Refuse(Bits);
		auto Extra = Encoded;
		Extra += "====";
		Refuse(Extra);
		const auto Reordered = Replace(Text, "\"variants\": [", "\"unknown\":0,\"variants\": [");
		Error(
			[&]
			{
				ReadForm(Reordered, Catalog);
			},
			E::UnknownField, "/root/components/0/properties/Images/0/unknown");
	}
	const auto Entry = ImageFixture::Entry(ImageFixture::Bytes(PngFixtures::Rgba));
	const std::vector<TImageAsset> Many(257, TImageAsset(Entry));
	CHECK(TImageCollection(Many.begin(), Many.end()).GetCount() == Many.size());
	auto Limits = TFormLimits{};
	Limits.ImageDimension = 0;
	Error(
		[&]
		{
			NormalizeForm(ImageFixture::Document(), Catalog, Limits);
		},
		E::InvalidLimits, "");
}
