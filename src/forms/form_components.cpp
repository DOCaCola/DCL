#include "component_registration.hpp"
#include "cpp_names.hpp"
#include <algorithm>

namespace Dcl
{
	namespace Detail
	{
		void ValidateComponentRegistration(const TFormComponentRegistration& Entry)
		{
			if (!Entry.Type || !Entry.CppIdentity)
				throw std::invalid_argument("Component registration requires descriptor and C++ identity.");
			if (Entry.Factory && !Entry.Type->CanConstruct())
				throw std::invalid_argument("An abstract component registration cannot have a factory.");
			ValidateCppTypeName(Entry.CppType);
			ValidateCppHeader(Entry.Header);
			if (!Entry.FactorySymbol.empty() || !Entry.FactoryHeader.empty())
			{
				ValidateCppTypeName(Entry.FactorySymbol);
				ValidateCppHeader(Entry.FactoryHeader);
			}
		}
	}

	const std::shared_ptr<const TFormComponentSet>& Detail::RequireFormComponents(const std::shared_ptr<const TFormComponentSet>& Components)
	{
		if (!Components)
			throw std::invalid_argument("Explicit form operations require a component set.");
		return Components;
	}

	TFormComponentSet::TFormComponentSet(TExactFormComponents, std::span<const TFormComponentRegistration> Entries)
	{
		Bindings_.reserve(Entries.size());
		const auto Register = [&](auto&& Visit, const TClassDescriptor& Type, bool Ancestor, TComponentFactory Factory) -> void
		{
			if (const auto* Existing = Registry_.Find(Type.GetName()))
			{
				if (Existing != &Type)
					throw std::invalid_argument("Component descriptor identity conflicts with its ancestry.");
				return;
			}
			if (Ancestor &&
				std::any_of(Entries.begin(), Entries.end(),
					[&](const auto& Entry)
					{
						return Entry.Type == &Type;
					}))
				throw std::invalid_argument("Register the explicit base before its derived class.");
			if (const auto* Base = Type.GetBase())
				Visit(Visit, *Base, true, nullptr);
			Registry_.Register(Type, Factory);
		};
		for (const auto& Entry : Entries)
		{
			Detail::ValidateComponentRegistration(Entry);
			for (const auto& Existing : Bindings_)
				if (*Existing.CppIdentity == *Entry.CppIdentity || Existing.CppType == Entry.CppType ||
					Existing.Type->GetName() == Entry.Type->GetName())
					throw std::invalid_argument("Component class, C++ identity or type binding is already registered.");
			Register(Register, *Entry.Type, false, Entry.Factory);
			Bindings_.push_back({ Entry.Type, Entry.CppIdentity, std::string(Entry.CppType), std::string(Entry.Header), Entry.DefaultFactory,
				std::string(Entry.FactorySymbol), std::string(Entry.FactoryHeader) });
		}
		std::vector<const TClassDescriptor*> Types;
		Types.reserve(Bindings_.size());
		for (const auto& Entry : Bindings_)
			if (Registry_.GetFactory(*Entry.Type))
				Types.push_back(Entry.Type);
		Catalog_.emplace(Registry_, Types);
	}

	const TClassDescriptor& TFormComponentSet::Describe(const TComponent& Component) const
	{
		const auto& Actual = Component.GetClassIdentity();
		for (auto* Type = &Actual; Type; Type = Type->GetBase())
			if (auto* Descriptor = Registry_.Find(Type->GetName()); Descriptor && &Descriptor->GetIdentity() == Type)
				return *Descriptor;
		throw std::invalid_argument("No registered metadata for " + std::string(Actual.GetName()) + " or its base classes.");
	}

	const TFormComponentBinding* TFormComponentSet::FindClass(std::string_view Name) const noexcept
	{
		for (const auto& Entry : Bindings_)
			if (Entry.Type->GetName() == Name)
				return &Entry;
		return nullptr;
	}

	const TFormComponentBinding* TFormComponentSet::FindObject(const TComponent& Object) const noexcept
	{
		for (const auto& Entry : Bindings_)
			if (*Entry.CppIdentity == typeid(Object))
				return &Entry;
		return nullptr;
	}
}
