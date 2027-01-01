#include "../persistence/module_reference.hpp"
#include "form_storage.hpp"
#include <algorithm>
#include <set>

namespace Dcl
{
	TDataModule::TDataModule(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	const TClassIdentity& TDataModule::StaticIdentity()
	{
		static const TClassIdentity Type("TDataModule", &TComponent::StaticIdentity());
		return Type;
	}

	const TClassIdentity& TDataModule::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TDataModule::StaticClass()
	{
		static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(), {}, {}, TClassConstruction::Concrete);
		return Type;
	}
}

namespace Dcl::Detail
{
	namespace
	{
		[[noreturn]] void LinkError(std::string Message)
		{
			TFormLoadDiagnostic Diagnostic(TFormLoadPhase::References, "/modules", {}, std::make_exception_ptr(std::invalid_argument(Message)));
			Diagnostic.Message = std::move(Message);
			throw TFormLoadError(Diagnostic);
		}
	}

	TDataModule* TModuleLinks::Find(TUiContext& Ui, std::string_view Name)
	{
		for (const auto& Entry : Ui.DataModules_)
			if (auto* Root = Entry.Get(); Root && Root->GetName() == Name)
				return static_cast<TDataModule*>(Root);
		return nullptr;
	}

	void TModuleLinks::Publish(TComponent& Root)
	{
		if (!TComponentAccess::As<TDataModule>(&Root) || Root.GetMode() != TCreationMode::Runtime)
			return;
		auto& Ui = Root.GetContext();
		if (Find(Ui, Root.GetName()))
			LinkError("Data module already loaded: " + std::string(Root.GetName()));
		std::erase_if(Ui.DataModules_,
			[](const auto& Entry)
			{
				return !Entry;
			});
		Ui.DataModules_.emplace_back(Root);
	}

	void TModuleLinks::Resolve(TLoadedFormStorage& Storage, std::span<const std::string_view> Names, std::span<const TModuleReference> References,
		std::span<const TComponentRef<TDataModule>> DesignModules)
	{
		auto& Root = *Storage.Root;
		const bool Design = Root.GetMode() == TCreationMode::Design;
		if ((Design && DesignModules.empty()) || References.empty())
			return;
		auto& Ui = Root.GetContext();
		std::map<std::string_view, TDataModule*> Modules;
		std::string Errors;
		const auto AddError = [&](const std::string& Message)
		{
			if (!Errors.empty())
				Errors += '\n';
			Errors += Message;
		};
		auto* Self = TComponentAccess::As<TDataModule>(&Root);
		std::set<std::string_view> Visited;
		const auto CheckCycle = [&](auto&& Visit, std::string_view Name) -> void
		{
			if (!Visited.insert(Name).second)
				return;
			if (Name == Root.GetName())
			{
				AddError("Cyclic data module reference to " + std::string(Name));
				return;
			}
			if (const auto* M = Find(Ui, Name))
				for (const auto& Other : M->Dependencies_)
					Visit(Visit, Other);
		};
		const auto Lookup = [&](std::string_view Name) -> TDataModule*
		{
			if (!Design)
				return Find(Ui, Name);
			for (const auto& Ref : DesignModules)
				if (auto* M = Ref.Get(); M && M->GetName() == Name && M->GetMode() == TCreationMode::Design && &M->GetContext() == &Ui)
					return M;
			return nullptr;
		};
		for (const auto& Ref : References)
		{
			auto& Entry = Storage.Entries.at(Ref.Node);
			if (!Entry.Reference)
				LinkError("A module reference owner was disposed during loading.");
			const auto Label = std::string(Entry.Reference.Get()->GetName()) + "." + std::string(Ref.Property) + " -> " + std::string(Ref.Module) +
				"." + std::string(Ref.Path);
			if (std::ranges::find(Names, Ref.Module) == Names.end() ||
				(Storage.Source && !Storage.Source->GetData().Modules.contains(std::string(Ref.Module)) &&
					!InheritsReference(Storage.Source->GetData(), Storage.Source->GetData().Nodes[Ref.Node], Ref.Property,
						TDocumentReference(Ref.Module, Ref.Path))))
			{
				AddError("Undeclared data module: " + Label);
				continue;
			}
			const auto [Found, First] = Modules.try_emplace(Ref.Module);
			if (First)
			{
				Found->second = Lookup(Ref.Module);
				if (Self && !Design)
				{
					CheckCycle(CheckCycle, Ref.Module);
					Self->Dependencies_.emplace_back(Ref.Module);
				}
				if (!Found->second)
					AddError("Missing data module " + std::string(Ref.Module));
			}
			if (!Found->second)
				continue;
			TComponent* Target = Found->second;
			for (std::string_view Path = Ref.Path;;)
			{
				const auto Dot = Path.find('.');
				Target = Target->FindComponent(Path.substr(0, Dot));
				if (!Target || Dot == Path.npos)
					break;
				Path.remove_prefix(Dot + 1);
			}
			if (!Target)
			{
				AddError("Missing component: " + Label);
				continue;
			}
			if (const auto* Required = Ref.Required; Required && !Target->GetClassIdentity().IsA(*Required))
			{
				AddError("Wrong component class: " + Label + " (expected " + std::string(Required->GetName()) + ", found " +
					std::string(Target->GetClassIdentity().GetName()) + ")");
				continue;
			}
			Links.push_back({ Ref.Node, Ref.Property, TComponentRef<TComponent>(*Target) });
		}
		if (!Design && !Errors.empty())
			LinkError(std::move(Errors));
	}

	template<class F>
	void TModuleLinks::Write(TLoadedFormStorage& Storage, const TLink& Link, F Set) const
	{
		auto* Source = Storage.Entries[Link.Node].Reference.Get();
		if (!Source || !Link.Target)
			LinkError("A module reference expired during loading.");
		auto& Domain = *Source->GetConstructionContext().Domain_;
		Domain.LinkSource = Source;
		Domain.LinkTarget = Link.Target.Get();

		struct TReset
		{
			TLoadDomain& Domain;

			~TReset()
			{
				Domain.LinkSource = Domain.LinkTarget = nullptr;
			}
		} Reset{ Domain };

		Set(*Source, *Link.Target.Get());
	}

	void TModuleLinks::Apply(TLoadedFormStorage& Storage, TReferenceLoadPhase Phase) const
	{
		for (const auto& Link : Links)
		{
			const auto* Property = Storage.Entries[Link.Node].PropertyType->FindProperty(Link.Property);
			if (Property->GetReferenceLoadPhase() == Phase)
				Write(Storage, Link,
					[Property](TComponent& Source, TComponent& Target)
					{
						Property->Set(Source, TComponentRef<TComponent>(Target));
					});
		}
	}

	void TModuleLinks::Bind(TLoadedFormStorage& Storage, std::size_t Index, void (*Set)(TComponent&, TComponent&)) const
	{
		Write(Storage, Links.at(Index), Set);
	}

	TComponentRef<TComponent> TModuleLinks::Expected(std::size_t Index, std::string_view Property) const
	{
		for (const auto& Link : Links)
			if (Link.Node == Index && Link.Property == Property)
				return Link.Target;
		return {};
	}
}
