#pragma once
#include <dcl/color.hpp>
#include <dcl/api.hpp>
#include "native_thread.hpp"
#include "native_paint.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace Dcl::Detail
{
	DCL_API int NativeSystemColorIndex(TSystemColor);

	struct TNativeColorEnvironment
	{
		std::array<COLORREF, 12> Colors{};
		bool HighContrast = false;
		bool operator==(const TNativeColorEnvironment&) const = default;
	};

	DCL_API TNativeColorEnvironment ReadNativeColorEnvironment();
	const TNativeColorEnvironment& CurrentNativeColorEnvironment();
	DCL_API COLORREF ResolveNativeColorToken(const TColorValue&, const TNativeColorEnvironment&);

	struct TNativeColorProjection
	{
		TColorValue Effective;
		COLORREF Color;
		bool HighContrast;
		bool operator==(const TNativeColorProjection&) const = default;
	};

	// Resolved has already followed the visual Parent channel.
	DCL_API TNativeColorProjection ProjectNativeColor(const TColorValue& Resolved, TSystemColor SemanticDefault, const TNativeColorEnvironment&);

	struct TNativeColorCounts
	{
		std::uint64_t Created, Destroyed;
	};

	DCL_API TNativeColorCounts NativeColorCounts() noexcept;

	class TNativeColorResource final
	{
	public:
		DCL_API TNativeColorResource(const TNativeColorProjection&, std::uint64_t Epoch);
		DCL_API ~TNativeColorResource() noexcept;
		TNativeColorResource(const TNativeColorResource&) = delete;
		TNativeColorResource& operator=(const TNativeColorResource&) = delete;

		HBRUSH GetHandle() const noexcept
		{
			return Handle_;
		}

		const TNativeColorProjection& GetProjection() const noexcept
		{
			return Projection_;
		}

		std::uint64_t GetEpoch() const noexcept
		{
			return Epoch_;
		}

	private:
		const TNativeColorProjection Projection_;
		const std::uint64_t Epoch_;
		const HBRUSH Handle_;
	};

	using TNativeColorLease = std::shared_ptr<const TNativeColorResource>;

	class TNativeColorPool final
	{
	public:
		DCL_API TNativeColorPool();
		DCL_API explicit TNativeColorPool(const TNativeColorEnvironment&);
		DCL_API TNativeColorLease Prepare(const TColorValue& Resolved, TSystemColor SemanticDefault);
		DCL_API void UpdateEnvironment(const TNativeColorEnvironment&);

		const TNativeColorEnvironment& GetEnvironment() const noexcept
		{
			return Environment_;
		}

		std::uint64_t GetEpoch() const noexcept
		{
			return Epoch_;
		}

		TNativeColorPool(const TNativeColorPool&) = delete;
		TNativeColorPool& operator=(const TNativeColorPool&) = delete;

	private:
		void CheckThread() const;
		const TNativeThreadAffinity Thread_;
		TNativeColorEnvironment Environment_;
		std::uint64_t Epoch_ = 1;
		std::vector<std::weak_ptr<const TNativeColorResource>> Entries_;
	};

	// Brush leases survive until the borrowed HDC's previous colors are restored.
	class TNativeColorDcState final
	{
	public:
		DCL_API TNativeColorDcState(HDC, TNativeColorLease Text, TNativeColorLease Background, TNativePaintLease Paint = {});
		~TNativeColorDcState() noexcept = default;
		TNativeColorDcState(const TNativeColorDcState&) = delete;
		TNativeColorDcState& operator=(const TNativeColorDcState&) = delete;

	private:
		const TNativeColorLease Text_, Background_;
		const TNativeDcState State_;
	};
}
