void ImageGateCompressed()
{
	for (const auto& Case : CompressedPngFixtures::Bad)
	{
		bool Refused = false;
		try
		{
			ImageAccess::Decode(std::as_bytes(Case.Png), { 16, 16 });
		}
		catch (const TImageError& Error)
		{
			std::fprintf(stderr, "COMPRESSED_GATE case=%.*s actual=%d expected=%d message=%s\n", static_cast<int>(Case.Name.size()), Case.Name.data(),
				static_cast<int>(Error.GetCode()), static_cast<int>(TImageErrorCode::InvalidCompressedData), Error.what());
			Refused = Error.GetCode() == TImageErrorCode::InvalidCompressedData;
		}
		PNG_CHECK(Refused);
	}
	bool BadStream = false;
	try
	{
		ImageAccess::Decode(PngBytes(PngFixtures::BadStream), { 16, 16 });
	}
	catch (const TImageError& Error)
	{
		BadStream = Error.GetCode() == TImageErrorCode::InvalidCompressedData;
	}
	PNG_CHECK(BadStream);
	for (const auto& Case : CompressedPngFixtures::Good)
		CheckDecoded(ImageAccess::Decode(std::as_bytes(Case.Png), { 16, 16 }));
}
