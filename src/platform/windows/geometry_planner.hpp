#pragma once
#include <dcl/geometry.hpp>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>

namespace Dcl::Detail
{
	enum class TNativeGeometrySource
	{
		Entry,
		DefaultProcessing
	};

	struct TNativeGeometryIdentity
	{
		std::uintptr_t Window;
		std::uint64_t Generation, Request, GeometryRevision;
		TDpi Dpi;
		bool operator==(const TNativeGeometryIdentity&) const = default;
	};

	struct TNativeGeometryReceipt
	{
		TNativeGeometryIdentity Identity;
		TPixelSize Requested, Accepted;
		TNativeGeometrySource Source;
	};

	inline bool FormClientAxisMatches(int DesiredClient, int ActualClient, int RequestedOuter, int ActualOuter,
		const std::optional<TNativeGeometryReceipt>& Receipt, const TNativeGeometryIdentity& Identity, bool Horizontal)
	{
		if (ActualClient == DesiredClient)
			return true;
		if (!Receipt || Receipt->Identity != Identity)
			return false;
		const auto Requested = Horizontal ? Receipt->Requested.Width : Receipt->Requested.Height;
		const auto Accepted = Horizontal ? Receipt->Accepted.Width : Receipt->Accepted.Height;
		return Requested == RequestedOuter && Accepted != Requested && ActualOuter == Accepted;
	}

	inline bool FormClientSizeMatches(TPixelSize DesiredClient, TPixelSize ActualClient, TPixelSize RequestedOuter, TPixelSize ActualOuter,
		const std::optional<TNativeGeometryReceipt>& Receipt, const TNativeGeometryIdentity& Identity)
	{
		return FormClientAxisMatches(DesiredClient.Width, ActualClient.Width, RequestedOuter.Width, ActualOuter.Width, Receipt, Identity, true) &&
			FormClientAxisMatches(DesiredClient.Height, ActualClient.Height, RequestedOuter.Height, ActualOuter.Height, Receipt, Identity, false);
	}

	inline int PixelEdge(int Origin, int Extent)
	{
		const auto Edge = static_cast<std::int64_t>(Origin) + Extent;
		if (Extent < 0 || Edge < std::numeric_limits<int>::min() || Edge > std::numeric_limits<int>::max())
			throw std::out_of_range("Desktop rectangle exceeds the integer coordinate range.");
		return static_cast<int>(Edge);
	}

	inline TPixelBounds PlaceInitialPixelBounds(TPixelBounds Authored, std::span<const TPixelBounds> WorkAreas, TPixelBounds NearestWorkArea)
	{
		const auto Right = PixelEdge(Authored.Left, Authored.Width), Bottom = PixelEdge(Authored.Top, Authored.Height);
		bool Intersects = false;
		for (const auto& Area : WorkAreas)
		{
			const auto AreaRight = PixelEdge(Area.Left, Area.Width), AreaBottom = PixelEdge(Area.Top, Area.Height);
			Intersects |= Authored.Width > 0 && Authored.Height > 0 && Authored.Left < AreaRight && Right > Area.Left && Authored.Top < AreaBottom &&
				Bottom > Area.Top;
		}
		if (Intersects)
			return Authored;
		const auto AreaRight = PixelEdge(NearestWorkArea.Left, NearestWorkArea.Width);
		const auto AreaBottom = PixelEdge(NearestWorkArea.Top, NearestWorkArea.Height);
		if (NearestWorkArea.Width == 0 || NearestWorkArea.Height == 0)
			throw std::invalid_argument("Initial placement requires a nonempty nearest work area.");
		auto Placed = Authored;
		Placed.Left = Authored.Width >= NearestWorkArea.Width ? NearestWorkArea.Left
															  : std::clamp(Authored.Left, NearestWorkArea.Left, AreaRight - Authored.Width);
		Placed.Top = Authored.Height >= NearestWorkArea.Height ? NearestWorkArea.Top
															   : std::clamp(Authored.Top, NearestWorkArea.Top, AreaBottom - Authored.Height);
		PixelEdge(Placed.Left, Placed.Width);
		PixelEdge(Placed.Top, Placed.Height);
		return Placed;
	}
} // namespace Dcl::Detail
