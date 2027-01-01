#pragma once
#include <dcl/index_set.hpp>
#include <dcl/string_list.hpp>
#include <dcl/windows_buttons.hpp>
#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Dcl::Detail
{
	inline std::wstring CheckedSummary(const TStringList& Items, const TIndexSet& Checked)
	{
		std::wstring Summary;
		for (auto I : Checked.GetValues())
		{
			if (!Summary.empty())
				Summary += L", ";
			auto S = Items.GetItem(I);
			if (!S.empty() && S.find_first_of(L",\"\r\n") == S.npos && S.front() != L' ')
				Summary += S;
			else
			{
				Summary += L'"';
				for (auto C : S)
				{
					if (C == L'"')
						Summary += C;
					Summary += C;
				}
				Summary += L'"';
			}
		}
		return Summary;
	}

	struct TCheckedItemSets
	{
		TIndexSet Checked, Grayed, Disabled;

		void Validate(std::size_t Count) const
		{
			for (const auto* Set : { &Checked, &Grayed, &Disabled })
			{
				const auto Values = Set->GetValues();
				if (!Values.empty() && Values.back() >= Count)
					throw std::out_of_range("Checked-item index is outside Items.");
			}
			for (const auto Index : Grayed.GetValues())
				if (Checked.Contains(Index))
					throw std::invalid_argument("An item cannot be both checked and grayed.");
		}

		TCheckBoxState State(std::size_t Index) const noexcept
		{
			if (Grayed.Contains(Index))
				return TCheckBoxState::Grayed;
			return Checked.Contains(Index) ? TCheckBoxState::Checked : TCheckBoxState::Unchecked;
		}

		bool operator==(const TCheckedItemSets&) const noexcept = default;
	};

	inline TCheckBoxState NextCheckedItemState(TCheckBoxState Current, bool AllowGrayed)
	{
		switch (Current)
		{
			case TCheckBoxState::Unchecked:
				return AllowGrayed ? TCheckBoxState::Grayed : TCheckBoxState::Checked;
			case TCheckBoxState::Grayed:
				return TCheckBoxState::Checked;
			case TCheckBoxState::Checked:
				return TCheckBoxState::Unchecked;
		}
		throw std::invalid_argument("Unknown checked-item state.");
	}

	struct TCheckedItemRow
	{
		std::wstring Label;
		TCheckBoxState State = TCheckBoxState::Unchecked;
		bool Enabled = true;
		bool Selected = false;
		std::optional<std::size_t> OriginalIndex;
	};

	struct TCheckedItemValues
	{
		TStringList Items;
		TIndexSet Selection;
		TCheckedItemSets Sets;
	};

	// The draft moves complete rows, including indistinguishable or empty labels.
	class TCheckedItemDraft
	{
	public:
		explicit TCheckedItemDraft(const TCheckedItemValues& Values)
		{
			const auto Count = Values.Items.GetCount();
			Values.Sets.Validate(Count);
			const auto Selection = Values.Selection.GetValues();
			if (!Selection.empty() && Selection.back() >= Count)
				throw std::out_of_range("Selected item is outside Items.");
			Rows_.reserve(Count);
			for (std::size_t I = 0; I < Count; ++I)
				Rows_.push_back({ std::wstring(Values.Items.GetItem(I)), Values.Sets.State(I), !Values.Sets.Disabled.Contains(I),
					Values.Selection.Contains(I), I });
		}

		std::size_t Count() const noexcept
		{
			return Rows_.size();
		}

		const TCheckedItemRow& Row(std::size_t Index) const
		{
			return Rows_.at(Index);
		}

		TCheckedItemRow& Row(std::size_t Index)
		{
			return Rows_.at(Index);
		}

		void Insert(std::size_t Index, std::wstring Label)
		{
			if (Index > Count())
				throw std::out_of_range("Invalid item insertion position.");
			Rows_.insert(Rows_.begin() + Index, { std::move(Label), TCheckBoxState::Unchecked, true, false, {} });
		}

		void Erase(std::size_t Index)
		{
			if (Index >= Count())
				throw std::out_of_range("Invalid item removal position.");
			Rows_.erase(Rows_.begin() + Index);
		}

		void Move(std::size_t From, std::size_t To)
		{
			if (From >= Count() || To >= Count())
				throw std::out_of_range("Invalid item move position.");
			if (From < To)
				std::rotate(Rows_.begin() + From, Rows_.begin() + From + 1, Rows_.begin() + To + 1);
			if (To < From)
				std::rotate(Rows_.begin() + To, Rows_.begin() + From, Rows_.begin() + From + 1);
		}

		TCheckedItemValues Values() const
		{
			std::vector<std::wstring_view> Labels;
			std::vector<std::size_t> Checked, Grayed, Disabled, Selected;
			Labels.reserve(Count());
			for (std::size_t I = 0; I < Count(); ++I)
			{
				const auto& Item = Rows_[I];
				Labels.emplace_back(Item.Label);
				switch (Item.State)
				{
					case TCheckBoxState::Checked:
						Checked.push_back(I);
						break;
					case TCheckBoxState::Grayed:
						Grayed.push_back(I);
						break;
					case TCheckBoxState::Unchecked:
						break;
					default:
						throw std::invalid_argument("Unknown checked-item state.");
				}
				if (!Item.Enabled)
					Disabled.push_back(I);
				if (Item.Selected)
					Selected.push_back(I);
			}
			return { TStringList(Labels), TIndexSet(Selected), { TIndexSet(Checked), TIndexSet(Grayed), TIndexSet(Disabled) } };
		}

	private:
		std::vector<TCheckedItemRow> Rows_;
	};
} // namespace Dcl::Detail
