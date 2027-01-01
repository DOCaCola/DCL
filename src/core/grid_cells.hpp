#pragma once
#include <dcl/grid_tracks.hpp>
#include <algorithm>
#include <span>

namespace Dcl::Detail
{
	struct TGridDimensions
	{
		int Columns;
		int Rows;

		bool Contains(TGridCell Cell) const
		{
			return Cell.Column >= 0 && Cell.Row >= 0 && Cell.ColumnSpan > 0 && Cell.RowSpan > 0 && Cell.Column <= Columns - Cell.ColumnSpan &&
				Cell.Row <= Rows - Cell.RowSpan;
		}
	};

	inline bool CellsOverlap(TGridCell A, TGridCell B)
	{
		return A.Column < B.Column + B.ColumnSpan && B.Column < A.Column + A.ColumnSpan && A.Row < B.Row + B.RowSpan && B.Row < A.Row + A.RowSpan;
	}

	inline bool CellAvailable(TGridDimensions Size, TGridCell Cell, std::span<const TGridCell> Used)
	{
		return Size.Contains(Cell) &&
			std::none_of(Used.begin(), Used.end(),
				[&](TGridCell Other)
				{
					return CellsOverlap(Cell, Other);
				});
	}

	inline TGridCell PlaceGridCell(TGridDimensions& Size, TGridExpandStyle Expand, TGridCell Cell, std::span<const TGridCell> Used)
	{
		if (Cell.ColumnSpan < 1 || Cell.RowSpan < 1)
			throw std::invalid_argument("Grid spans must be positive.");
		if (CellAvailable(Size, Cell, Used))
			return Cell;
		const bool RowMajor = Expand == TGridExpandStyle::AddRows;
		for (int Outer = 0; Outer < (RowMajor ? Size.Rows : Size.Columns); ++Outer)
		{
			for (int Inner = 0; Inner < (RowMajor ? Size.Columns : Size.Rows); ++Inner)
			{
				Cell.Column = RowMajor ? Inner : Outer;
				Cell.Row = RowMajor ? Outer : Inner;
				if (CellAvailable(Size, Cell, Used))
					return Cell;
			}
		}
		if (Expand == TGridExpandStyle::FixedSize || (RowMajor ? Cell.ColumnSpan > Size.Columns : Cell.RowSpan > Size.Rows))
			throw std::invalid_argument("No free grid cell accommodates this control.");
		auto& Count = RowMajor ? Size.Rows : Size.Columns;
		const int Span = RowMajor ? Cell.RowSpan : Cell.ColumnSpan;
		if (Count > std::numeric_limits<int>::max() - Span)
			throw std::overflow_error("Grid track count exhausted.");
		Cell.Column = RowMajor ? 0 : Count;
		Cell.Row = RowMajor ? Count : 0;
		Count += Span;
		return Cell;
	}

	inline TGridTracks ExtendGridTracks(const TGridTracks& Tracks, int Count)
	{
		if (Count == Tracks.GetCount())
			return Tracks;
		const auto Values = Tracks.GetValues();
		std::vector<TGridTrack> Extended(Values.begin(), Values.end());
		Extended.resize(Count, Extended.back());
		return TGridTracks(Extended);
	}
} // namespace Dcl::Detail
