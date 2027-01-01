#pragma once
#include <dcl/windows_images.hpp>
#include <span>

namespace Dcl::Detail
{
	enum class TCommandGlyph
	{
#define DCL_COMMAND_GLYPH(Name, File) Name,
#include "command_glyphs.def"
#undef DCL_COMMAND_GLYPH
		Count
	};
	TImageAsset CommandAsset(TCommandGlyph);
	DCL_API int AddCommandGlyph(TImageList&, TCommandGlyph);
	DCL_API TImageList& CreateCommandImages(TComponent& Owner, std::string_view Name, std::span<const TCommandGlyph>);
}
