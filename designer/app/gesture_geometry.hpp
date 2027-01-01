#pragma once
// Authored geometry and adornment offsets use logical units; view anchors are measured pixels.
#include <dcl/windows_design.hpp>
#include "../../src/platform/windows/design_geometry.hpp"
#include "../../src/platform/windows/layout_access.hpp"
#include "../../src/core/geometry_grid.hpp"
#include <algorithm>
#include <array>
#include <climits>

namespace DclDesigner
{
	using Dcl::Detail::TGeometryGrid;
	using Dcl::Detail::GeometryShift;
	using Dcl::Detail::SnapCoordinate;
	using Dcl::Detail::NextGridCoordinate;
	enum class TGrip
	{
		None,
		Move,
		NW,
		N,
		NE,
		E,
		SE,
		S,
		SW,
		W
	};

	struct TGestureBounds
	{
		std::int64_t Left = 0, Top = 0, Width = 0, Height = 0;
		bool operator==(const TGestureBounds&) const = default;
	};

	inline TGestureBounds AuthoredGestureBounds(const Dcl::TControlGeometry& Geometry)
	{
		if (const auto* Child = std::get_if<Dcl::TChildGeometry>(&Geometry))
			return { Child->Position.X, Child->Position.Y, Child->Width.value_or(0), Child->Height.value_or(0) };
		if (const auto* Form = std::get_if<Dcl::TFormGeometry>(&Geometry))
			return { 0, 0, Form->ClientSize.Width, Form->ClientSize.Height };
		throw std::invalid_argument("Managed geometry cannot be edited by a canvas gesture.");
	}

	inline Dcl::TControlGeometry WithGestureBounds(Dcl::TControlGeometry Geometry, TGestureBounds Bounds)
	{
		const auto Integer = [](std::int64_t Value)
		{
			if (Value < INT_MIN || Value > INT_MAX)
				throw std::out_of_range("Geometry exceeds the authored integer range.");
			return static_cast<int>(Value);
		};
		if (auto* Child = std::get_if<Dcl::TChildGeometry>(&Geometry))
		{
			Child->Position = { Integer(Bounds.Left), Integer(Bounds.Top) };
			if (Child->Width)
				Child->Width = Integer(Bounds.Width);
			if (Child->Height)
				Child->Height = Integer(Bounds.Height);
		}
		else if (auto* Form = std::get_if<Dcl::TFormGeometry>(&Geometry))
			Form->ClientSize = { Integer(Bounds.Width), Integer(Bounds.Height) };
		else
			throw std::invalid_argument("Managed geometry cannot be edited by a canvas gesture.");
		Dcl::TControl::ValidateGeometry(Geometry);
		return Geometry;
	}

	struct TPixelRect
	{
		std::int64_t Left = 0, Top = 0, Right = 0, Bottom = 0;

		bool Contains(POINT P) const
		{
			return P.x >= Left && P.x < Right && P.y >= Top && P.y < Bottom;
		}
	};

	inline TPixelRect Intersect(TPixelRect A, TPixelRect B)
	{
		return { std::max(A.Left, B.Left), std::max(A.Top, B.Top), std::min(A.Right, B.Right), std::min(A.Bottom, B.Bottom) };
	}

	inline TGestureBounds CalculateBounds(
		TGestureBounds B, TGrip Grip, std::int64_t DX, std::int64_t DY, bool Root, const TGeometryGrid& Grid = TGeometryGrid{})
	{
		const auto Coordinate = [](std::int64_t Value)
		{
			if (Value < INT_MIN || Value > INT_MAX)
				throw std::out_of_range("Geometry coordinate exceeds the native range.");
			return Value;
		};
		const auto Extent = [](std::int64_t Value)
		{
			if (Value < 0 || Value > INT_MAX)
				throw std::out_of_range("Geometry extent exceeds the native range.");
			return Value;
		};
		const auto Axis = [&](std::int64_t& L, std::int64_t& W, std::int64_t D, bool West, bool East)
		{
			const auto R = L + W;
			if (West)
			{
				L = Coordinate(SnapCoordinate(GeometryShift(L, D), Grid));
				W = Extent(R - L);
			}
			else if (East)
			{
				const auto Next = Coordinate(SnapCoordinate(GeometryShift(R, D), Grid));
				W = Extent(Next - L);
			}
		};
		if (Grip == TGrip::Move && !Root)
		{
			B.Left = Coordinate(SnapCoordinate(GeometryShift(B.Left, DX), Grid));
			B.Top = Coordinate(SnapCoordinate(GeometryShift(B.Top, DY), Grid));
		}
		else if (Root)
		{
			if (Grip == TGrip::E || Grip == TGrip::SE)
				B.Width = Extent(SnapCoordinate(GeometryShift(B.Width, DX), Grid));
			if (Grip == TGrip::S || Grip == TGrip::SE)
				B.Height = Extent(SnapCoordinate(GeometryShift(B.Height, DY), Grid));
		}
		else
		{
			Axis(B.Left, B.Width, DX, Grip == TGrip::W || Grip == TGrip::NW || Grip == TGrip::SW,
				Grip == TGrip::E || Grip == TGrip::NE || Grip == TGrip::SE);
			Axis(B.Top, B.Height, DY, Grip == TGrip::N || Grip == TGrip::NW || Grip == TGrip::NE,
				Grip == TGrip::S || Grip == TGrip::SW || Grip == TGrip::SE);
		}
		Dcl::TControl::ValidateGeometry(
			Dcl::TChildGeometry{ { static_cast<int>(B.Left), static_cast<int>(B.Top) }, static_cast<int>(B.Width), static_cast<int>(B.Height) });
		return B;
	}

	struct TAdornmentShape
	{
		std::array<Dcl::Detail::TDesignAdornmentCell, 32> Cells{};
		std::array<Dcl::Detail::TProjectedAdornmentCell, 32> Projected{};
		std::size_t Count = 0;
		std::array<std::pair<TPixelRect, TGrip>, 8> Grips{};
		std::size_t GripCount = 0;
		std::array<TPixelRect, 4> Outline{};
		bool Movable = false;

		TGrip Hit(POINT P) const
		{
			for (std::size_t I = 0; I < GripCount; ++I)
			{
				if (Grips[I].first.Contains(P))
				{
					return Grips[I].second;
				}
			}
			if (Movable)
				for (const auto& R : Outline)
				{
					if (R.Contains(P))
					{
						return TGrip::Move;
					}
				}
			return TGrip::None;
		}
	};

	inline bool GeometryLayoutReady(bool Root, Dcl::TAlign Align, Dcl::TLayoutStatus ParentStatus)
	{
		return Root || Align == Dcl::TAlign::None || ParentStatus == Dcl::TLayoutStatus::Ready;
	}

	struct TGeometryAxes
	{
		bool Move = true, Width = true, Height = true, Left = true, Top = true;
	};

	inline bool AllowsGrip(
		TGrip G, bool Root, Dcl::TAlign Align, Dcl::Detail::TMeasuredHeightKind Height, bool Interactive = true, TGeometryAxes Axes = {})
	{
		if (G == TGrip::None)
			return true;
		if (!Interactive)
			return false;
		if (G == TGrip::Move)
			return !Root && Align == Dcl::TAlign::None && Axes.Move;
		const bool Width = G == TGrip::E || G == TGrip::W || G == TGrip::NE || G == TGrip::NW || G == TGrip::SE || G == TGrip::SW;
		const bool Vertical = G == TGrip::N || G == TGrip::S || G == TGrip::NE || G == TGrip::NW || G == TGrip::SE || G == TGrip::SW;
		if ((Width && !Axes.Width) || (Vertical && (!Axes.Height || Height == Dcl::Detail::TMeasuredHeightKind::Exact)))
			return false;
		if (Root)
			return G == TGrip::E || G == TGrip::S || G == TGrip::SE;
		if (Align != Dcl::TAlign::None)
		{
			return (Align == Dcl::TAlign::Top && G == TGrip::S) || (Align == Dcl::TAlign::Bottom && G == TGrip::N) ||
				(Align == Dcl::TAlign::Left && G == TGrip::E) || (Align == Dcl::TAlign::Right && G == TGrip::W);
		}
		const bool West = G == TGrip::W || G == TGrip::NW || G == TGrip::SW;
		const bool North = G == TGrip::N || G == TGrip::NW || G == TGrip::NE;
		if ((West && !Axes.Left) || (North && !Axes.Top))
			return false;
		return true;
	}

	inline TAdornmentShape Adornment(TPixelRect R, const Dcl::Detail::TAdornmentView& View, bool Root, COLORREF Color, TGrip Active = TGrip::None,
		Dcl::TAlign Align = Dcl::TAlign::None, Dcl::Detail::TMeasuredHeightKind Height = Dcl::Detail::TMeasuredHeightKind::None,
		bool Interactive = true, TGeometryAxes Axes = {})
	{
		TAdornmentShape S;
		S.Movable = AllowsGrip(TGrip::Move, Root, Align, Height, Interactive, Axes);
		const auto Integer = [](std::int64_t Value)
		{
			if (Value < INT_MIN || Value > INT_MAX)
				throw std::out_of_range("Native adornment anchor exceeds the integer range.");
			return static_cast<int>(Value);
		};
		const auto Bounds = [&](TPixelRect Q)
		{
			return Dcl::TPixelBounds{ Integer(Q.Left), Integer(Q.Top), Integer(std::max<std::int64_t>(0, Q.Right - Q.Left)),
				Integer(std::max<std::int64_t>(0, Q.Bottom - Q.Top)) };
		};
		const auto Cell = [&](Dcl::TLogicalBounds Logical, Dcl::TPixelPoint Anchor, std::optional<Dcl::TPixelBounds> Clip)
		{
			const Dcl::Detail::TDesignAdornmentCell C{ Logical, Anchor, Color, Clip };
			const auto P = Dcl::Detail::ProjectAdornment(C, View, View.Generation);
			if (P)
			{
				S.Cells[S.Count] = C;
				S.Projected[S.Count++] = *P;
			}
			return P;
		};
		const auto Rect = [](Dcl::TPixelBounds Q)
		{
			return TPixelRect{ Q.Left, Q.Top, static_cast<std::int64_t>(Q.Left) + Q.Width, static_cast<std::int64_t>(Q.Top) + Q.Height };
		};
		if (R.Left < R.Right && R.Top < R.Bottom)
		{
			const auto Cover = [&](std::int64_t Extent)
			{
				return Integer((Extent * 96 + View.Dpi.Value - 1) / View.Dpi.Value);
			};
			const auto Width = Cover(R.Right - R.Left), OutlineHeight = Cover(R.Bottom - R.Top);
			const auto Clip = Bounds(R);
			const auto Stroke = Dcl::LogicalToPixels(Dcl::TLogicalSize{ 1, 1 }, View.Dpi);
			const auto InnerTop = std::min(R.Bottom, R.Top + Stroke.Height);
			const auto Inner = Bounds({ R.Left, InnerTop, R.Right, std::max(InnerTop, R.Bottom - Stroke.Height) });
			const std::array Edges{ Dcl::Detail::TDesignAdornmentCell{ { 0, 0, Width, 1 }, { Integer(R.Left), Integer(R.Top) }, Color, Clip },
				Dcl::Detail::TDesignAdornmentCell{ { 0, -1, Width, 1 }, { Integer(R.Left), Integer(R.Bottom) }, Color, Clip },
				Dcl::Detail::TDesignAdornmentCell{ { 0, 0, 1, OutlineHeight }, { Integer(R.Left), Integer(R.Top) }, Color, Inner },
				Dcl::Detail::TDesignAdornmentCell{ { -1, 0, 1, OutlineHeight }, { Integer(R.Right), Integer(R.Top) }, Color, Inner } };
			for (std::size_t I = 0; I < Edges.size(); ++I)
				if (const auto P = Cell(Edges[I].LogicalBounds, Edges[I].PixelAnchor, Edges[I].PixelClip))
					S.Outline[I] = Rect(P->Bounds);
		}
		const auto CompactSize = Dcl::LogicalToPixels(Dcl::TLogicalSize{ 21, 21 }, View.Dpi);
		const bool Compact = R.Right - R.Left < CompactSize.Width || R.Bottom - R.Top < CompactSize.Height;
		const auto Grip = [&](TGrip G, std::int64_t X, std::int64_t Y)
		{
			if (!AllowsGrip(G, Root, Align, Height, Interactive, Axes))
				return;
			Dcl::TLogicalBounds Logical{ -3, -3, 7, 7 };
			if (Compact && G == TGrip::Move)
				Logical = { -10, -10, 7, 7 };
			if (Compact && G == TGrip::SE)
				Logical = { 1, 1, 7, 7 };
			if (const auto P = Cell(Logical, { Integer(X), Integer(Y) }, {}))
				S.Grips[S.GripCount++] = { Rect(P->Bounds), G };
		};
		const auto MX = R.Left + (R.Right - R.Left) / 2, MY = R.Top + (R.Bottom - R.Top) / 2;
		if (Active != TGrip::None)
		{
			const auto X = Active == TGrip::Move || Active == TGrip::NW || Active == TGrip::W || Active == TGrip::SW ? R.Left
				: Active == TGrip::N || Active == TGrip::S                                                           ? MX
																													 : R.Right;
			const auto Y = Active == TGrip::Move || Active == TGrip::NW || Active == TGrip::N || Active == TGrip::NE ? R.Top
				: Active == TGrip::E || Active == TGrip::W                                                           ? MY
																													 : R.Bottom;
			Grip(Active, X, Y);
		}
		else if (Align != Dcl::TAlign::None)
		{
			Grip(TGrip::N, MX, R.Top);
			Grip(TGrip::S, MX, R.Bottom);
			Grip(TGrip::E, R.Right, MY);
			Grip(TGrip::W, R.Left, MY);
		}
		else if (Height == Dcl::Detail::TMeasuredHeightKind::Exact)
		{
			Grip(TGrip::W, R.Left, MY);
			Grip(TGrip::E, R.Right, MY);
		}
		else if (Compact)
		{
			if (!Root)
				Grip(TGrip::Move, R.Left, R.Top);
			if (Axes.Width && Axes.Height)
				Grip(TGrip::SE, R.Right, R.Bottom);
			else if (Axes.Width)
				Grip(TGrip::E, R.Right, MY);
			else if (Axes.Height)
				Grip(TGrip::S, MX, R.Bottom);
		}
		else
		{
			if (!Root)
			{
				Grip(TGrip::NW, R.Left, R.Top);
				Grip(TGrip::NE, R.Right, R.Top);
				Grip(TGrip::SW, R.Left, R.Bottom);
				Grip(TGrip::N, MX, R.Top);
				Grip(TGrip::W, R.Left, MY);
			}
			Grip(TGrip::SE, R.Right, R.Bottom);
			Grip(TGrip::E, R.Right, MY);
			Grip(TGrip::S, MX, R.Bottom);
		}
		return S;
	}

	inline TAdornmentShape OutlineAdornment(TPixelRect R, const Dcl::Detail::TAdornmentView& View, COLORREF Color)
	{
		auto Shape = Adornment(R, View, false, Color, TGrip::None, Dcl::TAlign::None, Dcl::Detail::TMeasuredHeightKind::None, false);
		return Shape;
	}

}
