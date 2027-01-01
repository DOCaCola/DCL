#pragma once
#include "toolbar_document.hpp"

namespace PopupFixture
{
	inline constexpr char Menu[] = "00000000000000000000000000000040", Local[] = "00000000000000000000000000000041",
						  Submenu[] = "00000000000000000000000000000042", Bound[] = "00000000000000000000000000000043",
						  Separator[] = "00000000000000000000000000000044", Other[] = "00000000000000000000000000000045",
						  OtherItem[] = "00000000000000000000000000000046";

	inline Dcl::TFormClassCatalog Catalog()
	{
		return ToolbarFixture::Catalog();
	}

	inline Dcl::TFormDocument Document(bool Events = false)
	{
		auto D = ToolbarFixture::Document(Events);
		auto& N = D.GetData().Nodes;
		N.front().Components.insert(N.front().Components.end(), { Menu, Other });
		for (auto& X : N)
			if (X.Id == ToolbarFixture::Button || X.Id == D.GetData().Root)
				X.Properties.emplace_back("ContextMenu", Dcl::TDocumentReference(Menu));
			else if (X.Id == ToolbarFixture::Local)
			{
				X.Properties.emplace_back("Style", std::int64_t{ 4 });
				X.Properties.emplace_back("DropDownMenu", Dcl::TDocumentReference(Menu));
			}
		Dcl::TFormNode P;
		P.Id = Menu;
		P.Class = "TContextMenu";
		P.Name = "SharedPopup";
		P.Components = { Local, Separator, Submenu };
		if (Events)
			P.Events = { { "OnOpening", "PopupOpening" } };
		N.push_back(P);
		P = {};
		P.Id = Local;
		P.Class = "TMenuItem";
		P.Name = "PopupLocal";
		P.Properties = { { "Caption", std::string("Local popup") }, { "Enabled", false }, { "Checked", true } };
		if (Events)
			P.Events = { { "OnClick", "PopupClick" } };
		N.push_back(P);
		P = {};
		P.Id = Submenu;
		P.Class = "TMenuItem";
		P.Name = "PopupSubmenu";
		P.Components = { Bound };
		P.Properties = { { "Kind", std::int64_t{ 2 } }, { "Caption", std::string("Nested") } };
		N.push_back(P);
		P = {};
		P.Id = Bound;
		P.Class = "TMenuItem";
		P.Name = "PopupBound";
		P.Properties = { { "Caption", std::string("Dormant popup") }, { "Action", Dcl::TDocumentReference(ActionFixture::First) } };
		if (Events)
			P.Events = { { "OnClick", "PopupDormant" } };
		N.push_back(P);
		P = {};
		P.Id = Separator;
		P.Class = "TMenuItem";
		P.Name = "PopupSeparator";
		P.Properties = { { "Kind", std::int64_t{ 1 } } };
		N.push_back(P);
		P = {};
		P.Id = Other;
		P.Class = "TContextMenu";
		P.Name = "OtherPopup";
		P.Components = { OtherItem };
		N.push_back(P);
		P = {};
		P.Id = OtherItem;
		P.Class = "TMenuItem";
		P.Name = "OtherItem";
		N.push_back(P);
		return D;
	}
}
