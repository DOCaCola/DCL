std::pair<std::string, std::string> TDesignerShell::PageTarget() const
{
	const auto Selection = Session_->GetSelection();
	if (Selection.size() != 1)
		return {};
	const auto& D = Session_->GetSnapshot().GetDocument();
	auto Id = Selection.front();
	for (;;)
	{
		const auto& N = Node(D, Id);
		if (Detail::IsPageStack(N.Class))
			return { Id, {} };
		if (Detail::IsPageSheet(N.Class))
			return { *N.Parent.Id, Id };
		if (!N.Parent.Id)
			return {};
		Id = *N.Parent.Id;
	}
}

bool TDesignerShell::PageCommandAvailable(TCommand Command) const
{
	if (Busy_ || QuestionPhase_ != TQuestionPhase::Idle || ModalCommandDepth_ || !Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ ||
		!AdornmentError_.empty())
		return false;
	const auto [Control, Sheet] = PageTarget();
	if (Control.empty())
		return false;
	if (Command == TCommand::AddPage || Command == TCommand::InsertPage)
		return true;
	if (Sheet.empty())
		return false;
	const auto& D = Session_->GetSnapshot().GetDocument();
	if (Command == TCommand::DeletePage)
		return true;
	if (Command == TCommand::SetActivePage)
	{
		const auto& N = Node(D, Control);
		return std::get<TDocumentReference>(
				   Value(N, Detail::RequireEditingClass(Catalog_, N, "read component metadata"), Detail::ActivePageProperty(N.Class)))
				   .Id != Sheet;
	}
	const auto& Order = *std::find_if(D.GetData().ZOrder.begin(), D.GetData().ZOrder.end(),
		[&](const auto& O)
		{
			return O.Container == Control;
		});
	const auto At = std::find(Order.Children.begin(), Order.Children.end(), Sheet);
	return Command == TCommand::MovePageLeft ? At != Order.Children.begin() : At + 1 != Order.Children.end();
}

void TDesignerShell::DeleteComponents(std::span<const std::string_view> Ids, std::string_view ResultSelection, std::string_view Label)
{
	const auto Snapshot = Session_->GetSnapshot();
	const auto& D = Snapshot.GetDocument();
	const auto Removed = Detail::ComponentClosure(
		D, Catalog_, Ids, Detail::TClosureRelations::Visual | Detail::TClosureRelations::Logical, Detail::TClosureOrder::Document);
	std::string Next(ResultSelection);
	if (Next.empty() && Session_->GetSelection().size() == 1)
	{
		const auto& Selected = Node(D, Session_->GetSelection().front());
		if (Detail::IsPageSheet(Selected.Class) && std::find(Removed.begin(), Removed.end(), Selected.Id) != Removed.end())
		{
			Next = *Selected.Parent.Id;
			const auto& Order = *std::find_if(D.GetData().ZOrder.begin(), D.GetData().ZOrder.end(),
				[&](const auto& O)
				{
					return O.Container == Next;
				});
			const auto At = std::find(Order.Children.begin(), Order.Children.end(), Selected.Id);
			for (auto I = At + 1; I != Order.Children.end(); ++I)
				if (std::find(Removed.begin(), Removed.end(), *I) == Removed.end())
				{
					Next = *I;
					break;
				}
			if (Next == *Selected.Parent.Id)
				for (auto I = At; I != Order.Children.begin();)
				{
					--I;
					if (std::find(Removed.begin(), Removed.end(), *I) == Removed.end())
					{
						Next = *I;
						break;
					}
				}
		}
	}
	auto Edit = Session_->BeginEdit(std::string(Label));
	for (const auto& N : D.GetData().Nodes)
	{
		if (N.Opaque || std::find(Removed.begin(), Removed.end(), N.Id) != Removed.end())
			continue;
		const auto& Type = Catalog_.PropertyClass(D.GetData(), N);
		std::vector<TFormProperty> Cleared;
		for (const auto* Property : Type.GetEffectiveProperties())
		{
			if (Property->GetReferenceDeletion() != TReferenceDeletion::Clear)
				continue;
			const auto Reference = std::get<TDocumentReference>(Value(N, Type, Property->GetName()));
			if (Reference.Id && std::find(Removed.begin(), Removed.end(), *Reference.Id) != Removed.end())
				Cleared.emplace_back(Property->GetName(), TDocumentReference{});
		}
		if (!Cleared.empty())
			Edit.SetProperties(N.Id, Cleared);
	}
	Edit.Delete(Ids);
	if (!Next.empty())
		Edit.SetResultSelection(std::array<std::string_view, 1>{ Next });
	Session_->Commit(std::move(Edit));
}

void TDesignerShell::PerformPageCommand(TCommand Command)
{
	const auto [Control, Sheet] = PageTarget();
	if (Control.empty())
		return;
	const auto Snapshot = Session_->GetSnapshot();
	const auto& D = Snapshot.GetDocument();
	const auto& O = *std::find_if(D.GetData().ZOrder.begin(), D.GetData().ZOrder.end(),
		[&](const auto& V)
		{
			return V.Container == Control;
		});
	if (Command == TCommand::DeletePage)
	{
		if (!Sheet.empty())
			DeleteComponents(std::array<std::string_view, 1>{ Sheet }, {}, "Delete Page");
		return;
	}
	if (Command == TCommand::SetActivePage)
	{
		const auto& Stack = Node(D, Control);
		const auto Key = Detail::ActivePageProperty(Stack.Class);
		if (Sheet.empty() || std::get<TDocumentReference>(Value(Stack, *Catalog_.Find(Stack.Class), Key)).Id == Sheet)
			return;
		auto Edit = Session_->BeginEdit("Set as Active Page");
		Edit.SetProperties(Control, std::array{ TFormProperty(Key, TDocumentReference(Sheet)) });
		Session_->Commit(std::move(Edit));
		return;
	}
	if (Command == TCommand::AddPage || Command == TCommand::InsertPage)
	{
		const auto& E = ComponentCatalog_.Find(Detail::SheetClass(Node(D, Control).Class));
		const auto Position = Command == TCommand::InsertPage && !Sheet.empty()
			? static_cast<std::size_t>(std::find(O.Children.begin(), O.Children.end(), Sheet) - O.Children.begin())
			: O.Children.size();
		auto Edit = Session_->BeginEdit(Command == TCommand::AddPage ? "Add Page" : "Insert Page");
		const auto Id = Edit.Insert(
			E.Type->GetName(), Control, Control, E.NameSeed, true, std::array{ TFormProperty("Caption", Utf8(E.PlacementCaption)) }, {}, Position);
		Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
		Session_->Commit(std::move(Edit));
		return;
	}
	if (Sheet.empty())
		return;
	auto Order = O.Children;
	const auto At = std::find(Order.begin(), Order.end(), Sheet);
	if (Command == TCommand::MovePageLeft)
	{
		if (At == Order.begin())
			return;
		std::iter_swap(At, At - 1);
	}
	else
	{
		if (At + 1 == Order.end())
			return;
		std::iter_swap(At, At + 1);
	}
	auto Edit = Session_->BeginEdit(Command == TCommand::MovePageLeft ? "Move Page Left" : "Move Page Right");
	std::vector<std::string_view> Views(Order.begin(), Order.end());
	Edit.Reorder(Control, Views);
	Session_->Commit(std::move(Edit));
}

void TDesignerShell::RevealPages(std::string_view Id)
{
	if (!Preview_ || Id.empty())
		return;
	const auto& D = Session_->GetSnapshot().GetDocument();
	if (Node(D, Id).Class == "TTreeNode")
		for (const auto& Owning : D.GetData().Nodes)
			if (std::find(Owning.Components.begin(), Owning.Components.end(), Id) != Owning.Components.end())
			{
				Id = Owning.Id;
				break;
			}
	std::vector<std::string> Ancestors;
	auto Current = std::string(Id);
	for (;;)
	{
		const auto& N = Node(D, Current);
		if (Detail::IsPageSheet(N.Class) && HasActualPreview(N.Id))
			Ancestors.push_back(Current);
		if (!N.Parent.Id)
			break;
		Current = *N.Parent.Id;
	}
	if (Ancestors.empty())
		return;
	auto Choices = PreviewPages_;
	std::vector<TComponentRef<TTabSheet>> Sheets;
	Sheets.reserve(Ancestors.size());
	for (auto I = Ancestors.rbegin(); I != Ancestors.rend(); ++I)
	{
		const auto& N = Node(D, *I);
		const auto At = std::find_if(Choices.begin(), Choices.end(),
			[&](const auto& P)
			{
				return P.first == *N.Parent.Id;
			});
		if (At == Choices.end())
			Choices.emplace_back(*N.Parent.Id, N.Id);
		else
			At->second = N.Id;
		Sheets.push_back(Preview_.GetReference<TTabSheet>(N.Id));
	}
	Detail::PreviewPages(Sheets);
	PreviewPages_.swap(Choices);
}

void TDesignerShell::RestorePages()
{
	const auto& D = Session_->GetSnapshot().GetDocument();
	auto Choices = PreviewPages_;
	std::erase_if(Choices,
		[&](const auto& P)
		{
			return std::none_of(D.GetData().Nodes.begin(), D.GetData().Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == P.second && Detail::IsPageSheet(N.Class) && N.Parent.Id == P.first && HasActualPreview(N.Id);
				});
		});
	std::vector<TComponentRef<TTabSheet>> Sheets;
	Sheets.reserve(Choices.size());
	for (const auto& P : Choices)
		Sheets.push_back(Preview_.GetReference<TTabSheet>(P.second));
	Detail::PreviewPages(Sheets);
	PreviewPages_.swap(Choices);
	RevealPages(Session_->GetSelection().empty() ? std::string_view{} : Session_->GetSelection().back());
}
