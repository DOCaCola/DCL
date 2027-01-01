void DraftCandidates()
{
	TEditingSession Session(Document(), Catalog(), Opened());
	const TObserved Before(Session);
	auto Draft = Session.BeginEdit("One candidate");
	const auto Original = Draft.GetDocument();
	auto Fork = Draft.Fork();
	auto Sibling = Draft.Fork();
	Fork.Rename(First, "CandidateName");
	CHECK(Draft.GetDocument() == Original && Sibling.GetDocument() == Original);
	const auto Valid = Fork.Validate();
	CHECK(Valid != Original);
	Before.Check(Session);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Fork.SetProperties(First, std::array{ TFormProperty("Missing", std::int64_t{ 1 }) });
		}));
	CHECK(!Fork.IsUsable() && Draft.IsUsable());
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Fork.Fork();
			  }) &&
		Throws<std::logic_error>(
			[&]
			{
				Fork.Validate();
			}));
	auto Final = Draft.Fork();
	Final.Rename(First, "AcceptedCandidate");
	CHECK(Session.Commit(std::move(Final)));
	CHECK(Session.GetUndoCount() == 1);
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Draft.Fork();
			  }) &&
		Throws<std::logic_error>(
			[&]
			{
				Draft.Validate();
			}));
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Sibling.Fork();
			  }) &&
		Throws<std::logic_error>(
			[&]
			{
				Session.Commit(std::move(Sibling));
			}));
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Original);
	std::optional<TDocumentEdit> Retained;
	{
		TEditingSession Temporary(Document(), Catalog(), Opened());
		Retained.emplace(Temporary.BeginEdit("Retained"));
	}
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Retained->Fork();
			  }) &&
		Throws<std::logic_error>(
			[&]
			{
				Retained->Validate();
			}));

	std::printf(
		"7N_DRAFT_CANDIDATES independent=1 poison_isolated=1 stale_source_siblings_refused=1 session_lifetime_checked=1 single_history_entry=1\n");
}
