#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace DclTests::ImageFileFixtures
{
	using TBytes = std::vector<std::byte>;

	inline void Put(TBytes& B, std::size_t At, std::uint32_t Value, unsigned Count = 4)
	{
		for (unsigned I = 0; I < Count; ++I)
			B.at(At + I) = static_cast<std::byte>((Value >> (8 * I)) & 255);
	}

	inline TBytes Dib(int W, int H, unsigned Depth, bool Icon = false, bool TopDown = false, unsigned Header = 40, bool Fields = false)
	{
		const auto Palette = Depth <= 8 ? 1u << Depth : 0;
		const auto Table = Header + (Fields && Header == 40 ? 12 : 0) + Palette * 4;
		const auto Stride = ((W * Depth + 31) / 32) * 4;
		const auto MaskStride = ((W + 31) / 32) * 4;
		TBytes B(Table + Stride * H + (Icon ? MaskStride * H : 0));
		Put(B, 0, Header);
		Put(B, 4, W);
		Put(B, 8, Icon ? H * 2 : TopDown ? -H : H);
		Put(B, 12, 1, 2);
		Put(B, 14, Depth, 2);
		Put(B, 16, Fields ? 3 : 0);
		Put(B, 20, Stride * H);
		if (Fields)
		{
			Put(B, 40, Depth == 16 ? 0xf800 : 0xff0000);
			Put(B, 44, Depth == 16 ? 0x7e0 : 0xff00);
			Put(B, 48, Depth == 16 ? 0x1f : 0xff);
			if (Header >= 108 && Depth == 32)
				Put(B, 52, 0xff000000);
		}
		if (Header >= 108)
			Put(B, 56, 0x73524742);
		for (unsigned I = 0; I < Palette; ++I)
		{
			const auto At = Header + I * 4;
			Put(B, At, Depth == 1 ? (I ? 0xffffff : 0) : (I ? 0x654f3d : 0x25170b));
		}
		for (int Y = 0; Y < H; ++Y)
			for (int X = 0; X < W; ++X)
			{
				const auto Row = Table + (TopDown ? Y : H - 1 - Y) * Stride;
				if (Depth >= 24)
				{
					const auto At = Row + X * (Depth / 8);
					B[At] = static_cast<std::byte>(30 + X);
					B[At + 1] = static_cast<std::byte>(60 + Y);
					B[At + 2] = static_cast<std::byte>(90 + X + Y);
					if (Depth == 32)
						B[At + 3] = std::byte{ 128 };
				}
				else if (Depth == 16)
					Put(B, Row + X * 2, Fields ? 0x7e0 : 0x3e0, 2);
				else if (Depth == 8)
					B[Row + X] = static_cast<std::byte>((X + Y) % 2);
				else if (Depth == 4)
					B[Row + X / 2] |= static_cast<std::byte>(((X + Y) % 2) << (X % 2 ? 0 : 4));
				else
					B[Row + X / 8] |= static_cast<std::byte>((X == 0 && Y == 0 ? 1 : 0) << (7 - X % 8));
			}
		if (Icon)
			B[Table + Stride * H + (H - 1) * MaskStride] = std::byte{ 128 };
		return B;
	}

	inline TBytes Bitmap(int W, int H, unsigned Depth, bool TopDown = false, unsigned Header = 40, bool Fields = false)
	{
		const auto D = Dib(W, H, Depth, false, TopDown, Header, Fields);
		const auto Palette = Depth <= 8 ? 1u << Depth : 0;
		TBytes B(14 + D.size());
		Put(B, 0, 0x4d42, 2);
		Put(B, 2, static_cast<std::uint32_t>(B.size()));
		Put(B, 10, 14 + Header + (Fields && Header == 40 ? 12 : 0) + Palette * 4);
		std::copy(D.begin(), D.end(), B.begin() + 14);
		return B;
	}

	struct TFrame
	{
		int W, H;
		unsigned Depth;
		TBytes Bytes;
	};

	inline TBytes Icon(std::span<const TFrame> Frames)
	{
		const auto Directory = 6 + Frames.size() * 16;
		TBytes B(Directory);
		Put(B, 2, 1, 2);
		Put(B, 4, static_cast<unsigned>(Frames.size()), 2);
		for (std::size_t I = 0; I < Frames.size(); ++I)
		{
			const auto& F = Frames[I];
			const auto At = 6 + I * 16;
			Put(B, At, F.W == 256 ? 0 : F.W, 1);
			Put(B, At + 1, F.H == 256 ? 0 : F.H, 1);
			Put(B, At + 4, 1, 2);
			Put(B, At + 6, F.Depth, 2);
			Put(B, At + 8, static_cast<std::uint32_t>(F.Bytes.size()));
			Put(B, At + 12, static_cast<std::uint32_t>(B.size()));
			B.insert(B.end(), F.Bytes.begin(), F.Bytes.end());
		}
		return B;
	}

	inline TBytes RepeatedIcon(unsigned Count)
	{
		const auto Payload = Dib(16, 16, 24, true);
		const auto Directory = 6 + static_cast<std::size_t>(Count) * 16;
		TBytes B(Directory + Payload.size());
		Put(B, 2, 1, 2);
		Put(B, 4, Count, 2);
		for (unsigned I = 0; I < Count; ++I)
		{
			const auto At = 6 + static_cast<std::size_t>(I) * 16;
			Put(B, At, 16, 1);
			Put(B, At + 1, 16, 1);
			Put(B, At + 4, 1, 2);
			Put(B, At + 6, 24, 2);
			Put(B, At + 8, static_cast<std::uint32_t>(Payload.size()));
			Put(B, At + 12, static_cast<std::uint32_t>(Directory));
		}
		std::copy(Payload.begin(), Payload.end(), B.begin() + Directory);
		return B;
	}
}
