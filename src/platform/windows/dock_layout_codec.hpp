#pragma once
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TDockLayoutItem
	{
		std::string Client, Site, Beside;
		TAlign Side = TAlign::Client;
		TAlign AutoHide = TAlign::None;
		std::optional<TFormGeometry> Floating;
		std::optional<TLogicalPoint> BandPosition;
		// The docked client's LRDockWidth and TBDockHeight.
		std::optional<TLogicalSize> DockSize;
		bool Visible = true;
		bool Selected = false;
		bool Active = false;
	};

	std::string EncodeDockLayout(std::span<const TDockLayoutItem>);
	std::vector<TDockLayoutItem> DecodeDockLayout(std::string_view);
} // namespace Dcl::Detail
