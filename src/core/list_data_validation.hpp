#pragma once
#include <dcl/list_view_data.hpp>
#include <climits>
#include <cstdint>
#include <unordered_map>

namespace Dcl::Detail
{
	struct TListKeyHash
	{
		using is_transparent = void;

		std::size_t operator()(std::string_view Value) const noexcept
		{
			return std::hash<std::string_view>{}(Value);
		}
	};

	struct TListDataIndex
	{
		std::unordered_map<std::string, std::size_t, TListKeyHash, std::equal_to<>> Items, Groups;
		std::vector<int> ItemGroups = std::vector<int>(0);
	};

	inline void ValidateListText(std::wstring_view Text, bool Document)
	{
		if (Text.size() > static_cast<std::size_t>(INT_MAX))
			throw std::out_of_range("List text exceeds its bound.");
		for (std::size_t I = 0; I < Text.size(); ++I)
		{
			const auto C = Text[I];
			if (!C || (Document && (C == L'\r' || C == L'\n')))
				throw std::invalid_argument("Invalid list text.");
			if (C >= 0xd800 && C <= 0xdbff)
			{
				if (++I == Text.size() || Text[I] < 0xdc00 || Text[I] > 0xdfff)
					throw std::invalid_argument("Invalid list Unicode.");
			}
			else if (C >= 0xdc00 && C <= 0xdfff)
				throw std::invalid_argument("Invalid list Unicode.");
		}
	}

	inline bool ValidListUtf8(std::string_view Text)
	{
		for (std::size_t I = 0; I < Text.size();)
		{
			const auto Lead = static_cast<unsigned char>(Text[I++]);
			if (Lead < 0x80)
				continue;
			unsigned Count = 0;
			std::uint32_t Code = 0, Minimum = 0;
			if (Lead >= 0xc2 && Lead <= 0xdf)
			{
				Count = 1;
				Code = Lead & 0x1f;
				Minimum = 0x80;
			}
			else if (Lead >= 0xe0 && Lead <= 0xef)
			{
				Count = 2;
				Code = Lead & 0x0f;
				Minimum = 0x800;
			}
			else if (Lead >= 0xf0 && Lead <= 0xf4)
			{
				Count = 3;
				Code = Lead & 7;
				Minimum = 0x10000;
			}
			else
				return false;
			if (Count > Text.size() - I)
				return false;
			for (unsigned N = 0; N < Count; ++N)
			{
				const auto Byte = static_cast<unsigned char>(Text[I++]);
				if ((Byte & 0xc0) != 0x80)
					return false;
				Code = (Code << 6) | (Byte & 0x3f);
			}
			if (Code < Minimum || Code > 0x10ffff || (Code >= 0xd800 && Code <= 0xdfff))
				return false;
		}
		return true;
	}

	inline void ValidateListKey(std::string_view Key, bool Document, bool Empty = false)
	{
		if ((!Empty && Key.empty()) || Key.find(char{}) != Key.npos || (Document && Key.find_first_of("\r\n") != Key.npos))
			throw std::invalid_argument("Invalid list key.");
		if (Document && !ValidListUtf8(Key))
			throw std::invalid_argument("Invalid list key Unicode.");
		if (Document && Key.size() > ListDocumentBounds::KeyBytes)
			throw std::out_of_range("List key exceeds its bound.");
	}

	inline TListDataIndex IndexListData(
		const TListColumnCollection& Columns, const TListItemCollection& Items, const TListGroupCollection& Groups, bool Document)
	{
		if (Columns.GetCount() > INT_MAX || Items.GetCount() > INT_MAX || Groups.GetCount() > INT_MAX)
			throw std::out_of_range("Invalid list data extent.");
		std::int64_t Width = 0;
		unsigned Fill = 0;
		for (const auto& C : Columns.GetValues())
		{
			if (C.Alignment < THeaderAlignment::Left || C.Alignment > THeaderAlignment::Center || C.SortIndicator < TListSortIndicator::None ||
				C.SortIndicator > TListSortIndicator::Descending)
				throw std::invalid_argument("Invalid list column presentation.");
			ValidateListText(C.Text, Document);
			if (C.Width < -1)
				throw std::out_of_range("Invalid list column width.");
			if (C.Width == -1)
				++Fill;
			else
				Width += C.Width;
		}
		if (Fill > 1 || Width > INT_MAX)
			throw std::out_of_range("List column widths exceed their bound.");
		TListDataIndex Index;
		Index.Items.reserve(Items.GetCount());
		Index.Groups.reserve(Groups.GetCount());
		Index.ItemGroups.reserve(Items.GetCount());
		for (std::size_t I = 0; I < Groups.GetCount(); ++I)
		{
			const auto& G = Groups.Get(I);
			ValidateListKey(G.Key, Document);
			ValidateListText(G.Text, Document);
			if (G.Collapsed && !G.Collapsible)
				throw std::invalid_argument("Collapsed group must be collapsible.");
			if (!Index.Groups.emplace(G.Key, I).second)
				throw std::invalid_argument("Duplicate list group key.");
		}
		for (std::size_t I = 0; I < Items.GetCount(); ++I)
		{
			const auto& V = Items.Get(I);
			ValidateListKey(V.Key, Document);
			ValidateListKey(V.GroupKey, Document, true);
			ValidateListText(V.Text, Document);
			if (!Index.Items.emplace(V.Key, I).second)
				throw std::invalid_argument("Duplicate list item key.");
			if (!V.SubItems.empty() && V.SubItems.size() + 1 > Columns.GetCount())
				throw std::out_of_range("List subitems exceed their columns.");
			for (const auto& Text : V.SubItems)
				ValidateListText(Text, Document);
			if (V.ImageIndex && *V.ImageIndex > INT_MAX)
				throw std::out_of_range("List image index exceeds native range.");
			if (Groups.GetCount())
			{
				const auto G = Index.Groups.find(V.GroupKey);
				if (G == Index.Groups.end())
					throw std::invalid_argument("List item group is unavailable.");
				Index.ItemGroups.push_back(static_cast<int>(G->second));
			}
			else
			{
				if (!V.GroupKey.empty())
					throw std::invalid_argument("Ungrouped list item names a group.");
				Index.ItemGroups.push_back(-1);
			}
		}
		return Index;
	}
}
