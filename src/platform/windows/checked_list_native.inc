namespace Detail
{

	TFixedListRowMetrics TCheckedItemsAccess::Measure(TCheckListBox& C, HWND MeasurementWindow, HDC Dc)
	{
		const TDpi Dpi(GetDpiForWindow(MeasurementWindow));
		C.Checks_->Theme = C.Session_->Themes.Prepare(Dpi, L"Button");
		const auto Font = C.Session_->Fonts.Prepare(TNativeFontAccess::Resolve(C), Dpi);
		auto Actual = C.GetHandle() ? reinterpret_cast<HFONT>(SendMessageW(C.GetHandle(), WM_GETFONT, 0, 0)) : nullptr;
		return MeasureCheckedRow(Dc, Dpi, Actual ? Actual : Font->GetHandle(), C.Checks_->Theme ? C.Checks_->Theme->GetHandle() : nullptr);
	}

	TFixedListRowMetrics TCheckedItemsAccess::MeasureWindow(TCheckListBox& C, HWND Window)
	{
		const auto Dc = GetDC(Window);
		if (!Dc)
			NativeError("GetDC checked list");

		struct TRelease
		{
			HWND Window;
			HDC Dc;

			~TRelease()
			{
				if (!ReleaseDC(Window, Dc))
					FatalNativeCleanup();
			}
		} Release{ Window, Dc };

		return Measure(C, Window, Dc);
	}

	void TCheckedItemsAccess::Remeasure(TCheckListBox& C)
	{
		const auto Window = C.GetHandle();
		if (!Window)
			return;
		const auto Height = MeasureWindow(C, Window).Height;
		if (SendMessageW(Window, LB_GETITEMHEIGHT, 0, 0) != Height && SendMessageW(Window, LB_SETITEMHEIGHT, 0, Height) == LB_ERR)
			throw std::runtime_error("Could not update checked row height.");
		if (!InvalidateRect(Window, nullptr, FALSE))
			NativeError("Invalidate checked row metrics");
	}

	void TCheckedItemsAccess::Draw(TCheckListBox& C, const DRAWITEMSTRUCT& Item)
	{
		const auto View = TNativeContentAccess::View(C);
		if (!View || !TNativeContentAccess::Current(C, *View))
			return;
		if (Item.itemID != static_cast<UINT>(-1) && Item.itemID >= C.GetItemCount())
			return;
		const auto Metrics = Measure(C, Item.hwndItem, Item.hDC);
		const auto Theme = C.Checks_->Theme;
		const auto Labels = C.GetItems();
		const bool Empty = Item.itemID == static_cast<UINT>(-1);
		const bool Disabled = (Item.itemState & ODS_DISABLED) || !C.GetEnabled() || (!Empty && C.Checks_->Sets.Disabled.Contains(Item.itemID));
		const bool Selected = (Item.itemState & ODS_SELECTED) != 0;
		const auto Font = C.Session_->Fonts.Prepare(TNativeFontAccess::Resolve(C), TDpi(GetDpiForWindow(Item.hwndItem)));
		const auto Actual = reinterpret_cast<HFONT>(SendMessageW(Item.hwndItem, WM_GETFONT, 0, 0));
		const TFixedListRowColors Colors{ Selected ? ::Dcl::SystemColorBrush(COLOR_HIGHLIGHT) : View->Background->GetHandle(),
			Disabled       ? View->DisabledText->GetProjection().Color
				: Selected ? ::Dcl::SystemColor(COLOR_HIGHLIGHTTEXT)
						   : View->Text->GetProjection().Color };
		DrawFixedListRow(Item, Metrics, Actual ? Actual : Font->GetHandle(), Colors, Empty ? std::wstring_view{} : Labels.GetItem(Item.itemID),
			[&](HDC Dc, RECT Glyph)
			{
				const auto State = C.Checks_->Sets.State(Item.itemID);
				if (Theme)
				{
					const int Base = State == TCheckBoxState::Grayed ? CBS_MIXEDNORMAL
						: State == TCheckBoxState::Checked           ? CBS_CHECKEDNORMAL
																	 : CBS_UNCHECKEDNORMAL;
					if (FAILED(DrawThemeBackground(Theme->GetHandle(), Dc, BP_CHECKBOX,
							Base +
								(Disabled                                 ? 3
										: (Item.itemState & ODS_HOTLIGHT) ? 1
																		  : 0),
							&Glyph, nullptr)))
						throw std::runtime_error("Could not draw checked list glyph.");
				}
				else
				{
					const UINT Flags = (State == TCheckBoxState::Grayed ? DFCS_BUTTON3STATE : DFCS_BUTTONCHECK) | (Disabled ? DFCS_INACTIVE : 0) |
						(State != TCheckBoxState::Unchecked ? DFCS_CHECKED : 0);
					if (!DrawFrameControl(Dc, &Glyph, DFC_BUTTON, Flags))
						NativeError("DrawFrameControl checked list");
				}
			});
	}

	void TCheckedItemsAccess::Activate(TCheckListBox& C, std::size_t Index, bool Toggle, bool Pointer, const TIndexSet& Selection)
	{
		const auto State = TWidgetAccess::State(C);
		const auto Self = TComponentRef<TCheckListBox>(C);
		const auto Window = C.GetHandle();
		if (Index >= C.GetItemCount() || !Window || !C.GetEnabled() || C.GetMode() != TCreationMode::Runtime || !C.IsApplicationReady() ||
			!TCollectionAccess::InputActive(C) || !TFormAccess::Input(C) || !TControlInputAccess::Continue(C))
			return;
		auto Sets = C.Checks_->Sets;
		const bool Changed = Toggle && !Sets.Disabled.Contains(Index);
		const bool SelectionChanged = Selection != State->ListSelection;
		if (Changed)
		{
			const auto Next = NextCheckedItemState(Sets.State(Index), C.GetAllowGrayed());
			const auto Update = [&](const TIndexSet& Old, bool Add)
			{
				std::vector<std::size_t> V(Old.GetValues().begin(), Old.GetValues().end());
				std::erase(V, Index);
				if (Add)
					V.push_back(Index);
				return TIndexSet(V);
			};
			Sets.Checked = Update(Sets.Checked, Next == TCheckBoxState::Checked);
			Sets.Grayed = Update(Sets.Grayed, Next == TCheckBoxState::Grayed);
			TWidgetAccess::Reserve(*State, 1, 1);
		}
		TAccessiblePublicationBatch Batch(C.GetContext());
		State->ListSelection = Selection;
		if (Changed)
		{
			C.Checks_->Sets = std::move(Sets);
			TWidgetAccess::Commit(*State);
			InvalidateRow(Window, Index);
		}
		const auto Native = C.NativeGeneration_, Generation = State->Generation, Revision = C.Input_->Revision, Epoch = C.Input_->Epoch;
		const auto Focus = GetFocus();
		const auto Current = [&]
		{
			return Self && C.GetHandle() == Window && C.NativeGeneration_ == Native && State->Generation == Generation &&
				State->ListSelection == Selection && C.Input_->Revision == Revision && C.Input_->Epoch == Epoch && GetFocus() == Focus;
		};
		if (SelectionChanged)
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
		if (Changed && Current())
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ State->ItemParts.at(Index), TAccessibleChangeKind::State } });
		if (SelectionChanged && Current())
			ApplicationCallback(
				[&]
				{
					C.GetOnSelectionChange().Invoke();
				});
		if (Changed && Current())
			ApplicationCallback(
				[&]
				{
					C.GetOnClickCheck().Invoke(static_cast<int>(Index));
				});
		if (Pointer && Current())
			TControlInputAccess::Click(C);
	}

	void TListBoxAccessibilityAccess::Toggle(TListBox& C, std::size_t Index)
	{
		if (!C.GetClassIdentity().IsA(TCheckListBox::StaticIdentity()))
			throw std::invalid_argument("This list has no check boxes.");
		auto* Check = static_cast<TCheckListBox*>(&C);
		if (Check->GetDisabledIndices().Contains(Index))
			throw std::logic_error("A disabled row cannot toggle.");
		TCheckedItemsAccess::Activate(*Check, Index, true, false, Check->GetCurrentIndices());
	}
} // namespace Detail

namespace Detail
{
	std::optional<std::pair<std::size_t, bool>> TCheckedItemsAccess::Hit(TCheckListBox& C, HWND Window, LPARAM Position)
	{
		const POINT Point{ GET_X_LPARAM(Position), GET_Y_LPARAM(Position) };
		RECT Bounds{};
		const auto Index = FixedListHit(Window, Point, C.GetItemCount(), Bounds);
		if (!Index)
			return {};
		const auto Leading = MeasureWindow(C, Window).LeadingBounds(Bounds);
		return std::pair{ *Index, PtInRect(&Leading, Point) != FALSE };
	}

	bool TCheckedItemsAccess::Input(TCheckListBox& C, HWND Window, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (C.GetMode() != TCreationMode::Runtime || !C.IsApplicationReady())
			return false;
		const auto Widget = TWidgetAccess::State(C);
		const auto State = C.Checks_;
		const TComponentRef<TCheckListBox> Owner(C);
		if (Widget->Suppression || !TFormAccess::Input(C) || !TCollectionAccess::InputActive(C))
			return false;
		if (M == WM_LBUTTONDOWN)
		{
			State->Pressed.reset();
			if (const auto H = Hit(C, Window, L))
			{
				State->Pressed = Widget->ItemParts.at(H->first);
				State->Glyph = H->second;
				State->PressGeneration = Widget->Generation;
			}
			return false;
		}
		if (M == WM_LBUTTONUP && State->Pressed)
		{
			if (auto* Input = C.Input_->Frame; Input && Input->DragRelease)
			{
				State->Pressed.reset();
				return false;
			}
			const auto Part = *State->Pressed;
			const auto Generation = State->PressGeneration;
			const bool Glyph = State->Glyph;
			const auto H = Hit(C, Window, L);
			LRESULT Native;
			{
				TWidgetSuppression Hold(Widget);
				State->Pressed.reset();
				Native = DefSubclassProc(Window, M, W, L);
			}
			Result = Native;
			if (!Owner || C.GetHandle() != Window || Generation != Widget->Generation)
				return true;
			if (H && Widget->ItemParts.at(H->first) == Part)
				Activate(C, H->first, Glyph && H->second, true, TWidgetAccess::ReadListSelection(C));
			else
				TWidgetAccess::PublishListCurrent(C);
			return true;
		}
		if (M == WM_CANCELMODE || M == WM_CAPTURECHANGED || M == WM_KILLFOCUS)
		{
			if (State->Pressed)
			{
				State->Pressed.reset();
				TWidgetAccess::PublishListCurrent(C);
			}
			return false;
		}
		if (M == WM_CHAR && W == ' ')
		{
			Result = 0;
			return true;
		}
		if (M == WM_KEYDOWN && W == VK_SPACE)
		{
			const auto Generation = Widget->Generation;
			{
				TWidgetSuppression Hold(Widget);
				Result = DefSubclassProc(Window, M, W, L);
			}
			if (!Owner || C.GetHandle() != Window || Generation != Widget->Generation)
				return true;
			const auto I = SendMessageW(Window, LB_GETCARETINDEX, 0, 0);
			if (I >= 0 && static_cast<std::size_t>(I) < C.GetItemCount())
				Activate(C, static_cast<std::size_t>(I), true, false, TWidgetAccess::ReadListSelection(C));
			return true;
		}
		return false;
	}

	bool TCheckedItemsAccess::Notify(TCheckListBox& C, UINT Code)
	{
		if (Code != LBN_SELCHANGE && Code != LBN_SELCANCEL)
			return false;
		if (C.Checks_->Pressed && C.Checks_->PressGeneration != TWidgetAccess::State(C)->Generation)
			C.Checks_->Pressed.reset();
		if (!C.Checks_->Pressed)
			TWidgetAccess::PublishListCurrent(C);
		return true;
	}
} // namespace Detail

void TCheckListBox::SetItems(std::span<const std::wstring_view> Items, const TIndexSet& Selected)
{
	SetItems(Items, Selected, {}, {}, {});
}

bool TCheckListBox::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && Detail::TCheckedItemsAccess::Notify(*this, HIWORD(WParam)))
	{
		Result = 0;
		return true;
	}
	return TListBox::ReflectedMessage(Message, WParam, LParam, Result);
}

HWND TCheckListBox::CreateWindowHandle(CREATESTRUCTW Params)
{
	Detail::TPendingItemMeasure Pending(*this, Params.hwndParent, GetControlId());
	return TListBox::CreateWindowHandle(Params);
}

bool TCheckListBox::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TCheckedItemsAccess::Input(*this, GetHandle(), Message, WParam, LParam, Result))
		return true;
	return TListBox::NativeMessage(Message, WParam, LParam, Result);
}

LRESULT TCheckListBox::DispatchWindowMessage(Detail::TWindowMessage& Event)
{
	const TComponentRef<TCheckListBox> Self(*this);
	const auto Result = TListBox::DispatchWindowMessage(Event);
	if (Self && GetHandle() == Event.Window &&
		(Event.Id == WM_SETFONT || Event.Id == WM_THEMECHANGED || Event.Id == WM_SYSCOLORCHANGE || Event.Id == WM_DPICHANGED_AFTERPARENT))
		Detail::TCheckedItemsAccess::Remeasure(*this);
	return Result;
}

bool TCheckListBox::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_MEASUREITEM)
	{
		auto& Item = *reinterpret_cast<MEASUREITEMSTRUCT*>(LParam);
		if (Item.CtlType == ODT_LISTBOX && Item.CtlID == WParam)
		{
			Item.itemHeight = static_cast<UINT>(Detail::TCheckedItemsAccess::MeasureWindow(*this, GetParent()->GetHandle()).Height);
			Result = TRUE;
			return true;
		}
	}
	if (Message == WM_DRAWITEM)
	{
		const auto& Item = *reinterpret_cast<DRAWITEMSTRUCT*>(LParam);
		if (Item.CtlType == ODT_LISTBOX && Item.CtlID == WParam)
		{
			Detail::TCheckedItemsAccess::Draw(*this, Item);
			Result = TRUE;
			return true;
		}
	}
	return TListBox::ReflectedQuery(Message, WParam, LParam, Result);
}
