#include <windows.h>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>
#include "async_process_pipe_fixture.hpp"
#include "async_process_child_pipes.inc"

// A windowless GUI-subsystem child. The wide CRT entry point supplies the actual argv.
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
	try
	{
		if (__argc == 2 && std::wstring_view(__wargv[1]) == L"echo-input")
		{
			std::array<unsigned char, 4096> Buffer;
			DWORD Count{};
			const auto Input = GetStdHandle(STD_INPUT_HANDLE);
			while (ReadFile(Input, Buffer.data(), static_cast<DWORD>(Buffer.size()), &Count, nullptr))
			{
				if (!Count)
					return 0;
				if (!WriteBytes(GetStdHandle(STD_OUTPUT_HANDLE), Buffer.data(), Count))
					return 1;
			}
			return GetLastError() == ERROR_BROKEN_PIPE ? 0 : 1;
		}
		if (__argc < 5)
			return 2;
		const auto Ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, __wargv[1]);
		const auto Release = OpenEventW(SYNCHRONIZE, FALSE, __wargv[2]);
		if (!Ready || !Release)
			return 3;
		std::ofstream File(std::filesystem::path(__wargv[3]), std::ios::binary);
		const DWORD Header[]{ GetCurrentProcessId(), GetCurrentThreadId(), GetConsoleCP(), GetConsoleWindow() != nullptr };
		File.write(reinterpret_cast<const char*>(Header), sizeof(Header));
		const auto Write = [&](const std::wstring& S)
		{
			File.write(reinterpret_cast<const char*>(S.c_str()), static_cast<std::streamsize>((S.size() + 1) * sizeof(wchar_t)));
		};
		Write(std::filesystem::current_path().wstring());
		for (int I = 0; I < __argc; ++I)
			Write(__wargv[I]);
		File.close();
		if (!File)
			return 4;
		if (__argc == 8)
		{
			const auto Result = WriteCapture(__wargv[5], __wargv[1], __wargv[3], Ready);
			if (Result)
				return Result;
		}
		else if (!SetEvent(Ready))
			return 4;
		if (WaitForSingleObject(Release, 120000) != WAIT_OBJECT_0)
			return 5;
		const DWORD Code = std::stoul(__wargv[4]);
		CloseHandle(Ready);
		CloseHandle(Release);
		ExitProcess(Code);
	}
	catch (...)
	{
		return 6;
	}
}
