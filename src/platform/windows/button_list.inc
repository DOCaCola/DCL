#include "button_list_model.inc"

TButtonItem::TButtonItem(TConstructionKey K)
	: TComponent(
		  K,
		  +[](const TComponent& O)
		  {
			  const auto& Type = O.GetClassIdentity();
			  return Type.IsA(TButtonGroup::StaticIdentity()) || Type.IsA(TButtonCategory::StaticIdentity());
		  })
	, Link_(std::make_shared<Detail::TButtonItemLink>(*this))
{
	auto& Session = *Link_->Session;
	if (Session.PumpRevision == UINT64_MAX)
		throw std::overflow_error("Command registration order exhausted.");
	Session.SingleCommandViews.emplace_back(Link_);
	Link_->RegistrationOrder = Session.PumpRevision++;
}

void TButtonItem::PrepareDisposal() noexcept
{
	Detail::TCommandLinkAccess::Detach(*Link_);
	auto& Session = *Link_->Session;
	if (std::erase_if(Session.SingleCommandViews,
			[&](const auto& Weak)
			{
				auto View = Weak.lock();
				return !View || View.get() == Link_.get();
			}))
		Detail::AdvancePumpRevision(Session);
	TComponent::PrepareDisposal();
}

TButtonCategory::TButtonCategory(TConstructionKey K)
	: TComponent(
		  K,
		  +[](const TComponent& O)
		  {
			  return O.GetClassIdentity().IsA(TCategoryButtons::StaticIdentity());
		  })
{
}

TCustomButtonList::TCustomButtonList(TConstructionKey K, unsigned Options)
	: TCustomControl(K)
	, Options_(Options)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 100, 100 });
	SetBackgroundColor(TParentColor{});
}

std::optional<TContentColorDefaults> TCustomButtonList::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

TButtonGroup::TButtonGroup(TConstructionKey K)
	: TCustomButtonList(K, static_cast<unsigned>(TButtonGroupOption::ShowCaptions))
	, Click_(*this)
	, HotButton_(*this)
	, ReorderButton_(*this)
{
}

TCategoryButtons::TCategoryButtons(TConstructionKey K)
	: TCustomButtonList(
		  K, TCategoryButtonOption::GradientFill | TCategoryButtonOption::ShowCaptions | TCategoryButtonOption::VerticalCategoryCaptions)
	, Click_(*this)
	, Collapse_(*this)
	, HotButton_(*this)
	, CategoryClicked_(*this)
	, ReorderButton_(*this)
	, ReorderCategory_(*this)
{
}

std::wstring_view TButtonItem::EffectiveCaption() const
{
	return GetAction() ? Action_.Get()->GetCaption() : GetCaption();
}

int TButtonItem::EffectiveImageIndex() const
{
	return GetAction() ? Action_.Get()->GetImageIndex() : GetImageIndex();
}

bool TButtonItem::CanExecute() const
{
	if (!GetAction().GetIdentity())
		return true;
	if (!Action_ || !Action_.Get()->GetEnabled())
		return false;
	const auto List = Action_.Get()->GetActionList();
	if (!List)
		return false;
	auto* Control = Link_->CommandControl();
	auto* Root = Control ? Detail::ComponentCommandRoot(*Control) : nullptr;
	return (!Root || Root->IsLoading() || Detail::IncludesActionList(*Root, Root->GetActionList().Get(), List.Get())) &&
		(GetMode() == TCreationMode::Design || List.Get()->Find(Action_.Get()->GetActionId()).Get() == Action_.Get());
}

void TButtonItem::PrepareOwnedComponentAdoption(TComponent&)
{
	throw std::invalid_argument("A button item cannot own components.");
}

TComponentRef<TButtonItem> TCustomButtonList::GetSelectedItem() const
{
	GetContext().CheckThread();
	return Selected_;
}

TComponentRef<TComponent> TCustomButtonList::GetHotItem() const
{
	GetContext().CheckThread();
	return Hot_;
}

TEvent<int>& TButtonGroup::GetOnButtonClicked()
{
	return Click_;
}

TEvent<TButtonItem&>& TCategoryButtons::GetOnButtonClicked()
{
	return Click_;
}

TEvent<TButtonCategory&, bool>& TCategoryButtons::GetOnCategoryCollapse()
{
	return Collapse_;
}

TButtonItem& TButtonGroup::AddItem()
{
	return Create<TButtonItem>();
}

TButtonItem& TButtonGroup::GetItem(std::size_t I) const
{
	return static_cast<TButtonItem&>(GetComponent(I));
}

void TButtonGroup::MoveItem(std::size_t From, std::size_t To)
{
	MoveOwnedComponent(GetItem(From), To);
	if (From == To)
		return;
	Detail::RedrawButtons(*this);
	if (GetMode() == TCreationMode::Runtime && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				ReorderButton_.Invoke(Detail::CheckedIntegerCast<int>(From), Detail::CheckedIntegerCast<int>(To));
			});
}

void TButtonGroup::PrepareOwnedComponentAdoption(TComponent& C)
{
	if (!C.GetClassIdentity().IsA(TButtonItem::StaticIdentity()))
		throw std::invalid_argument("Unexpected collection member.");
}

TButtonItem& TButtonCategory::AddItem()
{
	return Create<TButtonItem>();
}

TButtonItem& TButtonCategory::GetItem(std::size_t I) const
{
	return static_cast<TButtonItem&>(GetComponent(I));
}

void TButtonCategory::MoveItem(std::size_t From, std::size_t To)
{
	MoveHere(GetItem(From), To);
}

void TButtonCategory::MoveHere(TButtonItem& Item, std::size_t Position)
{
	auto& Source = static_cast<TButtonCategory&>(*Item.GetOwner());
	const bool Moved = &Source != this || Position != static_cast<std::size_t>(Detail::TButtonListAccess::ItemIndex(Item));
	MoveOwnedComponent(Item, Position);
	if (!Moved)
		return;
	Detail::RedrawButtons(*this);
	if (auto* List = static_cast<TCategoryButtons*>(GetOwner()); List && List->GetMode() == TCreationMode::Runtime && List->IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				List->GetOnReorderButton().Invoke(Item, Source, *this);
			});
}

void TButtonCategory::CopyHere(const TButtonItem& Item, std::size_t Position)
{
	auto& Copy = AddItem();
	Copy.Caption = Item.Caption;
	Copy.ImageIndex = Item.ImageIndex;
	Copy.Action = Item.Action;
	MoveOwnedComponent(Copy, Position);
	Detail::RedrawButtons(*this);
}

void TButtonCategory::PrepareOwnedComponentAdoption(TComponent& C)
{
	if (!C.GetClassIdentity().IsA(TButtonItem::StaticIdentity()))
		throw std::invalid_argument("Unexpected collection member.");
}

TButtonCategory& TCategoryButtons::AddCategory()
{
	return Create<TButtonCategory>();
}

TButtonCategory& TCategoryButtons::GetCategory(std::size_t I) const
{
	return static_cast<TButtonCategory&>(GetComponent(I));
}

void TCategoryButtons::MoveCategory(std::size_t From, std::size_t To)
{
	auto& Moved = GetCategory(From);
	auto& Target = GetCategory(To);
	MoveOwnedComponent(Moved, To);
	if (From == To)
		return;
	Detail::RedrawButtons(*this);
	if (GetMode() == TCreationMode::Runtime && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				ReorderCategory_.Invoke(Moved, Target);
			});
}

void TCategoryButtons::PrepareOwnedComponentAdoption(TComponent& C)
{
	if (!C.GetClassIdentity().IsA(TButtonCategory::StaticIdentity()))
		throw std::invalid_argument("Unexpected collection member.");
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TCustomButtonList::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	if (Change.Source == this && Change.Destination == this)
		return {};
	return TComponent::PrepareOwnershipChange(Change);
}

void TCustomButtonList::OwnedComponentAdded(TComponent&) noexcept
{
	Detail::RedrawButtons(*this);
}

void TCustomButtonList::OwnedComponentRemoved(TComponent&) noexcept
{
	Detail::RedrawButtons(*this);
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TButtonCategory::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	if (Change.Source == this && Change.Destination && Change.Destination->GetClassIdentity().IsA(TButtonCategory::StaticIdentity()) &&
		Change.Destination->GetOwner() == GetOwner())
		return {};
	return TComponent::PrepareOwnershipChange(Change);
}

void TButtonCategory::OwnedComponentAdded(TComponent&) noexcept
{
	Detail::RedrawButtons(*this);
}

void TButtonCategory::OwnedComponentRemoved(TComponent&) noexcept
{
	Detail::RedrawButtons(*this);
}

#ifdef DCL_RUNTIME_INSTRUMENTED
namespace Detail
{
	thread_local std::size_t ButtonCellCount = 0;

	std::size_t TWidgetTestAccess::TakeButtonCellCount() noexcept
	{
		return std::exchange(ButtonCellCount, 0);
	}
}
#endif

struct TCustomButtonList::TLayout
{
	struct TSection
	{
		const TComponent* Owner;
		TButtonCategory* Heading;
		RECT Header;
		int Left, Top, Width, Columns, Count;
	};

	std::vector<TSection> Sections;
	bool Across, Group;
	int Height = 0, Extent = 0, Page = 0;

	RECT Rect(int X, int Y, int W, int H) const
	{
		return Across ? RECT{ Y, X, Y + H, X + W } : RECT{ X, Y, X + W, Y + H };
	}

	explicit TLayout(const TCustomButtonList& List)
		: Across(List.Flow_ == TButtonFlow::Horizontal)
		, Group(!List.HasCategories())
	{
		RECT Client{};
		if (!List.GetHandle() || !GetClientRect(List.GetHandle(), &Client))
			return;
		Page = Across ? Client.right : Client.bottom;
		const auto Dpi = *List.GetWindowDpi();
		const auto Size = LogicalToPixels(TLogicalSize{ List.Width_, List.Height_ }, Dpi);
		const int Edge = LogicalToPixels(TLogicalSize{ List.Border_, 0 }, Dpi).Width;
		const bool Full =
			Group ? HasButtonOption(List.Options_, TButtonGroupOption::FullSize) : HasButtonOption(List.Options_, TCategoryButtonOption::FullSize);
		const int Breadth = std::max<int>(1, (Across ? Client.bottom : Client.right) - Edge * 2);
		const int Header = std::max(1, MulDiv(23, Dpi.GetValue(), 96));
		Height = std::max(1, Across ? Size.Width : Size.Height);
		int Along = Edge - List.Offset_;
		const auto Add = [&](const TComponent& Owner, TButtonCategory* Heading)
		{
			const int Count = Heading && Heading->Collapsed ? 0 : Detail::CheckedIntegerCast<int>(Owner.GetComponentCount());
			const bool Side = Heading && Count && (Across != HasButtonOption(List.Options_, TCategoryButtonOption::VerticalCategoryCaptions));
			const int Inset = Side ? Header : 0;
			const int Space = std::max(1, Breadth - Inset);
			const int Width = Full ? Space : std::min(Space, std::max(1, Across ? Size.Height : Size.Width));
			const int Columns = std::max(1, Space / Width);
			const int Start = Along;
			if (Heading && !Side)
				Along += Header;
			const int Top = Along;
			Along += ((Count + Columns - 1) / Columns) * Height;
			if (Side)
				Along = std::max(Along, Start + Header);
			const auto Bounds = Side ? Rect(Edge, Start, std::min(Header, Breadth), Along - Start) : Rect(Edge, Start, Breadth, Header);
			Sections.push_back({ &Owner, Heading, Bounds, Edge + Inset, Top, Width, Columns, Count });
		};
		if (Group)
		{
			if (List.GetComponentCount())
				Add(List, nullptr);
		}
		else
		{
			Sections.reserve(List.GetComponentCount());
			for (std::size_t I = 0; I < List.GetComponentCount(); ++I)
			{
				auto& Category = static_cast<TButtonCategory&>(List.GetComponent(I));
				Add(Category, &Category);
			}
		}
		Extent = Along + List.Offset_ + Edge;
	}

	RECT Bounds(const TSection& S, int Index) const
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		++Detail::ButtonCellCount;
#endif
		return Rect(S.Left + Index % S.Columns * S.Width, S.Top + Index / S.Columns * Height, S.Width, Height);
	}

	RECT Bounds(const TComponent& Entry) const
	{
		for (const auto& S : Sections)
		{
			if (S.Heading == &Entry)
				return S.Header;
			if (S.Count && S.Owner == Entry.GetOwner())
				return Bounds(S, Detail::TButtonListAccess::ItemIndex(static_cast<const TButtonItem&>(Entry)));
		}
		return {};
	}

	TComponent* Hit(POINT P) const
	{
		for (const auto& S : Sections)
		{
			if (S.Heading && PtInRect(&S.Header, P))
				return S.Heading;
			const int X = (Across ? P.y : P.x) - S.Left, Y = (Across ? P.x : P.y) - S.Top;
			if (X < 0 || Y < 0 || X >= S.Columns * S.Width)
				continue;
			const int I = (Y / Height) * S.Columns + X / S.Width;
			if (I < S.Count)
				return &S.Owner->GetComponent(I);
		}
		return nullptr;
	}

	TComponent& End(bool Last) const
	{
		const auto& S = Last ? Sections.back() : Sections.front();
		if (S.Heading && (!Last || !S.Count))
			return *S.Heading;
		return S.Owner->GetComponent(Last ? S.Count - 1 : 0);
	}

	int Clamp(int Position) const
	{
		return std::clamp(Position, 0, std::max(0, Extent - Page));
	}

	void Focus(TCustomButtonList& List, TComponent& Entry) const
	{
		List.Focused_ = TComponentRef<TComponent>(Entry);
		const auto R = Bounds(Entry);
		const int Start = Across ? R.left : R.top, Stop = Across ? R.right : R.bottom;
		if (Start < 0)
			List.Offset_ = Clamp(List.Offset_ + Start);
		else if (Stop > Page)
			List.Offset_ = Clamp(List.Offset_ + Stop - Page);
		List.Invalidate();
	}

	template<class F>
	void Visit(const RECT* Clip, const F& Visitor) const
	{
		for (const auto& S : Sections)
		{
			if (S.Heading)
				Visitor(TCell{ S.Heading, S.Header });
			int First = 0, EndIndex = S.Count;
			if (Clip)
			{
				const int Start = std::max<int>(0, Across ? Clip->left : Clip->top);
				const int Stop = std::min<int>(Page, Across ? Clip->right : Clip->bottom);
				First = std::max(0, Start - S.Top) / Height * S.Columns;
				EndIndex = std::min(S.Count, std::max(0, Stop - S.Top + Height - 1) / Height * S.Columns);
			}
			for (int I = First; I < EndIndex; ++I)
				Visitor(TCell{ &S.Owner->GetComponent(I), Bounds(S, I) });
		}
	}
};

RECT TCustomButtonList::GetEntryRect(const TComponent& Entry) const
{
	return TLayout(*this).Bounds(Entry);
}

TComponent* TCustomButtonList::EntryAt(POINT P) const
{
	return TLayout(*this).Hit(P);
}

void TCustomButtonList::Scroll(int Position)
{
	const int Next = TLayout(*this).Clamp(Position);
	if (Offset_ != Next)
	{
		Offset_ = Next;
		Invalidate();
	}
}

void TCustomButtonList::FocusEntry(TComponent& Entry)
{
	TLayout(*this).Focus(*this, Entry);
}

void TCustomButtonList::Activate(TComponent& Entry)
{
	if (GetMode() != TCreationMode::Runtime || !GetEnabled())
		return;
	ActivateEntry(Entry);
}

bool TCustomButtonList::ActivateButton(TButtonItem& Button, bool Select)
{
	if (!Button.CanExecute())
		return false;
	FocusEntry(Button);
	if (Select)
		Selected_ = TComponentRef<TButtonItem>(Button);
	if (auto Action = Button.GetAction())
	{
		Detail::TCommandAccess::ExecuteLinked(*Action.Get(), Button);
		return false;
	}
	return true;
}

void TButtonGroup::ActivateEntry(TComponent& Entry)
{
	auto& Button = static_cast<TButtonItem&>(Entry);
	if (ActivateButton(Button, HasButtonOption(Options_, TButtonGroupOption::GroupStyle)))
		Detail::ApplicationCallback(
			[&]
			{
				Click_.Invoke(Detail::TButtonListAccess::ItemIndex(Button));
			});
}

void TCategoryButtons::ActivateEntry(TComponent& Entry)
{
	if (IsHeader(Entry))
	{
		auto& Category = static_cast<TButtonCategory&>(Entry);
		const TComponentRef<TButtonCategory> Live(Category);
		FocusEntry(Entry);
		Category.Collapsed = !Category.Collapsed;
		if (Live && Live.Get()->GetOwner() == this)
			Detail::ApplicationCallback(
				[&]
				{
					CategoryClicked_.Invoke(Category);
				});
		return;
	}
	auto& Button = static_cast<TButtonItem&>(Entry);
	if (ActivateButton(Button, true))
		Detail::ApplicationCallback(
			[&]
			{
				Click_.Invoke(Button);
			});
}

void TCustomButtonList::SetHotEntry(TComponentRef<TComponent> Entry)
{
	if (Hot_.Get() == Entry.Get())
		return;
	const auto Button = [&](TComponent* E)
	{
		return E && !IsHeader(*E) ? static_cast<TButtonItem*>(E) : nullptr;
	};
	auto* Previous = Button(Hot_.Get());
	auto* Current = Button(Entry.Get());
	Hot_ = Entry;
	Invalidate();
	if (Previous != Current && GetMode() == TCreationMode::Runtime && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				HotButtonChanged(Previous, Current);
			});
}

void TButtonGroup::HotButtonChanged(TButtonItem*, TButtonItem* Current)
{
	HotButton_.Invoke(Current ? Detail::TButtonListAccess::ItemIndex(*Current) : -1);
}

void TCategoryButtons::HotButtonChanged(TButtonItem* Previous, TButtonItem* Current)
{
	TButtonHotArgs Args;
	if (Previous)
		Args.Previous = TComponentRef<TButtonItem>(*Previous);
	if (Current)
		Args.Current = TComponentRef<TButtonItem>(*Current);
	HotButton_.Invoke(Args);
}

void TButtonGroup::DropEntry(TComponent& Start, TComponent& Target, bool)
{
	MoveItem(Detail::TButtonListAccess::ItemIndex(static_cast<TButtonItem&>(Start)),
		Detail::TButtonListAccess::ItemIndex(static_cast<TButtonItem&>(Target)));
}

void TCategoryButtons::DropEntry(TComponent& Start, TComponent& Target, bool Copy)
{
	if (IsHeader(Start))
	{
		if (IsHeader(Target))
		{
			const auto Index = [&](const TComponent& Category)
			{
				std::size_t I = 0;
				while (&GetCategory(I) != &Category)
					++I;
				return I;
			};
			MoveCategory(Index(Start), Index(Target));
		}
		return;
	}
	auto& Button = static_cast<TButtonItem&>(Start);
	const bool Append = IsHeader(Target);
	auto& Category = static_cast<TButtonCategory&>(Append ? Target : *Target.GetOwner());
	const auto To =
		Append ? Category.GetItemCount() : static_cast<std::size_t>(Detail::TButtonListAccess::ItemIndex(static_cast<TButtonItem&>(Target)));
	if (Copy && HasButtonOption(Options_, TCategoryButtonOption::AllowCopyingButtons))
		Category.CopyHere(Button, To);
	else if (Button.GetOwner() == &Category)
		Category.MoveHere(Button, Append ? To - 1 : To);
	else if (Button.GetName().empty() || !Category.FindComponent(Button.GetName()))
		Category.MoveHere(Button, To);
}

bool TCustomButtonList::Input(const TCustomInput& V)
{
	if (V.Kind == TCustomInputKind::Wheel)
	{
		Scroll(Offset_ - MulDiv(V.WheelDelta, 3 * MulDiv(Height_, GetWindowDpi()->GetValue(), 96), WHEEL_DELTA));
		return true;
	}
	const TLayout Layout(*this);
	TComponentRef<TComponent> Hit;
	if (V.Kind != TCustomInputKind::KeyDown)
	{
		if (auto* At = Layout.Hit({ V.ClientPosition.X, V.ClientPosition.Y }))
			Hit = TComponentRef<TComponent>(*At);
	}
	if (V.Kind == TCustomInputKind::PointerMove)
	{
		if (!Hot_ && Hit)
		{
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, GetHandle(), 0 };
			TrackMouseEvent(&Track);
		}
		SetHotEntry(Hit);
		return true;
	}
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		if (Hit)
		{
			const auto Window = GetHandle();
			if (IsWindowVisible(Window) && GetFocus() != Window)
			{
				const TComponentRef<TCustomButtonList> Self(*this);
				SetFocus(Window);
				if (!Self || Self.Get()->GetHandle() != Window || !Hit)
					return true;
			}
			Pressed_ = Hit;
			Down_ = V.ClientPosition;
			FocusEntry(*Hit.Get());
			Detail::CaptureGesture(GetHandle());
		}
		return true;
	}
	if (V.Kind == TCustomInputKind::PointerUp && V.Button == TPointerButton::Left)
	{
		auto Start = std::exchange(Pressed_, {});
		if (GetCapture() == GetHandle())
			ReleaseCapture();
		if (Start && Hit && Start.Get() != Hit.Get() && HasButtonOption(Options_, TButtonGroupOption::AllowReorder) &&
			(std::abs(V.ClientPosition.X - Down_.X) >= GetSystemMetrics(SM_CXDRAG) ||
				std::abs(V.ClientPosition.Y - Down_.Y) >= GetSystemMetrics(SM_CYDRAG)))
		{
			DropEntry(*Start.Get(), *Hit.Get(), V.Control);
		}
		else if (Hit && Hit.Get() == Start.Get())
			Activate(*Hit.Get());
		return true;
	}
	if (V.Kind != TCustomInputKind::KeyDown || Layout.Sections.empty())
		return false;
	auto* Current = Focused_.Get();
	auto Bounds = Current ? Layout.Bounds(*Current) : RECT{};
	if (IsRectEmpty(&Bounds))
	{
		Current = &Layout.End(false);
		Bounds = Layout.Bounds(*Current);
	}
	if (V.Key == VK_RETURN || V.Key == VK_SPACE)
	{
		Activate(*Current);
		return true;
	}
	if (V.Key == VK_HOME || V.Key == VK_END)
	{
		Layout.Focus(*this, Layout.End(V.Key == VK_END));
		return true;
	}
	if (!Layout.Group && !V.Alt)
	{
		if (V.Key == VK_MULTIPLY)
		{
			// A collapse handler can remove or move later categories.
			const TComponentRef<TCustomButtonList> Self(*this);
			std::vector<TComponentRef<TButtonCategory>> Categories;
			for (const auto& Section : Layout.Sections)
				Categories.emplace_back(*Section.Heading);
			for (const auto& Category : Categories)
				if (Self && Category && Category.Get()->GetOwner() == this)
					Category.Get()->SetCollapsed(false);
			return true;
		}
		if (IsHeader(*Current))
		{
			auto& Heading = static_cast<TButtonCategory&>(*Current);
			if (V.Key == VK_ADD || V.Key == VK_SUBTRACT || (V.Key == VK_LEFT && !Heading.Collapsed) || (V.Key == VK_RIGHT && Heading.Collapsed))
			{
				Layout.Focus(*this, Heading);
				Heading.Collapsed = V.Key == VK_SUBTRACT || V.Key == VK_LEFT;
				return true;
			}
			if (V.Key == VK_RIGHT && Heading.GetComponentCount())
			{
				Layout.Focus(*this, Heading.GetComponent(0));
				return true;
			}
		}
		else if (V.Key == VK_LEFT)
		{
			for (const auto& Section : Layout.Sections)
			{
				if (Section.Owner != Current->GetOwner() || (!V.Control && Section.Columns > 1))
					continue;
				Layout.Focus(*this, *Section.Heading);
				if (V.Control)
					Section.Heading->Collapsed = true;
				return true;
			}
		}
	}
	const bool Page = V.Key == VK_PRIOR || V.Key == VK_NEXT;
	if (!Page && V.Key != VK_LEFT && V.Key != VK_RIGHT && V.Key != VK_UP && V.Key != VK_DOWN)
		return false;
	const bool X = Page ? Layout.Across : V.Key == VK_LEFT || V.Key == VK_RIGHT;
	const int Sign = V.Key == VK_LEFT || V.Key == VK_UP || V.Key == VK_PRIOR ? -1 : 1;
	const int Distance = Page ? std::max(1, Layout.Page / Layout.Height) * Layout.Height : 0;
	const auto Center = [](RECT R)
	{
		return POINT{ (R.left + R.right) / 2, (R.top + R.bottom) / 2 };
	};
	const auto P = Center(Bounds);
	TComponent* Best = nullptr;
	long long Score = LLONG_MAX;
	Layout.Visit(nullptr,
		[&](const TCell& C)
		{
			const auto Q = Center(C.Bounds);
			const auto D = (X ? Q.x - P.x : Q.y - P.y) * Sign;
			const auto Cross = std::abs(X ? Q.y - P.y : Q.x - P.x);
			const auto Cost = static_cast<long long>(Cross) * 65536 + std::abs(D - Distance);
			if (D > 0 && Cost < Score)
			{
				Best = C.Entry;
				Score = Cost;
			}
		});
	Layout.Focus(*this, Best ? *Best : *Current);
	return true;
}

UINT TCustomButtonList::GetDialogCode() const
{
	return DLGC_WANTARROWS;
}

void TCustomButtonList::CancelInteraction()
{
	if (Pressed_)
	{
		Pressed_ = {};
		Detail::RedrawButtons(*this);
	}
}

bool TCustomButtonList::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& R)
{
	if (M == WM_GETDLGCODE && W == VK_RETURN && GetComponentCount())
	{
		R = GetDialogCode() | DLGC_WANTMESSAGE;
		return true;
	}
	if (M == WM_MOUSELEAVE)
	{
		SetHotEntry({});
		return false;
	}
	if (M == WM_SETFOCUS && !Focused_)
	{
		const TLayout Layout(*this);
		if (!Layout.Sections.empty())
			Layout.Focus(*this, Layout.End(false));
	}
	if (M == WM_VSCROLL || M == WM_HSCROLL)
	{
		SCROLLINFO S{ sizeof(S), SIF_ALL };
		GetScrollInfo(GetHandle(), M == WM_VSCROLL ? SB_VERT : SB_HORZ, &S);
		int Pos = Offset_;
		switch (LOWORD(W))
		{
			case SB_TOP:
				Pos = 0;
				break;
			case SB_BOTTOM:
				Pos = S.nMax;
				break;
			case SB_LINEUP:
				Pos -= 16;
				break;
			case SB_LINEDOWN:
				Pos += 16;
				break;
			case SB_PAGEUP:
				Pos -= S.nPage;
				break;
			case SB_PAGEDOWN:
				Pos += S.nPage;
				break;
			case SB_THUMBTRACK:
			case SB_THUMBPOSITION:
				Pos = S.nTrackPos;
				break;
			default:
				return false;
		}
		Scroll(Pos);
		R = 0;
		return true;
	}
	return TCustomControl::NativeMessage(M, W, L, R);
}

void TCustomButtonList::Paint(HDC Dc, const RECT& Clip)
{
	const auto Dpi = *GetWindowDpi();
	auto& Themes = ExistingSession(GetContext())->Themes;
	auto Buttons = Themes.Prepare(Dpi, L"TOOLBAR");
	auto Headers = Themes.Prepare(Dpi, L"EXPLORERBAR");
	TLayout Layout(*this);
	const bool Across = Layout.Across, Group = Layout.Group;
	const int Extent = Layout.Extent, Page = Layout.Page;
	SCROLLINFO Range{ sizeof(Range), SIF_PAGE | SIF_RANGE | SIF_POS, 0, std::max(0, Extent - 1),
		static_cast<UINT>(std::min(Page, std::max(1, Extent))), Offset_ };
	SCROLLINFO Current{ sizeof(Current), Range.fMask };
	const int Bar = Across ? SB_HORZ : SB_VERT;
	if (!GetScrollInfo(GetHandle(), Bar, &Current) || Range.nMax != Current.nMax || Range.nPage != Current.nPage || Range.nPos != Current.nPos)
		SetScrollInfo(GetHandle(), Bar, &Range, TRUE);
	if (GetWindowLongPtrW(GetHandle(), GWL_STYLE) & (Across ? WS_VSCROLL : WS_HSCROLL))
		ShowScrollBar(GetHandle(), Across ? SB_VERT : SB_HORZ, FALSE);
	const int Adjusted = Layout.Clamp(Offset_);
	if (Adjusted != Offset_)
	{
		Offset_ = Adjusted;
		Layout = TLayout(*this);
	}
	Detail::TCanvasDcScope Saved(Dc);
	SetBkMode(Dc, TRANSPARENT);
	const auto Content = Detail::TNativeThemeAccess::View(*this);
	Layout.Visit(&Clip,
		[&](const TCell& Cell)
		{
			RECT Intersection{};
			RECT R = Cell.Bounds;
			if (!IntersectRect(&Intersection, &R, &Clip))
				return;
			auto* Cat = IsHeader(*Cell.Entry) ? static_cast<TButtonCategory*>(Cell.Entry) : nullptr;
			auto* Item = Cat ? nullptr : static_cast<TButtonItem*>(Cell.Entry);
			const bool Hot = Hot_.Get() == Cell.Entry, Down = Pressed_.Get() == Cell.Entry;
			const bool Selected = Item && (Selected_.Get() == Item || (Item->Action && Item->Action.Get()->Checked));
			const bool Available = GetEnabled() && (!Item || Item->CanExecute());
			const bool Side = Cat && !Cat->Collapsed && Cat->GetComponentCount() &&
				(Across != HasButtonOption(Options_, TCategoryButtonOption::VerticalCategoryCaptions));
			if (Item)
			{
				int State = !Available ? TS_DISABLED : Down ? TS_PRESSED : Selected ? (Hot ? TS_HOTCHECKED : TS_CHECKED) : Hot ? TS_HOT : TS_NORMAL;
				if (Buttons)
					DrawThemeBackground(Buttons->GetHandle(), Dc, TP_BUTTON, State, &R, nullptr);
				else
					DrawFrameControl(Dc, &R, DFC_BUTTON, DFCS_BUTTONPUSH | (Down || Selected ? DFCS_PUSHED : 0) | (!Available ? DFCS_INACTIVE : 0));
			}
			else
			{
				if (Headers && HasButtonOption(Options_, TCategoryButtonOption::GradientFill))
					DrawThemeBackground(Headers->GetHandle(), Dc, EBP_NORMALGROUPHEAD, 0, &R, nullptr);
				else
					FillRect(Dc, &R, ::Dcl::SystemColorBrush(Hot ? COLOR_3DLIGHT : COLOR_BTNFACE));
				if (HasButtonOption(Options_, TCategoryButtonOption::CaptionOnlyBorder))
					DrawEdge(Dc, &R, BDR_RAISEDINNER, BF_RECT);
			}
			if (Focused_.Get() == Cell.Entry && GetFocus() == GetHandle())
				DrawFocusRect(Dc, &R);
			InflateRect(&R, -2, -2);
			::SetTextColor(Dc, (Available ? Content->Text : Content->DisabledText)->GetProjection().Color);
			if (Item)
			{
				auto Source = GetImages();
				if (!Source && Item->Action && Item->Action.Get()->GetActionList())
					Source = Item->Action.Get()->GetActionList().Get()->GetImages();
				const int Image = Item->EffectiveImageIndex();
				if (Source && Image >= 0 && static_cast<std::size_t>(Image) < Source.Get()->GetCount())
				{
					auto View = Source.Get()->AcquireNativeView(Dpi);
					const auto Size = View.GetPixelSize();
					ImageList_Draw(View.GetHandle(), Image, Dc, R.left, (R.top + R.bottom - Size.Height) / 2, ILD_TRANSPARENT);
					R.left += Size.Width + 2;
				}
				if (Group ? HasButtonOption(Options_, TButtonGroupOption::ShowCaptions)
						  : HasButtonOption(Options_, TCategoryButtonOption::ShowCaptions))
				{
					const auto Text = Item->EffectiveCaption();
					DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &R, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
				}
			}
			else
			{
				const int SideLength =
					std::max(1, std::min({ static_cast<int>(R.right - R.left), static_cast<int>(R.bottom - R.top), MulDiv(14, Dpi.GetValue(), 96) }));
				RECT Glyph{ R.left, R.top, R.left + SideLength, R.top + SideLength };
				if (HasButtonOption(Options_, TCategoryButtonOption::UsePlusMinus) || !Headers)
				{
					DrawTextW(Dc, Cat->Collapsed ? L"+" : L"\x2212", 1, &Glyph, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
				}
				else
					DrawThemeBackground(
						Headers->GetHandle(), Dc, Cat->Collapsed ? EBP_NORMALGROUPEXPAND : EBP_NORMALGROUPCOLLAPSE, Hot ? 2 : 1, &Glyph, nullptr);
				bool Vertical = (Across && !Side) || (!Across && Side);
				LOGFONTW LF{};
				GetObjectW(GetCurrentObject(Dc, OBJ_FONT), sizeof(LF), &LF);
				if (HasButtonOption(Options_, TCategoryButtonOption::BoldCaptions))
					LF.lfWeight = FW_BOLD;
				if (Vertical)
					LF.lfEscapement = LF.lfOrientation = 900;
				HFONT HeaderFont = CreateFontIndirectW(&LF);
				auto Old = SelectObject(Dc, HeaderFont);
				if (Vertical)
				{
					RECT TextClip{ R.left, Glyph.bottom, R.right, R.bottom };
					ExtTextOutW(Dc, R.left, R.bottom, ETO_CLIPPED, &TextClip, Cat->Caption.data(), static_cast<UINT>(Cat->Caption.size()), nullptr);
				}
				else
				{
					R.left = Glyph.right + 2;
					DrawTextW(Dc, Cat->Caption.data(), static_cast<int>(Cat->Caption.size()), &R,
						DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
				}
				SelectObject(Dc, Old);
				DeleteObject(HeaderFont);
			}
		});
}

std::shared_ptr<Detail::TPreparedImageClient> TCustomButtonList::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(Images_))
		return {};
	return std::make_shared<Detail::TButtonListAccess::TImageRemap>(*this, Change);
}

DCL_BEGIN_COLD_CODE
#include "button_list_metadata.inc"
DCL_END_COLD_CODE
