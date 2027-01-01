std::size_t NativeComboPartIndex(const TComboBox& C, TAccessiblePartId Part)
{
	const auto& Parts = TComboAccessibilityAccess::State(C).Parts;
	const auto Found = std::find(Parts.begin() + 3, Parts.end(), Part);
	if (Found == Parts.end())
		throw std::out_of_range("The accessible Combo item is unavailable.");
	return static_cast<std::size_t>(Found - Parts.begin() - 3);
}

struct TNativeComboScroll
{
	int First = 0, Last = 0, Page = 1, Count = 0;
	RECT Item{}, Client{};
};

TNativeComboScroll ReadNativeComboScroll(TComponentRef<TComboBox> Owner, TAccessiblePartId Item = 0)
{
	const auto& C = *Owner.Get();
	const auto& State = TComboAccessibilityAccess::State(C);
	const auto Popup = State.Popup;
	if (!Popup || !Popup->Presented)
		throw std::out_of_range("The accessible Combo popup is closed.");
	const auto Window = C.GetHandle(), List = Popup->Window;
	const auto Revision = Popup->Revision, Current = State.CurrentRevision;
	const auto Native = TNativeAccessibilityAccess::Generation(C), Meaning = TNativeAccessibilityAccess::Meaning(C);
	const auto Send = [&](HWND Target, UINT Message, WPARAM W = 0, LPARAM L = 0)
	{
		const auto Result = SendMessageW(Target, Message, W, L);
		const auto* Live = Owner.Get();
		if (!Live || Live->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*Live) != Native ||
			TNativeAccessibilityAccess::Meaning(*Live) != Meaning || TComboAccessibilityAccess::State(*Live).Popup != Popup || !Popup->Presented ||
			Popup->Revision != Revision || TComboAccessibilityAccess::State(*Live).CurrentRevision != Current)
			throw std::out_of_range("The accessible Combo popup was superseded.");
		return Result;
	};
	TNativeComboScroll Info;
	Info.Count = static_cast<int>(C.GetItemCount());
	Info.First = static_cast<int>(Send(Window, CB_GETTOPINDEX));
	const auto Height = Send(Window, CB_GETITEMHEIGHT, 0);
	if (Info.First < 0 || Height <= 0)
		throw std::runtime_error("Invalid native Combo scroll metrics.");
	RequireGeometry(GetClientRect(List, &Info.Client), "GetClientRect accessible Combo popup");
	Info.Page = (std::max)(1, static_cast<int>((Info.Client.bottom - Info.Client.top) / Height));
	Info.Last = (std::max)(0, Info.Count - Info.Page);
	if (Item && Send(List, LB_GETITEMRECT, NativeComboPartIndex(*Owner.Get(), Item), reinterpret_cast<LPARAM>(&Info.Item)) == LB_ERR)
		throw std::runtime_error("Native accessible Combo item geometry failed.");
	return Info;
}

void ClipNativeComboPart(TAccessibleSnapshot& S, RECT Part, HWND Window, const RECT* Client = nullptr)
{
	POINT Origin{};
	RequireGeometry(ClientToScreen(Window, &Origin), "ClientToScreen accessible Combo part");
	OffsetRect(&Part, Origin.x, Origin.y);
	if (Client)
	{
		auto Clip = *Client;
		OffsetRect(&Clip, Origin.x, Origin.y);
		RECT Within{};
		IntersectRect(&Within, &Part, &Clip);
		Part = Within;
	}
	const RECT Bounds{ static_cast<LONG>(S.Bounds.X), static_cast<LONG>(S.Bounds.Y), static_cast<LONG>(S.Bounds.X + S.Bounds.Width),
		static_cast<LONG>(S.Bounds.Y + S.Bounds.Height) };
	RECT Visible{};
	IntersectRect(&Visible, &Part, &Bounds);
	S.Offscreen = S.Offscreen || IsRectEmpty(&Visible);
	S.Bounds = S.Offscreen ? TAccessibleBounds{}
						   : TAccessibleBounds{ static_cast<double>(Visible.left), static_cast<double>(Visible.top),
								 static_cast<double>(Visible.right) - Visible.left, static_cast<double>(Visible.bottom) - Visible.top };
}

class TNativeComboSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TNativeComboSourceAdapter(TComboBox& C)
		: Owner_(C)
	{
	}

	TNativeComboSourceAdapter(TComboBox& C, bool FocusOwned)
		: TNativeAccessibleSourceAdapter(FocusOwned)
		, Owner_(C)
	{
	}

	TNativeComboSourceAdapter(TComboBox& C, std::uint64_t Current, std::uint64_t Popup)
		: TNativeAccessibleSourceAdapter(true)
		, Owner_(C)
		, Current_(Current)
		, Popup_(Popup)
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		if (!TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		if (!Current_)
			return true;
		const auto* C = Owner_.Get();
		const auto& A = TComboAccessibilityAccess::State(*C);
		const auto Index = C->GetCurrentIndex();
		return A.CurrentRevision == *Current_ && A.Popup && !A.Popup->Presented && A.Popup->Revision == Popup_ && Index &&
			A.Parts[*Index + 3] == Source.RootPart;
	}

	TNativeAccessiblePresentationReference Resolve(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		if (Reference.Owner.GetIdentity() != Owner_.GetIdentity())
			return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
		auto* C = Owner_.Get();
		if (!C)
			throw std::out_of_range("The accessible Combo is unavailable.");
		const auto Root = TNativeAccessibilityAccess::SourceState(*C);
		if (!Root || !Root->Current())
			throw std::out_of_range("The accessible Combo source is unavailable.");
		const auto Fragment = Root->FragmentRootSource();
		if (!Fragment)
			throw std::out_of_range("The accessible Combo fragment root is unavailable.");
		if (!Reference.Part)
			return { Root, 0 };
		const auto& A = TComboAccessibilityAccess::State(*C);
		if (Reference.Part == A.Parts[0] && A.Editor)
			return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, 0, Root->Adapter, A.Editor, Fragment), Reference.Part };
		if (Reference.Part == A.Parts[1])
			return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, Reference.Part, Root->Adapter, {}, Fragment), Reference.Part };
		if (Reference.Part == A.Parts[2])
		{
			if (!A.Popup || !A.Popup->Presented)
				throw std::out_of_range("The accessible Combo popup is closed.");
			if (const auto Existing = TNativeAccessibilityAccess::FindChildSource(*Root, Reference))
				return { Existing, Reference.Part };
			auto Adapter = std::make_shared<const TNativeComboSourceAdapter>(*C, true);
			return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, 0, std::move(Adapter), A.Popup, Fragment), Reference.Part };
		}
		const auto Index = NativeComboPartIndex(*C, Reference.Part);
		if (A.Popup && A.Popup->Presented)
		{
			const auto Popup = Resolve(*Root, { Owner_, A.Parts[2] });
			return { Popup.Source, Reference.Part };
		}
		if (C->GetCurrentIndex() != Index)
			throw std::out_of_range("The Combo item has no closed presentation.");
		if (const auto Existing = TNativeAccessibilityAccess::FindChildSource(*Root, Reference))
			return { Existing, Reference.Part };
		auto Adapter = std::make_shared<const TNativeComboSourceAdapter>(*C, A.CurrentRevision, A.Popup->Revision);
		return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, Reference.Part, std::move(Adapter), {}, Fragment), Reference.Part };
	}

	TComponent& InputOwner(const TNativeAccessiblePresentationSource& Source) const override
	{
		const auto Root = TNativeAccessibilityAccess::SourceState(*Owner_.Get());
		if (Root && Root->Kind == TNativeAccessibleSourceKind::LogicalWindow && Root.get() != &Source)
			return Root->Adapter->InputOwner(*Root);
		return TNativeAccessibleSourceAdapter::InputOwner(Source);
	}

	std::optional<TAccessibleReference> OwnedWindow(const TNativeAccessiblePresentationSource&, HWND Window) const override
	{
		const auto* C = Owner_.Get();
		const auto& A = TComboAccessibilityAccess::State(*C);
		if (A.Editor && A.Editor->Window == Window && A.Editor->Presented)
			return TAccessibleReference{ Owner_, A.Parts[0] };
		if (A.Popup && A.Popup->Window == Window && A.Popup->Presented)
			return TAccessibleReference{ Owner_, A.Parts[2] };
		return {};
	}

	TAccessibleOperation SelectionOperation(TAccessibleOperation Operation) const override
	{
		return Operation == TAccessibleOperation::AddToSelection ? TAccessibleOperation::Select : Operation;
	}

	bool FocusAllowed(const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
	{
		auto& C = *Owner_.Get();
		if (!TNativeAccessibilityAccess::CanFocus(C))
			return false;
		const auto& A = TComboAccessibilityAccess::State(C);
		if (OwnsSetFocus && Source.Owned)
			return A.Popup == Source.Owned && A.Popup->Presented && IsWindowVisible(A.Popup->Window) != FALSE;
		if (Part == Source.RootPart && Source.Kind != TNativeAccessibleSourceKind::Windowless)
			return IsWindowVisible(Source.Window) != FALSE;
		return A.Popup && A.Popup->Presented;
	}

	void Execute(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		if (Request.Operation == TAccessibleOperation::FocusInternal && Request.Part == Source.RootPart &&
			Source.Kind != TNativeAccessibleSourceKind::Windowless)
		{
			auto& C = *Owner_.Get();
			const auto& A = TComboAccessibilityAccess::State(C);
			if (OwnsSetFocus)
			{
				if (const auto Current = C.GetCurrentIndex())
					TComboAccessibilityAccess::SelectCurrent(C, *Current);
				return;
			}
			TNativeAccessibilityAccess::FocusNative(C, A.Editor ? A.Editor->Window : C.GetHandle());
			return;
		}
		if (Request.Operation == TAccessibleOperation::FocusInternal)
		{
			// The open list keeps keyboard focus in the combo's field.
			auto& C = *Owner_.Get();
			const auto& A = TComboAccessibilityAccess::State(C);
			const auto Field = A.Editor ? A.Editor->Window : C.GetHandle();
			if (GetFocus() != Field)
				TNativeAccessibilityAccess::FocusNative(C, Field);
			if (Source.Current() && GetFocus() == Field)
				TAccessibilityAccess::Peer(*Source.Owner.Get())->Execute(Request);
			return;
		}
		TNativeAccessibleSourceAdapter::Execute(Source, Request);
	}

private:
	TComponentRef<TComboBox> Owner_;
	const std::optional<std::uint64_t> Current_;
	const std::uint64_t Popup_ = 0;
};

class TNativeComboPeer final : public TNativePassivePeer
{
public:
	explicit TNativeComboPeer(TComboBox& C)
		: TNativePassivePeer(C, TAccessibleRole::ComboBox, true, false)
		, Combo_(C)
	{
		TNativeAccessibleSourceConfiguration Configuration;
		Configuration.Owner = Combo_;
		Configuration.Adapter = std::make_shared<const TNativeComboSourceAdapter>(C);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Configuration);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto& C = Owner();
		const auto& A = TComboAccessibilityAccess::State(C);
		const bool Editable = C.GetStyle() == TComboBoxStyle::DropDown;
		const bool Runtime = C.GetMode() == TCreationMode::Runtime;
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
		if (!Id)
		{
			if (Runtime)
			{
				Patterns.Add(TAccessiblePattern::Selection);
				Patterns.Add(TAccessiblePattern::ExpandCollapse);
				if (Editable)
					Patterns.Add(TAccessiblePattern::Value);
			}
		}
		else if (Id == A.Parts[0])
		{
			if (!Editable || !A.Editor)
				throw std::out_of_range("The Combo has no edit presentation.");
			if (Runtime)
				Patterns.Add(TAccessiblePattern::Value);
		}
		else if (Id == A.Parts[1])
		{
			if (Runtime)
				Patterns.Add(TAccessiblePattern::ExpandCollapse);
		}
		else if (Id == A.Parts[2])
		{
			if (!A.Popup || !A.Popup->Presented)
				throw std::out_of_range("The accessible Combo popup is closed.");
			if (Runtime)
			{
				Patterns.Add(TAccessiblePattern::Selection);
				Patterns.Add(TAccessiblePattern::Scroll);
			}
		}
		else
		{
			const auto Index = NativeComboPartIndex(C, Id);
			if ((!A.Popup || !A.Popup->Presented) && C.GetCurrentIndex() != Index)
				throw std::out_of_range("The Combo item has no closed presentation.");
			if (Runtime)
			{
				Patterns.Add(TAccessiblePattern::SelectionItem);
				Patterns.Add(TAccessiblePattern::ScrollItem);
			}
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		const auto OwnerReference = Combo_;
		auto& C = Owner();
		const auto& A = TComboAccessibilityAccess::State(C);
		const auto Window = C.GetHandle();
		const auto Native = TNativeAccessibilityAccess::Generation(C), Meaning = TNativeAccessibilityAccess::Meaning(C);
		const auto Current = A.CurrentRevision;
		const auto Popup = A.Popup;
		const auto PopupRevision = Popup ? Popup->Revision : 0;
		const auto RequireCurrent = [&]
		{
			const auto* Live = OwnerReference.Get();
			if (!Live || Live->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*Live) != Native ||
				TNativeAccessibilityAccess::Meaning(*Live) != Meaning || TComboAccessibilityAccess::State(*Live).CurrentRevision != Current ||
				TComboAccessibilityAccess::State(*Live).Popup != Popup || (Popup && Popup->Revision != PopupRevision))
				throw std::out_of_range("The accessible Combo read was superseded.");
		};
		auto S = TNativePassivePeer::ReadState(0);
		const bool Runtime = C.GetMode() == TCreationMode::Runtime;
		const bool Editable = C.GetStyle() == TComboBoxStyle::DropDown;
		const bool Open = A.Popup && A.Popup->Presented;
		if (!Part)
		{
			if (Runtime)
			{
				S.SelectionPolicy = { false, true };
				S.Expand = C.GetDroppedDown() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
				RequireCurrent();
				if (Editable)
				{
					S.Value = C.GetEditText();
					S.ReadOnly = A.Editor && (GetWindowLongPtrW(A.Editor->Window, GWL_STYLE) & ES_READONLY) != 0;
				}
			}
			return S;
		}
		if (Part == A.Parts[0])
		{
			if (!Editable || !A.Editor)
				throw std::out_of_range("The Combo has no edit presentation.");
			S = ReadNativeAccessibleWindow(A.Editor->Window, std::move(S));
			S.Role = TAccessibleRole::Edit;
			S.Focusable = Runtime;
			S.Value = C.GetEditText();
			S.ReadOnly = (GetWindowLongPtrW(A.Editor->Window, GWL_STYLE) & ES_READONLY) != 0;
			return S;
		}
		S.Focusable = false;
		S.Focused = false;
		if (Part == A.Parts[1])
		{
			COMBOBOXINFO Info{ sizeof(Info) };
			RequireGeometry(GetComboBoxInfo(C.GetHandle(), &Info), "GetComboBoxInfo accessible button");
			RequireCurrent();
			S.Role = TAccessibleRole::Button;
			S.Name = L"Open";
			ClipNativeComboPart(S, Info.rcButton, C.GetHandle());
			if (Runtime)
			{
				S.Expand = C.GetDroppedDown() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
				RequireCurrent();
			}
			return S;
		}
		if (Part == A.Parts[2])
		{
			if (!Open)
				throw std::out_of_range("The accessible Combo popup is closed.");
			S = ReadNativeAccessibleWindow(A.Popup->Window, std::move(S));
			S.Role = TAccessibleRole::List;
			S.Focusable = Runtime;
			if (Runtime)
			{
				S.SelectionPolicy = { false, true };
				S.Scroll = TAccessibleScroll{};
				const auto Info = ReadNativeComboScroll(OwnerReference);
				if (Info.Last > 0)
				{
					S.Scroll->VerticalScrollable = true;
					S.Scroll->VerticalPercent = 100.0 * Info.First / Info.Last;
					S.Scroll->VerticalViewSize = (std::min)(100.0, 100.0 * Info.Page / Info.Count);
				}
			}
			return S;
		}
		const auto Index = NativeComboPartIndex(C, Part);
		if (!Open && C.GetCurrentIndex() != Index)
			throw std::out_of_range("The Combo item has no closed presentation.");
		S.Role = TAccessibleRole::ListItem;
		S.Name = C.GetItem(Index);
		S.Selected = C.GetCurrentIndex() == Index;
		S.Focusable = Runtime && Open;
		if (Open)
		{
			S = ReadNativeAccessibleWindow(A.Popup->Window, std::move(S));
			const auto Info = ReadNativeComboScroll(OwnerReference, Part);
			ClipNativeComboPart(S, Info.Item, A.Popup->Window, &Info.Client);
		}
		else
		{
			COMBOBOXINFO Info{ sizeof(Info) };
			RequireGeometry(GetComboBoxInfo(C.GetHandle(), &Info), "GetComboBoxInfo accessible item");
			RequireCurrent();
			ClipNativeComboPart(S, Info.rcItem, C.GetHandle());
		}
		const auto Focus = GetFocus();
		S.Focused = Open && S.Selected && (Focus == C.GetHandle() || (A.Editor && Focus == A.Editor->Window) || GetCapture() == A.Popup->Window);
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		const auto& A = TComboAccessibilityAccess::State(C);
		std::vector<TAccessibleReference> Result;
		if (!Part)
		{
			if (A.Editor)
				Result.push_back({ Combo_, A.Parts[0] });
			Result.push_back({ Combo_, A.Parts[1] });
			if (A.Popup && A.Popup->Presented)
				Result.push_back({ Combo_, A.Parts[2] });
			else if (const auto Index = C.GetCurrentIndex())
				Result.push_back({ Combo_, A.Parts[*Index + 3] });
		}
		else if (Part == A.Parts[2])
		{
			if (!A.Popup || !A.Popup->Presented)
				throw std::out_of_range("The accessible Combo popup is closed.");
			Result.reserve(A.Parts.size() - 3);
			for (auto I = A.Parts.begin() + 3; I != A.Parts.end(); ++I)
				Result.push_back({ Combo_, *I });
		}
		else
			ValidatePart(Part);
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		if (!Part)
			return TNativePassivePeer::Parent(0);
		const auto& A = TComboAccessibilityAccess::State(C);
		if (std::find(A.Parts.begin(), A.Parts.begin() + 3, Part) != A.Parts.begin() + 3)
		{
			ValidatePart(Part);
			return TAccessibleReference{ Combo_, 0 };
		}
		ValidatePart(Part);
		return TAccessibleReference{ Combo_, A.Popup && A.Popup->Presented ? A.Parts[2] : 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		const auto& A = TComboAccessibilityAccess::State(C);
		if (Part && Part != A.Parts[2])
		{
			ValidatePart(Part);
			return {};
		}
		if (Part && (!A.Popup || !A.Popup->Presented))
			throw std::out_of_range("The accessible Combo popup is closed.");
		if (const auto Index = C.GetCurrentIndex())
			return { { Combo_, A.Parts[*Index + 3] } };
		return {};
	}

	void Execute(const TAccessibleRequest& R) override
	{
		auto& C = Owner();
		if (C.GetMode() != TCreationMode::Runtime || !C.HandleAllocated() || !C.GetEnabled() || !TNativeAccessibilityAccess::InputAllowed(C))
			throw std::logic_error("The accessible Combo cannot accept input.");
		const auto& A = TComboAccessibilityAccess::State(C);
		if (R.Operation == TAccessibleOperation::FocusInternal)
		{
			if (!std::holds_alternative<std::monostate>(R.Argument))
				throw std::invalid_argument("Combo focus requires no argument.");
			TComboAccessibilityAccess::SelectCurrent(C, NativeComboPartIndex(C, R.Part));
			return;
		}
		if (R.Operation == TAccessibleOperation::SetValue)
		{
			const auto* Text = std::get_if<std::wstring>(&R.Argument);
			if (!Text)
				throw std::invalid_argument("Combo SetValue requires text.");
			if (C.GetStyle() != TComboBoxStyle::DropDown || (R.Part && R.Part != A.Parts[0]) || Read(R.Part).ReadOnly)
				throw std::logic_error("The Combo value is not writable.");
			TComboAccessibilityAccess::SetValue(C, *Text);
			return;
		}
		if (R.Operation == TAccessibleOperation::Expand || R.Operation == TAccessibleOperation::Collapse)
		{
			if (!std::holds_alternative<std::monostate>(R.Argument) || (R.Part && R.Part != A.Parts[1]))
				throw std::invalid_argument("Combo expansion requires its container or dropdown button.");
			C.SetDroppedDown(R.Operation == TAccessibleOperation::Expand);
			return;
		}
		if (R.Operation == TAccessibleOperation::Select || R.Operation == TAccessibleOperation::AddToSelection ||
			R.Operation == TAccessibleOperation::RemoveFromSelection)
		{
			if (!std::holds_alternative<std::monostate>(R.Argument))
				throw std::invalid_argument("Combo selection requires no argument.");
			const auto Index = NativeComboPartIndex(C, R.Part);
			if (R.Operation == TAccessibleOperation::RemoveFromSelection)
			{
				if (C.GetCurrentIndex() == Index)
					throw std::logic_error("Combo selection is required.");
				return;
			}
			TComboAccessibilityAccess::SelectCurrent(C, Index);
			return;
		}
		const bool Item = R.Operation == TAccessibleOperation::ScrollIntoView;
		if (R.Operation != TAccessibleOperation::Scroll && R.Operation != TAccessibleOperation::SetScrollPercent && !Item)
			throw std::invalid_argument("Unsupported accessible Combo operation.");
		if (Item)
		{
			if (!std::holds_alternative<std::monostate>(R.Argument))
				throw std::invalid_argument("Combo ScrollItem requires no argument.");
			(void)NativeComboPartIndex(C, R.Part);
			if (!A.Popup || !A.Popup->Presented)
				return;
		}
		else if (R.Part != A.Parts[2])
			throw std::invalid_argument("Combo scrolling requires its popup list.");
		const auto Info = ReadNativeComboScroll(Combo_, Item ? R.Part : 0);
		std::int64_t Target = Info.First;
		if (R.Operation == TAccessibleOperation::Scroll)
		{
			const auto* Amount = std::get_if<TAccessibleScrollRequest>(&R.Argument);
			if (!Amount)
				throw std::invalid_argument("Combo Scroll requires scroll amounts.");
			if (Amount->Horizontal != TAccessibleScrollAmount::None || (Amount->Vertical != TAccessibleScrollAmount::None && !Info.Last))
				throw std::logic_error("The Combo axis cannot scroll.");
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
					throw std::invalid_argument("Invalid Combo scroll amount.");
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
				throw std::invalid_argument("Invalid Combo scroll percent.");
			if (Percent->Horizontal != -1 || (Percent->Vertical != -1 && !Info.Last))
				throw std::logic_error("The Combo axis cannot scroll.");
			if (Percent->Vertical != -1)
				Target = std::llround(Percent->Vertical * Info.Last / 100.0);
		}
		else
		{
			const auto Index = static_cast<int>(NativeComboPartIndex(C, R.Part));
			if (Index < Info.First)
				Target = Index;
			else if (Index >= Info.First + Info.Page)
				Target = Index - Info.Page + 1;
		}
		const auto Next = static_cast<int>(std::clamp<std::int64_t>(Target, 0, Info.Last));
		if (Next != Info.First)
			TComboAccessibilityAccess::ScrollTop(C, Next);
	}

private:
	void ValidatePart(TAccessiblePartId Part) const
	{
		auto& C = Owner();
		const auto& A = TComboAccessibilityAccess::State(C);
		if (!Part || Part == A.Parts[1])
			return;
		if (Part == A.Parts[0])
		{
			if (A.Editor && C.GetStyle() == TComboBoxStyle::DropDown)
				return;
		}
		else if (Part == A.Parts[2])
		{
			if (A.Popup && A.Popup->Presented)
				return;
		}
		else
		{
			const auto Index = NativeComboPartIndex(C, Part);
			if ((A.Popup && A.Popup->Presented) || C.GetCurrentIndex() == Index)
				return;
		}
		throw std::out_of_range("The accessible Combo part is unavailable.");
	}

	TComboBox& Owner() const
	{
		auto* C = Combo_.Get();
		if (!C)
			throw std::out_of_range("The accessible Combo is unavailable.");
		return *C;
	}

	TComponentRef<TComboBox> Combo_;
};
