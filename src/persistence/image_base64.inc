std::string EncodeImageBase64(std::span<const std::byte> Bytes)
{
	constexpr std::string_view Alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string Result;
	Result.reserve(((Bytes.size() + 2) / 3) * 4);
	for (std::size_t I = 0; I < Bytes.size(); I += 3)
	{
		const auto A = std::to_integer<unsigned>(Bytes[I]);
		const auto B = I + 1 < Bytes.size() ? std::to_integer<unsigned>(Bytes[I + 1]) : 0;
		const auto C = I + 2 < Bytes.size() ? std::to_integer<unsigned>(Bytes[I + 2]) : 0;
		Result.push_back(Alphabet[A >> 2]);
		Result.push_back(Alphabet[((A & 3) << 4) | (B >> 4)]);
		Result.push_back(I + 1 < Bytes.size() ? Alphabet[((B & 15) << 2) | (C >> 6)] : '=');
		Result.push_back(I + 2 < Bytes.size() ? Alphabet[C & 63] : '=');
	}
	return Result;
}

std::vector<std::byte> DecodeImageBase64(std::string_view Text, const TFormLimits& Limits, std::string_view Path, std::size_t ByteLimit)
{
	const auto Bad = [&]
	{
		Fail(E::InvalidValue, Path, "Canonical padded Base64 image", {}, {},
			std::make_exception_ptr(TImageError(TImageErrorCode::InvalidBase64, "Invalid canonical Base64.")));
	};
	if (Text.empty() || Text.size() % 4)
		Bad();
	const std::size_t Padding = (Text.back() == '=') + (Text[Text.size() - 2] == '=');
	const auto Size = (Text.size() / 4) * 3 - Padding;
	Bound(Text.size(), Limits.StringBytes, Path);
	Bound(Size, ByteLimit, Path);
	const auto Digit = [](char C) -> int
	{
		if (C >= 'A' && C <= 'Z')
			return C - 'A';
		if (C >= 'a' && C <= 'z')
			return C - 'a' + 26;
		if (C >= '0' && C <= '9')
			return C - '0' + 52;
		if (C == '+')
			return 62;
		if (C == '/')
			return 63;
		return -1;
	};
	std::vector<std::byte> Bytes(0);
	Bytes.reserve(Size);
	for (std::size_t I = 0; I < Text.size(); I += 4)
	{
		const int A = Digit(Text[I]), B = Digit(Text[I + 1]);
		if (A < 0 || B < 0)
			Bad();
		const bool Last = I + 4 == Text.size();
		Bytes.push_back(static_cast<std::byte>((A << 2) | (B >> 4)));
		if (Text[I + 2] == '=')
		{
			if (!Last || Text[I + 3] != '=' || (B & 15))
				Bad();
			continue;
		}
		const int C = Digit(Text[I + 2]);
		if (C < 0)
			Bad();
		Bytes.push_back(static_cast<std::byte>(((B & 15) << 4) | (C >> 2)));
		if (Text[I + 3] == '=')
		{
			if (!Last || (C & 3))
				Bad();
			continue;
		}
		const int D = Digit(Text[I + 3]);
		if (D < 0)
			Bad();
		Bytes.push_back(static_cast<std::byte>(((C & 3) << 6) | D));
	}
	return Bytes;
}
