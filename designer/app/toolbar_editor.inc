class TToolbarPreviewPanel final : public TPanel
{
public:
	TToolbarPreviewPanel(TConstructionKey K, TToolbarEditor& E)
		: TPanel(K)
		, Editor_(E)
	{
		InitializeShowCaption(false);
	}

protected:
	void Resize(TPixelSize S) override
	{
		Detail::FrameworkCallback(
			[&]
			{
				if (Editor_)
					Editor_.Get()->ResizePreview(S);
			});
	}

private:
	TComponentRef<TToolbarEditor> Editor_;
};

struct TToolbarEditor::TNativeState : std::enable_shared_from_this<TNativeState>
{
	TComponentRef<TToolbarEditor> Self;

	explicit TNativeState(TToolbarEditor& Editor)
		: Self(Editor)
	{
	}
};

TToolbarEditor::TToolbarEditor(TConstructionKey Key, TDesignerShell& Shell, std::uint64_t Session, std::string BarId)
	: TForm(Key)
	, Shell_(Shell)
	, Session_(Session)
	, BarId_(std::move(BarId))
	, Native_(std::make_shared<TNativeState>(*this))
{
	Name = "ToolbarEditor";
	SetGeometry(TFormGeometry{ { 0, 0 }, { 760, 420 } });
	SetMinWidth(420);
	SetMinHeight(260);
	Toolbar_ = &Create<Detail::TCommandEditorToolBar>();
	Toolbar_->Name = "ToolbarTools";
	Toolbar_->Parent = this;
	Toolbar_->SetGeometry(TChildGeometry{ { 0, 0 }, 760, 34 });
	Toolbar_->Align = TAlign::Top;
	Toolbar_->SetShowCaptions(true);
	Toolbar_->SetImages(TComponentRef<TImageList>(*Shell.CommandImages_));
	const auto Self = TComponentRef<TToolbarEditor>(*this);
	Toolbar_->SetActionAvailability(
		[Self](const TAction&)
		{
			return Self && Self.Get()->Eligible();
		});
	PreviewPanel_ = &Create<TToolbarPreviewPanel>(*this);
	PreviewPanel_->Name = "ToolbarPreview";
	PreviewPanel_->Parent = this;
	PreviewPanel_->Align = TAlign::Top;
	PreviewPanel_->SetGeometry(TChildGeometry{ { 0, 34 }, 760, 80 });
	Tree_ = &Create<TTreeView>();
	Tree_->ReadOnly = true;
	Tree_->Name = "ToolbarTree";
	Tree_->Parent = this;
	Tree_->Align = TAlign::Client;
	Tree_->SetImages(TComponentRef<TImageList>(*Shell.ClassImages_));
	Tree_->GetOnSelectionChange().BindRuntime(*this,
		[Self](TComponent&)
		{
			if (Self)
				Self.Get()->Select();
		});
}

TToolbarEditor::~TToolbarEditor() noexcept = default;

bool TToolbarEditor::Contains(const TFormDocument& Document, std::string_view Id) const
{
	return ToolbarForNode(Document, Id) == BarId_;
}

bool TToolbarEditor::Eligible() const
{
	auto* Root = Shell_.Get();
	if (!Root || Root->SessionSerial_ != Session_ || Root->ClosingToolbarEditors_ || !Ready_ || !HandleAllocated())
		return false;
	const auto Snapshot = Root->Session_->GetSnapshot();
	const auto Selection = Root->Session_->GetSelection();
	return !Selection.empty() &&
		std::all_of(Selection.begin(), Selection.end(),
			[&](const auto& Id)
			{
				return Contains(Snapshot.GetDocument(), Id);
			});
}

void TToolbarEditor::Select()
{
	auto* Root = Shell_.Get();
	if (!Root || Projecting_ || Root->SessionSerial_ != Session_ || !Ready_)
		return;
	const auto Selected = Tree_->GetSelectedNode();
	std::string Id = "";
	for (const auto& Entry : Entries_)
		if (Entry.Node.GetIdentity() == Selected.GetIdentity())
		{
			Id = Entry.Id;
			break;
		}
	if (Id.empty())
		return;
	const auto Self = TComponentRef<TToolbarEditor>(*this);
	TDesignerShell::TWork Work(*Root);
	if (!Root->RequestSelection(Id) && Self)
		Self.Get()->Sync();
}

void TToolbarEditor::Open(int ShowCommand)
{
	const auto Self = TComponentRef<TToolbarEditor>(*this);
	SetBorderStyle(TFormBorderStyle::ToolWindow);
	SetWindowOwner(TComponentRef<TForm>(*Shell_.Get()));
	SetPlacement(TFormPlacement::CenterOwner);
	SetUseOwnerCommands(true);
	for (auto Command : { TDesignerShell::TCommand::AddItem, TDesignerShell::TCommand::AddSeparator, TDesignerShell::TCommand::AddCheck,
			 TDesignerShell::TCommand::AddCheckGroup, TDesignerShell::TCommand::AddDropDown, TDesignerShell::TCommand::OpenContextMenu,
			 TDesignerShell::TCommand::MoveUp, TDesignerShell::TCommand::MoveDown, TDesignerShell::TCommand::Delete })
	{
		if (Command == TDesignerShell::TCommand::MoveUp || Command == TDesignerShell::TCommand::Delete)
			Toolbar_->AddItem(TToolBarButtonStyle::Separator);
		for (const auto& Binding : Shell_.Get()->CommandBindings_)
			if (Binding.Command == Command)
			{
				auto& Item = Toolbar_->AddItem(TToolBarButtonStyle::Push);
				Item.Name = Binding.Action.Get()->GetName();
				Item.SetAction(Binding.Action);
				break;
			}
	}
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& Form) noexcept
		{
			auto& E = static_cast<TToolbarEditor&>(Form);
			if (E.Ready_ || E.Projecting_)
				return;
			if (E.Shell_)
				E.Shell_.Get()->DeferredProjection(TDeferredFailureSource::EditorPreview,
					[&]
					{
						E.Sync();
					});
		},
		TDesignerShell::DeferredRecoveryMessage);
	Visible = false;
	Realize();
	if (!Self)
		return;
	if (!SetWindowSubclass(GetHandle(), Message, 0xDC80, reinterpret_cast<DWORD_PTR>(Native_.get())))
		throw std::system_error(GetLastError(), std::system_category(), "Toolbar Editor lifecycle association");
	Sync(Detail::TProjectionContext::Throwing);
	if (!Self)
		return;
	Detail::SizeEditorForCommands(*this, *Toolbar_);
	if (!Self)
		return;
	Detail::PlaceEditorInOwnerWorkArea(*this);
	if (!Self)
		return;
	Show(ShowCommand);
	if (ShowCommand != SW_HIDE && !(GetWindowLongPtrW(GetHandle(), GWL_EXSTYLE) & WS_EX_NOACTIVATE))
		SetActiveWindow(GetHandle());
}

LRESULT CALLBACK TToolbarEditor::Message(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
{
	const auto State = reinterpret_cast<TNativeState*>(Data)->shared_from_this();
	auto* Editor = State->Self.Get();
	if (!Editor)
	{
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Message, Id);
		return DefSubclassProc(Window, M, W, L);
	}
	const auto Root = Editor->Shell_;
	try
	{
		TDispatchScope Scope(Editor->GetContext());
		if (M == WM_CLOSE)
		{
			Editor->Close();
			return 0;
		}
		if (M == WM_DESTROY && Root)
			Root.Get()->ToolbarEditorClosed(Editor->GetIdentity());
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Message, Id);
		return DefSubclassProc(Window, M, W, L);
	}
	catch (...)
	{
		if (Root)
		{
			auto* Live = Root.Get();
			if (!Live->ModelError_)
				Live->ModelError_ = std::current_exception();
			if (Live->GetHandle())
				PostMessageW(Live->GetHandle(), ModelErrorMessage, 0, 0);
		}
		return 0;
	}
}

TLoadedForm TToolbarEditor::PreparePreview(const TFormDocument& Original)
{
	const auto Plan = PrepareDesignerPreview(Original, Shell_.Get()->Catalog_, Shell_.Get()->FormComponents_);
	const auto& Document = Plan.Document;
	const auto& Catalog = Plan.Components->GetCatalog();
	const auto& Entry = PreviewEntry(Plan.Entries, BarId_);
	if (Entry.Kind != TPreviewKind::Actual)
		throw std::invalid_argument(Entry.Reason);
	const auto& Root = Node(Document, Document.GetData().Root);
	TFormDocument Candidate;
	Candidate.GetData().Root = Root.Id;
	auto Form = Root;
	Form.Components.clear();
	Form.Events.clear();
	std::erase_if(Form.Properties,
		[](const auto& P)
		{
			return P.Name == "MainMenu" || P.Name == "ContextMenu";
		});
	std::vector<std::string> Roots(0);
	Roots.push_back(BarId_);
	const auto Include = [&](const std::string& Id)
	{
		std::string Top = Id;
		for (;;)
		{
			const auto Ancestor = std::find_if(Document.GetData().Nodes.begin(), Document.GetData().Nodes.end(),
				[&](const auto& N)
				{
					return std::find(N.Components.begin(), N.Components.end(), Top) != N.Components.end();
				});
			if (Ancestor == Document.GetData().Nodes.end() || Ancestor->Id == Root.Id)
				break;
			Top = Ancestor->Id;
		}
		if (std::find(Roots.begin(), Roots.end(), Top) == Roots.end())
			Roots.push_back(Top);
	};
	const auto IncludeReferences = [&](const TFormNode& N)
	{
		const auto& Type = Detail::RequireEditingClass(Catalog, N, "read component metadata");
		for (const auto* P : Type.GetEffectiveProperties())
			if (P->GetRole() == TPropertyRole::PersistentValue && P->GetKind() == TValueKind::ComponentReference)
			{
				const auto R = std::get<TDocumentReference>(Value(N, Type, P->GetName()));
				if (R.Id)
					Include(*R.Id);
			}
	};
	IncludeReferences(Form);
	std::vector<std::string> Included(0);
	const auto Add = [&](auto&& Visit, const std::string& Id) -> void
	{
		if (std::find(Included.begin(), Included.end(), Id) != Included.end())
			return;
		Included.push_back(Id);
		auto N = Node(Document, Id);
		N.Events.clear();
		if (N.Id == BarId_)
		{
			N.Parent = TDocumentReference(Root.Id);
			N.HasParent = true;
			for (auto& P : N.Properties)
				if (P.Name == "Align")
					P.Value = std::int64_t{ 0 };
		}
		if (N.Parent.Id && *N.Parent.Id != Root.Id)
			Include(*N.Parent.Id);
		// Preview attachments are inert; retain the complete declared reference closure.
		IncludeReferences(N);
		const auto Children = N.Components;
		Candidate.GetData().Nodes.push_back(std::move(N));
		for (const auto& C : Children)
			Visit(Visit, C);
	};
	Candidate.GetData().Nodes.push_back(std::move(Form));
	for (std::size_t I = 0; I < Roots.size(); ++I)
	{
		const auto Id = Roots[I];
		Add(Add, Id);
	}
	Candidate.GetData().Nodes.front().Components = Roots;
	Candidate.GetData().ZOrder.emplace_back(Root.Id);
	auto& RootOrder = Candidate.GetData().ZOrder.back().Children;
	RootOrder.emplace_back(BarId_);
	for (const auto& N : Candidate.GetData().Nodes)
		if (N.Id != BarId_ && N.Parent.Id == Root.Id)
			RootOrder.emplace_back(N.Id);
	for (const auto& Order : Document.GetData().ZOrder)
		if (Order.Container != Root.Id && std::find(Included.begin(), Included.end(), Order.Container) != Included.end())
		{
			auto& Copy = Candidate.GetData().ZOrder.emplace_back(Order.Container);
			for (const auto& Id : Order.Children)
				if (std::find(Included.begin(), Included.end(), Id) != Included.end() && Node(Candidate, Id).Parent.Id == Order.Container)
					Copy.Children.emplace_back(Id);
		}
	TFormLoadOptions Options;
	Options.Limits = Dcl::Detail::AuthoringLimits;
	Options.Mode = TConstructionMode::Design();
	Options.Components = Plan.Components;
	const TDesignerPreviewFactoryScope Factory(Plan.Components);
	auto Graph = LoadForm(GetContext(), Candidate, Options);
	const auto Bar = Graph.GetReference<TToolBar>(BarId_);
	auto Geometry = std::get<TChildGeometry>(Bar.Get()->GetGeometry());
	Geometry.Position = { 0, 0 };
	Geometry.Width = PixelsToLogical(TPixelSize{ PreviewPanel_->GetNativeBounds()->Width, 0 }, *PreviewPanel_->GetWindowDpi()).Width;
	Bar.Get()->SetAlign(TAlign::None);
	Bar.Get()->SetGeometry(Geometry);
	Bar.Get()->SetVisible(false);
	Bar.Get()->SetParent(PreviewPanel_);
	Bar.Get()->Realize();
	if (!SetWindowSubclass(Bar.Get()->GetHandle(), PreviewMessage, 0xDC81, reinterpret_cast<DWORD_PTR>(Native_.get())))
		throw std::system_error(GetLastError(), std::system_category(), "Toolbar preview association");
	return Graph;
}

void TToolbarEditor::SelectPreview(TComponentRef<TToolBarButton> Item)
{
	auto* Root = Shell_.Get();
	if (!Root || Projecting_ || !Ready_ || Root->SessionSerial_ != Session_ || !PreviewGraph_)
		return;
	std::string Id = "";
	for (const auto& N : PreviewGraph_.GetSource().GetData().Nodes)
		if (N.Class == "TToolBarButton" && PreviewGraph_.GetReference<TToolBarButton>(N.Id).GetIdentity() == Item.GetIdentity())
		{
			Id = N.Id;
			break;
		}
	if (Id.empty())
		return;
	const auto Self = TComponentRef<TToolbarEditor>(*this);
	TDesignerShell::TWork Work(*Root);
	if (!Root->RequestSelection(Id) && Self)
		Self.Get()->Sync();
}

LRESULT CALLBACK TToolbarEditor::PreviewMessage(HWND W, UINT M, WPARAM P, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
{
	const auto State = reinterpret_cast<TNativeState*>(Data)->shared_from_this();
	const auto Ref = State->Self;
	try
	{
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(W, PreviewMessage, Id);
		if (M == WM_LBUTTONDOWN && Ref && Ref.Get()->Ready_ && Ref.Get()->PreviewGraph_)
		{
			TDispatchScope Dispatch(Ref.Get()->GetContext());
			auto* E = Ref.Get();
			const auto Generation = E->Generation_;
			const auto Bar = E->PreviewGraph_.GetReference<TToolBar>(E->BarId_);
			const POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			if (Bar && Bar.Get()->GetHandle() == W)
				for (std::size_t I = 0; I < Bar.Get()->GetItemCount(); ++I)
				{
					const auto R = Dcl::Detail::PixelBoundsToRect(Bar.Get()->GetItemRect(I).value());
					if (!Ref || Ref.Get()->Generation_ != Generation)
						return 0;
					if (PtInRect(&R, Point))
					{
						E->SelectPreview(TComponentRef<TToolBarButton>(Bar.Get()->GetItem(I)));
						return 0;
					}
				}
			return 0;
		}
		return DefSubclassProc(W, M, P, L);
	}
	catch (...)
	{
		if (Ref && Ref.Get()->Shell_)
		{
			auto* S = Ref.Get()->Shell_.Get();
			if (!S->ModelError_)
				S->ModelError_ = std::current_exception();
			if (S->GetHandle())
				PostMessageW(S->GetHandle(), ModelErrorMessage, 0, 0);
		}
		return 0;
	}
}

void TToolbarEditor::Sync()
{
	Sync(Detail::TProjectionContext::Reporting);
}

void TToolbarEditor::Sync(Detail::TProjectionContext Context)
{
	Detail::TProjectionFailureScope FailureScope(TDeferredFailureSource::EditorPreview);
	auto* Root = Shell_.Get();
	if (!Root || Root->SessionSerial_ != Session_)
		return;
	TDispatchScope Scope(GetContext());
	const auto Self = TComponentRef<TToolbarEditor>(*this);
	const auto Generation = ++Generation_;
	TDocumentSnapshot Snapshot;
	const auto Current = [&]
	{
		return Self && Shell_ && Shell_.Get()->SessionSerial_ == Session_ && Generation_ == Generation && Snapshot &&
			&Shell_.Get()->Session_->GetSnapshot().GetDocument() == &Snapshot.GetDocument();
	};

	struct TProjection
	{
		TComponentRef<TToolbarEditor> Editor;
		bool Previous;

		~TProjection()
		{
			if (Editor)
				Editor.Get()->Projecting_ = Previous;
		}
	} Projection{ Self, Projecting_ };

	Projecting_ = true;
	Ready_ = false;
	const auto TreeView = Detail::TDeferredAccess::Capture(*Tree_, TDeferredFailureSource::EditorPreview);
	const auto CommandView = Detail::TDeferredAccess::Capture(*Toolbar_, TDeferredFailureSource::EditorPreview);
	try
	{
		Snapshot = Root->Session_->GetSnapshot();
		if (ViewFailed_)
		{
			Tree_->ReleaseHandle();
			Toolbar_->ReleaseHandle();
			while (Tree_->GetRootCount())
				Tree_->EraseNode(Tree_->GetRoot(Tree_->GetRootCount() - 1));
			ViewFailed_ = false;
		}
		for (auto& Entry : Entries_)
			if (Entry.Node)
				Entry.Expanded = Entry.Node.Get()->GetExpanded();
		auto Candidate = PreparePreview(Snapshot.GetDocument());
		const auto Selection = std::vector<std::string>(Root->Session_->GetSelection().begin(), Root->Session_->GetSelection().end());

		struct TRow
		{
			std::string Id = "", ParentId = "";
			std::wstring Label = L"";
			std::size_t Image, Position;
		};

		std::vector<TRow> Plan(0);
		const auto Add = [&](auto&& Visit, const std::string& Id, const std::string& ParentId, std::size_t Position) -> void
		{
			const auto& N = Node(Snapshot.GetDocument(), Id);
			const auto& Class = Root->ComponentCatalog_.RequireNodeEntry(N, "read component presentation");
			std::wstring Label = Wide(N.Name);
			std::size_t Image = Class.ImageIndex;
			if (N.Class == "TToolBarButton")
			{
				const auto Kind = static_cast<TToolBarButtonStyle>(std::get<std::int64_t>(Value(N, *Class.Type, "Style")));
				auto Caption = std::get<std::string>(Value(N, *Class.Type, "Caption"));
				const auto Action = std::get<TDocumentReference>(Value(N, *Class.Type, "Action"));
				if (Action.Id)
				{
					const auto& A = Node(Snapshot.GetDocument(), *Action.Id);
					Caption = A.Opaque
						? "[unavailable action: " + A.Name + "]"
						: std::get<std::string>(Value(A, Detail::RequireEditingClass(Root->Catalog_, A, "read component metadata"), "Caption"));
				}
				Label += L" : " +
					(Kind == TToolBarButtonStyle::Separator ? std::wstring(L"(separator)")
							: Caption.empty()               ? std::wstring(L"(empty caption)")
															: Wide(Caption));
				Image = Root->ComponentCatalog_.Find("TToolBarButton").ImageIndex;
			}
			Plan.push_back({ Id, ParentId, std::move(Label), Image, Position });
			for (std::size_t I = 0; I < N.Components.size(); ++I)
				Visit(Visit, N.Components[I], Id, I);
		};
		Add(Add, BarId_, "", 0);
		SetCaption(L"Toolbar Editor - " + Wide(Node(Snapshot.GetDocument(), BarId_).Name));
		if (!Current())
			return;
		TBrowserBatch Batch(*Tree_);
		std::vector<TEntry> Retired(0);
		for (const auto& Entry : Entries_)
			if (std::none_of(Plan.begin(), Plan.end(),
					[&](const auto& R)
					{
						return R.Id == Entry.Id;
					}))
				Retired.push_back(Entry);
		for (const auto& Entry : Retired)
		{
			if (Entry.Node)
				Tree_->EraseNode(*Entry.Node.Get());
			if (!Current())
				return;
		}
		std::erase_if(Entries_,
			[&](const auto& E)
			{
				return std::none_of(Plan.begin(), Plan.end(),
					[&](const auto& R)
					{
						return R.Id == E.Id;
					});
			});
		for (const auto& Row : Plan)
		{
			auto At = std::find_if(Entries_.begin(), Entries_.end(),
				[&](const auto& E)
				{
					return E.Id == Row.Id;
				});
			TComponentRef<TTreeNode> ParentNode;
			if (!Row.ParentId.empty())
				for (const auto& E : Entries_)
					if (E.Id == Row.ParentId)
					{
						ParentNode = E.Node;
						break;
					}
			if (At == Entries_.end() || !At->Node)
			{
				auto& N = Tree_->AddNode(ParentNode, Row.Label);
				if (!Current())
					return;
				if (At == Entries_.end())
				{
					Entries_.push_back({ Row.Id, TComponentRef<TTreeNode>(N), true });
					At = Entries_.end() - 1;
				}
				else
					At->Node = TComponentRef<TTreeNode>(N);
				N.SetExpanded(At->Expanded);
				if (!Current())
					return;
			}
			const auto Ref = At->Node;
			Ref.Get()->SetText(Row.Label);
			if (!Current())
				return;
			Ref.Get()->SetImageIndex(Row.Image);
			if (!Current())
				return;
			Ref.Get()->SetSelectedImageIndex(Row.Image);
			if (!Current())
				return;
			Tree_->MoveNode(*Ref.Get(), ParentNode, Row.Position);
			if (!Current())
				return;
		}
		TComponentRef<TTreeNode> Selected;
		const bool Inside = !Selection.empty() &&
			std::all_of(Selection.begin(), Selection.end(),
				[&](const auto& Id)
				{
					return Contains(Snapshot.GetDocument(), Id);
				});
		if (Inside)
			for (const auto& E : Entries_)
				if (E.Id == Selection.back())
				{
					Selected = E.Node;
					break;
				}
		Tree_->SetSelectedNode(Selected);
		if (!Current())
			return;
		Batch.End();
		if (!Current())
			return;
		Tree_->Visible = true;
		Toolbar_->Visible = true;
		if (HandleAllocated())
		{
			Tree_->Realize();
			if (!Current())
				return;
			Toolbar_->Realize();
			if (!Current())
				return;
		}
		PreviewGraph_ = {};
		PreviewGraph_ = std::move(Candidate);
		PreviewGraph_.GetReference<TToolBar>(BarId_).Get()->SetVisible(true);
		if (!Current())
			return;
		Ready_ = true;
		Toolbar_->Rebuild();
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		if (Context == Detail::TProjectionContext::Throwing)
			throw;
		if (!Current())
			return;
		PreviewGraph_ = {};
		Ready_ = false;
		ViewFailed_ = true;
		Detail::TDeferredAccess::Retire(TreeView);
		Detail::TDeferredAccess::Retire(CommandView);
		Detail::TFormAccess::ReportDeferred(*this, Error, Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
	}
}

std::string TDesignerShell::ContainingToolbar(std::string_view Id) const
{
	return ToolbarForNode(Session_->GetSnapshot().GetDocument(), Id);
}

void TDesignerShell::OpenToolbarEditor(std::string_view Id)
{
	if (ClosingToolbarEditors_ || GetDialogActive() || QuestionPhase_ != TQuestionPhase::Idle || !AcceptPendingProperty())
		return;
	const auto Main = ContainingToolbar(Id);
	if (Main.empty())
		return;
	if (!HasActualPreview(Main))
		throw std::invalid_argument(PreviewEntry(PreviewEntries_, Main).Reason);
	CancelGesture();
	CancelArmed();
	for (const auto& Editor : ToolbarEditors_)
		if (Editor->Session_ == SessionSerial_ && Editor->BarId_ == Main)
		{
			Editor->Sync();
			if (Editor->HandleAllocated())
			{
				Editor->Show(ToolbarEditorShow_);
				if (ToolbarEditorShow_ != SW_HIDE && !(GetWindowLongPtrW(Editor->GetHandle(), GWL_EXSTYLE) & WS_EX_NOACTIVATE))
					SetActiveWindow(Editor->GetHandle());
			}
			return;
		}
	Dcl::Detail::ReserveAppendCapacity(ToolbarEditors_);
	auto Editor = MakeComponent<TToolbarEditor>(TConstructionContext(GetContext()), *this, SessionSerial_, Main);
	const TComponentRef<TToolbarEditor> Self(*Editor);
	ToolbarEditors_.push_back(std::move(Editor));
	try
	{
		Self.Get()->Open(ToolbarEditorShow_);
	}
	catch (...)
	{
		ToolbarEditorClosed(Self.GetIdentity());
		throw;
	}
}

void TDesignerShell::ToolbarEditorClosed(TComponentId Id)
{
	std::erase_if(ToolbarEditors_,
		[&](const auto& Editor)
		{
			return Editor->GetIdentity() == Id;
		});
}

void TDesignerShell::CloseToolbarEditors()
{
	if (ToolbarEditors_.empty())
		return;
	ClosingToolbarEditors_ = true;
	while (!ToolbarEditors_.empty())
		ToolbarEditors_.pop_back();
	ClosingToolbarEditors_ = false;
}

void TDesignerShell::SyncToolbarEditors()
{
	if (ToolbarEditors_.empty())
		return;
	std::vector<TComponentRef<TToolbarEditor>> Snapshot(0);
	Snapshot.reserve(ToolbarEditors_.size());
	for (const auto& Editor : ToolbarEditors_)
		Snapshot.emplace_back(*Editor);
	const auto Current = Session_->GetSnapshot();
	for (const auto& Ref : Snapshot)
		if (auto* Editor = Ref.Get())
		{
			const bool Exists = std::any_of(Current.GetDocument().GetData().Nodes.begin(), Current.GetDocument().GetData().Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == Editor->BarId_ && N.Class == "TToolBar";
				});
			if (Editor->Session_ != SessionSerial_ || !Exists)
			{
				ToolbarEditorClosed(Ref.GetIdentity());
				continue;
			}
			Editor->Sync();
		}
}

void TToolbarEditor::ResizePreview(TPixelSize S)
{
	if (!PreviewGraph_ || Projecting_ || !Ready_)
		return;
	const auto Bar = PreviewGraph_.GetReference<TToolBar>(BarId_);
	auto Geometry = std::get<TChildGeometry>(Bar.Get()->GetGeometry());
	Geometry.Position = { 0, 0 };
	Geometry.Width = PixelsToLogical(S, *PreviewPanel_->GetWindowDpi()).Width;
	Bar.Get()->SetGeometry(Geometry);
}
