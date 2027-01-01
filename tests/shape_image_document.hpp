#pragma once
#include <dcl/windows_graphics.hpp>
#include <array>

namespace DclShapeImageTests
{
	inline Dcl::TImageCollection Pixels()
	{
		const std::array<std::byte, 6> Pixels{ std::byte{ 0 }, std::byte{ 0 }, std::byte{ 255 }, std::byte{ 0 }, std::byte{ 255 }, std::byte{ 0 } };
		return Dcl::TImageCollection(
			std::array{ Dcl::TImageAsset(Dcl::TImageEntry(Dcl::TBitmapImageView{ 2, 1, Dcl::TBitmapAlphaMode::Opaque, Pixels, {} })) });
	}

	inline constexpr char ShapeId[] = "00000000000000000000000000000005";
	inline constexpr char ImageId[] = "00000000000000000000000000000006";
}
