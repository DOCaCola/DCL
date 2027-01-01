#pragma once
#include <dcl/component_package_config.hpp>

namespace Dcl::Detail
{
	enum class TPackageSelection
	{
		Default,
		Disabled,
		Paths,
		Configuration
	};

	struct TResolvedPackageSelection
	{
		std::vector<std::filesystem::path> Paths;
		std::vector<std::string> ExpectedIds;
		std::filesystem::path SettingsPath;
	};

	struct TPackageOptions
	{
		TPackageSelection Selection = TPackageSelection::Default;
		std::vector<std::filesystem::path> Paths;
		std::filesystem::path Configuration;
		DCL_API bool Consume(int Argc, wchar_t* const* Argv, int& Index);
		DCL_API TResolvedPackageSelection Resolve(bool Designer) const;
	};
}
