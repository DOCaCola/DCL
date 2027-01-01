#pragma once
#include <dcl/forms.hpp>

namespace Dcl::Detail
{
	inline bool EqualPersistentValue(const TPropertyValue& A, const TPropertyValue& B)
	{
		if (A.index() != B.index())
		{
			return false;
		}
		return std::visit(
			[&](const auto& Value)
			{
				using T = std::decay_t<decltype(Value)>;
				if constexpr (std::same_as<T, TComponentRef<TComponent>>)
				{
					return Value.Get() == std::get<T>(B).Get();
				}
				else
				{
					return Value == std::get<T>(B);
				}
			},
			A);
	}

	inline void RequireFresh(bool Condition, const char* Message)
	{
		if (!Condition)
			throw std::logic_error(Message);
	}

	inline void VerifyFreshRoot(const TComponent& Root, const TClassIdentity& Type)
	{
		if (Type.IsA(TForm::StaticIdentity()))
		{
			const auto* Form = static_cast<const TForm*>(&Root);
			RequireFresh(!Form->GetWindowOwnerReference().GetIdentity() && Form->GetBorderStyle() == TFormBorderStyle::Window &&
					Form->GetPlacement() == TFormPlacement::Manual && !Form->GetUseOwnerCommands() && !Form->GetDefaultButton().GetIdentity() &&
					!Form->GetCancelButton().GetIdentity() && !Form->GetConfiguredActiveControl().GetIdentity(),
				"Load root has transient window configuration.");
		}
	}

	inline void VerifyFreshStructure(TComponent& Value, const TClassIdentity& Type)
	{
		RequireFresh(Value.GetComponentCount() == 0, "Load factory created implicit owned children.");
		if (Type.IsA(TControl::StaticIdentity()))
		{
			auto* Control = static_cast<TControl*>(&Value);
			RequireFresh(!Control->GetParent(), "Load factory created an implicit Parent.");
		}
		if (Type.IsA(TWinControl::StaticIdentity()))
		{
			auto* Window = static_cast<TWinControl*>(&Value);
			RequireFresh(!Window->HandleAllocated() && Window->GetControlCount() == 0, "Load factory created implicit views or visual children.");
		}
	}

	inline void VerifyFreshComponent(TComponent& Value, const TClassDescriptor& Expected)
	{
		VerifyFreshStructure(Value, Expected.GetIdentity());
		for (const auto* Property : Expected.GetEffectiveProperties())
			if (Property->GetRole() == TPropertyRole::PersistentValue && Property->GetKind() == TValueKind::ComponentReference)
				RequireFresh(
					!std::get<TComponentRef<TComponent>>(Property->Get(Value)).GetIdentity(), "Load factory prebound a persistent reference.");
		for (auto* Type = &Expected; Type; Type = Type->GetBase())
		{
			for (const auto& Event : Type->GetDeclaredEvents())
			{
				RequireFresh(Event.Get(Value).GetBindingKind() == TEventBindingKind::Empty, "Load factory prebound a registered event.");
			}
		}
	}

}
