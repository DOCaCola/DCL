namespace
{
	bool SameInspectorRows(const std::vector<TPropertyGridRow>& A, const std::vector<TPropertyGridRow>& B)
	{
		if (A.size() != B.size())
			return false;
		for (std::size_t I = 0; I < A.size(); ++I)
		{
			const auto& X = A[I];
			const auto& Y = B[I];
			if (X.Key != Y.Key || X.Parent != Y.Parent || X.Name != Y.Name || X.Description != Y.Description || X.Value != Y.Value ||
				X.ChoiceToken != Y.ChoiceToken || X.DialogValue != Y.DialogValue || X.Editor != Y.Editor || X.ReadOnly != Y.ReadOnly ||
				X.Mixed != Y.Mixed || X.Expanded != Y.Expanded || X.UnlistedReference != Y.UnlistedReference || X.Choices != Y.Choices)
				return false;
		}
		return true;
	}
}

TShellEffectPlan TDesignerShell::PrepareEffects(const TDocumentChangeEnvelope& Envelope, const TPresentation& Next) const
{
	TShellEffectPlan Plan;
	if (!Display_.Snapshot)
		return Plan;
	if (Envelope.GetPolicy() != Session_->GetDocumentPolicy() || &Envelope.GetBefore().GetDocument() != &Display_.Snapshot.GetDocument() ||
		&Envelope.GetAfter().GetDocument() != &Next.Snapshot.GetDocument() || Next.Provider != Display_.Provider || BrowserStale_ || SelectorStale_)
	{
		Plan.FullReason = TShellFullReason::StaleView;
		return Plan;
	}
	const auto Barrier = static_cast<std::uint32_t>(Envelope.GetBarriers());
	const auto Has = [&](TDocumentChangeBarrier Flag)
	{
		return (Barrier & static_cast<std::uint32_t>(Flag)) != 0;
	};
	if (Has(TDocumentChangeBarrier::Opaque))
		Plan.FullReason = TShellFullReason::Opaque;
	else if (Has(TDocumentChangeBarrier::Document))
		Plan.FullReason = TShellFullReason::Document;
	else if (Has(TDocumentChangeBarrier::Noncontiguous))
		Plan.FullReason = TShellFullReason::Noncontiguous;
	else if (Has(TDocumentChangeBarrier::Topology))
		Plan.FullReason = TShellFullReason::Topology;
	else if (Has(TDocumentChangeBarrier::Namespace))
		Plan.FullReason = TShellFullReason::Namespace;
	else
		Plan.FullReason = TShellFullReason::None;
	if (Plan.FullReason != TShellFullReason::None)
		return Plan;
	const auto Browser = BrowserPlan(Next.Snapshot.GetDocument(), ComponentCatalog_, Next.Rows, ProjectionMode_);
	if (Browser.Rows.size() != BrowserEntries_.size())
	{
		Plan.FullReason = TShellFullReason::StaleView;
		return Plan;
	}
	Plan.Browser = false;
	for (const auto& Row : Browser.Rows)
	{
		const auto At = std::find_if(BrowserEntries_.begin(), BrowserEntries_.end(),
			[&](const auto& E)
			{
				return E.Id == Row.Id;
			});
		if (At == BrowserEntries_.end() || !At->Node)
		{
			Plan.FullReason = TShellFullReason::StaleView;
			return Plan;
		}
		const auto& Item = *At->Node.Get();
		const auto Image = Row.Image < 0 ? std::optional<std::size_t>{} : std::optional<std::size_t>{ static_cast<std::size_t>(Row.Image) };
		if (Item.GetText() != Row.Text || Item.GetImageIndex() != Image || Item.GetSelectedImageIndex() != Image)
			Plan.Browser = true;
	}
	Plan.Selector = Next.Ids != SelectorIds_ || Next.Rows.size() != ComponentSelector_->GetItemCount();
	if (!Plan.Selector)
		for (std::size_t I = 0; I < Next.Rows.size(); ++I)
			if (Next.Rows[I] != ComponentSelector_->GetItem(I))
			{
				Plan.Selector = true;
				break;
			}
	const auto Tray = TrayItems(Next.Snapshot.GetDocument(), ComponentCatalog_);
	Plan.Tray = !std::ranges::equal(Tray, Tray_->GetItems().GetValues());
	std::set<std::string> Affected;
	for (const auto& Change : Envelope.GetChanges())
		Affected.emplace(Change.Id);
	bool Expanded = true;
	while (Expanded)
	{
		Expanded = false;
		for (const auto* Document : { &Envelope.GetBefore().GetDocument(), &Envelope.GetAfter().GetDocument() })
			for (const auto& Node : Document->GetData().Nodes)
			{
				bool Depends = false;
				for (const auto& P : Node.Properties)
					if (const auto* Ref = std::get_if<TDocumentReference>(&P.Value); Ref && Ref->Id && Affected.contains(*Ref->Id))
						Depends = true;
				if (Node.Parent.Id && Affected.contains(*Node.Parent.Id))
					Depends = true;
				if (Depends && Affected.emplace(Node.Id).second)
					Expanded = true;
			}
	}
	Plan.Affected.assign(Affected.begin(), Affected.end());
	// Fresh rows are compared after the current preview has been decorated.
	// Both retained and replacement routes publish adornment and accessibility state.
	Plan.Properties = true;
	Plan.Events = true;
	return Plan;
}

bool TDesignerShell::PublishChange(const TDocumentChangeEnvelope& Envelope)
{
	const auto ModuleLease = FormComponents_;
	TDispatchScope PublicationLifetime(GetContext());
	(void)ModuleLease;
	auto Projection = PrepareProjection(*Session_, false);
	if (Projection.Failure || !Projection.Retained)
	{
		Present(std::move(Projection));
		return false;
	}
	auto Plan = PrepareEffects(Envelope, Projection.Presentation);
	if (Plan.FullReason != TShellFullReason::None)
		Projection = PrepareProjection(*Session_);
	Present(std::move(Projection), &Plan);
	return true;
}
