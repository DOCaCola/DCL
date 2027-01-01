#include <dcl/form_files.hpp>
#include "file_bytes.hpp"
#include "form_path.hpp"
#include "../persistence/value_conversion.hpp"
#include <windows.h>
#include <algorithm>
#include <system_error>

namespace Dcl
{
	namespace
	{
		std::string FileOperationText(std::string_view Operation, const std::filesystem::path& Path)
		{
			const auto Text = Path.u8string();
			return std::string(Operation) + ": " + std::string(reinterpret_cast<const char*>(Text.data()), Text.size());
		}
	}

	Detail::TFileOperationError::TFileOperationError(std::string Operation, std::filesystem::path Path, int Code)
		: std::system_error(Code, std::system_category(), FileOperationText(Operation, Path))
		, Operation_(std::move(Operation))
		, Path_(std::move(Path))
	{
	}

	namespace
	{
		[[noreturn]] void FileError(const char* Operation, const std::filesystem::path& Path, DWORD Code)
		{
			throw Detail::TFileOperationError(Operation, Path, static_cast<int>(Code));
		}

		struct TFile
		{
			HANDLE Handle;

			~TFile()
			{
				if (Handle != INVALID_HANDLE_VALUE)
					CloseHandle(Handle);
			}

			void Close(const std::filesystem::path& Path)
			{
				const auto Value = Handle;
				Handle = INVALID_HANDLE_VALUE;
				if (!CloseHandle(Value))
					FileError("CloseHandle", Path, GetLastError());
			}
		};
	}

	void Detail::WriteFileBytes(const std::filesystem::path& Path, std::string_view Bytes)
	{
		TFile File{ CreateFileW(Path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr) };
		if (File.Handle == INVALID_HANDLE_VALUE)
			FileError("CreateFileW (write)", Path, GetLastError());
		for (std::size_t Offset = 0; Offset < Bytes.size();)
		{
			DWORD Written = 0;
			const auto Count = static_cast<DWORD>((std::min)(Bytes.size() - Offset, std::size_t{ 1024 * 1024 }));
			if (!WriteFile(File.Handle, Bytes.data() + Offset, Count, &Written, nullptr))
				FileError("WriteFile", Path, GetLastError());
			if (!Written)
				FileError("WriteFile", Path, ERROR_WRITE_FAULT);
			Offset += Written;
		}
		File.Close(Path);
	}

	std::string Detail::ReadFileBytes(const std::filesystem::path& Path, std::size_t Limit)
	{
		TFile File{ CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) };
		if (File.Handle == INVALID_HANDLE_VALUE)
			FileError("CreateFileW (read)", Path, GetLastError());
		LARGE_INTEGER Size{};
		if (!GetFileSizeEx(File.Handle, &Size))
			FileError("GetFileSizeEx", Path, GetLastError());
		if (static_cast<unsigned long long>(Size.QuadPart) > Limit)
		{
			const auto Utf8 = Path.u8string();
			throw std::length_error(
				"File exceeds byte limit " + std::to_string(Limit) + ": " + std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size()));
		}
		std::string Bytes(static_cast<std::size_t>(Size.QuadPart), '\0');
		for (std::size_t Offset = 0; Offset < Bytes.size();)
		{
			DWORD Read = 0;
			const auto Count = static_cast<DWORD>((std::min)(Bytes.size() - Offset, std::size_t{ 1024 * 1024 }));
			if (!ReadFile(File.Handle, Bytes.data() + Offset, Count, &Read, nullptr))
				FileError("ReadFile", Path, GetLastError());
			if (!Read)
				FileError("ReadFile", Path, ERROR_HANDLE_EOF);
			Offset += Read;
		}
		File.Close(Path);
		return Bytes;
	}

	void SaveFormFile(const std::filesystem::path& Path, const TFormDocument& Document, const TFormClassCatalog& Catalog, const TFormLimits& Limits,
		TFormDocumentPolicy Policy)
	{
		const auto Destination = Detail::CanonicalFormPath(Path);
		auto Output = Document;
		for (auto& [Name, File] : Output.GetData().Modules)
		{
			const auto& Sources = Output.GetData().ModuleSources;
			const auto Found = Sources.find(Name);
			if (Found == Sources.end())
				continue;
			const auto Relative = Found->second.SourcePath.lexically_relative(std::filesystem::absolute(Destination).parent_path());
			if (Relative.empty() || Relative == ".")
				throw std::invalid_argument("The module and its host must be distinct files on the same filesystem root.");
			const auto Utf8 = Relative.generic_u8string();
			File.assign(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
		}
		for (auto& Node : Output.GetData().Nodes)
		{
			if (!Node.Frame || !Node.InheritedFrom.empty() || !Node.Frame->SourcePath.is_absolute())
				continue;
			const auto Relative = Node.Frame->SourcePath.lexically_relative(std::filesystem::absolute(Path).parent_path());
			if (Relative.empty())
				throw std::invalid_argument("The frame and its host must share a filesystem root.");
			const auto Utf8 = Relative.generic_u8string();
			Node.Frame->File.assign(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
		}
		const auto Bytes = WriteForm(Output, Catalog, Limits, Policy);
		Detail::WriteFileBytes(Destination, Bytes);
	}

	TFormDocument ReadFormFile(
		const std::filesystem::path& Path, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
	{
		Detail::ValidateFormLimits(Limits);
		const auto Source = Detail::CanonicalFormPath(Path);
		const auto Bytes = Detail::ReadFileBytes(Source, Limits.InputBytes);
		return ReadFormSources(
			Bytes, std::filesystem::absolute(Source).lexically_normal(),
			[&](const auto& File)
			{
				return Detail::ReadFileBytes(File, Limits.InputBytes);
			},
			Catalog, Limits, Policy);
	}
}
