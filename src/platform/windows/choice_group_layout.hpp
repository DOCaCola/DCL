#pragma once
#include <windows.h>
#include <cstddef>

namespace Dcl::Detail
{
	// The caller supplies a nonempty group and a validated column count. Integer
	// edge partitioning gives adjacent rows and columns the same shared edge.
	inline RECT ChoiceGroupItemBounds(RECT Client, int Columns, std::size_t Count, std::size_t Index) noexcept
	{
		const auto Rows = (Count + Columns - 1) / Columns;
		const auto Column = Index / Rows, Row = Index % Rows;
		const auto Width = Client.right - Client.left, Height = Client.bottom - Client.top;
		return { Client.left + static_cast<LONG>(Column * Width / Columns), Client.top + static_cast<LONG>(Row * Height / Rows),
			Client.left + static_cast<LONG>((Column + 1) * Width / Columns), Client.top + static_cast<LONG>((Row + 1) * Height / Rows) };
	}
} // namespace Dcl::Detail
