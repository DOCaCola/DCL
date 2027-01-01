namespace
{
	bool WriteBytes(HANDLE File, const unsigned char* Bytes, DWORD Count)
	{
		DWORD Written = 0;
		return WriteFile(File, Bytes, Count, &Written, nullptr) && Written == Count;
	}

	bool WriteFlood(HANDLE File, unsigned Seed)
	{
		std::array<unsigned char, 4096> Block;
		for (std::size_t Offset = 0; Offset < DclProcessFixture::FloodSize; Offset += Block.size())
		{
			for (std::size_t I = 0; I < Block.size(); ++I)
				Block[I] = DclProcessFixture::FloodByte(Offset + I, Seed);
			if (!WriteBytes(File, Block.data(), static_cast<DWORD>(Block.size())))
				return false;
		}
		return true;
	}

	int WriteCapture(std::wstring_view Mode, const wchar_t* ReadyName, const wchar_t* Report, HANDLE Ready)
	{
		using namespace DclProcessFixture;
		const auto Event = [&](const wchar_t* Suffix, DWORD Access)
		{
			return OpenEventW(Access, FALSE, (std::wstring(ReadyName) + Suffix).c_str());
		};
		const auto Go = Event(L"-go", SYNCHRONIZE), Done = Event(L"-done", EVENT_MODIFY_STATE);
		const auto ErrorDone = Event(L"-stderr", SYNCHRONIZE | EVENT_MODIFY_STATE);
		if (!Go || !Done || !ErrorDone)
			return 31;
		const auto Out = GetStdHandle(STD_OUTPUT_HANDLE), Err = GetStdHandle(STD_ERROR_HANDLE);
		const auto Capture = std::stoi(__wargv[7]);
		constexpr DWORD CharacterFile = FILE_TYPE_CHAR, PipeFile = FILE_TYPE_PIPE;
		if (GetFileType(GetStdHandle(STD_INPUT_HANDLE)) != CharacterFile || GetFileType(Out) != (Capture == 2 ? CharacterFile : PipeFile) ||
			GetFileType(Err) != (Capture == 1 ? CharacterFile : PipeFile) || (Out == Err) != (Capture == 4))
			return 40;
		DWORD N = 1;
		unsigned char StdinByte;
		if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), &StdinByte, 1, &N, nullptr) || N != 0)
			return 32;
		const auto Sentinel = reinterpret_cast<HANDLE>(std::stoull(__wargv[6]));
		const auto NamedSentinel = Event(L"-sentinel", SYNCHRONIZE);
		if (!NamedSentinel)
			return 39;
		// Compare against a separately opened handle; a coincident numeric value can name an unrelated child object.
		if (Sentinel != NamedSentinel && CompareObjectHandles(Sentinel, NamedSentinel))
			SetEvent(Sentinel);
		CloseHandle(NamedSentinel);
		std::ofstream Handles(std::filesystem::path(std::wstring(Report) + L".handles"), std::ios::binary);
		Handles.write(reinterpret_cast<const char*>(&Out), sizeof(Out));
		Handles.close();
		if (!Handles || !SetEvent(Ready) || WaitForSingleObject(Go, 120000) != WAIT_OBJECT_0)
			return 33;
		bool Good = true;
		if (Mode == L"flood")
		{
			bool ErrorOk = false;
			std::thread Other(
				[&]
				{
					ErrorOk = WriteFlood(Err, 129);
					SetEvent(ErrorDone);
				});
			const bool OutputOk = WriteFlood(Out, 7);
			Other.join();
			Good = OutputOk && ErrorOk;
		}
		else if (Mode == L"broken")
		{
			if (!WriteBytes(Out, Output.data(), 1) || !SetEvent(Done) || WaitForSingleObject(ErrorDone, 120000) != WAIT_OBJECT_0)
				return 38;
			Good = !WriteBytes(Out, Output.data(), 1);
			const auto Failure = GetLastError();
			Good = Good && (Failure == ERROR_BROKEN_PIPE || Failure == ERROR_NO_DATA);
		}
		else if (Mode == L"short" || Mode == L"hold" || Mode == L"stdout")
		{
			Good = WriteBytes(Out, Output.data(), 0) && WriteBytes(Out, Output.data(), 3);
			if (Mode != L"stdout")
				Good = Good && WriteBytes(Err, Error.data(), static_cast<DWORD>(Error.size()));
			Good = Good && WriteBytes(Out, Output.data() + 3, static_cast<DWORD>(Output.size() - 3));
		}
		else if (Mode != L"empty")
			return 34;
		if (Mode != L"hold")
		{
			if (!CloseHandle(Out) || (Out != Err && !CloseHandle(Err)))
				return 35;
		}
		if (!Good || !SetEvent(Done))
			return 36;
		CloseHandle(Go);
		CloseHandle(Done);
		CloseHandle(ErrorDone);
		return 0;
	}
} // namespace
