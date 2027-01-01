#include <dcl/component_package_config.hpp>
#include <dcl/component_packages.hpp>
#include "package_validation.hpp"
#include "../../form_files/file_bytes.hpp"
#include "../../persistence/json_string.hpp"
#include <nlohmann_json/json.hpp>
#include <array>
#include <algorithm>
#include <utility>

namespace Dcl
{
	namespace
	{
		constexpr std::size_t MaximumBytes = 64 * 1024;

		void Normalize(TComponentPackageConfiguration& Configuration)
		{
			for (std::size_t I = 0; I < Configuration.Packages.size(); ++I)
			{
				auto& P = Configuration.Packages[I];
				if (!Detail::ComponentPackageIdentifier(P.Id))
					throw std::invalid_argument("Invalid configured package ID.");
				if (!P.Path.is_absolute() || P.Path.native().size() > 32767 || P.Path.native().find(L'\0') != P.Path.native().npos)
					throw std::invalid_argument("Configured package path must be an absolute bounded Windows path.");
				P.Path = P.Path.lexically_normal();
				for (std::size_t J = 0; J < I; ++J)
				{
					const auto& Previous = Configuration.Packages[J];
					if (P.Id == Previous.Id)
						throw std::invalid_argument("Duplicate configured package ID: " + P.Id);
					if (CompareStringOrdinal(P.Path.c_str(), -1, Previous.Path.c_str(), -1, TRUE) == CSTR_EQUAL)
						throw std::invalid_argument("Duplicate configured package path.");
				}
			}
		}

		class TConfigurationReader final : public nlohmann::json_sax<nlohmann::json>
		{
			enum class TKind
			{
				Root,
				Packages,
				Package
			};
			enum class TField
			{
				None,
				Format,
				Version,
				Packages,
				Id,
				Path,
				Enabled
			};

			struct TFrame
			{
				TKind Kind;
				unsigned Seen = 0;
				TField Field = TField::None;
			};

			std::array<TFrame, 3> Frames_{};
			std::size_t Depth_ = 0;
			TComponentPackageSetting Package_;
			bool Complete_ = false;

			[[noreturn]] static bool Bad(const char* Why)
			{
				throw std::invalid_argument(Why);
			}

			TFrame& Frame()
			{
				if (!Depth_)
					Bad("Unexpected package configuration value.");
				return Frames_[Depth_ - 1];
			}

			void Push(TKind Kind)
			{
				if (Depth_ == Frames_.size())
					Bad("Package configuration exceeds its schema depth.");
				Frames_[Depth_++] = { Kind };
			}

			TField Consume()
			{
				auto& F = Frame();
				if (F.Kind == TKind::Packages || F.Field == TField::None)
					Bad("Unexpected package configuration scalar.");
				return std::exchange(F.Field, TField::None);
			}

		public:
			TComponentPackageConfiguration Value;

			bool Complete() const noexcept
			{
				return Complete_;
			}

			bool null() override
			{
				return Bad("Unexpected null in package configuration.");
			}

			bool boolean(bool Enabled) override
			{
				if (Consume() != TField::Enabled)
					return Bad("Unexpected boolean in package configuration.");
				Package_.Enabled = Enabled;
				return true;
			}

			bool number_integer(number_integer_t) override
			{
				return Bad("Package configuration requires version 1.");
			}

			bool number_unsigned(number_unsigned_t Version) override
			{
				if (Consume() != TField::Version || Version != 1)
					return Bad("Package configuration requires version 1.");
				return true;
			}

			bool number_float(number_float_t, const string_t&) override
			{
				return Bad("Unexpected number in package configuration.");
			}

			bool string(string_t& Text) override
			{
				switch (Consume())
				{
					case TField::Format:
						if (Text != "DCL.ComponentPackages")
							return Bad("Unsupported package configuration format.");
						break;
					case TField::Id:
						Package_.Id = Text;
						break;
					case TField::Path:
						Package_.Path = std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(Text.data()), Text.size()));
						break;
					default:
						return Bad("Unexpected string in package configuration.");
				}
				return true;
			}

			bool binary(binary_t&) override
			{
				return Bad("Unexpected binary in package configuration.");
			}

			bool start_object(std::size_t) override
			{
				if (!Depth_ && !Complete_)
					Push(TKind::Root);
				else if (Frame().Kind == TKind::Packages)
				{
					Package_ = {};
					Push(TKind::Package);
				}
				else
					return Bad("Unexpected package configuration object or depth.");
				return true;
			}

			bool key(string_t& Key) override
			{
				auto& F = Frame();
				if (F.Field != TField::None)
					return Bad("Package configuration member has no value.");
				if (F.Kind == TKind::Root)
				{
					if (Key == "format")
						F.Field = TField::Format;
					else if (Key == "version")
						F.Field = TField::Version;
					else if (Key == "packages")
						F.Field = TField::Packages;
					else
						return Bad("Unknown package configuration member.");
				}
				else if (F.Kind == TKind::Package)
				{
					if (Key == "id")
						F.Field = TField::Id;
					else if (Key == "path")
						F.Field = TField::Path;
					else if (Key == "enabled")
						F.Field = TField::Enabled;
					else
						return Bad("Unknown package setting member.");
				}
				else
					return Bad("Unexpected package configuration key.");
				const auto Bit = 1u << static_cast<unsigned>(F.Field);
				if (F.Seen & Bit)
					return Bad("Duplicate package configuration member.");
				F.Seen |= Bit;
				return true;
			}

			bool end_object() override
			{
				const auto F = Frame();
				if (F.Field != TField::None)
					return Bad("Package configuration member has no value.");
				if (F.Kind == TKind::Root)
				{
					if (F.Seen != 0xEu)
						return Bad("Missing package configuration member.");
					Complete_ = true;
				}
				else if (F.Kind == TKind::Package)
				{
					if (F.Seen != 0x70u)
						return Bad("Missing package setting member.");
					Value.Packages.push_back(std::move(Package_));
				}
				else
					return Bad("Unexpected package configuration object end.");
				--Depth_;
				return true;
			}

			bool start_array(std::size_t) override
			{
				if (Consume() != TField::Packages)
					return Bad("Unexpected package configuration array.");
				Push(TKind::Packages);
				return true;
			}

			bool end_array() override
			{
				if (Frame().Kind != TKind::Packages)
					return Bad("Unexpected package configuration array end.");
				--Depth_;
				return true;
			}

			bool parse_error(std::size_t, const std::string&, const nlohmann::json::exception&) override
			{
				return Bad("Invalid package configuration JSON.");
			}
		};

		std::string Serialize(TComponentPackageConfiguration Configuration)
		{
			Normalize(Configuration);
			std::string Text;
			const auto Append = [&](std::string_view S)
			{
				if (S.size() > MaximumBytes - Text.size())
					throw std::length_error("Package configuration exceeds 64 KiB.");
				Text.append(S);
			};
			const auto String = [&](std::string_view S)
			{
				Detail::WriteJsonString(S, Append);
			};
			Append("{\"format\":\"DCL.ComponentPackages\",\"version\":1,\"packages\":[");
			for (std::size_t I = 0; I < Configuration.Packages.size(); ++I)
			{
				const auto& P = Configuration.Packages[I];
				if (I)
					Append(",");
				Append("{\"id\":");
				String(P.Id);
				Append(",\"path\":");
				const auto Path = P.Path.generic_u8string();
				String(std::string_view(reinterpret_cast<const char*>(Path.data()), Path.size()));
				Append(",\"enabled\":");
				Append(P.Enabled ? "true" : "false");
				Append("}");
			}
			Append("]}\n");
			return Text;
		}
	}

	TComponentPackageConfiguration Detail::NormalizePackageConfiguration(TComponentPackageConfiguration Configuration)
	{
		Normalize(Configuration);
		return Configuration;
	}

	std::filesystem::path DefaultComponentPackageConfigurationPath()
	{
		std::array<wchar_t, 32768> Directory{};
		const auto Size = GetEnvironmentVariableW(L"LOCALAPPDATA", Directory.data(), static_cast<DWORD>(Directory.size()));
		if (!Size || Size >= Directory.size())
			throw TComponentPackageError(TComponentPackageStage::Configuration, {}, "", "LOCALAPPDATA is missing or exceeds the Windows path bound.");
		const std::filesystem::path Base(std::wstring_view(Directory.data(), Size));
		if (!Base.is_absolute())
			throw TComponentPackageError(TComponentPackageStage::Configuration, {}, "", "LOCALAPPDATA must be absolute.");
		return Base / L"DCL" / L"Designer" / L"packages.json";
	}

	TComponentPackageConfiguration ReadComponentPackageConfiguration(const std::filesystem::path& Path)
	{
		try
		{
			const auto Bytes = Detail::ReadFileBytes(Path, MaximumBytes);
			TConfigurationReader Reader;
			if (!nlohmann::json::sax_parse(Bytes.begin(), Bytes.end(), &Reader) || !Reader.Complete())
				throw std::invalid_argument("Incomplete package configuration.");
			Normalize(Reader.Value);
			return std::move(Reader.Value);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			Detail::RethrowPackageConfigurationError(Path);
		}
	}

	void WriteComponentPackageConfiguration(const std::filesystem::path& Path, const TComponentPackageConfiguration& Configuration)
	{
		try
		{
			const auto Bytes = Serialize(Configuration);
			if (!Path.parent_path().empty())
				std::filesystem::create_directories(Path.parent_path());
			Detail::WriteFileBytes(Path, Bytes);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			Detail::RethrowPackageConfigurationError(Path);
		}
	}
}
