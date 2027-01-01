bool SameAccessibleReference(const TAccessibleReference& A, const TAccessibleReference& B)
{
	return A.Owner.GetIdentity() == B.Owner.GetIdentity() && A.Part == B.Part;
}

bool SameAccessibleReferences(std::span<const TAccessibleReference> A, std::span<const TAccessibleReference> B)
{
	return A.size() == B.size() && std::equal(A.begin(), A.end(), B.begin(), SameAccessibleReference);
}

bool SameAccessibleSelection(const auto& A, const auto& B)
{
	if (A.State.SelectionPolicy.IdentityRevision || B.State.SelectionPolicy.IdentityRevision)
		return A.State.SelectionPolicy.IdentityRevision == B.State.SelectionPolicy.IdentityRevision;
	return A.State.SelectionPolicy.BulkRevision == B.State.SelectionPolicy.BulkRevision && SameAccessibleReferences(A.Selection, B.Selection);
}

constexpr std::array<PROPERTYID, 36> AccessiblePublishedProperties{ UIA_NamePropertyId, UIA_FullDescriptionPropertyId, UIA_ControlTypePropertyId,
	UIA_IsEnabledPropertyId, UIA_IsKeyboardFocusablePropertyId, UIA_IsOffscreenPropertyId, UIA_BoundingRectanglePropertyId, UIA_OrientationPropertyId,
	UIA_ScrollHorizontalScrollPercentPropertyId, UIA_ScrollVerticalScrollPercentPropertyId, UIA_ScrollHorizontalViewSizePropertyId,
	UIA_ScrollVerticalViewSizePropertyId, UIA_ScrollHorizontallyScrollablePropertyId, UIA_ScrollVerticallyScrollablePropertyId,
	UIA_AccessKeyPropertyId, UIA_AcceleratorKeyPropertyId, UIA_MultipleViewCurrentViewPropertyId, UIA_ValueValuePropertyId,
	UIA_ValueIsReadOnlyPropertyId, UIA_ExpandCollapseExpandCollapseStatePropertyId, UIA_ToggleToggleStatePropertyId, UIA_RangeValueValuePropertyId,
	UIA_RangeValueMinimumPropertyId, UIA_RangeValueMaximumPropertyId, UIA_RangeValueSmallChangePropertyId, UIA_RangeValueLargeChangePropertyId,
	UIA_RangeValueIsReadOnlyPropertyId, UIA_HelpTextPropertyId, UIA_IsControlElementPropertyId, UIA_IsContentElementPropertyId,
	UIA_IsPasswordPropertyId, UIA_ItemTypePropertyId, UIA_ItemStatusPropertyId, UIA_LevelPropertyId, UIA_PositionInSetPropertyId,
	UIA_SizeOfSetPropertyId };
constexpr unsigned AccessiblePatternKey = static_cast<unsigned>(AccessiblePublishedProperties.size());
constexpr unsigned AccessibleStructureKey = AccessiblePatternKey + static_cast<unsigned>(TAccessiblePattern::Count);
constexpr unsigned AccessibleSelectionKey = AccessibleStructureKey + 1;
constexpr unsigned AccessibleFocusKey = AccessibleSelectionKey + 1;

constexpr std::uint64_t AccessibleKey(unsigned Index)
{
	return std::uint64_t{ 1 } << Index;
}

static_assert(AccessibleFocusKey < 64);
constexpr std::uint64_t AccessiblePhysicalKeys = AccessibleKey(3) | AccessibleKey(4) | AccessibleKey(5) | AccessibleKey(6) | AccessibleKey(8) |
	AccessibleKey(9) | AccessibleKey(10) | AccessibleKey(11) | AccessibleKey(12) | AccessibleKey(13) | AccessibleKey(AccessibleFocusKey);

struct TNativeSemanticPart
{
	TAccessiblePartId Part;
	TAccessibleSnapshot State;
	std::vector<TAccessibleReference> Children, Selection;
	std::uint64_t SelectionEpoch = 0;
};

struct TNativeSemanticGraph
{
	std::unordered_map<std::uint64_t, std::vector<TAccessiblePartId>> Observed;
	std::optional<TNativeSemanticPart> Root;
	std::vector<TNativeSemanticPart> Children;
	std::unordered_map<TAccessiblePartId, std::size_t> ChildIndices;

	std::size_t Size() const
	{
		return Root ? Children.size() + 1 : 0;
	}

	const TNativeSemanticPart& At(std::size_t I) const
	{
		return I ? Children[I - 1] : *Root;
	}

	void Append(TNativeSemanticPart Part)
	{
		if (!Root)
			Root = std::move(Part);
		else
		{
			ChildIndices.emplace(Part.Part, Size());
			Children.push_back(std::move(Part));
		}
	}

	std::optional<std::size_t> Index(TAccessiblePartId Id) const
	{
		if (Root && Root->Part == Id)
			return 0;
		const auto Found = ChildIndices.find(Id);
		if (Found == ChildIndices.end())
			return {};
		return Found->second;
	}

	const TNativeSemanticPart* Find(TAccessiblePartId Id) const
	{
		const auto I = Index(Id);
		return I ? &At(*I) : nullptr;
	}
};

bool CapturedContains(const TNativeSemanticGraph& Graph, TAccessiblePartId Part)
{
	return Graph.Find(Part) != nullptr;
}

bool TNativeCoordinator::Current(std::uint64_t Sequence) const
{
	auto* C = Owner.Get();
	return C && TAccessibilityAccess::Ready(*C) && TAccessibilityAccess::Binding(*C).get() == this && PublicationSequence() == Sequence;
}

std::shared_ptr<TNativeSemanticGraph> TNativeCoordinator::Capture(
	std::span<const TNativeDomainPublication> Domains, std::uint64_t Sequence, bool IncludeOwner)
{
	if (!Current(Sequence))
		throw TUnavailable{};
	auto Next = std::make_shared<TNativeSemanticGraph>();
	const auto Append = [&](TAccessiblePartId Id)
	{
		if (Next->Find(Id))
			return;
		FailNotificationAt(TNativeAccessibilityTestAccess::TNotificationFault::SnapshotRead);
		TObservation O{ "source-read" };
		O.Part = Id;
		O.OwnerIdentity = Owner.GetIdentity();
		if (!Domains.empty())
		{
			O.Window = Domains.front().Domain->Window;
			O.Presentation = Domains.front().Domain->Presentation;
		}
		Observe(O);
		if (!Current(Sequence))
			throw TUnavailable{};
		TNativeSemanticPart P;
		P.Part = Id;
		P.State = TAccessibilityAccess::Peer(*Owner.Get())->Read(Id);
		if (!Current(Sequence))
			throw TUnavailable{};
		P.State = TAccessibilityAccess::Resolve(*Owner.Get(), Id, std::move(P.State));
		P.Children = TAccessibilityAccess::Peer(*Owner.Get())->Children(Id);
		if (!Current(Sequence))
			throw TUnavailable{};
		if (P.State.Patterns.Contains(TAccessiblePattern::Selection))
		{
			if (!P.State.SelectionPolicy.BulkRevision)
				P.Selection = TAccessibilityAccess::Peer(*Owner.Get())->Selection(Id);
			if (!Current(Sequence))
				throw TUnavailable{};
			const auto* Previous = Last_ ? Last_->Find(Id) : nullptr;
			P.SelectionEpoch = Previous && SameAccessibleSelection(*Previous, P) ? Previous->SelectionEpoch : Sequence;
		}
		Next->Append(std::move(P));
	};
	std::unordered_set<TNativeBinding*> StructuralParents;
	for (const auto& Entry : Domains)
	{
		if (!Entry.Domain->HasProviderReferences())
			continue;
		auto Parent = Entry.Domain->StructuralParentDomain_.lock();
		while (Parent && StructuralParents.insert(Parent.get()).second)
			Parent = Parent->StructuralParentDomain_.lock();
	}
	for (const auto& Entry : Domains)
	{
		auto& Domain = *Entry.Domain;
		if (!Domain.SourceCurrent())
			continue;
		auto Parts = Domain.ObservedParts();
		if (Domain.Source()->Kind == TNativeAccessibleSourceKind::Windowless && Domain.Unobserved(!Parts.empty(), StructuralParents))
			continue;
		if (IncludeOwner)
			Append(0);
		Append(Domain.SemanticPart);
		std::erase_if(Parts,
			[&](auto Id)
			{
				try
				{
					Append(Id);
					return false;
				}
				catch (const std::out_of_range&)
				{
					if (!Current(Sequence) || !Domain.SourceCurrent())
						throw TUnavailable{};
					Domain.ForgetPart(Id);
					return true;
				}
			});
		Next->Observed.emplace(Domain.Presentation, std::move(Parts));
	}
	if (!Current(Sequence))
		throw TUnavailable{};
	return Next;
}

void TNativeCoordinator::AdoptInitial(const std::shared_ptr<const TNativeSemanticGraph>& Value)
{
	if (!Last_ && Domains_.size() == 1)
	{
		Differences_.reserve(Value->Size());
		Last_ = Value;
	}
}

std::uint64_t SemanticDifference(const TNativeSemanticPart* Before, const TNativeSemanticPart& After)
{
	if (!Before)
		return (AccessibleKey(AccessibleFocusKey + 1) - 1);
	const auto& A = Before->State;
	const auto& B = After.State;
	std::uint64_t Keys = 0;
	const auto Set = [&](unsigned Index, bool Different)
	{
		if (Different)
			Keys |= AccessibleKey(Index);
	};
	Set(0, A.Name != B.Name);
	Set(1, A.Description != B.Description);
	Set(2, A.Role != B.Role);
	Set(3, A.Enabled != B.Enabled);
	Set(4, A.Focusable != B.Focusable);
	Set(5, A.Offscreen != B.Offscreen);
	Set(6, A.Bounds != B.Bounds);
	Set(7, A.Orientation != B.Orientation);
	if (A.Scroll != B.Scroll)
		for (unsigned I = 8; I <= 13; ++I)
			Set(I, true);
	Set(14, A.AccessKey != B.AccessKey);
	Set(15, A.KeyboardShortcut != B.KeyboardShortcut);
	Set(16, A.Views != B.Views);
	Set(17, A.Value != B.Value);
	Set(18, A.ReadOnly != B.ReadOnly);
	Set(19, A.Expand != B.Expand);
	Set(20, A.Toggle != B.Toggle);
	Set(27, A.HelpText != B.HelpText);
	Set(28, A.View != B.View);
	Set(29, A.View != B.View);
	Set(30, A.Password != B.Password);
	Set(31, A.ItemType != B.ItemType);
	Set(32, A.ItemStatus != B.ItemStatus);
	Set(33, A.Level != B.Level);
	Set(34, A.PositionInSet != B.PositionInSet);
	Set(35, A.SizeOfSet != B.SizeOfSet);
	if (A.Range.has_value() != B.Range.has_value())
		for (unsigned I = 21; I <= 26; ++I)
			Set(I, true);
	else if (A.Range)
	{
		Set(21, !SameAccessibleNumber(A.Range->Value, B.Range->Value));
		Set(22, !SameAccessibleNumber(A.Range->Minimum, B.Range->Minimum));
		Set(23, !SameAccessibleNumber(A.Range->Maximum, B.Range->Maximum));
		Set(24, !SameAccessibleNumber(A.Range->SmallChange, B.Range->SmallChange));
		Set(25, !SameAccessibleNumber(A.Range->LargeChange, B.Range->LargeChange));
		Set(26, A.Range->ReadOnly != B.Range->ReadOnly);
	}
	for (unsigned I = 0; I < static_cast<unsigned>(TAccessiblePattern::Count); ++I)
		Set(AccessiblePatternKey + I,
			A.Patterns.Contains(static_cast<TAccessiblePattern>(I)) != B.Patterns.Contains(static_cast<TAccessiblePattern>(I)));
	Set(AccessibleStructureKey, !SameAccessibleReferences(Before->Children, After.Children));
	Set(AccessibleSelectionKey, !SameAccessibleSelection(*Before, After));
	Set(AccessibleFocusKey, A.Focused != B.Focused);
	return Keys;
}

void TNativeCoordinator::Compare(std::span<const TAccessibleChange>) noexcept
{
	std::shared_ptr<TNativeBinding> Reporting;
	const void* BaselineBefore = nullptr;
	try
	{
		const auto Sequence = PublicationSequence();
		if (!Current(Sequence) || Domains_.empty())
			return;
		const bool Listening = !AccessibleDisconnectDepth && UiaClientsAreListening() != FALSE;
		Reporting = Primary();
		if (!Reporting)
			Reporting = Domains_.front();
		BaselineBefore = Reporting->Baseline();
		Reporting->ObservePublication("comparison-begin", BaselineBefore);
		if (!Current(Sequence))
			return;
		TFrozenNativeDomains Frozen(Domains_);
		auto Domains = Frozen.Entries();
		for (const auto& Entry : Domains)
			if (Entry.Domain != Reporting)
				Entry.Domain->ObservePublication("comparison-begin", Entry.Domain->Baseline());
		const auto Next = Capture(Domains, Sequence);
		Differences_.clear();
		Differences_.reserve(Next->Size());
		for (std::size_t I = 0; I < Next->Size(); ++I)
		{
			const auto& Part = Next->At(I);
			Differences_.push_back({ Part.Part, SemanticDifference(Last_ ? Last_->Find(Part.Part) : nullptr, Part) });
		}
		for (auto& Entry : Domains)
		{
			const auto& Domain = Entry.Domain;
			auto& Prepared = Domain->PreparedPending_;
			Prepared.clear();
			const auto Observed = Next->Observed.find(Domain->Presentation);
			if (Observed == Next->Observed.end())
				continue;
			Prepared.reserve(1 + Observed->second.size());
			const auto Prepare = [&](TAccessiblePartId Id)
			{
				const auto& Difference = Differences_[Next->Index(Id).value()];
				auto Keys = Difference.Keys | AccessiblePhysicalKeys;
				const auto Old = std::find_if(Domain->Pending_.begin(), Domain->Pending_.end(),
					[&](const auto& P)
					{
						return P.Part == Difference.Part;
					});
				if (Old != Domain->Pending_.end())
					Keys |= Old->Keys;
				Prepared.push_back({ Difference.Part, Keys });
			};
			Prepare(Domain->SemanticPart);
			for (auto Id : Observed->second)
				Prepare(Id);
		}
		if (!Current(Sequence))
			return;
		Last_ = Next;
		for (auto& Entry : Domains)
		{
			Entry.Domain->Pending_.swap(Entry.Domain->PreparedPending_);
			Entry.Domain->PreparedPending_.clear();
		}
		TObservation O{ "semantic-comparison" };
		O.Window = Domains.front().Domain->Window;
		O.Presentation = Domains.front().Domain->Presentation;
		Observe(O);
		for (const auto& Entry : Domains)
		{
			if (!Current(Sequence))
				return;
			auto& Domain = *Entry.Domain;
			if (!Domain.Current())
				continue;
			if (Next->Observed.contains(Domain.Presentation))
			{
				Domain.PreparedForEvent = false;
				Domain.Publish(*Next, Sequence, Listening);
			}
			else
			{
				Domain.Last_.reset();
				Domain.Discovery_.reset();
				Domain.Pending_.clear();
			}
		}
	}
	catch (const TUnavailable&)
	{
	}
	catch (...)
	{
		if (Reporting)
			Reporting->ObservePublication("comparison-failure", BaselineBefore);
		NotificationFailed(std::current_exception());
	}
}

std::shared_ptr<TNativeCapturedPresentation> TNativeBinding::Capture(const TNativeSemanticGraph& Semantic, bool Listening)
{
	if (!SourceCurrent())
		throw TUnavailable{};
	const auto Meaning = TNativeAccessibilityAccess::Meaning(*Input.Get());
	auto Next = std::make_shared<TNativeCapturedPresentation>();
	const auto View = Source();
	const auto Append = [&](const std::shared_ptr<TNativeBinding>& Node, const TNativeSemanticPart& Part)
	{
		TNativeCapturedPart P;
		P.Part = Part.Part;
		P.SelectionEpoch = Part.SelectionEpoch;
		FailProjectionAt(Window, this->Part);
		P.State = View->Project(P.Part, Part.State);
		if (!SourceCurrent())
			throw TUnavailable{};
		P.Children = Part.Children;
		P.Selection = Part.Selection;
		P.Node = Node;
		Next->Parts.push_back(std::move(P));
	};
	const auto* Root = Semantic.Find(SemanticPart);
	if (!Root)
		throw TUnavailable{};
	Append(shared_from_this(), *Root);
	if (const auto Found = Semantic.Observed.find(Presentation); Found != Semantic.Observed.end())
	{
		for (auto Id : Found->second)
		{
			if (Id != SemanticPart)
				Append(NodeFromSnapshot(Id), *Semantic.Find(Id));
		}
	}
	for (auto& P : Next->Parts)
	{
		for (const auto& R : P.Selection)
			P.SelectedProviders.push_back(SelectedProvider(R, Listening, &Semantic));
	}
	if (View->Kind != TNativeAccessibleSourceKind::Windowless && AccessibleFocusWithin(*View))
	{
		Next->Focus = View->Adapter->FocusTarget(*View, SemanticPart);
		if (Next->Focus)
			if (const auto Target = Next->Focus->Source.lock(); Target && Target->Window != View->Window)
				Next->Focus.reset();
		if (!Next->Focus && Next->Find(SemanticPart)->State.Focused)
			Next->Focus = TNativeAccessiblePresentationReference{ View, SemanticPart };
	}
	if (!SourceCurrent() || TNativeAccessibilityAccess::Meaning(*Input.Get()) != Meaning)
		throw std::logic_error("Accessible publication was superseded.");
	return Next;
}

void TNativeBinding::ForgetPart(TAccessiblePartId Id)
{
	if (auto Gone = Parts.extract(Id))
		Gone.mapped()->Retire();
}

std::vector<TAccessiblePartId> TNativeBinding::ObservedParts()
{
	// One COM reference belongs to the binding. Additional references belong
	// to callers or to selection event delivery.
	std::vector<TAccessiblePartId> Pending, Observed;
	for (const auto& [Id, Node] : Parts)
		if (Node->HasProviderReferences())
			Pending.push_back(Id);
	const auto View = Source();
	std::unordered_set<TAccessiblePartId> Seen(Pending.begin(), Pending.end());
	const auto Include = [&](std::optional<TAccessiblePartId> Parent)
	{
		if (Parent && *Parent != SemanticPart && Seen.insert(*Parent).second)
			Pending.push_back(*Parent);
	};
	for (std::size_t I = 0; I < Pending.size(); ++I)
	{
		const auto Id = Pending[I];
		const auto Node = NodeFromSnapshot(Id);
		Include(Node->ObservedParent_);
		try
		{
			const auto Parent = TAccessibilityAccess::Peer(*Owner.Get())->Parent(Id);
			if (!SourceCurrent())
				throw TUnavailable{};
			Node->ObservedParent_.reset();
			if (Parent && View->Adapter->LocalMember(*View, *Parent) && View->Adapter->Resolve(*View, *Parent).Source.lock() == View)
			{
				Node->ObservedParent_ = Parent->Part;
				Include(Parent->Part);
			}
			Observed.push_back(Id);
		}
		catch (const std::out_of_range&)
		{
			if (!SourceCurrent())
				throw TUnavailable{};
			ForgetPart(Id);
		}
	}
	return Observed;
}

ComPtr<TNativeProvider> TNativeBinding::SelectedProvider(const TAccessibleReference& R, bool Listening, const TNativeSemanticGraph* Semantic)
{
	const auto View = Source();
	if (View->Adapter->LocalMember(*View, R) && View->Adapter->Resolve(*View, R).Source.lock() == View)
		return R.Part == SemanticPart ? Provider : NodeFromSnapshot(R.Part)->Provider;
	return ExposedReference(R, *this, Listening ? TNativeReferenceUse::Capture : TNativeReferenceUse::Existing, Semantic);
}

void TNativeBinding::PreparePartBaseline(const std::shared_ptr<TNativeBinding>& Node)
{
	const auto Id = Node->SemanticPart;
	if (Last_ && Last_->Find(Id))
		return;
	// Preserve the first value even when a client re-queries the part inside an unfinished edit.
	if (Node->Discovery_ && Node->HasProviderReferences())
		return;
	TNativeCapturedPart Before;
	Before.Part = Id;
	Before.State = Read(Id);
	Before.Children = TAccessibilityAccess::Peer(*Owner.Get())->Children(Id);
	if (!Current())
		throw TUnavailable{};
	if (Before.State.Patterns.Contains(TAccessiblePattern::Selection) && !Before.State.SelectionPolicy.BulkRevision)
	{
		Before.Selection = TAccessibilityAccess::Peer(*Owner.Get())->Selection(Id);
		if (!Current())
			throw TUnavailable{};
		for (const auto& R : Before.Selection)
			Before.SelectedProviders.push_back(SelectedProvider(R, UiaClientsAreListening() != FALSE, nullptr));
	}
	Before.Node = Node;
	Node->Discovery_ = std::move(Before);
}

void TNativeBinding::PrepareObservation(TAccessiblePartId Id)
{
	auto Domain = shared_from_this();
	std::unordered_set<TAccessiblePartId> Seen;
	while (Seen.insert(Id).second)
	{
		const auto View = Domain->Source();
		const auto Node = Id == Domain->SemanticPart ? Domain : Domain->NodeFromSnapshot(Id);
		Domain->PreparePartBaseline(Node);
		if (!Id || (Id == Domain->SemanticPart && View->Kind != TNativeAccessibleSourceKind::Windowless))
			break;
		const auto Parent = TAccessibilityAccess::Peer(*Owner.Get())->Parent(Id);
		if (!Domain->Current())
			throw TUnavailable{};
		if (!Parent || Parent->Owner.GetIdentity() != Owner.GetIdentity())
			break;
		const auto Target = View->Adapter->Resolve(*View, *Parent).Source.lock();
		if (!Target || !Target->Current())
			throw TUnavailable{};
		if (Target == View)
		{
			Node->ObservedParent_ = Parent->Part;
		}
		else
		{
			if (!Parent->Part || Target->Kind != TNativeAccessibleSourceKind::Windowless)
				break;
			Domain = EnsureDomain(Target);
			Node->StructuralParentDomain_ = Domain;
		}
		Id = Parent->Part;
	}
}

void TNativeBinding::PrepareSelectedProvider(const TAccessibleReference& Reference, const ComPtr<TNativeProvider>& Selected)
{
	if (!Current() || !Last_)
		throw TUnavailable{};
	std::shared_ptr<TNativeCapturedPresentation> Prepared;
	for (std::size_t P = 0; P < Last_->Parts.size(); ++P)
	{
		const auto& CapturedPart = Last_->Parts[P];
		for (std::size_t I = 0; I < CapturedPart.Selection.size(); ++I)
		{
			if (!SameAccessibleReference(CapturedPart.Selection[I], Reference) || CapturedPart.SelectedProviders[I] == Selected)
				continue;
			if (!Prepared)
				Prepared = std::make_shared<TNativeCapturedPresentation>(*Last_);
			Prepared->Parts[P].SelectedProviders[I] = Selected;
		}
	}
	if (Prepared)
		Last_ = std::move(Prepared);
}

void TNativeBinding::Initialize(const TNativeSemanticGraph* Captured, TNativeAccessiblePreparationPhase Phase)
{
	if (!SourceCurrent())
		throw TUnavailable{};
	const auto SourceRoot = Source()->FragmentRoot.lock();
	const auto PhysicalRoot = SourceRoot ? SourceRoot->State->Root.lock() : nullptr;
	if (SourceRoot && (!PhysicalRoot || !PhysicalRoot->PreparedSource()))
		throw TUnavailable{};
	// A revisited grid part has a new command binding but the same UIA identity.
	const auto RuntimePresentation = Source()->State->GridPart ? PhysicalRoot->Presentation : Presentation;
	Provider.Attach(
		new TNativeProvider(shared_from_this(), Window, WindowLifetime, RuntimePresentation, Part, NativeAccessibleProviderPolicy(Source()->Kind),
			Source()->Adapter->OwnsSetFocus, PhysicalRoot ? static_cast<IRawElementProviderFragmentRoot*>(PhysicalRoot->Provider.Get()) : nullptr));
	const auto Coordinator = Coordinator_.lock();
	if (!Coordinator)
		throw TUnavailable{};
	const auto Sequence = Coordinator->PublicationSequence();
	const TNativeDomainPublication Entry{ shared_from_this() };
	const auto Prepared = Captured ? std::shared_ptr<TNativeSemanticGraph>{} : Coordinator->Capture(std::span(&Entry, 1), Sequence, false);
	const auto& Semantic = Captured ? *Captured : *Prepared;
	Last_ = Phase == TNativeAccessiblePreparationPhase::BeforeChange ? Capture(Semantic, false) : std::make_shared<TNativeCapturedPresentation>();
	Pending_.reserve(Semantic.Size());
	PreparedPending_.reserve(Semantic.Size());
	for (std::size_t I = 0; I < Semantic.Size(); ++I)
		Pending_.push_back({ Semantic.At(I).Part, AccessibleKey(AccessibleFocusKey + 1) - 1 });
	if (!SourceCurrent() || !Coordinator->Current(Sequence))
		throw TUnavailable{};
	if (Prepared)
		Coordinator->AdoptInitial(Prepared);
	Alive.store(true, std::memory_order_release);
	ObservePublication("initial-baseline", nullptr);
}

void TNativeBinding::Publish(const TNativeSemanticGraph& Semantic, std::uint64_t Sequence, bool Listening) noexcept
{
	const auto BaselineBefore = Last_.get();
	bool Adopted = false;
	try
	{
		if (!Current())
			return;
		const auto Next = Capture(Semantic, Listening);
		const auto Coordinator = Coordinator_.lock();
		if (!Coordinator || !Coordinator->Current(Sequence))
			return;
		const auto Previous = std::exchange(Last_, Next);

		struct TConsumedDifferences
		{
			std::vector<TNativeSemanticDifference> Values;
			std::vector<TNativeSemanticDifference>& Storage;

			explicit TConsumedDifferences(std::vector<TNativeSemanticDifference>& Target)
				: Values(std::move(Target))
				, Storage(Target)
			{
			}

			~TConsumedDifferences()
			{
				Values.clear();
				Storage = std::move(Values);
			}
		} Consumed(Pending_);

		const auto& Differences = Consumed.Values;
		Adopted = true;
		const auto CurrentPublication = [&]
		{
			return !AccessibleDisconnectDepth && Current() && Last_ == Next;
		};
		ObservePublication("snapshot-complete", BaselineBefore);
		if (!CurrentPublication())
			return;
		Provider->ObserveLifecycle("snapshot-adopted");
		if (!CurrentPublication())
			return;

		const auto ProviderCurrent = [](const TNativeProvider& P)
		{
			const auto Binding = P.Binding_.lock();
			return Binding && Binding->Current();
		};
		const auto Event = [&](TNativeProvider& P, EVENTID Id, std::optional<std::uint64_t> SelectionEpoch = {})
		{
			const auto Eligible = [&]
			{
				return CurrentPublication() && ProviderCurrent(P);
			};
			if (!Eligible())
				return;
			if (SelectionEpoch && !P.ClaimSelectionEvent(Owner.GetIdentity(), *SelectionEpoch, Id))
				return;
			const auto SemanticOwner = SelectionEpoch ? Owner.GetIdentity() : 0;
			P.ObserveLifecycle("automation-raise", S_OK, Id, 0, 0, SemanticOwner, SelectionEpoch.value_or(0));
			if (!Eligible())
				return;
			FailNotificationAt(TNativeAccessibilityTestAccess::TNotificationFault::EventRaise);
			const auto Code = UiaRaiseAutomationEvent(static_cast<IRawElementProviderSimple*>(&P), Id);
			P.ObserveLifecycle("automation-raised", Code, Id, 0, 0, SemanticOwner, SelectionEpoch.value_or(0));
			if (CurrentPublication())
				CheckProtocol(Code, "UiaRaiseAutomationEvent");
		};
		for (const auto& After : Next->Parts)
		{
			if (!CurrentPublication())
				return;
			const auto Node = After.Node.lock();
			if (!Node || !Node->Current())
				continue;
			const auto ObservedProvider = Node->Provider;
			const auto* Before = Previous ? Previous->Find(After.Part) : nullptr;
			auto Discovery = std::exchange(Node->Discovery_, {});
			if (!Before && Discovery)
				Before = &*Discovery;
			if (!Before)
				continue;
			const auto Difference = std::find_if(Differences.begin(), Differences.end(),
				[&](const auto& D)
				{
					return D.Part == After.Part;
				});
			const auto Keys = Difference == Differences.end() ? std::uint64_t{ 0 } : Difference->Keys;
			const auto Raise = [&](PROPERTYID Id)
			{
				if (!CurrentPublication() || !ProviderCurrent(*ObservedProvider.Get()))
					return;
				TVariantValue Old, New;
				if (!ReadAccessibleProperty(Before->State, Id, Old.Value) || !ReadAccessibleProperty(After.State, Id, New.Value) ||
					SameProtocolValue(Old.Value, New.Value))
					return;
				++PropertyChanges;
				ObservedProvider->ObserveLifecycle("property-raise", S_OK, Id, Old.Value.vt == VT_BSTR ? SysStringLen(Old.Value.bstrVal) : 0,
					New.Value.vt == VT_BSTR ? SysStringLen(New.Value.bstrVal) : 0, 0, 0, &Old.Value, &New.Value);
				if (!CurrentPublication() || !ProviderCurrent(*ObservedProvider.Get()))
					return;
				FailNotificationAt(TNativeAccessibilityTestAccess::TNotificationFault::EventRaise);
				const auto Code =
					UiaRaiseAutomationPropertyChangedEvent(static_cast<IRawElementProviderSimple*>(ObservedProvider.Get()), Id, Old.Value, New.Value);
				ObservedProvider->ObserveLifecycle("property-raised", Code, Id);
				if (CurrentPublication())
					CheckProtocol(Code, "UiaRaiseAutomationPropertyChangedEvent");
			};
			for (unsigned I = 0; I < AccessiblePublishedProperties.size(); ++I)
			{
				if (Keys & AccessibleKey(I))
					Raise(AccessiblePublishedProperties[I]);
				if (!CurrentPublication())
					return;
			}
			for (std::size_t I = 0; I < static_cast<std::size_t>(TAccessiblePattern::Count); ++I)
			{
				if (Keys & AccessibleKey(AccessiblePatternKey + static_cast<unsigned>(I)))
					Raise(AccessibleProtocolPattern(static_cast<TAccessiblePattern>(I)).Available);
				if (!CurrentPublication())
					return;
			}
			if ((Keys & AccessibleKey(AccessibleStructureKey)) && !SameAccessibleReferences(Before->Children, After.Children))
			{
				ObservedProvider->ObserveLifecycle("structure-raise", S_OK, StructureChangeType_ChildrenInvalidated);
				if (!CurrentPublication())
					return;
				if (!ProviderCurrent(*ObservedProvider.Get()))
					continue;
				FailNotificationAt(TNativeAccessibilityTestAccess::TNotificationFault::EventRaise);
				const auto Code = UiaRaiseStructureChangedEvent(
					static_cast<IRawElementProviderSimple*>(ObservedProvider.Get()), StructureChangeType_ChildrenInvalidated, nullptr, 0);
				ObservedProvider->ObserveLifecycle("structure-raised", Code, StructureChangeType_ChildrenInvalidated);
				if (CurrentPublication())
					CheckProtocol(Code, "UiaRaiseStructureChangedEvent");
				if (!CurrentPublication())
					return;
			}
			if (!(Keys & AccessibleKey(AccessibleSelectionKey)) || SameAccessibleSelection(*Before, After))
				continue;
			if (Before->State.SelectionPolicy.BulkRevision || After.State.SelectionPolicy.BulkRevision)
			{
				Event(*ObservedProvider.Get(), UIA_Selection_InvalidatedEventId, After.SelectionEpoch);
				if (!CurrentPublication())
					return;
			}
			else if (After.Selection.size() == 1)
			{
				if (After.SelectedProviders.front())
					Event(*After.SelectedProviders.front().Get(), UIA_SelectionItem_ElementSelectedEventId, After.SelectionEpoch);
				if (!CurrentPublication())
					return;
			}
			else
			{
				const auto Contains = [](const auto& Items, const auto& R)
				{
					return std::any_of(Items.begin(), Items.end(),
						[&](const auto& V)
						{
							return SameAccessibleReference(V, R);
						});
				};
				std::size_t Changed = 0;
				for (std::size_t I = 0; I < Before->Selection.size(); ++I)
					if (!Contains(After.Selection, Before->Selection[I]) && Before->SelectedProviders[I] &&
						ProviderCurrent(*Before->SelectedProviders[I].Get()))
						++Changed;
				for (std::size_t I = 0; I < After.Selection.size(); ++I)
					if (!Contains(Before->Selection, After.Selection[I]) && After.SelectedProviders[I] &&
						ProviderCurrent(*After.SelectedProviders[I].Get()))
						++Changed;
				if (Changed > 20)
				{
					Event(*ObservedProvider.Get(), UIA_Selection_InvalidatedEventId, After.SelectionEpoch);
					if (!CurrentPublication())
						return;
					continue;
				}
				for (std::size_t I = 0; I < Before->Selection.size(); ++I)
					if (!Contains(After.Selection, Before->Selection[I]))
					{
						if (Before->SelectedProviders[I])
							Event(*Before->SelectedProviders[I].Get(), UIA_SelectionItem_ElementRemovedFromSelectionEventId, After.SelectionEpoch);
						if (!CurrentPublication())
							return;
					}
				for (std::size_t I = 0; I < After.Selection.size(); ++I)
					if (!Contains(Before->Selection, After.Selection[I]))
					{
						if (After.SelectedProviders[I])
							Event(*After.SelectedProviders[I].Get(), UIA_SelectionItem_ElementAddedToSelectionEventId, After.SelectionEpoch);
						if (!CurrentPublication())
							return;
					}
			}
		}
		if (Listening && Next->Focus)
		{
			const auto& After = *Next->Focus;
			const bool Same = Previous && Previous->Focus && Previous->Focus->Part == After.Part &&
				!Previous->Focus->Source.owner_before(After.Source) && !After.Source.owner_before(Previous->Focus->Source);
			if (!Same)
			{
				const auto Target = ExposedRoute(After, *this);
				if (CurrentPublication())
					Event(*Target.Get(), UIA_AutomationFocusChangedEventId);
			}
		}
	}
	catch (const TUnavailable&)
	{
	}
	catch (...)
	{
		ObservePublication(Adopted ? "notification-failure" : "comparison-failure", BaselineBefore);
		NotificationFailed(std::current_exception());
	}
}
