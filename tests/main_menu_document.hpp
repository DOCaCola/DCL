#pragma once
#include <dcl/windows_menus.hpp>
#include <array>
#include "action_list_document.hpp"

namespace MenuFixture
{
	inline constexpr char Menu[] = "00000000000000000000000000000005";
	inline constexpr char Submenu[] = "00000000000000000000000000000006";
	inline constexpr char Item[] = "00000000000000000000000000000007";
	inline constexpr char Separator[] = "00000000000000000000000000000008";
	inline constexpr char Empty[] = "00000000000000000000000000000009";

	inline Dcl::TFormClassCatalog Catalog()
	{
		const std::array Types{ &Dcl::TComponent::StaticClass(), &Dcl::TForm::StaticClass(), &Dcl::TActionList::StaticClass(),
			&Dcl::TAction::StaticClass(), &Dcl::TMainMenu::StaticClass(), &Dcl::TMenuItem::StaticClass() };
		return Dcl::TFormClassCatalog(Types);
	}

	inline Dcl::TFormDocument Document(bool Events = false)
	{
		auto D = ActionFixture::Document();
		auto Actions = std::move(D.GetData().Nodes);
		auto& Nodes = D.GetData().Nodes;
		Nodes.push_back(std::move(Actions[0]));
		Nodes[0].Components = { Menu, ActionFixture::List };
		Nodes[0].Properties.emplace_back("MainMenu", Dcl::TDocumentReference(Menu));
		Nodes[0].Properties.emplace_back("Visible", false);
		auto& M = Nodes.emplace_back();
		M.Id = Menu;
		M.Class = "TMainMenu";
		M.Name = "MainMenu";
		M.Components = { Submenu, Empty };
		if (Events)
			M.Events = { { "OnOpening", "Opening" } };
		auto& S = Nodes.emplace_back();
		S.Id = Submenu;
		S.Class = "TMenuItem";
		S.Name = "File";
		S.Components = { Item, Separator };
		S.Properties = { { "Kind", std::int64_t{ 2 } }, { "Caption", std::string("&File") } };
		auto& I = Nodes.emplace_back();
		I.Id = Item;
		I.Class = "TMenuItem";
		I.Name = "RunItem";
		I.Properties = { { "Caption", std::string("Local run") }, { "Enabled", false }, { "Checked", true },
			{ "Action", Dcl::TDocumentReference(ActionFixture::First) } };
		if (Events)
			I.Events = { { "OnClick", "Click" } };
		auto& Sep = Nodes.emplace_back();
		Sep.Id = Separator;
		Sep.Class = "TMenuItem";
		Sep.Name = "Separator";
		Sep.Properties = { { "Kind", std::int64_t{ 1 } } };
		auto& E = Nodes.emplace_back();
		E.Id = Empty;
		E.Class = "TMenuItem";
		E.Name = "Empty";
		E.Properties = { { "Kind", std::int64_t{ 2 } } };
		for (std::size_t Index = 1; Index < Actions.size(); ++Index)
			Nodes.push_back(std::move(Actions[Index]));
		return D;
	}
}
