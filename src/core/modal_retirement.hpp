#pragma once
#include <dcl/component.hpp>

namespace Dcl::Detail
{
	class TModalRetirementFrame
	{
	public:
		DCL_API explicit TModalRetirementFrame(TUiContext&) noexcept;
		DCL_API ~TModalRetirementFrame() noexcept;
		DCL_API void Drain() noexcept;
		TModalRetirementFrame(const TModalRetirementFrame&) = delete;
		TModalRetirementFrame& operator=(const TModalRetirementFrame&) = delete;

	private:
		friend class Dcl::TUiContext;
		TUiContext& Context_;
		TModalRetirementFrame* Previous_;
		const TComponentId FirstNewIdentity_;
		const std::size_t EntryDepth_;
		TComponent* Head_ = nullptr;
		TComponent* Tail_ = nullptr;
	};
}
