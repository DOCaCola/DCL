namespace
{
	constexpr UINT ParentPickerOpened = WM_APP + 0xDF8;
	constexpr UINT_PTR ParentPickerObserver = 0xDCF8;

	std::wstring ParentMovePath(const TFormDocument& Document, std::string_view Id)
	{
		const auto* N = &Node(Document, Id);
		std::wstring Path;
		while (N)
		{
			const auto Label = Wide(N->Name.empty() ? N->Class : N->Name);
			Path = Path.empty() ? Label : Label + L"/" + Path;
			N = N->Parent.Id ? &Node(Document, *N->Parent.Id) : nullptr;
		}
		return Path;
	}

	const TParentMovePlan::TView& ParentMoveView(const TParentMovePlan& Plan, std::string_view Id)
	{
		for (const auto& V : Plan.Views)
			if (V.Id == Id)
				return V;
		throw std::invalid_argument("Move to parent requires available geometry and known ancestry.");
	}
}

bool TDesignerShell::CanMoveToParent() const
{
	if (!Session_ || !Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ || !AdornmentError_.empty())
		return false;
	const auto Snapshot = Session_->GetSnapshot();
	const auto Selection = Session_->GetSelection();
	if (Selection.empty())
		return false;
	for (const auto& Id : Selection)
	{
		const auto& N = Node(Snapshot.GetDocument(), Id);
		const auto* Type = Catalog_.Find(N.Class);
		if (Id == Snapshot.GetDocument().GetData().Root || N.Opaque || !Type || !Type->GetVisualCapabilities().Visual || !N.HasParent || !N.Parent.Id)
			return false;
		for (const TFormNode* A = &N; A; A = A->Parent.Id ? &Node(Snapshot.GetDocument(), *A->Parent.Id) : nullptr)
			if (A->Opaque || !Catalog_.Find(A->Class) || !HasActualPreview(A->Id))
				return false;
	}
	return true;
}

bool TDesignerShell::ParentMoveCurrent(const TParentMovePlan& Plan) const
{
	if (!Self_ || !Session_ || SessionSerial_ != Plan.Session || !Preview_ || !Canvas_->IsViewActive() ||
		Canvas_->GetViewGeneration() != Plan.Generation || &Session_->GetSnapshot().GetDocument() != &Plan.Snapshot.GetDocument() ||
		!std::ranges::equal(Session_->GetSelection(), Plan.Selection))
		return false;
	for (const auto& V : Plan.Views)
		if (!V.Control || !V.Transport || V.Transport.Get()->GetHandle() != V.Window ||
			V.Transport.Get()->GetWindowDpi() != std::optional<TDpi>{ V.Dpi } ||
			(V.Control.Get()->GetParent() ? V.Control.Get()->GetParent()->GetIdentity() : 0) != V.Parent ||
			Detail::LayoutRevision(*V.Control.Get()) != V.Layout)
			return false;
	return true;
}

TDocumentEdit TDesignerShell::PrepareParentMoveTo(const TParentMovePlan& Plan, std::string_view Destination) const
{
	const auto& Target = Node(Plan.Snapshot.GetDocument(), Destination);
	const auto& Type = Detail::RequireEditingClass(Catalog_, Target, "choose parent");
	if (Target.Opaque || !Type.GetVisualCapabilities().AcceptsChildren)
		throw std::invalid_argument("The destination does not accept visual children.");
	const auto& NewView = ParentMoveView(Plan, Destination);
	auto Edit = Plan.Base->Fork();
	std::vector<std::string> Moved(0);
	for (const auto& Id : Plan.Roots)
	{
		const auto& N = Node(Plan.Snapshot.GetDocument(), Id);
		const auto& ChildType = Detail::RequireEditingClass(Catalog_, N, "move component");
		ChildType.ValidateVisualParent(Type);
		auto Ancestor = std::optional<std::string>(std::string(Destination));
		while (Ancestor)
		{
			if (*Ancestor == Id)
				throw std::invalid_argument("A component cannot move into its own visual subtree.");
			Ancestor = Node(Plan.Snapshot.GetDocument(), *Ancestor).Parent.Id;
		}
		if (N.Parent.Id && *N.Parent.Id == Destination)
			continue;
		const auto& OldView = ParentMoveView(Plan, Id);
		Edit.SetParent(Id, Destination);
		Moved.push_back(Id);
		if (Detail::HasConfiguredGeometry(ChildType) && OldView.Control.Get()->GetAlign() == TAlign::None)
		{
			const auto NextLeft = static_cast<std::int64_t>(OldView.Position.x) - NewView.Origin.x;
			const auto NextTop = static_cast<std::int64_t>(OldView.Position.y) - NewView.Origin.y;
			if (NextLeft < INT_MIN || NextLeft > INT_MAX || NextTop < INT_MIN || NextTop > INT_MAX)
				throw std::out_of_range("The destination coordinates exceed the document range.");
			auto Geometry = std::get<TChildGeometry>(OldView.Control.Get()->GetGeometry());
			Geometry.Position = Detail::TScrollingAccess::ContentPoint(
				static_cast<TWinControl&>(*NewView.Control.Get()), TPixelPoint{ static_cast<int>(NextLeft), static_cast<int>(NextTop) }, NewView.Dpi);
			TControl::ValidateGeometry(Geometry);
			Edit.SetProperties(Id, std::array{ TFormProperty("Geometry", TControlGeometry{ Geometry }) });
		}
	}
	std::vector<std::string_view> Selection(Plan.Selection.begin(), Plan.Selection.end());
	Detail::AdoptChildren(Edit, Catalog_, Moved);
	Edit.SetResultSelection(Selection);
	(void)Edit.Validate();
	return Edit;
}

std::shared_ptr<TParentMovePlan> TDesignerShell::PrepareParentMove() const
{
	if (!CanMoveToParent())
		throw std::invalid_argument("Select visual components with available geometry and known ancestry.");
	auto Plan = std::make_shared<TParentMovePlan>();
	Plan->Snapshot = Session_->GetSnapshot();
	Plan->Session = SessionSerial_;
	Plan->Generation = Canvas_->GetViewGeneration();
	Plan->Base = std::make_unique<TDocumentEdit>(Session_->BeginEdit("Move to parent"));
	Plan->Selection.assign(Session_->GetSelection().begin(), Session_->GetSelection().end());
	const auto& Document = Plan->Snapshot.GetDocument();
	const auto& Data = Document.GetData();
	std::vector<std::string> Pending{ Data.Root }, Order;
	while (!Pending.empty())
	{
		auto Id = std::move(Pending.back());
		Pending.pop_back();
		Order.push_back(Id);
		for (const auto& Group : Data.ZOrder)
			if (Group.Container == Id)
				for (auto I = Group.Children.rbegin(); I != Group.Children.rend(); ++I)
					Pending.push_back(*I);
	}
	for (const auto& Id : Order)
	{
		const auto& N = Node(Document, Id);
		bool Known = true;
		for (const TFormNode* A = &N; A; A = A->Parent.Id ? &Node(Document, *A->Parent.Id) : nullptr)
			if (A->Opaque || !Catalog_.Find(A->Class) || !HasActualPreview(A->Id))
			{
				Known = false;
				break;
			}
		if (!Known)
			continue;
		auto* Visual = PreviewVisual(PreviewReference(Id));
		if (!Visual)
			continue;
		const TComponentRef<TControl> Ref(*Visual);
		auto* Native = Detail::TControlAccess::Window(*Visual);
		auto* Physical = Native ? Native : Visual->GetParent();
		if (!Physical || !Physical->HandleAllocated() || Physical->GetLayoutStatus() != TLayoutStatus::Ready)
			continue;
		const auto Actual = NativeRect(*Visual, *Canvas_);
		if (!Actual)
			continue;
		const auto Window = Physical->GetHandle();
		const POINT Position{ static_cast<LONG>(Actual->Left), static_cast<LONG>(Actual->Top) };
		Plan->Views.push_back(
			{ Id, Ref, TComponentRef<TWinControl>(*Physical), *Physical->GetWindowDpi(), Visual->GetParent() ? Visual->GetParent()->GetIdentity() : 0,
				Window, Detail::LayoutRevision(*Visual), Native ? MapPoint(Window, Canvas_->GetHandle(), {}) : Position, Position });
		if (std::find(Plan->Selection.begin(), Plan->Selection.end(), Id) == Plan->Selection.end())
			continue;
		bool Carried = false;
		auto AncestorId = N.Parent.Id;
		while (AncestorId)
		{
			if (std::find(Plan->Selection.begin(), Plan->Selection.end(), *AncestorId) != Plan->Selection.end())
			{
				Carried = true;
				break;
			}
			AncestorId = Node(Document, *AncestorId).Parent.Id;
		}
		if (!Carried)
			Plan->Roots.push_back(Id);
	}
	for (const auto& Id : Plan->Selection)
		(void)ParentMoveView(*Plan, Id);
	for (const auto& V : Plan->Views)
	{
		const auto& N = Node(Document, V.Id);
		const auto& Type = Detail::RequireEditingClass(Catalog_, N, "choose parent");
		if (!Type.GetVisualCapabilities().AcceptsChildren)
			continue;
		try
		{
			(void)PrepareParentMoveTo(*Plan, V.Id);
		}
		catch (const TFormError&)
		{
			continue;
		}
		catch (const std::invalid_argument&)
		{
			continue;
		}
		catch (const std::out_of_range&)
		{
			continue;
		}
		auto AncestorId = N.Parent.Id;
		std::string ParentChoice;
		while (AncestorId)
		{
			if (std::any_of(Plan->Choices.begin(), Plan->Choices.end(),
					[&](const auto& C)
					{
						return C.Id == *AncestorId;
					}))
			{
				ParentChoice = *AncestorId;
				break;
			}
			AncestorId = Node(Document, *AncestorId).Parent.Id;
		}
		Plan->Choices.push_back({ V.Id, std::move(ParentChoice), ParentMovePath(Document, V.Id) + L" : " + Wide(N.Class) });
	}
	if (!ParentMoveCurrent(*Plan))
		throw std::logic_error("The move-to-parent context changed during preparation.");
	return Plan;
}

void TDesignerShell::OpenParentPicker()
{
	auto Plan = PrepareParentMove();
	if (Plan->Choices.empty())
	{
		Status(L"No valid destination accepts this selection.");
		return;
	}
	auto Dialog = MakeComponent<TParentPicker>(TConstructionContext(GetContext()), *this, std::move(Plan));
	TModalCommandScope Modal(*this);
	(void)Dialog->Execute(ParentPickerShow_);
}

TParentPicker::TParentPicker(TConstructionKey Key, TDesignerShell& Shell, std::shared_ptr<const TParentMovePlan> Plan)
	: TForm(Key)
	, Shell_(Shell)
	, Plan_(std::move(Plan))
{
	SetCaption(L"Move to parent");
	SetGeometry(TFormGeometry{ { 0, 0 }, { 620, 500 } });
	SetMinWidth(460);
	SetMinHeight(340);
	Source_ = &Create<TLabel>();
	Source_->Name = "ParentSource";
	Source_->Parent = this;
	std::wstring Sources;
	for (const auto& Id : Plan_->Roots)
	{
		const auto& N = Node(Plan_->Snapshot.GetDocument(), Id);
		if (!Sources.empty())
			Sources += L"; ";
		Sources += Wide(N.Name) + L" in " + ParentMovePath(Plan_->Snapshot.GetDocument(), *N.Parent.Id);
	}
	Source_->Caption = L"Move: " + Sources;
	Tree_ = &Create<TTreeView>();
	Tree_->ReadOnly = true;
	Tree_->Name = "ParentChoices";
	Tree_->Parent = this;
	Destination_ = &Create<TLabel>();
	Destination_->Name = "ParentDestination";
	Destination_->Parent = this;
	Status_ = &Create<TLabel>();
	Status_->Name = "ParentStatus";
	Status_->Parent = this;
	Status_->Caption = L"Unaligned controls keep their canvas position. Aligned controls keep LayoutOrder and use destination layout.";
	Ok_ = &Create<TButton>();
	Ok_->Name = "ParentOK";
	Ok_->Parent = this;
	Ok_->Caption = L"OK";
	Ok_->ControlId = IDOK;
	Ok_->Enabled = false;
	Cancel_ = &Create<TButton>();
	Cancel_->Name = "ParentCancel";
	Cancel_->Parent = this;
	Cancel_->Caption = L"Cancel";
	Cancel_->ControlId = IDCANCEL;
	for (const auto& C : Plan_->Choices)
	{
		TComponentRef<TTreeNode> ParentNodeRef;
		for (const auto& R : Rows_)
			if (R.Id == C.Parent)
				ParentNodeRef = R.Node;
		auto& N = Tree_->AddNode(ParentNodeRef, C.Label);
		N.SetExpanded(true);
		Rows_.push_back({ C.Id, TComponentRef<TTreeNode>(N) });
	}
	Tree_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			Detail::FrameworkCallback(
				[&]
				{
					Selected();
				});
		});
	Tree_->GetOnActivate().BindRuntime(*this,
		[this](TComponent&)
		{
			Detail::FrameworkCallback(
				[&]
				{
					Accept();
				});
		});
	Ok_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			Detail::FrameworkCallback(
				[&]
				{
					Accept();
				});
		});
	Cancel_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			FinishModal(TModalResult::Cancelled);
		});
}

void TParentPicker::Resize(TPixelSize ClientPixels)
{
	const auto Client = PixelsToLogical(ClientPixels, *GetWindowDpi());
	Source_->SetGeometry(TChildGeometry{ { 12, 12 }, std::max(0, Client.Width - 24), 38 });
	Tree_->SetGeometry(TChildGeometry{ { 12, 56 }, std::max(0, Client.Width - 24), std::max(0, Client.Height - 184) });
	Destination_->SetGeometry(TChildGeometry{ { 12, std::max(56, Client.Height - 118) }, std::max(0, Client.Width - 24), 26 });
	Status_->SetGeometry(TChildGeometry{ { 12, std::max(82, Client.Height - 90) }, std::max(0, Client.Width - 24), 38 });
	Ok_->SetGeometry(TChildGeometry{ { std::max(12, Client.Width - 184), std::max(120, Client.Height - 40) }, 80, 28 });
	Cancel_->SetGeometry(TChildGeometry{ { std::max(100, Client.Width - 96), std::max(120, Client.Height - 40) }, 84, 28 });
}

void TParentPicker::Selected()
{
	Choice_.clear();
	const auto Selected = Tree_->GetSelectedNode();
	for (const auto& R : Rows_)
		if (R.Node.GetIdentity() == Selected.GetIdentity())
			Choice_ = R.Id;
	Destination_->Caption = Choice_.empty() ? L"Choose a destination." : L"Destination: " + ParentMovePath(Plan_->Snapshot.GetDocument(), Choice_);
	Ok_->Enabled = !Choice_.empty();
}

void TParentPicker::Accept()
{
	auto* Shell = Shell_.Get();
	if (!Shell || !Shell->ParentMoveCurrent(*Plan_))
	{
		FinishModal(TModalResult::Aborted);
		return;
	}
	if (Choice_.empty())
		return;
	auto Candidate = Shell->PrepareParentMoveTo(*Plan_, Choice_);
	if (!Shell_ || !Shell_.Get()->ParentMoveCurrent(*Plan_))
	{
		FinishModal(TModalResult::Aborted);
		return;
	}
	TDesignerShell::TWork Work(*Shell_.Get());
	Shell_.Get()->Session_->Commit(std::move(Candidate));
	FinishModal(TModalResult::Accepted);
}

LRESULT CALLBACK TParentPicker::Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data) noexcept
{
	auto& Dialog = *reinterpret_cast<TParentPicker*>(Data);
	const TComponentRef<TParentPicker> Self(Dialog);
	TDispatchScope Dispatch(Dialog.GetContext());
	if (M == WM_CLOSE)
	{
		Dialog.FinishModal(TModalResult::Cancelled);
		return 0;
	}
	if (M == WM_NCDESTROY)
		RemoveWindowSubclass(W, Message, Id);
	if (M == ParentPickerOpened)
	{
		try
		{
			if (auto* Shell = Dialog.Shell_.Get())
				if (auto Actor = std::exchange(Shell->ParentPickerOpened_, nullptr))
					Actor(Dialog);
		}
		catch (...)
		{
			if (Self)
			{
				Dialog.ActorError_ = std::current_exception();
				if (Dialog.GetDialogActive())
					Dialog.FinishModal(TModalResult::Aborted);
			}
		}
		return 0;
	}
	return DefSubclassProc(W, M, A, B);
}

TModalResult TParentPicker::Execute(int Show)
{
	if (!Shell_ || !Shell_.Get()->ParentMoveCurrent(*Plan_))
		return TModalResult::Aborted;
	SetWindowOwner(TComponentRef<TForm>(*Shell_.Get()));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	Visible = false;
	Realize();
	Detail::PlaceEditorInOwnerWorkArea(*this);
	if (!SetWindowSubclass(GetHandle(), Message, ParentPickerObserver, reinterpret_cast<DWORD_PTR>(this)))
		throw std::system_error(GetLastError(), std::system_category(), "Parent picker association");
	if (Shell_.Get()->ParentPickerOpened_ && !PostMessageW(GetHandle(), ParentPickerOpened, 0, 0))
		throw std::system_error(GetLastError(), std::system_category(), "Parent picker actor delivery");
	const auto Result = ShowModal(*Shell_.Get(), Show);
	if (ActorError_)
		std::rethrow_exception(ActorError_);
	return Result;
}
