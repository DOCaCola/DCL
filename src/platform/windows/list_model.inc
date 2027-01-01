struct TPreparedList : TListReportOptions
{
	TListViewStyle Style;
	bool Headers = true, MultiSelect = Detail::TListDataDefaults::MultiSelect, Navigation = false;
	std::optional<TLogicalSize> Spacing;
	TListColumnCollection Columns;
	std::vector<int> ExactColumnPixels, ColumnOrder;
	TListItemCollection Items;
	TListGroupCollection Groups;
	std::string Selected = "", Focused = "", ConfiguredSelected = "", ConfiguredFocused = "";
	std::vector<std::string> SelectedKeys;
	std::string SelectionMark;
	std::shared_ptr<const TListViewSelection> Current;
	std::shared_ptr<const TListViewSelection> PreviousCurrent;
	std::optional<std::pair<std::string, bool>> Collapse;
	TComponentRef<TImageList> Images[2];
	std::shared_ptr<TImageProjection> Leases[2];
	std::shared_ptr<TImageState> Sources[2];
	std::uint64_t ImageRevisions[2]{};
	TImageMembershipWrite Membership;
	std::shared_ptr<TListContent> Content;
	std::vector<unsigned char> Collapsed = std::vector<unsigned char>(0);
	std::uint64_t Revision = 0, Generation = 0;
	LPARAM NextCookie = 1;
	bool Rebuild = false, InputMeaning = false;
	std::optional<TListAnchor> Anchor;
};

std::shared_ptr<TPreparedList> TCollectionAccess::PrepareList(TListView& C)
{
	const auto S = C.List_;
	if (S->Revision == UINT64_MAX)
		throw std::overflow_error("List generation exhausted.");
	TWidgetAccess::Reserve(*C.Widget_, 1, 0);
	auto P = std::make_shared<TPreparedList>();
	P->Style = C.Style_;
	P->Headers = C.ShowColumnHeaders_;
	P->MultiSelect = C.MultiSelect_;
	P->Spacing = C.IconSpacing_;
	static_cast<TListReportOptions&>(*P) = *S;
	P->Columns = S->Content->Columns;
	P->Items = S->Content->Items;
	P->Groups = S->Content->Groups;
	P->Selected = S->Current->PrimaryKey;
	P->Focused = S->Current->FocusedKey;
	P->SelectedKeys = S->Current->Keys;
	P->SelectionMark = S->SelectionMark;
	P->PreviousCurrent = S->Current;
	P->ConfiguredSelected = S->ConfiguredSelected;
	P->ConfiguredFocused = S->ConfiguredFocused;
	P->Revision = S->Revision;
	P->Generation = C.Widget_->Generation;
	P->NextCookie = S->NextCookie;
	for (unsigned I = 0; I < 2; ++I)
	{
		P->Images[I] = S->Images[I];
		P->Leases[I] = S->Leases[I];
	}
	return P;
}

void TCollectionAccess::FinishList(TListView& C, TPreparedList& P, std::span<const TProspectiveListImages> Candidates)
{
	const auto S = C.List_;
	const auto Old = S->Content;
	Detail::ValidateListStyle(static_cast<int>(P.Style));
	if (P.Spacing && (P.Spacing->Width < 4 || P.Spacing->Height < 4 || P.Spacing->Width > 65535 || P.Spacing->Height > 65535))
		throw std::out_of_range("Icon spacing requires 4..65535 logical 96 units.");
	if (P.OwnerData && (P.Items.GetCount() || P.Groups.GetCount() || P.CheckBoxes))
		throw std::invalid_argument("Owner data requires application-provided rows without groups or checkboxes.");
	auto Data = std::make_shared<TListContent>();
	Data->Columns = P.Columns;
	Data->Items = P.Items;
	Data->Groups = P.Groups;
	Data->Index = IndexListData(P.Columns, P.Items, P.Groups, false);
	if (P.Style == TListViewStyle::List)
		std::fill(Data->Index.ItemGroups.begin(), Data->Index.ItemGroups.end(), -1);
	else
		Data->ProjectedGroups = P.Groups.GetCount();
	if (const auto Dpi = TLayoutAccess::ProjectionDpi(C))
	{
		if (P.Style == TListViewStyle::Report)
			(void)ListFixedWidthPixels(P.Columns, *Dpi);
		else if (P.Style == TListViewStyle::Icon)
			(void)ProjectListIconSpacing(P.Spacing, *Dpi);
	}
	Data->Cookies.reserve(P.Items.GetCount());
	P.Collapsed.reserve(P.Groups.GetCount());
	for (const auto& Row : P.Items.GetValues())
	{
		if (!Row.Enabled)
			Data->HasDisabled = true;
		if (!Row.Annotation.empty())
			Data->HasAnnotations = true;
		const auto Found = Old->Index.Items.find(Row.Key);
		if (Found != Old->Index.Items.end())
			Data->Cookies.push_back(Old->Cookies[Found->second]);
		else
		{
			if (P.NextCookie == std::numeric_limits<LPARAM>::max())
				throw std::overflow_error("List native identity exhausted.");
			Data->Cookies.push_back(P.NextCookie++);
		}
	}
	const auto Keep = [&](std::string& Key)
	{
		if (!Key.empty() && !Data->Navigable(Key))
			Key.clear();
	};
	Keep(P.Selected);
	Keep(P.Focused);
	Keep(P.ConfiguredSelected);
	Keep(P.ConfiguredFocused);
	Keep(P.SelectionMark);
	std::erase_if(P.SelectedKeys,
		[&](const auto& Key)
		{
			return !Data->Navigable(Key);
		});
	std::sort(P.SelectedKeys.begin(), P.SelectedKeys.end(),
		[&](const auto& A, const auto& B)
		{
			return Data->Index.Items.at(A) < Data->Index.Items.at(B);
		});
	if (!P.MultiSelect)
	{
		if (P.Selected.empty() && !P.SelectedKeys.empty())
			P.Selected = P.SelectedKeys.front();
		P.SelectedKeys.clear();
		if (!P.Selected.empty())
			P.SelectedKeys.push_back(P.Selected);
		P.SelectionMark = P.Selected;
	}
	if (P.MultiSelect && P.SelectionMark.empty())
		P.SelectionMark = !P.Selected.empty() ? P.Selected
			: !P.Focused.empty()              ? P.Focused
			: P.SelectedKeys.empty()          ? std::string{}
											  : P.SelectedKeys.front();
	for (const auto& G : P.Groups.GetValues())
	{
		const auto Found = Old->Index.Groups.find(G.Key);
		bool Collapsed = G.Collapsed;
		if (Found != Old->Index.Groups.end())
		{
			const auto& Before = Old->Groups.Get(Found->second);
			if (Before.Collapsed == G.Collapsed && Before.Collapsible == G.Collapsible)
				Collapsed = S->Collapsed[Found->second] != 0;
		}
		if (P.Collapse && P.Collapse->first == G.Key)
			Collapsed = P.Collapse->second;
		P.Collapsed.push_back(Collapsed);
	}
	const auto Expand = [&](const std::string& Key)
	{
		const auto Found = Data->Index.Items.find(Key);
		if (Found == Data->Index.Items.end())
			return;
		const auto Group = Data->Index.ItemGroups[Found->second];
		bool Needed = P.Navigation;
		const auto Before = Old->Index.Items.find(Key);
		if (Before == Old->Index.Items.end() || Old->Items.Get(Before->second).GroupKey != Data->Items.Get(Found->second).GroupKey)
			Needed = true;
		if (Needed && Group >= 0)
			P.Collapsed[static_cast<std::size_t>(Group)] = false;
	};
	for (const auto& Key : P.SelectedKeys)
		Expand(Key);
	Expand(P.Focused);
	for (unsigned I = 0; I < 2; ++I)
	{
		const auto Ref = P.Images[I];
		if (Ref.GetIdentity() && !Ref)
			throw std::invalid_argument("List image reference expired.");
		P.Leases[I].reset();
		if (auto* Images = Ref.Get())
		{
			C.CheckRelationship(*Images);
			if (C.GetMode() != Images->GetMode())
				throw std::invalid_argument("List image creation modes differ.");
			const auto Candidate = std::find_if(Candidates.begin(), Candidates.end(),
				[&](const auto& V)
				{
					return V.Source.Get() == Images;
				});
			const auto Count = Candidate == Candidates.end() ? Images->GetCount() : Candidate->Count;
			for (const auto& Row : P.Items.GetValues())
				if (Row.ImageIndex && *Row.ImageIndex >= Count)
					throw std::out_of_range("List image is outside its image list.");
			P.Sources[I] = Images->State_;
			P.ImageRevisions[I] = Images->State_->Revision;
			if (const auto Dpi = TLayoutAccess::ProjectionDpi(C))
				P.Leases[I] = Candidate == Candidates.end() ? TImageAccess::Acquire(*Images, *Dpi) : Candidate->View(*Dpi);
		}
	}
	P.Membership = TImageMembershipWrite{};
	P.Membership.Bind(std::weak_ptr<TListViewState>(S), std::array{ S->Images[0], S->Images[1] }, std::array{ P.Images[0], P.Images[1] });
	P.Rebuild = Data->Cookies != Old->Cookies || P.Groups.GetCount() != Old->Groups.GetCount();
	if (!P.Rebuild)
		for (std::size_t I = 0; I < P.Groups.GetCount(); ++I)
			if (P.Groups.Get(I).Key != Old->Groups.Get(I).Key || P.Groups.Get(I).Collapsible != Old->Groups.Get(I).Collapsible)
			{
				P.Rebuild = true;
				break;
			}
	if (P.Rebuild && C.Handle_)
	{
		if (S->Batch)
			P.Anchor = S->AnchorStarted ? S->PendingAnchor : S->AnchorBaseline;
		else
			P.Anchor = CaptureListAnchor(C);
		if (P.Anchor && !Data->Index.Items.contains(P.Anchor->Key))
			P.Anchor.reset();
	}
	if (S->Revision != P.Revision || C.Widget_->Generation != P.Generation || S->Current != P.PreviousCurrent)
		throw std::logic_error("List preparation was superseded.");
	for (unsigned I = 0; I < 2; ++I)
		if (P.Sources[I] && !TImageAccess::Current(P.Images[I], P.Sources[I], P.ImageRevisions[I]))
			throw std::logic_error("List image preparation was superseded.");
	Data->Accessible = PrepareListAccessibleMembers(C, *Data, Old.get(), P.Style == TListViewStyle::Report);
	P.Current = std::make_shared<const TListViewSelection>(TListViewSelection{ P.SelectedKeys, P.Selected, P.Focused });
	P.InputMeaning = static_cast<const TListReportOptions&>(P) != *S || P.Style != C.Style_ || P.Headers != C.ShowColumnHeaders_ ||
		P.MultiSelect != C.MultiSelect_ || P.Columns.GetCount() != Old->Columns.GetCount() || P.Items.GetCount() != Old->Items.GetCount() ||
		P.Groups.GetCount() != Old->Groups.GetCount() || *P.Current != *S->Current;
	for (std::size_t I = 0; !P.InputMeaning && I < P.Items.GetCount(); ++I)
	{
		const auto& A = P.Items.Get(I);
		const auto& B = Old->Items.Get(I);
		P.InputMeaning = A.Key != B.Key || A.Text != B.Text || A.GroupKey != B.GroupKey || A.SubItems != B.SubItems || A.Enabled != B.Enabled;
	}
	for (std::size_t I = 0; !P.InputMeaning && I < P.Groups.GetCount(); ++I)
	{
		const auto& A = P.Groups.Get(I);
		const auto& B = Old->Groups.Get(I);
		P.InputMeaning = A.Key != B.Key || A.Collapsible != B.Collapsible || A.Collapsed != B.Collapsed;
	}
	if (P.Columns != Old->Columns)
	{
		const TListColumnSplice Edit(Old->Columns, P.Columns);
		if (!S->ExactColumnPixels.empty())
		{
			P.ExactColumnPixels.resize(P.Columns.GetCount(), -1);
			for (int I = 0; I < static_cast<int>(P.Columns.GetCount()); ++I)
			{
				const int From = Edit.Previous(I);
				if (From >= 0 && Old->Columns.Get(From).Width == P.Columns.Get(I).Width)
					P.ExactColumnPixels[I] = S->ExactColumnPixels[From];
			}
		}
		if (!S->ColumnOrder.empty())
		{
			for (int I : S->ColumnOrder)
			{
				if (I < Edit.First)
					P.ColumnOrder.push_back(I);
				else if (I >= Edit.First + Edit.Removed)
					P.ColumnOrder.push_back(I - Edit.Removed + Edit.Added);
			}
			for (int I = Edit.First; I < Edit.First + Edit.Added; ++I)
				P.ColumnOrder.insert(P.ColumnOrder.begin() + I, I);
		}
	}
	TWidgetAccess::Reserve(*C.Widget_, 1, P.InputMeaning ? 1u : 0u);
	P.Content = std::move(Data);
	if (!P.Membership.Current())
		throw std::logic_error("List image membership preparation was superseded.");
}

void TCollectionAccess::PublishList(TListView& C, TPreparedList& P) noexcept
{
	const auto S = C.List_;
	if (S->Revision != P.Revision || C.Widget_->Generation != P.Generation || S->Current != P.PreviousCurrent)
		std::terminate();
	const bool MembershipChanged = S->Content->Accessible != P.Content->Accessible;
	P.Membership.Publish();
	for (unsigned I = 0; I < 2; ++I)
	{
		S->Images[I] = P.Images[I];
		S->Leases[I].swap(P.Leases[I]);
	}
	S->ReportMetrics.RowHeight = 0;
	if (S->OwnerData != P.OwnerData || C.Style_ != P.Style || S->Content->Columns.GetCount() != P.Columns.GetCount())
		S->AccessibleRows.clear();
	if (S->OwnerData != P.OwnerData)
	{
		++S->VirtualDomain;
		S->VirtualCount = 0;
		S->VirtualFocus = -1;
		S->VirtualSelection.Ranges.clear();
	}
	if (!P.MultiSelect && !S->VirtualSelection.Ranges.empty())
		S->VirtualSelection.Truncate(S->VirtualSelection.Ranges.front().First + 1);
	if (P.Columns != S->Content->Columns)
	{
		S->ExactColumnPixels.swap(P.ExactColumnPixels);
		S->ColumnOrder.swap(P.ColumnOrder);
	}
	std::erase_if(S->CheckedKeys,
		[&](const auto& Key)
		{
			return !P.Content->Index.Items.contains(Key);
		});
	static_cast<TListReportOptions&>(*S) = P;
	C.Style_ = P.Style;
	C.ShowColumnHeaders_ = P.Headers;
	C.MultiSelect_ = P.MultiSelect;
	C.IconSpacing_ = P.Spacing;
	if (P.Rebuild)
	{
		S->PendingAnchor = std::move(P.Anchor);
		S->AnchorStarted = true;
	}
	S->Content = std::move(P.Content);
	S->Collapsed.swap(P.Collapsed);
	S->Current.swap(P.Current);
	S->SelectionMark.swap(P.SelectionMark);
	S->ConfiguredSelected.swap(P.ConfiguredSelected);
	S->ConfiguredFocused.swap(P.ConfiguredFocused);
	S->RetiredFailureRevision.reset();
	S->NextCookie = P.NextCookie;
	++S->Revision;
	TWidgetAccess::Commit(*C.Widget_, P.InputMeaning);
	S->InputRetirementPending = S->InputRetirementPending || P.InputMeaning;
	if (MembershipChanged)
		TNativeAccessibilityAccess::RetireMissingParts(C, S->Content->Accessible->Published);
}

bool TCollectionAccess::CurrentListPreparation(TListView& C, const TPreparedList& P)
{
	const auto S = C.List_;
	if (S->Revision != P.Revision || C.Widget_->Generation != P.Generation || S->Current != P.PreviousCurrent || !P.Membership.Current())
		return false;
	for (unsigned I = 0; I < 2; ++I)
		if (P.Sources[I])
		{
			if (!TImageAccess::Current(P.Images[I], P.Sources[I], P.ImageRevisions[I]))
				return false;
		}
	return true;
}
