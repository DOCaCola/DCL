#pragma once
#include "clipboard.hpp"
#include "../../form_files/file_bytes.hpp"
#include <climits>
#include <cwchar>
#include <cwctype>
#include <exception>
#include <memory>

namespace Dcl::Detail
{
	// Exception strings may come from the C runtime or another library using the process code page.
	inline std::wstring DiagnosticText(std::string_view Text)
	{
		if (Text.empty())
			return {};
		if (Text.size() > INT_MAX)
			throw std::invalid_argument("Diagnostic is too large.");
		const auto Size = static_cast<int>(Text.size());
		UINT Page = CP_UTF8;
		int Count = MultiByteToWideChar(Page, MB_ERR_INVALID_CHARS, Text.data(), Size, nullptr, 0);
		if (!Count)
		{
			Page = CP_ACP;
			Count = MultiByteToWideChar(Page, 0, Text.data(), Size, nullptr, 0);
		}
		std::wstring Result(static_cast<std::size_t>(Count), L'\0');
		if (!Count || MultiByteToWideChar(Page, 0, Text.data(), Size, Result.data(), Count) != Count)
			throw std::invalid_argument("Invalid diagnostic.");
		return Result;
	}

	inline std::wstring WindowsErrorMessage(int Code)
	{
		wchar_t* Buffer = nullptr;
		const auto Count = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_ALLOCATE_BUFFER, nullptr,
			static_cast<DWORD>(Code), 0, reinterpret_cast<LPWSTR>(&Buffer), 0, nullptr);
		if (!Count)
			return {};
		const std::unique_ptr<wchar_t, decltype(&LocalFree)> Memory(Buffer, LocalFree);
		std::wstring Message(Buffer, Count);
		while (!Message.empty() && std::iswspace(Message.back()))
			Message.pop_back();
		return Message;
	}

	inline std::wstring ErrorCodeText(const std::error_code& Code)
	{
		auto Result = L"; " + DiagnosticText(Code.category().name()) + L" error ";
		if (Code.value() < 0)
		{
			wchar_t Hex[11];
			swprintf_s(Hex, L"0x%08X", static_cast<unsigned>(Code.value()));
			Result += Hex;
		}
		else
			Result += std::to_wstring(Code.value());
		Result += L'.';
		const auto Message = Code.category() == std::system_category() ? WindowsErrorMessage(Code.value()) : DiagnosticText(Code.message());
		if (!Message.empty())
			Result += L" " + Message;
		return Result;
	}

	inline std::wstring ErrorOperation(std::string_view What, const std::error_code& Code)
	{
		// MSVC appends the category message in its original encoding. Leave other formats intact.
		const auto Message = Code.message();
		if (What == Message)
			return L"Native operation failed";
		if (What.ends_with(": " + Message))
			What.remove_suffix(Message.size() + 2);
		return DiagnosticText(What);
	}

	inline std::wstring ErrorText(const std::exception_ptr& Failure, std::wstring_view ReportedPath = {})
	{
		try
		{
			std::rethrow_exception(Failure);
		}
		catch (const TFileOperationError& File)
		{
			auto Text = DiagnosticText(File.GetOperation());
			if (File.GetPath().native() != ReportedPath)
				Text += L": " + File.GetPath().native();
			return Text + ErrorCodeText(File.code());
		}
		catch (const TClipboardError& Clipboard)
		{
			return DiagnosticText(Clipboard.GetOperation()) + ErrorCodeText(Clipboard.code());
		}
		catch (const std::filesystem::filesystem_error& File)
		{
			// The base diagnostic precedes the lossy path conversion in filesystem_error::what().
			auto Text = ErrorOperation(File.std::system_error::what(), File.code());
			if (!File.path1().empty() && (File.path1().native() != ReportedPath || !File.path2().empty()))
				Text += L": " + File.path1().native();
			if (!File.path2().empty())
				Text += L" -> " + File.path2().native();
			return Text + ErrorCodeText(File.code());
		}
		catch (const std::system_error& Native)
		{
			return ErrorOperation(Native.what(), Native.code()) + ErrorCodeText(Native.code());
		}
		catch (const std::exception& Error)
		{
			return DiagnosticText(Error.what());
		}
	}
}
