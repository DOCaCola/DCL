namespace Detail
{
	std::shared_ptr<TGridEditLease> TPropertyGridAccessibilityAccess::EditLease(const TPropertyGrid& C)
	{
		return C.Grid_->EditLease;
	}

	void TPropertyGridAccessibilityAccess::EditorChanged(TPropertyGrid& C)
	{
		C.EditorChanged();
	}

	TPropertyGridEditorClaim::TPropertyGridEditorClaim(TPropertyGrid& C, TWinControl& E)
		: Grid(C)
		, Editor(E)
		, Window(E.GetHandle())
		, Native(TNativeAccessibilityAccess::Generation(E))
		, Row(TPropertyGridAccessibilityAccess::Selected(C))
		, Key(C.GetSelectedKey())
		, Lease(TPropertyGridAccessibilityAccess::EditLease(C))
	{
	}

	bool TPropertyGridEditorClaim::Current() const
	{
		const auto* C = Grid.Grid.Get();
		const auto* E = Editor.Get();
		if (!C || !E || C->GetHandle() != Grid.Window || E->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*C) != Grid.Native ||
			TNativeAccessibilityAccess::Generation(*E) != Native || TPropertyGridAccessibilityAccess::Binding(*C) != Grid.Binding ||
			TPropertyGridAccessibilityAccess::Generation(*C) != Grid.Generation || TPropertyGridAccessibilityAccess::EditLease(*C) != Lease ||
			!TPropertyGridAccessibilityAccess::IsEditor(*C, *E))
			return false;
		const auto Members = TPropertyGridAccessibilityAccess::Members(*C);
		const auto At = Members->Keys.find(Key);
		return At != Members->Keys.end() && Members->Rows[At->second] == Row && C->GetSelectedKey() == Key;
	}

	class TPropertyGridEditorSourceAdapter final : public TNativeAccessibleSourceAdapter
	{
	public:
		TPropertyGridEditorSourceAdapter(TPropertyGrid& Grid, TWinControl& Editor, std::shared_ptr<const TNativeAccessibleSourceAdapter> Inner)
			: TNativeAccessibleSourceAdapter(Inner->OwnsSetFocus)
			, Claim_(Grid, Editor)
			, Inner_(std::move(Inner))
		{
		}

		bool Current(const TNativeAccessiblePresentationSource& Source) const override
		{
			return Claim_.Current() && Inner_->Current(Source);
		}

		TAccessibleSnapshot Project(
			const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, TAccessibleSnapshot State) const override
		{
			auto Result = Inner_->Project(Source, Part, std::move(State));
			RequireCurrent();
			if (!Part && std::holds_alternative<TAutomaticAccessibleText>(Claim_.Editor.Get()->GetAccessibleName()))
				Result.Name = Claim_.Grid.Grid.Get()->FindRow(Claim_.Key)->Name;
			return Result;
		}

		std::optional<TAccessibleReference> Parent(
			const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, std::optional<TAccessibleReference> Parent) const override
		{
			RequireCurrent();
			if (!Part)
				return TAccessibleReference{ Claim_.Grid.Grid, Claim_.Row };
			return Inner_->Parent(Source, Part, std::move(Parent));
		}

		bool FragmentMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
		{
			RequireCurrent();
			return Inner_->FragmentMember(Source, Ref);
		}

		bool LocalMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
		{
			RequireCurrent();
			return Inner_->LocalMember(Source, Ref);
		}

		TNativeAccessiblePresentationReference Resolve(
			const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
		{
			RequireCurrent();
			if (Ref.Owner.GetIdentity() == Claim_.Grid.Grid.GetIdentity())
			{
				const auto Root = TNativeAccessibilityAccess::SourceState(*Claim_.Grid.Grid.Get());
				if (!Root || !Root->Current())
					throw std::out_of_range("The property editor fragment is unavailable.");
				return Root->Adapter->Resolve(*Root, Ref);
			}
			const auto Result = Inner_->Resolve(Source, Ref);
			RequireCurrent();
			return Result;
		}

		std::optional<TAccessibleReference> OwnedWindow(const TNativeAccessiblePresentationSource& Source, HWND Window) const override
		{
			RequireCurrent();
			const auto Result = Inner_->OwnedWindow(Source, Window);
			RequireCurrent();
			return Result;
		}

		TAccessibleOperation SelectionOperation(TAccessibleOperation Operation) const override
		{
			return Inner_->SelectionOperation(Operation);
		}

		TComponent& InputOwner(const TNativeAccessiblePresentationSource&) const override
		{
			RequireCurrent();
			return *Claim_.Grid.Grid.Get();
		}

		bool FocusAllowed(const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
		{
			RequireCurrent();
			const bool Result = Inner_->FocusAllowed(Source, Part);
			RequireCurrent();
			return Result;
		}

		std::optional<TNativeAccessiblePresentationReference> FocusTarget(
			const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
		{
			RequireCurrent();
			const auto Result = Inner_->FocusTarget(Source, Part);
			RequireCurrent();
			return Result;
		}

		std::optional<TNativeAccessiblePresentationReference> HitTarget(
			const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override
		{
			RequireCurrent();
			const auto Result = Inner_->HitTarget(Source, Part, X, Y);
			RequireCurrent();
			return Result;
		}

		std::optional<TNativeAccessiblePresentationReference> GridTarget(
			const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, int Row, int Column) const override
		{
			RequireCurrent();
			const auto Result = Inner_->GridTarget(Source, Part, Row, Column);
			RequireCurrent();
			return Result;
		}

		void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
		{
			RequireCurrent();
			Inner_->ValidateRequest(Source, Request);
			RequireCurrent();
		}

		void Execute(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
		{
			RequireCurrent();
			Inner_->Execute(Source, Request);
			if (Request.Operation == TAccessibleOperation::SetValue && Claim_.Current())
				TPropertyGridAccessibilityAccess::EditorChanged(*Claim_.Grid.Grid.Get());
		}

	private:
		void RequireCurrent() const
		{
			if (!Claim_.Current())
				throw std::out_of_range("The property editor lease is unavailable.");
		}

		TPropertyGridEditorClaim Claim_;
		const std::shared_ptr<const TNativeAccessibleSourceAdapter> Inner_;
	};

	template<class TBase>
	class TPropertyGridIntrinsicEditor final : public TBase
	{
	public:
		TPropertyGridIntrinsicEditor(TConstructionKey Key, TPropertyGrid& Grid)
			: TBase(Key)
			, Grid_(Grid)
		{
		}

		const TClassIdentity& GetClassIdentity() const override
		{
			return TBase::GetClassIdentity();
		}

	protected:
		std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override
		{
			auto* Grid = Grid_.Get();
			if (!Grid || !TPropertyGridAccessibilityAccess::IsEditor(*Grid, *this))
				return {};
			TNativeAccessibilityAccess::SourceConfiguration(*this).reset();
			auto Peer = TBase::CreateAccessibilityPeer();
			auto& Slot = TNativeAccessibilityAccess::SourceConfiguration(*this);
			auto Configuration = Slot
				? *Slot
				: TNativeAccessibleSourceConfiguration{ TComponentRef<TComponent>(*this), 0, std::make_shared<TNativeAccessibleSourceAdapter>(), {} };
			Configuration.Adapter = std::make_shared<TPropertyGridEditorSourceAdapter>(*Grid, *this, Configuration.Adapter);
			Configuration.LogicalRoot = TComponentRef<TWinControl>(*Grid);
			Configuration.Kind = TNativeAccessibleSourceKind::LogicalWindow;
			Slot = std::move(Configuration);
			return Peer;
		}

	private:
		TComponentRef<TPropertyGrid> Grid_;
	};

	void RetireGridEditor(TWinControl& Editor) noexcept
	{
		TNativeAccessibilityAccess::Retire(Editor);
		TNativeAccessibilityAccess::SourceState(Editor).reset();
		TNativeAccessibilityAccess::SourceConfiguration(Editor).reset();
	}

	struct TPropertyGridAccessibleScrollPlan
	{
		int Offset, Position;
	};

	TPropertyGridAccessibleScrollPlan PlanPropertyGridScroll(TPropertyGrid& Grid, const TAccessibleRequest& Request)
	{
		const TPropertyGridAccessibleClaim Claim(Grid);
		SCROLLINFO Info{ sizeof(Info), SIF_RANGE | SIF_PAGE | SIF_POS };
		GridRequire(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Info) != FALSE, "GetScrollInfo property grid command");
		if (!Claim.Current())
			throw std::out_of_range("The property grid scroll request was superseded.");
		const int Last = (std::max)(Info.nMin, Info.nMax - static_cast<int>(Info.nPage) + 1);
		const bool Scrollable = (GetWindowLongPtrW(Grid.GetHandle(), GWL_STYLE) & WS_VSCROLL) && Last > Info.nMin;
		int Target = Info.nPos;
		bool Exact = false;
		if (Request.Operation == TAccessibleOperation::SetScrollPercent)
		{
			const auto* Value = std::get_if<TAccessibleScrollPercent>(&Request.Argument);
			if (!Value)
				throw std::invalid_argument("Property grid scrolling requires percentages.");
			const auto Valid = [](double V)
			{
				return std::isfinite(V) && (V == -1 || (V >= 0 && V <= 100));
			};
			if (!Valid(Value->Horizontal) || !Valid(Value->Vertical))
				throw std::invalid_argument("Invalid property grid scroll percentage.");
			if (Value->Horizontal != -1)
				throw std::logic_error("The property grid has no horizontal scrolling.");
			if (Value->Vertical != -1)
			{
				if (!Scrollable)
					throw std::logic_error("The property grid cannot scroll.");
				Target = Info.nMin + static_cast<int>(std::llround((Last - Info.nMin) * Value->Vertical / 100.0));
				Exact = true;
			}
		}
		else
		{
			const auto* Value = std::get_if<TAccessibleScrollRequest>(&Request.Argument);
			if (!Value)
				throw std::invalid_argument("Property grid scrolling requires scroll amounts.");
			const auto Delta = [&](TAccessibleScrollAmount Amount) -> std::int64_t
			{
				switch (Amount)
				{
					case TAccessibleScrollAmount::None:
						return 0;
					case TAccessibleScrollAmount::SmallDecrement:
						return -TPropertyGridAccessibilityAccess::RowHeight(Grid);
					case TAccessibleScrollAmount::SmallIncrement:
						return TPropertyGridAccessibilityAccess::RowHeight(Grid);
					case TAccessibleScrollAmount::LargeDecrement:
						return -static_cast<std::int64_t>(Info.nPage);
					case TAccessibleScrollAmount::LargeIncrement:
						return Info.nPage;
				}
				throw std::invalid_argument("Unknown property grid scroll amount.");
			};
			(void)Delta(Value->Horizontal);
			const auto Move = Delta(Value->Vertical);
			if (Value->Horizontal != TAccessibleScrollAmount::None)
				throw std::logic_error("The property grid has no horizontal scrolling.");
			if (Value->Vertical != TAccessibleScrollAmount::None)
			{
				if (!Scrollable)
					throw std::logic_error("The property grid cannot scroll.");
				Target = static_cast<int>(std::clamp<std::int64_t>(static_cast<std::int64_t>(Info.nPos) + Move, Info.nMin, Last));
			}
		}
		const auto Dpi = *Grid.GetWindowDpi();
		const auto Offset = GridOffset(Target, Dpi);
		const auto Projected = GridLengthPixels(Offset, Dpi);
		if (Exact && Projected != Target)
			throw std::logic_error("The scroll target is not representable by the property grid offset.");
		return { Offset, std::clamp(Projected, Info.nMin, Last) };
	}

	void TPropertyGridAccessibilityAccess::ValidateRequest(TPropertyGrid& Grid, const TAccessibleRequest& Request)
	{
		if (Grid.GetMode() != TCreationMode::Runtime || !Grid.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(Grid))
			throw std::logic_error("The property grid cannot accept input.");
		if (!Request.Part)
		{
			if (Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent)
			{
				(void)PlanPropertyGridScroll(Grid, Request);
				return;
			}
			if (Request.Operation == TAccessibleOperation::FocusInternal && std::holds_alternative<std::monostate>(Request.Argument))
				return;
			throw std::invalid_argument("Unsupported property grid root request.");
		}
		const auto Members = Grid.Grid_->Members;
		const auto At = Members->Parts.find(Request.Part);
		if (At == Members->Parts.end())
			throw std::out_of_range("The property row is unavailable.");
		const auto Row = Grid.Grid_->Rows[At->second];
		using Op = TAccessibleOperation;
		if (const auto B = Members->ButtonIndex.find(Request.Part); B != Members->ButtonIndex.end())
		{
			if (!Row.ReadOnly && Request.Operation == (Row.Buttons[B->second].Bit ? Op::Toggle : Op::Invoke) &&
				std::holds_alternative<std::monostate>(Request.Argument))
				return;
			throw std::logic_error("The property button does not support this operation.");
		}
		if (Request.Operation == Op::SetRangeValue)
		{
			if (Row.ReadOnly || Row.Presentation != TGridFace::Slider)
				throw std::logic_error("The property slider cannot be changed.");
			const auto* Value = std::get_if<double>(&Request.Argument);
			if (!Value || !std::isfinite(*Value) || *Value < Row.Min || *Value > Row.Max || std::trunc(*Value) != *Value ||
				!ValidGridPosition(Row, std::to_wstring(static_cast<int>(*Value))))
				throw std::invalid_argument("Invalid property slider value.");
			return;
		}
		if (Request.Operation == Op::Toggle && !Row.ReadOnly && Row.Presentation == TGridFace::CheckBox &&
			std::holds_alternative<std::monostate>(Request.Argument))
			return;
		if (Request.Operation == TAccessibleOperation::SetValue)
		{
			const auto* Value = std::get_if<std::wstring>(&Request.Argument);
			if (!Value)
				throw std::invalid_argument("Property row SetValue requires text.");
			GridText(*Value);
			if (Row.Presentation == TGridFace::Slider && !ValidGridPosition(Row, *Value))
				throw std::invalid_argument("Invalid slider position.");
			if (Row.Presentation == TGridFace::CheckBox && !GridChoice(Row.Editor) && *Value != L"true" && *Value != L"false")
				throw std::invalid_argument("Invalid check box value.");
			if (Row.ReadOnly || Row.Presentation == TGridFace::Buttons || Row.Editor == TPropertyEditorKind::Parent ||
				Row.Editor == TPropertyEditorKind::Dialog)
				throw std::logic_error("The property row does not accept a text value.");
			if (GridChoice(Row.Editor))
			{
				const auto Choices = Grid.ResolveChoices(Row.Key);
				if (std::none_of(Choices.begin(), Choices.end(),
						[&](const auto& C)
						{
							return (Row.Editor == TPropertyEditorKind::Reference ? C.Token : C.Label) == *Value;
						}))
					throw std::invalid_argument("The property value is not an offered choice.");
			}
			return;
		}
		if (!std::holds_alternative<std::monostate>(Request.Argument))
			throw std::invalid_argument("The property row request takes no argument.");
		switch (Request.Operation)
		{
			case TAccessibleOperation::Select:
			case TAccessibleOperation::AddToSelection:
			case TAccessibleOperation::FocusInternal:
			case TAccessibleOperation::ScrollIntoView:
				return;
			case TAccessibleOperation::RemoveFromSelection:
				if (Grid.GetSelectedKey() != Row.Key)
					return;
				throw std::logic_error("The property grid requires a selected row.");
			case TAccessibleOperation::Expand:
			case TAccessibleOperation::Collapse:
				if (Row.Editor == TPropertyEditorKind::Parent)
					return;
				throw std::logic_error("The property row is not expandable.");
			case TAccessibleOperation::Invoke:
				if (Row.HasDialogButton() && !Row.ReadOnly)
					return;
				throw std::logic_error("The property row has no dialog action.");
			default:
				throw std::invalid_argument("Unsupported property row request.");
		}
	}

	void TPropertyGridAccessibilityAccess::Execute(TPropertyGrid& Grid, const TAccessibleRequest& Request)
	{
		ValidateRequest(Grid, Request);
		const TComponentRef<TPropertyGrid> Self(Grid);
		auto Source = TNativeAccessibilityAccess::CaptureSource(Grid);
		if (!Request.Part)
		{
			if (Request.Operation == TAccessibleOperation::FocusInternal)
			{
				TNativeAccessibilityAccess::FocusNative(Grid, Grid.GetHandle());
				return;
			}
			const auto Plan = PlanPropertyGridScroll(Grid, Request);
			if (Plan.Position == Grid.Grid_->ScrollPixels)
				return;
			const bool Pending = Grid.HasPendingEdit();
			const auto Generation = Grid.Grid_->Generation;
			if (!Grid.SetScrollOffset(Plan.Offset) || !Self)
				return;
			if (Pending && !Grid.HasPendingEdit() && Grid.Grid_->Generation == Generation + 1)
				++Source.Meaning;
			if (!TNativeAccessibilityAccess::TargetCurrent(Source))
				return;
			SCROLLINFO Info{ sizeof(Info), SIF_POS };
			GridRequire(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Info) != FALSE, "GetScrollInfo property grid readback");
			if (TNativeAccessibilityAccess::TargetCurrent(Source) && Info.nPos != Plan.Position)
				throw std::runtime_error("The property grid scroll readback differs from the planned position.");
			return;
		}
		const auto Members = Grid.Grid_->Members;
		const auto Row = Grid.Grid_->Rows[Members->Parts.at(Request.Part)];
		if (Request.Operation == TAccessibleOperation::RemoveFromSelection)
			return;
		const auto Current = [&]
		{
			if (!Self || !TNativeAccessibilityAccess::TargetCurrent(Source))
				return false;
			const auto Live = Self.Get()->Grid_->Members;
			const auto At = Live->Keys.find(Row.Key);
			return At != Live->Keys.end() && Live->Parts.contains(Request.Part) &&
				Live->Rows[At->second] == Members->Rows[Members->Parts.at(Request.Part)];
		};
		if (Grid.HasPendingEdit())
		{
			const auto Generation = Grid.Grid_->Generation;
			if (!Grid.AcceptEdit(TPropertyAcceptCause::Navigation) || !Self)
				return;
			++Source.Meaning;
			if (Grid.Grid_->Generation != Generation + 1 || !Current())
				return;
		}
		if (Request.Operation == TAccessibleOperation::Expand || Request.Operation == TAccessibleOperation::Collapse)
		{
			const bool Expand = Request.Operation == TAccessibleOperation::Expand;
			if (Row.Expanded != Expand)
				(void)Grid.SetExpanded(Row.Key, Expand);
			return;
		}
		if (Request.Operation == TAccessibleOperation::ScrollIntoView)
		{
			std::vector<std::string> Parents;
			for (auto Key = Row.Parent; !Key.empty();)
			{
				Parents.push_back(Key);
				Key = Grid.FindRow(Key)->Parent;
			}
			for (auto I = Parents.rbegin(); I != Parents.rend(); ++I)
			{
				if (!Grid.SetExpanded(*I, true) || !Current())
					return;
			}
			const auto Bounds = Grid.GetRowRect(Row.Key);
			if (!Current() || !Bounds)
				return;
			RECT Client{};
			GridRequire(GetClientRect(Grid.GetHandle(), &Client) != FALSE, "GetClientRect property row visibility");
			if (!Current())
				return;
			int Position = Grid.Grid_->ScrollPixels;
			if (Bounds->Top < 0)
				Position += Bounds->Top;
			else if (Bounds->Top + Bounds->Height > Client.bottom)
				Position += Bounds->Top + Bounds->Height - Client.bottom;
			if (Position != Grid.Grid_->ScrollPixels)
				(void)Grid.SetScrollOffset(GridOffset(Position, *Grid.GetWindowDpi()));
			return;
		}
		if (!Grid.SelectRow(Row.Key) || !Current())
			return;
		if (Request.Operation == TAccessibleOperation::Select || Request.Operation == TAccessibleOperation::AddToSelection)
			return;
		if (Request.Operation == TAccessibleOperation::FocusInternal)
		{
			TNativeAccessibilityAccess::FocusNative(Grid, Grid.GetHandle());
			return;
		}
		if (const auto B = Members->ButtonIndex.find(Request.Part); B != Members->ButtonIndex.end())
		{
			Grid.ActivatePart(B->second);
			return;
		}
		if (Request.Operation == TAccessibleOperation::Toggle || Request.Operation == TAccessibleOperation::SetRangeValue)
		{
			std::optional<int> Value;
			if (const auto* V = std::get_if<double>(&Request.Argument))
				Value = static_cast<int>(*V);
			Grid.ActivatePart(0, Value);
			return;
		}
		if (Request.Operation == TAccessibleOperation::Invoke)
		{
			const bool Browse = Row.Path != TPropertyGridPath::None;
			if (Grid.BeginEdit() && Self && Browse && Grid.HasPendingEdit())
				Grid.OpenDialog();
			return;
		}
		const auto Generation = Grid.Grid_->Generation;
		if (!Grid.BeginEdit() || !Self)
			return;
		++Source.Meaning;
		if (Grid.Grid_->Generation != Generation + 1 || !Current())
			return;
		const TPropertyGridEditorClaim Editor(Grid, *Grid.GetEditControl());
		const auto& Value = std::get<std::wstring>(Request.Argument);
		if (GridChoice(Row.Editor))
		{
			const auto& Choices = Grid.Grid_->EditingChoices;
			const auto Choice = std::find_if(Choices.begin(), Choices.end(),
				[&](const auto& C)
				{
					return (Row.Editor == TPropertyEditorKind::Reference ? C.Token : C.Label) == Value;
				});
			if (Choice == Choices.end())
				throw std::invalid_argument("The property choice changed before editing.");
			Grid.Grid_->Choice->SetSelectedIndex(static_cast<std::size_t>(Choice - Choices.begin()));
		}
		else
			Grid.Grid_->Text->SetText(Value);
		if (!Current() || !Editor.Current())
			return;
		Grid.EditorChanged();
		(void)Grid.AcceptEdit(TPropertyAcceptCause::Explicit);
	}
}
