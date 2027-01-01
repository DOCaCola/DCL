#include "command_glyphs.hpp"
#include "color_mode.hpp"
#include <array>
#include <span>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Dcl::Detail
{
	namespace
	{
		struct TIconFrame
		{
			int Width, Height;
			std::span<const unsigned char> Pixels, Mask;
		};

		template<std::size_t N, std::size_t M>
		constexpr TIconFrame Frame(int Width, int Height, const unsigned char (&Pixels)[N], const unsigned char (&Mask)[M])
		{
			if (Width < 1 || Height < 1 || Width > 256 || Height > 256 || N != static_cast<std::size_t>(Width) * Height * 4 ||
				M != static_cast<std::size_t>((Width + 7) / 8) * Height)
				throw "Invalid command source planes";
			return { Width, Height, Pixels, Mask };
		}

#include "command_glyph_data.inc"
		constexpr std::array<std::span<const TIconFrame>, static_cast<std::size_t>(TCommandGlyph::Count)> Icons{
#define DCL_COMMAND_GLYPH(Name, File) Glyph_##Name,
#include "command_glyphs.def"
#undef DCL_COMMAND_GLYPH
		};
	}

	TImageAsset CommandAsset(TCommandGlyph Glyph)
	{
		const auto Index = static_cast<std::size_t>(Glyph);
		if (Index >= Icons.size())
			throw std::invalid_argument("Unknown command glyph.");
		std::vector<TImageEntry> Variants;
		Variants.reserve(Icons[Index].size());
		auto Frames = Icons[Index];
		if (DarkModeEnabled())
			switch (Glyph)
			{
#define DCL_COMMAND_GLYPH(Name, File)                                                                                                                \
	case TCommandGlyph::Name:                                                                                                                        \
		Frames = Glyph_Dark##Name;                                                                                                                   \
		break;
#include "command_dark_glyphs.def"
#undef DCL_COMMAND_GLYPH
				default:
					break;
			}
		for (const auto& Source : Frames)
			Variants.emplace_back(
				TColorIconView{ Source.Width, Source.Height, TImagePixelFormat::Bgra32, std::as_bytes(Source.Pixels), std::as_bytes(Source.Mask) });
		return TImageAsset(Variants);
	}

	int AddCommandGlyph(TImageList& Images, TCommandGlyph Glyph)
	{
		return Images.AddAsset(CommandAsset(Glyph));
	}

	namespace
	{
		class TCommandImages final : public TImageList
		{
		public:
			TCommandImages(TConstructionKey Key, std::span<const TCommandGlyph> Source)
				: TImageList(Key)
				, Glyphs(Source.begin(), Source.end())
			{
			}

			void ColorModeChanged() override
			{
				if (Dark == DarkModeEnabled())
					return;
				std::vector<TImageAsset> Assets;
				Assets.reserve(Glyphs.size());
				for (auto Glyph : Glyphs)
					Assets.push_back(CommandAsset(Glyph));
				SetImages(TImageCollection(Assets));
				Dark = DarkModeEnabled();
			}

		private:
			std::vector<TCommandGlyph> Glyphs;
			std::optional<bool> Dark;
		};
	}

	TImageList& CreateCommandImages(TComponent& Owner, std::string_view Name, std::span<const TCommandGlyph> Glyphs)
	{
		auto Images = MakeComponent<TCommandImages>(TConstructionContext(Owner.GetContext()), Glyphs);
		Images->SetName(Name);
		Images->ColorModeChanged();
		return Owner.Adopt(std::move(Images));
	}
}
