struct TMenuEditor::TNativeState : std::enable_shared_from_this<TNativeState>
{
	TComponentRef<TMenuEditor> Self;

	explicit TNativeState(TMenuEditor& Editor)
		: Self(Editor)
	{
	}
};

TMenuEditor::TMenuEditor(TConstructionKey Key, TDesignerShell& Shell, std::uint64_t Session, std::string MainMenu)
	: TForm(Key)
	, Shell_(Shell)
	, Session_(Session)
	, MenuRoot_(std::move(MainMenu))
	, Native_(std::make_shared<TNativeState>(*this))
{
	Name = "MenuEditor";
	SetGeometry(TFormGeometry{ { 0, 0 }, { 760, 420 } });
	SetMinWidth(420);
	SetMinHeight(260);
	Toolbar_ = &Create<Detail::TCommandEditorToolBar>();
	Toolbar_->Name = "MenuTools";
	Toolbar_->Parent = this;
	Toolbar_->SetGeometry(TChildGeometry{ { 0, 0 }, 760, 34 });
	Toolbar_->Align = TAlign::Top;
	Toolbar_->SetShowCaptions(true);
	Toolbar_->SetImages(TComponentRef<TImageList>(*Shell.CommandImages_));
	const auto Self = TComponentRef<TMenuEditor>(*this);
	Toolbar_->SetActionAvailability(
		[Self](const TAction&)
		{
			return Self && Self.Get()->Eligible();
		});
	Tree_ = &Create<TTreeView>();
	Tree_->ReadOnly = true;
	Tree_->Name = "MenuTree";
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

TMenuEditor::~TMenuEditor() noexcept = default;

bool TMenuEditor::Contains(const TFormDocument& Document, std::string_view Id) const
{
	if (MenuRootForNode(Document, Id) == MenuRoot_)
		return true;
	return Node(Document, MenuRoot_).Class == "TRibbon" &&
		std::ranges::any_of(Entries_,
			[&](const auto& E)
			{
				return E.Id == Id;
			});
}

bool TMenuEditor::Eligible() const
{
	auto* Root = Shell_.Get();
	if (!Root || Root->SessionSerial_ != Session_ || Root->ClosingMenuEditors_ || !Ready_ || !HandleAllocated())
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

void TMenuEditor::Select()
{
	auto* Root = Shell_.Get();
	if (!Root || Projecting_ || Root->SessionSerial_ != Session_ || !Ready_)
		return;
	const auto Selected = Tree_->GetSelectedNode();
	std::string Id;
	for (const auto& Entry : Entries_)
		if (Entry.Node.GetIdentity() == Selected.GetIdentity())
		{
			Id = Entry.Id;
			break;
		}
	if (Id.empty())
		return;
	const auto Self = TComponentRef<TMenuEditor>(*this);
	TDesignerShell::TWork Work(*Root);
	if (!Root->RequestSelection(Id) && Self)
		Self.Get()->Sync();
}

void TMenuEditor::Open(int ShowCommand)
{
	const auto Self = TComponentRef<TMenuEditor>(*this);
	SetBorderStyle(TFormBorderStyle::ToolWindow);
	SetWindowOwner(TComponentRef<TForm>(*Shell_.Get()));
	SetPlacement(TFormPlacement::CenterOwner);
	SetUseOwnerCommands(true);
	using CommandType = TDesignerShell::TCommand;
	const bool ActionBands = Node(Shell_.Get()->Session_->GetSnapshot().GetDocument(), MenuRoot_).Class == "TActionManager";
	std::vector<CommandType> Commands;
	const bool Ribbon = Node(Shell_.Get()->Session_->GetSnapshot().GetDocument(), MenuRoot_).Class == "TRibbon";
	if (Ribbon)
		Commands = { CommandType::AddPage, CommandType::AddRibbonGroup, CommandType::AddItem, CommandType::MovePageLeft, CommandType::MovePageRight };
	else if (ActionBands)
		Commands = { CommandType::AddAction, CommandType::AddItem };
	else
		Commands = { CommandType::AddItem, CommandType::AddSeparator, CommandType::AddSubmenu };
	Commands.insert(Commands.end(), { CommandType::MoveUp, CommandType::MoveDown, CommandType::Delete });
	for (auto Command : Commands)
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
			auto& E = static_cast<TMenuEditor&>(Form);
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
	if (!SetWindowSubclass(GetHandle(), Message, 0xDC7F, reinterpret_cast<DWORD_PTR>(Native_.get())))
		throw std::system_error(GetLastError(), std::system_category(), "Menu Editor lifecycle association");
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

LRESULT CALLBACK TMenuEditor::Message(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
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
			Root.Get()->MenuEditorClosed(Editor->GetIdentity());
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

void TMenuEditor::Sync()
{
	Sync(Detail::TProjectionContext::Reporting);
}

void TMenuEditor::Sync(Detail::TProjectionContext Context)
{
	Detail::TProjectionFailureScope FailureScope(TDeferredFailureSource::EditorPreview);
	auto* Root = Shell_.Get();
	if (!Root || Root->SessionSerial_ != Session_)
		return;
	TDispatchScope Scope(GetContext());
	const auto Self = TComponentRef<TMenuEditor>(*this);
	const auto Generation = ++Generation_;
	TDocumentSnapshot Snapshot;
	const auto Current = [&]
	{
		return Self && Shell_ && Shell_.Get()->SessionSerial_ == Session_ && Generation_ == Generation && Snapshot &&
			&Shell_.Get()->Session_->GetSnapshot().GetDocument() == &Snapshot.GetDocument();
	};

	struct TProjection
	{
		TComponentRef<TMenuEditor> Editor;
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
		const auto Selection = std::vector<std::string>(Root->Session_->GetSelection().begin(), Root->Session_->GetSelection().end());

		struct TRow
		{
			std::string Id, ParentId;
			std::wstring Label;
			std::size_t Image, Position;
		};

		std::vector<TRow> Plan(0);
		const auto Add = [&](auto&& Visit, const std::string& Id, const std::string& ParentId, std::size_t Position) -> void
		{
			const auto& N = Node(Snapshot.GetDocument(), Id);
			const auto& Class = Root->ComponentCatalog_.RequireNodeEntry(N, "read component presentation");
			std::wstring Label = Wide(N.Name);
			std::size_t Image = Class.ImageIndex;
			if (N.Class == "TMenuItem")
			{
				const auto Kind = static_cast<TMenuItemKind>(std::get<std::int64_t>(Value(N, *Class.Type, "Kind")));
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
					(Kind == TMenuItemKind::Separator ? std::wstring(L"(separator)")
							: Caption.empty()         ? std::wstring(L"(empty caption)")
													  : Wide(Caption));
				if (std::get<bool>(Value(N, *Class.Type, "Default")))
					Label += L" (default)";
				Image = MenuKindImage(Root->ComponentCatalog_, Kind);
			}
			if (N.Class == "TActionClientItem")
			{
				auto Caption = std::get<std::string>(Value(N, *Class.Type, "Caption"));
				const auto Action = std::get<TDocumentReference>(Value(N, *Class.Type, "Action"));
				if (Caption.empty() && Action.Id)
				{
					const auto& Target = Node(Snapshot.GetDocument(), *Action.Id);
					Caption = Target.Opaque ? Target.Name : std::get<std::string>(Value(Target, TAction::StaticClass(), "Caption"));
				}
				if (!Caption.empty())
					Label += L" — " + Wide(Caption);
			}
			if (N.Class == "TRibbonPage" || N.Class == "TRibbonGroup")
				Label += L" — " + Wide(std::get<std::string>(Value(N, *Class.Type, "Caption")));
			Plan.push_back({ Id, ParentId, std::move(Label), Image, Position });
			if (N.Class == "TRibbon" || N.Class == "TRibbonPage")
			{
				const auto& Orders = Snapshot.GetDocument().GetData().ZOrder;
				const auto Order = std::ranges::find(Orders, Id, &TFormZOrder::Container);
				if (Order != Orders.end())
				{
					for (std::size_t I = 0; I < Order->Children.size(); ++I)
						Visit(Visit, Order->Children[I], Id, I);
				}
			}
			else
			{
				for (std::size_t I = 0; I < N.Components.size(); ++I)
					Visit(Visit, N.Components[I], Id, I);
			}
			// The linked action bar follows the node's own children.
			if (N.Class == "TRibbonGroup" || N.Class == "TRibbonApplicationMenuBar" || N.Class == "TRibbonQuickAccessToolbar")
			{
				const auto Bar = std::get<TDocumentReference>(Value(N, *Class.Type, "ActionBar"));
				if (Bar.Id &&
					std::ranges::none_of(Plan,
						[&](const auto& Row)
						{
							return Row.Id == *Bar.Id;
						}))
					Visit(Visit, *Bar.Id, Id, N.Components.size());
			}
		};
		Add(Add, MenuRoot_, "", 0);
		const auto& EditorRoot = Node(Snapshot.GetDocument(), MenuRoot_);
		SetCaption((EditorRoot.Class == "TRibbon"                 ? L"Ribbon Structure - "
						   : EditorRoot.Class == "TActionManager" ? L"Action Bands Editor - "
																  : L"Menu Editor - ") +
			Wide(EditorRoot.Name));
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
		Ready_ = false;
		ViewFailed_ = true;
		Detail::TDeferredAccess::Retire(TreeView);
		Detail::TDeferredAccess::Retire(CommandView);
		Detail::TFormAccess::ReportDeferred(*this, Error, Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
	}
}

std::string TDesignerShell::ContainingMenu(std::string_view Id) const
{
	return MenuRootForNode(Session_->GetSnapshot().GetDocument(), Id);
}

std::string TDesignerShell::ResolveContextMenu(std::string_view Id) const
{
	const auto& Document = Session_->GetSnapshot().GetDocument();
	const auto Menu = ContainingMenu(Id);
	if (!Menu.empty())
		return Node(Document, Menu).Class == "TContextMenu" ? Menu : std::string("");
	const auto& N = Node(Document, Id);
	if (N.Opaque)
		return {};
	const auto& Type = Detail::RequireEditingClass(Catalog_, N, "resolve popup menu");
	if (Type.IsA(TControl::StaticIdentity()))
		return EffectiveControlPopup(Document, Catalog_, N).Menu;
	const auto Field = N.Class == "TToolBarButton" ? "DropDownMenu" : "ContextMenu";
	if (!Type.FindProperty(Field))
		return {};
	const auto Ref = std::get<TDocumentReference>(Value(N, Type, Field));
	return Ref.Id ? *Ref.Id : std::string{};
}

TComponentRef<TMenuItem> TDesignerShell::SelectedPopupItem(std::string_view Popup) const
{
	const auto Selection = Session_->GetSelection();
	if (Selection.empty() || !Preview_)
		return {};
	const auto& Document = Session_->GetSnapshot().GetDocument();
	const auto& N = Node(Document, Selection.back());
	if (N.Class != "TMenuItem" || !HasActualPreview(N.Id) || MenuRootForNode(Document, N.Id) != Popup)
		return {};
	return Preview_.GetReference<TMenuItem>(N.Id);
}

void TDesignerShell::OpenContextMenu(std::string_view Id)
{
	if (!AcceptPendingProperty())
		return;
	const auto Popup = ResolveContextMenu(Id);
	if (Popup.empty() || !Preview_ || !Canvas_->IsViewActive())
		return;
	if (ContainingMenu(Id) != Popup && !RequestSelection(Popup))
		return;
	OpenMenuEditor(Popup);
	CheckLive();
	if (Node(Session_->GetSnapshot().GetDocument(), Popup).Class == "TPopupActionBar")
		return;
	const auto Ref = Preview_.GetReference<TContextMenu>(Popup);
	RECT View{};
	if (!GetClientRect(Canvas_->GetHandle(), &View))
		throw std::system_error(GetLastError(), std::system_category(), "Popup preview viewport");
	const auto Point = Canvas_->SurfacePixelsToLogical({ View.left, View.top });
	Canvas_->OpenContextMenu(Ref, Point, SelectedPopupItem(Popup));
}

void TDesignerShell::OpenMenuEditor(std::string_view Id)
{
	if (ClosingMenuEditors_ || GetDialogActive() || QuestionPhase_ != TQuestionPhase::Idle || !AcceptPendingProperty())
		return;
	const auto Main = ContainingMenu(Id);
	if (Main.empty())
		return;
	if (!HasActualPreview(Main))
		throw std::invalid_argument(PreviewEntry(PreviewEntries_, Main).Reason);
	CancelGesture();
	CancelArmed();
	for (const auto& Editor : MenuEditors_)
		if (Editor->Session_ == SessionSerial_ && Editor->MenuRoot_ == Main)
		{
			Editor->Sync();
			if (Editor->HandleAllocated())
			{
				Editor->Show(MenuEditorShow_);
				if (MenuEditorShow_ != SW_HIDE && !(GetWindowLongPtrW(Editor->GetHandle(), GWL_EXSTYLE) & WS_EX_NOACTIVATE))
					SetActiveWindow(Editor->GetHandle());
			}
			return;
		}
	Dcl::Detail::ReserveAppendCapacity(MenuEditors_);
	auto Editor = MakeComponent<TMenuEditor>(TConstructionContext(GetContext()), *this, SessionSerial_, Main);
	const TComponentRef<TMenuEditor> Self(*Editor);
	MenuEditors_.push_back(std::move(Editor));
	try
	{
		Self.Get()->Open(MenuEditorShow_);
	}
	catch (...)
	{
		MenuEditorClosed(Self.GetIdentity());
		throw;
	}
}

void TDesignerShell::MenuEditorClosed(TComponentId Id)
{
	std::erase_if(MenuEditors_,
		[&](const auto& Editor)
		{
			return Editor->GetIdentity() == Id;
		});
}

void TDesignerShell::CloseMenuEditors()
{
	if (MenuEditors_.empty())
		return;
	ClosingMenuEditors_ = true;
	while (!MenuEditors_.empty())
		MenuEditors_.pop_back();
	ClosingMenuEditors_ = false;
}

void TDesignerShell::SyncMenuEditors()
{
	if (MenuEditors_.empty())
		return;
	std::vector<TComponentRef<TMenuEditor>> Snapshot(0);
	Snapshot.reserve(MenuEditors_.size());
	for (const auto& Editor : MenuEditors_)
		Snapshot.emplace_back(*Editor);
	const auto Current = Session_->GetSnapshot();
	for (const auto& Ref : Snapshot)
		if (auto* Editor = Ref.Get())
		{
			const bool Exists = std::any_of(Current.GetDocument().GetData().Nodes.begin(), Current.GetDocument().GetData().Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == Editor->MenuRoot_ &&
						(N.Class == "TRibbon" || N.Class == "TMainMenu" || N.Class == "TContextMenu" || N.Class == "TActionManager");
				});
			if (Editor->Session_ != SessionSerial_ || !Exists)
			{
				MenuEditorClosed(Ref.GetIdentity());
				continue;
			}
			Editor->Sync();
		}
}

void TDesignerShell::ActivateBrowserMenu()
{
	const auto Ref = Components_->GetActivatedNode();
	std::string Id;
	for (const auto& Entry : BrowserEntries_)
		if (Entry.Node.GetIdentity() == Ref.GetIdentity())
		{
			Id = Entry.Id;
			break;
		}
	if (Id.empty() || Busy_ || NativeAdornmentWork_ || GetDialogActive())
		return;
	Attempt();
	TWork Work(*this);
	if (RequestSelection(Id))
	{
		if (Node(Session_->GetSnapshot().GetDocument(), Id).Class == "TImageList")
			QueueImageEditor(Id);
		else if (!ContainingToolbar(Id).empty())
			OpenToolbarEditor(Id);
		else if (!ResolveContextMenu(Id).empty())
			OpenContextMenu(Id);
		else
			OpenMenuEditor(Id);
	}
}

void TDesignerShell::ActivateTrayMenu()
{
	const auto Id = std::string(Tray_->GetActivatedKey());
	if (Id.empty() || Busy_ || NativeAdornmentWork_ || GetDialogActive())
		return;
	Attempt();
	TWork Work(*this);
	if (RequestSelection(Id))
	{
		if (Node(Session_->GetSnapshot().GetDocument(), Id).Class == "TImageList")
			QueueImageEditor(Id);
		else if (!ContainingToolbar(Id).empty())
			OpenToolbarEditor(Id);
		else if (!ResolveContextMenu(Id).empty())
			OpenContextMenu(Id);
		else
			OpenMenuEditor(Id);
	}
}
