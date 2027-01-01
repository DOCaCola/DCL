#pragma once
#include "../../src/core/grid_cells.hpp"
#include <dcl/persistence.hpp>
#include <dcl/windows_layout_panels.hpp>

namespace Dcl::Detail
{
	inline bool IsGridParent(const TFormClassCatalog& Catalog, const TFormNode& Node)
	{
		const auto* Type = Catalog.Find(Node.Class);
		return Type && Type->IsA(TGridPanel::StaticIdentity());
	}

	inline const TFormProperty* GridProperty(const TFormNode& Node, std::string_view Name)
	{
		const auto At = std::ranges::find(Node.Properties, Name, &TFormProperty::Name);
		return At == Node.Properties.end() ? nullptr : &*At;
	}

	inline TGridCell DocumentCell(const TFormNode& Node)
	{
		const auto Read = [&](std::string_view Key, int Default)
		{
			const auto* Value = GridProperty(Node, Key);
			return Value ? static_cast<int>(std::get<std::int64_t>(Value->Value)) : Default;
		};
		return { Read("Column", -1), Read("Row", -1), Read("ColumnSpan", 1), Read("RowSpan", 1) };
	}

	inline void SetPlacementValue(TFormNode& Node, std::string_view Name, TFormValue Value)
	{
		auto At = std::ranges::find(Node.Properties, Name, &TFormProperty::Name);
		if (At == Node.Properties.end())
			Node.Properties.emplace_back(Name, Value);
		else
			At->Value = std::move(Value);
	}

	inline void PlaceDocumentChild(TFormDocumentData& Data, TFormNode& Parent, TFormNode& Child, TGridCell Preferred)
	{
		const auto* Columns = GridProperty(Parent, "ColumnCollection");
		const auto& ColumnTracks = std::get<TGridTracks>(Columns->Value);
		const auto& RowTracks = std::get<TGridTracks>(GridProperty(Parent, "RowCollection")->Value);
		TGridDimensions Size{ static_cast<int>(ColumnTracks.GetCount()), static_cast<int>(RowTracks.GetCount()) };
		std::vector<TGridCell> Used;
		for (const auto& Other : Data.Nodes)
		{
			if (&Other != &Child && !Other.Opaque && Other.Parent.Id == Parent.Id)
				Used.push_back(DocumentCell(Other));
		}
		const auto Expand = static_cast<TGridExpandStyle>(std::get<std::int64_t>(GridProperty(Parent, "ExpandStyle")->Value));
		const auto Cell = PlaceGridCell(Size, Expand, Preferred, Used);
		const auto NewColumns = ExtendGridTracks(ColumnTracks, Size.Columns);
		const auto NewRows = ExtendGridTracks(RowTracks, Size.Rows);
		SetPlacementValue(Parent, "ColumnCollection", NewColumns);
		SetPlacementValue(Parent, "RowCollection", NewRows);
		SetPlacementValue(Child, "Column", std::int64_t{ Cell.Column });
		SetPlacementValue(Child, "Row", std::int64_t{ Cell.Row });
		SetPlacementValue(Child, "ColumnSpan", std::int64_t{ Cell.ColumnSpan });
		SetPlacementValue(Child, "RowSpan", std::int64_t{ Cell.RowSpan });
	}

	inline void RemoveContributions(TFormNode& Child, const TClassDescriptor* Previous, const TClassDescriptor* Next)
	{
		const auto* Before = Previous ? Previous->GetChildProperties() : nullptr;
		const auto* After = Next ? Next->GetChildProperties() : nullptr;
		if (Before && Before != After)
		{
			std::erase_if(Child.Properties,
				[&](const auto& P)
				{
					return Before->FindProperty(P.Name) && !(After && After->FindProperty(P.Name));
				});
		}
	}
} // namespace Dcl::Detail
