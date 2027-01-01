#pragma once
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace Dcl
{
	enum class THeaderAlignment
	{
		Left,
		Right,
		Center
	};
	enum class TListSortIndicator
	{
		None,
		Ascending,
		Descending
	};

	struct TListViewColumn
	{
		std::wstring Text;
		int Width = -1;
		THeaderAlignment Alignment = THeaderAlignment::Left;
		TListSortIndicator SortIndicator = TListSortIndicator::None;
		bool operator==(const TListViewColumn&) const = default;
	};

	struct TListViewItem
	{
		std::string Key;
		std::wstring Text;
		std::string GroupKey;
		std::optional<std::size_t> ImageIndex;
		std::vector<std::wstring> SubItems = std::vector<std::wstring>(0);
		std::wstring ToolTip;
		std::wstring Annotation{}; // Secondary text after the report row label.
		bool Enabled = true;
		bool operator==(const TListViewItem&) const = default;
	};

	struct TListViewGroup
	{
		std::string Key;
		std::wstring Text;
		bool Collapsible = true, Collapsed = false;
		bool operator==(const TListViewGroup&) const = default;
	};

	struct TFormListColumn
	{
		std::string Text;
		int Width = -1;
		THeaderAlignment Alignment = THeaderAlignment::Left;
		TListSortIndicator SortIndicator = TListSortIndicator::None;
		bool operator==(const TFormListColumn&) const = default;
	};

	struct TFormListItem
	{
		std::string Key, Text, GroupKey;
		std::optional<std::size_t> ImageIndex;
		std::vector<std::string> SubItems = std::vector<std::string>(0);
		bool Enabled = true;
		bool operator==(const TFormListItem&) const = default;
	};

	struct TFormListGroup
	{
		std::string Key, Text;
		bool Collapsible = true, Collapsed = false;
		bool operator==(const TFormListGroup&) const = default;
	};

	namespace Detail
	{
		template<class T>
		class TListRecords
		{
		public:
			TListRecords() = default;

			explicit TListRecords(std::span<const T> Values)
			{
				if (!Values.empty())
					Values_ = std::make_shared<const std::vector<T>>(Values.begin(), Values.end());
			}

			std::span<const T> GetValues() const noexcept
			{
				return Values_ ? std::span<const T>(*Values_) : std::span<const T>{};
			}

			std::size_t GetCount() const noexcept
			{
				return Values_ ? Values_->size() : 0;
			}

			const T& Get(std::size_t Index) const
			{
				if (!Values_)
					throw std::out_of_range("List collection is empty.");
				return Values_->at(Index);
			}

			bool operator==(const TListRecords& Other) const
			{
				return Values_ == Other.Values_ || (GetCount() == Other.GetCount() && (!GetCount() || *Values_ == *Other.Values_));
			}

		private:
			std::shared_ptr<const std::vector<T>> Values_;
		};
	}

	using TListColumnCollection = Detail::TListRecords<TListViewColumn>;
	using TListItemCollection = Detail::TListRecords<TListViewItem>;
	using TListGroupCollection = Detail::TListRecords<TListViewGroup>;
	using TFormListColumnCollection = Detail::TListRecords<TFormListColumn>;
	using TFormListItemCollection = Detail::TListRecords<TFormListItem>;
	using TFormListGroupCollection = Detail::TListRecords<TFormListGroup>;

	namespace ListDocumentBounds
	{
		inline constexpr std::size_t KeyBytes = 256;
	}
}
