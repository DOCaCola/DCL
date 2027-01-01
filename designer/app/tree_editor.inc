namespace
{
	constexpr UINT TreeEditorOpened = WM_APP + 0xDF6, TreeRefusalOpened = WM_APP + 0xDF7;
	constexpr UINT_PTR TreeEditorObserver = 0xDCF6;

	std::string TreeParentId(const TFormDocument& D, std::string_view Id)
	{
		const auto& N = Node(D, Id);
		const auto R = std::get<TDocumentReference>(Value(N, TTreeNode::StaticClass(), "ParentNode"));
		return R.Id ? *R.Id : "";
	}

	std::int64_t TreeIndexText(TTextEdit& Edit)
	{
		const auto Text = Utf8(Edit.GetEditText());
		std::int64_t Value = 0;
		const auto R = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
		if (R.ec != std::errc{} || R.ptr != Text.data() + Text.size() || Value < -1 || Value > INT_MAX)
			throw std::invalid_argument("An image index must be -1 or an integer in 0..2147483647.");
		return Value;
	}

	struct TTreeRefusalActor
	{
		TForm& Dialog;
		void (*Actor)(TForm&);
		std::exception_ptr Error;
	};

	LRESULT CALLBACK TreeRefusalMessage(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
	{
		auto& State = *reinterpret_cast<TTreeRefusalActor*>(P);
		if (M == TreeRefusalOpened)
		{
			try
			{
				if (State.Actor)
					State.Actor(State.Dialog);
			}
			catch (...)
			{
				State.Error = std::current_exception();
				State.Dialog.FinishModal(TModalResult::Aborted);
			}
			return 0;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(W, TreeRefusalMessage, Id);
		return DefSubclassProc(W, M, A, B);
	}
}

TTreeItemsEditor::TTreeItemsEditor(TConstructionKey Key, TDesignerShell& Shell, std::string Tree)
	: TForm(Key)
	, Shell_(Shell)
	, Snapshot_(Shell.Session_->GetSnapshot())
	, Session_(Shell.SessionSerial_)
	, Target_(std::move(Tree))
	, OriginalSelection_(Shell.Session_->GetSelection().begin(), Shell.Session_->GetSelection().end())
	, ConfiguredChoices_(0)
	, Rows_(0)
{
	Draft_.emplace(Shell.Session_->BeginEdit("Edit Tree Items"));
	TargetView_ = Shell.Preview_.GetReference<TTreeView>(Target_);
	Source_ = TargetView_.Get()->GetImages();
	if (Source_)
	{
		SourceRevision_ = Detail::ImageRevision(*Source_.Get());
		SourceData_ = Source_.Get()->GetImages();
		SourceSize_ = Source_.Get()->GetSourceSize();
		SourceDisplaySize_ = Source_.Get()->GetDisplaySize();
		SourceDepth_ = Source_.Get()->GetColorDepth();
	}
	SetGeometry(TFormGeometry{ { 0, 0 }, { 900, 580 } });
	SetMinWidth(780);
	SetMinHeight(500);
	SetCaption(L"Tree Items Editor - " + Wide(Node(Snapshot_.GetDocument(), Target_).Name) + L".Items");
	Actions_ = &Create<TActionList>();
	Actions_->Name = "TreeCommands";
	SetActionList(TComponentRef<TActionList>(*Actions_));
	Tools_ = &Create<Detail::TCommandEditorToolBar>();
	Tools_->Name = "TreeTools";
	Tools_->Parent = this;
	Tools_->Align = TAlign::Top;
	Tools_->SetShowCaptions(true);
	Tree_ = &Create<TTreeView>();
	Tree_->ReadOnly = true;
	Tree_->CheckStyles = TargetView_.Get()->CheckStyles;
	Tree_->CheckBoxes = TargetView_.Get()->CheckBoxes;
	Tree_->ShowRoot = TargetView_.Get()->ShowRoot;
	Tree_->ShowLines = TargetView_.Get()->ShowLines;
	Tree_->ShowButtons = TargetView_.Get()->ShowButtons;
	Tree_->Name = "TreeDraft";
	Tree_->Parent = this;
	Tree_->ControlId = 0x730;
	if (Source_)
	{
		PreviewImages_ = &Create<TImageList>(SourceSize_, SourceDepth_, SourceDisplaySize_);
		Tree_->SetImages(TComponentRef<TImageList>(*PreviewImages_));
	}
	const std::array Captions{ L"Add Sibling", L"Add Child", L"Delete", L"Move Up", L"Move Down", L"Indent", L"Outdent", L"Retry View" };
	const std::array Names{ "AddSibling", "AddChild", "DeleteNode", "MoveNodeUp", "MoveNodeDown", "IndentNode", "OutdentNode", "RetryTreeView" };
	for (unsigned I = 0; I < Commands_.size(); ++I)
	{
		auto& A = Actions_->Add();
		A.Name = Names[I];
		A.Caption = Captions[I];
		A.Hint = Captions[I];
		A.ImageIndex = static_cast<int>(I);
		Commands_[I] = &A;
		A.GetOnExecute().BindRuntime(*this,
			[this, I](TComponent&)
			{
				Command(I);
			});
		Tools_->AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(A));
	}
	Name_ = &Create<TTextEdit>();
	Name_->Name = "NodeName";
	Name_->Parent = this;
	Name_->ControlId = 0x731;
	Name_->SetMaxLength(128);
	Text_ = &Create<TTextEdit>();
	Text_->Name = "NodeText";
	Text_->Parent = this;
	Text_->ControlId = 0x732;
	Text_->SetMaxLength(0);
	Expanded_ = &Create<TComboBox>();
	Expanded_->Name = "NodeExpanded";
	Expanded_->Parent = this;
	Expanded_->ControlId = 0x733;
	Image_ = &Create<TTextEdit>();
	Image_->Name = "NodeImage";
	Image_->Parent = this;
	Image_->ControlId = 0x734;
	Image_->SetMaxLength(11);
	SelectedImage_ = &Create<TTextEdit>();
	SelectedImage_->Name = "NodeSelectedImage";
	SelectedImage_->Parent = this;
	SelectedImage_->ControlId = 0x735;
	SelectedImage_->SetMaxLength(11);
	ChooseImage_ = &Create<TButton>();
	ChooseImage_->Name = "ChooseNodeImage";
	ChooseImage_->Parent = this;
	ChooseImage_->Caption = L"Choose…";
	ChooseSelectedImage_ = &Create<TButton>();
	ChooseSelectedImage_->Name = "ChooseNodeSelectedImage";
	ChooseSelectedImage_->Parent = this;
	ChooseSelectedImage_->Caption = L"Choose…";
	Configured_ = &Create<TComboBox>();
	Configured_->Name = "InitialSelection";
	Configured_->Parent = this;
	Configured_->ControlId = 0x736;
	const std::array<std::wstring_view, 2> States{ L"Collapsed", L"Expanded" };
	Expanded_->SetItems(States, 0);
	CheckState_ = &Create<TComboBox>();
	CheckState_->Name = "NodeCheckState";
	CheckState_->ControlId = 0x737;
	CheckState_->Parent = this;
	const std::array<std::wstring_view, 6> Checks{ L"None", L"Unchecked", L"Checked", L"Partial", L"Dimmed", L"Exclusion" };
	CheckState_->SetItems(Checks, 1);
	TextColor_ = &Create<TButton>();
	TextColor_->Name = "NodeTextColor";
	TextColor_->Parent = this;
	const std::array LabelText{ L"Name", L"Text", L"Configured expansion", L"Image index (-1 none)", L"Selected image (-1 none)",
		L"Configured initial selection", L"Check state", L"Text color" };
	for (unsigned I = 0; I < Labels_.size(); ++I)
	{
		Labels_[I] = &Create<TLabel>();
		Labels_[I]->Parent = this;
		Labels_[I]->Caption = LabelText[I];
	}
	Status_ = &Create<TLabel>();
	Status_->Name = "TreeStatus";
	Status_->Parent = this;
	Ok_ = &Create<TButton>();
	Ok_->Name = "TreeOK";
	Ok_->Parent = this;
	Ok_->Caption = L"OK";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Name = "TreeCancel";
	Cancel_->Parent = this;
	Cancel_->Caption = L"Cancel";
	Cancel_->ControlId = IDCANCEL;
	Tree_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Selected();
		});
	for (auto* Field : { Name_, Text_, Image_, SelectedImage_ })
	{
		Field->GetOnEditChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					FieldsChanged();
			});
		Field->GetOnCancel().BindRuntime(*this,
			[this](TComponent&)
			{
				FinishModal(TModalResult::Cancelled);
			});
		Field->GetOnAccept().BindRuntime(*this,
			[this](TComponent&)
			{
				Accept();
			});
	}
	CheckState_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				FieldsChanged();
		});
	TextColor_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			ChooseColor();
		});
	Tree_->GetOnCheckStateChanging().BindRuntime(*this,
		[this](TComponent&, const TTreeCheckChange&, bool& Allow)
		{
			Allow = Ready_ && FieldsValid_ && Current();
		});
	Tree_->GetOnCheckStateChanged().BindRuntime(*this,
		[this](TComponent&, const TTreeCheckChange& Change)
		{
			const auto Row = std::ranges::find_if(Rows_,
				[&](const auto& R)
				{
					return R.View.Get() == Change.Node.Get();
				});
			if (Row == Rows_.end())
				return;
			auto Candidate = Draft_->Fork();
			Candidate.SetProperties(Row->Id, std::array{ TFormProperty("CheckState", static_cast<std::int64_t>(Change.NewState)) });
			(void)Candidate.Validate();
			Draft_.emplace(std::move(Candidate));
			Populate();
		});
	Expanded_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				FieldsChanged();
		});
	Configured_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				ConfiguredChanged();
		});
	ChooseImage_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			ChooseImage(false);
		});
	ChooseSelectedImage_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			ChooseImage(true);
		});
	Ok_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			Accept();
		});
	Cancel_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			FinishModal(TModalResult::Cancelled);
		});
	if (!OriginalSelection_.empty() && Node(Snapshot_.GetDocument(), OriginalSelection_.back()).Class == "TTreeNode")
		Selection_ = OriginalSelection_.back();
}

bool TTreeItemsEditor::ContextCurrent()
{
	auto* S = Shell_.Get();
	if (Accepting_)
		return S != nullptr;
	bool Valid = S && S->Session_ && S->SessionSerial_ == Session_ && TargetView_ &&
		&S->Session_->GetSnapshot().GetDocument() == &Snapshot_.GetDocument() &&
		std::equal(S->Session_->GetSelection().begin(), S->Session_->GetSelection().end(), OriginalSelection_.begin(), OriginalSelection_.end());
	if (Valid)
		Valid = TargetView_.Get()->GetImages().GetIdentity() == Source_.GetIdentity();
	if (Valid && Source_.GetIdentity())
		Valid = Source_ && Detail::ImageRevision(*Source_.Get()) == SourceRevision_;
	return Valid;
}

bool TTreeItemsEditor::Current()
{
	const bool Valid = ContextCurrent();
	if (!Valid && Executing_)
		Abort();
	return Valid;
}

void TTreeItemsEditor::Abort()
{
	if (Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
}

void TTreeItemsEditor::Resize(TPixelSize ClientPixels)
{
	const auto Client = PixelsToLogical(ClientPixels, *GetWindowDpi());
	Detail::FrameworkCallback(
		[&]
		{
			const int W = static_cast<int>(Client.Width), H = static_cast<int>(Client.Height),
					  FieldTop = PixelsToLogical(TPixelSize{ 0, Tools_->GetNativeBounds()->Height }, *GetWindowDpi()).Height + 12;
			const int TreeWidth = std::max(200, W * 2 / 5), FieldLeft = TreeWidth + 28, FieldWidth = std::max(0, W - FieldLeft - 12);
			Tree_->SetGeometry(TChildGeometry{ { 12, FieldTop }, TreeWidth, std::max(0, H - FieldTop - 66) });
			const std::array<TWinControl*, 8> Fields{ Name_, Text_, Expanded_, Image_, SelectedImage_, Configured_, CheckState_, TextColor_ };
			const int RowHeight = std::clamp((H - FieldTop - 65) / 8, 44, 58);
			for (int I = 0; I < static_cast<int>(Fields.size()); ++I)
			{
				const int Top = FieldTop + I * RowHeight;
				Labels_[I]->SetGeometry(TChildGeometry{ { FieldLeft, Top }, FieldWidth, 18 });
				const bool HasChooser = Fields[I] == Image_ || Fields[I] == SelectedImage_;
				const auto Height =
					Detail::MeasuredHeightRule(*Fields[I]) == Detail::TMeasuredHeightKind::Exact ? std::optional<int>{} : std::optional<int>{ 24 };
				Fields[I]->SetGeometry(TChildGeometry{ { FieldLeft, Top + 18 }, HasChooser ? FieldWidth - 100 : FieldWidth, Height });
				if (HasChooser)
					(Fields[I] == Image_ ? ChooseImage_ : ChooseSelectedImage_)->SetGeometry(TChildGeometry{ { W - 102, Top + 18 }, 90, 24 });
			}
			Status_->SetGeometry(TChildGeometry{ { 12, H - 52 }, std::max(0, W - 224), 40 });
			Ok_->SetGeometry(TChildGeometry{ { W - 204, H - 40 }, 90, 28 });
			Cancel_->SetGeometry(TChildGeometry{ { W - 102, H - 40 }, 90, 28 });
		});
}

std::vector<std::string> TTreeItemsEditor::Siblings(const TFormDocument& D, std::string_view Parent) const
{
	const auto& Owned = Node(D, Target_).Components;
	std::unordered_map<std::string_view, const TFormNode*> Nodes;
	Nodes.reserve(D.GetData().Nodes.size());
	for (const auto& N : D.GetData().Nodes)
		Nodes.emplace(N.Id, &N);
	std::vector<std::pair<std::int64_t, std::string_view>> Matches;
	for (const auto& Id : Owned)
	{
		const auto& N = *Nodes.at(Id);
		const auto Link = std::get<TDocumentReference>(Value(N, TTreeNode::StaticClass(), "ParentNode"));
		if ((Link.Id ? std::string_view(*Link.Id) : std::string_view{}) == Parent)
			Matches.emplace_back(std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "NodeOrder")), N.Id);
	}
	std::ranges::stable_sort(Matches, {},
		[](const auto& Match)
		{
			return Match.first;
		});
	std::vector<std::string> Result;
	Result.reserve(Matches.size());
	for (const auto& [Order, Id] : Matches)
		Result.emplace_back(Id);
	return Result;
}

void TTreeItemsEditor::Place(TDocumentEdit& E, std::string_view Id, std::string_view Parent, std::size_t Position)
{
	const auto Old = TreeParentId(E.GetDocument(), Id);
	auto Previous = Siblings(E.GetDocument(), Old), Next = Siblings(E.GetDocument(), Parent);
	std::erase(Previous, std::string(Id));
	std::erase(Next, std::string(Id));
	Next.insert(Next.begin() + Position, std::string(Id));
	E.SetProperties(Id, std::array{ TFormProperty("ParentNode", Parent.empty() ? TDocumentReference{} : TDocumentReference(Parent)) });
	if (Old != Parent)
		for (std::size_t I = 0; I < Previous.size(); ++I)
			E.SetProperties(Previous[I], std::array{ TFormProperty("NodeOrder", static_cast<std::int64_t>(I)) });
	for (std::size_t I = 0; I < Next.size(); ++I)
		E.SetProperties(Next[I], std::array{ TFormProperty("NodeOrder", static_cast<std::int64_t>(I)) });
}

void TTreeItemsEditor::Project()
{
	try
	{
		ProjectCore();
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		Tree_->ReleaseHandle();
		Ready_ = false;
		Detail::TFormAccess::ReportDeferred(*this, Error, TDeferredFailureSource::EditorPreview);
		if (Shell_)
			Shell_.Get()->DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Status_->Caption = L"Tree view unavailable. Use Retry View.";
				});
		UpdateCommands();
	}
}

void TTreeItemsEditor::ProjectCore()
{
	if (!Current())
		return;
	Ready_ = false;
	Projecting_ = true;
	const TComponentRef<TTreeItemsEditor> Self(*this);

	struct TEnd
	{
		TComponentRef<TTreeItemsEditor> Self;

		~TEnd()
		{
			if (Self)
				Self.Get()->Projecting_ = false;
		}
	} End{ Self };

	std::unordered_map<std::string, bool> Expansion;
	for (const auto& R : Rows_)
		if (R.View)
			Expansion.emplace(R.Id, R.View.Get()->GetExpanded());
	const auto Document = Draft_->Validate();
	TBrowserBatch Batch(*Tree_);
	Tree_->ReleaseHandle();
	Tree_->ClearNodes();
	Rows_.clear();
	Rows_.reserve(Node(Document, Target_).Components.size());
	std::unordered_map<std::string_view, const TFormNode*> Nodes;
	for (const auto& N : Document.GetData().Nodes)
		Nodes.emplace(N.Id, &N);

	struct TOrderedNode
	{
		const TFormNode* Node;
		std::int64_t Order;
	};

	std::unordered_map<std::string, std::vector<TOrderedNode>> Children;
	for (const auto& Id : Nodes.at(Target_)->Components)
	{
		const auto* N = Nodes.at(Id);
		const auto ParentRef = std::get<TDocumentReference>(Value(*N, TTreeNode::StaticClass(), "ParentNode"));
		const auto Order = std::get<std::int64_t>(Value(*N, TTreeNode::StaticClass(), "NodeOrder"));
		Children[ParentRef.Id.value_or("")].push_back({ N, Order });
	}
	for (auto& [ParentId, List] : Children)
		std::ranges::stable_sort(List, {}, &TOrderedNode::Order);
	const auto Add = [&](auto&& Visit, const std::string& Parent, TComponentRef<TTreeNode> ViewParent) -> void
	{
		const auto List = Children.find(Parent);
		if (List == Children.end())
			return;
		for (const auto& Row : List->second)
		{
			const auto& N = *Row.Node;
			const auto& Id = N.Id;
			auto& V = Tree_->AddNode(ViewParent, Wide(N.Name) + L" : " + Wide(std::get<std::string>(Value(N, TTreeNode::StaticClass(), "Text"))));
			V.SetCheckState(static_cast<TNodeCheckState>(std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "CheckState"))));
			V.SetTextColor(std::get<TColorValue>(Value(N, TTreeNode::StaticClass(), "TextColor")));
			Rows_.push_back({ Id, TComponentRef<TTreeNode>(V) });
			const auto Image = std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "ImageIndex"));
			const auto Selected = std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "SelectedImageIndex"));
			V.SetImageIndex(Image < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(Image));
			V.SetSelectedImageIndex(Selected < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(Selected));
			Visit(Visit, Id, TComponentRef<TTreeNode>(V));
			const auto E = Expansion.find(Id);
			V.SetExpanded(E == Expansion.end() ? std::get<bool>(Value(N, TTreeNode::StaticClass(), "Expanded")) : E->second);
		}
	};
	Add(Add, "", {});
	TComponentRef<TTreeNode> Selected;
	for (const auto& R : Rows_)
		if (R.Id == Selection_)
			Selected = R.View;
	Tree_->SetSelectedNode(Selected);
	Batch.End();
	Tree_->Realize();
	Ready_ = true;
	ConfiguredChoices_ = { std::string{} };
	std::vector<std::wstring> Labels{ L"(none)" };
	for (const auto& Id : Nodes.at(Target_)->Components)
	{
		ConfiguredChoices_.push_back(Id);
		Labels.push_back(Wide(Nodes.at(Id)->Name));
	}
	const auto Ref = std::get<TDocumentReference>(Value(*Nodes.at(Target_), TTreeView::StaticClass(), "SelectedNode"));
	const auto At = std::ranges::find(ConfiguredChoices_, Ref.Id.value_or(""));
	const std::vector<std::wstring_view> Views(Labels.begin(), Labels.end());
	Configured_->SetItems(Views, static_cast<std::size_t>(At - ConfiguredChoices_.begin()));
	Populate();
	UpdateCommands(Detail::TProjectionContext::Throwing);
}

void TTreeItemsEditor::Populate()
{
	const bool Previous = std::exchange(Projecting_, true);

	struct TEnd
	{
		bool& Flag;
		bool Previous;

		~TEnd()
		{
			Flag = Previous;
		}
	} End{ Projecting_, Previous };

	const auto& D = Draft_->GetDocument();
	const bool Selected = !Selection_.empty();
	for (auto* F : { Name_, Text_, Image_, SelectedImage_ })
		F->Enabled = Selected;
	Expanded_->Enabled = Selected;
	CheckState_->Enabled = Selected;
	TextColor_->Enabled = Selected;
	TextColor_->Caption = L"Choose…";
	if (Selected)
	{
		const auto& N = Node(D, Selection_);
		Name_->SetText(Wide(N.Name));
		Text_->SetText(Wide(std::get<std::string>(Value(N, TTreeNode::StaticClass(), "Text"))));
		CheckState_->SetSelectedIndex(static_cast<std::size_t>(std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "CheckState"))));
		TextColor_->Caption = Detail::ColorValueText(std::get<TColorValue>(Value(N, TTreeNode::StaticClass(), "TextColor"))) + L"…";
		Expanded_->SetSelectedIndex(std::get<bool>(Value(N, TTreeNode::StaticClass(), "Expanded")) ? 1 : 0);
		Image_->SetText(std::to_wstring(std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "ImageIndex"))));
		SelectedImage_->SetText(std::to_wstring(std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "SelectedImageIndex"))));
	}
	else
	{
		for (auto* F : { Name_, Text_, Image_, SelectedImage_ })
			F->SetText(L"");
		Expanded_->SetSelectedIndex(0);
		CheckState_->SetSelectedIndex({});
	}
	FieldsValid_ = true;
	Status_->Caption = L"Browsing changes only the editor view. OK accepts the complete draft.";
}

void TTreeItemsEditor::Selected()
{
	if (!Current() || !Ready_)
		return;
	const auto Selected = Tree_->GetSelectedNode();
	std::string Id;
	for (const auto& R : Rows_)
		if (R.View.GetIdentity() == Selected.GetIdentity())
		{
			Id = R.Id;
			break;
		}
	if (!FieldsValid_)
	{
		for (const auto& R : Rows_)
			if (R.Id == Selection_)
			{
				Tree_->SetSelectedNode(R.View);
				break;
			}
		return;
	}
	Selection_ = std::move(Id);
	Populate();
	UpdateCommands();
}

void TTreeItemsEditor::Publish(TDocumentEdit&& Candidate, std::string Selection)
{
	(void)Candidate.Validate();
	if (!Current())
		return;
	Draft_.emplace(std::move(Candidate));
	Selection_ = std::move(Selection);
	FieldsValid_ = true;
	Project();
}

void TTreeItemsEditor::FieldsChanged()
{
	if (!Current() || Selection_.empty())
		return;
	try
	{
		auto Candidate = Draft_->Fork();
		Candidate.Rename(Selection_, Utf8(Name_->GetEditText()));
		Candidate.SetProperties(Selection_,
			std::array{ TFormProperty("Text", Utf8(Text_->GetEditText())), TFormProperty("Expanded", Expanded_->GetCurrentIndex() == 1),
				TFormProperty("CheckState", static_cast<std::int64_t>(CheckState_->GetCurrentIndex().value())),
				TFormProperty("ImageIndex", TreeIndexText(*Image_)), TFormProperty("SelectedImageIndex", TreeIndexText(*SelectedImage_)) });
		(void)Candidate.Validate();
		Draft_.emplace(std::move(Candidate));
		FieldsValid_ = true;
		ProjectFields();
		if (Ready_)
			Status_->Caption = L"Valid draft. OK accepts one complete tree edit.";
		UpdateCommands();
	}
	catch (const std::exception&)
	{
		OperationError_ = std::current_exception();
		FieldsValid_ = false;
		Status_->Caption = ErrorText(OperationError_);
		UpdateCommands();
	}
}

void TTreeItemsEditor::ConfiguredChanged()
{
	if (!Current() || !FieldsValid_)
		return;
	const auto Index = Configured_->GetCurrentIndex();
	if (!Index)
		return;
	try
	{
		auto Candidate = Draft_->Fork();
		const auto& Id = ConfiguredChoices_.at(*Index);
		Candidate.SetProperties(Target_, std::array{ TFormProperty("SelectedNode", Id.empty() ? TDocumentReference{} : TDocumentReference(Id)) });
		(void)Candidate.Validate();
		Draft_.emplace(std::move(Candidate));
		Status_->Caption = L"Configured initial selection changed in the draft.";
	}
	catch (const std::exception&)
	{
		OperationError_ = std::current_exception();
		Refuse(ErrorText(OperationError_));
	}
}

void TTreeItemsEditor::ProjectFields()
{
	const bool Previous = std::exchange(Projecting_, true);

	struct TEnd
	{
		bool& Flag;
		bool Previous;

		~TEnd()
		{
			Flag = Previous;
		}
	} End{ Projecting_, Previous };

	const auto& N = Node(Draft_->GetDocument(), Selection_);
	try
	{
		TBrowserBatch Batch(*Tree_);
		for (const auto& R : Rows_)
			if (R.Id == Selection_ && R.View)
			{
				auto& V = *R.View.Get();
				V.SetText(Wide(N.Name) + L" : " + Wide(std::get<std::string>(Value(N, TTreeNode::StaticClass(), "Text"))));
				const auto Slot = [&](const char* Key)
				{
					const auto I = std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), Key));
					return I < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(I);
				};
				V.SetCheckState(static_cast<TNodeCheckState>(std::get<std::int64_t>(Value(N, TTreeNode::StaticClass(), "CheckState"))));
				V.SetTextColor(std::get<TColorValue>(Value(N, TTreeNode::StaticClass(), "TextColor")));
				V.SetImageIndex(Slot("ImageIndex"));
				V.SetSelectedImageIndex(Slot("SelectedImageIndex"));
				V.SetConfiguredExpanded(std::get<bool>(Value(N, TTreeNode::StaticClass(), "Expanded")));
				break;
			}
		Batch.End();
		const auto Choice = std::ranges::find(ConfiguredChoices_, Selection_);
		const auto Index = static_cast<std::size_t>(Choice - ConfiguredChoices_.begin());
		const auto NodeName = Wide(N.Name);
		if (Configured_->GetItem(Index) != NodeName)
		{
			const auto Labels = Configured_->GetItems();
			std::vector<std::wstring_view> Views;
			Views.reserve(Labels.GetCount());
			for (std::size_t I = 0; I < Labels.GetCount(); ++I)
				Views.push_back(Labels.GetItem(I));
			Views[Index] = NodeName;
			Configured_->SetItems(Views, Configured_->GetCurrentIndex());
		}
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		Tree_->ReleaseHandle();
		Ready_ = false;
		Detail::TFormAccess::ReportDeferred(*this, Error, TDeferredFailureSource::EditorPreview);
		if (Shell_)
			Shell_.Get()->DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Status_->Caption = L"Tree view unavailable. Use Retry View.";
				});
	}
}

void TTreeItemsEditor::ChooseColor()
{
	if (!Current() || !Ready_ || !FieldsValid_ || Selection_.empty())
		return;
	const auto Id = Selection_;
	auto Options = ColorEditorContext(Draft_->GetDocument(), Id, "TextColor", Shell_.Get()->ComponentCatalog_);
	Options.Title = L"Node Text Color";
	Options.Value = std::get<TColorValue>(Value(Node(Draft_->GetDocument(), Id), TTreeNode::StaticClass(), "TextColor"));
	Options.Current = [this, Id]
	{
		return Current() && Selection_ == Id;
	};
	auto Dialog = MakeComponent<TColorEditorDialog>(TConstructionContext(GetContext()));
	const auto Result = Dialog->Execute(*this, Options, ShowCommand_);
	if (Result.Value && Options.Current())
	{
		auto Candidate = Draft_->Fork();
		Candidate.SetProperties(Id, std::array{ TFormProperty("TextColor", *Result.Value) });
		(void)Candidate.Validate();
		Draft_.emplace(std::move(Candidate));
		ProjectFields();
		Populate();
	}
}

void TTreeItemsEditor::ChooseImage(bool Selected)
{
	if (!Current() || !Ready_ || !FieldsValid_ || Selection_.empty() || !Source_)
		return;
	auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(GetContext()));
	TImageListDialogOptions Options;
	Options.Title = Selected ? L"Choose selected node image" : L"Choose node image";
	Options.Mode = TImageListDialogMode::Choose;
	Options.Images = SourceData_;
	Options.SourceSize = SourceSize_;
	Options.DisplaySize = SourceDisplaySize_;
	Options.Depth = SourceDepth_;
	const char* Key = Selected ? "SelectedImageIndex" : "ImageIndex";
	Options.SelectedIndex = std::get<std::int64_t>(Value(Node(Draft_->GetDocument(), Selection_), TTreeNode::StaticClass(), Key));
	const TComponentRef<TTreeItemsEditor> Self(*this);
	Options.Current = [Self]
	{
		return Self && Self.Get()->ContextCurrent();
	};
	Options.Accept = [Self, Key](const TPropertyDialogValue& V) -> TImageListAcceptResult
	{
		if (!Self || !Self.Get()->ContextCurrent())
			return { false, L"The tree editing context changed." };
		auto& E = *Self.Get();
		try
		{
			auto Candidate = E.Draft_->Fork();
			Candidate.SetProperties(E.Selection_, std::array{ TFormProperty(Key, std::get<std::int64_t>(V)) });
			E.Publish(std::move(Candidate), E.Selection_);
			return {};
		}
		catch (const std::exception&)
		{
			E.OperationError_ = std::current_exception();
			return { false, ErrorText(E.OperationError_) };
		}
	};
	Dialog->Execute(*this, Options, ShowCommand_);
	if (Self)
		Current();
}

void TTreeItemsEditor::UpdateCommands()
{
	UpdateCommands(Detail::TProjectionContext::Reporting);
}

void TTreeItemsEditor::UpdateCommands(Detail::TProjectionContext Context)
{
	const bool Live = Current(), Has = Live && !Selection_.empty();
	std::vector<std::string> Order;
	std::size_t At = 0;
	std::string ParentId;
	if (Has)
	{
		ParentId = TreeParentId(Draft_->GetDocument(), Selection_);
		Order = Siblings(Draft_->GetDocument(), ParentId);
		At = static_cast<std::size_t>(std::find(Order.begin(), Order.end(), Selection_) - Order.begin());
	}
	const bool Valid = Live && Ready_ && FieldsValid_;
	const std::array Availability{ Valid, Valid && Has, Valid && Has, Valid && Has && At > 0, Valid && Has && At + 1 < Order.size(),
		Valid && Has && At > 0, Valid && Has && !ParentId.empty(), Live && !Ready_ };
	for (unsigned I = 0; I < Commands_.size(); ++I)
		Commands_[I]->Enabled = Availability[I];
	ChooseImage_->Enabled = Valid && Has && static_cast<bool>(Source_);
	ChooseSelectedImage_->Enabled = ChooseImage_->GetEnabled();
	Ok_->Enabled = Valid;
	Configured_->Enabled = Valid;
	Detail::TFormAccess::UpdateCommands(*this, Context);
}

void TTreeItemsEditor::Command(unsigned C)
{
	if (C == 7)
	{
		if (Current())
			Project();
		return;
	}
	if (!Current() || !Ready_ || !FieldsValid_)
		return;
	try
	{
		auto Candidate = Draft_->Fork();
		std::string Next = Selection_;
		const auto& D = Draft_->GetDocument();
		const auto ParentId = Selection_.empty() ? std::string{} : TreeParentId(D, Selection_);
		auto Order = Siblings(D, ParentId);
		const auto At = static_cast<std::size_t>(std::find(Order.begin(), Order.end(), Selection_) - Order.begin());
		if (C < 2)
		{
			const auto P = C == 1 ? Selection_ : ParentId;
			const auto Position = C == 1 ? Siblings(D, P).size() : Selection_.empty() ? Order.size() : At + 1;
			Next = Candidate.Insert("TTreeNode", Target_, {}, "Node");
			Place(Candidate, Next, P, Position);
		}
		else if (C == 2)
		{
			const std::array<std::string_view, 1> Roots{ Selection_ };
			const auto Removed = Detail::ComponentClosure(D, Shell_.Get()->Catalog_, Roots, Detail::TClosureRelations::Logical);
			const auto Config = std::get<TDocumentReference>(Value(Node(D, Target_), TTreeView::StaticClass(), "SelectedNode"));
			if (Config.Id && std::find(Removed.begin(), Removed.end(), *Config.Id) != Removed.end())
				Candidate.SetProperties(Target_, std::array{ TFormProperty("SelectedNode", TDocumentReference{}) });
			Next = At + 1 < Order.size() ? Order[At + 1] : At ? Order[At - 1] : ParentId;
			Candidate.Delete(Roots);
		}
		else if (C == 3 || C == 4)
			Place(Candidate, Selection_, ParentId, C == 3 ? At - 1 : At + 1);
		else if (C == 5)
			Place(Candidate, Selection_, Order.at(At - 1), Siblings(D, Order[At - 1]).size());
		else if (C == 6)
		{
			const auto Grand = TreeParentId(D, ParentId);
			const auto Upper = Siblings(D, Grand);
			Place(Candidate, Selection_, Grand, static_cast<std::size_t>(std::find(Upper.begin(), Upper.end(), ParentId) - Upper.begin()) + 1);
		}
		Publish(std::move(Candidate), std::move(Next));
	}
	catch (const std::exception&)
	{
		OperationError_ = std::current_exception();
		Refuse(ErrorText(OperationError_));
	}
}

void TTreeItemsEditor::Refuse(std::wstring_view Text)
{
	if (!Current())
		return;
	auto Dialog = MakeComponent<TForm>(TConstructionContext(GetContext()));
	Dialog->Name = "TreeRefusal";
	Dialog->Caption = L"Cannot edit tree";
	Dialog->SetGeometry(TFormGeometry{ { 0, 0 }, { 520, 220 } });
	Dialog->SetBorderStyle(TFormBorderStyle::Dialog);
	Dialog->SetPlacement(TFormPlacement::CenterOwner);
	auto& Message = Dialog->Create<TLabel>();
	Message.Parent = Dialog.get();
	Message.SetGeometry(TChildGeometry{ { 16, 16 }, 480, 112 });
	Message.Caption = Text;
	auto& Ok = Dialog->Create<TButton>();
	Ok.Parent = Dialog.get();
	Ok.Name = "RefusalOK";
	Ok.Caption = L"OK";
	Ok.SetGeometry(TChildGeometry{ { 392, 142 }, 90, 28 });
	Ok.GetOnClick().BindRuntime(*Dialog,
		[Root = TComponentRef<TForm>(*Dialog)](TComponent&)
		{
			if (Root)
				Root.Get()->FinishModal(TModalResult::Accepted);
		});
	Dialog->SetDefaultButton(TComponentRef<TButton>(Ok));
	Dialog->SetCancelButton(TComponentRef<TButton>(Ok));
	Dialog->SetWindowOwner(TComponentRef<TForm>(*this));
	Dialog->Visible = false;
	Dialog->Realize();
	auto* S = Shell_.Get();
	TTreeRefusalActor Actor{ *Dialog, S ? std::exchange(S->TreeRefusalOpened_, nullptr) : nullptr, {} };
	if (Actor.Actor)
	{
		if (!SetWindowSubclass(Dialog->GetHandle(), TreeRefusalMessage, TreeEditorObserver, reinterpret_cast<DWORD_PTR>(&Actor)))
			throw std::system_error(GetLastError(), std::system_category(), "Tree refusal actor association");
		if (!PostMessageW(Dialog->GetHandle(), TreeRefusalOpened, 0, 0))
			throw std::system_error(GetLastError(), std::system_category(), "Tree refusal actor delivery");
	}
	Dialog->ShowModal(*this, ShowCommand_);
	if (Actor.Error)
		std::rethrow_exception(Actor.Error);
}

void TTreeItemsEditor::Accept()
{
	if (!Current() || !FieldsValid_ || !Ready_)
		return;
	try
	{
		auto Candidate = Draft_->Fork();
		Candidate.SetResultSelection(
			std::array<std::string_view, 1>{ Selection_.empty() ? std::string_view(Target_) : std::string_view(Selection_) });
		(void)Candidate.Validate();
		if (!Current())
			return;
		auto* S = Shell_.Get();
		Accepting_ = true;

		struct TEnd
		{
			bool& Flag;

			~TEnd()
			{
				Flag = false;
			}
		} End{ Accepting_ };

		{
			TDesignerShell::TWork Work(*S);
			S->Session_->Commit(std::move(Candidate));
		}
		FinishModal(TModalResult::Accepted);
	}
	catch (const std::exception&)
	{
		OperationError_ = std::current_exception();
		Refuse(ErrorText(OperationError_));
	}
}

LRESULT CALLBACK TTreeItemsEditor::Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P) noexcept
{
	auto& Editor = *reinterpret_cast<TTreeItemsEditor*>(P);
	const TComponentRef<TTreeItemsEditor> Self(Editor);
	try
	{
		TDispatchScope Scope(Editor.GetContext());
		if (M == TreeEditorOpened)
		{
			if (auto* S = Editor.Shell_.Get())
				if (auto Actor = std::exchange(S->TreeEditorOpened_, nullptr))
					Actor(Editor);
			return 0;
		}
		if (M == WM_CLOSE)
		{
			Editor.FinishModal(TModalResult::Cancelled);
			return 0;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(W, Message, Id);
		return DefSubclassProc(W, M, A, B);
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		if (Self && Editor.GetDialogActive())
			Editor.FinishModal(TModalResult::Aborted);
		if (auto* S = Editor.Shell_.Get())
		{
			S->ModelError_ = Error;
			if (S->GetHandle())
				PostMessageW(S->GetHandle(), ModelErrorMessage, 0, 0);
		}
		return 0;
	}
}

TModalResult TTreeItemsEditor::Execute(int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!Current())
		return TModalResult::Aborted;
	ShowCommand_ = ShowCommand;
	SetWindowOwner(TComponentRef<TForm>(*Shell_.Get()));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	using G = Detail::TCommandGlyph;
	if (!CommandImages_)
		CommandImages_ = &Detail::CreateCommandImages(
			*this, "TreeCommandImages", std::array{ G::AddItem, G::AddSubmenu, G::Delete, G::MoveUp, G::MoveDown, G::Indent, G::Outdent, G::Retry });
	Tools_->SetImages(TComponentRef<TImageList>(*CommandImages_));
	if (PreviewImages_)
		PreviewImages_->SetImages(SourceData_);
	Visible = false;
	Realize();
	if (auto* Root = Shell_.Get())
		if (auto Hook = std::exchange(Root->InitialEditorProjectionHook_, nullptr))
			Hook(*this);
	ProjectCore();
	Detail::SizeEditorForCommands(*this, *Tools_);
	Detail::PlaceEditorInOwnerWorkArea(*this);
	if (!SetWindowSubclass(GetHandle(), Message, TreeEditorObserver, reinterpret_cast<DWORD_PTR>(this)))
		throw std::system_error(GetLastError(), std::system_category(), "Tree editor association");
	if (Shell_.Get()->TreeEditorOpened_ && !PostMessageW(GetHandle(), TreeEditorOpened, 0, 0))
		throw std::system_error(GetLastError(), std::system_category(), "Tree editor actor delivery");
	Executing_ = true;

	struct TEnd
	{
		bool& Flag;

		~TEnd()
		{
			Flag = false;
		}
	} End{ Executing_ };

	return ShowModal(*Shell_.Get(), ShowCommand);
}

std::string TDesignerShell::TreeTarget() const
{
	if (!Session_ || Session_->GetSelection().empty())
		return {};
	const auto& D = Session_->GetSnapshot().GetDocument();
	std::string Target;
	for (const auto& Id : Session_->GetSelection())
	{
		const auto& N = Node(D, Id);
		std::string Tree;
		if (N.Class == "TTreeView")
			Tree = Id;
		else if (N.Class == "TTreeNode")
			for (const auto& Owning : D.GetData().Nodes)
				if (std::find(Owning.Components.begin(), Owning.Components.end(), Id) != Owning.Components.end())
				{
					Tree = Owning.Id;
					break;
				}
		if (Tree.empty() || (!Target.empty() && Target != Tree))
			return {};
		Target = std::move(Tree);
	}
	return Target;
}

void TDesignerShell::OpenTreeItems()
{
	if (!AcceptPendingProperty() || GetDialogActive() || ActiveTreeEditor_)
		return;
	const auto Target = TreeTarget();
	if (Target.empty() || !Canvas_->IsViewActive())
		return;
	if (!HasAvailableImageSources(Target))
	{
		Status(L"Tree Items Editor requires an actual preview and available image sources.", TStatusKind::Error);
		return;
	}
	auto Editor = MakeComponent<TTreeItemsEditor>(TConstructionContext(GetContext()), *this, Target);
	ActiveTreeEditor_ = TComponentRef<TTreeItemsEditor>(*Editor);
	const TComponentRef<TDesignerShell> Self(*this);

	struct TEnd
	{
		TComponentRef<TDesignerShell> Shell;

		~TEnd()
		{
			if (Shell)
				Shell.Get()->ActiveTreeEditor_ = {};
		}
	} End{ Self };

	TModalCommandScope Commands(*this);
	Editor->Execute(TreeEditorShow_);
}
