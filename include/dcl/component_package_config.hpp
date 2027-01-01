#pragma once
#include <dcl/api.hpp>
#include <filesystem>
#include <string>
#include <vector>

namespace Dcl
{
	struct TComponentPackageSetting
	{
		std::string Id;
		std::filesystem::path Path;
		bool Enabled = true;
		bool operator==(const TComponentPackageSetting&) const = default;
	};

	struct TComponentPackageConfiguration
	{
		std::vector<TComponentPackageSetting> Packages;
		bool operator==(const TComponentPackageConfiguration&) const = default;
	};

	DCL_API std::filesystem::path DefaultComponentPackageConfigurationPath();
	DCL_API TComponentPackageConfiguration ReadComponentPackageConfiguration(const std::filesystem::path&);
	DCL_API void WriteComponentPackageConfiguration(const std::filesystem::path&, const TComponentPackageConfiguration&);
}
