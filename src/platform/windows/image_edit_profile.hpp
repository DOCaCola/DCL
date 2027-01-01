#pragma once
#include <dcl/windows_image_edit.hpp>

namespace Dcl::Detail
{
	inline TImageColorDepth ImageDepth(std::int64_t Value)
	{
		if (Value == 16)
			return TImageColorDepth::Color16;
		if (Value == 24)
			return TImageColorDepth::Color24;
		if (Value == 32)
			return TImageColorDepth::Color32;
		throw std::out_of_range("Image depth requires RGB16, RGB24 or RGBA32.");
	}

	inline std::int64_t ImageDepthValue(TImageColorDepth Value)
	{
		switch (Value)
		{
			case TImageColorDepth::Color16:
				return 16;
			case TImageColorDepth::Color24:
				return 24;
			case TImageColorDepth::Color32:
				return 32;
		}
		throw std::invalid_argument("Unknown image depth.");
	}

	inline bool ImageEditProfileMatches(const TImageListEditValue& Value, TPixelSize Source, TLogicalSize Display, TImageColorDepth Depth)
	{
		return Value.SourceSize == Source && Value.DisplaySize == Display && Value.Depth == Depth;
	}

	inline void RequireEditableImageProfile(
		const TImageListEditValue& Value, bool Editable, TPixelSize Source, TLogicalSize Display, TImageColorDepth Depth)
	{
		if (!Editable && !ImageEditProfileMatches(Value, Source, Display, Depth))
			throw TImageError(TImageErrorCode::ProfileReadOnly, "The image profile is read-only in this editor.");
	}
}
