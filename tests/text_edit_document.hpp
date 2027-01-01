#pragma once
#include <dcl/persistence.hpp>

namespace TextEditFixture
{
	inline constexpr char Root[] = "00000000000000000000000000000001";
	inline constexpr char Edit[] = "00000000000000000000000000000002";

	inline Dcl::TFormDocument Document(std::initializer_list<Dcl::TFormProperty> Properties = {}, std::initializer_list<Dcl::TFormEvent> Events = {})
	{
		Dcl::TFormDocument Result;
		auto& Data = Result.GetData();
		Data.Root = Root;
		auto& Form = Data.Nodes.emplace_back();
		Form.Id = Root;
		Form.Class = "TForm";
		Form.Name = "TextForm";
		Form.HasParent = true;
		Form.Components.emplace_back(Edit);
		auto& Text = Data.Nodes.emplace_back();
		Text.Id = Edit;
		Text.Class = "TTextEdit";
		Text.Name = "TextEdit1";
		Text.HasParent = true;
		Text.Parent = Dcl::TDocumentReference(Root);
		Text.Properties.assign(Properties);
		Text.Events.assign(Events);
		Data.ZOrder.emplace_back(Root).Children.emplace_back(Edit);
		return Result;
	}
}
