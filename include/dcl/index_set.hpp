#pragma once
#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace Dcl
{
	class TIndexSet
	{
	public:
		TIndexSet() noexcept = default;

		explicit TIndexSet(std::span<const std::size_t> Values)
		{
			if (Values.empty())
				return;
			auto Data = std::make_shared<std::vector<std::size_t>>(Values.begin(), Values.end());
			if (std::ranges::any_of(*Data,
					[](std::size_t V)
					{
						return V > static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
					}))
				throw std::out_of_range("Index exceeds the document integer range.");
			std::ranges::sort(*Data);
			Data->erase(std::unique(Data->begin(), Data->end()), Data->end());
			Data_ = std::move(Data);
		}

		TIndexSet(std::initializer_list<std::size_t> Values)
			: TIndexSet(std::span<const std::size_t>(Values.begin(), Values.size()))
		{
		}

		std::span<const std::size_t> GetValues() const noexcept
		{
			return Data_ ? std::span<const std::size_t>(*Data_) : std::span<const std::size_t>{};
		}

		std::size_t GetCount() const noexcept
		{
			return GetValues().size();
		}

		std::size_t GetItem(std::size_t Index) const
		{
			if (Index >= GetCount())
				throw std::out_of_range("Index-set position is outside its values.");
			return GetValues()[Index];
		}

		bool Contains(std::size_t Index) const noexcept
		{
			return std::ranges::binary_search(GetValues(), Index);
		}

		bool operator==(const TIndexSet& Other) const noexcept
		{
			return Data_ == Other.Data_ || std::ranges::equal(GetValues(), Other.GetValues());
		}

	private:
		std::shared_ptr<const std::vector<std::size_t>> Data_;
	};
}
