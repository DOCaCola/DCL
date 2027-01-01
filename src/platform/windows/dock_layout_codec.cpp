#include "dock_layout_codec.hpp"
#include <json.hpp>

namespace Dcl::Detail
{
	namespace
	{
		using TJson = nlohmann::ordered_json;
		constexpr std::array<std::string_view, 6> Sides{ "", "top", "bottom", "left", "right", "client" };

		int Coordinate(const TJson& V)
		{
			if (!V.is_number_integer())
				throw std::invalid_argument("Dock coordinates must be integers.");
			return V.is_number_unsigned() ? CheckedIntegerCast<int>(V.get<std::uint64_t>()) : CheckedIntegerCast<int>(V.get<std::int64_t>());
		}
	} // namespace

	std::string EncodeDockLayout(std::span<const TDockLayoutItem> Items)
	{
		auto Clients = TJson::array();
		for (const auto& I : Items)
		{
			TJson Value{ { "client", I.Client }, { "visible", I.Visible } };
			if (I.Floating)
			{
				const auto& G = *I.Floating;
				Value["floating"] = { G.DesktopPosition.X, G.DesktopPosition.Y, G.ClientSize.Width, G.ClientSize.Height };
			}
			else
			{
				Value["site"] = I.Site;
				Value["side"] = Sides.at(static_cast<std::size_t>(I.Side));
				if (!I.Beside.empty())
					Value["beside"] = I.Beside;
				Value["dockSize"] = { I.DockSize->Width, I.DockSize->Height };
				if (I.BandPosition)
					Value["bandPosition"] = { I.BandPosition->X, I.BandPosition->Y };
				if (I.Selected)
					Value["selected"] = true;
				if (I.Active)
					Value["active"] = true;
				if (I.AutoHide != TAlign::None)
					Value["autoHide"] = Sides.at(static_cast<std::size_t>(I.AutoHide));
			}
			Clients.push_back(std::move(Value));
		}
		return TJson{ { "format", "DCL.DockLayout" }, { "version", 4 }, { "clients", std::move(Clients) } }.dump(2);
	}

	std::vector<TDockLayoutItem> DecodeDockLayout(std::string_view Text)
	{
		const auto Doc = TJson::parse(Text.begin(), Text.end());
		if (Doc.at("format") != "DCL.DockLayout" || !Doc.at("clients").is_array())
			throw std::invalid_argument("Invalid dock layout document.");
		if (Doc.at("version") != 4)
			throw std::invalid_argument("Unsupported dock layout version (expected 4).");
		std::vector<TDockLayoutItem> Items;
		for (const auto& Value : Doc.at("clients"))
		{
			auto& I = Items.emplace_back();
			I.Client = Value.at("client").get<std::string>();
			I.Visible = Value.at("visible").get<bool>();
			if (Value.contains("floating"))
			{
				const auto& R = Value.at("floating");
				if (Value.contains("site") || !R.is_array() || R.size() != 4)
					throw std::invalid_argument("Invalid floating bounds.");
				I.Floating = TFormGeometry{ { Coordinate(R[0]), Coordinate(R[1]) }, { Coordinate(R[2]), Coordinate(R[3]) } };
				TControl::ValidateGeometry(*I.Floating);
			}
			else
			{
				I.Site = Value.at("site").get<std::string>();
				const auto Side = Value.at("side").get<std::string>();
				const auto At = std::ranges::find(Sides, Side);
				if (At == Sides.begin() || At == Sides.end())
					throw std::invalid_argument("Invalid dock side.");
				I.Side = static_cast<TAlign>(At - Sides.begin());
				I.Beside = Value.value("beside", std::string{});
				const auto& Size = Value.at("dockSize");
				if (!Size.is_array() || Size.size() != 2)
					throw std::invalid_argument("Invalid dock size.");
				I.DockSize = TLogicalSize{ Coordinate(Size[0]), Coordinate(Size[1]) };
				if (I.DockSize->Width < 0 || I.DockSize->Height < 0)
					throw std::invalid_argument("Invalid dock size.");
				if (Value.contains("bandPosition"))
				{
					const auto& Point = Value.at("bandPosition");
					if (!Point.is_array() || Point.size() != 2)
						throw std::invalid_argument("Invalid control bar position.");
					I.BandPosition = TLogicalPoint{ Coordinate(Point[0]), Coordinate(Point[1]) };
					if (I.BandPosition->X < -1 || I.BandPosition->Y < -1)
						throw std::invalid_argument("Invalid band coordinate.");
				}
				I.Selected = Value.value("selected", false);
				I.Active = Value.value("active", false);
				if (Value.contains("autoHide"))
				{
					const auto Edge = std::ranges::find(Sides, Value.at("autoHide").get<std::string>());
					if (Edge == Sides.begin() || Edge == Sides.end() || *Edge == "client")
						throw std::invalid_argument("Invalid auto-hide edge.");
					I.AutoHide = static_cast<TAlign>(Edge - Sides.begin());
				}
			}
		}
		return Items;
	}
} // namespace Dcl::Detail
