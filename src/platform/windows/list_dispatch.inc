#include "list_item_drag.inc"

namespace
{
	void InvokeListColumn(TListView& List, int Column)
	{
		ApplicationCallback(
			[&]
			{
				List.GetOnColumnClick().Invoke(Column);
			});
	}

	void RequestListReconciliation(TListViewState& State)
	{
		if (State.Requested == UINT64_MAX)
			throw std::overflow_error("List reconciliation revision exhausted.");
		++State.Requested;
	}

	bool ListStateMutation(UINT Message)
	{
		if (WidgetInput(Message) || Message == AccessibilityCommandMessage || TCollectionAccess::ListRawMutation(Message))
			return true;
		switch (Message)
		{
			case WM_SETFOCUS:
			case WM_TIMER:
			case WM_STYLECHANGED:
			case WM_SETFONT:
			case WM_SIZE:
			case WM_ENABLE:
			case LVM_SETITEMCOUNT:
			case LVM_UPDATE:
			case LVM_ARRANGE:
			case LVM_SCROLL:
			case LVM_ENSUREVISIBLE:
			case LVM_SETGROUPMETRICS:
			case LVM_MOVEGROUP:
			case LVM_MOVEITEMTOGROUP:
			case LVM_SETWORKAREAS:
				return true;
			default:
				return false;
		}
	}
}

TCollectionAccess::TListDispatch::TListDispatch(TListView& C, HWND Window, UINT Message)
{
	State_ = C.List_;
	Widget_ = C.Widget_;
	Window_ = Window;
	Generation_ = Widget_->InputMeaning;
	switch (Message)
	{
		case WM_SIZE:
		case WM_SETFONT:
		case WM_DPICHANGED_AFTERPARENT:
		case WM_THEMECHANGED:
		case LVM_SETIMAGELIST:
		case LVM_SETCOLUMNWIDTH:
		case LVM_SETCOLUMNORDERARRAY:
		case WM_NCDESTROY:
			State_->ReportMetrics.RowHeight = 0;
			break;
	}
	Outer_ = State_->DispatchDepth == 0;
	Active_ = C.Handle_ == Window && !C.Suppressed_ && C.IsApplicationReady() && !Widget_->Suppression &&
		!TFormAccess::PresentationDeliveryHeld(C, Message);
	if (Active_)
	{
		if (!State_->OwnerData && ListStateMutation(Message))
			RequestListReconciliation(*State_);
		if (State_->OwnerData &&
			(Message == WM_SIZE || Message == WM_HSCROLL || Message == WM_VSCROLL || Message == WM_MOUSEWHEEL || Message == WM_MOUSEHWHEEL ||
				Message == LVM_SCROLL || Message == LVM_ENSUREVISIBLE))
			RequestListReconciliation(*State_);
	}
	++State_->DispatchDepth;
	Entered_ = true;
	if (Outer_)
	{
		State_->Activate = false;
		State_->Background = false;
		State_->Quiet = false;
		State_->PrimaryInput = false;
		State_->InputContext.reset();
		State_->PendingActivation.clear();
		State_->PendingActivationRow = -1;
	}
}

TCollectionAccess::TListDispatch::~TListDispatch() noexcept
{
	if (Entered_)
		--State_->DispatchDepth;
}

void TCollectionAccess::TListDispatch::Complete()
{
	if (!State_ || !Outer_ || !Active_)
		return;
	auto* C = State_->Self.Get();
	if (!C || C->GetHandle() != Window_ || Widget_->InputMeaning != Generation_ || Widget_->Suppression)
		return;
	const TListStamp Stamp(*C);
	const auto Session = C->Session_;
	const bool Caller = TCallbackFailureScope::HasCaller();
	std::shared_ptr<const TListViewSelection> CompletedSelection = State_->Current;
	const int VirtualActivation = State_->PendingActivationRow;
	std::string Activation;
	bool Changed = false, PublishedChange = false;
	const auto Prepare = [&]
	{
		if (State_->OwnerData)
		{
			PublishedChange = State_->Reconciled != State_->Requested;
			State_->Reconciled = State_->Requested;
			return;
		}
		const auto Requested = State_->Requested;
		if (Requested == State_->Reconciled)
		{
			if (State_->Activate)
				Activation = State_->PendingActivation.empty() ? CompletedSelection->PrimaryKey : State_->PendingActivation;
			State_->PendingActivation.clear();
			return;
		}
		CompletedSelection.reset();
		auto Selected = NativeListSelectedKeys(Stamp);
		if (!Selected)
			return;
		const auto Focused = NativeListFocusIndex(Stamp);
		if (!Focused)
			return;
		const auto Mark = Stamp.SendNative(LVM_GETSELECTIONMARK);
		if (!Mark)
			return;
		ListResult(*Mark >= -1 && *Mark < static_cast<LRESULT>(Stamp.Data->Items.GetCount()), "Native list selection mark differs.");
		auto Collapsed = State_->Collapsed;
		for (std::size_t I = 0; I < Stamp.Data->ProjectedGroups; ++I)
		{
			LVGROUP Group{ sizeof(Group) };
			Group.mask = LVGF_STATE;
			Group.stateMask = LVGS_COLLAPSED;
			const auto Result = Stamp.SendNative(LVM_GETGROUPINFO, I + 1, reinterpret_cast<LPARAM>(&Group));
			if (!Result)
				return;
			ListResult(*Result != -1, "List current group readback failed.");
			Collapsed[I] = (Group.state & LVGS_COLLAPSED) != 0;
		}
		std::string Focus = *Focused < 0 ? "" : Stamp.Data->Items.Get(static_cast<std::size_t>(*Focused)).Key;
		const auto Contains = [&](std::string_view Key)
		{
			return !Key.empty() && std::find(Selected->begin(), Selected->end(), Key) != Selected->end();
		};
		const auto& Previous = *State_->Current;
		std::string Primary = !State_->PrimaryInput && *Selected == Previous.Keys && Focus == Previous.FocusedKey ? Previous.PrimaryKey
			: Contains(Focus)                                                                                     ? Focus
			: Contains(Previous.PrimaryKey)                                                                       ? Previous.PrimaryKey
			: Selected->empty()                                                                                   ? std::string{}
																												  : Selected->front();
		Changed = *Selected != Previous.Keys || Primary != Previous.PrimaryKey;
		TListViewSelection Next{ std::move(*Selected), std::move(Primary), std::move(Focus) };
		auto PreparedSelection = Next == Previous ? State_->Current : std::make_shared<const TListViewSelection>(std::move(Next));
		std::string MarkKey = *Mark < 0 ? "" : Stamp.Data->Items.Get(static_cast<std::size_t>(*Mark)).Key;
		if (State_->Activate)
			Activation = State_->PendingActivation.empty() ? PreparedSelection->PrimaryKey : State_->PendingActivation;
		PublishedChange = PreparedSelection != State_->Current || Collapsed != State_->Collapsed;
		State_->Current = PreparedSelection;
		State_->SelectionMark.swap(MarkKey);
		State_->Collapsed.swap(Collapsed);
		State_->PendingActivation.clear();
		CompletedSelection = std::move(PreparedSelection);
		State_->Reconciled = Requested;
	};
	try
	{
		TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
		Prepare();
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		if (auto* Live = State_->Self.Get())
			TDeferredAccess::Retire(*Live, TDeferredFailureSource::ControlViews);
		if (Caller)
		{
			TProjectionFailureScope::Capture(TDeferredFailureSource::ControlViews);
			std::rethrow_exception(Error);
		}
		Session->ReportDeferred(Error, TDeferredFailureSource::ControlViews);
		return;
	}
	if (!CompletedSelection)
		return;
	if (PublishedChange && Stamp.NativeModelCurrent())
		TNativeAccessibilityAccess::SourceChanged(*C, TAccessibleChangeKind::State);
	const bool Background = State_->Background, Activate = State_->Activate, Quiet = State_->Quiet;
	State_->Background = false;
	State_->Activate = false;
	--State_->DispatchDepth;
	Entered_ = false;
	if (Changed)
	{
		C->SelectionChanged();
		if (!Stamp.NativeModelCurrent() || State_->Current != CompletedSelection)
			return;
	}
	if (Quiet)
		return;

	struct TNotification
	{
		std::shared_ptr<TListViewState> State;
		std::optional<TListViewSelectionChangeContext> Previous;

		~TNotification()
		{
			State->NotificationContext = Previous;
		}
	} Notification{ State_, std::exchange(State_->NotificationContext, State_->InputContext) };

	if (Background)
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				C->OnBackgroundClick_.Invoke();
			});
	if (!Stamp.Current() || State_->Current != CompletedSelection)
		return;
	if (Changed)
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				C->OnSelectionChange_.Invoke();
			});
	if (!Stamp.Current() || State_->Current != CompletedSelection)
		return;
	if (!TControlInputAccess::CompleteClick(*C))
		return;
	if (Activate && !TControlInputAccess::CompleteDouble(*C))
		return;
	if (!Stamp.Current() || State_->Current != CompletedSelection)
		return;
	if (Activate && (!Activation.empty() || (VirtualActivation >= 0 && VirtualActivation < State_->VirtualCount)))
	{
		State_->ActivatedRow = VirtualActivation;
		State_->Activated = std::move(Activation);
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				C->OnActivate_.Invoke();
			});
	}
}

bool TCollectionAccess::UsesOwnerData(const TListView& C)
{
	return C.StoredOwnerData_ || C.List_->OwnerData;
}

int TListViewAccessibilityAccess::ReadData(TListView& C, int Row, int Column, std::span<wchar_t> Text)
{
	if (!Text.empty())
		Text.front() = L'\0';
	TListDataArgs Args{ Row, Column, Text };
	if (C.IsApplicationReady() && C.GetMode() == TCreationMode::Runtime)
	{
		const auto State = C.List_;
		ApplicationCallback(
			[&]
			{
				State->OnData.Invoke(Args);
			});
	}
	if (!Text.empty())
		Text.back() = L'\0';
	return Column ? I_IMAGENONE : Args.ImageIndex;
}

void TCollectionAccess::ListDisplayInfo(TListView& C, NMLVDISPINFOW& Info)
{
	auto& Item = Info.item;
	if (C.List_->OwnerData)
	{
		if (Item.iItem < 0 || Item.iItem >= C.List_->VirtualCount || Item.iSubItem < 0)
			return;
		std::span<wchar_t> Text;
		if ((Item.mask & LVIF_TEXT) && Item.pszText && Item.cchTextMax > 0)
		{
			Text = { Item.pszText, static_cast<size_t>(Item.cchTextMax) };
		}
		const int Image = TListViewAccessibilityAccess::ReadData(C, Item.iItem, Item.iSubItem, Text);
		if (Item.mask & LVIF_IMAGE)
			Item.iImage = Image;
		return;
	}
	const auto& Data = *C.List_->Content;
	if (Item.iItem < 0 || static_cast<std::size_t>(Item.iItem) >= Data.Items.GetCount())
		return;
	const auto Index = static_cast<std::size_t>(Item.iItem);
	const auto& Row = Data.Items.Get(Index);
	if (Item.mask & LVIF_PARAM)
		Item.lParam = Data.Cookies[Index];
	if (Item.mask & LVIF_IMAGE)
		Item.iImage = Row.ImageIndex ? static_cast<int>(*Row.ImageIndex) : I_IMAGENONE;
	if ((Item.mask & LVIF_TEXT) && Item.pszText && Item.cchTextMax > 0)
	{
		std::wstring_view Text;
		if (!Item.iSubItem)
			Text = Row.Text;
		else if (Item.iSubItem > 0 && static_cast<std::size_t>(Item.iSubItem) <= Row.SubItems.size())
			Text = Row.SubItems[Item.iSubItem - 1];
		const auto Count = Text.copy(Item.pszText, static_cast<std::size_t>(Item.cchTextMax - 1));
		Item.pszText[Count] = L'\0';
	}
}

int TCollectionAccess::FindVirtualItem(const TListView& C, const NMLVFINDITEMW& Request)
{
	const auto& Data = *C.List_->Content;
	if (C.List_->OwnerData)
	{
		if (!C.IsApplicationReady() || C.GetMode() != TCreationMode::Runtime || !Request.lvfi.psz ||
			!(Request.lvfi.flags & (LVFI_STRING | LVFI_PARTIAL)))
			return -1;
		TListFindArgs Args{ Request.iStart, Request.lvfi.psz, (Request.lvfi.flags & LVFI_WRAP) != 0 };
		const auto State = C.List_;
		ApplicationCallback(
			[&]
			{
				State->OnDataFind.Invoke(Args);
			});
		return Args.Result >= 0 && Args.Result < State->VirtualCount ? Args.Result : -1;
	}
	const auto Count = static_cast<int>(Data.Items.GetCount());
	const auto& Find = Request.lvfi;
	const auto Start = std::clamp(Request.iStart, 0, Count);
	const auto Matches = [&](int I)
	{
		if (Find.flags & LVFI_PARAM)
			return Data.Cookies[I] == Find.lParam;
		if (!(Find.flags & (LVFI_STRING | LVFI_PARTIAL)) || !Find.psz)
			return false;
		if (Data.Disabled(I))
			return false;
		const auto& Label = Data.Items.Get(I).Text;
		const std::wstring_view Text(Find.psz);
		const auto Length = Find.flags & LVFI_PARTIAL ? std::min(Label.size(), Text.size()) : Label.size();
		return Length == Text.size() &&
			(Text.empty() ||
				CompareStringOrdinal(Label.data(), static_cast<int>(Length), Text.data(), static_cast<int>(Text.size()), TRUE) == CSTR_EQUAL);
	};
	for (int I = Start; I < Count; ++I)
		if (Matches(I))
			return I;
	if (Find.flags & LVFI_WRAP)
		for (int I = 0; I < Start; ++I)
			if (Matches(I))
				return I;
	return -1;
}

// Keep the native disclosure button, separator and hit rectangles. Windows
// uses a light-theme heading ink even when the list uses the dark Explorer theme.
static LRESULT DrawGroupHeading(const TListView& List, const NMLVCUSTOMDRAW& Draw)
{
	const auto& Paint = Draw.nmcd;
	if (Paint.dwDrawStage == CDDS_PREPAINT)
		return CDRF_NOTIFYPOSTPAINT;
	if (Paint.dwDrawStage != CDDS_POSTPAINT)
		return CDRF_DODEFAULT;
	const auto Groups = List.GetGroups();
	const auto Id = Paint.dwItemSpec;
	if (!Id || Id > Groups.GetCount())
		return CDRF_DODEFAULT;
	RECT Label{};
	const HWND Window = List.GetHandle();
	if (!ListView_GetGroupRect(Window, static_cast<int>(Id), LVGGR_LABEL, &Label))
		return CDRF_DODEFAULT;
	const auto& Text = Groups.Get(Id - 1).Text;
	const TCanvasDcScope Save(Paint.hdc);
	SetDCBrushColor(Paint.hdc, ListView_GetBkColor(Window));
	FillRect(Paint.hdc, &Label, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	SetBkMode(Paint.hdc, TRANSPARENT);
	DTTOPTS Options{ sizeof(Options) };
	Options.dwFlags = DTT_TEXTCOLOR;
	Options.crText = SystemColor(COLOR_HOTLIGHT);
	const UINT Flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
	auto Theme = GetWindowTheme(Window);
	if (!Theme ||
		FAILED(DrawThemeTextEx(Theme, Paint.hdc, LVP_GROUPHEADER, Groups.Get(Id - 1).Collapsed ? LVGH_CLOSE : LVGH_OPEN, Text.data(),
			static_cast<int>(Text.size()), Flags, &Label, &Options)))
	{
		SetTextColor(Paint.hdc, Options.crText);
		DrawTextW(Paint.hdc, Text.data(), static_cast<int>(Text.size()), &Label, Flags);
	}
	return CDRF_DODEFAULT;
}

// Native painting owns the label, image, focus and selection. Add the annotation
// in the remaining part of column zero after the native item has been drawn.
static LRESULT DrawListItem(const TListView& List, NMLVCUSTOMDRAW& Draw, const std::optional<RECT>& Line)
{
	const auto& Paint = Draw.nmcd;
	if (Draw.dwItemType == LVCDI_GROUP && DarkModeEnabled())
		return DrawGroupHeading(List, Draw);
	if (Paint.dwDrawStage == CDDS_PREPAINT)
		return CDRF_NOTIFYITEMDRAW | (Line ? CDRF_NOTIFYPOSTPAINT : 0);
	if (Paint.dwDrawStage == CDDS_POSTPAINT && Line)
	{
		const auto Old = SetDCBrushColor(Paint.hdc, SystemColor(COLOR_HIGHLIGHT));
		FillRect(Paint.hdc, &*Line, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		SetDCBrushColor(Paint.hdc, Old);
		return CDRF_DODEFAULT;
	}
	if (Draw.dwItemType != LVCDI_ITEM)
		return CDRF_DODEFAULT;
	const auto Items = List.GetItems();
	if (Paint.dwItemSpec >= Items.GetCount())
		return CDRF_DODEFAULT;
	const auto& Row = Items.Get(Paint.dwItemSpec);
	const bool Annotate = !Row.Annotation.empty() && List.GetStyle() == TListViewStyle::Report;
	if (Paint.dwDrawStage == CDDS_ITEMPREPAINT || Paint.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM))
	{
		LRESULT Result = Annotate && Paint.dwDrawStage == CDDS_ITEMPREPAINT ? CDRF_NOTIFYPOSTPAINT : CDRF_DODEFAULT;
		if (!Row.Enabled)
		{
			Draw.clrText = SystemColor(COLOR_GRAYTEXT);
			if (Paint.dwDrawStage == CDDS_ITEMPREPAINT && List.GetStyle() == TListViewStyle::Report)
				Result |= CDRF_NOTIFYSUBITEMDRAW;
		}
		return Result;
	}
	if (!Annotate || Paint.dwDrawStage != CDDS_ITEMPOSTPAINT)
		return CDRF_DODEFAULT;
	RECT Label{};
	const HWND Window = List.GetHandle();
	if (!ListView_GetItemRect(Window, static_cast<int>(Paint.dwItemSpec), &Label, LVIR_LABEL))
		return CDRF_DODEFAULT;
	const int Width = ListView_GetStringWidth(Window, Row.Text.c_str());
	Label.left += Width + MulDiv(5, GetDpiForWindow(Window), 96);
	if (Label.left < Label.right)
	{
		const auto Color = SetTextColor(Paint.hdc, ::Dcl::SystemColor(COLOR_GRAYTEXT));
		const auto Mode = SetBkMode(Paint.hdc, TRANSPARENT);
		DrawTextW(Paint.hdc, Row.Annotation.c_str(), static_cast<int>(Row.Annotation.size()), &Label,
			DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
		SetBkMode(Paint.hdc, Mode);
		SetTextColor(Paint.hdc, Color);
	}
	return CDRF_DODEFAULT;
}

bool TCollectionAccess::ListNotify(TListView& C, const NMHDR& Header, LRESULT& Result)
{
	const auto S = C.List_;
	Result = 0;
	if (Header.code == LVN_BEGINLABELEDITW || Header.code == LVN_ENDLABELEDITW)
	{
		const bool Starting = Header.code == LVN_BEGINLABELEDITW;
		const auto& Item = reinterpret_cast<const NMLVDISPINFOW&>(Header).item;
		Result = Starting;
		const bool Accepted = C.EditLabelEvent(Item.iItem, Item.pszText, Starting);
		// Accepted text has already been projected. Never let the native draft overwrite a handler's amendment.
		Result = Starting && !Accepted;
		return true;
	}
	if (Header.code == LVN_ENDSCROLL && S->OwnerData &&
		(reinterpret_cast<const NMLVSCROLL&>(Header).dx || reinterpret_cast<const NMLVSCROLL&>(Header).dy))
	{
		TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
		return true;
	}
	if (Header.code == LVN_COLUMNCLICK)
	{
		const int Column = reinterpret_cast<const NMLISTVIEW&>(Header).iSubItem;
		InvokeListColumn(C, Column);
		return true;
	}
	if (Header.code == LVN_ODSTATECHANGED || Header.code == LVN_ITEMCHANGED)
	{
		int First, Last;
		UINT Old, New;
		if (Header.code == LVN_ODSTATECHANGED)
		{
			const auto& N = reinterpret_cast<const NMLVODSTATECHANGE&>(Header);
			First = N.iFrom;
			Last = N.iTo;
			Old = N.uOldState;
			New = N.uNewState;
		}
		else
		{
			const auto& N = reinterpret_cast<const NMLISTVIEW&>(Header);
			if (!(N.uChanged & LVIF_STATE))
				return true;
			First = N.iItem < 0 ? 0 : N.iItem;
			Last = N.iItem < 0 ? C.GetItemCount() - 1 : N.iItem;
			Old = N.uOldState;
			New = N.uNewState;
		}
		if (First < 0 || Last < First || Last >= C.GetItemCount())
			return true;
		const UINT Changed = New ^ Old;
		if (S->OwnerData && (Changed & LVIS_FOCUSED))
		{
			if (New & LVIS_FOCUSED)
				S->VirtualFocus = First;
			else if (S->VirtualFocus >= First && S->VirtualFocus <= Last)
				S->VirtualFocus = -1;
		}
		if (S->OwnerData && (Changed & LVIS_FOCUSED) && !(Changed & LVIS_SELECTED))
			TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
		if (Changed & LVIS_SELECTED)
		{
			const bool Selected = (New & LVIS_SELECTED) != 0;
			if (S->OwnerData)
			{
				auto& Rows = S->VirtualSelection;
				if (Selected && !C.GetMultiSelect())
					Rows.Ranges.assign(1, { First, First + 1 });
				else
					Rows.Set(First, Last + 1, Selected);
				TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
				if (S->DispatchDepth && S->Quiet)
					return true;
			}
			const TListStamp Stamp(C);
			ApplicationCallback(
				[&]
				{
					S->OnRowSelectionChange.Invoke(First, Last, Selected);
				});
			if (!Stamp.NativeModelCurrent())
				return true;
			if (S->OwnerData)
			{
				ApplicationCallback(
					[&]
					{
						C.OnSelectionChange_.Invoke();
					});
				return true;
			}
		}
		if (S->CheckBoxes && First == Last && (Changed & LVIS_STATEIMAGEMASK))
		{
			const auto Previous = Old & LVIS_STATEIMAGEMASK;
			const auto Next = New & LVIS_STATEIMAGEMASK;
			const auto UncheckedImage = INDEXTOSTATEIMAGEMASK(1);
			const auto CheckedImage = INDEXTOSTATEIMAGEMASK(2);
			if (!((Previous == UncheckedImage && Next == CheckedImage) || (Previous == CheckedImage && Next == UncheckedImage)))
				return true;
			const bool Checked = Next == CheckedImage;
			if (C.GetItemChecked(First) == Checked)
				return true;
			const auto& Key = S->Content->Items.Get(First).Key;
			if (Checked)
				S->CheckedKeys.insert(Key);
			else
				S->CheckedKeys.erase(Key);
			ApplicationCallback(
				[&]
				{
					S->OnItemChecked.Invoke(First, Checked);
				});
			return true;
		}
	}
	switch (Header.code)
	{
		case LVN_ITEMCHANGED:
		case LVN_ODSTATECHANGED:
		case LVN_INSERTITEM:
		case LVN_DELETEITEM:
		case LVN_DELETEALLITEMS:
			if (!C.Widget_->Suppression && C.Handle_ == Header.hwndFrom && C.IsApplicationReady())
				RequestListReconciliation(*S);
			break;
	}
	if (Header.code == LVN_GETINFOTIPW)
	{
		// The notification structure is an in/out buffer owned by the native control.
		auto& Tip = *reinterpret_cast<NMLVGETINFOTIPW*>(const_cast<NMHDR*>(&Header));
		const auto& Data = *S->Content;
		if (Tip.iItem < 0 || static_cast<std::size_t>(Tip.iItem) >= Data.Items.GetCount() || Tip.cchTextMax <= 0)
			return true;
		const auto Index = static_cast<std::size_t>(Tip.iItem);
		if (!C.StoredOwnerData_ && Data.Cookies[Index] != Tip.lParam)
			return true;
		const auto& Text = Data.Items.Get(Index).ToolTip;
		if (Text.empty())
			return true;
		const auto Count = Text.copy(Tip.pszText, static_cast<std::size_t>(Tip.cchTextMax - 1));
		Tip.pszText[Count] = L'\0';
		return true;
	}
	if (Header.code == LVN_BEGINDRAG)
	{
		// The native control reports a press that moved past the drag threshold.
		const auto& N = *reinterpret_cast<const NMLISTVIEW*>(&Header);
		if (C.GetMode() == TCreationMode::Design || N.iItem < 0 || static_cast<std::size_t>(N.iItem) >= S->Content->Items.GetCount() ||
			S->Content->Disabled(N.iItem))
			return true;
		S->Dragged = S->Content->Items.Get(static_cast<std::size_t>(N.iItem)).Key;
		if (S->ItemDragMode == TListItemDragMode::Automatic && C.GetStyle() == TListViewStyle::Report)
		{
			TListItemTracking::Start(C, N);
			return true;
		}
		if (TControlInputAccess::NativeDrag(C))
			return true;
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				C.OnItemDrag_.Invoke();
			});
		return true;
	}
	if (S->OwnerData && Header.code == LVN_ITEMACTIVATE)
	{
		const int Row = reinterpret_cast<const NMITEMACTIVATE&>(Header).iItem;
		if (Row >= 0 && Row < S->VirtualCount)
		{
			S->Activate = true;
			S->PendingActivationRow = Row;
		}
		return true;
	}
	if (Header.code == NM_CLICK || Header.code == NM_DBLCLK)
	{
		const auto& N = *reinterpret_cast<const NMITEMACTIVATE*>(&Header);
		const auto Index = N.iItem;
		if (S->Content->Disabled(Index))
			return true;
		const auto Release = TControlInputAccess::LeftReleaseAt({ N.ptAction.x, N.ptAction.y });
		if (Header.code == NM_CLICK)
		{
			TControlInputAccess::NativeClickNotification(C, Release);
			return true;
		}
		TControlInputAccess::NativeButtonCompletion(C, Release);
		if (Index >= 0 && static_cast<std::size_t>(Index) < S->Content->Items.GetCount())
		{
			if (!C.StoredOwnerData_)
			{
				const TListStamp Stamp(C);
				LVITEMW Item{};
				Item.mask = LVIF_PARAM;
				Item.iItem = Index;
				const auto Read = Stamp.Query(LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item));
				if (!Read)
					return true;
				ListResult(*Read != FALSE, "Native list activation identity read failed.");
				if (Item.lParam != Stamp.Data->Cookies[static_cast<std::size_t>(Index)])
					return true;
			}
			S->Activate = true;
			if (C.GetMultiSelect())
				S->PendingActivation = S->Content->Items.Get(static_cast<std::size_t>(Index)).Key;
		}
	}
	return true;
}

// Let the native view choose the page boundary or directional neighbor. If that
// item refused focus, continue from its actual position in the displayed order.
static void ContinueListNavigation(const TListStamp& Stamp, WPARAM Key)
{
	const int Refused = std::exchange(Stamp.State->RefusedFocus, -1);
	if (Refused < 0)
		return;
	const bool Back = Key == VK_UP || Key == VK_LEFT || Key == VK_END || Key == VK_PRIOR;
	auto Direction = Key == VK_LEFT ? LVNI_TOLEFT
		: Key == VK_RIGHT           ? LVNI_TORIGHT
		: Key == VK_UP              ? LVNI_ABOVE
		: Key == VK_DOWN            ? LVNI_BELOW
									: LVNI_VISIBLEORDER | (Back ? LVNI_PREVIOUS : 0);
	bool Page = Key == VK_PRIOR || Key == VK_NEXT;
	int Row = Refused;
	do
	{
		const auto Next = Stamp.SendNative(LVM_GETNEXTITEM, Row, Direction);
		if (!Next)
			return;
		Row = static_cast<int>(*Next);
		if (Row < 0)
		{
			// A page ending at the list boundary stops at its last available item.
			if (Page)
			{
				Page = false;
				Direction ^= LVNI_PREVIOUS;
				Row = Refused;
				continue;
			}
			// A refused move at the end can have cleared the previous selection.
			NativeListSelection(Stamp);
			return;
		}
	}
	while (Stamp.Data->Disabled(Row));

	const bool Extend = Stamp.Self.Get()->GetMultiSelect() && (GetKeyState(VK_SHIFT) < 0);
	const bool FocusOnly = GetKeyState(VK_CONTROL) < 0 && !Extend;
	if (!FocusOnly && !Extend && !SetNativeRowState(Stamp, -1, LVIS_SELECTED, 0))
		return;
	const auto Mask = LVIS_FOCUSED | (FocusOnly ? 0 : LVIS_SELECTED);
	if (!SetNativeRowState(Stamp, Row, Mask, Mask))
		return;
	if (!Extend && !FocusOnly && !Stamp.SendNative(LVM_SETSELECTIONMARK, 0, Row))
		return;
	Stamp.SendNative(LVM_ENSUREVISIBLE, Row, FALSE);
}

bool TCollectionAccess::ListMessage(TListView& C, UINT M, WPARAM W, LPARAM L, LRESULT& R)
{
	const auto S = C.List_;
	const auto Widget = C.Widget_;
	if (M == WM_DPICHANGED_AFTERPARENT)
	{
		const TListStamp Stamp(C);
		R = DefSubclassProc(Stamp.Window, M, W, L);
		Stamp.Require();
		C.NativeBounds_ = *C.GetNativeBounds();
		ArrangeList(C);
		return true;
	}
	const bool ForwardHeaderTab = W == VK_TAB && S->HeaderTabStop && S->Header && C.Style_ == TListViewStyle::Report && C.ShowColumnHeaders_ &&
		(GetKeyState(VK_SHIFT) | GetKeyState(VK_CONTROL) | GetKeyState(VK_MENU)) >= 0;
	if (M == WM_GETDLGCODE)
	{
		if (ForwardHeaderTab && GetFocus() == C.Handle_)
		{
			R = DLGC_WANTTAB;
			return true;
		}
		const TListStamp Stamp(C);
		const auto Code = W == VK_ESCAPE ? C.GetDialogCode() : 0;
		if (!Stamp.Current())
		{
			R = 0;
			return true;
		}
		if (W == VK_RETURN || Code)
		{
			R = DefSubclassProc(Stamp.Window, M, W, L) | (W == VK_RETURN ? DLGC_WANTMESSAGE : Code);
			return true;
		}
	}
	if (Widget->Suppression || !C.IsApplicationReady() || C.Suppressed_ || TFormAccess::PresentationDeliveryHeld(C, M))
		return false;
	if (M == WM_NOTIFY && L && reinterpret_cast<const NMHDR*>(L)->hwndFrom == S->Header && S->Header)
	{
		const auto& N = *reinterpret_cast<const NMHEADERW*>(L);
		if (N.hdr.code == HDN_ENDTRACKW || N.hdr.code == HDN_DIVIDERDBLCLICKW)
			S->PendingWidth = N.iItem;
		if (N.hdr.code == HDN_ENDDRAG && N.pitem && (N.pitem->mask & HDI_ORDER))
		{
			const TListStamp Stamp(C);
			HDITEMW Item{};
			Item.mask = HDI_ORDER;
			if (!Header_GetItem(S->Header, N.iItem, &Item) || !Stamp.Current())
			{
				R = TRUE;
				return true;
			}
			if (Item.iOrder != N.pitem->iOrder)
			{
				TListColumnReorder Change{ N.iItem, Item.iOrder, N.pitem->iOrder };
				ApplicationCallback(
					[&]
					{
						S->OnColumnReordering.Invoke(Change);
					});
				if (Change.Cancel || !Stamp.Current())
				{
					R = TRUE;
					return true;
				}
				S->PendingOrder = N.iItem;
			}
		}
		if (N.hdr.code == NM_RCLICK)
		{
			HDHITTESTINFO Hit{};
			const DWORD Pos = GetMessagePos();
			const TPixelPoint Screen{ GET_X_LPARAM(Pos), GET_Y_LPARAM(Pos) };
			Hit.pt = { Screen.X, Screen.Y };
			ScreenToClient(S->Header, &Hit.pt);
			const int Column = static_cast<int>(SendMessageW(S->Header, HDM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)));
			R = Column >= 0 && S->OnColumnRightClick.GetReceiver() ? TRUE : FALSE;
			if (R)
				ApplicationCallback(
					[&]
					{
						S->OnColumnRightClick.Invoke(Column, Screen);
					});
			return true;
		}
	}
	if (M == WM_CHAR && ForwardHeaderTab)
	{
		R = 0;
		return true;
	}
	if ((M == WM_CHAR || M == WM_KEYUP) && W == VK_RETURN)
	{
		R = 0;
		return true;
	}
	if ((M == LVM_SETITEMSTATE || M == LVM_SETITEMINDEXSTATE) && S->DispatchDepth == 1)
	{
		S->Quiet = true;
		// Owner-data lists maintain their ranges from the notifications, even for quiet native writes.
		if (S->OwnerData)
			return false;
		TWidgetSuppression Quiet(Widget);
		const TListStamp Stamp(C);
		R = DefSubclassProc(Stamp.Window, M, W, L);
		Stamp.Require();
		return true;
	}
	if (!WidgetUserInput(M))
		return false;
	if (S->DispatchDepth == 1)
	{
		const bool Navigation = M == WM_KEYDOWN &&
			(W == VK_HOME || W == VK_END || W == VK_LEFT || W == VK_RIGHT || W == VK_UP || W == VK_DOWN || W == VK_PRIOR || W == VK_NEXT ||
				W == VK_SPACE);
		S->PrimaryInput = M == WM_LBUTTONDOWN || M == WM_LBUTTONDBLCLK || M == WM_CHAR || Navigation;
		if (M >= WM_KEYFIRST && M <= WM_KEYLAST)
			S->InputContext = TListViewSelectionChangeContext{ TListViewSelectionOrigin::Keyboard, (GetKeyState(VK_CONTROL) & 0x8000) != 0,
				(GetKeyState(VK_SHIFT) & 0x8000) != 0 };
		else if (M >= WM_MOUSEFIRST && M <= WM_MOUSELAST)
			S->InputContext = TListViewSelectionChangeContext{ TListViewSelectionOrigin::Pointer, (W & MK_CONTROL) != 0, (W & MK_SHIFT) != 0 };
	}
	const TListStamp Stamp(C);
	if (M == WM_KEYDOWN || M == WM_KEYUP || M == WM_SYSKEYDOWN || M == WM_SYSKEYUP || M == WM_CHAR)
	{
		TCustomInput Value{ M == WM_CHAR                  ? TCustomInputKind::Character
				: (M == WM_KEYDOWN || M == WM_SYSKEYDOWN) ? TCustomInputKind::KeyDown
														  : TCustomInputKind::KeyUp };
		Value.Key = static_cast<unsigned>(W);
		Value.Repeat = (L & (static_cast<LPARAM>(1) << 30)) != 0;
		Value.Shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
		Value.Control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
		Value.Alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
		const bool Handled = C.Input(Value);
		if (Handled || !Stamp.Current())
		{
			R = 0;
			return true;
		}
	}
	if (Stamp.Data->HasDisabled)
	{
		if (M == WM_LBUTTONDOWN || M == WM_LBUTTONDBLCLK || M == WM_RBUTTONDOWN || M == WM_RBUTTONDBLCLK)
		{
			LVHITTESTINFO Hit{};
			Hit.pt = { GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			const auto Index = Stamp.SendNative(LVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
			if (!Index || Stamp.Data->Disabled(static_cast<int>(*Index)))
			{
				R = 0;
				return true;
			}
		}
		if (M == WM_KEYDOWN &&
			(W == VK_HOME || W == VK_END || W == VK_LEFT || W == VK_RIGHT || W == VK_UP || W == VK_DOWN || W == VK_PRIOR || W == VK_NEXT))
		{
			S->RefusedFocus = -1;
			R = DefSubclassProc(Stamp.Window, M, W, L);
			if (Stamp.NativeModelCurrent())
				ContinueListNavigation(Stamp, W);
			return true;
		}
	}
	if (M == WM_KEYDOWN && W == VK_F2 && C.CanEditLabels())
	{
		const auto Row = C.GetFocusedRow();
		if (Row >= 0)
		{
			C.BeginLabelEdit(Row);
			R = 0;
			return true;
		}
	}
	if (M == WM_KEYDOWN && ForwardHeaderTab && GetFocus() == Stamp.Window)
	{
		SetFocus(S->Header);
		R = 0;
		return true;
	}
	if ((M == WM_KEYUP && W == VK_APPS) || ((M == WM_KEYDOWN || M == WM_SYSKEYDOWN) && W == VK_F10 && (GetKeyState(VK_SHIFT) & 0x8000)))
	{
		if (TPopupAccess::TRequest{}.Message(C, Stamp.Window, reinterpret_cast<WPARAM>(Stamp.Window), -1))
		{
			R = 0;
			return true;
		}
	}
	if (M == WM_KEYDOWN && W == VK_RETURN)
	{
		S->Activate = (L & (static_cast<LPARAM>(1) << 30)) == 0;
		if (S->OwnerData)
			S->PendingActivationRow = S->VirtualFocus;
		else if (C.GetMultiSelect())
			S->PendingActivation = S->Current->FocusedKey;
		R = 0;
		return true;
	}
	if (M == WM_LBUTTONDOWN && !C.GetOwnerData() && C.HitTest({ GET_X_LPARAM(L), GET_Y_LPARAM(L) }).empty())
	{
		S->Background = true;
		S->PrimaryInput = false;
	}
	return false;
}

bool TCollectionAccess::ListRawMutation(UINT M)
{
	switch (M)
	{
		case WM_SETTEXT:
		case WM_SETREDRAW:
		case LVM_INSERTITEMA:
		case LVM_INSERTITEMW:
		case LVM_SETITEMA:
		case LVM_SETITEMW:
		case LVM_SETITEMTEXTA:
		case LVM_SETITEMTEXTW:
		case LVM_SETITEMSTATE:
		case LVM_SETITEMINDEXSTATE:
		case LVM_DELETEITEM:
		case LVM_DELETEALLITEMS:
		case LVM_INSERTGROUP:
		case LVM_SETGROUPINFO:
		case LVM_REMOVEGROUP:
		case LVM_REMOVEALLGROUPS:
		case LVM_ENABLEGROUPVIEW:
		case LVM_SETIMAGELIST:
		case LVM_INSERTCOLUMNA:
		case LVM_INSERTCOLUMNW:
		case LVM_DELETECOLUMN:
		case LVM_SETCOLUMNWIDTH:
		case LVM_SETCOLUMNA:
		case LVM_SETCOLUMNW:
		case LVM_SETICONSPACING:
		case LVM_SETVIEW:
		case LVM_EDITLABELA:
		case LVM_EDITLABELW:
		case LVM_SORTITEMS:
		case LVM_SORTITEMSEX:
		case LVM_SETCOLUMNORDERARRAY:
		case LVM_SETEXTENDEDLISTVIEWSTYLE:
		case LVM_SETSELECTIONMARK:
			return true;
		default:
			return false;
	}
}

namespace
{
	std::optional<LRESULT> ListHeaderKey(TListView& List, HWND Header, UINT Message, WPARAM Key, LPARAM Argument)
	{
		const bool ContextRequest = Message == WM_CONTEXTMENU && Argument == -1;
		if (!ContextRequest && Message != WM_GETDLGCODE && (Message < WM_KEYFIRST || Message > WM_KEYLAST))
			return {};
		if (!ContextRequest && (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0))
			return {};
		const bool Shift = GetKeyState(VK_SHIFT) < 0;
		if (Message == WM_GETDLGCODE)
		{
			if (Key == VK_TAB)
				return Shift ? DLGC_WANTTAB : 0;
			if (Key == VK_LEFT || Key == VK_RIGHT || Key == VK_SPACE || Key == VK_RETURN || Key == VK_APPS || (Key == VK_F10 && Shift))
				return DLGC_WANTMESSAGE;
			return {};
		}
		if (Message == WM_CHAR && (Key == VK_TAB || Key == VK_SPACE || Key == VK_RETURN))
			return 0;
		if (Message == WM_KEYDOWN && Key == VK_TAB && Shift)
		{
			SetFocus(List.GetHandle());
			return 0;
		}
		const bool Context = ContextRequest || (Message == WM_KEYUP && Key == VK_APPS) ||
			((Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN) && Key == VK_F10 && Shift);
		if (!Context && (Message != WM_KEYDOWN || (Key != VK_LEFT && Key != VK_RIGHT && Key != VK_RETURN && Key != VK_SPACE)))
			return {};
		const int Column = Header_GetFocusedItem(Header);
		if (Column < 0)
			return {};
		if (Context)
		{
			RECT Item{};
			if (!List.GetOnColumnRightClick().GetReceiver() || !Header_GetItemRect(Header, Column, &Item))
				return {};
			POINT Position{ Item.left, Item.bottom };
			ClientToScreen(Header, &Position);
			ApplicationCallback(
				[&]
				{
					List.GetOnColumnRightClick().Invoke(Column, { Position.x, Position.y });
				});
		}
		else if (Key == VK_RETURN || Key == VK_SPACE)
		{
			InvokeListColumn(List, Column);
		}
		else
		{
			HDITEMW Item{};
			Item.mask = HDI_ORDER;
			if (Header_GetItem(Header, Column, &Item))
			{
				const int Order = Item.iOrder + (Key == VK_LEFT ? -1 : 1);
				if (Order >= 0 && Order < Header_GetItemCount(Header))
				{
					const TListStamp Stamp(List);
					Header_SetFocusedItem(Header, Header_OrderToIndex(Header, Order));
					if (Stamp.Current())
						TNativeAccessibilityAccess::SourceChanged(List, TAccessibleChangeKind::State);
				}
			}
		}
		return 0;
	}
}

LRESULT CALLBACK TCollectionAccess::ListHeaderProcedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
{
	switch (Message)
	{
		case HDM_GETITEMCOUNT:
		case HDM_GETITEMRECT:
		case HDM_ORDERTOINDEX:
		case HDM_GETORDERARRAY:
		case HDM_GETFOCUSEDITEM:
		case CCM_GETVERSION:
			return DefSubclassProc(Window, Message, W, L);
	}
	auto& C = *reinterpret_cast<TListView*>(Data);
	const auto Session = C.Session_;
	const auto Widget = C.Widget_;
	const TComponentRef<TListView> Self(C);
	try
	{
		TDispatchScope Scope(C.GetContext());
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		TFormAccess::TPresentationNotification Notification(C, Message);
		if (Message == HDM_SETITEMW || Message == HDM_SETORDERARRAY || Message == WM_WINDOWPOSCHANGED || Message == WM_LBUTTONUP)
			C.List_->ReportMetrics.RowHeight = 0;
		const auto Owned = C.List_->AccessibleHeaderWindow;
		if (!TNativeAccessibilityAccess::DelegatesToSystemProxy(C) && Owned && Owned->Window == Window && Message == WM_GETOBJECT)
			if (const auto Result = TNativeAccessibilityAccess::Expose(C, Window, W, L))
				return *Result;
		if (Owned && Owned->Window == Window && Message == WM_DESTROY)
		{
			TNativeAccessibilityAccess::DestroyingOwned(C, Owned);
			if (!Self || Owned->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
				return 0;
			TNativeAccessibilityAccess::PresentOwned(C, Owned, false);
		}
		if (Message == WM_KILLFOCUS)
			TNativeAccessibilityAccess::FocusLost(C);
		if (C.GetMode() == TCreationMode::Design && !TFormAccess::PrepareInput(C, Window, Message, W, L))
			return 0;
		if (Message == WM_NCDESTROY)
		{
			::Dcl::Detail::RemoveModalPublicationSubclass<ListHeaderProcedure>(Window, Id);
			if (Widget->Header == Window)
				Widget->Header = nullptr;
			if (C.List_->Header == Window)
				C.List_->Header = nullptr;
		}
		else
		{
			if (TWidgetAccess::DispatchStale(*Session, Window, Message, W, L))
				return 0;
			LRESULT Result = 0;
			if (C.Design_ && C.Design_->Projection.Message(C, Window, Message, W, L, Result))
				return Result;
			if (!Widget->Suppression && !C.List_->HeaderInputDepth &&
				((C.GetMode() == TCreationMode::Design && (WidgetUserInput(Message) || Message == WM_CONTEXTMENU)) || Message == HDM_INSERTITEMA ||
					Message == HDM_INSERTITEMW || Message == HDM_SETITEMA || Message == HDM_SETITEMW || Message == HDM_DELETEITEM ||
					Message == HDM_SETORDERARRAY))
				return 0;
		}
		const auto State = C.List_;
		if (C.IsApplicationReady() && !Widget->Suppression && State->Header == Window && (GetWindowLongPtrW(Window, GWL_STYLE) & WS_TABSTOP))
		{
			if (Message == WM_SETFOCUS)
			{
				const auto Result = DefSubclassProc(Window, Message, W, L);
				if (Self && State->Header == Window && GetFocus() == Window && Header_GetFocusedItem(Window) < 0 && Header_GetItemCount(Window) > 0)
					Header_SetFocusedItem(Window, Header_OrderToIndex(Window, 0));
				if (Self && State->Header == Window)
					TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
				return Result;
			}
			if (const auto Result = ListHeaderKey(C, Window, Message, W, L))
				return *Result;
		}
		const bool Input = WidgetUserInput(Message) && C.GetMode() == TCreationMode::Runtime;
		if (Input)
			++State->HeaderInputDepth;
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Input && !--State->HeaderInputDepth && Self && State->Header == Window)
		{
			if (Message == WM_LBUTTONDOWN)
				TrackGestureCapture(Window);
			const int Width = std::exchange(State->PendingWidth, -1);
			const int Moved = std::exchange(State->PendingOrder, -1);
			if (Width >= 0 && static_cast<size_t>(Width) < C.GetColumns().GetCount())
			{
				C.SetColumnPixelWidth(Width, C.GetColumnPixelWidth(Width));
				if (Self)
					ApplicationCallback(
						[&]
						{
							State->OnColumnWidthChanged.Invoke(Width, C.GetColumnWidth(Width));
						});
			}
			if (Moved >= 0 && Self && State->Header == Window)
			{
				std::vector<int> Order(C.GetColumns().GetCount());
				ListResult(
					ListView_GetColumnOrderArray(C.GetHandle(), static_cast<int>(Order.size()), Order.data()), "List column order read failed.");
				State->ColumnOrder.swap(Order);
				ApplicationCallback(
					[&]
					{
						State->OnColumnDragged.Invoke(Moved);
					});
			}
		}
		if (Owned && Owned->Window == Window && Message == WM_NCDESTROY)
		{
			TNativeAccessibilityAccess::DestroyedOwned(Owned);
			if (C.List_->AccessibleHeaderWindow == Owned)
				C.List_->AccessibleHeaderWindow.reset();
		}
		Notification.Complete();
		return Result;
	}
	catch (...)
	{
		if (TFormAccess::PresentationNotificationMessage(Message))
			TFormAccess::FailDpiTransition(C, std::current_exception());
		else
			Session->Report(std::current_exception());
		return 0;
	}
}

namespace
{
	struct TListScrollAxis
	{
		SCROLLINFO Native{ sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS };
		bool Scrollable = false;
		int Last = 0;
	};

	std::array<TListScrollAxis, 2> ReadListScrollAxes(const TListStamp& Stamp)
	{
		std::array<TListScrollAxis, 2> Axes;
		if (!Stamp.Window)
			return Axes;
		const auto Style = GetWindowLongPtrW(Stamp.Window, GWL_STYLE);
		if (!Stamp.Current())
			throw TNativeAccessibleUnavailable{};
		for (unsigned I = 0; I < 2; ++I)
		{
			auto& Axis = Axes[I];
			if (!(Style & (I ? WS_VSCROLL : WS_HSCROLL)))
				continue;
			if (!GetScrollInfo(Stamp.Window, I ? SB_VERT : SB_HORZ, &Axis.Native))
				NativeError("GetScrollInfo accessible ListView");
			if (!Stamp.Current())
				throw TNativeAccessibleUnavailable{};
			const auto Last = static_cast<std::int64_t>(Axis.Native.nMax) - std::max<std::int64_t>(Axis.Native.nPage, 1) + 1;
			Axis.Scrollable = Last > Axis.Native.nMin;
			if (!Axis.Scrollable)
				continue;
			if (Last > INT_MAX || Last < INT_MIN || Axis.Native.nPos < Axis.Native.nMin || Axis.Native.nPos > Last)
				throw std::runtime_error("The native ListView scroll metrics are invalid.");
			Axis.Last = static_cast<int>(Last);
		}
		return Axes;
	}

	struct TListScrollPlan
	{
		std::array<TListScrollAxis, 2> Before;
		std::array<std::optional<int>, 2> Command, Target;
		int X = 0, Y = 0;
	};

	TListScrollPlan PlanListScroll(const TListStamp& Stamp, const TAccessibleRequest& Request)
	{
		if (Request.Part)
			throw std::invalid_argument("ListView scrolling requires its root.");
		TListScrollPlan Plan;
		Plan.Before = ReadListScrollAxes(Stamp);
		const auto Amount = [](TAccessibleScrollAmount Value) -> std::optional<int>
		{
			switch (Value)
			{
				case TAccessibleScrollAmount::None:
					return {};
				case TAccessibleScrollAmount::SmallDecrement:
					return SB_LINEUP;
				case TAccessibleScrollAmount::SmallIncrement:
					return SB_LINEDOWN;
				case TAccessibleScrollAmount::LargeDecrement:
					return SB_PAGEUP;
				case TAccessibleScrollAmount::LargeIncrement:
					return SB_PAGEDOWN;
				default:
					throw std::invalid_argument("Invalid ListView scroll amount.");
			}
		};
		if (Request.Operation == TAccessibleOperation::Scroll)
		{
			const auto* Value = std::get_if<TAccessibleScrollRequest>(&Request.Argument);
			if (!Value)
				throw std::invalid_argument("ListView scrolling requires amounts.");
			Plan.Command = { Amount(Value->Horizontal), Amount(Value->Vertical) };
			for (unsigned I = 0; I < 2; ++I)
				if (Plan.Command[I] && !Plan.Before[I].Scrollable)
					throw std::logic_error("The ListView axis cannot scroll.");
			return Plan;
		}
		const auto* Value = std::get_if<TAccessibleScrollPercent>(&Request.Argument);
		const auto Valid = [](double V)
		{
			return std::isfinite(V) && (V == -1 || (V >= 0 && V <= 100));
		};
		if (!Value || !Valid(Value->Horizontal) || !Valid(Value->Vertical))
			throw std::invalid_argument("Invalid ListView scroll percentage.");
		const std::array Percent{ Value->Horizontal, Value->Vertical };
		for (unsigned I = 0; I < 2; ++I)
		{
			if (Percent[I] == -1)
				continue;
			const auto& Axis = Plan.Before[I];
			if (!Axis.Scrollable)
				throw std::logic_error("The ListView axis cannot scroll.");
			const auto Target =
				static_cast<std::int64_t>(Axis.Native.nMin) + std::llround((Axis.Last - static_cast<double>(Axis.Native.nMin)) * Percent[I] / 100.0);
			Plan.Target[I] = static_cast<int>(Target);
			auto Delta = Target - Axis.Native.nPos;
			// List scrolls in whole columns, but LVM_SCROLL takes a displacement in pixels.
			if (!I && Stamp.Self.Get()->GetStyle() == TListViewStyle::List && Delta)
			{
				const auto Width = Stamp.Query(LVM_GETCOLUMNWIDTH, 0);
				if (!Width)
					throw TNativeAccessibleUnavailable{};
				ListResult(*Width > 0, "The native ListView column width is invalid.");
				Delta *= *Width;
			}
			if (I && Stamp.Self.Get()->GetStyle() == TListViewStyle::Report && Delta)
			{
				const auto Index = Stamp.Query(LVM_GETTOPINDEX);
				if (!Index)
					throw TNativeAccessibleUnavailable{};
				if (*Index < 0 || *Index >= Stamp.Self.Get()->GetItemCount())
					throw std::runtime_error("The native ListView top item is invalid.");
				RECT Bounds{ LVIR_BOUNDS };
				const auto Read = Stamp.Query(LVM_GETITEMRECT, *Index, reinterpret_cast<LPARAM>(&Bounds));
				if (!Read)
					throw TNativeAccessibleUnavailable{};
				ListResult(*Read != FALSE && Bounds.bottom > Bounds.top, "The native ListView row height is invalid.");
				Delta *= static_cast<std::int64_t>(Bounds.bottom) - Bounds.top;
			}
			if (Delta < INT_MIN || Delta > INT_MAX)
				throw std::logic_error("The ListView scroll displacement cannot be represented.");
			if (I)
				Plan.Y = static_cast<int>(Delta);
			else
				Plan.X = static_cast<int>(Delta);
		}
		return Plan;
	}
}

TAccessibleScroll TListViewAccessibilityAccess::Scroll(const TListView& C)
{
	const TListStamp Stamp(*const_cast<TListView*>(&C));
	const auto Axes = ReadListScrollAxes(Stamp);
	TAccessibleScroll Result;
	for (unsigned I = 0; I < 2; ++I)
	{
		const auto& Axis = Axes[I];
		if (!Axis.Scrollable)
			continue;
		const auto Percent = 100.0 * (Axis.Native.nPos - static_cast<double>(Axis.Native.nMin)) / (Axis.Last - static_cast<double>(Axis.Native.nMin));
		const auto View = 100.0 * Axis.Native.nPage / (Axis.Native.nMax - static_cast<double>(Axis.Native.nMin) + 1);
		if (I)
		{
			Result.VerticalScrollable = true;
			Result.VerticalPercent = Percent;
			Result.VerticalViewSize = View;
		}
		else
		{
			Result.HorizontalScrollable = true;
			Result.HorizontalPercent = Percent;
			Result.HorizontalViewSize = View;
		}
	}
	return Result;
}

RECT TListViewAccessibilityAccess::VirtualBounds(TListView& C, int Row, int Column)
{
	const auto Window = C.GetHandle();
	if (!Window)
		return {};
	auto& Metrics = C.List_->ReportMetrics;
	const int TopRow = GetScrollPos(Window, SB_VERT);
	if (!Metrics.RowHeight)
	{
		RECT RowRect{ LVIR_BOUNDS };
		if (!Query(C, Window, LVM_GETITEMRECT, TopRow, reinterpret_cast<LPARAM>(&RowRect)))
			return {};
		Metrics.Columns.resize(C.List_->Content->Columns.GetCount());
		for (size_t I = 0; I < Metrics.Columns.size(); ++I)
			if (!Query(C, C.List_->Header, HDM_GETITEMRECT, I, reinterpret_cast<LPARAM>(&Metrics.Columns[I])))
				return {};
		Metrics.RowHeight = RowRect.bottom - RowRect.top;
		Metrics.FirstY = RowRect.top;
		Metrics.Width = RowRect.right - RowRect.left;
	}
	RECT Client{};
	GetClientRect(Window, &Client);
	const auto Y = Metrics.FirstY + (static_cast<int64_t>(Row) - TopRow) * Metrics.RowHeight;
	if (Row < TopRow || Y >= Client.bottom)
		return {};
	const int X = -GetScrollPos(Window, SB_HORZ);
	RECT R{ X, static_cast<LONG>(Y), X + Metrics.Width, static_cast<LONG>(Y + Metrics.RowHeight) };
	if (Column >= 0)
	{
		const auto& Cell = Metrics.Columns.at(Column);
		R.left = X + Cell.left;
		R.right = X + Cell.right;
	}
	return R;
}

std::pair<int, int> TListViewAccessibilityAccess::Viewport(TListView& C)
{
	const auto Window = C.GetHandle();
	const int Count = C.GetItemCount();
	if (!Count || !Window)
		return {};
	const int First = GetScrollPos(Window, SB_VERT);
	if (First >= Count)
		return {};
	const auto R = VirtualBounds(C, First, -1);
	RECT Client{};
	GetClientRect(Window, &Client);
	const int Height = R.bottom - R.top;
	const int Rows = Height > 0 ? (Client.bottom - R.top + Height - 1) / Height : 0;
	return { First, First + std::clamp(Rows, 0, Count - First) };
}

int TListViewAccessibilityAccess::AdjacentRow(const TListView& C, std::pair<int, int> View, int From, bool Next)
{
	int Best = -1;
	const auto Consider = [&](int Row)
	{
		if (Row >= 0 && (Next ? Row > From : Row < From) && (Best < 0 || (Next ? Row < Best : Row > Best)))
			Best = Row;
	};
	if (View.first < View.second)
	{
		if (Next && From < View.second - 1)
			Consider((std::max)(View.first, From + 1));
		if (!Next && From > View.first)
			Consider((std::min)(View.second - 1, From - 1));
	}
	Consider(C.List_->VirtualFocus);
	Consider(C.List_->VirtualSelection.Adjacent(From, Next));
	return Best;
}

void TListViewAccessibilityAccess::ValidateRequest(TListView& C, const TAccessibleRequest& Request)
{
	const auto S = C.List_;
	const auto Members = S->Content->Accessible;
	if (Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent)
	{
		(void)PlanListScroll(TListStamp(C), Request);
		return;
	}
	if (Request.Operation == TAccessibleOperation::SetCurrentView)
	{
		const auto* View = std::get_if<TAccessibleViewId>(&Request.Argument);
		if (Request.Part || !View || static_cast<std::size_t>(View->Value) >= ListViewStyles.size())
			throw std::invalid_argument("Invalid accessible ListView view.");
		return;
	}
	if (!std::holds_alternative<std::monostate>(Request.Argument))
		throw std::invalid_argument("The accessible ListView operation requires no argument.");
	const auto Part = TListViewAccessibilityAccess::Part(C, Request.Part);
	if (Part.Kind == TListAccessiblePartKind::Column &&
		(Request.Operation == TAccessibleOperation::Invoke || (Request.Operation == TAccessibleOperation::FocusInternal && C.GetHeaderTabStop())) &&
		C.GetShowColumnHeaders() && C.GetStyle() == TListViewStyle::Report)
		return;
	if (Part.Kind == TListAccessiblePartKind::Group)
	{
		if (Request.Operation != TAccessibleOperation::Expand && Request.Operation != TAccessibleOperation::Collapse)
			throw std::invalid_argument("The accessible ListView group operation is unsupported.");
		if (!S->Content->Groups.Get(Part.Index).Collapsible)
			throw std::logic_error("The ListView group cannot collapse.");
		return;
	}
	if (Part.Kind != TListAccessiblePartKind::Item)
		throw std::invalid_argument("The accessible ListView member has no command.");
	if (!S->OwnerData && !S->Content->Items.Get(Part.Index).Enabled && Request.Operation != TAccessibleOperation::ScrollIntoView)
		throw std::logic_error("The list item is disabled.");
	switch (Request.Operation)
	{
		case TAccessibleOperation::Select:
		case TAccessibleOperation::RemoveFromSelection:
		case TAccessibleOperation::ScrollIntoView:
			return;
		case TAccessibleOperation::Realize:
			if (S->OwnerData)
				return;
			break;
		case TAccessibleOperation::Invoke:
			return;
		case TAccessibleOperation::FocusInternal:
			if (!TNativeAccessibilityAccess::CanFocus(C))
				throw std::logic_error("The ListView cannot receive focus.");
			return;
		case TAccessibleOperation::AddToSelection:
		{
			if (S->OwnerData)
			{
				if (!C.GetMultiSelect() && !S->VirtualSelection.Ranges.empty() && !Selected(C, static_cast<int>(Part.Index)))
					throw std::logic_error("The ListView cannot add a second selected row.");
				return;
			}
			const auto& Key = S->Content->Items.Get(Part.Index).Key;
			if (!C.GetMultiSelect() && !S->Current->Keys.empty() && S->Current->PrimaryKey != Key)
				throw std::logic_error("The ListView cannot add a second selected item.");
			return;
		}
		default:
			break;
	}
	throw std::invalid_argument("The accessible ListView operation is unsupported.");
}

void TListViewAccessibilityAccess::Execute(TListView& C, const TAccessibleRequest& Request)
{
	TDispatchScope Scope(C.GetContext());
	if (C.GetMode() != TCreationMode::Runtime || !C.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(C))
		throw std::logic_error("The accessible ListView cannot accept input.");
	const auto Source = TNativeAccessibilityAccess::CaptureSource(C);
	if (!TNativeAccessibilityAccess::SourceCurrent(Source))
		return;
	const TListStamp Stamp(C);
	if (Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent)
	{
		const auto Plan = PlanListScroll(Stamp, Request);
		if (!TNativeAccessibilityAccess::SourceCurrent(Source))
			return;
		TAccessiblePublicationBatch Publication(C.GetContext());
		for (unsigned I = 0; I < 2; ++I)
			if (Plan.Command[I])
			{
				if (!TNativeAccessibilityAccess::SourceCurrent(Source) || !Stamp.Send(I ? WM_VSCROLL : WM_HSCROLL, MAKEWPARAM(*Plan.Command[I], 0)))
					return;
			}
		if (!TNativeAccessibilityAccess::SourceCurrent(Source))
			return;
		if (Plan.X || Plan.Y)
		{
			const auto Result = Stamp.Send(LVM_SCROLL, static_cast<WPARAM>(Plan.X), Plan.Y);
			if (!Result)
				return;
			ListResult(*Result != FALSE, "The native ListView scroll command failed.");
		}
		if (!TNativeAccessibilityAccess::TargetCurrent(Source))
			return;
		const auto Actual = ReadListScrollAxes(Stamp);
		for (unsigned I = 0; I < 2; ++I)
			if (Plan.Target[I] && Actual[I].Native.nPos != *Plan.Target[I])
				throw std::runtime_error("The native ListView scroll position differs from its requested target.");
		if (TNativeAccessibilityAccess::TargetCurrent(Source))
			TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
		return;
	}
	ValidateRequest(C, Request);
	if (!TNativeAccessibilityAccess::SourceCurrent(Source))
		return;
	if (Request.Operation == TAccessibleOperation::SetCurrentView)
	{
		C.SetStyle(ListViewStyles[std::get<TAccessibleViewId>(Request.Argument).Value]);
		return;
	}
	const auto Part = TListViewAccessibilityAccess::Part(C, Request.Part);
	TAccessiblePublicationBatch Publication(C.GetContext());
	if (Request.Operation == TAccessibleOperation::Invoke)
	{
		const auto Observed =
			TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(C), Request.Part }, UiaClientsAreListening());
		if (Part.Kind == TListAccessiblePartKind::Column)
			InvokeListColumn(C, static_cast<int>(Part.Index));
		else
		{
			TCollectionAccess::TListDispatch Completion(C, Stamp.Window, AccessibilityCommandMessage);
			Stamp.State->Activate = true;
			if (C.GetOwnerData())
				Stamp.State->PendingActivationRow = static_cast<int>(Part.Index);
			else
				Stamp.State->PendingActivation = Stamp.Data->Items.Get(Part.Index).Key;
			Completion.Complete();
		}
		if (Stamp.Current() && TNativeAccessibilityAccess::TargetCurrent(Source))
			TNativeAccessibilityAccess::CompleteInvocation(Observed);
		return;
	}
	if (Part.Kind == TListAccessiblePartKind::Column)
	{
		const auto Header = Stamp.State->Header;
		if (Stamp.Current() && GetFocus() == Header)
		{
			Header_SetFocusedItem(Header, static_cast<int>(Part.Index));
			if (Stamp.Current())
				TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
		}
		return;
	}
	TCollectionAccess::TListDispatch Completion(C, Stamp.Window, AccessibilityCommandMessage);
	if (Part.Kind == TListAccessiblePartKind::Group)
	{
		LVGROUP Group{ sizeof(Group) };
		Group.mask = LVGF_STATE;
		Group.stateMask = LVGS_COLLAPSED;
		Group.state = Request.Operation == TAccessibleOperation::Collapse ? LVGS_COLLAPSED : 0;
		const auto Result = Stamp.Send(LVM_SETGROUPINFO, Part.Index + 1, reinterpret_cast<LPARAM>(&Group));
		if (!Result)
			return;
		ListResult(*Result != -1, "The native ListView group command failed.");
	}
	else
	{
		if (Request.Operation == TAccessibleOperation::ScrollIntoView || Request.Operation == TAccessibleOperation::Realize)
		{
			const auto Result = Stamp.Send(LVM_ENSUREVISIBLE, Part.Index, FALSE);
			if (!Result)
				return;
			ListResult(*Result != FALSE, "The native ListView visibility command failed.");
		}
		else
		{
			Stamp.State->PrimaryInput = Request.Operation != TAccessibleOperation::FocusInternal;
			if (Request.Operation == TAccessibleOperation::Select)
			{
				if (C.GetOwnerData())
				{
					const int Target = static_cast<int>(Part.Index);
					TListRowSelection Keep;
					Keep.Append(Target);
					const TListRowSelection Current{ SelectedRanges(C) };
					if (!WriteSelectionDifference(Stamp, Stamp.State->SelectionWrite, Current, Keep, 0))
						return;
				}
				else
				{
					for (const int Row : C.GetSelectedRows())
					{
						if (Row != static_cast<int>(Part.Index) && !SetNativeRowState(Stamp, Row, LVIS_SELECTED, 0))
							return;
					}
				}
			}
			const auto Mask = Request.Operation == TAccessibleOperation::FocusInternal ? LVIS_FOCUSED : LVIS_SELECTED;
			const auto State = Request.Operation == TAccessibleOperation::RemoveFromSelection ? 0 : Mask;
			if (!SetNativeRowState(Stamp, static_cast<int>(Part.Index), Mask, State))
				return;
			if (Request.Operation == TAccessibleOperation::Select && !Stamp.SendNative(LVM_SETSELECTIONMARK, 0, Part.Index))
				return;
		}
	}
	Completion.Complete();
}
}

std::optional<TPixelBounds> TListView::GetItemRect(std::string_view Key) const
{
	GetContext().CheckThread();
	const Detail::TCollectionAccess::TListStamp Stamp(*const_cast<TListView*>(this));
	const auto I = Detail::ListIndex(*Stamp.Data, Key);
	if (I < 0)
		throw std::out_of_range("List item is unavailable.");
	if (!Stamp.Window)
		return {};
	RECT Bounds{ LVIR_BOUNDS };
	const auto Result = Stamp.Query(LVM_GETITEMRECT, I, reinterpret_cast<LPARAM>(&Bounds));
	if (!Result)
		Stamp.Require();
	if (!*Result)
	{
		const auto& Group = Stamp.Data->Items.Get(static_cast<std::size_t>(I)).GroupKey;
		if (Stamp.Data->ProjectedGroups && !Group.empty() && GetGroupCollapsed(Group))
			return {};
		throw std::runtime_error("List item rectangle failed.");
	}
	return TPixelBounds{ Bounds.left, Bounds.top, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top };
}

std::string_view TListView::HitTest(TPixelPoint ClientPosition) const
{
	GetContext().CheckThread();
	const Detail::TCollectionAccess::TListStamp Stamp(*const_cast<TListView*>(this));
	if (!Stamp.Window || Stamp.State->OwnerData)
		return {};
	LVHITTESTINFO Hit{};
	Hit.pt = { ClientPosition.X, ClientPosition.Y };
	const auto Result = Stamp.Query(LVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
	if (!Result)
		Stamp.Require();
	if (*Result < 0 || !(Hit.flags & LVHT_ONITEM))
		return {};
	Detail::ListResult(static_cast<std::size_t>(*Result) < Stamp.Data->Items.GetCount(), "List hit-test index differs.");
	return Stamp.Data->Items.Get(static_cast<std::size_t>(*Result)).Key;
}

void TListView::EnsureVisible(std::string_view Key)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const Detail::TCollectionAccess::TListStamp Stamp(*this);
	const auto I = Detail::ListIndex(*Stamp.Data, Key);
	if (I < 0)
		throw std::out_of_range("List item is unavailable.");
	if (Stamp.Window)
	{
		const auto Result = Stamp.Send(LVM_ENSUREVISIBLE, I, FALSE);
		if (!Result)
			Stamp.Require();
		Detail::ListResult(*Result != FALSE, "List item visibility failed.");
	}
}
