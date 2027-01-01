bool TDesignerShell::CanCopy()
{
	const auto Snapshot = Session_->GetSnapshot();
	const auto Selection = Session_->GetSelection();
	if (ClipboardSnapshot_ && &ClipboardSnapshot_.GetDocument() == &Snapshot.GetDocument() &&
		std::equal(Selection.begin(), Selection.end(), ClipboardSelection_.begin(), ClipboardSelection_.end()))
		return static_cast<bool>(ClipboardFragment_);
	std::vector<std::string> Ids(Selection.begin(), Selection.end());
	std::shared_ptr<const TFormFragment> Fragment;
	std::string Refusal;
	try
	{
		const auto Prepared = CopyComponents(*Session_);
		Fragment = std::make_shared<const TFormFragment>(Prepared);
	}
	catch (const std::invalid_argument& Error)
	{
		Refusal = Error.what();
	}
	catch (const TFormError& Error)
	{
		Refusal = Utf8(Diagnostic(Error));
	}
	ClipboardSnapshot_ = Snapshot;
	ClipboardSelection_.swap(Ids);
	ClipboardFragment_ = std::move(Fragment);
	ClipboardRefusal_.swap(Refusal);
	return static_cast<bool>(ClipboardFragment_);
}

void TDesignerShell::CopyOrCut(bool Cut)
{
	if (Cut && !CanDelete())
		throw std::invalid_argument("The selection cannot be cut.");
	if (!CanCopy())
		throw std::invalid_argument(ClipboardRefusal_);
	const auto Fragment = ClipboardFragment_;
	const auto Snapshot = Session_->GetSnapshot();
	const auto* Session = Session_.get();
	const std::vector<std::string> Selection(Session_->GetSelection().begin(), Session_->GetSelection().end());
	const auto Active = Canvas_->IsViewActive();
	const auto Generation = Canvas_->GetViewGeneration();
	const auto Self = Self_;
	const auto Bytes = WriteFragment(*Fragment, Catalog_, Dcl::Detail::AuthoringLimits, Session_->GetDocumentPolicy());
	Detail::ClipboardPublish(GetHandle(), ClipboardFormat_, Bytes);
	if (!Self)
		return;
	if (!Cut)
	{
		Status(L"Components copied.");
		return;
	}
	if (Session_.get() != Session || &Session_->GetSnapshot().GetDocument() != &Snapshot.GetDocument() ||
		!std::equal(Session_->GetSelection().begin(), Session_->GetSelection().end(), Selection.begin(), Selection.end()) ||
		Canvas_->GetViewGeneration() != Generation || Canvas_->IsViewActive() != Active)
	{
		Status(L"Components copied but not cut: the editing context changed.", TStatusKind::Error);
		return;
	}
	try
	{
		std::vector<std::string_view> Ids;
		for (const auto& N : Fragment->Nodes)
			if (N.InheritedFrom.empty())
				Ids.push_back(N.Id);
		DeleteComponents(Ids, {}, "Cut components");
		Status(L"Components cut.");
	}
	catch (const TFormError& Error)
	{
		OperationError_ = std::current_exception();
		Status(L"Components copied but not cut: " + Diagnostic(Error), TStatusKind::Error);
	}
	catch (const std::exception&)
	{
		OperationError_ = std::current_exception();
		Status(L"Components copied but not cut: " + ErrorText(OperationError_), TStatusKind::Error);
	}
}

void TDesignerShell::PasteClipboard()
{
	const auto Snapshot = Session_->GetSnapshot();
	const auto* Session = Session_.get();
	const auto Self = Self_;
	const std::vector<std::string> Selection(Session_->GetSelection().begin(), Session_->GetSelection().end());
	const auto Active = Canvas_->IsViewActive();
	const auto Generation = Canvas_->GetViewGeneration();
	const auto Bytes = Detail::ClipboardRead(GetHandle(), ClipboardFormat_, Dcl::Detail::AuthoringLimits.InputBytes);
	if (!Self)
		return;
	if (Session_.get() != Session || &Session_->GetSnapshot().GetDocument() != &Snapshot.GetDocument() ||
		!std::equal(Session_->GetSelection().begin(), Session_->GetSelection().end(), Selection.begin(), Selection.end()) ||
		Canvas_->GetViewGeneration() != Generation || Canvas_->IsViewActive() != Active)
		throw std::invalid_argument("Paste refused: the editing context changed.");
	const auto Fragment = ReadFragment(Bytes, Catalog_, Dcl::Detail::AuthoringLimits, Session_->GetDocumentPolicy());
	const auto Pasted = [&](const TPasteResult& Result, std::wstring Message)
	{
		for (std::size_t I = 0; I < Result.ClearedReferences.size(); ++I)
			Message += (I ? L", " : L" Cleared references: ") + Wide(Result.ClearedReferences[I]);
		Status(Message);
	};
	if (Fragment.VisualRoots.empty())
	{
		std::string OwnerId = Snapshot.GetDocument().GetData().Root;
		const bool Actions = std::any_of(Fragment.OwnershipRoots.begin(), Fragment.OwnershipRoots.end(),
			[&](const auto& Id)
			{
				return std::find_if(Fragment.Nodes.begin(), Fragment.Nodes.end(),
						   [&](const auto& N)
						   {
							   return N.Id == Id;
						   })
						   ->Class == "TAction";
			});
		const bool Menus = std::any_of(Fragment.OwnershipRoots.begin(), Fragment.OwnershipRoots.end(),
			[&](const auto& Id)
			{
				return std::find_if(Fragment.Nodes.begin(), Fragment.Nodes.end(),
						   [&](const auto& N)
						   {
							   return N.Id == Id;
						   })
						   ->Class == "TMenuItem";
			});
		const bool Nodes = std::any_of(Fragment.OwnershipRoots.begin(), Fragment.OwnershipRoots.end(),
			[&](const auto& Id)
			{
				return std::find_if(Fragment.Nodes.begin(), Fragment.Nodes.end(),
						   [&](const auto& N)
						   {
							   return N.Id == Id;
						   })
						   ->Class == "TTreeNode";
			});
		if (Nodes && (Actions || Menus))
			throw std::invalid_argument("Tree nodes require their own TreeView paste destination.");
		if (Nodes)
		{
			OwnerId = TreeTarget();
			if (OwnerId.empty())
				throw std::invalid_argument("Select one TreeView or its nodes to paste a closed node forest.");
		}
		if (Actions && Menus)
			throw std::invalid_argument("Actions and menu items require separate paste destinations.");
		if (Menus)
		{
			OwnerId = MenuOwner();
			if (OwnerId.empty())
				throw std::invalid_argument("Select a Main Menu, Context Menu, Submenu or one of their leaf items to paste menu items.");
		}
		if (Actions)
		{
			OwnerId = ActionOwner();
			if (OwnerId.empty())
				throw std::invalid_argument("Select an Action List or one of its actions to paste actions.");
		}
		Pasted(PasteComponents(*Session_, Fragment, {}, 0, 0, OwnerId), L"Components pasted.");
		return;
	}
	if (!Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ || !AdornmentError_.empty())
		throw std::invalid_argument("Visual paste requires an available preview; use Retry Preview or F5.");
	const auto& Document = Snapshot.GetDocument();
	const bool Structural = std::any_of(Fragment.VisualRoots.begin(), Fragment.VisualRoots.end(),
		[&](const auto& Id)
		{
			const auto& N = *std::find_if(Fragment.Nodes.begin(), Fragment.Nodes.end(),
				[&](const auto& V)
				{
					return V.Id == Id;
				});
			return !N.Opaque && !Detail::HasConfiguredGeometry(Detail::RequireEditingClass(Catalog_, N, "classify fragment geometry"));
		});
	if (Structural)
	{
		if (Selection.size() != 1 || !Detail::IsPageStack(Node(Document, Selection.front()).Class))
			throw std::invalid_argument("Select one Page Control to paste a structural sheet.");
		Pasted(PasteComponents(*Session_, Fragment, Selection.front(), 0, 0, Selection.front()), L"Pages pasted.");
		return;
	}
	std::vector<std::string> RootClasses;
	for (const auto& Root : Fragment.VisualRoots)
		RootClasses.push_back(std::ranges::find(Fragment.Nodes, Root, &TFormNode::Id)->Class);
	auto Id = PlacementContainer(Selection.empty() ? Document.GetData().Root : Selection.back(), RootClasses);
	for (;;)
	{
		const auto& N = Node(Document, Id);
		const auto& E = ComponentCatalog_.RequireNodeEntry(N, "read component presentation");
		bool Accepted = E.IsVisual() && E.Type->GetVisualCapabilities().AcceptsChildren;
		if (Accepted)
			for (const auto& Root : Fragment.VisualRoots)
			{
				const auto& Child = *std::find_if(Fragment.Nodes.begin(), Fragment.Nodes.end(),
					[&](const auto& N)
					{
						return N.Id == Root;
					});
				if (Child.Opaque)
					continue;
				try
				{
					ComponentCatalog_.RequireNodeEntry(Child, "read component presentation").Type->ValidateVisualParent(*E.Type);
				}
				catch (const std::invalid_argument&)
				{
					Accepted = false;
					break;
				}
			}
		if (Accepted)
			break;
		if (N.Parent.Id)
			Id = PlacementContainer(*N.Parent.Id, RootClasses);
		else if (Id != Document.GetData().Root)
			Id = Document.GetData().Root;
		else
			throw std::invalid_argument("No compatible paste container.");
	}
	RECT PixelClient{};
	const auto Window = Preview_.GetReference<TWinControl>(Id).Get()->GetHandle();
	if (!GetClientRect(Window, &PixelClient))
		throw std::system_error(GetLastError(), std::system_category(), "Paste destination bounds");
	const auto Client =
		PixelsToLogical(TPixelSize{ PixelClient.right, PixelClient.bottom }, *Preview_.GetReference<TWinControl>(Id).Get()->GetWindowDpi());
	Pasted(PasteComponents(*Session_, Fragment, Id, Client.Width, Client.Height), L"Components pasted.");
}
