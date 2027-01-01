bool TListView::GetOwnerData() const
{
	GetContext().CheckThread();
	return List_->OwnerData;
}

void TListView::SetOwnerData(bool Value)
{
	SetReportOption(&Detail::TListReportOptions::OwnerData, Value, true);
}

bool TListView::GetAllowColumnReorder() const
{
	GetContext().CheckThread();
	return List_->AllowColumnReorder;
}

void TListView::SetAllowColumnReorder(bool Value)
{
	SetReportOption(&Detail::TListReportOptions::AllowColumnReorder, Value, false);
}

HWND TListView::AdditionalTabStop() const
{
	if (GetHeaderTabStop() && GetStyle() == TListViewStyle::Report && GetShowColumnHeaders() && GetTabStop())
		return ListView_GetHeader(GetHandle());
	return nullptr;
}

bool TListView::GetHeaderTabStop() const
{
	GetContext().CheckThread();
	return List_->HeaderTabStop;
}

void TListView::SetHeaderTabStop(bool Value)
{
	SetReportOption(&Detail::TListReportOptions::HeaderTabStop, Value, false);
}

bool TListView::GetReadOnly() const
{
	GetContext().CheckThread();
	return List_->ReadOnly;
}

void TListView::SetReadOnly(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (List_->ReadOnly == Value)
		return;
	List_->ReadOnly = Value;
	ProjectReadOnly(*this);
}

bool TListView::CanEditLabels() const
{
	return !List_->ReadOnly && GetMode() == TCreationMode::Runtime;
}

void TListView::ProjectReadOnly(TComponent& Target)
{
	auto& List = static_cast<TListView&>(Target);
	const auto Window = List.GetHandle();
	if (!Window)
		return;
	const bool Editable = List.CanEditLabels();
	const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
	if (((Style & LVS_EDITLABELS) != 0) != Editable)
		SetWindowLongPtrW(Window, GWL_STYLE, Editable ? Style | LVS_EDITLABELS : Style & ~LVS_EDITLABELS);
	if (!Editable && List.List_->EditingRow >= 0)
		List.EndLabelEdit(true);
}

TEvent<TListLabelEdit&>& TListView::GetOnEditing() noexcept
{
	return List_->OnEditing;
}

TEvent<TListLabelEdit&>& TListView::GetOnEdited() noexcept
{
	return List_->OnEdited;
}

bool TListView::BeginLabelEdit(std::string_view Key)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!CanEditLabels() || !HandleAllocated())
		return false;
	const auto Row = Detail::ListIndex(*List_->Content, Key);
	if (Row < 0)
		throw std::invalid_argument("Label editing requires a stored list item.");
	return BeginLabelEdit(Row);
}

bool TListView::BeginLabelEdit(int Row)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!CanEditLabels() || !HandleAllocated())
		return false;
	if (Row < 0 || Row >= GetItemCount())
		throw std::out_of_range("Label editing requires an existing list row.");
	if (List_->Content->Disabled(Row))
		return false;
	const Detail::TCollectionAccess::TListStamp Before(*this);
	::SetFocus(Before.Window);
	if (!Before.NativeModelCurrent() || !CanEditLabels())
		return false;
	return Detail::CallbackSendMessage(Before.Window, LVM_EDITLABELW, Row, 0) != 0;
}

void TListView::EndLabelEdit(bool Cancel)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!HandleAllocated())
		return;
	if (Cancel)
		Detail::CallbackSendMessage(GetHandle(), LVM_CANCELEDITLABEL, 0, 0);
	else if (const auto Editor = ListView_GetEditControl(GetHandle()))
		Detail::CallbackSendMessage(Editor, WM_KEYDOWN, VK_RETURN, 0);
}

bool TListView::EditLabelEvent(int Row, const wchar_t* Text, bool Starting)
{
	const auto Previous = std::exchange(List_->EditingRow, -1);
	const auto Cookie = std::exchange(List_->EditingCookie, 0);
	if (!CanEditLabels() || Row < 0 || Row >= GetItemCount() || List_->Content->Disabled(Row) || (!Starting && (!Text || Previous != Row)))
		return false;
	const Detail::TCollectionAccess::TListStamp Before(*this);
	const bool Virtual = List_->OwnerData;
	const auto Identity = Virtual ? 0 : Before.Data->Cookies[Row];
	if (!Starting && Cookie != Identity)
		return false;
	TListLabelEdit Edit;
	Edit.Row = Row;
	if (Virtual && !List_->OnEdited.GetReceiver())
		return false;
	if (!Virtual)
		Edit.Key = Before.Data->Items.Get(Row).Key;
	if (!Starting)
		Edit.Text = Text;
	else if (!Virtual)
		Edit.Text = Before.Data->Items.Get(Row).Text;
	else
	{
		// The native editor has already requested the primary label from the provider.
		const auto Editor = ListView_GetEditControl(Before.Window);
		Edit.Text.resize(GetWindowTextLengthW(Editor) + 1);
		Edit.Text.resize(GetWindowTextW(Editor, Edit.Text.data(), static_cast<int>(Edit.Text.size())));
	}
	Detail::ApplicationCallback(
		[&]
		{
			(Starting ? List_->OnEditing : List_->OnEdited).Invoke(Edit);
		});
	if (!Edit.Allow || !Before.NativeCurrent() || !CanEditLabels())
		return false;
	if (Virtual)
	{
		if (!Before.NativeModelCurrent())
			return false;
	}
	else if (List_->OwnerData || Row >= GetItemCount() || List_->Content->Cookies[Row] != Identity)
		return false;
	if (Starting)
	{
		List_->EditingRow = Row;
		List_->EditingCookie = Identity;
		return true;
	}
	if (Virtual)
	{
		UpdateItems(Row, Row);
		return true;
	}
	const auto Values = List_->Content->Items.GetValues();
	if (Edit.Text != Values[Row].Text)
	{
		std::vector<TListViewItem> Rows(Values.begin(), Values.end());
		Rows[Row].Text = std::move(Edit.Text);
		auto Prepared = Detail::TCollectionAccess::PrepareList(*this);
		Prepared->Items = TListItemCollection(Rows);
		Detail::TCollectionAccess::FinishList(*this, *Prepared);
		Detail::TCollectionAccess::PublishList(*this, *Prepared);
		Detail::TCollectionAccess::ProjectListNoThrow(
			*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Label, false, Row);
	}
	return true;
}

bool TListView::GetGridLines() const
{
	GetContext().CheckThread();
	return GridLines_;
}

void TListView::SetGridLines(bool Value)
{
	CheckMutable();
	if (Value == GridLines_)
		return;
	GridLines_ = Value;
	ProjectGridLines(*this);
}

void TListView::ProjectGridLines(TComponent& Target)
{
	auto& List = static_cast<TListView&>(Target);
	if (auto Window = List.GetHandle())
		ListView_SetExtendedListViewStyleEx(Window, LVS_EX_GRIDLINES, List.GridLines_ ? LVS_EX_GRIDLINES : 0);
}

bool TListView::GetLabelTips() const
{
	GetContext().CheckThread();
	return List_->LabelTips;
}

void TListView::SetLabelTips(bool Value)
{
	SetReportOption(&Detail::TListReportOptions::LabelTips, Value, false);
}

bool TListView::GetHideSelection() const
{
	GetContext().CheckThread();
	return List_->HideSelection;
}

void TListView::SetHideSelection(bool Value)
{
	SetReportOption(&Detail::TListReportOptions::HideSelection, Value, true);
}

bool TListView::GetCheckBoxes() const
{
	GetContext().CheckThread();
	return List_->CheckBoxes;
}

void TListView::SetCheckBoxes(bool Value)
{
	SetReportOption(&Detail::TListReportOptions::CheckBoxes, Value, false);
}

TEvent<TListDataArgs&>& TListView::GetOnData() noexcept
{
	return List_->OnData;
}

TEvent<TListFindArgs&>& TListView::GetOnDataFind() noexcept
{
	return List_->OnDataFind;
}

TEvent<int, int>& TListView::GetOnDataHint() noexcept
{
	return List_->OnDataHint;
}

TEvent<int, int, bool>& TListView::GetOnRowSelectionChange() noexcept
{
	return List_->OnRowSelectionChange;
}

TEvent<int>& TListView::GetOnColumnClick() noexcept
{
	return List_->OnColumnClick;
}

TEvent<int, TPixelPoint>& TListView::GetOnColumnRightClick() noexcept
{
	return List_->OnColumnRightClick;
}

TEvent<TListColumnReorder&>& TListView::GetOnColumnReordering() noexcept
{
	return List_->OnColumnReordering;
}

TEvent<int>& TListView::GetOnColumnDragged() noexcept
{
	return List_->OnColumnDragged;
}

TEvent<int, int>& TListView::GetOnColumnWidthChanged() noexcept
{
	return List_->OnColumnWidthChanged;
}

TEvent<int, bool>& TListView::GetOnItemChecked() noexcept
{
	return List_->OnItemChecked;
}

void TListView::SetReportOption(bool Detail::TListReportOptions::* Field, bool Value, bool Recreate)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if ((*List_).*Field == Value)
		return;
	auto Prepared = Detail::TCollectionAccess::PrepareList(*this);
	(*Prepared).*Field = Value;
	Detail::TCollectionAccess::FinishList(*this, *Prepared);
	Detail::TCollectionAccess::PublishList(*this, *Prepared);
	Detail::TCollectionAccess::ProjectListNoThrow(*this, Detail::TNativePublicationPurpose::SourceChange,
		Recreate ? Detail::TCollectionAccess::TListProjection::Recreate : Detail::TCollectionAccess::TListProjection::Whole);
}

int TListView::GetItemCount() const
{
	GetContext().CheckThread();
	return List_->OwnerData ? List_->VirtualCount : static_cast<int>(List_->Content->Items.GetCount());
}

void TListView::SetItemCount(int Count)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!List_->OwnerData)
		throw std::logic_error("SetItemCount requires OwnerData.");
	if (Count < 0)
		throw std::out_of_range("Negative virtual list size.");
	if (Count == List_->VirtualCount)
		return;
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	const int Previous = List_->VirtualCount;
	Detail::TCollectionAccess::TListStamp Stamp(*this);
	if (List_->EditingRow >= Count)
	{
		List_->EditingRow = -1;
		EndLabelEdit(true);
		if (!Stamp.NativeModelCurrent())
			return;
	}
	List_->ResizeVirtualRows(*this, Count);
	Detail::TNativeAccessibilityAccess::SourceChanged(*this, TAccessibleChangeKind::Structure);
	if (!Stamp.Window)
		return;

	// Count publication is tied to this window and its row domain. A display callback may change the image list independently.
	const auto Current = [&]
	{
		return Stamp.NativeCurrent() && Stamp.State->OwnerData && Stamp.State->VirtualCount == Count;
	};
	Detail::TWidgetSuppression Quiet(Stamp.Widget);
	Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
	const auto Ok = Detail::CallbackSendMessage(Stamp.Window, LVM_SETITEMCOUNT, Count, LVSICF_NOINVALIDATEALL | LVSICF_NOSCROLL);
	if (!Current())
		return;
	if (!Ok)
		List_->ResizeVirtualRows(*this, Previous);
	const Detail::TCollectionAccess::TListStamp Actual(*this);
	if (!Detail::ReadVirtualRowState(Actual, LVIS_FOCUSED | (Count < Previous || !Ok ? LVIS_SELECTED : 0)))
		return;
	Detail::ListResult(Ok != FALSE, "Native list refused the row count.");
}

void TListView::UpdateItems(int First, int Last)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (First < 0 || Last < First || Last >= GetItemCount())
		throw std::out_of_range("Invalid list update range.");
	if (GetHandle())
		Detail::ListResult(ListView_RedrawItems(GetHandle(), First, Last), "List row invalidation failed.");
	if (GetOwnerData())
		Detail::TNativeAccessibilityAccess::SourceChanged(*this, TAccessibleChangeKind::Properties);
}

void TListView::UpdateAll()
{
	const int Count = GetItemCount();
	if (Count)
		UpdateItems(0, Count - 1);
}

namespace Detail
{
	namespace
	{
		std::optional<TListRowSelection> PendingVirtualSelection(const TListView& C)
		{
			if (C.HandleAllocated() && TWidgetAccess::State(C)->Suppression)
				return NativeVirtualSelection(TCollectionAccess::TListStamp(*const_cast<TListView*>(&C)));
			return {};
		}
	}

	std::vector<TListSelectionRange> TListViewAccessibilityAccess::SelectedRanges(const TListView& C)
	{
		if (auto Rows = PendingVirtualSelection(C))
			return std::move(Rows->Ranges);
		return C.List_->VirtualSelection.Ranges;
	}
}

std::vector<int> TListView::GetSelectedRows() const
{
	GetContext().CheckThread();
	if (List_->OwnerData)
	{
		if (auto Selection = Detail::PendingVirtualSelection(*this))
			return Selection->Rows();
		return List_->VirtualSelection.Rows();
	}
	std::vector<int> Rows;
	for (const auto& Key : List_->Current->Keys)
		Rows.push_back(Detail::ListIndex(*List_->Content, Key));
	return Rows;
}

void TListView::SetSelectedRows(std::span<const int> Rows)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	std::vector<int> Sorted;
	if (!std::ranges::is_sorted(Rows))
	{
		Sorted.assign(Rows.begin(), Rows.end());
		std::ranges::sort(Sorted);
		Rows = Sorted;
	}
	if ((!MultiSelect_ && Rows.size() > 1) || std::adjacent_find(Rows.begin(), Rows.end()) != Rows.end())
		throw std::invalid_argument("Invalid list row selection.");
	if (!Rows.empty() && (Rows.front() < 0 || Rows.back() >= GetItemCount()))
		throw std::out_of_range("List row is unavailable.");
	if (!List_->OwnerData)
	{
		TListViewSelection Next;
		Next.FocusedKey = List_->Current->FocusedKey;
		for (int Row : Rows)
			Next.Keys.push_back(List_->Content->Items.Get(Row).Key);
		if (!Next.Keys.empty())
			Next.PrimaryKey = Next.Keys.front();
		SetCurrentSelection(Next);
		return;
	}
	Detail::TListRowSelection Selection;
	for (int Row : Rows)
		Selection.Append(Row);
	const Detail::TCollectionAccess::TListStamp Stamp(*this);
	if (Stamp.Window && !Detail::ReadVirtualRowState(Stamp, LVIS_SELECTED))
		return;
	if (List_->VirtualSelection == Selection)
		return;
	if (Stamp.Window)
	{
		if (!Detail::WriteVirtualSelection(Stamp, std::move(Selection), List_->VirtualSelection))
			return;
	}
	else
		List_->VirtualSelection = std::move(Selection);
	Detail::TNativeAccessibilityAccess::SourceChanged(*this, TAccessibleChangeKind::Selection);
}

int TListView::GetFocusedRow() const
{
	GetContext().CheckThread();
	if (!List_->OwnerData)
		return Detail::ListIndex(*List_->Content, List_->Current->FocusedKey);
	if (HandleAllocated() && Detail::TWidgetAccess::State(*this)->Suppression)
	{
		if (const auto Focus = Detail::NativeVirtualFocus(Detail::TCollectionAccess::TListStamp(*const_cast<TListView*>(this))))
			return *Focus;
	}
	return List_->VirtualFocus;
}

void TListView::SetFocusedRow(int Row)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Row < -1 || Row >= GetItemCount())
		throw std::out_of_range("List row is unavailable.");
	if (!List_->OwnerData)
	{
		auto Next = GetCurrentSelection();
		Next.FocusedKey = Row < 0 ? std::string{} : List_->Content->Items.Get(Row).Key;
		SetCurrentSelection(Next);
		return;
	}
	const Detail::TCollectionAccess::TListStamp Stamp(*this);
	if (!Stamp.Window)
	{
		List_->VirtualFocus = Row;
		return;
	}
	const int Previous = List_->VirtualFocus;
	if (Detail::WriteVirtualFocus(Stamp, Row) && Previous != List_->VirtualFocus)
		Detail::TNativeAccessibilityAccess::SourceChanged(*this, TAccessibleChangeKind::State);
}

void TListView::EnsureVisible(int Row)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Row < 0 || Row >= GetItemCount())
		throw std::out_of_range("List row is unavailable.");
	if (GetHandle())
		Detail::ListResult(ListView_EnsureVisible(GetHandle(), Row, FALSE), "List item visibility failed.");
}

std::vector<int> TListView::GetColumnOrder() const
{
	GetContext().CheckThread();
	if (!List_->ColumnOrder.empty())
		return List_->ColumnOrder;
	std::vector<int> Order(List_->Content->Columns.GetCount());
	for (size_t I = 0; I < Order.size(); ++I)
		Order[I] = static_cast<int>(I);
	return Order;
}

void TListView::SetColumnOrder(std::span<const int> Order)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Order.size() != GetColumns().GetCount())
		throw std::invalid_argument("Invalid column order length.");
	std::vector<bool> Seen(Order.size());
	for (int Index : Order)
	{
		if (Index < 0 || static_cast<size_t>(Index) >= Order.size() || Seen[Index])
			throw std::invalid_argument("Invalid column order.");
		Seen[Index] = true;
	}
	std::vector<int> Next(Order.begin(), Order.end());
	Detail::TCollectionAccess::TListStamp Stamp(*this);
	if (Stamp.Window && Style_ == TListViewStyle::Report)
	{
		const auto Ok = Stamp.Query(LVM_SETCOLUMNORDERARRAY, Next.size(), reinterpret_cast<LPARAM>(Next.data()));
		if (!Ok)
			return;
		Detail::ListResult(*Ok != FALSE, "Native list column order failed.");
	}
	List_->ColumnOrder.swap(Next);
}

namespace
{
	bool HasNativeListColumn(TListViewStyle Style, int Column)
	{
		return Style == TListViewStyle::Report || (Style == TListViewStyle::List && Column == 0);
	}
}

int TListView::GetColumnWidth(int Column) const
{
	const auto& Definition = GetColumns().Get(Column);
	if (Definition.Width >= 0 || !GetHandle() || !HasNativeListColumn(Style_, Column))
		return Definition.Width;
	return PixelsToLogical(TPixelSize{ GetColumnPixelWidth(Column), 0 }, *GetWindowDpi()).Width;
}

int TListView::GetColumnPixelWidth(int Column) const
{
	(void)GetColumns().Get(Column);
	if (!GetHandle() || !HasNativeListColumn(Style_, Column))
		throw std::logic_error("Pixel widths require a column displayed in Report or List view.");
	return ListView_GetColumnWidth(GetHandle(), Column);
}

void TListView::SetColumnWidth(int Column, int Width)
{
	ChangeColumnWidth(Column, Width, std::nullopt);
}

void TListView::SetColumnPixelWidth(int Column, int Pixels)
{
	CheckMutable();
	if (Pixels < 0)
		throw std::out_of_range("A pixel width must be nonnegative.");
	if (!GetHandle() || !HasNativeListColumn(Style_, Column))
		throw std::logic_error("Pixel widths require a column displayed in Report or List view.");
	ChangeColumnWidth(Column, PixelsToLogical(TPixelSize{ Pixels, 0 }, *GetWindowDpi()).Width, Pixels);
}

void TListView::ChangeColumnWidth(int Column, int Width, std::optional<int> Pixels)
{
	TDispatchScope Scope(GetContext());
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	CheckMutable();
	const auto Definitions = GetColumns();
	const auto Previous = Definitions.Get(Column).Width;
	const auto Dpi = GetWindowDpi();
	std::vector<int> Exact;
	if (Dpi && Dpi == List_->ExactColumnDpi)
		Exact = List_->ExactColumnPixels;
	if (Pixels && Exact.empty())
		Exact.resize(Definitions.GetCount(), -1);
	const auto PreviousPixels = Exact.empty() ? -1 : Exact[Column];
	if (Previous == Width && PreviousPixels == Pixels.value_or(-1))
		return;
	if (!Exact.empty())
		Exact[Column] = Pixels.value_or(-1);
	auto Values = Definitions.GetValues();
	std::vector<TListViewColumn> Changed(Values.begin(), Values.end());
	Changed[Column].Width = Width;
	auto Prepared = Detail::TCollectionAccess::PrepareList(*this);
	Prepared->Columns = TListColumnCollection(Changed);
	if (Dpi)
		(void)Detail::ListFixedWidthPixels(Prepared->Columns, *Dpi, Exact);
	Detail::TCollectionAccess::FinishList(*this, *Prepared);
	Detail::TCollectionAccess::PublishList(*this, *Prepared);
	List_->ExactColumnDpi = Dpi;
	List_->ExactColumnPixels.swap(Exact);
	if (GetHandle())
	{
		const Detail::TCollectionAccess::TListStamp Stamp(*this);
		Detail::TCollectionAccess::ArrangeList(*this);
		if (Stamp.Current() && List_->InstalledColumns == Definitions)
			List_->InstalledColumns = Stamp.Data->Columns;
	}
}

int TListView::GetContextRow() const
{
	GetContext().CheckThread();
	return List_->ContextRow;
}

bool TListView::GetItemChecked(int Row) const
{
	GetContext().CheckThread();
	if (!List_->CheckBoxes)
		throw std::logic_error("List checkboxes are disabled.");
	return List_->CheckedKeys.contains(List_->Content->Items.Get(Row).Key);
}

void TListView::SetItemChecked(int Row, bool Checked)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetItemChecked(Row) == Checked)
		return;
	const auto& Key = List_->Content->Items.Get(Row).Key;
	if (Checked)
		List_->CheckedKeys.insert(Key);
	else
		List_->CheckedKeys.erase(Key);
	Detail::TCollectionAccess::TListStamp Stamp(*this);
	if (Stamp.Window)
	{
		LVITEMW Item{};
		Item.stateMask = LVIS_STATEIMAGEMASK;
		Item.state = INDEXTOSTATEIMAGEMASK(Checked ? 2 : 1);
		const auto Ok = Stamp.Query(LVM_SETITEMSTATE, Row, reinterpret_cast<LPARAM>(&Item));
		if (!Ok)
			return;
		Detail::ListResult(*Ok != FALSE, "Native list check state failed.");
	}
	if (IsApplicationReady())
		List_->OnItemChecked.Invoke(Row, Checked);
}
