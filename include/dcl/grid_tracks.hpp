#pragma once
#include <dcl/list_view_data.hpp>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>

namespace Dcl
{
	enum class TGridSizeStyle
	{
		Absolute,
		Percent,
		Auto
	};
	enum class TGridExpandStyle
	{
		AddRows,
		AddColumns,
		FixedSize
	};

	struct TGridTrack
	{
		TGridSizeStyle SizeStyle = TGridSizeStyle::Percent;
		double Value = 50;
		bool operator==(const TGridTrack&) const = default;
	};

	using TGridTracks = Detail::TListRecords<TGridTrack>;

	struct TGridCell
	{
		int Column = -1, Row = -1, ColumnSpan = 1, RowSpan = 1;
		bool operator==(const TGridCell&) const = default;
	};

	inline TGridTracks DefaultGridTracks()
	{
		return TGridTracks(std::array{ TGridTrack{}, TGridTrack{} });
	}

	inline void ValidateGridTracks(const TGridTracks& Tracks)
	{
		if (!Tracks.GetCount() || Tracks.GetCount() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
			throw std::invalid_argument("A grid axis requires a representable, nonempty track collection.");
		for (const auto& Track : Tracks.GetValues())
		{
			if (static_cast<unsigned>(Track.SizeStyle) > 2 || !std::isfinite(Track.Value) || Track.Value < 0 ||
				Track.Value > std::numeric_limits<int>::max())
				throw std::invalid_argument("Invalid grid track size.");
		}
	}

	inline std::string GridTrackText(double Value)
	{
		std::array<char, 40> Text;
		const auto Result = std::to_chars(Text.data(), Text.data() + Text.size(), Value);
		if (Result.ec != std::errc{})
			throw std::invalid_argument("Unrepresentable grid track value.");
		return { Text.data(), Result.ptr };
	}

	inline double ParseGridTrackValue(std::string_view Text)
	{
		double Value;
		const auto Result = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
		if (Result.ec != std::errc{} || Result.ptr != Text.data() + Text.size() || !std::isfinite(Value) || Value < 0)
			throw std::invalid_argument("A nonnegative grid track size is required.");
		return Value;
	}
} // namespace Dcl
