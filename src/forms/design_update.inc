namespace
{
	struct TDesignWriteSpec
	{
		std::size_t Node;
		const TPropertyGroupDescriptor* Group;
		const TPropertyDescriptor* Property;
	};

	const TFormProperty& DesignProperty(const TFormNode& Node, std::string_view Name)
	{
		const auto At = std::find_if(Node.Properties.begin(), Node.Properties.end(),
			[&](const auto& P)
			{
				return P.Name == Name;
			});
		Require(At != Node.Properties.end(), "Normalized Design property is absent.");
		return *At;
	}

	TPropertyValue DesignValue(
		std::size_t Index, const TFormProperty& Property, const TPropertyDescriptor& Descriptor, const TLoadedFormStorage& After)
	{
		if (const auto* Ref = std::get_if<TDocumentReference>(&Property.Value))
			return Ref->Id ? After.Entries[After.Index.at(*Ref->Id)].Reference : After.Modules.Expected(Index, Property.Name);
		return ResolveFormValue(Property.Value, Descriptor,
			[&](const auto& Id)
			{
				return TComponentRef<TWinControl>(CandidateWindow(After, Id));
			});
	}

	bool DesignSameName(std::string_view A, std::string_view B)
	{
		if (A.size() != B.size())
			return false;
		const auto Fold = [](char C)
		{
			return C >= 'A' && C <= 'Z' ? static_cast<char>(C - 'A' + 'a') : C;
		};
		for (std::size_t I = 0; I < A.size(); ++I)
			if (Fold(A[I]) != Fold(B[I]))
				return false;
		return true;
	}
}

struct TPreparedDesignFormUpdate::TStorage
{
	TDesignUpdateReason Reason = TDesignUpdateReason::Unavailable;
	TLoadedForm* Slot = nullptr;
	TLoadedFormStorage* InstalledStorage = nullptr;
	std::unique_ptr<TLoadedFormStorage> Before, After;
	std::unique_ptr<TDesignViewUpdate> View;
	std::vector<TDesignWriteSpec> Specs;
	std::vector<std::size_t> OwnerOrder;
	std::function<bool()> SourceCurrent;
	std::optional<TConstructionContext> Construction;
	TDesignSurface* Surface = nullptr;
	std::string Path = "/root", Id, Provider;
	std::size_t AppliedGroups = 0, DeferredGroups = 0, RetryPasses = 0;
	bool Attempted = false, Applied = false;

	~TStorage()
	{
		// Callback cleanup can retire the root or transfer its ownership.
		// A stale owning alias must not delete it a second time.
		if (Before && Before->Root && (!Before->Entries.front().Reference || Before->Root->GetOwner()))
			(void)Before->Root.release();
		if (After && After->Root && (!After->Entries.front().Reference || After->Root->GetOwner()))
			(void)After->Root.release();
	}

	bool Current() const
	{
		// The slot may live in a shell which the callback just destroyed.
		return SourceCurrent() && TFormGraphLoader::StorageMatches(*Slot, InstalledStorage) && View && View->IsCurrent();
	}

	void RequireCurrent() const
	{
		if (!Current())
			throw std::logic_error("Retained form publication lease changed.");
	}

	static void Position(void* Receiver, std::size_t Index, std::string_view Field, std::string_view Name)
	{
		auto& S = *static_cast<TStorage*>(Receiver);
		const auto& Data = S.After ? *S.After : *S.Before;
		S.Path = Data.Entries[Index].Path;
		S.Id = Data.Source->GetData().Nodes[Index].Id;
		if (!Field.empty())
			S.Path = KeyPath(S.Path, Field, Name);
	}

	void Verify(TLoadedFormStorage& Data)
	{
		TFormGraphVerifier Verifier(Data, TCreationMode::Design, true, this, Position);
		{
			TDispatchScope Validation(Data.Entries.front().Reference.Get()->GetContext());
			Verifier.VerifyClasses(*Construction);
		}
		RequireCurrent();
		Verifier.Verify(*Construction);
		RequireCurrent();
	}
};

TPreparedDesignFormUpdate TFormGraphLoader::PrepareRetained(TLoadedForm& Form, const TFormDocument& Document,
	std::shared_ptr<const TFormComponentSet> Components, TDesignSurface& Surface, const std::function<bool()>& Current)
{
	auto Data = std::make_unique<TPreparedDesignFormUpdate::TStorage>();
	const auto Reject = [&](TDesignUpdateReason Reason)
	{
		Data->Reason = Reason;
		return TPreparedDesignFormUpdate(std::move(Data));
	};
	if (!Current())
		return Reject(TDesignUpdateReason::Stale);
	auto* Published = Form.Storage_.get();
	if (!Published || !Published->Source)
		return Reject(TDesignUpdateReason::Unavailable);
	const auto BeforeDocument = *Published->Source;
	const auto PublishedComponents = Published->Components;
	if (Components != PublishedComponents)
		return Reject(TDesignUpdateReason::Provider);
	const auto AfterDocument = NormalizeForm(Document, Components->GetCatalog());
	if (!Current() || Form.Storage_.get() != Published)
		return Reject(TDesignUpdateReason::Stale);
	const auto& Old = BeforeDocument.GetData();
	const auto& Next = AfterDocument.GetData();
	if (Old.Version != Next.Version || Old.Modules != Next.Modules)
		return Reject(TDesignUpdateReason::Document);
	if (Old.Root != Next.Root || Old.Nodes.size() != Next.Nodes.size() || Old.ZOrder != Next.ZOrder)
		return Reject(TDesignUpdateReason::Topology);
	if (!DesignNativeOriginCurrent(Published->NativeOrigin, Surface))
		return Reject(TDesignUpdateReason::Stale);
	for (std::size_t I = 0; I < Old.Nodes.size(); ++I)
	{
		const auto& A = Old.Nodes[I];
		const auto& B = Next.Nodes[I];
		if (A.Opaque || B.Opaque)
			return Reject(TDesignUpdateReason::Opaque);
		if (A.Id != B.Id || A.Class != B.Class || A.Components != B.Components || A.Parent != B.Parent || A.HasParent != B.HasParent)
			return Reject(TDesignUpdateReason::Topology);
		const auto* Type = Published->Entries[I].PropertyType;
		if (A.Name != B.Name)
			for (std::size_t J = 0; J < Old.Nodes.size(); ++J)
				if (J != I && Published->Entries[J].Owner == Published->Entries[I].Owner && DesignSameName(Old.Nodes[J].Name, B.Name))
					return Reject(TDesignUpdateReason::Namespace);
		// Classify the complete envelope before taking ownership or preparing a write.
		for (const auto& P : B.Properties)
			if (DesignProperty(A, P.Name).Value != P.Value)
			{
				const auto* Descriptor = Type->FindProperty(P.Name);
				Require(Descriptor != nullptr, "Normalized Design property has no descriptor.");
				// A changed module link must be installed with its target in the load domain.
				if (const auto* Ref = std::get_if<TDocumentReference>(&P.Value);
					Ref && (!Ref->Module.empty() || !std::get<TDocumentReference>(DesignProperty(A, P.Name).Value).Module.empty()))
					return Reject(TDesignUpdateReason::Topology);
				if ((P.Name == "TabOrder" && Type->IsA(TWinControl::StaticIdentity())) || IsLogicalTopology(*Type, *Descriptor))
					return Reject(TDesignUpdateReason::Topology);
				const TPropertyGroupDescriptor* Group = nullptr;
				for (const auto* G : Type->GetEffectiveGroups())
					if (std::find(G->GetMembers().begin(), G->GetMembers().end(), P.Name) != G->GetMembers().end())
						Group = G;
				Data->Provider = std::string(Type->GetName()) + "." + std::string(Group ? Group->GetName() : P.Name);
				if (Group ? !Group->HasPreparedWrite() : !Descriptor->HasPreparedWrite())
					return Reject(TDesignUpdateReason::MissingProvider);
			}
	}
	const auto Append = [&](auto&& Self, std::size_t I) -> void
	{
		Data->OwnerOrder.push_back(I);
		const auto& A = Old.Nodes[I];
		const auto& B = Next.Nodes[I];
		const auto* Type = Published->Entries[I].PropertyType;
		for (const auto* Group : Type->GetEffectiveGroups())
			if (std::any_of(Group->GetMembers().begin(), Group->GetMembers().end(),
					[&](const auto& Name)
					{
						return DesignProperty(A, Name).Value != DesignProperty(B, Name).Value;
					}))
				Data->Specs.push_back({ I, Group, nullptr });
		for (const auto* Property : Type->GetEffectiveProperties())
		{
			if (Property->GetRole() != TPropertyRole::PersistentValue ||
				DesignProperty(A, Property->GetName()).Value == DesignProperty(B, Property->GetName()).Value)
				continue;
			if (std::any_of(Type->GetEffectiveGroups().begin(), Type->GetEffectiveGroups().end(),
					[&](const auto* G)
					{
						return std::find(G->GetMembers().begin(), G->GetMembers().end(), Property->GetName()) != G->GetMembers().end();
					}))
				continue;
			Data->Specs.push_back({ I, nullptr, Property });
		}
		for (const auto& Child : B.Components)
			Self(Self, Published->Index.at(Child));
	};
	Append(Append, Published->Index.at(Next.Root));
	Data->Provider.clear();
	Data->SourceCurrent = Current;
	Data->Slot = &Form;
	Data->Surface = &Surface;
	Data->After = std::make_unique<TLoadedFormStorage>(AfterDocument);
	Data->After->Components = PublishedComponents;
	Data->After->RootType = Published->RootType;
	Data->After->Entries = Published->Entries;
	Data->After->Modules = Published->Modules;
	if (!Current() || Form.Storage_.get() != Published)
		return Reject(TDesignUpdateReason::Stale);
	auto& Root = Form.GetRoot();
	Data->Before = std::move(Form.Storage_);
	Data->Construction.emplace(Data->Before->Entries.front().Reference.Get()->GetConstructionContext());
	Data->View = std::make_unique<TDesignViewUpdate>(Surface, Root);
	Data->RequireCurrent();
	try
	{
		Data->Verify(*Data->Before);
	}
	catch (const std::bad_alloc&)
	{
		throw;
	}
	catch (...)
	{
		if (!Data->Current())
			return Reject(TDesignUpdateReason::Stale);
		std::throw_with_nested(std::logic_error(
			"Retained Before verification failed at " + Data->Path + " (component " + Data->Id + ", provider " + Data->Provider + ")."));
	}
	Data->Reason = TDesignUpdateReason::None;
	return TPreparedDesignFormUpdate(std::move(Data));
}

TPreparedDesignFormUpdate::TPreparedDesignFormUpdate(std::unique_ptr<TStorage> Storage)
	: Storage_(std::move(Storage))
{
}

TPreparedDesignFormUpdate::~TPreparedDesignFormUpdate() = default;
TPreparedDesignFormUpdate::TPreparedDesignFormUpdate(TPreparedDesignFormUpdate&&) noexcept = default;
TPreparedDesignFormUpdate& TPreparedDesignFormUpdate::operator=(TPreparedDesignFormUpdate&&) noexcept = default;

TDesignUpdateReason TPreparedDesignFormUpdate::GetReason() const noexcept
{
	return Storage_->Reason;
}

std::string_view TPreparedDesignFormUpdate::GetProvider() const noexcept
{
	return Storage_->Provider;
}

std::size_t TPreparedDesignFormUpdate::GetAppliedGroups() const noexcept
{
	return Storage_->AppliedGroups;
}

std::size_t TPreparedDesignFormUpdate::GetDeferredGroups() const noexcept
{
	return Storage_->DeferredGroups;
}

std::size_t TPreparedDesignFormUpdate::GetRetryPasses() const noexcept
{
	return Storage_->RetryPasses;
}

bool TPreparedDesignFormUpdate::IsCurrent() const
{
	return Storage_ && Storage_->Reason == TDesignUpdateReason::None && Storage_->Current();
}

bool TPreparedDesignFormUpdate::Apply()
{
	auto& Data = *Storage_;
	if (Data.Reason != TDesignUpdateReason::None || Data.Attempted)
		throw std::logic_error("Retained Design update is not applicable.");
	Data.RequireCurrent();
	Data.Attempted = true;
	const TDesignEditAdmission Admission(*Data.Before->Root);
	const auto ProviderName = [&](const TDesignWriteSpec& Spec)
	{
		return std::string(Data.After->Entries[Spec.Node].Type->GetName()) + "." +
			std::string(Spec.Group ? Spec.Group->GetName() : Spec.Property->GetName());
	};
	enum class TAttempt
	{
		Applied,
		Deferred,
		Ended
	};
	const auto Attempt = [&](const TDesignWriteSpec& Spec) -> TAttempt
	{
		auto& Entry = Data.After->Entries[Spec.Node];
		const auto& Node = Data.After->Source->GetData().Nodes[Spec.Node];
		Data.RequireCurrent();
		Data.Provider = ProviderName(Spec);
		std::vector<TPropertyAssignment> Patch;
		const auto Add = [&](std::string_view Name)
		{
			Patch.emplace_back(Name, DesignValue(Spec.Node, DesignProperty(Node, Name), *Entry.PropertyType->FindProperty(Name), *Data.After));
		};
		if (Spec.Group)
			for (const auto& Name : Spec.Group->GetMembers())
				Add(Name);
		else
			Add(Spec.Property->GetName());
		std::optional<TPreparedPropertyEdit> Edit;
		try
		{
			auto* Target = Entry.Reference.Get();
			if (!Target)
				throw std::logic_error("Retained write receiver expired.");
			Edit.emplace(TPreparedEditAccess::PrepareDesign(Admission, *Entry.PropertyType, *Target, Patch));
			Data.RequireCurrent();
		}
		// Live validation can depend on a later group of the same envelope, such as a
		// source count that a client index needs. Nothing is published before it.
		catch (const std::invalid_argument&)
		{
			return TAttempt::Deferred;
		}
		catch (const std::out_of_range&)
		{
			return TAttempt::Deferred;
		}
		catch (...)
		{
			Data.Reason = TDesignUpdateReason::InPlaceRefused;
			return TAttempt::Ended;
		}
		try
		{
			if (!TPreparedEditAccess::Apply(*Edit,
					[&]
					{
						return Data.Current();
					}))
			{
				Data.Reason = TDesignUpdateReason::InPlaceRefused;
				return TAttempt::Ended;
			}
			++Data.AppliedGroups;
			Data.RequireCurrent();
		}
		catch (...)
		{
			Data.Reason = TDesignUpdateReason::InPlaceCallbackFailure;
			return TAttempt::Ended;
		}
		return TAttempt::Applied;
	};
	std::vector<const TDesignWriteSpec*> Deferred;
	const auto Run = [&](const TDesignWriteSpec& Spec, std::vector<const TDesignWriteSpec*>& Next)
	{
		const auto Result = Attempt(Spec);
		if (Result == TAttempt::Deferred)
			Next.push_back(&Spec);
		return Result != TAttempt::Ended;
	};
	for (const auto I : Data.OwnerOrder)
	{
		auto& Entry = Data.After->Entries[I];
		const auto& Node = Data.After->Source->GetData().Nodes[I];
		const auto& Old = Data.Before->Source->GetData().Nodes[I];
		if (Old.Name != Node.Name)
		{
			Data.Provider = std::string(Entry.Type->GetName()) + ".Name";
			try
			{
				auto* Target = Entry.Reference.Get();
				if (!Target)
					throw std::logic_error("Retained rename receiver expired.");
				auto Name = TPreparedEditAccess::PrepareName(Admission, *Target, Node.Name);
				TPreparedEditAccess::ApplyName(Name,
					[&]
					{
						return Data.Current();
					});
				Data.RequireCurrent();
			}
			catch (...)
			{
				Data.Reason = TDesignUpdateReason::InPlaceRefused;
				return false;
			}
		}
		for (const auto& Spec : Data.Specs)
			if (Spec.Node == I && !Run(Spec, Deferred))
				return false;
	}
	// Retry refused groups in canonical order until every group applies or a
	// whole pass applies nothing; each productive pass shrinks the deferred set.
	Data.DeferredGroups = Deferred.size();
	while (!Deferred.empty())
	{
		++Data.RetryPasses;
		std::vector<const TDesignWriteSpec*> Next;
		for (const auto* Spec : Deferred)
			if (!Run(*Spec, Next))
				return false;
		if (Next.size() == Deferred.size())
		{
			Data.Provider = ProviderName(*Next.front());
			Data.Reason = TDesignUpdateReason::InPlaceRefused;
			return false;
		}
		Deferred = std::move(Next);
	}
	// Verification failures are genuine equivalence failures, never a successful fallback.
	Data.View->Realize();
	Data.RequireCurrent();
	try
	{
		Data.Verify(*Data.After);
	}
	catch (const std::bad_alloc&)
	{
		throw;
	}
	catch (...)
	{
		std::throw_with_nested(
			std::logic_error("Retained verification failed at " + Data.Path + " (component " + Data.Id + ", provider " + Data.Provider + ")."));
	}
	Data.After->Root = std::move(Data.Before->Root);
	Data.After->NativeOrigin = CaptureDesignNativeOrigin(*Data.Surface);
	Data.RequireCurrent();
	Data.InstalledStorage = Data.After.get();
	TFormGraphLoader::InstallStorage(*Data.Slot, std::move(Data.After));
	Data.Applied = true;
	Data.Provider.clear();
	Data.RequireCurrent();
	return true;
}

void TPreparedDesignFormUpdate::Publish()
{
	auto& Data = *Storage_;
	Data.RequireCurrent();
	if (!Data.Applied || !Data.InstalledStorage)
		throw std::logic_error("Retained Design graph was not installed.");
	Data.View->Publish();
}

std::size_t TPreparedDesignFormUpdate::GetRecreationCount() const
{
	return Storage_->View ? Storage_->View->GetRecreationCount() : 0;
}

TPreparedDesignFormUpdate PrepareDesignFormUpdate(TLoadedForm& Form, const TFormDocument& Document,
	std::shared_ptr<const TFormComponentSet> Components, TDesignSurface& Surface, const std::function<bool()>& Current)
{
	return TFormGraphLoader::PrepareRetained(Form, Document, std::move(Components), Surface, Current);
}

void PublishDesignFormOrigin(TLoadedForm& Form, TDesignSurface& Surface)
{
	TFormGraphLoader::PublishOrigin(Form, Surface);
}
