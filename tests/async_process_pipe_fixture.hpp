#pragma once
#include <array>
#include <cstddef>

namespace DclProcessFixture
{
	inline constexpr std::array<unsigned char, 9> Output{ 0, 0xff, 0xe2, 0x82, 0xac, 13, 10, 65, 65 };
	inline constexpr std::array<unsigned char, 4> Error{ 0x80, 0, 66, 67 };
	inline constexpr std::size_t FloodSize = 1024 * 1024;

	inline unsigned char FloodByte(std::size_t Offset, unsigned Seed)
	{
		return static_cast<unsigned char>((Offset * 13 + Seed) % 251);
	}
} // namespace DclProcessFixture
