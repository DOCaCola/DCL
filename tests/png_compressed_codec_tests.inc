void CompressedPngCodec()
{
	const auto Catalog = Builtins();
	auto Source = ImageFixture::Document();
	const auto Baseline = WriteForm(Source, Catalog);
	const auto Name = Baseline.find("\"png\""), Begin = Baseline.find('"', Baseline.find(':', Name)) + 1, End = Baseline.find('"', Begin);
	const auto Encoded = Baseline.substr(Begin, End - Begin);
	const auto Encode = [](std::span<const std::uint8_t> Bytes)
	{
		constexpr std::string_view Alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string Text;
		Text.reserve(((Bytes.size() + 2) / 3) * 4);
		for (std::size_t I = 0; I < Bytes.size(); I += 3)
		{
			const unsigned A = Bytes[I], B = I + 1 < Bytes.size() ? Bytes[I + 1] : 0, C = I + 2 < Bytes.size() ? Bytes[I + 2] : 0;
			Text += Alphabet[A >> 2];
			Text += Alphabet[((A & 3) << 4) | (B >> 4)];
			Text += I + 1 < Bytes.size() ? Alphabet[((B & 15) << 2) | (C >> 6)] : '=';
			Text += I + 2 < Bytes.size() ? Alphabet[C & 63] : '=';
		}
		return Text;
	};
	for (const auto& Case : CompressedPngFixtures::Bad)
	{
		const auto Entry = ImageFixture::Entry(std::as_bytes(Case.Png));
		Property(Node(Source, ImageFixture::Images), "Images").Value = SingleVariantImages(std::span(&Entry, 1));
		Property(Node(Source, ImageFixture::First), "ImageIndex").Value = std::int64_t{ 0 };
		const auto Refuse = [&](auto&& Work)
		{
			bool Refused = false;
			try
			{
				Work();
			}
			catch (const TFormError& Failure)
			{
				const auto& D = Failure.GetDiagnostic();
				std::fprintf(stderr, "COMPRESSED_CODEC case=%.*s code=%d path=%s cause=%d\n", static_cast<int>(Case.Name.size()), Case.Name.data(),
					static_cast<int>(D.Code), D.Path.c_str(), D.Cause != nullptr);
				CHECK(D.Code == E::InvalidGroup);
				CHECK(D.Path == "/root/components/0/properties");
				CHECK(D.Cause != nullptr);
				if (D.Cause)
					try
					{
						std::rethrow_exception(D.Cause);
					}
					catch (const TImageError& Cause)
					{
						Refused = Cause.GetCode() == TImageErrorCode::InvalidCompressedData;
						CHECK(std::string_view(Cause.what()) == "Invalid PNG compressed image data.");
					}
			}
			CHECK(Refused);
			if (Failures)
				throw TScenarioFailure{};
		};
		Refuse(
			[&]
			{
				NormalizeForm(Source, Catalog);
			});
		Refuse(
			[&]
			{
				ReadForm(Replace(Baseline, Encoded, Encode(Case.Png)), Catalog);
			});
	}
	for (const auto& Case : CompressedPngFixtures::Good)
	{
		const auto Entry = ImageFixture::Entry(std::as_bytes(Case.Png));
		Property(Node(Source, ImageFixture::Images), "Images").Value = SingleVariantImages(std::span(&Entry, 1));
		const auto Normal = NormalizeForm(Source, Catalog);
		auto Read = ReadForm(WriteForm(Source, Catalog), Catalog);
		CHECK(Read == Normal);
		CHECK(std::get<TImageCollection>(Property(Node(Read, ImageFixture::Images), "Images").Value).GetAsset(0).GetVariant(0) == Entry);
	}
}
