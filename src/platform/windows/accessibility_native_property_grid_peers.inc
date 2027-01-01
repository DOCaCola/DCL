using TGridAccess = TPropertyGridAccessibilityAccess;

TPropertyGrid& NativePropertyGrid(TComponentRef<TPropertyGrid> Reference)
{
	auto* C = Reference.Get();
	if (!C)
		throw std::out_of_range("The accessible property grid is unavailable.");
	return *C;
}

std::size_t NativePropertyRow(const TPropertyGridAccessibleMembers& Members, TAccessiblePartId Id)
{
	const auto At = Members.Parts.find(Id);
	if (At == Members.Parts.end())
		throw std::out_of_range("The accessible property row is unavailable.");
	return At->second;
}

void RequireGridClaim(const TPropertyGridAccessibleClaim& Claim)
{
	if (!Claim.Current())
		throw std::out_of_range("The accessible property grid read was superseded.");
}

class TNativePropertyGridSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TNativePropertyGridSourceAdapter(TPropertyGrid& Grid)
		: TNativeAccessibleSourceAdapter(true)
		, Grid_(Grid)
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		if (!Grid_ || !TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		return !Source.RootPart || TGridAccess::Members(*Grid_.Get())->Parts.contains(Source.RootPart);
	}

	bool LocalMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
	{
		return Ref.Owner.GetIdentity() == Grid_.GetIdentity() && Ref.Part == Source.RootPart;
	}

	bool FragmentMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
	{
		if (Ref.Owner.GetIdentity() == Grid_.GetIdentity())
			return true;
		const auto Id = Source.RootPart ? Source.RootPart : TGridAccess::Selected(NativePropertyGrid(Grid_));
		for (const auto& Editor : TGridAccess::Editors(NativePropertyGrid(Grid_), Id))
			if (Editor.GetIdentity() == Ref.Owner.GetIdentity())
				return true;
		return false;
	}

	TNativeAccessiblePresentationReference Resolve(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
	{
		if (Ref.Owner.GetIdentity() != Grid_.GetIdentity())
		{
			if (!FragmentMember(Source, Ref))
				throw std::out_of_range("The property editor lease is unavailable.");
			const auto Route = TNativeAccessibleSourceAdapter::Resolve(Source, { Ref.Owner, 0 });
			if (!Ref.Part)
				return Route;
			const auto Editor = Route.Source.lock();
			return Editor->Adapter->Resolve(*Editor, Ref);
		}
		const auto Root = Source.Kind == TNativeAccessibleSourceKind::WindowRoot ? Source.shared_from_this() : Source.FragmentRoot.lock();
		if (!Root || !Root->Current())
			throw std::out_of_range("The property grid source is unavailable.");
		if (!Ref.Part)
			return { Root, 0 };
		(void)NativePropertyRow(*TGridAccess::Members(NativePropertyGrid(Grid_)), Ref.Part);
		return { TNativeAccessibilityAccess::ChildSource(*Root, Ref, Ref.Part, Root->Adapter), Ref.Part };
	}

	void ValidateRequest(const TNativeAccessiblePresentationSource&, const TAccessibleRequest& Request) const override
	{
		TGridAccess::ValidateRequest(NativePropertyGrid(Grid_), Request);
	}

	TAccessibleOperation SelectionOperation(TAccessibleOperation Operation) const override
	{
		return Operation == TAccessibleOperation::AddToSelection ? TAccessibleOperation::Select : Operation;
	}

	std::optional<TAccessibleReference> OwnedWindow(const TNativeAccessiblePresentationSource& Source, HWND Window) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		const TPropertyGridAccessibleClaim Claim(Grid);
		const auto Id = Source.RootPart ? Source.RootPart : TGridAccess::Selected(Grid);
		for (const auto& Editor : TGridAccess::Editors(Grid, Id))
		{
			if (Editor.Get()->GetHandle() == Window)
				return TAccessibleReference{ Editor, 0 };
			if (IsChild(Editor.Get()->GetHandle(), Window))
			{
				const auto Route = Resolve(Source, { Editor, 0 });
				RequireGridClaim(Claim);
				const auto View = Route.Source.lock();
				const auto Result = View->Adapter->OwnedWindow(*View, Window);
				RequireGridClaim(Claim);
				return Result;
			}
		}
		return {};
	}

	std::optional<TNativeAccessiblePresentationReference> FocusTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		const TPropertyGridAccessibleClaim Claim(Grid);
		const auto Id = TGridAccess::Selected(Grid);
		if (Part && Part != Id)
			return {};
		const auto Focus = GetFocus();
		if (Id)
			for (const auto& Editor : TGridAccess::Editors(Grid, Id))
			{
				if (!Editor || (Focus != Editor.Get()->GetHandle() && !IsChild(Editor.Get()->GetHandle(), Focus)))
					continue;
				auto Route = Resolve(Source, { Editor, 0 });
				RequireGridClaim(Claim);
				auto View = Route.Source.lock();
				if (Focus != View->Window)
				{
					const auto Member = View->Adapter->OwnedWindow(*View, Focus);
					RequireGridClaim(Claim);
					if (Member)
					{
						Route = View->Adapter->Resolve(*View, *Member);
						View = Route.Source.lock();
						RequireGridClaim(Claim);
					}
				}
				const auto Target = View->Adapter->FocusTarget(*View, Route.Part);
				RequireGridClaim(Claim);
				return Target ? Target : std::optional<TNativeAccessiblePresentationReference>{ Route };
			}
		if (Focus != Grid.GetHandle() || !Id)
			return {};
		return Resolve(Source, { Grid_, Id });
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		const TPropertyGridAccessibleClaim Claim(Grid);
		if (!Grid.HandleAllocated() || X < LONG_MIN || X > LONG_MAX || Y < LONG_MIN || Y > LONG_MAX)
			return {};
		POINT Point{ static_cast<LONG>(X), static_cast<LONG>(Y) };
		RECT Client{};
		RequireGeometry(GetClientRect(Grid.GetHandle(), &Client), "GetClientRect accessible property grid hit");
		RequireGeometry(ScreenToClient(Grid.GetHandle(), &Point), "ScreenToClient accessible property grid hit");
		RequireGridClaim(Claim);
		if (!PtInRect(&Client, Point))
			return {};
		const auto Height = TGridAccess::RowHeight(Grid);
		if (!Height)
			return {};
		const auto Index = (static_cast<std::int64_t>(Point.y) + TGridAccess::ScrollPixels(Grid)) / Height;
		const auto& Visible = TGridAccess::Visible(Grid);
		if (Index < 0 || static_cast<std::size_t>(Index) >= Visible.size())
			return {};
		const auto RowIndex = Visible[static_cast<std::size_t>(Index)];
		const auto Id = Claim.Members->Rows[RowIndex];
		TAccessiblePartId TargetId = Id;
		if (const auto B = Claim.Members->Buttons.find(Id); B != Claim.Members->Buttons.end())
		{
			for (std::size_t I = 0; I < B->second.size(); ++I)
			{
				const auto Box = TGridAccess::PartRect(Grid, Grid.GetRow(RowIndex), I);
				if (PtInRect(&Box, Point))
					TargetId = B->second[I];
			}
		}
		if (Part && TargetId == Part && Part != Id)
			return Resolve(Source, { Grid_, Part });
		if (Part)
		{
			auto Ancestor = Id;
			while (Ancestor && Ancestor != Part)
			{
				const auto& Row = Grid.GetRow(NativePropertyRow(*Claim.Members, Ancestor));
				Ancestor = Row.Parent.empty() ? 0 : Claim.Members->Rows[Claim.Members->Keys.at(Row.Parent)];
			}
			if (Ancestor != Part)
				return {};
		}
		for (const auto& Editor : TGridAccess::Editors(Grid, Id))
		{
			RECT Bounds{};
			RequireGeometry(GetWindowRect(Editor.Get()->GetHandle(), &Bounds), "GetWindowRect accessible property editor hit");
			RequireGridClaim(Claim);
			if (IsWindowVisible(Editor.Get()->GetHandle()) && X >= Bounds.left && X < Bounds.right && Y >= Bounds.top && Y < Bounds.bottom)
			{
				const auto Route = Resolve(Source, { Editor, 0 });
				RequireGridClaim(Claim);
				const auto View = Route.Source.lock();
				const auto Target = View->Adapter->HitTarget(*View, Route.Part, X, Y);
				RequireGridClaim(Claim);
				return Target ? Target : std::optional<TNativeAccessiblePresentationReference>{ Route };
			}
		}
		return Resolve(Source, { Grid_, TargetId });
	}

private:
	TComponentRef<TPropertyGrid> Grid_;
};

class TNativePropertyGridPeer final : public TAccessiblePeer
{
public:
	explicit TNativePropertyGridPeer(TPropertyGrid& Grid)
		: TAccessiblePeer(Grid)
		, Grid_(Grid)
	{
		TNativeAccessibilityAccess::SourceConfiguration(Grid) =
			TNativeAccessibleSourceConfiguration{ Grid_, 0, std::make_shared<TNativePropertyGridSourceAdapter>(Grid), {} };
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		const bool Runtime = Grid.GetMode() == TCreationMode::Runtime;
		if (!Id)
		{
			if (Runtime)
				return { TAccessiblePattern::Legacy, TAccessiblePattern::Selection, TAccessiblePattern::Scroll };
			return { TAccessiblePattern::Legacy };
		}
		const TPropertyGridAccessibleClaim Claim(Grid);
		const auto& Row = Grid.GetRow(NativePropertyRow(*Claim.Members, Id));
		if (!Runtime)
			return { TAccessiblePattern::Legacy };
		if (const auto B = Claim.Members->ButtonIndex.find(Id); B != Claim.Members->ButtonIndex.end())
			return { TAccessiblePattern::Legacy, Row.Buttons[B->second].Bit ? TAccessiblePattern::Toggle : TAccessiblePattern::Invoke };
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy, TAccessiblePattern::SelectionItem, TAccessiblePattern::ScrollItem };
		if (Row.Presentation == TPropertyGridPresentation::CheckBox)
			Patterns.Add(TAccessiblePattern::Toggle);
		if (Row.Presentation == TPropertyGridPresentation::Slider)
			Patterns.Add(TAccessiblePattern::RangeValue);
		if (Row.IsExpandable())
			Patterns.Add(TAccessiblePattern::ExpandCollapse);
		if (Row.Editor != TPropertyEditorKind::Parent)
			Patterns.Add(TAccessiblePattern::Value);
		if (Row.HasDialogButton() && !Row.ReadOnly)
			Patterns.Add(TAccessiblePattern::Invoke);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		const TPropertyGridAccessibleClaim Claim(Grid);
		auto S = ReadNativeAccessibleControl(Grid, Part ? TAccessibleRole::TreeItem : TAccessibleRole::Tree, !Part, true);
		RequireGridClaim(Claim);
		const bool Runtime = Grid.GetMode() == TCreationMode::Runtime;
		if (!Part)
		{
			S.Focused = S.Focused && !TGridAccess::Selected(Grid);
			if (Runtime)
			{
				S.SelectionPolicy = { false, !TGridAccess::Visible(Grid).empty() };
				S.Scroll = TAccessibleScroll{};
				if (Grid.HandleAllocated())
				{
					SCROLLINFO Info{ sizeof(Info), SIF_RANGE | SIF_PAGE | SIF_POS };
					RequireGeometry(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Info), "GetScrollInfo accessible property grid");
					RequireGridClaim(Claim);
					const auto Last = static_cast<std::int64_t>(Info.nMax) - Info.nMin + 1 - Info.nPage;
					if ((GetWindowLongPtrW(Grid.GetHandle(), GWL_STYLE) & WS_VSCROLL) && Last > 0)
					{
						S.Scroll->VerticalScrollable = true;
						S.Scroll->VerticalPercent = 100.0 * (Info.nPos - Info.nMin) / Last;
						S.Scroll->VerticalViewSize = 100.0 * Info.nPage / (static_cast<std::int64_t>(Info.nMax) - Info.nMin + 1);
					}
				}
			}
			return S;
		}
		const auto Row = Grid.GetRow(NativePropertyRow(*Claim.Members, Part));
		S.Name = Row.Name;
		S.Description = Row.Description;
		S.Selected = TGridAccess::Selected(Grid) == Part;
		S.Focused = S.Focused && S.Selected;
		S.ReadOnly = Row.ReadOnly || Row.Editor == TPropertyEditorKind::Dialog || Row.Presentation == TPropertyGridPresentation::Buttons;
		if (Row.Mixed)
		{
			if (!S.Description.empty())
				S.Description += L"\n";
			S.Description += L"Mixed values.";
		}
		else if (Row.Editor != TPropertyEditorKind::Parent)
			S.Value = Row.Value;
		if (Row.Editor == TPropertyEditorKind::Choice || Row.Editor == TPropertyEditorKind::Reference)
		{
			if (!S.Description.empty())
				S.Description += L"\n";
			S.Description += L"Choices: ";
			for (std::size_t I = 0; I < Row.Choices.size(); ++I)
			{
				if (I)
					S.Description += L", ";
				S.Description += Row.Choices[I].Label;
				if (Row.Editor == TPropertyEditorKind::Reference)
					S.Description += L" [" + Row.Choices[I].Token + L"]";
			}
			if (Row.UnlistedReference)
				S.Description += L"\nThe current reference is not listed.";
		}
		if (S.Selected && !Grid.GetError().empty())
		{
			if (!S.Description.empty())
				S.Description += L"\n";
			S.Description += Grid.GetError();
		}
		if (Runtime)
		{
			if (Row.IsExpandable())
			{
				S.Expand = Row.Expanded ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
			}
		}
		const auto Button = Claim.Members->ButtonIndex.find(Part);
		const bool Child = Button != Claim.Members->ButtonIndex.end();
		if (Child)
		{
			const auto& B = Row.Buttons[Button->second];
			S.Name = B.Hint.empty() ? B.Caption : B.Hint;
			S.Role = B.Bit ? TAccessibleRole::CheckBox : TAccessibleRole::Button;
			S.Enabled = S.Enabled && !Row.ReadOnly;
			S.Value.clear();
			S.Expand.reset();
			S.Focusable = false;
		}
		if (Row.Presentation == TPropertyGridPresentation::CheckBox || (Child && Row.Buttons[Button->second].Bit))
		{
			S.Toggle = Row.Mixed                                        ? TAccessibleToggleState::Indeterminate
				: TGridAccess::Checked(Row, Child ? Button->second : 0) ? TAccessibleToggleState::On
																		: TAccessibleToggleState::Off;
		}
		else if (Row.Presentation == TPropertyGridPresentation::Slider)
		{
			S.Range = TAccessibleRange{ Row.Mixed ? double(Row.Min) : double(std::stoi(Row.Value)), double(Row.Min), double(Row.Max),
				double(Row.Step), double(Row.Step), S.ReadOnly };
		}
		const auto RowBounds = Grid.GetRowRect(Row.Key);
		RequireGridClaim(Claim);
		RECT Bounds{};
		if (RowBounds)
		{
			if (Child)
				Bounds = TGridAccess::PartRect(Grid, Row, Button->second);
			else
				Bounds = { RowBounds->Left, RowBounds->Top, RowBounds->Left + RowBounds->Width, RowBounds->Top + RowBounds->Height };
			RECT Client{};
			POINT Origin{};
			RequireGeometry(GetClientRect(Grid.GetHandle(), &Client), "GetClientRect accessible property row");
			RequireGeometry(ClientToScreen(Grid.GetHandle(), &Origin), "ClientToScreen accessible property row");
			RequireGridClaim(Claim);
			IntersectRect(&Bounds, &Bounds, &Client);
			OffsetRect(&Bounds, Origin.x, Origin.y);
			const RECT Host{ static_cast<LONG>(S.Bounds.X), static_cast<LONG>(S.Bounds.Y), static_cast<LONG>(S.Bounds.X + S.Bounds.Width),
				static_cast<LONG>(S.Bounds.Y + S.Bounds.Height) };
			IntersectRect(&Bounds, &Bounds, &Host);
		}
		S.Offscreen = S.Offscreen || IsRectEmpty(&Bounds);
		S.Bounds = S.Offscreen ? TAccessibleBounds{}
							   : TAccessibleBounds{ static_cast<double>(Bounds.left), static_cast<double>(Bounds.top),
									 static_cast<double>(Bounds.right - Bounds.left), static_cast<double>(Bounds.bottom - Bounds.top) };
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		const auto Members = TGridAccess::Members(Grid);
		std::string Parent;
		std::vector<TAccessibleReference> Result;
		if (Part)
		{
			const auto& Row = Grid.GetRow(NativePropertyRow(*Members, Part));
			if (Members->ButtonIndex.contains(Part))
				return {};
			if (const auto Buttons = Members->Buttons.find(Part); Buttons != Members->Buttons.end())
				for (const auto Id : Buttons->second)
					Result.push_back({ Grid_, Id });
			for (const auto& Editor : TGridAccess::Editors(Grid, Part))
				Result.push_back({ Editor, 0 });
			if (!Row.IsExpandable() || !Row.Expanded)
				return Result;
			Parent = Row.Key;
		}
		for (const auto I : TGridAccess::Visible(Grid))
			if (Grid.GetRow(I).Parent == Parent)
				Result.push_back({ Grid_, Members->Rows[I] });
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		if (!Part)
		{
			if (auto* Parent = Grid.GetParent())
				return TAccessibleReference{ TComponentRef<TComponent>(*Parent), 0 };
			return {};
		}
		const auto Members = TGridAccess::Members(Grid);
		const auto& Row = Grid.GetRow(NativePropertyRow(*Members, Part));
		if (Members->ButtonIndex.contains(Part))
			return TAccessibleReference{ Grid_, Members->Rows[Members->Parts.at(Part)] };
		return TAccessibleReference{ Grid_, Row.Parent.empty() ? 0 : Members->Rows[Members->Keys.at(Row.Parent)] };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		auto& Grid = NativePropertyGrid(Grid_);
		if (Part)
		{
			(void)NativePropertyRow(*TGridAccess::Members(Grid), Part);
			return {};
		}
		const auto Id = TGridAccess::Selected(Grid);
		return Id ? std::vector<TAccessibleReference>{ { Grid_, Id } } : std::vector<TAccessibleReference>{};
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		TGridAccess::Execute(NativePropertyGrid(Grid_), Request);
	}

private:
	TComponentRef<TPropertyGrid> Grid_;
};
