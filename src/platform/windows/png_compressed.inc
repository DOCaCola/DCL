[[noreturn]] void CompressedPngError()
{
	PngError(TImageErrorCode::InvalidCompressedData, "Invalid PNG compressed image data.");
}

struct TPngInflate
{
	z_stream Stream{};

	TPngInflate()
	{
		const auto Result = inflateInit(&Stream);
		if (Result == Z_MEM_ERROR)
			throw std::bad_alloc{};
		if (Result != Z_OK)
			CompressedPngError();
	}

	~TPngInflate()
	{
		inflateEnd(&Stream);
	}
};

void VerifyPngData(std::span<const std::byte> Png, TPixelSize Size, unsigned Bits)
{
	struct TPass
	{
		std::size_t Rows = 0, RowBytes = 0;
	};

	std::array<TPass, 7> Passes{};
	const auto Width = static_cast<std::size_t>(Size.Width), Height = static_cast<std::size_t>(Size.Height);
	if (PngByte(Png[28]) == 0)
		Passes[0] = { Height, Width * (Bits / 8) };
	else
	{
		constexpr std::array<std::array<std::size_t, 4>, 7> Adam7{ { { 0, 0, 8, 8 }, { 4, 0, 8, 8 }, { 0, 4, 4, 8 }, { 2, 0, 4, 4 }, { 0, 2, 2, 4 },
			{ 1, 0, 2, 2 }, { 0, 1, 1, 2 } } };
		for (std::size_t I = 0; I < Adam7.size(); ++I)
		{
			const auto& P = Adam7[I];
			if (Width > P[0] && Height > P[1])
				Passes[I] = { (Height - P[1] + P[3] - 1) / P[3], ((Width - P[0] + P[2] - 1) / P[2]) * (Bits / 8) };
		}
	}
	// Validate the rows as they are inflated. In particular, a bogus IHDR
	// cannot force the allocation of an image-sized validation buffer.
	std::size_t Pass = 0, Remaining = 0;
	const auto Consume = [&](std::span<const Bytef> Block)
	{
		while (!Block.empty())
		{
			if (!Remaining)
			{
				while (Pass < Passes.size() && !Passes[Pass].Rows)
					++Pass;
				if (Pass == Passes.size() || Block.front() > 4)
					CompressedPngError();
				--Passes[Pass].Rows;
				Remaining = Passes[Pass].RowBytes;
				Block = Block.subspan(1);
			}
			const auto N = std::min(Remaining, Block.size());
			Block = Block.subspan(N);
			Remaining -= N;
		}
	};
	std::array<Bytef, 16384> Output;
	TPngInflate Inflate;
	auto& Stream = Inflate.Stream;
	bool Ended = false;
	for (std::size_t Offset = 8; Offset < Png.size();)
	{
		const auto Length = PngInteger(Png, Offset);
		const bool Idat =
			PngByte(Png[Offset + 4]) == 'I' && PngByte(Png[Offset + 5]) == 'D' && PngByte(Png[Offset + 6]) == 'A' && PngByte(Png[Offset + 7]) == 'T';
		if (Idat && Length)
		{
			if (Ended)
				CompressedPngError();
			Stream.next_in = reinterpret_cast<Bytef*>(const_cast<std::byte*>(Png.data() + Offset + 8));
			Stream.avail_in = static_cast<uInt>(Length);
			do
			{
				Stream.next_out = Output.data();
				Stream.avail_out = static_cast<uInt>(Output.size());
				const auto Before = Stream.avail_in;
				const auto Result = inflate(&Stream, Z_NO_FLUSH);
				Consume(std::span(Output).first(Output.size() - Stream.avail_out));
				if (Result == Z_MEM_ERROR)
					throw std::bad_alloc{};
				if (Result == Z_STREAM_END)
				{
					if (Stream.avail_in)
						CompressedPngError();
					Ended = true;
					break;
				}
				if (Result == Z_BUF_ERROR && !Stream.avail_in && Stream.avail_out == Output.size())
					break;
				if (Result != Z_OK || (Before == Stream.avail_in && Stream.avail_out == Output.size()))
					CompressedPngError();
			}
			while (Stream.avail_in || !Stream.avail_out);
		}
		Offset += static_cast<std::size_t>(Length) + 12;
	}
	if (!Ended || Remaining)
		CompressedPngError();
	for (const auto& P : Passes)
		if (P.Rows)
			CompressedPngError();
}
