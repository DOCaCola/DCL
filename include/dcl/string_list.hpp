#pragma once
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <stdexcept>
#include <algorithm>

namespace Dcl::Detail
{
	template<class C>
	class TOwnedStrings
	{
	public:
		using TString = std::basic_string<C>;
		using TView = std::basic_string_view<C>;
		TOwnedStrings() noexcept = default;

		explicit TOwnedStrings(std::span<const TView> Values)
		{
			if (Values.empty())
				return;
			auto Prepared = std::make_shared<std::vector<TString>>(0);
			Prepared->reserve(Values.size());
			for (const auto Value : Values)
				Prepared->emplace_back(Value.data(), Value.size());
			Data_ = std::move(Prepared);
		}

		std::span<const TString> GetValues() const noexcept
		{
			return Data_ ? std::span<const TString>(*Data_) : std::span<const TString>{};
		}

		std::size_t GetCount() const noexcept
		{
			return GetValues().size();
		}

		TView GetItem(std::size_t Index) const
		{
			const auto Values = GetValues();
			if (Index >= Values.size())
				throw std::out_of_range("String-list index is outside its values.");
			return Values[Index];
		}

		bool operator==(const TOwnedStrings& Other) const noexcept
		{
			return Data_ == Other.Data_ || std::ranges::equal(GetValues(), Other.GetValues());
		}

	private:
		std::shared_ptr<const std::vector<TString>> Data_;
	};
}

namespace Dcl
{
	using TStringList = Detail::TOwnedStrings<wchar_t>;
}
