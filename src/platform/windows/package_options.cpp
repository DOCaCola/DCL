#include "package_options.hpp"
#include "package_validation.hpp"
#include <dcl/component_packages.hpp>

namespace Dcl::Detail
{
	bool TPackageOptions::Consume(int Argc, wchar_t* const* Argv, int& Index)
	{
		const std::wstring_view Flag(Argv[Index]);
		if (Flag != L"--package" && Flag != L"--package-config" && Flag != L"--no-packages")
			return false;
		const auto Refuse = [&](const char* Why)
		{
			throw TComponentPackageError(TComponentPackageStage::Configuration, {}, "", Why);
		};
		if (Flag == L"--no-packages")
		{
			if (Selection != TPackageSelection::Default)
				Refuse("--no-packages cannot be repeated or combined with --package or --package-config.");
			Selection = TPackageSelection::Disabled;
			++Index;
			return true;
		}
		if (Index + 1 == Argc)
			Refuse("Missing package option value.");
		if (Flag == L"--package")
		{
			if (Selection != TPackageSelection::Default && Selection != TPackageSelection::Paths)
				Refuse("--package cannot be combined with --package-config or --no-packages.");
			Paths.emplace_back(Argv[Index + 1]);
			Selection = TPackageSelection::Paths;
		}
		else
		{
			if (Selection != TPackageSelection::Default)
				Refuse("--package-config cannot be repeated or combined with --package or --no-packages.");
			Configuration = Argv[Index + 1];
			Selection = TPackageSelection::Configuration;
		}
		Index += 2;
		return true;
	}

	TResolvedPackageSelection TPackageOptions::Resolve(bool Designer) const
	{
		TResolvedPackageSelection Result;
		try
		{
			if (Selection == TPackageSelection::Configuration)
				Result.SettingsPath = Configuration;
			else if (Designer)
				Result.SettingsPath = DefaultComponentPackageConfigurationPath();
			if (Selection == TPackageSelection::Paths)
				Result.Paths = Paths;
			else if (Selection == TPackageSelection::Configuration ||
				(Designer && Selection == TPackageSelection::Default && std::filesystem::exists(Result.SettingsPath)))
			{
				const auto Config = ReadComponentPackageConfiguration(Result.SettingsPath);
				for (const auto& P : Config.Packages)
					if (P.Enabled)
					{
						Result.Paths.push_back(P.Path);
						Result.ExpectedIds.push_back(P.Id);
					}
			}
			return Result;
		}
		catch (const TComponentPackageError&)
		{
			throw;
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			RethrowPackageConfigurationError(Result.SettingsPath);
		}
	}
}
