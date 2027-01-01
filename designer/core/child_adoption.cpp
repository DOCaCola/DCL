#include "child_adoption.hpp"
#include <dcl/windows_band_controls.hpp>
#include "editing_eligibility.hpp"
#include "../../src/core/child_adoption.hpp"
#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace Dcl::Detail
{
	namespace
	{
		const TFormNode& FindNode(const TFormDocument& Document, std::string_view Id)
		{
			const auto& Nodes = Document.GetData().Nodes;
			const auto At = std::find_if(Nodes.begin(), Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == Id;
				});
			if (At == Nodes.end())
				throw std::invalid_argument("Unknown component ID.");
			return *At;
		}

		TDocumentReference AdoptionValue(const TFormNode& Node, const TPropertyDescriptor& Property)
		{
			const auto At = std::find_if(Node.Properties.begin(), Node.Properties.end(),
				[&](const auto& P)
				{
					return P.Name == Property.GetName();
				});
			return At == Node.Properties.end() ? TDocumentReference{} : std::get<TDocumentReference>(At->Value);
		}

		void SetAdoption(TDocumentEdit& Edit, std::string_view Id, const TPropertyDescriptor& Property, const TDocumentReference& Value)
		{
			Edit.SetProperties(Id, std::array{ TFormProperty(Property.GetName(), Value) });
		}
	}

	void AdoptChildren(TDocumentEdit& Edit, const TFormClassCatalog& Catalog, std::span<const std::string> Arrived)
	{
		std::vector<std::pair<std::string, const TPropertyDescriptor*>> Released(0);
		for (const auto& Node : Edit.GetDocument().GetData().Nodes)
		{
			if (Node.Opaque)
				continue;
			if (Node.Class == "TCoolBar")
			{
				for (const auto& Id : Node.Components)
				{
					const auto& Band = FindNode(Edit.GetDocument(), Id);
					if (Band.Opaque || !RequireEditingClass(Catalog, Band, "adopt child").IsA(TCoolBand::StaticIdentity()))
						continue;
					const auto* Control = TCoolBand::StaticClass().FindProperty("Control");
					const auto Value = AdoptionValue(Band, *Control);
					if (Value.Id && FindNode(Edit.GetDocument(), *Value.Id).Parent.Id != Node.Id)
						Released.emplace_back(Id, Control);
				}
			}
			for (const auto* Property : RequireEditingClass(Catalog, Node, "adopt child").GetEffectiveProperties())
			{
				if (!IsChildAdoption(*Property))
					continue;
				const auto Value = AdoptionValue(Node, *Property);
				if (!Value.Id)
					continue;
				const auto& Target = FindNode(Edit.GetDocument(), *Value.Id);
				if (!Target.Parent.Id || *Target.Parent.Id != Node.Id)
					Released.emplace_back(Node.Id, Property);
			}
		}
		for (const auto& [Id, Property] : Released)
			SetAdoption(Edit, Id, *Property, {});
		for (const auto& Id : Arrived)
		{
			const auto& Child = FindNode(Edit.GetDocument(), Id);
			if (Child.Opaque || !Child.Parent.Id)
				continue;
			const auto& Parent = FindNode(Edit.GetDocument(), *Child.Parent.Id);
			if (Parent.Opaque)
				continue;
			const auto& ChildType = RequireEditingClass(Catalog, Child, "adopt child");
			if (Parent.Class == "TStatusBar")
			{
				if (!ChildType.IsA(TWinControl::StaticIdentity()))
					throw std::invalid_argument("A status panel hosts a windowed control.");
				auto Field = std::ranges::find(Parent.Properties, "Panels", &TFormProperty::Name);
				const auto Stored =
					Field == Parent.Properties.end() ? TFormStatusBarPanelCollection{} : std::get<TFormStatusBarPanelCollection>(Field->Value);
				const auto Rows = Stored.GetValues();
				if (std::ranges::find(Rows, Id, &TFormStatusBarPanel::Control) != Rows.end())
					continue;
				std::vector<TFormStatusBarPanel> Panels(Rows.begin(), Rows.end());
				const auto Free = std::ranges::find(Panels, std::optional<std::string>{}, &TFormStatusBarPanel::Control);
				if (Free != Panels.end())
					Free->Control = Id;
				else
				{
					if (Panels.back().Width == -1)
						Panels.back().Width = 100;
					Panels.emplace_back().Control = Id;
				}
				Edit.SetProperties(Parent.Id, std::array{ TFormProperty("Panels", TFormStatusBarPanelCollection(Panels)) });
				continue;
			}
			if (Parent.Class == "TCoolBar")
			{
				if (!ChildType.IsA(TWinControl::StaticIdentity()))
					throw std::invalid_argument("A cool band requires a windowed control.");
				const auto* Control = TCoolBand::StaticClass().FindProperty("Control");
				std::string Free;
				bool Attached = false;
				for (const auto& BandId : Parent.Components)
				{
					const auto& Band = FindNode(Edit.GetDocument(), BandId);
					if (Band.Opaque || !RequireEditingClass(Catalog, Band, "adopt child").IsA(TCoolBand::StaticIdentity()))
						continue;
					const auto Ref = AdoptionValue(Band, *Control);
					if (!Ref.Id && Free.empty())
						Free = BandId;
					if (Ref.Id == Id)
						Attached = true;
				}
				if (!Attached)
				{
					const auto ParentId = Parent.Id;
					if (Free.empty())
						Free = Edit.Insert("TCoolBand", ParentId, {}, "Band");
					SetAdoption(Edit, Free, *Control, TDocumentReference(Id));
				}
				continue;
			}
			for (const auto* Property : RequireEditingClass(Catalog, Parent, "adopt child").GetEffectiveProperties())
			{
				if (!IsChildAdoption(*Property) || AdoptionValue(Parent, *Property).Id || !ChildType.IsA(*Property->GetReferenceType()))
					continue;
				auto Candidate = Edit.Fork();
				SetAdoption(Candidate, Parent.Id, *Property, TDocumentReference(Id));
				try
				{
					(void)Candidate.Validate();
				}
				catch (const TFormError&)
				{
					continue;
				}
				Edit = std::move(Candidate);
				break;
			}
		}
	}
}
