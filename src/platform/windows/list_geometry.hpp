#pragma once
#include <dcl/list_view_data.hpp>
#include "layout_measure.hpp"

namespace Dcl::Detail
{
	inline TLayoutMeasure ListColumnMeasure(int Width, TDpi Dpi, int ExactPixels)
	{
		return ExactPixels >= 0 ? TLayoutMeasure::Pixels(ExactPixels) : TLayoutMeasure::Logical(Width, Dpi);
	}

	inline int ListFixedWidthPixels(const TListColumnCollection& Columns, TDpi Dpi, std::span<const int> Exact = {})
	{
		TLayoutMeasure Fixed;
		for (std::size_t I = 0; I < Columns.GetCount(); ++I)
		{
			const int Width = Columns.Get(I).Width;
			if (Width >= 0)
				Fixed += ListColumnMeasure(Width, Dpi, Exact.empty() ? -1 : Exact[I]);
		}
		return Fixed.Pixels();
	}

	class TListColumnWidthProjection
	{
	public:
		TListColumnWidthProjection(const TListColumnCollection& Columns, TDpi Dpi, int ClientWidthPixels, std::span<const int> Exact = {})
			: Dpi_(Dpi)
			, Automatic_(std::max(0, ClientWidthPixels - ListFixedWidthPixels(Columns, Dpi, Exact)))
		{
		}

		int Advance(int Width, int ExactPixels = -1)
		{
			return Edges_.Advance(Width == -1 ? TLayoutMeasure::Pixels(Automatic_) : ListColumnMeasure(Width, Dpi_, ExactPixels));
		}

	private:
		TDpi Dpi_;
		int Automatic_;
		TLayoutEdgeMeasure Edges_;
	};

	inline std::optional<TPixelSize> ProjectListIconSpacing(std::optional<TLogicalSize> Spacing, TDpi Dpi)
	{
		if (!Spacing)
			return {};
		const auto Pixels = LogicalToPixels(*Spacing, Dpi);
		if (Pixels.Width < 4 || Pixels.Height < 4 || Pixels.Width > 65535 || Pixels.Height > 65535)
			throw std::out_of_range("Projected icon spacing requires 4..65535 pixels.");
		// Both all-one words denote native automatic spacing, not an explicit size.
		if (Pixels.Width == 65535 && Pixels.Height == 65535)
			throw std::out_of_range("Explicit icon spacing collides with native automatic spacing.");
		return Pixels;
	}
}
