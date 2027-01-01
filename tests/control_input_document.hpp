#pragma once
#include <dcl/forms.hpp>
#include <dcl/windows_input.hpp>

namespace DclInputTests
{
	inline constexpr char RootId[] = "00000000000000000000000000000001";
	inline constexpr char PanelId[] = "00000000000000000000000000000002";

	inline Dcl::TFormDocument Document()
	{
		using namespace Dcl;
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = RootId;
		TFormNode Root;
		Root.Id = RootId;
		Root.Class = "TForm";
		Root.Name = "ControlInput";
		Root.HasParent = true;
		Root.Properties.emplace_back("KeyPreview", true);
		Root.Events = { { "OnKeyDown", "KeyDown" }, { "OnKeyUp", "KeyUp" }, { "OnKeyPress", "KeyPress" } };
		Root.Components = { PanelId };
		Data.Nodes.push_back(Root);
		TFormNode Panel;
		Panel.Id = PanelId;
		Panel.Class = "TPanel";
		Panel.Name = "Panel";
		Panel.HasParent = true;
		Panel.Parent = TDocumentReference(RootId);
		Panel.Events = { { "OnClick", "Click" }, { "OnDblClick", "Double" }, { "OnMouseDown", "MouseDown" }, { "OnMouseUp", "MouseUp" },
			{ "OnMouseMove", "MouseMove" }, { "OnMouseEnter", "Enter" }, { "OnMouseLeave", "Leave" }, { "OnEnter", "FocusEnter" },
			{ "OnExit", "FocusExit" } };
		Data.Nodes.push_back(Panel);
		Data.ZOrder.emplace_back(RootId);
		Data.ZOrder.back().Children = { PanelId };
		const auto AddPopup = [&](const char* Id, const char* Class, const char* Name)
		{
			TFormNode Field;
			Field.Id = Id;
			Field.Class = Class;
			Field.Name = Name;
			Field.HasParent = true;
			Field.Parent = TDocumentReference(RootId);
			Field.Events = Panel.Events;
			Field.Events.insert(Field.Events.end(), Root.Events.begin(), Root.Events.end());
			Data.Nodes.front().Components.push_back(Field.Id);
			Data.ZOrder.front().Children.push_back(Field.Id);
			Data.Nodes.push_back(std::move(Field));
		};
		AddPopup("00000000000000000000000000000003", "TCheckComboBox", "Topics");
		AddPopup("00000000000000000000000000000004", "TLookupComboBox", "Lookup");
		AddPopup("00000000000000000000000000000005", "TPopupMemoEdit", "Memo");
		Data.Nodes.front().Properties.emplace_back("ActiveControl", TDocumentReference(Data.Nodes.back().Id));
		Data.ZOrder.emplace_back(PanelId);
		return NormalizeForm(D, GetBuiltinFormComponents()->GetCatalog());
	}
}
