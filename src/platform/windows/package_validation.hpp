#pragma once
#include <dcl/component_package_config.hpp>
#include <dcl/component_packages.hpp>
#include "error_text.hpp"
#include "utf_conversion.hpp"
#include <algorithm>
#include <exception>
#include <string_view>
#include <system_error>

namespace Dcl::Detail
{
	DCL_API TComponentPackageConfiguration NormalizePackageConfiguration(TComponentPackageConfiguration);

	inline std::string PackageFailureText(const std::exception_ptr& Failure, std::wstring_view ReportedPath = {})
	{
		return Utf8(ErrorText(Failure, ReportedPath));
	}

	[[noreturn]] inline void RethrowPackageConfigurationError(const std::filesystem::path& Path)
	{
		std::throw_with_nested(
			TComponentPackageError(TComponentPackageStage::Configuration, Path, "", PackageFailureText(std::current_exception(), Path.native())));
	}

	inline bool ComponentPackageIdentifier(std::string_view S)
	{
		const auto Alpha = [](char C)
		{
			return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9');
		};
		return !S.empty() && S.size() < 128 && Alpha(S.front()) &&
			std::all_of(
				S.begin(), S.end(),
				[&](char C)
				{
					return Alpha(C) || C == '.' || C == '_' || C == '-';
				});
	}
}
