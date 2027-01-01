#pragma once
#include <dcl/api.hpp>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace Dcl::Detail
{
	class TFileOperationError : public std::system_error
	{
	public:
		DCL_API TFileOperationError(std::string Operation, std::filesystem::path Path, int Code);

		const std::string& GetOperation() const noexcept
		{
			return Operation_;
		}

		const std::filesystem::path& GetPath() const noexcept
		{
			return Path_;
		}

	private:
		std::string Operation_;
		std::filesystem::path Path_;
	};

	DCL_API void WriteFileBytes(const std::filesystem::path&, std::string_view);
	DCL_API std::string ReadFileBytes(const std::filesystem::path&, std::size_t Limit);
}
