static TToolbarAccessibleRead ToolbarRead(TToolBar& Bar)
{
	const auto State = Detail::TBarAccess::State(Bar);
	TToolbarAccessibleRead R;
	R.Owner = TComponentRef<TToolBar>(Bar);
	R.Window = Bar.GetHandle();
	R.Native = TNativeAccessibilityAccess::Generation(Bar);
	R.Meaning = Bar.NativePopupGeneration();
	R.Generation = State->Generation;
	R.Members = State->ToolbarMembers;
	R.State = State;
	R.Completing = State->Completing;
	R.Installed = State->Completing ? State->Completing->Entries : State->Entries;
	const auto Commands = State->Form ? TCommandAccess::State(*State->Form.Get()) : nullptr;
	R.TrackBusy = State->Tracking || (Commands && (Commands->Tracking || Commands->PreparingPopup));
	R.MenuLoop = Commands && Commands->NativeMenuLoop;
	if (R.Window)
		R.GeometryRead = GetWindowRect(R.Window, &R.WindowBounds) && GetClientRect(R.Window, &R.Client);
	return R;
}

static bool ToolbarCurrent(const TToolbarAccessibleRead& R)
{
	auto* Bar = R.Owner.Get();
	if (!Bar)
		return false;
	const auto State = Detail::TBarAccess::State(*Bar);
	if (State != R.State || Bar->GetHandle() != R.Window || State->Generation != R.Generation || Bar->NativePopupGeneration() != R.Meaning ||
		TNativeAccessibilityAccess::Generation(*Bar) != R.Native || State->ToolbarMembers != R.Members || State->Completing != R.Completing ||
		(State->Completing ? State->Completing->Entries != R.Installed : State->Entries != R.Installed))
		return false;
	const auto Commands = State->Form ? TCommandAccess::State(*State->Form.Get()) : nullptr;
	if (R.TrackBusy != (State->Tracking || (Commands && (Commands->Tracking || Commands->PreparingPopup))) ||
		R.MenuLoop != bool(Commands && Commands->NativeMenuLoop))
		return false;
	if (!R.Window)
		return true;
	if (State->Failed || State->InstalledMembers != R.Members || !R.GeometryRead || (State->Working && !R.Completing))
		return false;
	RECT W{}, C{};
	return GetWindowRect(R.Window, &W) && GetClientRect(R.Window, &C) && EqualRect(&W, &R.WindowBounds) && EqualRect(&C, &R.Client);
}

static void CheckToolbarRead(const TToolbarAccessibleRead& R)
{
	if (!ToolbarCurrent(R))
		throw std::out_of_range("The accessible toolbar view is unavailable.");
}

static LRESULT ToolbarQuery(const TToolbarAccessibleRead& R, UINT Message, WPARAM W = 0, LPARAM L = 0)
{
	CheckToolbarRead(R);
	TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
	const auto Result = CallbackSendMessage(R.Window, Message, W, L);
	CheckToolbarRead(R);
	return Result;
}

static const TBarEntry& ToolbarEntry(const TToolbarAccessibleRead& R, std::size_t I)
{
	CheckToolbarRead(R);
	const auto Entries = std::static_pointer_cast<const std::vector<TBarEntry>>(R.Installed);
	if (I >= R.Members->Items.size() || I >= Entries->size())
		throw std::out_of_range("The accessible toolbar item is unavailable.");
	const auto& E = (*Entries)[I];
	if (R.Completing)
		return E;
	TBBUTTON Native{};
	NativeOperationResult(ToolbarQuery(R, TB_GETBUTTON, I, reinterpret_cast<LPARAM>(&Native)) != FALSE, "Accessible toolbar button query failed.");
	const auto Mask = BTNS_SEP | BTNS_CHECK | BTNS_GROUP | BTNS_DROPDOWN;
	if (E.Item.GetIdentity() != R.Members->Items[I].Item.GetIdentity() || E.Kind != R.Members->Items[I].Kind || E.Id != Native.idCommand ||
		(Native.fsStyle & Mask) != (E.Style & Mask))
		throw std::out_of_range("The accessible toolbar item was superseded.");
	return E;
}

static TToolbarAccessibleItem ToolbarItem(const TToolbarAccessibleRead& R, std::size_t I)
{
	CheckToolbarRead(R);
	if (I >= R.Members->Items.size())
		throw std::out_of_range("The accessible toolbar item is unavailable.");
	if (!R.Window)
	{
		auto* Item = R.Members->Items[I].Item.Get();
		if (!Item)
			throw std::out_of_range("The accessible toolbar item is unavailable.");
		return { Item->GetCaption(), {}, Item->GetHint(), Item->GetEnabled(), Item->GetChecked(),
			Item->GetStyle() == TToolBarButtonStyle::DropDown && bool(Item->GetDropDownMenu()), false, false,
			Item->GetStyle() == TToolBarButtonStyle::Separator ? wchar_t{ 0 } : MnemonicKey(Item->GetCaption(), R.Owner.Get()->GetShowCaptions()) };
	}
	const auto& E = ToolbarEntry(R, I);
	const auto State = std::static_pointer_cast<const TBarState>(R.State);
	const bool Active = State->Track && State->Track->Active && State->Track->Entry.Item.GetIdentity() == E.Item.GetIdentity();
	return { E.AccessibleCaption, E.Shortcut, E.Tip, (E.State & TBSTATE_ENABLED) != 0, (E.State & TBSTATE_CHECKED) != 0,
		E.Kind == TToolBarButtonStyle::DropDown && bool(E.Popup), Active, R.TrackBusy, MnemonicKey(E) };
}

static TPixelBounds ToolbarBounds(const TToolbarAccessibleRead& R, std::size_t I)
{
	(void)ToolbarEntry(R, I);
	RECT Item{};
	if (R.Completing)
		Item = std::static_pointer_cast<const TToolbarCompletingView>(R.Completing)->Bounds.at(I);
	else
		NativeOperationResult(
			ToolbarQuery(R, TB_GETITEMRECT, I, reinterpret_cast<LPARAM>(&Item)) != FALSE, "Accessible toolbar bounds query failed.");
	RECT Within{};
	IntersectRect(&Within, &Item, &R.Client);
	POINT Origin{};
	if (!ClientToScreen(R.Window, &Origin))
		NativeError("Accessible toolbar origin");
	CheckToolbarRead(R);
	OffsetRect(&Within, Origin.x, Origin.y);
	return { Within.left, Within.top, Within.right - Within.left, Within.bottom - Within.top };
}

static std::optional<std::size_t> ToolbarHot(const TToolbarAccessibleRead& R)
{
	CheckToolbarRead(R);
	if (R.Completing)
		return std::static_pointer_cast<const TToolbarCompletingView>(R.Completing)->Hot;
	const auto Hot = ToolbarQuery(R, TB_GETHOTITEM);
	if (Hot < 0)
		return {};
	if (static_cast<std::size_t>(Hot) >= R.Members->Items.size())
		throw std::out_of_range("The accessible toolbar hot item is unavailable.");
	const auto& E = ToolbarEntry(R, static_cast<std::size_t>(Hot));
	return E.Kind == TToolBarButtonStyle::Separator ? std::nullopt : std::optional<std::size_t>{ static_cast<std::size_t>(Hot) };
}

static std::optional<std::size_t> ToolbarHit(const TToolbarAccessibleRead& R, TPixelPoint Point)
{
	if (R.Completing)
	{
		for (std::size_t I = 0; I < R.Members->Items.size(); ++I)
		{
			const auto B = ToolbarBounds(R, I);
			const RECT Rect{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
			if (PtInRect(&Rect, POINT{ Point.X, Point.Y }))
				return I;
		}
		return {};
	}
	POINT Local{ Point.X, Point.Y };
	CheckToolbarRead(R);
	if (!ScreenToClient(R.Window, &Local))
		NativeError("Accessible toolbar hit point");
	CheckToolbarRead(R);
	const auto Hit = ToolbarQuery(R, TB_HITTEST, 0, reinterpret_cast<LPARAM>(&Local));
	const auto Index = Hit < 0 ? static_cast<std::size_t>(-(Hit + 1)) + 1 : static_cast<std::size_t>(Hit);
	if (Index >= R.Members->Items.size())
		return {};
	const auto B = ToolbarBounds(R, Index);
	const RECT Bounds{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
	const POINT Screen{ Point.X, Point.Y };
	return PtInRect(&Bounds, Screen) ? std::optional<std::size_t>{ Index } : std::nullopt;
}

static void NotifyToolbar(TBarState& State, TAccessibleChangeKind Kind)
{
	auto* C = State.Self.Get();
	if (!C || !State.Window || C->GetHandle() != State.Window || State.Working || State.Dirty || State.Failed)
		return;
	TAccessiblePublicationBatch Publication(C->GetContext());
	TNativeAccessibilityAccess::PhysicalChanged(*C, Kind);
}

static void NotifyToolbar(const std::shared_ptr<TBarState>& State, TAccessibleChangeKind Kind)
{
	NotifyToolbar(*State, Kind);
}

static void ToolbarLoop(TBarState& State, const std::shared_ptr<TFormCommands>& Commands, bool Enter)
{
	if (!State.Track)
		return;
	auto& Track = *State.Track;
	if (Enter)
	{
		auto* C = State.Self.Get();
		auto* Popup = Track.Entry.Popup.Get();
		if (Track.Active || !C || C->GetHandle() != Track.Window || State.Window != Track.Window || State.CommandMeaning != Track.CommandMeaning ||
			!Popup || Popup->State_->Native != Commands->TrackingMenu)
			return;
		CounterCapacity(State).EnterTrack();
		Track.Active = true;
	}
	else
	{
		if (!Track.Active)
			return;
		CounterCapacity(State).ExitTrack();
		Track.Active = false;
	}
	if (State.InputMeaning == UINT64_MAX)
		std::terminate();
	++State.InputMeaning;
	NotifyToolbar(State, TAccessibleChangeKind::State);
}

static void ExecuteToolbar(TToolBar& Bar, TToolBarButton& Item, TAccessibleOperation Operation)
{
	if (Bar.GetMode() != TCreationMode::Runtime)
		throw std::logic_error("Design toolbar commands are unavailable.");
	const auto Read = ToolbarRead(Bar);
	if (!ToolbarCurrent(Read) || Read.Completing)
		return;
	if (!Read.Window)
		throw std::logic_error("Toolbar commands require a native presentation.");
	std::optional<std::size_t> Index;
	for (std::size_t I = 0; I < Read.Members->Items.size(); ++I)
		if (Read.Members->Items[I].Item.Get() == &Item)
		{
			Index = I;
			break;
		}
	if (!Index)
		return;
	TToolbarAccessibleItem Data;
	try
	{
		Data = ToolbarItem(Read, *Index);
	}
	catch (const std::out_of_range&)
	{
		return;
	}
	if (!Data.Enabled)
		throw std::logic_error("The toolbar item is disabled.");
	const auto Kind = Read.Members->Items[*Index].Kind;
	const auto Entries = std::static_pointer_cast<const std::vector<TBarEntry>>(Read.Installed);
	const auto Id = (*Entries)[*Index].Id;
	switch (Operation)
	{
		case TAccessibleOperation::Invoke:
			if (Kind != TToolBarButtonStyle::Push && Kind != TToolBarButtonStyle::DropDown)
				break;
			Request(Bar, Id, false);
			return;
		case TAccessibleOperation::Toggle:
			if (Kind != TToolBarButtonStyle::Check)
				break;
			Request(Bar, Id, false);
			return;
		case TAccessibleOperation::Select:
		case TAccessibleOperation::AddToSelection:
			if (Kind != TToolBarButtonStyle::CheckGroup)
				break;
			if (!Data.Checked)
				Request(Bar, Id, false);
			return;
		case TAccessibleOperation::RemoveFromSelection:
			throw std::logic_error("A toolbar group selection cannot be cleared.");
		case TAccessibleOperation::Expand:
			if (Kind != TToolBarButtonStyle::DropDown || !Data.HasPopup)
				break;
			if (Data.TrackBusy && !Data.Expanded)
				return;
			if (!Data.Expanded)
				Request(Bar, Id, true);
			return;
		case TAccessibleOperation::Collapse:
			if (Kind != TToolBarButtonStyle::DropDown || !Data.HasPopup)
				break;
			if (Data.Expanded && Detail::TBarAccess::State(Bar)->Track && Detail::TBarAccess::State(Bar)->Track->Entry.Item.Get() == &Item)
				TCommandAccess::EndTracking(TCommandAccess::State(*ParentForm(Bar)));
			return;
		case TAccessibleOperation::FocusInternal:
			if (Kind == TToolBarButtonStyle::Separator)
				break;
			if (GetFocus() != Read.Window || !TNativeAccessibilityAccess::FocusAllowed(Bar))
				return;
			try
			{
				if (ToolbarHot(Read) == Index)
					return;
				(void)ToolbarQuery(Read, TB_SETHOTITEM, *Index);
			}
			catch (const std::out_of_range&)
			{
				return;
			}
			NotifyToolbar(Detail::TBarAccess::State(Bar), TAccessibleChangeKind::State);
			return;
		default:
			break;
	}
	throw std::logic_error("The toolbar item does not support this operation.");
}
