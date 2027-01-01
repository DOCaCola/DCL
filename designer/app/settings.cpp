#include <dcl/designer_host.hpp>
#include "appearance_settings.hpp"
#include "../../src/form_files/file_bytes.hpp"
#include <nlohmann_json/json.hpp>
#include <array>
#include <set>

namespace DclDesigner
{
	namespace
	{
		void Validate(const TDesignerGridSettings& Settings)
		{
			if (Settings.Spacing < 1 || Settings.Spacing > 256)
				throw std::out_of_range("Grid spacing must be between 1 and 256.");
		}

		// A settings file of the designer: the given absolute path, or the named file
		// in the designer's folder under the user's local application data.
		std::filesystem::path SettingsFile(const std::filesystem::path& Path, std::wstring_view Name)
		{
			auto File = Path;
			if (File.empty())
			{
				std::array<wchar_t, 32768> Directory{};
				const auto Size = GetEnvironmentVariableW(L"LOCALAPPDATA", Directory.data(), static_cast<DWORD>(Directory.size()));
				if (!Size || Size >= Directory.size())
					throw std::runtime_error("LOCALAPPDATA is missing or exceeds the Windows path bound.");
				const std::filesystem::path Base(std::wstring_view(Directory.data(), Size));
				if (!Base.is_absolute())
					throw std::invalid_argument("LOCALAPPDATA must be absolute.");
				File = Base / L"DCL" / L"Designer" / Name;
			}
			if (!File.is_absolute())
				throw std::invalid_argument("Designer settings path must be absolute.");
			return File;
		}

		void WriteSettingsFile(const std::filesystem::path& File, std::string_view Text)
		{
			if (!File.parent_path().empty())
				std::filesystem::create_directories(File.parent_path());
			Dcl::Detail::WriteFileBytes(File, Text);
		}

		class TFileGridSettings final : public TDesignerGridSettingsStore
		{
		public:
			explicit TFileGridSettings(std::filesystem::path Path)
				: Path_(std::move(Path))
			{
			}

			TDesignerGridSettings Load() const override
			{
				if (!std::filesystem::exists(Path_))
					return {};
				const auto Text = Dcl::Detail::ReadFileBytes(Path_, 4096);
				std::set<std::string> Keys;
				const auto Value = nlohmann::json::parse(Text,
					[&](int Depth, nlohmann::json::parse_event_t Event, nlohmann::json& Item)
					{
						using E = nlohmann::json::parse_event_t;
						if (Event == E::array_start || (Event == E::object_start && Depth != 0))
							throw std::invalid_argument("Designer grid settings must be one flat object.");
						if (Event == E::key && !Keys.insert(Item.get<std::string>()).second)
							throw std::invalid_argument("Duplicate designer grid setting.");
						return true;
					});
				if (!Value.is_object() || Keys != std::set<std::string>{ "format", "version", "snapToGrid", "showGrid", "spacing" } ||
					Value["format"] != "DCL.DesignerGrid" || !Value["version"].is_number_unsigned() || Value["version"] != 2 ||
					!Value["snapToGrid"].is_boolean() || !Value["showGrid"].is_boolean() || !Value["spacing"].is_number_integer())
					throw std::invalid_argument("Invalid designer grid settings schema.");
				const auto Spacing = Value["spacing"].get<std::int64_t>();
				if (Spacing < 1 || Spacing > 256)
					throw std::out_of_range("Grid spacing must be between 1 and 256.");
				return { Value["snapToGrid"].get<bool>(), Value["showGrid"].get<bool>(), static_cast<int>(Spacing) };
			}

			void Save(const TDesignerGridSettings& Settings) override
			{
				Validate(Settings);
				const auto Text = std::string("{\"format\":\"DCL.DesignerGrid\",\"version\":2,\"snapToGrid\":") +
					(Settings.SnapToGrid ? "true" : "false") + ",\"showGrid\":" + (Settings.ShowGrid ? "true" : "false") +
					",\"spacing\":" + std::to_string(Settings.Spacing) + "}\n";
				WriteSettingsFile(Path_, Text);
			}

		private:
			std::filesystem::path Path_;
		};

		class TFileLayoutSettings final : public TDesignerLayoutStore
		{
		public:
			explicit TFileLayoutSettings(std::filesystem::path Path)
				: Path_(std::move(Path))
			{
			}

			std::string Load() const override
			{
				if (!std::filesystem::exists(Path_))
					return {};
				return Dcl::Detail::ReadFileBytes(Path_, 1 << 20);
			}

			void Save(std::string_view Layout) override
			{
				WriteSettingsFile(Path_, Layout);
			}

		private:
			std::filesystem::path Path_;
		};
	}

	Dcl::TColorMode LoadDesignerColorMode(const std::filesystem::path& Path)
	{
		const auto File = SettingsFile(Path, L"appearance.json");
		if (!std::filesystem::exists(File))
			return Dcl::TColorMode::Light;
		const auto Settings = nlohmann::json::parse(Dcl::Detail::ReadFileBytes(File, 4096));
		const auto& Mode = Settings.at("colorMode");
		if (Mode == "Light")
			return Dcl::TColorMode::Light;
		if (Mode == "Dark")
			return Dcl::TColorMode::Dark;
		if (Mode == "System")
			return Dcl::TColorMode::System;
		throw std::invalid_argument("Unknown designer color mode.");
	}

	void SaveDesignerColorMode(Dcl::TColorMode Mode, const std::filesystem::path& Path)
	{
		const char* Name;
		switch (Mode)
		{
			case Dcl::TColorMode::Light:
				Name = "Light";
				break;
			case Dcl::TColorMode::Dark:
				Name = "Dark";
				break;
			case Dcl::TColorMode::System:
				Name = "System";
				break;
			default:
				throw std::invalid_argument("Unknown designer color mode.");
		}
		WriteSettingsFile(SettingsFile(Path, L"appearance.json"), nlohmann::json{ { "colorMode", Name } }.dump() + "\n");
	}

	std::shared_ptr<TDesignerGridSettingsStore> CreateDesignerGridSettingsStore(const std::filesystem::path& Path)
	{
		return std::make_shared<TFileGridSettings>(SettingsFile(Path, L"grid.json"));
	}

	std::shared_ptr<TDesignerLayoutStore> CreateDesignerLayoutStore(const std::filesystem::path& Path)
	{
		return std::make_shared<TFileLayoutSettings>(SettingsFile(Path, L"layout.json"));
	}
}
