#include <cstdarg>
#include <algorithm>
#include <cwchar>
#include <exception>
#include <cstdlib>
#include <iterator>
#include <stdexcept>
#define DCL_TEST_WIDE_IMPL(Value) L##Value
#define DCL_TEST_WIDE(Value) DCL_TEST_WIDE_IMPL(Value)

namespace DclTests
{
	namespace
	{
		struct TTerminationStorage
		{
			volatile LONG Entered = 0, ProofUnwound = 0;
			bool Proof = false;
			DWORD Thread = 0;
			CONTEXT Context{};
			EXCEPTION_RECORD Exception{};
			EXCEPTION_POINTERS Pointers{};
			void* Frames[128]{};
			USHORT Count = 0;
			HANDLE Log = INVALID_HANDLE_VALUE;
			wchar_t Folder[2048]{}, Dump[2304]{}, LogPath[2304]{}, Executable[2048]{}, SymbolFolder[2048]{};
			char Text[8192]{}, Utf8[8192]{};
			alignas(SYMBOL_INFOW) unsigned char Symbol[sizeof(SYMBOL_INFOW) + 2048 * sizeof(wchar_t)]{};
		};

		TTerminationStorage Termination;

		void TerminationWrite(const char* Format, ...) noexcept
		{
			va_list Arguments;
			va_start(Arguments, Format);
			const int Count = std::vsnprintf(Termination.Text, sizeof(Termination.Text), Format, Arguments);
			va_end(Arguments);
			if (Count <= 0)
				return;
			const auto Bytes = static_cast<DWORD>(std::min<std::size_t>(static_cast<std::size_t>(Count), sizeof(Termination.Text) - 1));
			DWORD Written = 0;
			WriteFile(GetStdHandle(STD_ERROR_HANDLE), Termination.Text, Bytes, &Written, nullptr);
			if (Termination.Log != INVALID_HANDLE_VALUE)
				WriteFile(Termination.Log, Termination.Text, Bytes, &Written, nullptr);
		}

		const char* TerminationUtf8(const wchar_t* Text) noexcept
		{
			const auto Count =
				WideCharToMultiByte(CP_UTF8, 0, Text, -1, Termination.Utf8, static_cast<int>(sizeof(Termination.Utf8)), nullptr, nullptr);
			if (!Count)
				Termination.Utf8[0] = 0;
			return Termination.Utf8;
		}

		bool TerminationDirectory(const wchar_t* Path) noexcept
		{
			if (CreateDirectoryW(Path, nullptr) || GetLastError() == ERROR_ALREADY_EXISTS)
				return true;
			const auto Error = GetLastError();
			TerminationWrite("TERMINATE_DIRECTORY error=%lu path=[%s]\n", Error, TerminationUtf8(Path));
			return false;
		}

		DWORD WINAPI WriteTerminationDump(void*) noexcept
		{
			const auto Process = GetCurrentProcess();
			const auto Options = SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_FAIL_CRITICAL_ERRORS);
			const auto Length = GetModuleFileNameW(nullptr, Termination.Executable, static_cast<DWORD>(std::size(Termination.Executable)));
			std::wmemcpy(Termination.SymbolFolder, Termination.Executable, Length);
			for (auto* End = Termination.SymbolFolder + Length; End != Termination.SymbolFolder; --End)
				if (End[-1] == L'\\' || End[-1] == L'/')
				{
					End[-1] = 0;
					break;
				}
			const auto Initialized = SymInitializeW(Process, Termination.SymbolFolder, FALSE);
			if (Initialized)
			{
				const auto Loaded = SymLoadModuleExW(
					Process, nullptr, Termination.Executable, nullptr, reinterpret_cast<DWORD64>(GetModuleHandleW(nullptr)), 0, nullptr, 0);
				TerminationWrite("TERMINATE_SYMBOLS loaded=%d error=%lu\n", Loaded != 0, Loaded ? 0 : GetLastError());
				for (unsigned I = 0; I < Termination.Count; ++I)
				{
					auto* Symbol = reinterpret_cast<SYMBOL_INFOW*>(Termination.Symbol);
					Symbol->SizeOfStruct = sizeof(SYMBOL_INFOW);
					Symbol->MaxNameLen = 2048;
					DWORD64 Displacement = 0;
					const auto Address = reinterpret_cast<DWORD64>(Termination.Frames[I]);
					const auto Found = SymFromAddrW(Process, Address, &Displacement, Symbol);
					TerminationWrite(
						"TERMINATE_FRAME index=%u pc=%p symbol=[%s]\n", I, Termination.Frames[I], Found ? TerminationUtf8(Symbol->Name) : "?");
					IMAGEHLP_LINEW64 Line{ sizeof(Line) };
					DWORD Offset = 0;
					if (SymGetLineFromAddrW64(Process, Address, &Offset, &Line))
						TerminationWrite("TERMINATE_LINE index=%u file=[%s] line=%lu\n", I, TerminationUtf8(Line.FileName), Line.LineNumber);
				}
			}
			else
				TerminationWrite("TERMINATE_SYMBOLS initialized=0 error=%lu\n", GetLastError());
			const auto File = CreateFileW(Termination.Dump, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			BOOL Dumped = FALSE;
			DWORD Error = GetLastError();
			if (File != INVALID_HANDLE_VALUE)
			{
				MINIDUMP_EXCEPTION_INFORMATION Information{ Termination.Thread, &Termination.Pointers, FALSE };
				Dumped = MiniDumpWriteDump(Process, GetCurrentProcessId(), File,
					static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules), &Information, nullptr, nullptr);
				Error = Dumped ? 0 : GetLastError();
				CloseHandle(File);
			}
			TerminationWrite("TERMINATE_DUMP success=%d error=%lu file=[%s]\n", Dumped, Error, TerminationUtf8(Termination.Dump));
			if (Initialized)
				SymCleanup(Process);
			SymSetOptions(Options);
			return Dumped ? 0 : 1;
		}

		[[noreturn]] void CaptureTestTermination() noexcept
		{
			if (InterlockedCompareExchange(&Termination.Entered, 1, 0))
				std::_Exit(86);
			RtlCaptureContext(&Termination.Context);
			Termination.Thread = GetCurrentThreadId();
			Termination.Count = CaptureStackBackTrace(0, static_cast<DWORD>(std::size(Termination.Frames)), Termination.Frames, nullptr);
			std::swprintf(Termination.Folder, std::size(Termination.Folder), L"%ls/test-logs", DCL_TEST_WIDE(DCL_BINARY_ROOT));
			if (TerminationDirectory(Termination.Folder) && TerminationDirectory(DCL_TEST_WIDE(DCL_TEST_LOG_ROOT)))
			{
				std::swprintf(Termination.Folder, std::size(Termination.Folder), L"%ls/native-failures", DCL_TEST_WIDE(DCL_TEST_LOG_ROOT));
				if (TerminationDirectory(Termination.Folder))
				{
					const auto Tick = GetTickCount64();
					std::swprintf(Termination.Dump, std::size(Termination.Dump), L"%ls/terminate-%lu-%lu-%llu.dmp", Termination.Folder,
						GetCurrentProcessId(), Termination.Thread, Tick);
					std::swprintf(Termination.LogPath, std::size(Termination.LogPath), L"%ls/terminate-%lu-%lu-%llu.txt", Termination.Folder,
						GetCurrentProcessId(), Termination.Thread, Tick);
					Termination.Log =
						CreateFileW(Termination.LogPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
				}
			}
			TerminationWrite("TERMINATE_CONTEXT pid=%lu tid=%lu pc=%p proof=%d noexcept_unwound=%ld\n", GetCurrentProcessId(), Termination.Thread,
				reinterpret_cast<void*>(Termination.Context.Rip), Termination.Proof, Termination.ProofUnwound);
			if (const auto Error = std::current_exception())
			{
				try
				{
					std::rethrow_exception(Error);
				}
				catch (const std::exception& Exception)
				{
					TerminationWrite("TERMINATION_EXCEPTION %s\n", Exception.what());
				}
				catch (...)
				{
					TerminationWrite("TERMINATION_EXCEPTION unknown\n");
				}
			}
			for (unsigned I = 0; I < Termination.Count; ++I)
				TerminationWrite("TERMINATE_ADDRESS index=%u pc=%p base=%p\n", I, Termination.Frames[I], GetModuleHandleW(nullptr));
			Termination.Exception.ExceptionCode = STATUS_FATAL_APP_EXIT;
			Termination.Exception.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
			Termination.Exception.ExceptionAddress = reinterpret_cast<void*>(Termination.Context.Rip);
			Termination.Pointers = { &Termination.Exception, &Termination.Context };
			const auto Worker = CreateThread(nullptr, 0, WriteTerminationDump, nullptr, 0, nullptr);
			if (Worker)
			{
				const auto Result = WaitForSingleObject(Worker, 30000);
				if (Result != WAIT_OBJECT_0)
				{
					static constexpr char Message[] = "TERMINATE_CAPTURE worker did not finish; exiting without shared-buffer or log access\n";
					DWORD Written = 0;
					WriteFile(GetStdHandle(STD_ERROR_HANDLE), Message, sizeof(Message) - 1, &Written, nullptr);
					std::_Exit(86);
				}
				TerminationWrite("TERMINATE_CAPTURE worker_wait=%lu\n", Result);
				CloseHandle(Worker);
			}
			else
				TerminationWrite("TERMINATE_CAPTURE worker_error=%lu\n", GetLastError());
			if (Termination.Log != INVALID_HANDLE_VALUE)
				CloseHandle(Termination.Log);
			std::_Exit(86);
		}

		[[noreturn]] __declspec(noinline) void TerminationProofThrowSite()
		{
			throw std::runtime_error("DCL termination capture proof");
		}

		struct TTerminationProofSentinel
		{
			~TTerminationProofSentinel()
			{
				InterlockedIncrement(&Termination.ProofUnwound);
			}
		};

		[[noreturn]] __declspec(noinline) void TerminationProofNoexceptBoundary() noexcept
		{
			TTerminationProofSentinel Sentinel;
			TerminationProofThrowSite();
		}
	}

	void InstallTestTerminationCapture() noexcept
	{
		std::set_terminate(CaptureTestTermination);
	}

	[[noreturn]] void TestTerminationCaptureProof() noexcept
	{
		Termination.Proof = true;
		TerminationProofNoexceptBoundary();
	}
}

#undef DCL_TEST_WIDE
#undef DCL_TEST_WIDE_IMPL
