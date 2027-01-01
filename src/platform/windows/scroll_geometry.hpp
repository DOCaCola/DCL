#pragma once
#include "layout_measure.hpp"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <stdexcept>

namespace Dcl::Detail
{
	inline constexpr int ScrollLine = 8;

	struct TScrollWheelAccumulation
	{
		int Notches, Residual;
	};

	inline TScrollWheelAccumulation AccumulateScrollWheel(int Delta, int Residual)
	{
		const int Sum = Delta + Residual;
		return { Sum / 120, Sum % 120 };
	}

	inline std::int64_t ScrollWheelDistance(unsigned Setting, int Page, int Line)
	{
		return Setting == UINT_MAX ? std::max(1, Page) : static_cast<std::int64_t>(Setting) * Line;
	}

	struct TScrollAxes
	{
		bool Horizontal = false, Vertical = false;
		bool operator==(const TScrollAxes&) const = default;
	};

	struct TScrollBarMetrics
	{
		int VerticalWidth, HorizontalHeight;
	};

	struct TScrollAxisGeometry
	{
		int Extent = 0, Page = 0, Last = 0;
		bool Visible = false;
		bool operator==(const TScrollAxisGeometry&) const = default;
	};

	struct TScrollGeometry
	{
		TPixelSize ViewportPixels;
		TScrollAxisGeometry Horizontal, Vertical;
		bool operator==(const TScrollGeometry&) const = default;
	};

	inline int CheckedScrollCoordinate(std::int64_t Value)
	{
		if (Value < 0 || Value > INT_MAX)
			throw std::overflow_error("The scroll range cannot be represented.");
		return static_cast<int>(Value);
	}

	inline int ScrollExtent(int Pixels, TDpi Dpi)
	{
		return MinimumExtent(Pixels, Dpi);
	}

	inline int ScrollPage(int Pixels, TDpi Dpi)
	{
		return CheckedScrollCoordinate(static_cast<std::int64_t>(Pixels) * 96 / Dpi.Value);
	}

	inline TScrollGeometry SolveScrollGeometry(TPixelSize UnbarredClient, TPixelSize Content, TScrollBarMetrics Bars, TDpi Dpi)
	{
		if (UnbarredClient.Width < 0 || UnbarredClient.Height < 0 || Content.Width < 0 || Content.Height < 0 || Bars.VerticalWidth < 0 ||
			Bars.HorizontalHeight < 0)
			throw std::invalid_argument("Scroll geometry requires nonnegative sizes.");
		TScrollGeometry Result{};
		if (!UnbarredClient.Width || !UnbarredClient.Height)
			return Result;
		bool Horizontal = false, Vertical = false;
		for (unsigned Pass = 0; Pass < 3; ++Pass)
		{
			const int Width = std::max(0, UnbarredClient.Width - (Vertical ? Bars.VerticalWidth : 0));
			const int Height = std::max(0, UnbarredClient.Height - (Horizontal ? Bars.HorizontalHeight : 0));
			const bool NextHorizontal = Content.Width > Width, NextVertical = Content.Height > Height;
			if (NextHorizontal == Horizontal && NextVertical == Vertical)
				break;
			Horizontal = NextHorizontal;
			Vertical = NextVertical;
		}
		Result.ViewportPixels = { std::max(0, UnbarredClient.Width - (Vertical ? Bars.VerticalWidth : 0)),
			std::max(0, UnbarredClient.Height - (Horizontal ? Bars.HorizontalHeight : 0)) };
		const auto Axis = [&](int Extent, int Page, bool Visible)
		{
			TScrollAxisGeometry A;
			A.Visible = Visible;
			A.Page = ScrollPage(Page, Dpi);
			A.Extent = ScrollExtent(std::max(Extent, Page), Dpi);
			A.Last = Visible ? std::max(0, A.Extent - std::max(1, A.Page)) : 0;
			return A;
		};
		Result.Horizontal = Axis(Content.Width, Result.ViewportPixels.Width, Horizontal);
		Result.Vertical = Axis(Content.Height, Result.ViewportPixels.Height, Vertical);
		return Result;
	}

	inline int RevealScrollAxis(int Current, const TScrollAxisGeometry& Axis, std::int64_t Leading, std::int64_t Trailing)
	{
		if (Trailing < Leading)
			throw std::invalid_argument("Scroll reveal requires ordered bounds.");
		if (!Axis.Visible || !Axis.Page)
			return 0;
		std::int64_t Next = Current;
		if (Leading < Current)
			Next = Leading;
		else if (Trailing > static_cast<std::int64_t>(Current) + Axis.Page)
			Next = Trailing - Leading > Axis.Page ? Leading : Trailing - Axis.Page;
		return static_cast<int>(std::clamp<std::int64_t>(Next, 0, Axis.Last));
	}
}
