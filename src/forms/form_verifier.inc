// Shared complete graph verification; construction and retained origins differ explicitly.
class TFormGraphVerifier
{
public:
	using TPosition = void (*)(void*, std::size_t, std::string_view, std::string_view);

	TFormGraphVerifier(TLoadedFormStorage& Storage, TCreationMode Mode, bool Retained, void* Receiver, TPosition Position)
		: Storage_(Storage)
		, Mode_(Mode)
		, Retained_(Retained)
		, Receiver_(Receiver)
		, Position_(Position)
	{
	}

private:
	TLoadedFormStorage& Storage_;
	TCreationMode Mode_;
	bool Retained_;
	void* Receiver_;
	TPosition Position_;

	void At(std::size_t Index, TFormLoadPhase)
	{
		Position_(Receiver_, Index, {}, {});
	}

	void FieldPath(std::size_t Index, std::string_view Field, std::string_view Name = {})
	{
		Position_(Receiver_, Index, Field, Name);
	}

	TComponent& Object(std::size_t Index) const
	{
		auto* Value = Storage_.Entries[Index].Reference.Get();
		Require(Value != nullptr, "Candidate component was disposed.");
		return *Value;
	}

	TComponent& ById(std::string_view Id) const
	{
		return Object(Storage_.Index.at(Id));
	}

public:
	void VerifyClasses(const TConstructionContext& Construction)
	{
		const auto& Nodes = Storage_.Source->GetData().Nodes;
		for (std::size_t Index = 0; Index < Nodes.size(); ++Index)
		{
			At(Index, TFormLoadPhase::Verification);
			auto& Value = Object(Index);
			const auto Lifetime = Storage_.Entries[Index].Reference;
			const auto* Actual = &Value.GetClassIdentity();
			if (Retained_)
			{
				const auto* Binding = Storage_.Components->FindObject(Value);
				Require(Binding && Binding->Type == Storage_.Entries[Index].Type && Value.GetMode() == TCreationMode::Design,
					"Retained class registration or Design mode changed.");
				if (Index == 0)
					Require(*Storage_.RootType == *Binding->CppIdentity, "Retained root C++ type changed.");
			}
			Require(Lifetime.Get() != nullptr, "Candidate disposed during class verification.");
			Require(Actual == &Storage_.Entries[Index].Type->GetIdentity() && Value.IsConstructionComplete() &&
					Value.GetConstructionContext().Matches(Construction) && (Retained_ ? !Value.IsLoading() : Value.IsLoading()),
				"Candidate class or construction identity changed.");
		}
	}

	void Verify(const TConstructionContext& Construction)
	{
		const auto& Nodes = Storage_.Source->GetData().Nodes;
		for (std::size_t Index = 0; Index < Nodes.size(); ++Index)
		{
			At(Index, TFormLoadPhase::Verification);
			auto& Value = Object(Index);
			const auto Lifetime = Storage_.Entries[Index].Reference;
			Require(Value.IsConstructionComplete() && Value.GetConstructionContext().Matches(Construction) &&
					(Retained_ ? !Value.IsLoading() : Value.IsLoading()),
				"Candidate construction identity changed during callback cleanup.");
			const auto Owner = Index == 0 ? nullptr : &Object(Storage_.Entries[Index].Owner);
			Require(Value.GetOwner() == Owner && Value.GetName() == Nodes[Index].Name, "Adapter changed candidate ownership or name.");
			Require(Value.GetComponentCount() == Nodes[Index].Components.size(), "Candidate ownership membership changed.");
			for (std::size_t Child = 0; Child < Nodes[Index].Components.size(); ++Child)
			{
				Require(&Value.GetComponent(Child) == &ById(Nodes[Index].Components[Child]), "Candidate owning order changed.");
			}
			const auto& Identity = Value.GetClassIdentity();
			if (Identity.IsA(TControl::StaticIdentity()))
			{
				const auto* Parent = Nodes[Index].Parent.Id ? &CandidateWindow(Storage_, *Nodes[Index].Parent.Id) : nullptr;
				Require(static_cast<TControl&>(Value).GetParent() == Parent, "Candidate Parent changed.");
			}
			if (!Retained_ && Identity.IsA(TWinControl::StaticIdentity()))
				Require(!static_cast<TWinControl&>(Value).HandleAllocated(), "Candidate created native handles before publication.");
			for (const auto& Property : Nodes[Index].Properties)
			{
				FieldPath(Index, "properties", Property.Name);
				const auto* Descriptor = Storage_.Entries[Index].PropertyType->FindProperty(Property.Name);
				if (const auto* Ref = std::get_if<TDocumentReference>(&Property.Value))
				{
					const auto Expected = Ref->Id ? TComponentRef<TComponent>(ById(*Ref->Id)) : Storage_.Modules.Expected(Index, Property.Name);
					Require(EqualPersistentValue(Descriptor->Get(Value), Expected), "Candidate reference property changed.");
				}
				else
				{
					const auto Expected = ResolveFormValue(Property.Value, *Descriptor,
						[&](const auto& Id)
						{
							return TComponentRef<TWinControl>(CandidateWindow(Storage_, Id));
						});
					Require(EqualPersistentValue(Descriptor->Get(Value), Expected), "Adapter changed a persistent value.");
				}
				Require(Lifetime.Get() != nullptr, "Candidate disposed during property verification.");
			}
			for (auto* Type = Storage_.Entries[Index].Type; Type; Type = Type->GetBase())
			{
				for (const auto& Descriptor : Type->GetDeclaredEvents())
				{
					FieldPath(Index, "events", Descriptor.GetName());
					auto& Event = Descriptor.Get(Value);
					const auto Found = std::find_if(Nodes[Index].Events.begin(), Nodes[Index].Events.end(),
						[&](const auto& Entry)
						{
							return Entry.Name == Descriptor.GetName();
						});
					if (Mode_ == TCreationMode::Design || Found == Nodes[Index].Events.end())
					{
						Require(Event.GetBindingKind() == TEventBindingKind::Empty, "Unexpected event binding.");
					}
					else
					{
						Require(Event.GetBindingKind() == TEventBindingKind::Named && Event.GetSymbol() == Found->Symbol &&
								Event.GetReceiver().Get() == (Found->ReceiverId.empty() ? &Object(0) : &ById(Found->ReceiverId)),
							"Candidate named event membership changed.");
					}
				}
			}
		}
		for (const auto& Order : Storage_.Source->GetData().ZOrder)
		{
			const auto Index = Storage_.Index.at(Order.Container);
			At(Index, TFormLoadPhase::Verification);
			auto& Container = Detail::DescriptorReceiver<TWinControl>(Object(Index));
			Require(Container.GetControlCount() == Order.Children.size(), "Candidate visual membership changed.");
			for (std::size_t Child = 0; Child < Order.Children.size(); ++Child)
			{
				Require(&Container.GetControl(Child) == &ById(Order.Children[Child]), "Candidate visual order changed.");
			}
		}
	}
};
