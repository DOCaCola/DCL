#pragma once
#include <dcl/component.hpp>
#include <optional>

namespace Dcl::Detail
{
	// Keeps a context that never requests a dispatcher independent of the native receiver.
	struct TUiDispatcherState
	{
		virtual ~TUiDispatcherState() = default;
		virtual void Close() noexcept = 0;
		virtual bool Post(std::optional<TComponentRef<TComponent>> Owner, std::function<void()> Work) = 0;

	protected:
		static bool OwnerBelongsTo(const TComponentRef<TComponent>& Owner, const TUiContext& Context)
		{
			// Context identity is immutable. Only the UI thread reads the target.
			const auto Lifetime = Owner.Lifetime_.lock();
			return !Lifetime || Lifetime->Context == &Context;
		}
	};
}
