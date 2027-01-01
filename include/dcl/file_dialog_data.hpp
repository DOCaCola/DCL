#pragma once
#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace Dcl
{
	struct TFileDialogFilter
	{
		std::wstring Caption, Pattern;
		bool operator==(const TFileDialogFilter&) const = default;
	};

	struct TFormFileDialogFilter
	{
		std::string Caption, Pattern;
		bool operator==(const TFormFileDialogFilter&) const = default;
	};

	namespace Detail
	{
		template<class T>
		class TFileFilters
		{
		public:
			TFileFilters() = default;

			explicit TFileFilters(std::span<const T> Values)
				: Values_(std::make_shared<const std::vector<T>>(Values.begin(), Values.end()))
			{
			}

			std::size_t GetCount() const noexcept
			{
				return Values_ ? Values_->size() : 0;
			}

			std::span<const T> GetValues() const noexcept
			{
				return Values_ ? std::span<const T>(*Values_) : std::span<const T>{};
			}

			const T& Get(std::size_t Index) const
			{
				if (Index >= GetCount())
					throw std::out_of_range("File dialog filter index unavailable.");
				return (*Values_)[Index];
			}

			bool operator==(const TFileFilters& Other) const
			{
				return Values_ == Other.Values_ || (GetCount() == Other.GetCount() && (!GetCount() || *Values_ == *Other.Values_));
			}

		private:
			std::shared_ptr<const std::vector<T>> Values_;
		};
	}

	using TFileDialogFilterCollection = Detail::TFileFilters<TFileDialogFilter>;
	using TFormFileDialogFilterCollection = Detail::TFileFilters<TFormFileDialogFilter>;

	namespace FileDialogDocumentBounds
	{
		inline constexpr std::size_t TextUnits = 32767;
	}
}
