#pragma once
#include "native_publication.hpp"
#include <array>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace Dcl::Detail
{
	enum class TNativePresentationPhase
	{
		Button,
		Toolbar,
		Collections,
		Rows,
		Count
	};

	struct TPreparedControlPresentation
	{
		bool Superseded = false;
		virtual ~TPreparedControlPresentation() = default;
		virtual TNativePresentationPhase GetPhase() const noexcept = 0;

		virtual bool IsCurrent() const = 0;
		virtual void Publish() noexcept = 0;
		virtual bool Complete(TNativePresentationMode) = 0;
		virtual void Abandon() noexcept = 0;
		virtual void FinishSourceChange() = 0;
	};

	using TNativePresentationBuckets =
		std::array<std::vector<std::shared_ptr<TPreparedControlPresentation>>, static_cast<std::size_t>(TNativePresentationPhase::Count)>;

	inline void AddNativePresentation(TNativePresentationBuckets& Buckets, std::shared_ptr<TPreparedControlPresentation> View)
	{
		auto& Phase = Buckets[static_cast<std::size_t>(View->GetPhase())];
		Phase.push_back(std::move(View));
	}
}
