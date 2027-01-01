#include "test_support.hpp"
#include "../src/platform/windows/utf_conversion.hpp"
#include <dcl/component_package_config.hpp>
#include <dcl/component_packages.hpp>
#include <fstream>
#include <iterator>
#include <array>
#include <algorithm>

namespace DclTests::Packages
{
	namespace
	{
		using namespace Dcl;
		namespace Fs = std::filesystem;

		void Put(const Fs::path& Path, std::string_view Bytes)
		{
			std::ofstream File(Path, std::ios::binary | std::ios::trunc);
			File.exceptions(std::ios::badbit | std::ios::failbit);
			File.write(Bytes.data(), static_cast<std::streamsize>(Bytes.size()));
			File.close();
		}

		std::string Get(const Fs::path& Path)
		{
			std::ifstream File(Path, std::ios::binary);
			File.exceptions(std::ios::badbit);
			if (!File)
				throw std::runtime_error("Cannot open package settings fixture.");
			return { std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
		}

		std::string Replace(std::string Text, std::string_view From, std::string_view To)
		{
			const auto Before = Text;
			const auto At = Text.find(From);
			if (At == Text.npos)
				throw std::logic_error("Package settings mutation target missing.");
			Text.replace(At, From.size(), To);
			if (Text == Before)
				throw std::logic_error("Package settings mutation did not change bytes.");
			return Text;
		}
	}

	int Configuration(const Fs::path& ParentDirectory)
	{
		const auto Directory = ParentDirectory / ("settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		Fs::create_directories(Directory);
		const auto Path = Directory / L"packages.json";
		Run("package settings schema and ordinary file operations",
			[&]
			{
				const TComponentPackageConfiguration Input{
					{ { "dcl.example.meter", Fs::absolute(Directory) / L"sub" / L".." / L"quote\" \u00e4.dll", true },
						{ "dcl.test.disabled", Fs::absolute(Directory / L"disabled.dll"), false } }
				};
				auto Expected = Input;
				for (auto& P : Expected.Packages)
					P.Path = P.Path.lexically_normal();
				CHECK(std::find(Input.Packages[0].Path.begin(), Input.Packages[0].Path.end(), Fs::path(L"..")) != Input.Packages[0].Path.end());
				CHECK(Input.Packages[0].Path != Expected.Packages[0].Path);
				const auto Original = Input.Packages[0].Path.generic_u8string(), Normalized = Expected.Packages[0].Path.generic_u8string();
				std::printf("PACKAGE_SETTINGS_PATH original=%s normalized=%s\n", reinterpret_cast<const char*>(Original.c_str()),
					reinterpret_cast<const char*>(Normalized.c_str()));
				WriteComponentPackageConfiguration(Path, Input);
				const auto Bytes = Get(Path);
				CHECK(Bytes.find("quote\\\"") != Bytes.npos);
				CHECK(Bytes.ends_with("]}\n"));
				CHECK(ReadComponentPackageConfiguration(Path) == Expected);
				CHECK(Input.Packages[0].Path != Expected.Packages[0].Path);
				const std::array Invalid{ std::string{}, std::string("{}"), std::string("[]"), std::string("null"), Bytes + "{}",
					Replace(Bytes, "\"version\":1", "\"version\":2"), Replace(Bytes, "\"version\":1", "\"version\":-1"),
					Replace(Bytes, "\"version\":1", "\"version\":1.0"), Replace(Bytes, "\"version\":1", "\"version\":true"),
					Replace(Bytes, "\"version\":1", "\"version\":1,\"version\":1"), Replace(Bytes, "\"version\":1,", ""),
					Replace(Bytes, "DCL.ComponentPackages", "DCL.Other"), Replace(Bytes, "\"packages\":[", "\"unknown\":0,\"packages\":["),
					Replace(Bytes, "\"packages\":[", "\"packages\":{"), Replace(Bytes, "\"enabled\":true", "\"enabled\":null"),
					Replace(Bytes, "\"enabled\":true", "\"enabled\":1"), Replace(Bytes, "\"enabled\":true", "\"enabled\":\"true\""),
					Replace(Bytes, "\"enabled\":true", "\"enabled\":true,\"enabled\":false"),
					Replace(Bytes, "\"enabled\":true", "\"extra\":false,\"enabled\":true"), Replace(Bytes, "\"enabled\":true", "\"enabled\":[]"),
					Replace(Bytes, "\"enabled\":true", "\"enabled\":{}"), Replace(Bytes, "dcl.test.disabled", "dcl.example.meter"),
					Replace(Bytes, "dcl.test.disabled", "bad id"),
					std::string(R"({"format":"DCL.ComponentPackages","version":1,"packages":[{"id":"a","path":"relative.dll","enabled":true}]})"),
					std::string(
						R"({"format":"DCL.ComponentPackages","version":1,"packages":[{"id":"a","path":"C:/DCL/m\u0000.dll","enabled":true}]})"),
					std::string(
						R"({"format":"DCL.ComponentPackages","version":1,"packages":[{"id":"a","path":"C:/DCL/Meter.dll","enabled":true},{"id":"b","path":"c:/dcl/METER.dll","enabled":false}]})"),
					std::string(65537, ' '), Bytes.substr(0, Bytes.size() - 2) };
				for (std::size_t I = 0; I < Invalid.size(); ++I)
				{
					Put(Path, Invalid[I]);
					bool Refused = false;
					try
					{
						(void)ReadComponentPackageConfiguration(Path);
					}
					catch (const TComponentPackageError& E)
					{
						CHECK(E.GetStage() == TComponentPackageStage::Configuration);
						CHECK(E.GetPath() == Path);
						Refused = true;
						if (Invalid[I].size() == 65537)
						{
							const auto Utf8 = Path.u8string();
							CHECK(std::string_view(E.what()).find("File exceeds byte limit 65536: " +
									  std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size())) != std::string_view::npos);
						}
					}
					CHECK(Refused);
					std::printf("PACKAGE_SETTINGS_REFUSAL case=%zu bytes=%zu refused=%d\n", I, Invalid[I].size(), Refused);
				}
				WriteComponentPackageConfiguration(Path, Input);
				auto Bad = Input;
				Bad.Packages[1].Id = Bad.Packages[0].Id;
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						WriteComponentPackageConfiguration(Path, Bad);
					}));
				CHECK(Get(Path) == Bytes);
				Bad = Input;
				Bad.Packages[1].Path = Expected.Packages[0].Path;
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						WriteComponentPackageConfiguration(Path, Bad);
					}));
				CHECK(Get(Path) == Bytes);
				Bad = Input;
				Bad.Packages[0].Path = L"relative.dll";
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						WriteComponentPackageConfiguration(Path, Bad);
					}));
				CHECK(Get(Path) == Bytes);
				Bad = Input;
				Bad.Packages.resize(65, Input.Packages[0]);
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						WriteComponentPackageConfiguration(Path, Bad);
					}));
				CHECK(Get(Path) == Bytes);
				const auto Missing = Directory / L"文.json";
				try
				{
					(void)ReadComponentPackageConfiguration(Missing);
					CHECK(false);
				}
				catch (const TComponentPackageError& E)
				{
					const auto Message = Detail::Wide(E.what());
					CHECK(Message.starts_with(L"DCL package configuration " + Missing.native() + L": CreateFileW (read); system error 2. "));
					CHECK(Message.find(Missing.native()) == Message.rfind(Missing.native()));
				}
				const auto Blocked = Directory / L"file-parent";
				Put(Blocked, "parent");
				CHECK(Throws<TComponentPackageError>(
					[&]
					{
						WriteComponentPackageConfiguration(Blocked / L"child.json", Input);
					}));
				CHECK(Get(Blocked) == "parent");
				WriteComponentPackageConfiguration(Path, {});
				CHECK(ReadComponentPackageConfiguration(Path).Packages.empty());
				WriteComponentPackageConfiguration(Directory / L"new" / L"settings.json", Input);
				CHECK(ReadComponentPackageConfiguration(Directory / L"new" / L"settings.json") == Expected);
				TComponentPackageConfiguration Many;
				for (unsigned I = 0; I < 65; ++I)
					Many.Packages.push_back({ "pkg." + std::to_string(I), Fs::absolute(Directory / (std::to_string(I) + ".dll")), I % 2 == 0 });
				WriteComponentPackageConfiguration(Path, Many);
				CHECK(ReadComponentPackageConfiguration(Path) == Many);
			});
		return Failures ? 1 : 0;
	}
}
