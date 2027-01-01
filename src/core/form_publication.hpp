#pragma once
#include <dcl/component.hpp>
#include <algorithm>

namespace Dcl::Detail
{
	// Built-in components with work between graph verification and publication register
	// with their pending load. No application override runs after verification.
	struct TFormPublication
	{
		virtual void Prepare(TComponent&) const = 0;

		void Register(const TComponent& Component) const
		{
			if (Component.GetMode() == TCreationMode::Runtime && Component.IsLoading())
				Component.GetConstructionContext().Domain_->Publications.emplace_back(Component.GetIdentity(), this);
		}

		static auto Take(const TConstructionContext& Context)
		{
			return std::move(Context.Domain_->Publications);
		}
	};

	struct TLoadedService
	{
		virtual void Activate(TComponent& Root) const = 0;

		void Register(const TComponent& C) const
		{
			if (!C.IsLoading())
				return;
			auto& Services = C.GetConstructionContext().Domain_->LoadedServices;
			if (std::ranges::find(Services, this) == Services.end())
				Services.push_back(this);
		}

		static auto Take(const TConstructionContext& Context)
		{
			return std::move(Context.Domain_->LoadedServices);
		}
	};
}
