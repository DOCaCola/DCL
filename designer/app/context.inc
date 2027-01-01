bool TDesignerShell::CanDelete() const
{
	const auto Selection = Session_->GetSelection();
	const auto Snapshot = Session_->GetSnapshot();
	for (const auto& Id : Selection)
		if (!Node(Snapshot.GetDocument(), Id).InheritedFrom.empty())
			return false;
	for (const auto& Id : Selection)
		if (Detail::IsPageSheet(Node(Snapshot.GetDocument(), Id).Class) &&
			(!Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ || !AdornmentError_.empty()))
			return false;
	return !Selection.empty() && std::find(Selection.begin(), Selection.end(), Snapshot.GetDocument().GetData().Root) == Selection.end();
}

TDesignerShell::TOrders TDesignerShell::PrepareOrder(bool Front) const
{
	TOrders Result;
	const auto Selection = Session_->GetSelection();
	if (Selection.empty())
		return Result;
	const auto Snapshot = Session_->GetSnapshot();
	const auto& Document = Snapshot.GetDocument();
	for (const auto& Id : Selection)
	{
		const auto& N = Node(Document, Id);
		if (Id == Document.GetData().Root || !N.HasParent || !N.Parent.Id || N.Opaque || Node(Document, *N.Parent.Id).Opaque)
			return {};
	}
	for (const auto& Group : Document.GetData().ZOrder)
	{
		auto Rows = Group.Children;
		const auto Selected = [&](const auto& Id)
		{
			return std::find(Selection.begin(), Selection.end(), Id) != Selection.end();
		};
		const auto Graphic = [&](const auto& Id)
		{
			const auto* Type = Catalog_.Find(Node(Document, Id).Class);
			return Type && Type->GetVisualCapabilities().Windowless;
		};
		for (bool Layer : { false, true })
		{
			std::vector<std::string> Ordered;
			for (bool Match : { !Front, Front })
				for (const auto& Id : Group.Children)
					if (Graphic(Id) == Layer && Selected(Id) == Match)
						Ordered.push_back(Id);
			std::size_t I = 0;
			for (auto& Id : Rows)
				if (Graphic(Id) == Layer)
					Id = Ordered[I++];
		}
		if (Rows != Group.Children)
			Result.emplace_back(Group.Container, std::move(Rows));
	}
	return Result;
}

bool TDesignerShell::ContextCurrent() const
{
	if (!Context_ || !Context_->Valid || Session_.get() != Context_->Session || !Canvas_->IsViewActive() ||
		Canvas_->GetViewGeneration() != Context_->Generation)
		return false;
	const auto Snapshot = Session_->GetSnapshot();
	const auto Selection = Session_->GetSelection();
	return &Snapshot.GetDocument() == &Context_->Snapshot.GetDocument() &&
		std::equal(Selection.begin(), Selection.end(), Context_->Selection.begin(), Context_->Selection.end());
}

void TDesignerShell::InvalidateContext()
{
	if (!Context_ || !Context_->Valid)
		return;
	Context_->Valid = false;
	// Cancelling the window's modes closes the open context popup.
	if (GetNativePopupActive())
		SendMessageW(GetHandle(), WM_CANCELMODE, 0, 0);
}

void TDesignerShell::SelectParent()
{
	if (Display_.SelectedId.empty())
		return;
	const auto Snapshot = Session_->GetSnapshot();
	const auto& N = Node(Snapshot.GetDocument(), Display_.SelectedId);
	if (N.HasParent && N.Parent.Id)
		RequestSelection(*N.Parent.Id);
}

void TDesignerShell::FocusProperties()
{
	if (!Tools_[2]->GetVisible())
		CoordinateLayout(
			[&]
			{
				Tools_[2]->Visible = true;
			});
	ShowInspectorPage(false);
	if (PropertiesGrid_->GetSelectedKey().empty() && PropertiesGrid_->GetRowCount())
		PropertiesGrid_->SelectRow(PropertiesGrid_->GetRow(0).Key);
	Detail::TFormAccess::Focus(*this, PropertiesGrid_->GetHandle());
	DescribeProperty();
}

bool TDesignerShell::OpenTreeContext(HWND Source, POINT Point)
{
	if (Source != Components_->GetHandle())
		return false;
	if (Busy_ || QuestionPhase_ != TQuestionPhase::Idle || !Preview_ || !Canvas_->IsViewActive())
		return true;
	auto Ref = Components_->GetSelectedNode();
	if (Point.x != -1 || Point.y != -1)
	{
		TVHITTESTINFO Hit{};
		Hit.pt = Point;
		if (!ScreenToClient(Source, &Hit.pt))
			throw std::system_error(GetLastError(), std::system_category(), "Tree context coordinates");
		const auto Item = reinterpret_cast<HTREEITEM>(SendMessageW(Source, TVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)));
		if (!Item || !(Hit.flags & (TVHT_ONITEMLABEL | TVHT_ONITEMICON)))
			return true;
		TVITEMW Value{};
		Value.mask = TVIF_PARAM;
		Value.hItem = Item;
		if (!SendMessageW(Source, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Value)))
			throw std::runtime_error("Tree context identity readback failed.");
		Ref = {};
		for (const auto& E : BrowserEntries_)
			if (E.Node.GetIdentity() == static_cast<TComponentId>(Value.lParam))
				Ref = E.Node;
	}
	std::string Id;
	for (const auto& E : BrowserEntries_)
		if (E.Node.GetIdentity() == Ref.GetIdentity())
			Id = E.Id;
	if (Id.empty() || Id == "#nonvisual" || !Node(Session_->GetSnapshot().GetDocument(), Id).HasParent)
		return true;
	TCommandScope Completion(*this);
	{
		TWork Work(*this);
		if (!RequestSelection(Id))
			return true;
	}
	TDesignInput Input;
	Input.Kind = TDesignInputKind::ContextMenu;
	Input.Generation = Canvas_->GetViewGeneration();
	Input.ScreenPosition = { Point.x, Point.y };
	OpenContext(Input, true);
	return true;
}

void TDesignerShell::OpenContext(const TDesignInput& Input, bool SelectionSource)
{
	if (std::exchange(ConsumeContext_, false))
		return;
	if (Context_ || GetNativePopupActive() || Busy_ || NativeAdornmentWork_ || LayoutPending_ || Sizing_ || LayoutFailed_ ||
		!AdornmentError_.empty() || QuestionPhase_ != TQuestionPhase::Idle || !Preview_ || !Canvas_->IsViewActive() ||
		Input.Generation != Canvas_->GetViewGeneration())
		return;
	TCommandScope Completion(*this);
	Attempt();
	const auto Self = Self_;
	POINT Point{ Input.ScreenPosition.X, Input.ScreenPosition.Y };
	{
		TWork Work(*this);
		if (!AcceptPendingProperty())
			return;
		if (!SelectionSource && (Point.x != -1 || Point.y != -1))
		{
			auto Local = MapPoint(HWND_DESKTOP, Canvas_->GetHandle(), Point);
			const auto Id = HitVisual(Local);
			if (Id.empty())
				return;
			const auto Selection = Session_->GetSelection();
			if (std::find(Selection.begin(), Selection.end(), Id) == Selection.end() && !RequestSelection(Id))
				return;
		}
		if (Display_.SelectedId.empty())
			return;
		const auto Snapshot = Session_->GetSnapshot();
		const auto& N = Node(Snapshot.GetDocument(), Display_.SelectedId);
		if (!N.HasParent)
			return;
		CancelArmed();
	}
	if (!Self)
		return;
	auto Context = std::make_shared<TContextState>();
	Context->Snapshot = Session_->GetSnapshot();
	Context->Session = Session_.get();
	Context->Selection.assign(Session_->GetSelection().begin(), Session_->GetSelection().end());
	Context->Generation = Canvas_->GetViewGeneration();
	auto Id = Display_.SelectedId;
	for (;;)
	{
		const auto& N = Node(Context->Snapshot.GetDocument(), Id);
		if (!N.HasParent || !N.Parent.Id)
			break;
		Id = *N.Parent.Id;
		Context->Ancestors.push_back(Id);
	}
	if (Point.x == -1 && Point.y == -1)
	{
		const auto Selected = Preview_.GetReference<TControl>(Display_.SelectedId);
		const auto Bounds = NativeRect(*Selected.Get(), *Canvas_);
		if (!Bounds)
			throw std::runtime_error("Context selection bounds are unavailable.");
		RECT Client{};
		if (!GetClientRect(Canvas_->GetHandle(), &Client))
			throw std::system_error(GetLastError(), std::system_category(), "Context canvas bounds");
		Point.x = static_cast<LONG>(std::clamp<std::int64_t>(Bounds->Left, 0, std::max(0L, Client.right - 1)));
		Point.y = static_cast<LONG>(
			std::clamp<std::int64_t>(Display_.SelectedId == Context->Snapshot.GetDocument().GetData().Root ? Bounds->Top : Bounds->Bottom, 0,
				std::max(0L, Client.bottom - 1)));
		Point = MapPoint(Canvas_->GetHandle(), HWND_DESKTOP, Point);
	}
	Context_ = Context;

	struct TContextLease
	{
		TComponentRef<TDesignerShell> Shell;

		~TContextLease()
		{
			if (auto* S = Shell.Get())
			{
				S->ContextPopup_ = {};
				S->Context_.reset();
			}
		}
	} Lease{ Self };

	PrepareContextMenu(Context);
	ContextPopup_.Get()->Popup(*this, TPixelPoint{ Point.x, Point.y });
}

void TDesignerShell::PrepareContextMenu(const std::shared_ptr<TContextState>& Context)
{
	// Reuse action slots and native menu templates by ancestor count. Opening
	// the same shape never allocates new command identities.
	while (AncestorActions_.size() < Context->Ancestors.size())
	{
		const auto Index = AncestorActions_.size();
		auto& Action = CommandActions_->Add();
		try
		{
			Action.GetOnUpdate().BindRuntime(*this,
				[this, Index](TComponent& Sender)
				{
					static_cast<TAction&>(Sender).Enabled = !ModalCommandDepth_ && ContextCurrent() && Index < Context_->Ancestors.size();
				});
			Action.GetOnExecute().BindRuntime(*this,
				[this, Index](TComponent&)
				{
					if (!ContextCurrent() || Index >= Context_->Ancestors.size())
						return;
					const auto Target = Context_->Ancestors[Index];
					TWork Work(*this);
					RequestSelection(Target);
				});
			AncestorActions_.emplace_back(Action);
		}
		catch (...)
		{
			CommandActions_->Erase(Action);
			throw;
		}
	}
	for (std::size_t I = 0; I < Context->Ancestors.size(); ++I)
	{
		const auto& N = Node(Context->Snapshot.GetDocument(), Context->Ancestors[I]);
		auto Label = Wide(N.Name);
		const auto& Nodes = Context->Snapshot.GetDocument().GetData().Nodes;
		if (N.Name.empty() ||
			std::count_if(Nodes.begin(), Nodes.end(),
				[&](const auto& Other)
				{
					return Other.Name == N.Name;
				}) != 1)
		{
			const auto Path = OwnerPath(Context->Snapshot.GetDocument(), N.Id);
			Label = Path + L" : " + ComponentCatalog_.NodeDisplayName(N);
			if (Path.empty() ||
				std::count_if(Context->Ancestors.begin(), Context->Ancestors.end(),
					[&](const auto& Other)
					{
						return OwnerPath(Context->Snapshot.GetDocument(), Other) == Path &&
							Node(Context->Snapshot.GetDocument(), Other).Class == N.Class;
					}) > 1)
				Label += L" [" + Wide(N.Id) + L"]";
		}
		std::wstring Escaped;
		for (auto C : Label)
		{
			Escaped += C;
			if (C == L'&')
				Escaped += C;
		}
		AncestorActions_[I].Get()->Caption = L"Select '" + Escaped + L"'";
	}
	const bool PageContext = !PageTarget().first.empty();
	const bool TreeContext = !TreeTarget().empty();
	const bool FileContext = !FileDialogTarget().empty();
	for (const auto& [Count, Pages, Trees, Files, Menu] : ContextMenus_)
		if (Count == Context->Ancestors.size() && Pages == PageContext && Trees == TreeContext && Files == FileContext)
			ContextPopup_ = Menu;
	if (!ContextPopup_)
	{
		auto& Popup = CreateCommandPopup({});
		ContextPopup_ = TComponentRef<TPopupActionBar>(Popup);
		auto& Items = *Popup.ActionBar.Get();
		try
		{
			const auto AddSeparator = [&]
			{
				Items.AddItem().Caption = L"-";
			};
			AddCommandItem(Items, TCommand::BringFront);
			AddCommandItem(Items, TCommand::SendBack);
			if (TreeContext)
				AddCommandItem(Items, TCommand::TreeItems);
			if (FileContext)
				AddCommandItem(Items, TCommand::FileFilters);
			if (PageContext)
			{
				auto& Pages = Items.AddItem();
				Pages.Caption = L"Pages";
				for (auto Command : { TCommand::AddPage, TCommand::InsertPage, TCommand::DeletePage, TCommand::MovePageLeft, TCommand::MovePageRight,
						 TCommand::SetActivePage })
					AddCommandItem(Pages, Command);
			}
			if (!Context->Ancestors.empty())
			{
				AddSeparator();
				for (std::size_t I = 0; I < Context->Ancestors.size(); ++I)
					Items.AddItem().Action = AncestorActions_[I];
			}
			AddSeparator();
			AddCommandItem(Items, TCommand::Cut);
			AddCommandItem(Items, TCommand::Copy);
			AddCommandItem(Items, TCommand::Paste);
			AddSeparator();
			AddCommandItem(Items, TCommand::Delete);
			AddSeparator();
			AddCommandItem(Items, TCommand::Properties);
			ContextMenus_.emplace_back(Context->Ancestors.size(), PageContext, TreeContext, FileContext, ContextPopup_);
		}
		catch (...)
		{
			MenuCommands_->Erase(Items);
			Erase(Popup);
			throw;
		}
	}
}
