TPreparedPropertyWrite::~TPreparedPropertyWrite() = default;

struct TPreparedPropertyEdit::TStorage
{
	TComponentRef<TComponent> Target;
	const TClassIdentity* ReceiverType;
	std::vector<const TPropertyDescriptor*> Properties;
	std::vector<TPropertyValue> Before, After;
	bool Changes = false, Attempted = false, Published = false;
	std::unique_ptr<TPreparedPropertyWrite> Operation;

	static bool Equal(const TPropertyValue& A, const TPropertyValue& B)
	{
		if (A.index() != B.index())
			return false;
		if (const auto* Ref = std::get_if<TComponentRef<TComponent>>(&A))
		{
			const auto& Other = std::get<TComponentRef<TComponent>>(B);
			return Ref->GetIdentity() == Other.GetIdentity() && !Ref->Lifetime_.owner_before(Other.Lifetime_) &&
				!Other.Lifetime_.owner_before(Ref->Lifetime_);
		}
		return EqualChoice(A, B);
	}

	bool Current() const
	{
		if (!Target || &Target.Get()->GetClassIdentity() != ReceiverType)
			return false;
		for (std::size_t I = 0; I < Properties.size(); ++I)
		{
			auto* Component = Target.Get();
			if (!Component || !Equal(Properties[I]->Get(*Component), Before[I]))
				return false;
		}
		return Target && (!Operation || Operation->IsCurrent());
	}
};

TPreparedPropertyEdit::TPreparedPropertyEdit(std::unique_ptr<TStorage> Data)
	: Storage_(std::move(Data))
{
}

TPreparedPropertyEdit::~TPreparedPropertyEdit() = default;
TPreparedPropertyEdit::TPreparedPropertyEdit(TPreparedPropertyEdit&&) noexcept = default;
TPreparedPropertyEdit& TPreparedPropertyEdit::operator=(TPreparedPropertyEdit&&) noexcept = default;

bool TPreparedPropertyEdit::HasChanges() const noexcept
{
	return Storage_ && Storage_->Changes;
}

bool TPreparedPropertyEdit::WasPublished() const noexcept
{
	return Storage_ && Storage_->Published;
}

bool TPreparedPropertyEdit::IsCurrent() const
{
	if (!Storage_ || Storage_->Attempted || !Storage_->Target)
		return false;
	TDispatchScope Dispatch(Storage_->Target.Get()->GetContext());
	return Storage_->Current();
}

void TPreparedPropertyEdit::Apply()
{
	(void)ApplyGuarded({});
}

bool TPreparedPropertyEdit::ApplyGuarded(const std::function<bool()>& Current)
{
	if (!Storage_ || Storage_->Attempted)
		throw std::logic_error("Prepared property edit is no longer usable.");
	auto& Data = *Storage_;
	Data.Attempted = true;
	if (!Data.Target)
		throw std::logic_error("Prepared property edit target expired.");
	TDispatchScope Dispatch(Data.Target.Get()->GetContext());
	if (!Data.Current())
		throw std::logic_error("Prepared property edit was superseded.");
	if (!Data.Changes)
		return true;
	for (std::size_t I = 0; I < Data.Properties.size(); ++I)
	{
		if (!Data.Target)
			throw std::logic_error("Prepared property edit target expired.");
		Data.Properties[I]->ValidateAssignment(*Data.Target.Get(), Data.After[I]);
	}
	if (!Data.Current())
		throw std::logic_error("Prepared property edit was superseded.");
	if (Current && !Current())
		return false;
	Detail::TAccessiblePublicationBatch Accessibility(Data.Target.Get()->GetContext());
	Data.Operation->Publish();
	Data.Published = true;
	Data.Operation->Complete();
	return true;
}

TPreparedPropertyEdit TClassDescriptor::PrepareEdit(TComponent& Target, std::span<const TPropertyAssignment> Patch) const
{
	return PrepareEditCore(Target, Patch, false);
}

TPropertyEditPreparation TClassDescriptor::TryPrepareEdit(TComponent& Target, std::span<const TPropertyAssignment> Patch) const
{
	try
	{
		return { PrepareEditCore(Target, Patch, true), {} };
	}
	catch (TValidationRefused& Refusal)
	{
		return { {}, std::move(Refusal.Result) };
	}
}

TPreparedPropertyEdit TClassDescriptor::PrepareEditCore(
	TComponent& Target, std::span<const TPropertyAssignment> Patch, bool Classify, bool RetainedDesign) const
{
	TDispatchScope Dispatch(Target.GetContext());
	const TComponentRef<TComponent> Ref(Target);
	if (RetainedDesign)
	{
		if (Target.GetMode() != TCreationMode::Design || !Target.IsConstructionComplete() || Target.IsLoading())
			throw std::logic_error("Retained property edits require a completed Design receiver.");
	}
	else if (!Target.IsApplicationReady())
		throw std::logic_error("Prepared property edits require an application-ready Runtime receiver.");
	const auto& Actual = Target.GetClassIdentity();
	const auto& Receiver = *this;
	if (!Actual.IsA(GetIdentity()))
		throw std::invalid_argument("Prepared edit requires a compatible class.");
	if (Patch.empty())
		throw std::invalid_argument("Prepared edit requires a property patch.");
	const TPropertyGroupDescriptor* Group = nullptr;
	const TPropertyDescriptor* Single = nullptr;
	for (std::size_t I = 0; I < Patch.size(); ++I)
	{
		const auto* Property = Receiver.FindProperty(Patch[I].Name);
		if (!Property || Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
			throw std::invalid_argument("Prepared edit requires writable persistent properties.");
		for (std::size_t J = 0; J < I; ++J)
			if (Patch[J].Name == Patch[I].Name)
				throw std::invalid_argument("Duplicate edit property.");
		const TPropertyGroupDescriptor* Found = nullptr;
		for (const auto* Candidate : Receiver.EffectiveGroups_)
			if (std::find(Candidate->GetMembers().begin(), Candidate->GetMembers().end(), Patch[I].Name) != Candidate->GetMembers().end())
				Found = Candidate;
		if (!I)
		{
			Group = Found;
			Single = Property;
		}
		else if (!Group || Found != Group)
			throw std::invalid_argument("Prepared edit must target one property or one effective group.");
	}
	const auto Prepare = Group ? Group->WritePreparer_ : Single->WritePreparer_;
	if (!Prepare)
		throw std::logic_error("Property has no prepared write provider.");
	std::vector<TPropertyAssignment> Current;
	Current.reserve(Receiver.EffectiveProperties_.size());
	for (const auto* Property : Receiver.EffectiveProperties_)
		if (Property->GetRole() == TPropertyRole::PersistentValue)
		{
			if (!Ref)
				throw std::logic_error("Property edit target retired during capture.");
			Current.emplace_back(Property->GetName(), Property->Get(Target));
		}
	const auto Before = Receiver.PreparePersistentValuesCore(Current, Classify);
	const auto Candidate = Receiver.PreparePersistentPatchValuesCore(Before, Patch, Classify);
	if (!Ref)
		throw std::logic_error("Property edit target retired during preparation.");
	auto Data = std::make_unique<TPreparedPropertyEdit::TStorage>();
	Data->Target = Ref;
	Data->ReceiverType = &Actual;
	const auto Add = [&](std::string_view Name)
	{
		Data->Properties.push_back(Receiver.FindProperty(Name));
		Data->Before.push_back(Before.Get(Name));
		Data->After.push_back(Candidate.Get(Name));
		Data->Changes = Data->Changes || !TPreparedPropertyEdit::TStorage::Equal(Data->Before.back(), Data->After.back());
	};
	if (Group)
		for (const auto& Name : Group->GetMembers())
			Add(Name);
	else
		Add(Single->GetName());
	if (!Data->Current())
		throw std::logic_error("Property edit target changed during preparation.");
	if (Data->Changes)
	{
		for (std::size_t I = 0; I < Data->Properties.size(); ++I)
			Data->Properties[I]->ValidateAssignment(Target, Data->After[I]);
		Data->Operation = Prepare(Target, Data->Before, Data->After);
		if (!Data->Operation)
			throw std::logic_error("Prepared write provider returned no operation.");
		if (!Data->Current())
			throw std::logic_error("Property write preparation was superseded.");
	}
	return TPreparedPropertyEdit(std::move(Data));
}

void Detail::TPreparedEditAccess::CheckDesign(const TDesignEditAdmission& Admission, TComponent& Target)
{
	if (!Admission.Root_ || Target.GetMode() != TCreationMode::Design || !Target.IsConstructionComplete() || Target.IsLoading() ||
		!Target.GetConstructionContext().Matches(Admission.Construction_))
		throw std::logic_error("Retained edit admission expired.");
	auto* Owner = &Target;
	while (Owner && Owner != Admission.Root_.Get())
		Owner = Owner->GetOwner();
	if (!Owner)
		throw std::logic_error("Retained edit receiver left its published root.");
}

TPreparedPropertyEdit Detail::TPreparedEditAccess::PrepareDesign(
	const TDesignEditAdmission& Admission, const TClassDescriptor& Type, TComponent& Target, std::span<const TPropertyAssignment> Patch)
{
	CheckDesign(Admission, Target);
	return Type.PrepareEditCore(Target, Patch, false, true);
}

Detail::TPreparedDesignName Detail::TPreparedEditAccess::PrepareName(const TDesignEditAdmission& Admission, TComponent& Target, std::string_view Name)
{
	CheckDesign(Admission, Target);
	Target.CheckMutable();
	TComponent::ValidateName(Name);
	if (Target.Owner_)
		Target.Owner_->ValidateSiblingName(Target, Name);
	return { TComponentRef<TComponent>(Target), Target.Owner_ ? TComponentRef<TComponent>(*Target.Owner_) : TComponentRef<TComponent>{},
		std::string(Target.GetName()), std::string(Name) };
}

void Detail::TPreparedEditAccess::ApplyName(TPreparedDesignName& Name, const std::function<bool()>& Current)
{
	auto* Target = Name.Target.Get();
	if (!Target || Target->GetOwner() != Name.Owner.Get() || Target->GetName() != Name.Before)
		throw std::logic_error("Prepared Design name was superseded.");
	TDispatchScope Dispatch(Target->GetContext());
	Target->CheckMutable();
	if (Target->Owner_)
		Target->Owner_->ValidateSiblingName(*Target, Name.After);
	if (!Current())
		throw std::logic_error("Retained Design rename was superseded.");
	Target->Name_.swap(Name.After);
}
