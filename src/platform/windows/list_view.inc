#include "list_state.inc"
#include "list_native.inc"
#include "list_model.inc"
#include "list_projection.inc"
#include "list_dispatch.inc"
#include "list_components.inc"
#include "list_live.inc"
DCL_BEGIN_COLD_CODE
#include "list_metadata.inc"
DCL_END_COLD_CODE

bool TListView::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

LRESULT TListView::DispatchWindowMessage(Detail::TWindowMessage& Event)
{
	if (Event.Id == WM_TIMER && Detail::TDropTracking::Tick(*this, Event.WParam))
		return 0;
	if (const auto Drag = List_->ItemTracking)
	{
		if (const auto Result = Drag->Message(Event))
			return *Result;
	}
	Detail::TCollectionAccess::TListDispatch Dispatch(*this, Event.Window, Event.Id);
	const auto Result = [&]() -> LRESULT
	{
		if (!List_->OwnerData || (Event.Id != WM_PAINT && Event.Id != WM_PRINTCLIENT))
			return TWinControl::DispatchWindowMessage(Event);
		const auto Lifetime = Detail::TNativeFontAccess::PaintLifetime(*this);
		if (List_->FailedPaint.lock() == Lifetime)
		{
			RECT Bounds{};
			GetClientRect(Event.Window, &Bounds);
			if (Event.WParam)
				Detail::PaintErrorMark(reinterpret_cast<HDC>(Event.WParam), Bounds);
			else
			{
				Detail::TNativePaintScope Paint(Event.Window, Lifetime);
				Detail::PaintErrorMark(Paint.GetDc(), Bounds);
			}
			return 0;
		}

		// Native paint asks the parent for data repeatedly, including
		// after a failed notification. Only paint-time reads latch.
		struct TPainting
		{
			std::shared_ptr<Detail::TListViewState> State;
			Detail::TNativePaintLease Previous;
			~TPainting()
			{
				State->Painting = std::move(Previous);
			}
		} Painting{ List_, std::exchange(List_->Painting, Lifetime) };
		return TWinControl::DispatchWindowMessage(Event);
	}();
	Dispatch.Complete();
	return Result;
}

bool TListView::NativeQuery(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	switch (Message)
	{
		case LVM_GETITEMCOUNT:
		case LVM_GETITEMRECT:
		case LVM_GETSUBITEMRECT:
		case LVM_GETCOLUMNWIDTH:
		case LVM_GETHEADER:
		case LVM_GETEXTENDEDLISTVIEWSTYLE:
		case LVM_ISGROUPVIEWENABLED:
		case LVM_GETTOPINDEX:
		case LVM_GETVIEW:
		case LVM_GETCOUNTPERPAGE:
		case LVM_GETCOLUMNORDERARRAY:
		case CCM_GETVERSION:
			Result = DefSubclassProc(Window, Message, WParam, LParam);
			return true;
		case LVM_GETITEMW:
		case LVM_GETITEMA:
		case LVM_GETITEMTEXTW:
		case LVM_GETITEMTEXTA:
		case LVM_GETITEMSTATE:
		{
			TDispatchScope Dispatch(GetContext());
			Result = DefSubclassProc(Window, Message, WParam, LParam);
			return true;
		}
	}
	return false;
}

bool TListView::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TCollectionAccess::ListMessage(*this, Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TListView::NativeDataRequest(NMHDR& H, LRESULT& Result)
{
	if (!Detail::TCollectionAccess::UsesOwnerData(*this) || H.idFrom != GetControlId())
		return false;
	Result = 0;
	if (H.code == LVN_GETDISPINFOW || H.code == LVN_ODCACHEHINT)
	{
		const auto State = List_;
		const auto Lifetime = State->Painting;
		if (Lifetime && State->FailedPaint.lock() == Lifetime)
			return true;
		try
		{
			if (H.code == LVN_GETDISPINFOW)
				Detail::TCollectionAccess::ListDisplayInfo(*this, reinterpret_cast<NMLVDISPINFOW&>(H));
			else if (GetOwnerData() && IsApplicationReady() && GetMode() == TCreationMode::Runtime)
			{
				const auto& CacheHint = reinterpret_cast<const NMLVCACHEHINT&>(H);
				Detail::ApplicationCallback(
					[&]
					{
						GetOnDataHint().Invoke(CacheHint.iFrom, CacheHint.iTo);
					});
			}
		}
		catch (...)
		{
			if (Lifetime && Lifetime->Current)
				Detail::MarkFailedPaint(State->FailedPaint, Lifetime, *ExistingSession(GetContext()), H.hwndFrom);
			throw;
		}
		return true;
	}
	if (H.code == LVN_ODFINDITEMW)
	{
		Result = Detail::TCollectionAccess::FindVirtualItem(*this, reinterpret_cast<const NMLVFINDITEMW&>(H));
		return true;
	}
	return false;
}

bool TListView::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY)
	{
		const auto& H = *reinterpret_cast<const NMHDR*>(LParam);
		if (H.idFrom == GetControlId() && List_->Content->HasDisabled)
		{
			if (H.code == LVN_ITEMCHANGING)
			{
				const auto& Change = reinterpret_cast<const NMLISTVIEW&>(H);
				const auto Added = Change.uNewState & ~Change.uOldState;
				if ((Change.uChanged & LVIF_STATE) && (Added & (LVIS_SELECTED | LVIS_FOCUSED)) && List_->Content->Disabled(Change.iItem))
				{
					if (Added & LVIS_FOCUSED)
						List_->RefusedFocus = Change.iItem;
					Result = TRUE;
					return true;
				}
			}
			if (H.code == LVN_INCREMENTALSEARCHW)
			{
				auto& Find = *reinterpret_cast<NMLVFINDITEMW*>(LParam);
				auto Prefix = Find;
				Prefix.lvfi.flags = LVFI_PARTIAL | LVFI_WRAP;
				Find.lvfi.lParam = Detail::TCollectionAccess::FindVirtualItem(*this, Prefix);
				Result = 0;
				return true;
			}
		}
		if (H.code == NM_CUSTOMDRAW && H.idFrom == GetControlId() &&
			(List_->InsertLine || List_->Content->HasDisabled ||
				(GetStyle() == TListViewStyle::Report &&
					(List_->Content->HasAnnotations || (Detail::DarkModeEnabled() && List_->Content->Groups.GetCount())))))
		{
			Result = Detail::DrawListItem(*this, *reinterpret_cast<NMLVCUSTOMDRAW*>(LParam), List_->InsertLine);
			return true;
		}
	}
	return TWinControl::ReflectedQuery(Message, WParam, LParam, Result);
}

bool TListView::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY)
	{
		const auto& H = *reinterpret_cast<const NMHDR*>(LParam);
		Result = 0;
		if (Detail::TCollectionAccess::NotificationSuppressed(*this, H) || !Detail::TCollectionAccess::InputActive(*this) || !IsApplicationReady())
			return true;
		return Detail::TCollectionAccess::ListNotify(*this, H, Result);
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
