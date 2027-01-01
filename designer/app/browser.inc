class TDesignerBrowser final : public TTreeView
{
public:
	TDesignerBrowser(TConstructionKey Key, TDesignerShell& Shell)
		: TTreeView(Key)
		, Shell_(Shell)
	{
		ReadOnly = true;
	}

protected:
	bool Input(const TCustomInput& Value) override
	{
		return Detail::FrameworkCallback(
			[&]
			{
				auto* Shell = Shell_.Get();
				return Shell && Shell->BrowserInput(Value);
			});
	}

private:
	TComponentRef<TDesignerShell> Shell_;
};

namespace
{
	struct TBrowserRow
	{
		std::string Id = "", Parent = "";
		std::wstring Text = L"";
		std::size_t Position = 0;
		int Image = -1;
	};

	struct TBrowserPlan
	{
		std::vector<TBrowserRow> Rows;
		std::vector<std::wstring_view> Selector;

		TBrowserPlan()
			: Rows(0)
			, Selector(0)
		{
		}
	};

	struct TBrowserBatch
	{
		Detail::TAccessiblePublicationBatch Publication;
		TComponentRef<TTreeView> Tree;
		bool Active = true;

		explicit TBrowserBatch(TTreeView& Value)
			: Publication(Value.GetContext())
			, Tree(Value)
		{
			Value.BeginUpdate();
		}

		void End()
		{
			Active = false;
			if (Tree)
				Tree.Get()->EndUpdate();
		}

		~TBrowserBatch() noexcept
		{
			if (Active && Tree)
				Detail::EndTreeUpdateNoThrow(*Tree.Get());
		}
	};

	TBrowserPlan BrowserPlan(
		const TFormDocument& Document, const TDesignerComponentCatalog& Catalog, const std::vector<std::wstring>& Labels, unsigned Mode)
	{
		TBrowserPlan Plan;
		const auto& Data = Document.GetData();
		Plan.Rows.reserve(Data.Nodes.size() + 1);
		Plan.Selector.reserve(Labels.size());
		for (const auto& Label : Labels)
			Plan.Selector.emplace_back(Label);
		const auto Add = [&](auto&& Self, const std::string& Id, const std::string& Parent, std::size_t Position) -> void
		{
			const auto& N = Node(Document, Id);
			int Image = static_cast<int>(Catalog.NodeImageIndex(N));
			if (N.Class == "TMenuItem")
				Image = static_cast<int>(MenuKindImage(Catalog,
					static_cast<TMenuItemKind>(
						std::get<std::int64_t>(Value(N, *Catalog.RequireNodeEntry(N, "read component presentation").Type, "Kind")))));
			Plan.Rows.push_back({ Id, Parent, Wide(N.Name) + L" : " + Catalog.NodeDisplayName(N), Position, Image });
			if (!Mode)
			{
				for (std::size_t I = 0; I < N.Components.size(); ++I)
					Self(Self, N.Components[I], Id, I);
			}
			else if (!N.HasParent)
			{
				std::size_t Child = 0;
				for (const auto& Owned : N.Components)
					if (!Node(Document, Owned).HasParent)
						Self(Self, Owned, Id, Child++);
			}
			else
				for (const auto& Order : Data.ZOrder)
					if (Order.Container == Id)
						for (std::size_t I = 0; I < Order.Children.size(); ++I)
							Self(Self, Order.Children[I], Id, I);
		};
		Add(Add, Data.Root, "", 0);
		if (Mode)
		{
			std::size_t Roots = 1;
			for (const auto& N : Data.Nodes)
				if (N.HasParent &&
					std::none_of(Plan.Rows.begin(), Plan.Rows.end(),
						[&](const auto& Row)
						{
							return Row.Id == N.Id;
						}))
					Add(Add, N.Id, "", Roots++);
			const bool Nonvisual = std::any_of(Data.Nodes.begin(), Data.Nodes.end(),
				[&](const auto& N)
				{
					return !N.HasParent;
				});
			if (Nonvisual)
			{
				Plan.Rows.push_back({ "#nonvisual", "", L"Nonvisual", Roots, -1 });
				std::size_t Position = 0;
				for (const auto& N : Data.Nodes)
					if (!N.HasParent &&
						std::none_of(Data.Nodes.begin(), Data.Nodes.end(),
							[&](const auto& Owner)
							{
								return !Owner.HasParent &&
									std::find(Owner.Components.begin(), Owner.Components.end(), N.Id) != Owner.Components.end();
							}))
						Add(Add, N.Id, "#nonvisual", Position++);
			}
		}
		return Plan;
	}
}

void TDesignerShell::ClearBrowser() noexcept
{
	BrowserStale_ = true;
	BrowserEntries_.clear();
	BrowserCaretId_.clear();
	BrowserAnchorId_.clear();
	try
	{
		Components_->ReleaseHandle();
		while (Components_->GetRootCount())
			Components_->EraseNode(Components_->GetRoot(Components_->GetRootCount() - 1));
	}
	catch (...)
	{
		std::terminate();
	}
}

void TDesignerShell::ClearSelector() noexcept
{
	SelectorStale_ = true;
	SelectorIds_.clear();
	try
	{
		ComponentSelector_->ReleaseHandle();
		ComponentSelector_->SetItems({});
	}
	catch (...)
	{
		std::terminate();
	}
}

void TDesignerShell::SyncBrowser(const TPresentation& Presentation, bool SaveExpansion)
{
	const bool Recovering = !BrowserError_.empty() || !SelectorError_.empty();
	try
	{
		if (SaveExpansion)
			for (auto& E : BrowserEntries_)
				if (auto* Node = E.Node.Get())
					E.Expanded[ProjectionMode_] = Node->GetExpanded();
		const auto Plan = BrowserPlan(Presentation.Snapshot.GetDocument(), ComponentCatalog_, Presentation.Rows, ProjectionMode_);
		std::vector<TBrowserEntry> Prepared(0);
		Prepared.reserve(Plan.Rows.size());
		auto SelectorIds = Presentation.Ids;
		const bool SameSession = BrowserSession_ == Session_.get();
		for (const auto& Row : Plan.Rows)
		{
			TBrowserEntry Entry;
			Entry.Id = Row.Id;
			if (SameSession)
				for (const auto& Old : BrowserEntries_)
					if (Old.Id == Row.Id)
					{
						Entry = Old;
						break;
					}
			if (!Entry.Node)
			{
				Entry.Expanded = { Row.Parent.empty(), Row.Parent.empty() };
			}
			Prepared.push_back(Entry);
		}
		const auto Find = [&](std::string_view Id) -> TComponentRef<TTreeNode>
		{
			if (Id.empty())
				return {};
			for (const auto& E : Prepared)
				if (E.Id == Id)
					return E.Node;
			throw std::logic_error("Prepared browser parent is missing.");
		};
		std::vector<TBrowserEntry> Previous(0);
		Previous.swap(BrowserEntries_);
		BrowserStale_ = true;
		try
		{
			TBrowserBatch Batch(*Components_);
			if (!SameSession)
				while (Components_->GetRootCount())
					Components_->EraseNode(Components_->GetRoot(Components_->GetRootCount() - 1));
			for (std::size_t I = 0; I < Plan.Rows.size(); ++I)
			{
				auto& E = Prepared[I];
				const auto& Row = Plan.Rows[I];
				if (!E.Node)
					E.Node = TComponentRef<TTreeNode>(Components_->AddNode({}, Row.Text));
				else
					E.Node.Get()->SetText(Row.Text);
			}
			for (std::size_t I = 0; I < Plan.Rows.size(); ++I)
			{
				auto* N = Prepared[I].Node.Get();
				const auto ParentNode = Find(Plan.Rows[I].Parent);
				if (N->GetParentNode().GetIdentity() != ParentNode.GetIdentity() && N->GetParentNode())
					Components_->MoveNode(*N, {}, Components_->GetRootCount());
			}
			for (std::size_t I = 0; I < Plan.Rows.size(); ++I)
			{
				auto* N = Prepared[I].Node.Get();
				const auto& Row = Plan.Rows[I];
				Components_->MoveNode(*N, Find(Row.Parent), Row.Position);
				if (ClassImages_ && Row.Image >= 0)
				{
					N->SetImageIndex(static_cast<std::size_t>(Row.Image));
					N->SetSelectedImageIndex(static_cast<std::size_t>(Row.Image));
				}
				N->SetExpanded(Prepared[I].Expanded[ProjectionMode_]);
			}
			for (const auto& Old : Previous)
				if (auto* N = Old.Node.Get(); N &&
					std::none_of(Prepared.begin(), Prepared.end(),
						[&](const auto& E)
						{
							return E.Node.GetIdentity() == Old.Node.GetIdentity();
						}))
					Components_->EraseNode(*N);
			const bool CaretCurrent = SameSession &&
				std::any_of(Prepared.begin(), Prepared.end(),
					[&](const auto& E)
					{
						return E.Id == BrowserCaretId_;
					});
			const auto CaretId = CaretCurrent ? BrowserCaretId_ : Presentation.SelectedId;
			Components_->SetSelectedNode(Find(CaretId));
			Batch.End();
			if (!Components_->HandleAllocated())
				Components_->Realize();
			BrowserEntries_ = std::move(Prepared);
			BrowserSession_ = Session_.get();
			BrowserStale_ = false;
			BrowserError_.clear();
			BrowserFailure_ = {};
			if (!CaretCurrent)
				BrowserCaretId_.clear();
			if (!SameSession ||
				std::none_of(BrowserEntries_.begin(), BrowserEntries_.end(),
					[&](const auto& E)
					{
						return E.Id == BrowserAnchorId_;
					}))
				BrowserAnchorId_.clear();
			SyncBrowserMarks(Presentation);
		}
		catch (const std::exception&)
		{
			BrowserFailure_ = std::current_exception();
			ClearBrowser();
			BrowserError_ = L"Component browser unavailable: " + ErrorText(BrowserFailure_);
			Status(BrowserError_, TStatusKind::Error, TStatusSource::ComponentViews);
		}
		try
		{
			bool ItemsChanged = SelectorStale_ || SelectorIds_ != Presentation.Ids || ComponentSelector_->GetItemCount() != Presentation.Rows.size();
			if (!ItemsChanged)
				for (std::size_t I = 0; I < Presentation.Rows.size(); ++I)
					if (ComponentSelector_->GetItem(I) != Presentation.Rows[I])
					{
						ItemsChanged = true;
						break;
					}
			if (ItemsChanged)
				ComponentSelector_->SetItems(Plan.Selector, Presentation.Selected);
			else
				ComponentSelector_->SetSelectedIndex(Presentation.Selected);
			SelectorIds_.swap(SelectorIds);
			if (!ComponentSelector_->HandleAllocated())
				ComponentSelector_->Realize();
			SelectorStale_ = false;
			SelectorError_.clear();
			SelectorFailure_ = {};
		}
		catch (const std::exception&)
		{
			SelectorFailure_ = std::current_exception();
			ClearSelector();
			SelectorError_ = L"Component selector unavailable: " + ErrorText(SelectorFailure_);
			Status(SelectorError_, TStatusKind::Error, TStatusSource::ComponentViews);
		}
	}
	catch (const std::exception&)
	{
		BrowserFailure_ = SelectorFailure_ = std::current_exception();
		ClearBrowser();
		ClearSelector();
		BrowserError_ = L"Component views unavailable: " + ErrorText(SelectorFailure_);
		SelectorError_ = BrowserError_;
		Status(SelectorError_, TStatusKind::Error, TStatusSource::ComponentViews);
	}
	if (Recovering && !BrowserStale_ && !SelectorStale_ && StatusSource_ == TStatusSource::ComponentViews)
		Status(L"Component views restored.");
}

void TDesignerShell::SyncSelection(const TPresentation& Presentation, bool Tray)
{
	if (!BrowserStale_)
	{
		TComponentRef<TTreeNode> Node;
		if (!BrowserCaretId_.empty() &&
			std::none_of(BrowserEntries_.begin(), BrowserEntries_.end(),
				[&](const auto& E)
				{
					return E.Id == BrowserCaretId_;
				}))
			BrowserCaretId_.clear();
		const auto& Caret = BrowserCaretId_.empty() ? Presentation.SelectedId : BrowserCaretId_;
		for (const auto& E : BrowserEntries_)
			if (E.Id == Caret)
			{
				Node = E.Node;
				break;
			}
		try
		{
			TBrowserBatch Batch(*Components_);
			if (Node)
			{
				for (auto Ancestor = Node.Get()->GetParentNode(); Ancestor; Ancestor = Ancestor.Get()->GetParentNode())
					Ancestor.Get()->SetExpanded(true);
			}
			Components_->SetSelectedNode(Node);
			SyncBrowserMarks(Presentation);
			Batch.End();
			CheckLive();
		}
		catch (const std::exception&)
		{
			BrowserFailure_ = std::current_exception();
			ClearBrowser();
			BrowserError_ = L"Component browser unavailable: " + ErrorText(BrowserFailure_);
			Status(BrowserError_, TStatusKind::Error, TStatusSource::ComponentViews);
		}
	}
	if (!SelectorStale_)
	{
		ComponentSelector_->SetSelectedIndex(Presentation.Selected);
		CheckLive();
	}
	if (Tray)
		SyncTray(Presentation);
}

void TDesignerShell::SyncBrowserMarks(const TPresentation& Presentation, const TScene* Scene)
{
	if (BrowserStale_)
		return;
	try
	{
		const auto Prepared = Scene ? TScene{} : PrepareScene(Presentation);
		const auto& Whole = Scene ? *Scene : Prepared;
		if (Whole.DocumentSerial != DocumentSerial_ || Whole.SelectionSerial != SelectionSerial_)
			return;
		std::unordered_map<std::string_view, TComponentRef<TTreeNode>> Nodes;
		Nodes.reserve(BrowserEntries_.size());
		for (const auto& Entry : BrowserEntries_)
			Nodes.emplace(Entry.Id, Entry.Node);
		std::vector<TTreeViewMark> Marks;
		Marks.reserve(Whole.Marks.size());
		for (const auto& Member : Whole.Marks)
			Marks.push_back({ Nodes.at(Member.Id) });
		Components_->SetViewMarks(Marks);
	}
	catch (const std::exception&)
	{
		BrowserFailure_ = std::current_exception();
		ClearBrowser();
		BrowserError_ = L"Component browser unavailable: " + ErrorText(BrowserFailure_);
		Status(BrowserError_, TStatusKind::Error, TStatusSource::ComponentViews);
	}
}

bool TDesignerShell::BrowserInput(const TCustomInput& Input)
{
	if (Input.Kind == TCustomInputKind::Character && Input.Key == VK_SPACE && (Input.Control || Input.Shift))
		return true;
	const bool Click = Input.Kind == TCustomInputKind::PointerDown && Input.Button == TPointerButton::Left;
	const bool Key = Input.Kind == TCustomInputKind::KeyDown;
	const bool Navigation = Key &&
		(Input.Key == VK_UP || Input.Key == VK_DOWN || Input.Key == VK_HOME || Input.Key == VK_END || Input.Key == VK_PRIOR || Input.Key == VK_NEXT);
	const bool Toggle = Key && Input.Key == VK_SPACE && Input.Control;
	const bool CollapseKey = Key && (Input.Key == VK_LEFT || Input.Key == VK_SUBTRACT);
	if (Input.Alt || (!Click && !Toggle && !CollapseKey && !(Navigation && (Input.Control || Input.Shift))))
		return false;
	if (Busy_ || NativeAdornmentWork_ || ModalCommandDepth_ || GetDialogActive() || GetNativePopupActive() ||
		QuestionPhase_ != TQuestionPhase::Idle || BrowserStale_)
		return true;
	const auto SessionStamp = SessionSerial_, DocumentStamp = DocumentSerial_;
	const auto Window = Components_->GetHandle();
	const auto IdFor = [&](HTREEITEM Item) -> std::string
	{
		TVITEMW Value{};
		Value.hItem = Item;
		Value.mask = TVIF_PARAM;
		if (!Item || !SendMessageW(Window, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Value)))
			return {};
		for (const auto& Entry : BrowserEntries_)
			if (Entry.Node.GetIdentity() == static_cast<TComponentId>(Value.lParam))
				return Entry.Id;
		return {};
	};
	auto Item = reinterpret_cast<HTREEITEM>(SendMessageW(Window, TVM_GETNEXTITEM, TVGN_CARET, 0));
	bool ExpandButton = false;
	if (Click)
	{
		TVHITTESTINFO Hit{};
		Hit.pt = { Input.ClientPosition.X, Input.ClientPosition.Y };
		Item = reinterpret_cast<HTREEITEM>(SendMessageW(Window, TVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)));
		ExpandButton = (Hit.flags & TVHT_ONITEMBUTTON) != 0;
		if (!ExpandButton && !(Hit.flags & (TVHT_ONITEMLABEL | TVHT_ONITEMICON)))
			return false;
	}
	if (CollapseKey || ExpandButton)
	{
		const auto Id = IdFor(Item);
		const auto Target = std::ranges::find(BrowserEntries_, Id, &TBrowserEntry::Id);
		if (Target == BrowserEntries_.end() || !Target->Node.Get()->GetChildCount())
			return false;
		const bool Expanded = Target->Node.Get()->GetExpanded();
		if (CollapseKey && !Expanded)
			return false;
		TDispatchScope Dispatch(GetContext());
		TWork Work(*this);
		Target->Node.Get()->SetExpanded(!Expanded);
		const auto Caret = Components_->GetSelectedNode();
		for (const auto& Entry : BrowserEntries_)
		{
			if (Entry.Node.GetIdentity() == Caret.GetIdentity())
			{
				BrowserCaretId_ = Entry.Id;
				break;
			}
		}
		return true;
	}
	std::vector<std::pair<HTREEITEM, std::string>> Outline;
	for (auto Next = reinterpret_cast<HTREEITEM>(SendMessageW(Window, TVM_GETNEXTITEM, TVGN_ROOT, 0)); Next;
		Next = reinterpret_cast<HTREEITEM>(SendMessageW(Window, TVM_GETNEXTITEM, TVGN_NEXTVISIBLE, reinterpret_cast<LPARAM>(Next))))
	{
		auto EntryId = IdFor(Next);
		if (!EntryId.empty() && EntryId != "#nonvisual")
			Outline.emplace_back(Next, std::move(EntryId));
	}
	if (Navigation && !Outline.empty())
	{
		const auto At = std::find_if(Outline.begin(), Outline.end(),
			[&](const auto& E)
			{
				return E.first == Item;
			});
		auto Position = At == Outline.end() ? std::ptrdiff_t{ 0 } : At - Outline.begin();
		const auto Last = static_cast<std::ptrdiff_t>(Outline.size() - 1);
		const auto Page = std::max<LRESULT>(1, SendMessageW(Window, TVM_GETVISIBLECOUNT, 0, 0));
		if (Input.Key == VK_HOME)
			Position = 0;
		else if (Input.Key == VK_END)
			Position = Last;
		else
			Position = std::clamp(Position +
					(Input.Key == VK_UP             ? -1
							: Input.Key == VK_DOWN  ? 1
							: Input.Key == VK_PRIOR ? -Page
													: Page),
				std::ptrdiff_t{ 0 }, Last);
		Item = Outline[static_cast<std::size_t>(Position)].first;
	}
	const auto Id = IdFor(Item);
	if (Id.empty() || Id == "#nonvisual")
		return true;
	Attempt();
	TDispatchScope Dispatch(GetContext());
	TWork Work(*this);
	if (SessionStamp != SessionSerial_ || DocumentStamp != DocumentSerial_ || BrowserStale_ || Components_->GetHandle() != Window)
		return true;
	if (Navigation && Input.Control && !Input.Shift)
	{
		auto Caret = Id;
		if (!AcceptPendingProperty())
			return true;
		CheckLive();
		if (SessionStamp != SessionSerial_ || BrowserStale_ || Components_->GetHandle() != Window)
			return true;
		const auto Target = std::find_if(BrowserEntries_.begin(), BrowserEntries_.end(),
			[&](const auto& Entry)
			{
				return Entry.Id == Id;
			});
		if (Target == BrowserEntries_.end())
			return true;
		Components_->SetSelectedNode(Target->Node);
		BrowserCaretId_.swap(Caret);
		return true;
	}
	auto Selection = std::vector<std::string>(Session_->GetSelection().begin(), Session_->GetSelection().end());
	auto Anchor = BrowserAnchorId_.empty() ? (Display_.SelectedId.empty() ? Id : Display_.SelectedId) : BrowserAnchorId_;
	if (Input.Shift)
	{
		const auto Start = std::find_if(Outline.begin(), Outline.end(),
			[&](const auto& E)
			{
				return E.second == Anchor;
			});
		const auto Finish = std::find_if(Outline.begin(), Outline.end(),
			[&](const auto& E)
			{
				return E.second == Id;
			});
		if (Start == Outline.end())
			Anchor = Id;
		if (!Input.Control)
			Selection.clear();
		if (Finish != Outline.end())
		{
			const auto First = Start == Outline.end() ? Finish : std::min(Start, Finish),
					   Last = Start == Outline.end() ? Finish : std::max(Start, Finish);
			for (auto At = First; At != Last + 1; ++At)
				if (!At->second.empty() && At->second != "#nonvisual" && std::find(Selection.begin(), Selection.end(), At->second) == Selection.end())
					Selection.push_back(At->second);
		}
		std::erase(Selection, Id);
		Selection.push_back(Id);
	}
	else if (Input.Control)
	{
		const auto At = std::find(Selection.begin(), Selection.end(), Id);
		if (At == Selection.end())
			Selection.push_back(Id);
		else
			Selection.erase(At);
		Anchor = Id;
	}
	else
	{
		Selection = { Id };
		Anchor = Id;
	}
	std::vector<std::string_view> Ids(Selection.begin(), Selection.end());
	if (RequestSelection(Ids, Id))
	{
		BrowserAnchorId_.swap(Anchor);
		if (Click)
			Detail::TFormAccess::Focus(*this, Window);
	}
	return true;
}

void TDesignerShell::RevealSelection()
{
	const auto Selection = Session_->GetSelection();
	if (Selection.empty() || !Preview_ || !Canvas_->IsViewActive())
		return;
	auto Id = BrowserCaretId_.empty() ? Selection.back() : BrowserCaretId_;
	const auto Before = Session_->GetSnapshot();
	if (std::none_of(Before.GetDocument().GetData().Nodes.begin(), Before.GetDocument().GetData().Nodes.end(),
			[&](const auto& N)
			{
				return N.Id == Id;
			}))
		return;
	RevealPages(Id);
	CheckLive();
	if (&Session_->GetSnapshot().GetDocument() != &Before.GetDocument())
		return;
	auto Member = PrepareMemberScene(Display_, Id);
	if (Member.Selected)
	{
		Detail::TScrollingAccess::RevealAncestors(*Member.Selected.Get());
		CheckLive();
		if (&Session_->GetSnapshot().GetDocument() != &Before.GetDocument())
			return;
		Member = PrepareMemberScene(Display_, Id);
	}
	if (Member.Selected)
	{
		const auto R = Member.Rectangle, View = Member.Viewport;
		const auto Origin = LogicalToPixels(Canvas_->GetViewOrigin(), *Canvas_->GetWindowDpi());
		const auto Delta = [](std::int64_t Near, std::int64_t Far, std::int64_t Extent)
		{
			return Near < 0 ? -Near : Far > Extent ? std::max(-Near, Extent - Far) : INT64_C(0);
		};
		const auto X = static_cast<std::int64_t>(Origin.X) + Delta(R.Left, R.Right, View.Right);
		const auto Y = static_cast<std::int64_t>(Origin.Y) + Delta(R.Top, R.Bottom, View.Bottom);
		if (X < LONG_MIN || X > LONG_MAX || Y < LONG_MIN || Y > LONG_MAX)
			throw std::out_of_range("Reveal origin exceeds native coordinates.");
		if (X != Origin.X || Y != Origin.Y)
			ChangeViewOrigin(PixelsToLogical(TPixelPoint{ static_cast<int>(X), static_cast<int>(Y) }, *Canvas_->GetWindowDpi()));
	}
	SyncBrowserMarks(Display_);
	QueueAdornment();
	if (!BrowserStale_)
	{
		for (const auto& Entry : BrowserEntries_)
			if (Entry.Id == Id)
			{
				for (auto ParentNode = Entry.Node.Get()->GetParentNode(); ParentNode; ParentNode = ParentNode.Get()->GetParentNode())
					ParentNode.Get()->SetExpanded(true);
				Components_->SetSelectedNode(Entry.Node);
				break;
			}
		Detail::TFormAccess::Focus(*this, Components_->GetHandle());
	}
	Status(L"Revealed " + Wide(Node(Before.GetDocument(), Id).Name) + L". Hidden authored controls remain identified in the component browser.");
}

bool TDesignerShell::RequestSelection(const std::string& Id)
{
	const std::array<std::string_view, 1> Ids{ Id };
	return RequestSelection(Ids);
}

bool TDesignerShell::RequestSelection(std::span<const std::string_view> Ids, std::string_view BrowserCaret)
{
	std::string PreparedCaret(BrowserCaret);
	const auto Serial = SessionSerial_;
	const std::vector<std::string> Previous(Session_->GetSelection().begin(), Session_->GetSelection().end());
	CancelArmed();
	CancelGesture();
	try
	{
		if (!AcceptPendingProperty())
		{
			SyncSelection(Display_);
			return false;
		}
		CheckLive();
		if (SessionSerial_ != Serial || !std::ranges::equal(Session_->GetSelection(), Previous))
			throw TObsolete{};
		const auto Current = Session_->GetSnapshot();
		const auto& Data = Current.GetDocument().GetData();
		for (const auto Id : Ids)
			if (std::none_of(Data.Nodes.begin(), Data.Nodes.end(),
					[&](const auto& N)
					{
						return N.Id == Id;
					}))
				throw TObsolete{};
		const bool Unchanged = std::ranges::equal(Session_->GetSelection(), Ids);
		Session_->Select(Ids);
		BrowserCaretId_.swap(PreparedCaret);
		if (BrowserCaret.empty())
			BrowserAnchorId_.clear();
		FlushModelChanges();
		CheckLive();
		if (Unchanged)
			SyncSelection(Display_);
		return true;
	}
	catch (const std::invalid_argument&)
	{
		OperationError_ = std::current_exception();
		SyncSelection(Display_);
		Status(ErrorText(OperationError_), TStatusKind::Error);
	}
	catch (const std::out_of_range&)
	{
		OperationError_ = std::current_exception();
		SyncSelection(Display_);
		Status(ErrorText(OperationError_), TStatusKind::Error);
	}
	catch (const TFormError& Error)
	{
		OperationError_ = std::current_exception();
		SyncSelection(Display_);
		Status(Diagnostic(Error), TStatusKind::Error);
	}
	catch (const TObsolete&)
	{
		if (Self_)
			SyncSelection(Display_);
	}
	return false;
}

void TDesignerShell::ListSelect()
{
	Attempt();
	if (Busy_ || QuestionPhase_ != TQuestionPhase::Idle || BrowserStale_)
		return;
	const auto Selected = Components_->GetSelectedNode();
	std::string Id = "";
	for (const auto& E : BrowserEntries_)
		if (E.Node.GetIdentity() == Selected.GetIdentity())
		{
			Id = E.Id;
			break;
		}
	if (Id.empty() || Id == "#nonvisual")
	{
		SyncSelection(Display_);
		return;
	}
	TDispatchScope Dispatch(GetContext());
	TWork Work(*this);
	RequestSelection(Id);
}

void TDesignerShell::SelectorSelect()
{
	Attempt();
	if (Busy_ || QuestionPhase_ != TQuestionPhase::Idle || SelectorStale_)
		return;
	const auto Index = ComponentSelector_->GetCurrentIndex();
	if (!Index || *Index >= SelectorIds_.size())
		return;
	const auto Id = SelectorIds_[*Index];
	TDispatchScope Dispatch(GetContext());
	TWork Work(*this);
	RequestSelection(Id);
}

void TDesignerShell::ChangeProjection()
{
	Attempt();
	const auto Index = BrowserProjection_->GetCurrentIndex();
	if (!Index || *Index > 1 || Busy_ || QuestionPhase_ != TQuestionPhase::Idle)
	{
		BrowserProjection_->SetSelectedIndex(ProjectionMode_);
		return;
	}
	if (*Index == ProjectionMode_)
		return;
	if (!AcceptPendingProperty())
	{
		BrowserProjection_->SetSelectedIndex(ProjectionMode_);
		return;
	}
	for (auto& E : BrowserEntries_)
		if (auto* Node = E.Node.Get())
			E.Expanded[ProjectionMode_] = Node->GetExpanded();
	ProjectionMode_ = static_cast<unsigned>(*Index);
	BrowserProjection_->SetSelectedIndex(ProjectionMode_);
	TDispatchScope Dispatch(GetContext());
	TWork Work(*this);
	SyncBrowser(Display_, false);
}

void TDesignerShell::SyncBrowserLabels(const TPresentation& Presentation, const TShellEffectPlan& Effects)
{
	const auto Session = SessionSerial_;
	const auto Current = [&]
	{
		CheckLive();
		if (SessionSerial_ != Session || &Session_->GetSnapshot().GetDocument() != &Presentation.Snapshot.GetDocument())
			throw TObsolete{};
	};
	Current();
	const auto Plan = BrowserPlan(Presentation.Snapshot.GetDocument(), ComponentCatalog_, Presentation.Rows, ProjectionMode_);
	if (Effects.Browser)
	{
		if (Plan.Rows.size() != BrowserEntries_.size())
			throw std::logic_error("Browser label publication changed its topology.");
		TBrowserBatch Batch(*Components_);
		Current();
		for (const auto& Row : Plan.Rows)
		{
			const auto At = std::find_if(BrowserEntries_.begin(), BrowserEntries_.end(),
				[&](const auto& E)
				{
					return E.Id == Row.Id;
				});
			if (At == BrowserEntries_.end() || !At->Node)
				throw std::logic_error("Browser label target is unavailable.");
			auto& Item = *At->Node.Get();
			if (Item.GetText() != Row.Text)
			{
				Item.SetText(Row.Text);
				Current();
			}
			const auto Image = Row.Image < 0 ? std::optional<std::size_t>{} : std::optional<std::size_t>{ static_cast<std::size_t>(Row.Image) };
			if (Item.GetImageIndex() != Image)
			{
				Item.SetImageIndex(Image);
				Current();
			}
			if (Item.GetSelectedImageIndex() != Image)
			{
				Item.SetSelectedImageIndex(Image);
				Current();
			}
		}
		Batch.End();
		Current();
	}
	if (Effects.Selector)
	{
		if (SelectorIds_ != Presentation.Ids)
			throw std::logic_error("Selector label publication changed its membership.");
		ComponentSelector_->SetItems(Plan.Selector, Presentation.Selected);
		Current();
	}
}
