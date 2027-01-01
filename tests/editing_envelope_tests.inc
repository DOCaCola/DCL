struct TEnvelopeReceipt
{
	std::array<TEditingChange, 64> Entries{};
	std::size_t Count = 0;

	static void Changed(void* Receiver, const TEditingChange& Change) noexcept
	{
		auto& R = *static_cast<TEnvelopeReceipt*>(Receiver);
		if (R.Count == R.Entries.size())
			std::terminate();
		R.Entries[R.Count++] = Change;
	}

	const TEditingChange& Last() const
	{
		return Entries[Count - 1];
	}
};

void ChangeEnvelopes()
{
	const auto Classes = Catalog();
	TEditingSession Session(Document(), Classes, Opened());
	TEnvelopeReceipt Receipt;
	auto Subscription = Session.Observe(&Receipt, TEnvelopeReceipt::Changed);
	const auto Initial = Session.GetSnapshot();
	Session.Select(std::array{ First });
	CHECK(Receipt.Last().Selection && !Receipt.Last().Content && !Receipt.Last().Envelope);
	auto Edit = Session.BeginEdit("Compound values");
	Edit.SetProperties(First, std::array{ TFormProperty{ "Caption", std::string("Envelope") } });
	Edit.SetEventSymbol(First, "OnClick", "EnvelopeClick");
	Edit.Rename(First, "EnvelopeButton");
	CHECK(Session.Commit(std::move(Edit)));
	const auto Forward = Receipt.Last().Envelope;
	CHECK(Forward && Receipt.Last().Content);
	CHECK(&Forward->GetBefore().GetDocument() == &Initial.GetDocument());
	CHECK(&Forward->GetAfter().GetDocument() == &Session.GetSnapshot().GetDocument());
	CHECK(Forward->GetChanges().size() == 1 && Forward->GetChanges().front().Id == First);
	const auto& Change = Forward->GetChanges().front();
	CHECK(Change.Has(TComponentChangeKind::Name) && Change.Has(TComponentChangeKind::Property) && Change.Has(TComponentChangeKind::EventSymbol));
	CHECK(Change.Properties == std::vector<std::string>{ "Caption" } && Change.Events == std::vector<std::string>{ "OnClick" });
	CHECK(Change.BeforeName == "Button1" && Change.AfterName == "EnvelopeButton");
	CHECK(Forward->GetBarriers() == TDocumentChangeBarrier::None);
	const auto Revision = Receipt.Last().ContentRevision;
	CHECK(Session.Undo());
	const auto Reverse = Receipt.Last().Envelope;
	CHECK(Receipt.Last().ContentRevision == Revision + 1 && Reverse->GetAfter().GetDocument() == Initial.GetDocument());
	CHECK(Reverse->GetChanges().front().BeforeName == "EnvelopeButton" && Reverse->GetChanges().front().AfterName == "Button1");
	CHECK(Reverse->GetChanges().front().Properties == Change.Properties && Reverse->GetChanges().front().Events == Change.Events);
	const auto IndependentlyPrepared = Detail::TEditingAccess::PrepareReverse(*Forward);
	CHECK(std::ranges::equal(IndependentlyPrepared->GetChanges(), Reverse->GetChanges()));
	CHECK(IndependentlyPrepared->GetBarriers() == Reverse->GetBarriers() && IndependentlyPrepared->GetPolicy() == Reverse->GetPolicy());
	CHECK(&IndependentlyPrepared->GetBefore().GetDocument() == &Reverse->GetBefore().GetDocument() &&
		&IndependentlyPrepared->GetAfter().GetDocument() == &Reverse->GetAfter().GetDocument());
	CHECK(std::ranges::equal(IndependentlyPrepared->GetBeforeSelection(), Reverse->GetBeforeSelection()) &&
		std::ranges::equal(IndependentlyPrepared->GetAfterSelection(), Reverse->GetAfterSelection()));
	CHECK(Session.Redo() && Receipt.Last().Envelope == Forward && Receipt.Last().ContentRevision == Revision + 2);
	const auto Notified = Receipt.Count;
	auto Empty = Session.BeginEdit("No change");
	CHECK(!Session.Commit(std::move(Empty)) && Receipt.Count == Notified);
	TDocumentChangeBatch Batch;
	Batch.Append(Forward);
	Batch.Append(Reverse);
	Batch.Append(Forward);
	const auto Composed = Batch.Seal();
	CHECK(Composed->GetBefore().GetDocument() == Initial.GetDocument());
	CHECK(Composed->GetAfter().GetDocument() == Forward->GetAfter().GetDocument());
	CHECK(Composed->GetBarriers() == TDocumentChangeBarrier::None && Composed->GetChanges().size() == 1);
	Batch.Reset();
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)Batch.Seal();
		}));
	Batch.Append(Forward);
	Batch.Append(Forward);
	const auto Skipped = Batch.Seal();
	CHECK((static_cast<std::uint32_t>(Skipped->GetBarriers()) & static_cast<std::uint32_t>(TDocumentChangeBarrier::Noncontiguous)) != 0);
	Batch.Reset();
	auto Discard = Session.BeginEdit("Discarded fork");
	auto Fork = Discard.Fork();
	Fork.Rename(First, "UnpublishedFork");
	const auto BeforeDiscard = Receipt.Count;
	CHECK(!Session.Commit(std::move(Discard)) && Receipt.Count == BeforeDiscard);

	auto Added = Session.BeginEdit("Add then remove");
	const auto NewId = Added.Insert("EditingButton", Root, Root, "Added");
	CHECK(Session.Commit(std::move(Added)));
	const auto Creation = Receipt.Last().Envelope;
	CHECK(std::any_of(Creation->GetChanges().begin(), Creation->GetChanges().end(),
		[&](const auto& C)
		{
			return C.Id == NewId && C.Has(TComponentChangeKind::Created);
		}));
	CHECK(Session.Undo());
	const auto CreationInverse = Receipt.Last().Envelope;
	const auto IndependentDeletion = Detail::TEditingAccess::PrepareReverse(*Creation);
	CHECK(std::ranges::equal(IndependentDeletion->GetChanges(), Receipt.Last().Envelope->GetChanges()) &&
		IndependentDeletion->GetBarriers() == Receipt.Last().Envelope->GetBarriers());
	CHECK(Session.Redo());
	auto Removed = Session.BeginEdit("Remove added");
	Removed.Delete(std::array<std::string_view, 1>{ NewId });
	CHECK(Session.Commit(std::move(Removed)));
	Batch.Append(Creation);
	Batch.Append(Receipt.Last().Envelope);
	const auto Cancelled = Batch.Seal();
	CHECK(Cancelled->GetChanges().empty() && Cancelled->GetBarriers() == TDocumentChangeBarrier::Topology);
	const auto Deletion = CreationInverse;
	Batch.Reset();
	Batch.Append(Forward);
	Batch.Append(Creation);
	Batch.Append(Deletion);
	Batch.Append(Reverse);
	Batch.Append(Forward);
	const auto StickySameHandle = Batch.Seal();
	CHECK(std::ranges::equal(StickySameHandle->GetChanges(), Forward->GetChanges()) &&
		StickySameHandle->GetBarriers() == TDocumentChangeBarrier::Topology);
	const auto BeforeSwap = Session.GetSnapshot();
	auto Swap = Session.BeginEdit("Swap names");
	Swap.Rename(First, "SwapTemporary");
	Swap.Rename(Second, "EnvelopeButton");
	Swap.Rename(First, "Button2");
	CHECK(Session.Commit(std::move(Swap)));
	CHECK((static_cast<std::uint32_t>(Receipt.Last().Envelope->GetBarriers()) & static_cast<std::uint32_t>(TDocumentChangeBarrier::Namespace)) != 0);
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == BeforeSwap.GetDocument());
	TEditingSession Other(Document(), Classes, Opened());
	TEnvelopeReceipt Foreign;
	auto ForeignSubscription = Other.Observe(&Foreign, TEnvelopeReceipt::Changed);
	auto OtherEdit = Other.BeginEdit("Other source");
	OtherEdit.Rename(First, "OtherButton");
	CHECK(Other.Commit(std::move(OtherEdit)));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)TDocumentChangeEnvelope::Compose(*Forward, *Foreign.Last().Envelope);
		}));
	CHECK(Factories == 0 && Accessors == 0);
	std::puts(
		"CHANGE_ENVELOPES canonical=normalized inverse=directional new_revisions=1 no_op=quiet batch=contiguous sticky_topology=1 namespace=explicit source_identity=checked");
}
