#pragma once
#include <dcl/windows.hpp>
#include <dcl/accessibility.hpp>

namespace Dcl::Detail
{
	struct TChildViewport
	{
		static TChildViewport* Get(const TWinControl* Parent)
		{
			return Parent ? Parent->ChildViewport() : nullptr;
		}

		virtual bool Manages(const TControl&) const = 0;
		virtual void Created(TWinControl&) = 0;
		virtual void Releasing(TWinControl&) = 0;
		virtual void Detached(TControl&) = 0;
		virtual void Disposing(TControl&) noexcept = 0;
		virtual void ValidateAlign(const TControl&, TAlign) const = 0;
		virtual void GeometryChanged(TControl&) = 0;
		virtual void ValidateScroll(const TAccessibleRequest&) = 0;
		virtual void Reveal(TControl&) = 0;

		static bool HasAncestor(const TControl& C)
		{
			if (C.GetMode() != TCreationMode::Runtime)
				return false;
			for (auto* Child = C.GetParent(); Child; Child = Child->GetParent())
				if (auto* View = Get(Child->GetParent()); View && View->Manages(*Child))
					return true;
			return false;
		}

		static void RevealAncestors(TControl& C)
		{
			if (C.GetMode() != TCreationMode::Runtime)
				return;
			const TComponentRef<TControl> Target(C);
			std::vector<TComponentRef<TWinControl>> Hosts;
			for (auto* Child = C.GetParent(); Child; Child = Child->GetParent())
				if (auto* View = Get(Child->GetParent()); View && View->Manages(*Child))
					Hosts.emplace_back(*Child->GetParent());
			for (const auto& Host : Hosts)
			{
				if (!Target || !Host)
					throw std::logic_error("The reveal ancestry changed.");
				Get(Host.Get())->Reveal(*Target.Get());
			}
		}
	};
}
