#pragma once
#include <dcl/component.hpp>

namespace Dcl::Detail
{
	// Native services use this boundary when construction, disposal or a change of
	// owner alters the eligibility of a bound callback. It never invokes user code.
	class TComponentReadinessObserver
	{
	public:
		explicit TComponentReadinessObserver(TUiContext& context) noexcept
			: Context_(context)
		{
			Context_.ReadinessObserver_ = this;
		}

		~TComponentReadinessObserver()
		{
			Context_.ReadinessObserver_ = nullptr;
		}

		static void Notify(TUiContext& Context) noexcept
		{
			if (Context.ReadinessObserver_)
				Context.ReadinessObserver_->ReadinessChanged();
		}

		virtual void ReadinessChanged() noexcept = 0;

	private:
		TUiContext& Context_;
	};
}
