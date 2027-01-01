#include "test_support.hpp"
#include "package_fixture_paths.hpp"
#include "../src/platform/windows/package_options.hpp"
#include <dcl/component_packages.hpp>
#include <fstream>
#include <array>

namespace DclTests::Packages
{
	namespace
	{
		using namespace Dcl;
		using namespace Dcl::Detail;
		using namespace PackageFixturePaths;

		TPackageOptions Parse(std::vector<std::wstring> Text)
		{
			std::vector<wchar_t*> Args;
			for (auto& T : Text)
				Args.push_back(T.data());
			TPackageOptions Options;
			for (int I = 0; I < static_cast<int>(Args.size());)
				if (!Options.Consume(static_cast<int>(Args.size()), Args.data(), I))
					throw std::invalid_argument("Unknown fixture option.");
			return Options;
		}

		class TLocalApplicationData
		{
			std::wstring Previous_;

		public:
			explicit TLocalApplicationData(const std::filesystem::path& Value)
			{
				const auto Size = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
				if (!Size)
					throw std::runtime_error("Fixture requires LOCALAPPDATA.");
				Previous_.resize(Size);
				if (GetEnvironmentVariableW(L"LOCALAPPDATA", Previous_.data(), Size) != Size - 1)
					throw std::runtime_error("Cannot snapshot LOCALAPPDATA.");
				Previous_.resize(Size - 1);
				if (!SetEnvironmentVariableW(L"LOCALAPPDATA", Value.c_str()))
					throw std::runtime_error("Cannot set fixture LOCALAPPDATA.");
			}

			~TLocalApplicationData()
			{
				if (!SetEnvironmentVariableW(L"LOCALAPPDATA", Previous_.c_str()))
					std::terminate();
			}
		};
	}

	int StartupOptions(const std::filesystem::path& ParentDirectory)
	{
		const auto Directory = ParentDirectory / ("options-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(Directory);
		Run("explicit package selection and ambient isolation",
			[&]
			{
				const auto AmbientRoot = std::filesystem::absolute(Directory / L"ambient");
				const TLocalApplicationData Environment(AmbientRoot);
				const auto Ambient = DefaultComponentPackageConfigurationPath();
				CHECK(Ambient == AmbientRoot / L"DCL" / L"Designer" / L"packages.json");
				CHECK(TPackageOptions{}.Resolve(true).Paths.empty());
				std::filesystem::create_directories(Ambient.parent_path());
				{
					std::ofstream File(Ambient);
					File << "{malformed";
					if (!File)
						throw std::runtime_error("Ambient fixture write failed.");
				}
				CHECK(Throws<TComponentPackageError>(
					[]
					{
						(void)TPackageOptions{}.Resolve(true);
					}));
				const auto Generator = TPackageOptions{}.Resolve(false);
				CHECK(Generator.Paths.empty());
				CHECK(Generator.SettingsPath.empty());
				CHECK(Parse({ L"--no-packages" }).Resolve(true).Paths.empty());
				CHECK(Parse({ L"--package", dcl_meter_package_test.wstring() }).Resolve(true).Paths == std::vector{ dcl_meter_package_test });
				const auto ConfigPath = std::filesystem::absolute(Directory / L"profile.json");
				WriteComponentPackageConfiguration(ConfigPath,
					{ { { "dcl.example.meter", dcl_meter_package_test, true },
						{ "dcl.disabled", std::filesystem::absolute(Directory / L"absent.dll"), false } } });
				const auto Configured = Parse({ L"--package-config", ConfigPath.wstring() }).Resolve(true);
				CHECK(Configured.SettingsPath == ConfigPath);
				CHECK(Configured.Paths == std::vector{ dcl_meter_package_test });
				CHECK(Configured.ExpectedIds == std::vector<std::string>{ "dcl.example.meter" });
				CHECK(Parse({ L"--package-config", ConfigPath.wstring() }).Resolve(false).Paths == Configured.Paths);
				const std::array Bad{ std::vector<std::wstring>{ L"--no-packages", L"--no-packages" },
					std::vector<std::wstring>{ L"--no-packages", L"--package", L"a.dll" },
					std::vector<std::wstring>{ L"--package", L"a.dll", L"--no-packages" },
					std::vector<std::wstring>{ L"--package-config", L"a.json", L"--package", L"b.dll" },
					std::vector<std::wstring>{ L"--package", L"a.dll", L"--package-config", L"b.json" },
					std::vector<std::wstring>{ L"--package-config", L"a.json", L"--package-config", L"b.json" },
					std::vector<std::wstring>{ L"--package-config", L"a.json", L"--no-packages" }, std::vector<std::wstring>{ L"--package" },
					std::vector<std::wstring>{ L"--package-config" } };
				for (const auto& Args : Bad)
					CHECK(Throws<TComponentPackageError>(
						[&]
						{
							(void)Parse(Args);
						}));
				std::vector<std::wstring> Many;
				for (unsigned I = 0; I < 65; ++I)
				{
					Many.push_back(L"--package");
					Many.push_back(L"a.dll");
				}
				CHECK(Parse(Many).Resolve(false).Paths.size() == 65);
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						(void)Parse({ L"--package-config", (Directory / L"missing.json").wstring() }).Resolve(false);
					}));
				WriteComponentPackageConfiguration(Ambient, { { { "dcl.example.meter", dcl_meter_package_test, true } } });
				CHECK(TPackageOptions{}.Resolve(true).Paths == Configured.Paths);
				CHECK(TPackageOptions{}.Resolve(false).Paths.empty());
				const auto Explicit =
					Parse({ L"--package", dcl_package_derived.wstring(), L"--package", dcl_meter_package_test.wstring() }).Resolve(true);
				CHECK((Explicit.Paths == std::vector{ dcl_package_derived, dcl_meter_package_test }));
				CHECK(Explicit.ExpectedIds.empty());
			});
		Run("resource preflight never executes the selected DLLs",
			[]
			{
				CHECK(GetModuleHandleW(dcl_meter_package_test.filename().c_str()) == nullptr);
				CHECK(GetModuleHandleW(dcl_package_derived.filename().c_str()) == nullptr);
				const auto Meter = InspectComponentPackage(dcl_meter_package_test);
				CHECK(Meter.Id == "dcl.example.meter");
				CHECK(Meter.Version == "1.0.0");
				CHECK(Meter.Dependencies.empty());
				const auto Derived = InspectComponentPackage(dcl_package_derived);
				CHECK(Derived.Dependencies.size() == 1);
				if (Derived.Dependencies.size() != 1)
					throw std::logic_error("Derived package dependency absent.");
				CHECK(Derived.Dependencies[0].Id == Meter.Id);
				CHECK(Derived.Dependencies[0].Version == Meter.Version);
				const std::array Paths{ dcl_package_derived, dcl_meter_package_test };
				const auto Ordered = PreflightComponentPackages(Paths);
				CHECK(Ordered.size() == 2);
				CHECK(Ordered.at(0).Id == Meter.Id);
				CHECK(Ordered.at(1).Id == Derived.Id);
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						const std::array P{ dcl_package_derived };
						(void)PreflightComponentPackages(P);
					}));
				const std::array WrongIds{ std::string("dcl.wrong"), Meter.Id };
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						(void)PreflightComponentPackages(Paths, WrongIds);
					}));
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						(void)LoadComponentPackages(Paths, {}, {}, WrongIds);
					}));
				const std::array ShortIds{ Meter.Id };
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						(void)PreflightComponentPackages(Paths, ShortIds);
					}));
				CHECK(GetModuleHandleW(dcl_meter_package_test.filename().c_str()) == nullptr);
				CHECK(GetModuleHandleW(dcl_package_derived.filename().c_str()) == nullptr);
			});
		return Failures ? 1 : 0;
	}
}
