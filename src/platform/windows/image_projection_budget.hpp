#pragma once
#include <dcl/image_collection.hpp>
#include "native_thread.hpp"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>

namespace Dcl::Detail
{

	// The ledger survives the source component while a native generation is leased.
	// All reservations and their final releases belong to the creating UI thread.
	class TImageProjectionBudget final
	{
	public:
		void CheckThread() const
		{
			Thread_.Check("Native image views require their creating UI thread.");
		}

		void RequireCleanup() const noexcept
		{
			Thread_.RequireCleanup();
		}

		std::uint64_t GetUsed() const
		{
			CheckThread();
			return Used_;
		}

		std::uint64_t GetPeak() const
		{
			CheckThread();
			return Peak_;
		}

		std::uint64_t GetMeasuredPeak() const
		{
			CheckThread();
			return MeasuredPeak_;
		}

	private:
		friend class TImageProjectionReservation;

		void Resize(std::uint64_t Before, std::uint64_t After)
		{
			CheckThread();
			const auto Other = Used_ - Before;
			if (After > UINT64_MAX - Other)
				throw std::overflow_error("Native image projection storage overflow.");
			Used_ = Other + After;
			Peak_ = std::max(Peak_, Used_);
		}

		void ReconcileMeasured(std::uint64_t Before, std::uint64_t Actual)
		{
			CheckThread();
			Resize(Before, Actual);
			MeasuredPeak_ = std::max(MeasuredPeak_, Used_);
		}

		void Release(std::uint64_t Bytes) noexcept
		{
			RequireCleanup();
			Used_ -= Bytes;
		}

		const TNativeThreadAffinity Thread_;
		std::uint64_t Used_ = 0, Peak_ = 0, MeasuredPeak_ = 0;
	};

	class TImageProjectionReservation final
	{
	public:
		TImageProjectionReservation(std::shared_ptr<TImageProjectionBudget> Budget, std::uint64_t Bytes)
			: Budget_(std::move(Budget))
		{
			Budget_->Resize(0, Bytes);
			Bytes_ = Bytes;
		}

		~TImageProjectionReservation() noexcept
		{
			if (Budget_)
				Budget_->Release(Bytes_);
		}

		TImageProjectionReservation(const TImageProjectionReservation&) = delete;
		TImageProjectionReservation& operator=(const TImageProjectionReservation&) = delete;

		TImageProjectionReservation(TImageProjectionReservation&& Other) noexcept
			: Budget_(std::move(Other.Budget_))
			, Bytes_(std::exchange(Other.Bytes_, 0))
		{
		}

		TImageProjectionReservation& operator=(TImageProjectionReservation&&) = delete;

		void SetMeasuredBytes(std::uint64_t Bytes)
		{
			Budget_->ReconcileMeasured(Bytes_, Bytes);
			Bytes_ = Bytes;
		}

		void CheckThread() const
		{
			Budget_->CheckThread();
		}

		void RequireCleanup() const noexcept
		{
			Budget_->RequireCleanup();
		}

		std::uint64_t GetBytes() const
		{
			CheckThread();
			return Bytes_;
		}

	private:
		std::shared_ptr<TImageProjectionBudget> Budget_;
		std::uint64_t Bytes_ = 0;
	};
}
