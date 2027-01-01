#pragma once
#include <dcl/persistence.hpp>

namespace ActionFixture
{
	inline constexpr char Root[] = "00000000000000000000000000000001";
	inline constexpr char List[] = "00000000000000000000000000000002";
	inline constexpr char First[] = "00000000000000000000000000000003";
	inline constexpr char Second[] = "00000000000000000000000000000004";

	inline Dcl::TFormDocument Document(bool Events = false)
	{
		Dcl::TFormDocument Result;
		auto& D = Result.GetData();
		D.Root = Root;
		auto& F = D.Nodes.emplace_back();
		F.Id = Root;
		F.Class = "TForm";
		F.Name = "ActionForm";
		F.HasParent = true;
		F.Components.emplace_back(List);
		F.Properties.emplace_back("ActionList", Dcl::TDocumentReference(List));
		auto& L = D.Nodes.emplace_back();
		L.Id = List;
		L.Class = "TActionList";
		L.Name = "Actions";
		L.Components = { First, Second };
		auto& A = D.Nodes.emplace_back();
		A.Id = First;
		A.Class = "TAction";
		A.Name = "FirstAction";
		A.Properties = { { "Caption", std::string("Run") }, { "Shortcut", std::string("Ctrl+Shift+S") } };
		if (Events)
			A.Events = { { "OnExecute", "Run" }, { "OnUpdate", "Update" } };
		auto& B = D.Nodes.emplace_back();
		B.Id = Second;
		B.Class = "TAction";
		B.Name = "SecondAction";
		B.Properties = { { "Caption", std::string("Run") }, { "Shortcut", std::string("Ctrl+Num +") } };
		D.ZOrder.emplace_back(Root);
		return Result;
	}
}
