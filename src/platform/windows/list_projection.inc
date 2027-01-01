void TCollectionAccess::RestoreListAnchor(TListView& C, std::optional<TListAnchor> Anchor)
{
	const auto Root = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
	const auto Retirement = TDeferredAccess::Capture(Root ? static_cast<TWinControl&>(*Root.Get()) : static_cast<TWinControl&>(C),
		C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
	if (!Anchor || !C.Handle_)
		return;
	const TListStamp Stamp(C);
	const auto Index = ListIndex(*Stamp.Data, Anchor->Key);
	if (Index < 0)
		return;
	TWidgetSuppression Quiet(Stamp.Widget);
	ProjectListViewStep(Stamp, Retirement,
		[&]
		{
			const auto Group = ListGroupIndex(*Stamp.Data, static_cast<std::size_t>(Index));
			if (Group >= 0)
			{
				LVGROUP Native{ sizeof(Native) };
				Native.mask = LVGF_STATE;
				Native.stateMask = LVGS_COLLAPSED;
				const auto Read = Stamp.Send(LVM_GETGROUPINFO, Group + 1, reinterpret_cast<LPARAM>(&Native));
				if (!Read)
					return;
				ListResult(*Read != -1, "List scroll anchor group readback failed.");
				if (Native.state & LVGS_COLLAPSED)
					return;
			}
			const auto Visible = Stamp.Send(LVM_ENSUREVISIBLE, Index, FALSE);
			if (!Visible)
				return;
			ListResult(*Visible != FALSE, "List scroll anchor visibility failed.");
			RECT Bounds{ LVIR_BOUNDS };
			const auto Read = Stamp.Send(LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Bounds));
			if (!Read)
				return;
			ListResult(*Read != FALSE, "List scroll anchor bounds failed.");
			const auto Scrolled = Stamp.Send(LVM_SCROLL, Bounds.left - Anchor->Bounds.left, Bounds.top - Anchor->Bounds.top);
			if (!Scrolled)
				return;
			ListResult(*Scrolled != FALSE, "List scroll anchor restoration failed.");
		});
}

void TCollectionAccess::ProjectList(TListView& C, bool Rebuild)
{
	const TListStamp Before(C);
	if (!Before.Window)
		return;
	std::array<std::shared_ptr<TImageProjection>, 2> Leases;
	for (unsigned I = 0; I < 2; ++I)
		if (Before.Images[I])
			Leases[I] = TImageAccess::Acquire(*Before.Images[I].Get(), *C.GetWindowDpi());
	if (!Before.Current())
		return;
	for (unsigned I = 0; I < 2; ++I)
		Before.State->Leases[I] = std::move(Leases[I]);
	const TListStamp Stamp(C);
	TListBatch Batch(C);
	if (!Stamp.Current())
		return;
	TWidgetSuppression Quiet(Stamp.Widget);
	TListView::ProjectReadOnly(C);
	if (!Stamp.Current())
		return;
	const auto Theme = SetWindowTheme(Stamp.Window, ExplorerWindowTheme(), nullptr);
	if (!Stamp.Current())
		return;
	if (FAILED(Theme))
		throw std::system_error(Theme, std::system_category(), "List Explorer theme");
	constexpr DWORD Base = LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP;
	const DWORD Extended = Base | (Stamp.State->LabelTips ? LVS_EX_LABELTIP : 0) | (Stamp.State->AllowColumnReorder ? LVS_EX_HEADERDRAGDROP : 0) |
		(Stamp.State->CheckBoxes ? LVS_EX_CHECKBOXES : 0) | (C.GetGridLines() ? LVS_EX_GRIDLINES : 0);
	if (!Stamp.Send(LVM_SETEXTENDEDLISTVIEWSTYLE, Base | LVS_EX_LABELTIP | LVS_EX_HEADERDRAGDROP | LVS_EX_CHECKBOXES | LVS_EX_GRIDLINES, Extended))
		return;
	if (!NativeListColumns(Stamp) || !NativeListContent(Stamp, Rebuild) || !NativeListSelection(Stamp) || !NativeListSpacing(Stamp))
		return;
	const auto Header = Stamp.Send(LVM_GETHEADER);
	if (!Header)
		return;
	Stamp.State->Header = reinterpret_cast<HWND>(*Header);
	if (Stamp.State->Header)
	{
		if (!Stamp.State->AccessibleHeaderWindow || Stamp.State->AccessibleHeaderWindow->Window != Stamp.State->Header)
			Stamp.State->AccessibleHeaderWindow = std::make_shared<TNativeAccessibleOwnedWindow>(Stamp.State->Header, true);
		Stamp.Widget->Header = Stamp.State->Header;
		const auto Window = Stamp.State->Header;
		const bool TabStop =
			Stamp.State->HeaderTabStop && C.Style_ == TListViewStyle::Report && C.ShowColumnHeaders_ && C.GetMode() == TCreationMode::Runtime;
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		if (((Style & WS_TABSTOP) != 0) != TabStop)
		{
			SetWindowLongPtrW(Window, GWL_STYLE, TabStop ? Style | WS_TABSTOP : Style & ~WS_TABSTOP);
			if (!Stamp.Current())
				return;
			if (!TabStop && GetFocus() == Window)
				SetFocus(Stamp.Window);
			if (!Stamp.Current())
				return;
		}
		if (!::Dcl::Detail::SetModalPublicationSubclass<ListHeaderProcedure>(Stamp.State->Header, 0xDC70, reinterpret_cast<DWORD_PTR>(&C)))
			NativeError("List header association");
		if (!Stamp.Current())
			return;
		if (C.Design_)
			C.Design_->Projection.CreatedChildren(C, Stamp.State->Header, nullptr);
	}
	Batch.End();
	if (Stamp.Current())
		Stamp.State->InputRetirementPending = false;
}

void TCollectionAccess::ProjectListNoThrow(TListView& C, TNativePublicationPurpose Purpose, TListProjection Kind, bool Rebuild, int LabelRow) noexcept
{
	TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
	TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
	if (!C.HandleAllocated())
	{
		try
		{
			TDeferredAccess::PrepareRetry(C);
		}
		catch (...)
		{
			C.Session_->ReportDeferred(std::current_exception(),
				C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
		}
		return;
	}
	const auto Session = C.Session_;
	const TComponentRef<TListView> Self(C);
	TAccessiblePublicationBatch Accessibility(C.GetContext());
	const auto Root = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
	const auto Retirement = TDeferredAccess::Capture(Root ? static_cast<TWinControl&>(*Root.Get()) : static_cast<TWinControl&>(C),
		C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
	const TListStamp Stamp(C);
	const auto CurrentProjection = [&]
	{
		return Kind == TListProjection::Navigation ? Stamp.NativeModelCurrent() : Stamp.Current();
	};
	try
	{
		if (!Stamp.Window)
			return;
		TWidgetSuppression Quiet(Stamp.Widget);
		if (Purpose == TNativePublicationPurpose::SourceChange && Kind != TListProjection::Images && Stamp.State->InputRetirementPending)
			TWidgetAccess::Purge(Stamp.Widget, Stamp.Window, Stamp.Generation);
		if (!CurrentProjection())
			return;
		switch (Kind)
		{
			case TListProjection::Recreate:
				C.RecreateHandle();
				return;
			case TListProjection::Whole:
				ProjectList(C, Rebuild);
				break;
			case TListProjection::Label:
			{
				LVITEMW Item{};
				Item.pszText = const_cast<wchar_t*>(Stamp.Data->Items.Get(LabelRow).Text.c_str());
				const auto Result = Stamp.Send(LVM_SETITEMTEXTW, LabelRow, reinterpret_cast<LPARAM>(&Item));
				if (!Result)
					return;
				ListResult(*Result != FALSE, "Native list label publication failed.");
				Stamp.State->InputRetirementPending = false;
				TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
				return;
			}
			case TListProjection::Columns:
				if (!NativeListColumns(Stamp, true))
					return;
				break;
			case TListProjection::Content:
			{
				TListBatch Batch(C);
				if (!CurrentProjection())
					return;
				if (!NativeListColumns(Stamp) || !NativeListContent(Stamp, Rebuild) || !NativeListSelection(Stamp))
					return;
				Batch.End();
				break;
			}
			case TListProjection::Navigation:
				if (!NativeListGroups(Stamp, false) || !NativeListSelection(Stamp))
					return;
				break;
			case TListProjection::Groups:
				if (!NativeListGroups(Stamp, false))
					return;
				break;
			case TListProjection::Images:
				if (!NativeListImages(Stamp))
					return;
				break;
			case TListProjection::Spacing:
				if (!NativeListSpacing(Stamp))
					return;
				break;
		}
		if (Kind != TListProjection::Columns && CurrentProjection() && !InvalidateRect(Stamp.Window, nullptr, FALSE))
			NativeError("List projection invalidation");
		if (CurrentProjection())
		{
			if (Kind != TListProjection::Images)
				Stamp.State->InputRetirementPending = false;
			TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::Structure);
		}
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		if (auto ApplicationError = TApplicationFailureScope::CurrentError())
		{
			Session->Report(ApplicationError);
			return;
		}
		// Native recreation may already have retired its failed new HWND.
		const auto S = Stamp.State;
		const bool Current = Self && S == Stamp.State && S->Revision == Stamp.Revision &&
			(Kind == TListProjection::Recreate || CurrentProjection() || (S->RetiredFailureRevision == Stamp.Revision && !Self.Get()->GetHandle()));
		if (!Current)
			return;
		if (S->Batch)
		{
			if (!S->ProjectionFailure)
				S->ProjectionFailure = Error;
		}
		const auto Source = C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews;
		TDeferredAccess::Retire(Retirement);
		if (!S->Batch)
			ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, Source);
	}
}

void TCollectionAccess::ArrangeList(TListView& C)
{
	// The active projection owns final widths; nested size delivery can see
	// native columns/content before that projection has finished applying them.
	if (C.Widget_->Suppression)
		return;
	const TListStamp Stamp(C);
	TWidgetSuppression Quiet(Stamp.Widget);
	NativeListWidths(Stamp);
	if (Stamp.Current())
		TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
}

void TCollectionAccess::ReleaseList(TListView& C)
{
	const auto S = C.List_;
	S->EditingCookie = 0;
	S->EditingRow = -1;
	TWidgetSuppression Quiet(C.Widget_);
	const auto Window = C.Handle_;
	const auto Lifetime = TNativeAccessibilityAccess::WindowState(C);
	if (const auto Owned = S->AccessibleHeaderWindow)
	{
		TNativeAccessibilityAccess::DestroyingOwned(C, Owned);
		if (C.Handle_ != Window || TNativeAccessibilityAccess::WindowState(C) != Lifetime ||
			(Lifetime && Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire)))
			return;
		TNativeAccessibilityAccess::PresentOwned(C, Owned, false);
	}
	for (unsigned I = 0; I < 2; ++I)
		SendMessageW(C.Handle_, LVM_SETIMAGELIST, I == 0 ? LVSIL_SMALL : LVSIL_NORMAL, 0);
	for (auto& Lease : S->InstalledLeases)
		Lease.reset();
	S->InstalledColumns.emplace();
	C.Widget_->Header = nullptr;
	S->Header = nullptr;
	S->AnchorBaseline.reset();
	S->PendingAnchor.reset();
	S->AnchorStarted = false;
	S->RedrawDisabled = false;
	S->Activate = false;
	S->Background = false;
}

void TCollectionAccess::DisposeListImages(TImageList& Images)
{
	const auto Clients = ListImageClients(Images);
	if (!Clients)
		return;
	for (const auto& W : *Clients)
		if (auto S = W.lock())
			if (auto* C = S->Self.Get())
			{
				std::shared_ptr<TImageProjection> Old[2];
				bool Changed = false;
				for (unsigned I = 0; I < 2; ++I)
					if (S->Images[I].GetIdentity() == Images.GetIdentity())
					{
						S->Images[I] = {};
						Old[I] = std::move(S->Leases[I]);
						Changed = true;
					}
				if (Changed)
				{
					if (S->Revision != UINT64_MAX)
						++S->Revision;
					try
					{
						TWidgetAccess::AdvanceContent(*C->Widget_);
						ProjectListNoThrow(*C, Detail::TNativePublicationPurpose::SourceChange, TListProjection::Images);
					}
					catch (...)
					{
						const auto Error = std::current_exception();
						TDeferredAccess::Retire(*C, TDeferredFailureSource::ControlViews);
						ReportCommandProjectionFailure(C->Session_, Error, TProjectionContext::Reporting, TDeferredFailureSource::ControlViews);
					}
				}
			}
}

std::optional<std::vector<std::weak_ptr<TListViewState>>> TCollectionAccess::ListImageClients(TImageList& Images)
{
	for (const auto& W : Images.State_->GetLists())
		if (auto S = W.lock();
			S && S->Self && (S->Images[0].GetIdentity() == Images.GetIdentity() || S->Images[1].GetIdentity() == Images.GetIdentity()))
			return Images.State_->GetLists();
	return {};
}

void TCollectionAccess::SetListImages(TListView& C, TComponentRef<TImageList> Value, unsigned Slot)
{
	if (C.List_->Images[Slot].GetIdentity() == Value.GetIdentity())
		return;
	auto P = PrepareList(C);
	P->Images[Slot] = Value;
	FinishList(C, *P);
	PublishList(C, *P);
	ProjectListNoThrow(C, Detail::TNativePublicationPurpose::SourceChange, TListProjection::Images);
}
