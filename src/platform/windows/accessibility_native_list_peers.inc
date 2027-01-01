std::size_t NativeListPartIndex(const TListBox& C, TAccessiblePartId Part)
{
	const auto Parts = TListBoxAccessibilityAccess::Parts(C);
	const auto Found = std::find(Parts.begin(), Parts.end(), Part);
	if (!Part || Found == Parts.end())
		throw std::out_of_range("The accessible list item is unavailable.");
	return static_cast<std::size_t>(Found - Parts.begin());
}

struct TNativeListScroll
{
	int First = 0, Last = 0, Page = 1, Count = 0;
	RECT Item{}, Client{};
};

TNativeListScroll ReadNativeListScroll(TComponentRef<TListBox> Owner, TAccessiblePartId Part = 0)
{
	const auto& C = *Owner.Get();
	const auto Window = C.GetHandle();
	const auto Native = TNativeAccessibilityAccess::Generation(C), Meaning = TNativeAccessibilityAccess::Meaning(C);
	const auto Send = [&](UINT Message, WPARAM W = 0, LPARAM L = 0)
	{
		const auto Result = SendMessageW(Window, Message, W, L);
		const auto* Live = Owner.Get();
		if (!Live || Live->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*Live) != Native ||
			TNativeAccessibilityAccess::Meaning(*Live) != Meaning)
			throw std::logic_error("Accessible list scroll metrics were superseded.");
		return Result;
	};
	TNativeListScroll Info;
	Info.Count = static_cast<int>(Send(LB_GETCOUNT));
	Info.First = static_cast<int>(Send(LB_GETTOPINDEX));
	const auto Height = Send(LB_GETITEMHEIGHT);
	if (Info.Count < 0 || Info.First < 0 || Height <= 0)
		throw std::runtime_error("Invalid native list scroll metrics.");
	RequireGeometry(GetClientRect(Window, &Info.Client), "GetClientRect accessible list scroll");
	Info.Page = (std::max)(1, static_cast<int>((Info.Client.bottom - Info.Client.top) / Height));
	Info.Last = (std::max)(0, Info.Count - Info.Page);
	if (Info.Last)
	{
		SCROLLINFO Bar{ sizeof(Bar), SIF_RANGE | SIF_PAGE | SIF_POS };
		RequireGeometry(GetScrollInfo(Window, SB_VERT, &Bar), "GetScrollInfo accessible list");
		Info.Page = (std::max)(1, static_cast<int>(Bar.nPage));
		Info.Last = Bar.nMax - (std::max)(static_cast<int>(Bar.nPage) - 1, 0);
	}
	if (Part && Send(LB_GETITEMRECT, NativeListPartIndex(*Owner.Get(), Part), reinterpret_cast<LPARAM>(&Info.Item)) == LB_ERR)
		throw std::runtime_error("Native accessible list scroll item geometry failed.");
	return Info;
}

TCheckListBox* NativeCheckedList(TComponent* Owner)
{
	return Owner && Owner->GetClassIdentity().IsA(TCheckListBox::StaticIdentity()) ? static_cast<TCheckListBox*>(Owner) : nullptr;
}

TAccessibleSnapshot ReadNativeListItem(TComponentRef<TListBox> Owner, TAccessiblePartId Part)
{
	auto* C = Owner.Get();
	if (!C)
		throw std::out_of_range("The accessible list is unavailable.");
	const auto Index = NativeListPartIndex(*C, Part);
	auto S = ReadNativeAccessibleControl(*C, TAccessibleRole::ListItem, false, true);
	S.Name = C->GetItem(Index);
	const auto Window = C->GetHandle();
	if (Window)
	{
		const auto Native = TNativeAccessibilityAccess::Generation(*C), Meaning = TNativeAccessibilityAccess::Meaning(*C);
		const auto Send = [&](UINT Message, WPARAM W = 0, LPARAM L = 0)
		{
			const auto Result = SendMessageW(Window, Message, W, L);
			auto* Live = Owner.Get();
			if (!Live || Live->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*Live) != Native ||
				TNativeAccessibilityAccess::Meaning(*Live) != Meaning)
			{
				if (!Live)
					throw std::out_of_range("The accessible list is unavailable.");
				NativeListPartIndex(*Live, Part);
				throw std::logic_error("Accessible list geometry was superseded.");
			}
			return Result;
		};
		RECT Item{};
		if (Send(LB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Item)) == LB_ERR)
			throw std::runtime_error("Native accessible list item geometry failed.");
		const auto Caret = Send(LB_GETCARETINDEX);
		POINT Origin{};
		RequireGeometry(ClientToScreen(Window, &Origin), "ClientToScreen accessible list item");
		OffsetRect(&Item, Origin.x, Origin.y);
		const RECT Clip{ static_cast<LONG>(S.Bounds.X), static_cast<LONG>(S.Bounds.Y), static_cast<LONG>(S.Bounds.X + S.Bounds.Width),
			static_cast<LONG>(S.Bounds.Y + S.Bounds.Height) };
		RECT Client{};
		RequireGeometry(GetClientRect(Window, &Client), "GetClientRect accessible list item");
		OffsetRect(&Client, Origin.x, Origin.y);
		RECT WithinClient{}, Visible{};
		IntersectRect(&WithinClient, &Item, &Client);
		IntersectRect(&Visible, &WithinClient, &Clip);
		S.Offscreen = S.Offscreen || IsRectEmpty(&Visible);
		S.Bounds = S.Offscreen ? TAccessibleBounds{}
							   : TAccessibleBounds{ static_cast<double>(Visible.left), static_cast<double>(Visible.top),
									 static_cast<double>(Visible.right) - Visible.left, static_cast<double>(Visible.bottom) - Visible.top };
		S.Focused = GetFocus() == Window && Caret == static_cast<LRESULT>(Index);
		C = Owner.Get();
	}
	S.Selected = C->IsCurrentSelected(Index);
	if (const auto* Check = NativeCheckedList(C))
		S.Toggle = Check->GetGrayedIndices().Contains(Index) ? TAccessibleToggleState::Indeterminate
			: Check->GetCheckedIndices().Contains(Index)     ? TAccessibleToggleState::On
															 : TAccessibleToggleState::Off;
	return S;
}

class TCheckedListSourceAdapter final : public TNativeAccessibleSourceAdapter
{
	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		TNativeAccessibleSourceAdapter::ValidateRequest(Source, Request);
		if (Request.Operation != TAccessibleOperation::Toggle)
			return;
		auto* Check = NativeCheckedList(Source.Owner.Get());
		if (!Check)
			throw std::out_of_range("The checked list is unavailable.");
		if (Check->GetDisabledIndices().Contains(NativeListPartIndex(*Check, Request.Part)))
			throw std::logic_error("A disabled row cannot toggle.");
	}
};

class TNativeListPeer final : public TNativePassivePeer
{
public:
	explicit TNativeListPeer(TListBox& C)
		: TNativePassivePeer(C, TAccessibleRole::List, true)
		, List_(C)
	{
		if (NativeCheckedList(&C))
		{
			TNativeAccessibleSourceConfiguration Config;
			Config.Owner = List_;
			Config.Adapter = std::make_shared<const TCheckedListSourceAdapter>();
			TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
		}
	}

	TAccessibleLookup FocusedPart(TAccessiblePartId Part) const override
	{
		const auto Window = Source().GetHandle();
		if (Part || !Window || GetFocus() != Window)
			return { true, {} };
		const auto Index = SendMessageW(Window, LB_GETCARETINDEX, 0, 0);
		const auto Parts = TListBoxAccessibilityAccess::Parts(Source());
		if (Index < 0 || static_cast<std::size_t>(Index) >= Parts.size())
			return { true, {} };
		return { true, TAccessibleReference{ List_, Parts[static_cast<std::size_t>(Index)] } };
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto& C = *List_.Get();
		if (!Id)
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
			if (C.GetMode() == TCreationMode::Runtime)
			{
				Patterns.Add(TAccessiblePattern::Selection);
				Patterns.Add(TAccessiblePattern::Scroll);
			}
			return Patterns;
		}
		(void)NativeListPartIndex(C, Id);
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy };
		if (C.GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::ScrollItem);
			if (C.GetSelectionMode() != TSelectionMode::None)
				Patterns.Add(TAccessiblePattern::SelectionItem);
			if (NativeCheckedList(&C))
				Patterns.Add(TAccessiblePattern::Toggle);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		if (Part)
			return ReadNativeListItem(List_, Part);
		const auto Owner = List_;
		auto S = TNativePassivePeer::ReadState(0);
		const auto& C = *Owner.Get();
		if (C.GetMode() == TCreationMode::Runtime)
		{
			S.SelectionPolicy = { C.GetSelectionMode() == TSelectionMode::MultiSimple || C.GetSelectionMode() == TSelectionMode::MultiExtended,
				false };
			S.Scroll = TAccessibleScroll{};
			if (C.HandleAllocated())
			{
				const auto Info = ReadNativeListScroll(Owner);
				if (Info.Last > 0)
				{
					S.Scroll->VerticalScrollable = true;
					S.Scroll->VerticalPercent = 100.0 * Info.First / Info.Last;
					S.Scroll->VerticalViewSize = (std::min)(100.0, 100.0 * Info.Page / Info.Count);
				}
			}
		}
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		auto& C = Source();
		if (Part)
		{
			NativeListPartIndex(C, Part);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		const auto Parts = TListBoxAccessibilityAccess::Parts(C);
		Result.reserve(Parts.size());
		for (const auto Id : Parts)
			Result.push_back({ TComponentRef<TComponent>(C), Id });
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		auto& C = Source();
		if (!Part)
			return TNativePassivePeer::Parent(0);
		NativeListPartIndex(C, Part);
		return TAccessibleReference{ TComponentRef<TComponent>(C), 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		auto& C = Source();
		if (Part)
		{
			NativeListPartIndex(C, Part);
			return {};
		}
		const auto Parts = TListBoxAccessibilityAccess::Parts(C);
		const auto Current = C.GetCurrentIndices();
		std::vector<TAccessibleReference> Selected;
		Selected.reserve(Current.GetCount());
		for (const auto Index : Current.GetValues())
			Selected.push_back({ TComponentRef<TComponent>(C), Parts[Index] });
		return Selected;
	}

	void Execute(const TAccessibleRequest& R) override
	{
		if (R.Operation == TAccessibleOperation::FocusInternal)
		{
			auto& C = Source();
			if (C.GetMode() != TCreationMode::Runtime || !C.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(C) || !C.GetEnabled())
				throw std::logic_error("The accessible list cannot accept input.");
			if (!std::holds_alternative<std::monostate>(R.Argument))
				throw std::invalid_argument("List focus requires no argument.");
			const auto Index = NativeListPartIndex(C, R.Part);
			// The queue has validated the physical claim; no native read
			// intervenes before the ordinary current-item reducer.
			TListBoxAccessibilityAccess::FocusCurrent(C, Index);
			return;
		}
		const auto Owner = List_;
		const auto State = Read(0);
		auto& C = *Owner.Get();
		if (C.GetMode() != TCreationMode::Runtime || !C.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(C) || !State.Enabled)
			throw std::logic_error("The accessible list cannot accept input.");
		if (R.Operation == TAccessibleOperation::Scroll || R.Operation == TAccessibleOperation::SetScrollPercent ||
			R.Operation == TAccessibleOperation::ScrollIntoView)
		{
			if (R.Operation == TAccessibleOperation::ScrollIntoView)
				NativeListPartIndex(C, R.Part);
			else if (R.Part)
				throw std::invalid_argument("List scrolling requires the container.");
			const auto Info = ReadNativeListScroll(Owner, R.Part);
			std::int64_t Target = Info.First;
			if (R.Operation == TAccessibleOperation::Scroll)
			{
				const auto* Amount = std::get_if<TAccessibleScrollRequest>(&R.Argument);
				if (!Amount)
					throw std::invalid_argument("List Scroll requires scroll amounts.");
				if (Amount->Horizontal != TAccessibleScrollAmount::None ||
					(Amount->Vertical != TAccessibleScrollAmount::None && !State.Scroll->VerticalScrollable))
					throw std::logic_error("The list axis cannot scroll.");
				switch (Amount->Vertical)
				{
					case TAccessibleScrollAmount::LargeDecrement:
						Target -= Info.Page;
						break;
					case TAccessibleScrollAmount::SmallDecrement:
						--Target;
						break;
					case TAccessibleScrollAmount::None:
						break;
					case TAccessibleScrollAmount::LargeIncrement:
						Target += Info.Page;
						break;
					case TAccessibleScrollAmount::SmallIncrement:
						++Target;
						break;
					default:
						throw std::invalid_argument("Invalid list scroll amount.");
				}
			}
			else if (R.Operation == TAccessibleOperation::SetScrollPercent)
			{
				const auto* Percent = std::get_if<TAccessibleScrollPercent>(&R.Argument);
				const auto Valid = [](double V)
				{
					return std::isfinite(V) && (V == -1 || (V >= 0 && V <= 100));
				};
				if (!Percent || !Valid(Percent->Horizontal) || !Valid(Percent->Vertical))
					throw std::invalid_argument("Invalid list scroll percentage.");
				if (Percent->Horizontal != -1 || (Percent->Vertical != -1 && !State.Scroll->VerticalScrollable))
					throw std::logic_error("The list axis cannot scroll.");
				if (Percent->Vertical != -1)
					Target = std::llround(Percent->Vertical * Info.Last / 100.0);
			}
			else
			{
				if (!std::holds_alternative<std::monostate>(R.Argument))
					throw std::invalid_argument("ScrollIntoView requires no argument.");
				const auto Index = NativeListPartIndex(*Owner.Get(), R.Part);
				if (Info.Item.top >= Info.Client.top && Info.Item.bottom <= Info.Client.bottom)
					return;
				Target = Info.Item.top < Info.Client.top ? static_cast<std::int64_t>(Index) : static_cast<std::int64_t>(Index) - Info.Page + 1;
			}
			Target = std::clamp(Target, std::int64_t{ 0 }, static_cast<std::int64_t>(Info.Last));
			if (Target != Info.First)
				TListBoxAccessibilityAccess::ScrollTop(*Owner.Get(), static_cast<int>(Target));
			return;
		}
		if (!std::holds_alternative<std::monostate>(R.Argument))
			throw std::invalid_argument("List selection requires no argument.");
		const auto Index = NativeListPartIndex(C, R.Part);
		if (R.Operation == TAccessibleOperation::Toggle)
		{
			TListBoxAccessibilityAccess::Toggle(C, Index);
			return;
		}
		if (C.GetSelectionMode() == TSelectionMode::None)
			throw std::invalid_argument("The list does not allow selection.");
		const auto Current = C.GetCurrentIndices();
		std::vector<std::size_t> Values(Current.GetValues().begin(), Current.GetValues().end());
		switch (R.Operation)
		{
			case TAccessibleOperation::Select:
				Values = { Index };
				break;
			case TAccessibleOperation::AddToSelection:
				if (C.GetSelectionMode() == TSelectionMode::One && Current.GetCount() && !Current.Contains(Index))
					throw std::logic_error("The list cannot add another selected item.");
				Values.push_back(Index);
				break;
			case TAccessibleOperation::RemoveFromSelection:
				std::erase(Values, Index);
				break;
			default:
				throw std::invalid_argument("The accessible list operation is unsupported.");
		}
		const TIndexSet Target(Values);
		if (Current != Target)
			TListBoxAccessibilityAccess::SelectCurrent(C, Target);
	}

private:
	TListBox& Source() const
	{
		auto* C = List_.Get();
		if (!C)
			throw std::out_of_range("The accessible list is unavailable.");
		return *C;
	}

	TComponentRef<TListBox> List_;
};
