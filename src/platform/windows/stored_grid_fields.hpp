#pragma once
#include <dcl/api.hpp>
#include <dcl/grid_collections.hpp>
#include <map>

namespace Dcl
{
	class TDataGridRows;
	class TDataGrid;
}

namespace Dcl::Detail
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	struct TStoredGridTestAccess
	{
		DCL_API static std::size_t RowStateEntries(const TDataGrid& Grid);
		DCL_API static std::size_t Capacity(const TDataGridRows& Rows);
	};
#endif

	struct TStoredGridField
	{
		int Column;
		TDataGridColumnKind Kind;
	};

	// A repeated field is one stored value, even when several columns display it.
	inline std::map<int, TStoredGridField> StoredGridFields(const TDataGridColumns& Columns)
	{
		std::map<int, TStoredGridField> Fields;
		for (int I = 0; I < static_cast<int>(Columns.GetCount()); ++I)
		{
			const auto& C = Columns.Get(I);
			auto [Entry, Added] = Fields.try_emplace(C.Field < 0 ? I : C.Field, TStoredGridField{ I, C.Kind });
			if (!Added && Entry->second.Kind != C.Kind)
				throw std::invalid_argument("Columns sharing a stored field must have the same kind.");
		}
		for (const auto& C : Columns.GetValues())
			if (C.ImageField >= 0)
			{
				const auto [Entry, Added] = Fields.try_emplace(C.ImageField, TStoredGridField{ -1, TDataGridColumnKind::Integer });
				if (!Added && Entry->second.Kind != TDataGridColumnKind::Integer)
					throw std::invalid_argument("An image field must contain integers.");
			}
		return Fields;
	}
}
