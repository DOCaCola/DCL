TListView::TListView(TConstructionKey Key, TListViewStyle Style)
	: TWinControl(Key, TNativeKind::ListView, TConstructionModes::RuntimeAndDesign)
	, Style_(Style)
	, List_(std::make_shared<Detail::TListViewState>(*this))
	, OnSelectionChange_(*this)
	, OnActivate_(*this)
	, OnBackgroundClick_(*this)
	, OnItemDrag_(*this)
{
	Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Notification);
	Detail::ValidateListStyle(static_cast<int>(Style));
	Detail::TDockingState::PropertiesOf(*this).Feedback = Detail::TListItemTracking::Feedback;
	auto Data = std::make_shared<Detail::TListContent>();
	if (Style == TListViewStyle::Report)
		Data->Columns = Detail::TListDataDefaults::Columns();
	Data->Items = Detail::TListDataDefaults::Items();
	Data->Groups = Detail::TListDataDefaults::Groups();
	Data->Index = Detail::IndexListData(Data->Columns, Data->Items, Data->Groups, false);
	Data->Accessible = Detail::PrepareListAccessibleMembers(*this, *Data, nullptr, Style == TListViewStyle::Report);
	List_->Content = std::move(Data);
}

DWORD TListView::AdditionalWindowStyle() const noexcept
{
	DWORD Style = Detail::ListViewId(Style_) | LVS_SHAREIMAGELISTS;
	if (Detail::TCollectionAccess::UsesOwnerData(*this))
		Style |= LVS_OWNERDATA;
	if (!MultiSelect_)
		Style |= LVS_SINGLESEL;
	if (!List_->HideSelection)
		Style |= LVS_SHOWSELALWAYS;
	if (Style_ == TListViewStyle::Report && !ShowColumnHeaders_)
		Style |= LVS_NOCOLUMNHEADER;
	if (Style_ == TListViewStyle::Icon || Style_ == TListViewStyle::SmallIcon)
		Style |= LVS_AUTOARRANGE;
	return Style;
}

void TListView::SizeNativeIntrinsic()
{
	Detail::TCollectionAccess::ArrangeList(*this);
}

TListView::~TListView() noexcept
{
	if (const auto Drag = List_->ItemTracking)
		Drag->End();
	Detail::TCollectionAccess::Destroy(*this);
	if (auto Error = std::exchange(List_->ProjectionFailure, {}))
		Detail::TCollectionAccess::ReportDeferred(*this, Error);
}

TListViewStyle TListView::GetStyle() const
{
	GetContext().CheckThread();
	return Style_;
}

bool TListView::GetShowColumnHeaders() const
{
	GetContext().CheckThread();
	return ShowColumnHeaders_;
}

bool TListView::GetMultiSelect() const
{
	GetContext().CheckThread();
	return MultiSelect_;
}

TListViewSelection TListView::GetCurrentSelection() const
{
	GetContext().CheckThread();
	return *List_->Current;
}

std::optional<TListViewSelectionChangeContext> TListView::GetSelectionChangeContext() const
{
	GetContext().CheckThread();
	return List_->NotificationContext;
}

std::optional<TLogicalSize> TListView::GetIconSpacing() const
{
	GetContext().CheckThread();
	return IconSpacing_;
}

TListColumnCollection TListView::GetColumns() const
{
	GetContext().CheckThread();
	return List_->Content->Columns;
}

TListItemCollection TListView::GetItems() const
{
	GetContext().CheckThread();
	return List_->Content->Items;
}

TListGroupCollection TListView::GetGroups() const
{
	GetContext().CheckThread();
	return List_->Content->Groups;
}

void TListView::SetStyle(TListViewStyle Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	if (Value == Style_)
		return;
	auto P = Detail::TCollectionAccess::PrepareList(*this);
	P->Style = Value;
	Detail::TCollectionAccess::FinishList(*this, *P);
	Detail::TCollectionAccess::PublishList(*this, *P);
	Detail::TCollectionAccess::ProjectListNoThrow(
		*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Recreate);
}

void TListView::SetShowColumnHeaders(bool Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	if (Value == ShowColumnHeaders_)
		return;
	auto P = Detail::TCollectionAccess::PrepareList(*this);
	P->Headers = Value;
	Detail::TCollectionAccess::FinishList(*this, *P);
	Detail::TCollectionAccess::PublishList(*this, *P);
	Detail::TCollectionAccess::ProjectListNoThrow(
		*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Recreate);
}

void TListView::SetMultiSelect(bool Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	if (Value == MultiSelect_)
		return;
	auto P = Detail::TCollectionAccess::PrepareList(*this);
	P->MultiSelect = Value;
	Detail::TCollectionAccess::FinishList(*this, *P);
	Detail::TCollectionAccess::PublishList(*this, *P);
	Detail::TCollectionAccess::ProjectListNoThrow(
		*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Recreate);
}

namespace
{
	void CheckListNavigation(const TListView& C, std::string_view Key)
	{
		const auto* Item = C.FindItem(Key);
		if (!Item)
			throw std::out_of_range("List navigation key is unavailable.");
		if (!Item->Enabled)
			throw std::logic_error("A disabled list item cannot be selected or focused.");
	}
}

void TListView::SetCurrentSelection(const TListViewSelection& Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	if (!MultiSelect_ && (Value.Keys.size() > 1 || (Value.Keys.size() == 1 && Value.PrimaryKey != Value.Keys.front())))
		throw std::invalid_argument("Single-selection list requires its selected key as primary.");
	std::unordered_set<std::string_view> Keys;
	Keys.reserve(Value.Keys.size());
	for (const auto& Key : Value.Keys)
	{
		CheckListNavigation(*this, Key);
		if (!Keys.emplace(Key).second)
			throw std::invalid_argument("Current list selection contains a repeated key.");
	}
	if (!Value.PrimaryKey.empty() && !Keys.contains(Value.PrimaryKey))
		throw std::invalid_argument("Current list primary is not selected.");
	if (!Value.FocusedKey.empty())
		CheckListNavigation(*this, Value.FocusedKey);
	if (Value == *List_->Current)
		return;
	auto P = Detail::TCollectionAccess::PrepareList(*this);
	P->SelectedKeys = Value.Keys;
	P->Selected = Value.PrimaryKey;
	P->Focused = Value.FocusedKey;
	P->Navigation = true;
	Detail::TCollectionAccess::FinishList(*this, *P);
	if (*P->Current == *List_->Current)
		return;
	Detail::TCollectionAccess::PublishList(*this, *P);
	Detail::TCollectionAccess::ProjectListNoThrow(
		*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Navigation);
}

void TListView::SetIconSpacing(std::optional<TLogicalSize> Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	if (Value == IconSpacing_)
		return;
	const bool Recreate = IconSpacing_.has_value() && !Value && Style_ == TListViewStyle::Icon;
	auto P = Detail::TCollectionAccess::PrepareList(*this);
	P->Spacing = Value;
	Detail::TCollectionAccess::FinishList(*this, *P);
	Detail::TCollectionAccess::PublishList(*this, *P);
	Detail::TCollectionAccess::ProjectListNoThrow(*this, Detail::TNativePublicationPurpose::SourceChange,
		Recreate ? Detail::TCollectionAccess::TListProjection::Recreate : Detail::TCollectionAccess::TListProjection::Spacing);
}

void TListView::SetData(const TListColumnCollection& Columns, const TListItemCollection& Items, const TListGroupCollection& Groups)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	const auto Data = List_->Content;
	if (Data->Columns == Columns && Data->Items == Items && Data->Groups == Groups)
		return;
	const bool OnlyColumns = Data->Items == Items && Data->Groups == Groups;
	auto P = Detail::TCollectionAccess::PrepareList(*this);
	P->Columns = Columns;
	P->Items = Items;
	P->Groups = Groups;
	Detail::TCollectionAccess::FinishList(*this, *P);
	const auto Rebuild = P->Rebuild;
	Detail::TCollectionAccess::PublishList(*this, *P);
	Detail::TCollectionAccess::ProjectListNoThrow(*this, Detail::TNativePublicationPurpose::SourceChange,
		OnlyColumns ? Detail::TCollectionAccess::TListProjection::Columns : Detail::TCollectionAccess::TListProjection::Content, Rebuild);
}

void TListView::SetColumns(const TListColumnCollection& Value)
{
	SetData(Value, GetItems(), GetGroups());
}

void TListView::SetItems(const TListItemCollection& Value)
{
	SetData(GetColumns(), Value, GetGroups());
}

void TListView::SetGroups(const TListGroupCollection& Value)
{
	SetData(GetColumns(), GetItems(), Value);
}

const TListViewItem* TListView::FindItem(std::string_view Key) const
{
	GetContext().CheckThread();
	const auto Data = List_->Content;
	const auto I = Detail::ListIndex(*Data, Key);
	return I < 0 ? nullptr : &Data->Items.Get(static_cast<std::size_t>(I));
}

bool TListView::GetGroupCollapsed(std::string_view Key) const
{
	GetContext().CheckThread();
	const auto S = List_;
	const auto Found = S->Content->Index.Groups.find(Key);
	if (Found == S->Content->Index.Groups.end())
		throw std::out_of_range("List group is unavailable.");
	const auto I = Found->second;
	if (GetHandle() && S->Content->ProjectedGroups)
	{
		const Detail::TCollectionAccess::TListStamp Stamp(*const_cast<TListView*>(this));
		Detail::TWidgetSuppression Quiet(Stamp.Widget);
		LVGROUP Group{ sizeof(Group) };
		Group.mask = LVGF_STATE;
		Group.stateMask = LVGS_COLLAPSED;
		const auto Result = Stamp.Send(LVM_GETGROUPINFO, I + 1, reinterpret_cast<LPARAM>(&Group));
		if (!Result)
			Stamp.Require();
		Detail::ListResult(*Result != -1, "List group state readback failed.");
		S->Collapsed[I] = (Group.state & LVGS_COLLAPSED) != 0;
	}
	return S->Collapsed[I] != 0;
}

void TListView::SetGroupCollapsed(std::string_view Key, bool Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	const auto S = List_;
	const auto Found = S->Content->Index.Groups.find(Key);
	if (Found == S->Content->Index.Groups.end())
		throw std::out_of_range("List group is unavailable.");
	const auto I = Found->second;
	if (S->Content->Groups.Get(I).Collapsed == Value && (S->Collapsed[I] != 0) == Value)
		return;
	std::vector<TListViewGroup> Groups(S->Content->Groups.GetValues().begin(), S->Content->Groups.GetValues().end());
	Groups[I].Collapsed = Value;
	auto P = Detail::TCollectionAccess::PrepareList(*this);
	P->Groups = TListGroupCollection(Groups);
	P->Collapse = std::pair{ std::string(Key), Value };
	Detail::TCollectionAccess::FinishList(*this, *P);
	Detail::TCollectionAccess::PublishList(*this, *P);
	Detail::TCollectionAccess::ProjectListNoThrow(
		*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Groups);
}

std::string_view TListView::GetSelectedKey() const
{
	GetContext().CheckThread();
	return List_->Current->PrimaryKey;
}

std::string_view TListView::GetFocusedKey() const
{
	GetContext().CheckThread();
	return List_->Current->FocusedKey;
}

std::string_view TListView::GetConfiguredSelectedKey() const
{
	GetContext().CheckThread();
	return List_->ConfiguredSelected;
}

std::string_view TListView::GetConfiguredFocusedKey() const
{
	GetContext().CheckThread();
	return List_->ConfiguredFocused;
}

int TListView::GetActivatedRow() const
{
	GetContext().CheckThread();
	return List_->OwnerData ? List_->ActivatedRow : Detail::ListIndex(*List_->Content, List_->Activated);
}

std::string_view TListView::GetActivatedKey() const
{
	GetContext().CheckThread();
	return List_->Activated;
}

std::string_view TListView::GetDraggedKey() const
{
	GetContext().CheckThread();
	return List_->Dragged;
}

namespace
{
	void SetListNavigation(TListView& C, std::string_view Key, bool Selected, bool Focused)
	{
		auto P = Detail::TCollectionAccess::PrepareList(C);
		if (!Key.empty())
			CheckListNavigation(C, Key);
		if (Selected)
		{
			P->Selected = Key;
			P->ConfiguredSelected = Key;
			P->SelectedKeys.clear();
			if (!Key.empty())
				P->SelectedKeys.emplace_back(Key);
			P->SelectionMark = Key;
		}
		if (Focused)
		{
			P->Focused = Key;
			P->ConfiguredFocused = Key;
		}
		if (P->Selected == C.GetSelectedKey() && P->ConfiguredSelected == C.GetConfiguredSelectedKey() && P->Focused == C.GetFocusedKey() &&
			P->ConfiguredFocused == C.GetConfiguredFocusedKey() && P->SelectedKeys == C.GetCurrentSelection().Keys)
			return;
		P->Navigation = true;
		Detail::TCollectionAccess::FinishList(C, *P);
		Detail::TCollectionAccess::PublishList(C, *P);
		Detail::TCollectionAccess::ProjectListNoThrow(
			C, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Navigation);
	}
}

void TListView::SetSelectedKey(std::string_view Key)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	SetListNavigation(*this, Key, true, true);
}

void TListView::SetFocusedKey(std::string_view Key)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	SetListNavigation(*this, Key, false, true);
}

void TListView::SetConfiguredSelectedKey(std::string_view Key)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	SetListNavigation(*this, Key, true, false);
}

void TListView::SetConfiguredFocusedKey(std::string_view Key)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	SetListNavigation(*this, Key, false, true);
}

TComponentRef<TImageList> TListView::GetSmallImages() const
{
	GetContext().CheckThread();
	return List_->Images[0];
}

TComponentRef<TImageList> TListView::GetLargeImages() const
{
	GetContext().CheckThread();
	return List_->Images[1];
}

void TListView::SetSmallImages(TComponentRef<TImageList> Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::SetListImages(*this, Value, 0);
}

void TListView::SetLargeImages(TComponentRef<TImageList> Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::SetListImages(*this, Value, 1);
}

void TListView::BeginUpdate()
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::BeginList(*this, true);
}

void TListView::EndUpdate()
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::EndList(*this);
}

const wchar_t* TListView::NativeCreationText() const
{
	return L"";
}

void TListView::ApplyCaption(const std::wstring&)
{
}

std::optional<TContentColorDefaults> TListView::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

void TListView::ApplyNativeContentColors(const Detail::TNativeContentColors& View)
{
	const TComponentRef<TListView> Self(*this);
	const auto Mode = Detail::TNativeContentAccess::DeliveryMode(*this, View);
	Detail::TNativeContentAccess::SendColor(*this, View, LVM_SETBKCOLOR, View.Background->GetProjection().Color);
	if (!Detail::TNativeContentAccess::DeliveryCurrent(
			Self && Detail::TNativeContentAccess::Current(*Self.Get(), View), Mode, "List color delivery was superseded."))
		return;
	Detail::TNativeContentAccess::SendColor(*this, View, LVM_SETTEXTBKCOLOR, View.Background->GetProjection().Color);
	if (!Detail::TNativeContentAccess::DeliveryCurrent(
			Self && Detail::TNativeContentAccess::Current(*Self.Get(), View), Mode, "List color delivery was superseded."))
		return;
	Detail::TNativeContentAccess::SendColor(*this, View, LVM_SETTEXTCOLOR, View.Text->GetProjection().Color);
	if (!Detail::TNativeContentAccess::DeliveryCurrent(
			Self && Detail::TNativeContentAccess::Current(*Self.Get(), View), Mode, "List color delivery was superseded."))
		return;
}

TEvent<>& TListView::GetOnSelectionChange() noexcept
{
	return OnSelectionChange_;
}

TEvent<>& TListView::GetOnActivate() noexcept
{
	return OnActivate_;
}

TEvent<>& TListView::GetOnBackgroundClick() noexcept
{
	return OnBackgroundClick_;
}

TListItemDragMode TListView::GetItemDragMode() const
{
	GetContext().CheckThread();
	return List_->ItemDragMode;
}

void TListView::SetItemDragMode(TListItemDragMode Mode)
{
	CheckMutable();
	Detail::ValidateListDragMode(static_cast<int>(Mode));
	List_->ItemDragMode = Mode;
}

TDropMode TListView::GetDropMode() const
{
	GetContext().CheckThread();
	return List_->DropMode;
}

void TListView::SetDropMode(TDropMode Value)
{
	CheckMutable();
	Detail::ValidateDropMode(static_cast<int>(Value));
	List_->DropMode = Value;
}

TEvent<>& TListView::GetOnItemDrag() noexcept
{
	return OnItemDrag_;
}

const TClassIdentity& TListView::GetClassIdentity() const
{
	return StaticIdentity();
}
