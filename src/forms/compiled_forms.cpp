#include <dcl/compiled_forms.hpp>
#include "form_storage.hpp"
#include "../platform/windows/dock_projection.hpp"
#include "form_candidate.hpp"
#include "../core/form_publication.hpp"
#include "../platform/windows/layout_access.hpp"
#include <algorithm>

namespace Dcl::Detail
{
	class TCompiledFormLoader
	{
	public:
		const TCompiledFormDefinition& Definition;
		const TCompiledFormLoadOptions& Options;
		const TCompiledFormBuilder& Builder;
		std::vector<const TClassIdentity*> Identities;
		TLoadCoordinator Coordinator;
		TConstructionContext Context;
		std::unique_ptr<TLoadedFormStorage> Storage = std::make_unique<TLoadedFormStorage>();
		std::vector<TComponentPtr<TComponent>> Pending;
		std::vector<TPropertyValue> ConstructedValues;
		TFormLoadPhase Phase = TFormLoadPhase::Construction;
		int Current = 0;
		std::map<int, const TFormRuntimeAdapter*> Adapters;

		TCompiledFormLoader(TUiContext& Ui, const TCompiledFormDefinition& Recipe, const TCompiledFormLoadOptions& Opt,
			const TCompiledFormBuilder& Source, std::shared_ptr<const TFormComponentSet> Components)
			: Definition(Recipe)
			, Options(Opt)
			, Builder(Source)
			, Coordinator(Ui, Opt.Mode, Components)
			, Context(Coordinator.GetConstructionContext())
			, ConstructedValues(std::ranges::count(Recipe.Properties, TCompiledLiteralKind::Constructed, &TCompiledFormProperty::Kind))
		{
			Storage->Components = std::move(Components);
			Storage->CompiledOrigins = Recipe.Origins;
			Storage->Entries.reserve(Recipe.Nodes.size());
			Pending.reserve(Recipe.Nodes.size());
		}

		TComponent& Object(int Index) const
		{
			auto* Value = Storage->Entries.at(Index).Reference.Get();
			if (!Value)
				throw std::logic_error("Compiled form component was disposed.");
			return *Value;
		}

		TControl& ControlAt(int Index) const
		{
			auto& Value = Object(Index);
			RequireFresh(Identities[Index]->IsA(TControl::StaticIdentity()), "Compiled form child is not a control.");
			return static_cast<TControl&>(Value);
		}

		TWinControl& WindowAt(int Index) const
		{
			auto& Value = Object(Index);
			RequireFresh(Identities[Index]->IsA(TWinControl::StaticIdentity()), "Compiled form requires a windowed control.");
			return static_cast<TWinControl&>(Value);
		}

		void Add(TComponentPtr<TComponent> Created, const TClassIdentity& Type, const std::type_info& Exact)
		{
			RequireFresh(Storage->Entries.size() < Definition.Nodes.size(), "Unexpected compiled component.");
			Current = static_cast<int>(Storage->Entries.size());
			const auto& Node = Definition.Nodes[Current];
			Created = CheckFactoryResult(std::move(Created), Type, Context);
			RequireFresh(Adapters.contains(Current) || typeid(*Created) == Exact, "Compiled factory returned the wrong C++ class.");
			VerifyFreshStructure(*Created, Type);
			TCompiledFormInspection Inspection(*this, TCompiledFormInspection::TPhase::Fresh);
			Builder.Inspect(Inspection, Current, *Created);
			if (!Current)
			{
				RequireFresh(Type.IsA(TWinControl::StaticIdentity()) || Type.IsA(TDataModule::StaticIdentity()), "Invalid compiled form root.");
				auto* Root = Created.get();
				Storage->RootType = &typeid(*Root);
				VerifyFreshRoot(*Root, Type);
				Root->SetName(Node.Name);
			}
			auto& Entry = Storage->Entries.emplace_back();
			Entry.Reference = TComponentRef<TComponent>(*Created);
			Identities.push_back(&Type);
			Entry.Owner = Node.Owner;
			Storage->Index.emplace(Node.Id, Current);
			Pending.push_back(std::move(Created));
			if (!Current)
				Storage->Root = std::move(Pending.front());
		}

		void Parents()
		{
			Phase = TFormLoadPhase::Parent;
			std::vector<bool> Attached(Definition.Nodes.size());
			const auto Attach = [&](auto&& Self, int I) -> void
			{
				if (Attached[I])
					return;
				const int Parent = Definition.Nodes[I].Parent;
				if (Parent >= 0)
				{
					Self(Self, Parent);
					ControlAt(I).SetParent(&WindowAt(Parent));
				}
				Attached[I] = true;
			};
			for (int I = 0; I < static_cast<int>(Attached.size()); ++I)
				Attach(Attach, I);
		}

		void Order()
		{
			Phase = TFormLoadPhase::ZOrder;
			for (int I = 0; I < static_cast<int>(Definition.Nodes.size()); ++I)
			{
				std::vector<TComponentRef<TControl>> Children;
				std::vector<std::pair<int, TWinControl*>> Tabs;
				for (int J = 0; J < static_cast<int>(Definition.Nodes.size()); ++J)
				{
					const auto& Node = Definition.Nodes[J];
					if (Node.Parent != I)
						continue;
					if (Children.size() <= static_cast<size_t>(Node.VisualIndex))
						Children.resize(Node.VisualIndex + 1);
					Children[Node.VisualIndex] = TComponentRef<TControl>(ControlAt(J));
					if (Node.TabOrder >= 0)
						Tabs.emplace_back(Node.TabOrder, &WindowAt(J));
				}
				std::ranges::sort(Tabs, {}, &std::pair<int, TWinControl*>::first);
				for (const auto& [Tab, Window] : Tabs)
					Window->SetTabOrder(Tab);
				if (!Children.empty())
					WindowAt(I).ReorderControls(Children);
			}
		}

		void DesignSizes()
		{
			std::map<std::pair<int, int>, std::shared_ptr<TAnchorDesignLayout>> Parents;
			const auto Layout = [&](auto&& Self, int I, int Root) -> std::shared_ptr<TAnchorDesignLayout>
			{
				auto& Saved = Parents[{ I, Root }];
				if (Saved)
					return Saved;
				auto& Window = WindowAt(I);
				int P = Definition.Nodes[I].Parent;
				if (P >= 0 && I != Root && UsesParentDesignLayout(Window))
					return Saved = MakeAnchorDesignLayout(Window, {}, Self(Self, P, Root));
				const auto Geometry = Window.GetGeometry();
				std::optional<TLogicalSize> Size;
				if (const auto* F = std::get_if<TFormGeometry>(&Geometry))
					Size = F->ClientSize;
				else if (const auto* C = std::get_if<TChildGeometry>(&Geometry); C && C->Width && C->Height)
					Size = TLogicalSize{ *C->Width, *C->Height };
				if (Root >= 0 && Definition.Nodes[I].DesignWidth >= 0 && Definition.Nodes[I].DesignHeight >= 0)
					Size = TLogicalSize{ Definition.Nodes[I].DesignWidth, Definition.Nodes[I].DesignHeight };
				return Saved = MakeAnchorDesignLayout(Window, Size, {});
			};
			for (int I = 1; I < static_cast<int>(Definition.Nodes.size()); ++I)
			{
				if (Definition.Nodes[I].Parent < 0)
					continue;
				auto& C = ControlAt(I);
				if (C.GetParent() && C.GetAlign() == TAlign::None && C.GetAnchors() != (TAnchors::Left | TAnchors::Top))
					DesignAnchorParent(C, Layout(Layout, Definition.Nodes[I].Parent, Definition.Nodes[I].DesignRoot));
			}
		}

		void Bind()
		{
			if (Options.Mode.GetCreationMode() == TCreationMode::Design)
				return;
			Phase = TFormLoadPhase::Binding;
			std::map<int, std::unique_ptr<TFormHandlerResolver>> Resolvers;
			for (const auto& [Index, Adapter] : Adapters)
			{
				auto Handlers = Adapter->CreateHandlers(Object(Index));
				RequireFresh(Handlers && Handlers->GetReceiver().Get() == &Object(Index), "Invalid compiled form handler receiver.");
				Resolvers.emplace(Index, std::move(Handlers));
			}
			for (const auto& Expected : Definition.Events)
			{
				Current = Expected.Node;
				TCompiledFormInspection Inspection(*this, TCompiledFormInspection::TPhase::Bind);
				Inspection.Requested_ = Expected.Name;
				Builder.Inspect(Inspection, Current, Object(Current));
				const auto Found = Resolvers.find(Expected.Receiver);
				RequireFresh(Found != Resolvers.end() && Inspection.Slot_, "Cannot resolve compiled event or receiver.");
				Found->second->Bind(*Inspection.Slot_, Expected.Symbol);
			}
			Phase = TFormLoadPhase::Fields;
			for (const auto& [Index, Adapter] : Adapters)
			{
				Current = Index;
				const auto F = std::ranges::find(Definition.Frames, Index, &TCompiledFormFrame::Node);
				TFormLookup Lookup(
					*Storage, F == Definition.Frames.end() ? std::span<const TFormLocalId>{} : std::span<const TFormLocalId>(F->LocalIds));
				Adapter->BindFields(Object(Index), Lookup);
			}
		}

		void Verify()
		{
			std::vector<size_t> Children(Definition.Nodes.size()), VisualChildren(Definition.Nodes.size());
			for (int I = 0; I < static_cast<int>(Definition.Nodes.size()); ++I)
			{
				Current = I;
				const auto& Node = Definition.Nodes[I];
				auto& Value = Object(I);
				RequireFresh(Value.IsConstructionComplete() && Value.IsLoading() && Value.GetConstructionContext().Matches(Context) &&
						Value.GetName() == Node.Name,
					"Compiled component identity changed.");
				TComponent* Owner = Node.Owner < 0 ? nullptr : &Object(Node.Owner);
				RequireFresh(Value.GetOwner() == Owner && (!Owner || &Owner->GetComponent(Children[Node.Owner]++) == &Value),
					"Compiled component ownership changed.");
				if (Identities[I]->IsA(TControl::StaticIdentity()))
				{
					auto* C = static_cast<TControl*>(&Value);
					if (Node.Parent >= 0)
						++VisualChildren[Node.Parent];
					const auto* Parent = Node.Parent < 0 ? nullptr : &WindowAt(Node.Parent);
					RequireFresh(C->GetParent() == Parent && (!Parent || &Parent->GetControl(Node.VisualIndex) == C),
						"Compiled visual parent or z-order changed.");
				}
				if (Identities[I]->IsA(TWinControl::StaticIdentity()))
					RequireFresh(!static_cast<TWinControl&>(Value).HandleAllocated(), "Compiled form realized before publication.");
				TDispatchScope Reads(Context.GetUiContext());
				TCompiledFormInspection Inspection(*this, TCompiledFormInspection::TPhase::Verify);
				Builder.Inspect(Inspection, I, Value);
			}
			for (size_t I = 0; I < Children.size(); ++I)
			{
				auto& Item = Object(static_cast<int>(I));
				RequireFresh(Item.GetComponentCount() == Children[I], "Compiled form membership changed.");
				if (Identities[I]->IsA(TWinControl::StaticIdentity()))
					RequireFresh(static_cast<TWinControl&>(Item).GetControlCount() == VisualChildren[I], "Compiled form visual membership changed.");
			}
		}

		TLoadedForm Run()
		{
			std::vector<const TLoadedService*> Services;
			try
			{
				{
					TDispatchScope Work(Context.GetUiContext());
					if (Storage->Components && Storage->Components->Docking_)
						Storage->Components->Docking_->Install(Context.GetUiContext());
					if (Options.Mode.GetCreationMode() == TCreationMode::Runtime)
					{
						if (Options.RuntimeAdapter)
							Adapters.emplace(0, Options.RuntimeAdapter);
						if (Options.FrameAdapter)
							for (const auto& F : Definition.Frames)
								if (const auto* Adapter = Options.FrameAdapter(F.Path))
									Adapters.emplace(F.Node, Adapter);
					}
					TCompiledFormConstruction Construction(*this);
					Builder.Build(Construction);
					RequireFresh(Storage->Entries.size() == Definition.Nodes.size(), "Compiled form builder omitted components.");
					Order();
					DesignSizes();
					Bind();
				}
				Phase = TFormLoadPhase::Verification;
				{
					TDispatchScope Classes(Context.GetUiContext());
					for (int I = 0; I < static_cast<int>(Storage->Entries.size()); ++I)
						RequireFresh(&Object(I).GetClassIdentity() == Identities[I], "Compiled component class changed.");
				}
				Verify();
				Phase = TFormLoadPhase::Publication;
				const auto Publications = TFormPublication::Take(Context);
				for (auto& E : Storage->Entries)
				{
					const auto At = std::ranges::find(Publications, E.Reference.GetIdentity(), &TFormPublicationEntry::Identity);
					if (At != Publications.end())
						At->Participant->Prepare(*E.Reference.Get());
				}
				Services = TLoadedService::Take(Context);
				TModuleLinks::Publish(*Storage->Root);
				Coordinator.Commit();
			}
			catch (...)
			{
				if (Storage->Root && (!Storage->Entries.front().Reference || Storage->Root->GetOwner()))
					(void)Storage->Root.release();
				Coordinator.Abort();
				try
				{
					throw;
				}
				catch (const TFormLoadError&)
				{
					throw;
				}
				catch (...)
				{
					throw TFormLoadError({ Phase, Definition.Nodes[Current].Name, Definition.Nodes[Current].Id, std::current_exception() });
				}
			}
			for (auto* S : Services)
				S->Activate(*Storage->Root);
			return TLoadedForm(std::move(Storage));
		}
	};
}

namespace Dcl
{
	void TCompiledFormInspection::Reference(std::string_view Name, TComponentId Value)
	{
		if (Phase_ == TPhase::Fresh)
			Detail::RequireFresh(!Value, "Load factory prebound a persistent reference.");
		else if (Phase_ == TPhase::Verify)
		{
			auto& L = Loader_;
			const auto R = std::ranges::find_if(L.Definition.References,
				[&](const auto& E)
				{
					return E.Node == L.Current && E.Name == Name;
				});
			const auto Expected = R == L.Definition.References.end() ? L.Storage->Modules.Expected(L.Current, Name).GetIdentity()
																	 : L.Storage->Entries[R->Target].Reference.GetIdentity();
			if (Value != Expected)
				throw std::logic_error(
					"Compiled component reference changed: " + std::string(L.Definition.Nodes[L.Current].Name) + "." + std::string(Name));
		}
	}

	void TCompiledFormInspection::Event(std::string_view Name, TEventBase& Value)
	{
		auto& L = Loader_;
		if (Phase_ == TPhase::Fresh)
		{
			Detail::RequireFresh(Value.GetBindingKind() == TEventBindingKind::Empty, "Load factory prebound a registered event.");
			return;
		}
		if (Phase_ == TPhase::Bind)
		{
			if (Name == Requested_)
				Slot_ = &Value;
			return;
		}
		const auto End = L.Definition.Events.end();
		const auto E = std::ranges::find_if(L.Definition.Events,
			[&](const auto& Event)
			{
				return Event.Node == L.Current && Event.Name == Name;
			});
		if (E == End || L.Options.Mode.GetCreationMode() == TCreationMode::Design)
			Detail::RequireFresh(Value.GetBindingKind() == TEventBindingKind::Empty, "Unexpected compiled form event binding.");
		else
			Detail::RequireFresh(Value.GetBindingKind() == TEventBindingKind::Named && Value.GetSymbol() == E->Symbol &&
					Value.GetReceiver().Get() == &L.Object(E->Receiver),
				"Compiled event binding changed.");
	}

	const TCompiledFormProperty* TCompiledFormInspection::Expected(std::string_view Name) const
	{
		const auto Properties = Loader_.Definition.Properties;
		const auto It = std::ranges::find_if(Properties,
			[&](const auto& Item)
			{
				return Item.Node == Loader_.Current && Item.Name == Name;
			});
		return It == Properties.end() ? nullptr : &*It;
	}

	void TCompiledFormInspection::Require(bool Matches, std::string_view Name) const
	{
		if (!Matches)
			throw std::logic_error(
				"Compiled property changed: " + std::string(Loader_.Definition.Nodes[Loader_.Current].Name) + "." + std::string(Name));
	}

	void TCompiledFormInspection::Number(std::string_view Name, std::int64_t Value, std::int64_t Default)
	{
		const auto* E = Expected(Name);
		const auto Target = Name == "TabOrder" ? Loader_.Definition.Nodes[Loader_.Current].TabOrder : E ? E->Number : Default;
		Require(Value == Target, Name);
	}

	void TCompiledFormInspection::Text(std::string_view Name, std::string_view Value, std::string_view Default)
	{
		const auto* E = Expected(Name);
		const std::string_view Target = !E                 ? Default
			: E->Kind == TCompiledLiteralKind::Constructed ? std::string_view(std::get<std::string>(Loader_.ConstructedValues.at(E->Number)))
														   : std::string_view(E->Narrow, E->Length);
		Require(Value == Target, Name);
	}

	void TCompiledFormInspection::Text(std::string_view Name, std::wstring_view Value, std::wstring_view Default)
	{
		const auto* E = Expected(Name);
		const std::wstring_view Target = !E                ? Default
			: E->Kind == TCompiledLiteralKind::Constructed ? std::wstring_view(std::get<std::wstring>(Loader_.ConstructedValues.at(E->Number)))
														   : std::wstring_view(E->Wide, E->Length);
		Require(Value == Target, Name);
	}

	void TCompiledFormInspection::Property(std::string_view Name, const TPropertyValue& Value, const TPropertyValue& Default)
	{
		const auto* E = Expected(Name);
		Require(Detail::EqualPersistentValue(Value, E ? Loader_.ConstructedValues.at(E->Number) : Default), Name);
	}

	TLoadedForm TCompiledFormBuilder::Load(TUiContext& Ui, const TCompiledFormDefinition& Definition, const TCompiledFormLoadOptions& Options,
		std::shared_ptr<const TFormComponentSet> Components) const
	{
		if (Definition.Nodes.empty())
			throw std::invalid_argument("Compiled form requires a root.");
		return Detail::TCompiledFormLoader(Ui, Definition, Options, *this, std::move(Components)).Run();
	}

	const TConstructionContext& TCompiledFormConstruction::Context() const noexcept
	{
		return Loader_.Context;
	}

	TComponent& TCompiledFormConstruction::Add(TComponentPtr<TComponent> Object, const TClassIdentity& Type, const std::type_info& Exact)
	{
		Loader_.Add(std::move(Object), Type, Exact);
		return Loader_.Object(Loader_.Current);
	}

	TComponent& TCompiledFormConstruction::Component(int Index) const
	{
		return Loader_.Object(Index);
	}

	const TPropertyValue& TCompiledFormConstruction::Expect(std::size_t Index, TPropertyValue Value)
	{
		auto& Expected = Loader_.ConstructedValues.at(Index);
		Expected = std::move(Value);
		return Expected;
	}

	void TCompiledFormConstruction::Adopt(int Index)
	{
		Loader_.Object(Loader_.Definition.Nodes[Index].Owner).Adopt(std::move(Loader_.Pending.at(Index)));
		Loader_.Object(Index).SetName(Loader_.Definition.Nodes[Index].Name);
	}

	void TCompiledFormConstruction::UseModules(std::initializer_list<std::string_view> Names, std::initializer_list<TModuleReference> References)
	{
		auto& S = *Loader_.Storage;
		S.Modules.Resolve(S, Names, References);
	}

	void TCompiledFormConstruction::BindModule(std::size_t Index, void (*Set)(TComponent&, TComponent&))
	{
		auto& S = *Loader_.Storage;
		S.Modules.Bind(S, Index, Set);
	}

	void TCompiledFormConstruction::AttachParents()
	{
		Loader_.Parents();
	}

	const TFormRuntimeAdapter* TCompiledFormConstruction::NextRootAdapter() const noexcept
	{
		const auto It = Loader_.Adapters.find(static_cast<int>(Loader_.Storage->Entries.size()));
		return It == Loader_.Adapters.end() ? nullptr : It->second;
	}
}
