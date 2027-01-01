namespace Detail
{
	namespace
	{
		FORMATETC DropFormat(UINT Format)
		{
			if (!Format || Format > USHRT_MAX)
				throw std::invalid_argument("Invalid drag data format.");
			return { static_cast<CLIPFORMAT>(Format), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL | TYMED_ISTREAM };
		}

		struct TDropMedium
		{
			STGMEDIUM Value{};

			~TDropMedium()
			{
				ReleaseStgMedium(&Value);
			}
		};

		std::vector<std::byte> ReadDropStream(IStream& Stream)
		{
			std::vector<std::byte> Bytes;
			// A producer may return its stream positioned just past the transferred data.
			ULARGE_INTEGER End{};
			const bool HasEnd = SUCCEEDED(Stream.Seek({}, STREAM_SEEK_CUR, &End)) && End.QuadPart;
			if (HasEnd)
			{
				const auto Hr = Stream.Seek({}, STREAM_SEEK_SET, nullptr);
				if (FAILED(Hr))
					throw std::system_error(Hr, std::system_category(), "IStream::Seek");
			}
			std::array<std::byte, 8192> Buffer;
			for (;;)
			{
				ULONG Count = 0;
				const auto Requested = HasEnd ? std::min<ULONGLONG>(Buffer.size(), End.QuadPart - Bytes.size()) : Buffer.size();
				if (!Requested)
					return Bytes;
				const auto Hr = Stream.Read(Buffer.data(), static_cast<ULONG>(Requested), &Count);
				if (FAILED(Hr))
					throw std::system_error(Hr, std::system_category(), "IStream::Read");
				Bytes.insert(Bytes.end(), Buffer.begin(), Buffer.begin() + Count);
				if (!Count || Hr == S_FALSE)
					return Bytes;
			}
		}
	}
}

bool TDragData::ContainsFormat(UINT Format) const
{
	auto Request = Detail::DropFormat(Format);
	return Object_ && Object_->QueryGetData(&Request) == S_OK;
}

std::optional<std::vector<std::byte>> TDragData::GetData(UINT Format) const
{
	if (!ContainsFormat(Format))
		return {};
	auto Request = Detail::DropFormat(Format);
	Detail::TDropMedium Medium;
	const auto Hr = Object_->GetData(&Request, &Medium.Value);
	if (FAILED(Hr))
		throw std::system_error(Hr, std::system_category(), "IDataObject::GetData");
	if (Medium.Value.tymed == TYMED_ISTREAM && Medium.Value.pstm)
		return Detail::ReadDropStream(*Medium.Value.pstm);
	if (Medium.Value.tymed != TYMED_HGLOBAL || !Medium.Value.hGlobal)
		throw std::runtime_error("Invalid drag data medium.");
	const auto Handle = Medium.Value.hGlobal;
	const auto Size = GlobalSize(Handle);
	std::vector<std::byte> Bytes(Size);
	if (Size)
	{
		const auto* First = GlobalLock(Handle);
		if (!First)
			NativeError("GlobalLock");
		std::memcpy(Bytes.data(), First, Size);
		GlobalUnlock(Handle);
	}
	return Bytes;
}

bool TDragData::ContainsText() const
{
	return ContainsFormat(CF_UNICODETEXT);
}

std::wstring TDragData::GetText() const
{
	auto Bytes = GetData(CF_UNICODETEXT);
	if (!Bytes)
		return {};
	std::wstring Text(Bytes->size() / sizeof(wchar_t), L'\0');
	std::memcpy(Text.data(), Bytes->data(), Text.size() * sizeof(wchar_t));
	auto N = Text.find(L'\0');
	if (N == Text.npos)
		throw std::runtime_error("Unterminated drag text.");
	Text.resize(N);
	return Text;
}

bool TDragData::ContainsFiles() const
{
	return ContainsFormat(CF_HDROP);
}

std::vector<std::wstring> TDragData::GetFiles() const
{
	auto Bytes = GetData(CF_HDROP);
	if (!Bytes)
		return {};
	DROPFILES Header{};
	if (Bytes->size() < sizeof(Header))
		throw std::runtime_error("Truncated file drop.");
	std::memcpy(&Header, Bytes->data(), sizeof Header);
	if (Header.pFiles < sizeof(Header) || Header.pFiles >= Bytes->size())
		throw std::runtime_error("Invalid file drop offset.");
	std::vector<std::wstring> Files;
	const auto Read = [&]<class C>()
	{
		std::basic_string<C> Names((Bytes->size() - Header.pFiles) / sizeof(C), C{});
		std::memcpy(Names.data(), Bytes->data() + Header.pFiles, Names.size() * sizeof(C));
		for (size_t I = 0; I < Names.size();)
		{
			const auto End = Names.find(C{}, I);
			if (End == I)
				return;
			if (End == Names.npos)
				break;
			if constexpr (std::same_as<C, wchar_t>)
				Files.emplace_back(Names, I, End - I);
			else
			{
				const int N = Detail::CheckedIntegerCast<int>(End - I);
				const auto Size = MultiByteToWideChar(CP_ACP, 0, Names.data() + I, N, nullptr, 0);
				if (!Size)
					NativeError("MultiByteToWideChar");
				auto& Path = Files.emplace_back(Size, L'\0');
				if (!MultiByteToWideChar(CP_ACP, 0, Names.data() + I, N, Path.data(), Size))
					NativeError("MultiByteToWideChar");
			}
			I = End + 1;
		}
		throw std::runtime_error("Unterminated file drop.");
	};
	if (Header.fWide)
		Read.template operator()<wchar_t>();
	else
		Read.template operator()<char>();
	return Files;
}
