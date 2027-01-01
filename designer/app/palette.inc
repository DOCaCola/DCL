class TDesignerList final : public TListView
{
public:
	TDesignerList(TConstructionKey Key, TDesignerShell& Shell, TListViewStyle Style = TListViewStyle::Report)
		: TListView(Key, Style)
		, Shell_(Shell)
	{
		if (Style == TListViewStyle::Report)
			SetShowColumnHeaders(false);
	}

protected:
	UINT GetDialogCode() const override
	{
		const auto* Shell = Shell_.Get();
		return Shell && !Shell->ArmedClass_.empty() ? DLGC_WANTMESSAGE : 0;
	}

	bool Input(const TCustomInput& Value) override
	{
		auto* Shell = Shell_.Get();
		if (Value.Kind == TCustomInputKind::KeyDown && Value.Key == VK_ESCAPE && Shell && !Shell->ArmedClass_.empty())
		{
			Shell->Execute(TDesignerShell::TCommand::Pointer);
			return true;
		}
		return false;
	}

private:
	TComponentRef<TDesignerShell> Shell_;
};

HCURSOR TCanvas::GetDesignCursor() const
{
	const auto* Shell = Shell_.Get();
	return LoadCursorW(nullptr, Shell && !Shell->ArmedClass_.empty() ? IDC_CROSS : IDC_ARROW);
}

namespace
{
	constexpr std::string_view AllClassPrefix = "#all:";

	std::string_view ToolboxClass(std::string_view Row)
	{
		if (Row == "#pointer")
			return {};
		if (Row.starts_with(AllClassPrefix))
			Row.remove_prefix(AllClassPrefix.size());
		return Row;
	}

	std::vector<std::wstring_view> ToolboxWords(std::wstring_view Filter)
	{
		std::vector<std::wstring_view> Words;
		while (!Filter.empty())
		{
			const auto Start = Filter.find_first_not_of(L" \t\r\n");
			if (Start == Filter.npos)
				break;
			Filter.remove_prefix(Start);
			const auto End = Filter.find_first_of(L" \t\r\n");
			Words.push_back(Filter.substr(0, End));
			Filter.remove_prefix(Words.back().size());
		}
		return Words;
	}

	std::optional<std::wstring> ToolboxMatch(const TDesignerComponentEntry& Entry, std::span<const std::wstring_view> Words)
	{
		const auto ClassName = Wide(Entry.Type->GetName());
		std::wstring Reason;
		for (auto Word : Words)
		{
			const bool TagOnly = Word.starts_with(L'#');
			if (TagOnly)
				Word.remove_prefix(1);
			const auto Matches = [&](std::wstring_view Text)
			{
				if (Word.empty())
					return true;
				return FindStringOrdinal(TagOnly ? FIND_STARTSWITH : FIND_FROMSTART, Text.data(), static_cast<int>(Text.size()), Word.data(),
						   static_cast<int>(Word.size()), TRUE) >= 0;
			};
			if (!TagOnly)
			{
				if (Matches(Entry.DisplayName) || Matches(ClassName))
					continue;
				const auto Keyword = std::ranges::find_if(Entry.Keywords, Matches);
				if (Keyword != Entry.Keywords.end())
				{
					if (Reason.empty())
						Reason = *Keyword;
					continue;
				}
			}
			const auto Tag = std::ranges::find_if(Entry.Tags, Matches);
			if (Tag == Entry.Tags.end())
				return std::nullopt;
			if (Reason.empty())
				Reason = L"#" + *Tag;
		}
		return Reason;
	}

	std::wstring ToolboxTerms(const std::vector<std::wstring>& Terms, std::wstring_view Prefix, std::wstring_view Separator)
	{
		std::wstring Text;
		for (const auto& Term : Terms)
		{
			if (!Text.empty())
				Text += Separator;
			Text += Prefix;
			Text += Term;
		}
		return Text;
	}

	std::wstring TagMarkup(const std::vector<std::wstring>& Tags)
	{
		std::wstring Text;
		for (std::size_t Index = 0; Index < Tags.size(); ++Index)
		{
			if (!Text.empty())
				Text += L"   ";
			const std::wstring Anchor = L"<a id=\"" + std::to_wstring(Index) + L"\">";
			Text += Anchor + L"#";
			// SysLink uses mnemonic ampersands and recognizes anchor markup inside the caption.
			for (const auto C : Tags[Index])
			{
				Text += C;
				if (C == L'&')
					Text += L'&';
				if (C == L'<')
					Text += L"</a>" + Anchor;
			}
			Text += L"</a>";
		}
		return Text;
	}
}

void TDesignerShell::BuildToolbox()
{
	const std::wstring Filter(ToolboxFilter_->GetText());
	const auto Words = ToolboxWords(Filter);
	const bool Module = IsModule();
	std::vector<const TDesignerComponentEntry*> Entries;
	std::unordered_map<const TDesignerComponentEntry*, std::wstring> Reasons;
	for (std::size_t I = 0; I < ComponentCatalog_.GetCount(); ++I)
	{
		const auto& E = ComponentCatalog_.GetEntry(I);
		if (!E.IsPlaceable())
			continue;
		if (auto Reason = ToolboxMatch(E, Words))
		{
			Entries.push_back(&E);
			Reasons.emplace(&E, std::move(*Reason));
		}
	}
	const auto Row = [&](const TDesignerComponentEntry& Entry, std::string Key, const std::string& Group)
	{
		const auto& Reason = Reasons.at(&Entry);
		TListViewItem Item{ std::move(Key), Entry.DisplayName, Group, Entry.ImageIndex, {}, ToolboxTerms(Entry.Tags, L"#", L"  "),
			Reason.empty() ? L"" : L"· " + Reason };
		Item.Enabled = !Module || AllowedInModule(Entry);
		return Item;
	};
	std::sort(Entries.begin(), Entries.end(),
		[](const auto* A, const auto* B)
		{
			const auto Order = CompareStringOrdinal(
				A->DisplayName.data(), static_cast<int>(A->DisplayName.size()), B->DisplayName.data(), static_cast<int>(B->DisplayName.size()), TRUE);
			if (!Order)
				throw std::system_error(GetLastError(), std::system_category(), "Toolbox label comparison");
			return Order == CSTR_EQUAL ? A->Type->GetName() < B->Type->GetName() : Order == CSTR_LESS_THAN;
		});

	// Preserve the unfiltered expansion state while search shows matching items on every page.
	if (!Words.empty() && !ToolboxCollapsedPages_)
	{
		ToolboxCollapsedPages_.emplace();
		for (const auto& Page : Toolbox_->GetGroups().GetValues())
			if (Toolbox_->GetGroupCollapsed(Page.Key))
				ToolboxCollapsedPages_->insert(Page.Key);
	}
	const auto Group = [&](std::string Key, std::wstring_view Title, bool InitiallyCollapsed = false)
	{
		const bool Collapsed = Words.empty() && (ToolboxCollapsedPages_ ? ToolboxCollapsedPages_->contains(Key) : InitiallyCollapsed);
		return TListViewGroup{ std::move(Key), std::wstring(Title), true, Collapsed };
	};
	std::vector<TListViewGroup> Groups{ Group("#all", L"All Components", true) };
	const auto All = Groups.front().Key;
	std::vector<TListViewItem> Items{ { "#pointer", L"Pointer", "page:Common Controls", ComponentCatalog_.GetCount() } };

	// Sort pages independently of rows. A package can supply several classes on its own page.
	struct TPage
	{
		std::uint64_t Order;
		std::wstring_view Title;
		std::vector<const TDesignerComponentEntry*> Entries;
	};

	std::vector<TPage> Pages{ { 0, L"Common Controls", {} } };
	for (const auto* Entry : Entries)
	{
		auto Page = std::ranges::find(Pages, Entry->Category, &TPage::Title);
		if (Page == Pages.end())
		{
			Pages.push_back({ Entry->CategoryOrder, Entry->Category, { Entry } });
		}
		else
		{
			Page->Order = std::min(Page->Order, Entry->CategoryOrder);
			Page->Entries.push_back(Entry);
		}
	}
	std::ranges::sort(Pages, {},
		[](const TPage& Page)
		{
			return std::pair{ Page.Order, Page.Title };
		});
	for (const auto& Page : Pages)
	{
		if (Module &&
			std::ranges::none_of(Page.Entries,
				[](const auto* Entry)
				{
					return AllowedInModule(*Entry);
				}))
			continue;
		const auto& G = Groups.emplace_back(Group("page:" + Utf8(Page.Title), Page.Title));
		for (const auto* E : Page.Entries)
			Items.push_back(Row(*E, std::string(E->Type->GetName()), G.Key));
	}
	if (Module)
		Items.front().GroupKey = Groups.size() > 1 ? Groups[1].Key : All;
	for (const auto* E : Entries)
		Items.push_back(Row(*E, std::string(AllClassPrefix) + std::string(E->Type->GetName()), All));

	const std::string Selected(Toolbox_->GetSelectedKey());
	Toolbox_->SetData(Toolbox_->GetColumns(), TListItemCollection(Items), TListGroupCollection(Groups));
	if (!ArmedClass_.empty() && Toolbox_->FindItem(ArmedClass_))
	{
		Toolbox_->SetSelectedKey(ToolboxClass(Selected) == ArmedClass_ ? Selected : ArmedClass_);
	}
	else
	{
		CancelArmed();
	}
	if (ToolboxCollapsedPages_)
	{
		for (const auto& Page : Groups)
		{
			if (Toolbox_->GetGroupCollapsed(Page.Key) != Page.Collapsed)
				Toolbox_->SetGroupCollapsed(Page.Key, Page.Collapsed);
		}
		if (Words.empty())
			ToolboxCollapsedPages_.reset();
	}
}

void TDesignerShell::UpdateToolboxDetails(const TDesignerComponentEntry& Entry)
{
	ToolboxName_->Caption = Entry.DisplayName;
	ToolboxType_->Caption = Wide(Entry.Type->GetName());
	ToolboxTags_->Caption = TagMarkup(Entry.Tags);
	ToolboxTags_->Visible = !Entry.Tags.empty();
	const auto Aliases = ToolboxTerms(Entry.Keywords, L"", L", ");
	ToolboxKeywords_->Caption = Aliases.empty() ? L"" : L"Also found as: " + Aliases;
	ToolboxDetails_->Visible = true;
}

void TDesignerShell::SetArmed(std::string_view Class)
{
	const auto& E = ComponentCatalog_.Find(Class);
	if (!E.IsPlaceable() || (IsModule() && !AllowedInModule(E)))
		throw std::logic_error("The form root cannot be armed from the toolbox.");
	if (ArmedClass_ != Class || !ToolboxDetails_->GetVisible())
		UpdateToolboxDetails(E);
	if (ArmedClass_ != Class)
		Advance(ToolRevision_);
	ArmedClass_ = Class;
	StatusDirty_ = true;
	RestorePending_ = true;
	if (E.IsVisual() && (!Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ || !AdornmentError_.empty()))
		Status(E.DisplayName + L" armed. Placement waits for the preview; use Retry Preview or F5.");
	else
		Status(E.DisplayName + L" armed. Click a container" + (E.IsVisual() ? std::wstring(L".") : std::wstring(L" or the component tray.")));
}

void TDesignerShell::CancelArmed()
{
	ToolboxDetails_->Visible = false;
	if (!ArmedClass_.empty())
	{
		Advance(ToolRevision_);
		ArmedClass_.clear();
		StatusDirty_ = true;
	}
	if (Toolbox_->FindItem("#pointer") && Toolbox_->GetSelectedKey() != "#pointer")
		Toolbox_->SetSelectedKey("#pointer");
	RestorePending_ = true;
}

void TDesignerShell::ToolboxSelect()
{
	const std::string Key(Toolbox_->GetSelectedKey());
	Attempt();
	if (Busy_ || NativeAdornmentWork_ || QuestionPhase_ != TQuestionPhase::Idle)
	{
		Toolbox_->SetSelectedKey(ArmedClass_.empty() ? std::string_view("#pointer") : std::string_view(ArmedClass_));
		return;
	}
	TWork Work(*this);
	if (Key.empty() || Key == "#pointer")
	{
		CancelArmed();
		Status(L"Pointer selected.");
	}
	else
		SetArmed(ToolboxClass(Key));
}

std::string TDesignerShell::PlacementContainer(std::string Id, std::span<const std::string> Classes) const
{
	const auto Snapshot = Session_->GetSnapshot();
	const auto& Document = Snapshot.GetDocument();
	if (Id.empty())
		Id = Document.GetData().Root;
	for (;;)
	{
		const auto& N = Node(Document, Id);
		(void)Detail::RequireEditingClass(Catalog_, N, "place components");
		if (!HasActualPreview(Id))
			throw std::invalid_argument(PreviewEntry(PreviewEntries_, Id).Reason);
		const auto& E = ComponentCatalog_.RequireNodeEntry(N, "read component presentation");
		const auto Places = [&](std::string_view Class)
		{
			return std::ranges::find(Classes, Class) != Classes.end();
		};
		// The application menu and the Quick Access Toolbar go on the ribbon itself,
		// also when the target is one of its pages.
		const bool RibbonBar = Places("TRibbonApplicationMenuBar") || Places("TRibbonQuickAccessToolbar");
		if (RibbonBar && N.Class == "TRibbon")
			return Id;
		if (RibbonBar && N.Parent.Id)
		{
			Id = *N.Parent.Id;
			continue;
		}
		if (Detail::IsPageStack(N.Class))
		{
			const auto Active = Preview_.GetReference<TPageControl>(Id).Get()->GetActivePage();
			if (!Active)
				throw std::invalid_argument("Add a page before placing components in this Page Control.");
			for (const auto& Sheet : Document.GetData().Nodes)
				if (Detail::IsPageSheet(Sheet.Class) && HasActualPreview(Sheet.Id) &&
					Preview_.GetReference<TTabSheet>(Sheet.Id).GetIdentity() == Active.GetIdentity())
					return Sheet.Id;
			throw std::logic_error("Active preview page is outside the document.");
		}
		if (Places("TCategoryPanel") && N.Parent.Id && !E.Type->IsA(TCategoryPanelGroup::StaticIdentity()))
		{
			Id = *N.Parent.Id;
			continue;
		}
		if (E.IsVisual() && E.Type->GetVisualCapabilities().AcceptsChildren && Preview_.GetReference<TWinControl>(Id))
			return Id;
		if (!N.HasParent || !N.Parent.Id)
			Id = Document.GetData().Root;
		else
			Id = *N.Parent.Id;
	}
}

std::string TDesignerShell::AttachRibbonBar(TDocumentEdit& Edit, const std::string& Ribbon, const std::string& Bar)
{
	const auto& Document = Edit.GetDocument();
	auto Manager = std::get<TDocumentReference>(Value(Node(Document, Ribbon), *Catalog_.Find("TRibbon"), "ActionManager")).Id;
	if (!Manager)
	{
		const auto& Nodes = Document.GetData().Nodes;
		const auto Existing = std::ranges::find(Nodes, "TActionManager", &TFormNode::Class);
		Manager = Existing == Nodes.end() ? Edit.Insert("TActionManager", Document.GetData().Root, {}, "ActionManager") : Existing->Id;
		Edit.SetProperties(Ribbon, std::array{ TFormProperty("ActionManager", TDocumentReference(*Manager)) });
	}
	const auto Items = Edit.Insert("TActionBarItem", *Manager, {}, "ActionBar");
	Edit.SetProperties(Bar, std::array{ TFormProperty("ActionBar", TDocumentReference(Items)) });
	return Items;
}

std::string TDesignerShell::DropContainer(POINT Point, std::string_view Class, std::string_view Moved) const
{
	auto Id = HitVisual(Point);
	if (Id.empty())
		return {};
	const auto Snapshot = Session_->GetSnapshot();
	const auto& Document = Snapshot.GetDocument();
	if (!Moved.empty())
	{
		for (std::optional<std::string> Ancestor = Id; Ancestor; Ancestor = Node(Document, *Ancestor).Parent.Id)
		{
			if (*Ancestor == Moved)
			{
				Id = *Node(Document, Moved).Parent.Id;
				break;
			}
		}
	}
	const auto Container = PlacementContainer(Id, std::array{ std::string(Class) });
	if (Detail::IsPageSheet(Node(Document, Container).Class))
	{
		const auto Content = NativeRect(*Preview_.GetReference<TWinControl>(Container).Get(), *Canvas_, true);
		if (!Content || !Content->Contains(Point))
			throw std::invalid_argument("Place components inside the page content area.");
	}
	return Container;
}

TLogicalPoint TDesignerShell::DropPosition(const TWinControl& Container, POINT Point) const
{
	const auto Local = MapPoint(Canvas_->GetHandle(), Container.GetHandle(), Point);
	const auto Content = Detail::TScrollingAccess::ContentPoint(Container, TPixelPoint{ Local.x, Local.y }, *Container.GetWindowDpi());
	const auto Grid = GeometryGrid();
	const auto X = SnapCoordinate(Content.X, Grid);
	const auto Y = SnapCoordinate(Content.Y, Grid);
	if (X < INT_MIN || X > INT_MAX || Y < INT_MIN || Y > INT_MAX)
		throw std::out_of_range("The drop position exceeds the document range.");
	return { static_cast<int>(X), static_cast<int>(Y) };
}

POINT TDesignerShell::ContentCanvasPoint(const TWinControl& Container, TLogicalPoint Position) const
{
	const auto Dpi = *Container.GetWindowDpi();
	const auto Pixels = LogicalToPixels(Position, Dpi);
	const auto Offset = Detail::TScrollingAccess::OffsetPixels(Container, Dpi);
	return MapPoint(Container.GetHandle(), Canvas_->GetHandle(), { Pixels.X - Offset.X, Pixels.Y - Offset.Y });
}

TDesignerShell::TDropSlot TDesignerShell::DropSlot(const TWinControl& Container, TPixelPoint Local)
{
	TDropSlot Slot;
	Slot.Index = Detail::TControlAccess::ChildInsertionIndex(Container, Local);
	if (const auto* Grid = GridParent(Container))
		Slot.Cell = Grid->CellAt(Local);
	return Slot;
}

void TDesignerShell::ClaimGridCell(TDocumentEdit& Edit, std::string_view Container, std::string_view Id, TGridCell Cell)
{
	if (Cell.Column < 0 || Cell.Row < 0)
		return;
	const auto& Data = Edit.GetDocument().GetData();
	const auto Free = std::none_of(Data.Nodes.begin(), Data.Nodes.end(),
		[&](const auto& N)
		{
			return N.Parent.Id == Container && N.Id != Id && !N.Opaque && Detail::CellsOverlap(Cell, Detail::DocumentCell(N));
		});
	if (Free)
		Edit.SetProperties(Id, std::array{ TFormProperty("Column", std::int64_t{ Cell.Column }), TFormProperty("Row", std::int64_t{ Cell.Row }) });
}

void TDesignerShell::InsertComponent(const TDesignerComponentEntry& E, std::string_view Container, TLogicalPoint Position)
{
	const auto Snapshot = Session_->GetSnapshot();
	const auto& Root = Snapshot.GetDocument().GetData().Root;
	std::vector<TFormProperty> Patch(0);
	std::optional<std::string_view> VisualParent;
	if (E.IsVisual())
	{
		if (!Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ || !AdornmentError_.empty() || Container.empty())
			throw std::invalid_argument("Visual placement requires an available container.");
		if (auto* Target = PreviewVisual(PreviewReference(Container)); Target && Target->GetClassIdentity().IsA(TSplitContainer::StaticIdentity()))
		{
			const auto* Split = static_cast<TSplitContainer*>(Target);
			const auto& Parts = Node(Snapshot.GetDocument(), Container).Components;
			const auto& Second = Split->GetPanel2();
			const auto Bounds = *Second.GetNativeBounds();
			const auto Origin = PixelsToLogical(TPixelPoint{ Bounds.Left, Bounds.Top }, *Split->GetWindowDpi());
			const bool Trailing = Split->GetOrientation() == TSplitOrientation::Vertical ? Position.X >= Origin.X : Position.Y >= Origin.Y;
			Container = Parts[Trailing ? 1 : 0];
			const auto Pane = *(Trailing ? Second : Split->GetPanel1()).GetNativeBounds();
			const auto Offset = PixelsToLogical(TPixelPoint{ Pane.Left, Pane.Top }, *Split->GetWindowDpi());
			Position = { std::max(0, Position.X - Offset.X), std::max(0, Position.Y - Offset.Y) };
		}
		VisualParent = Container;
		auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(*E.Type->FindDefault("Geometry")));
		Geometry.Position = Position;
		Patch.emplace_back("Geometry", TControlGeometry{ Geometry });
		if (E.Type->FindProperty("Caption"))
			Patch.emplace_back("Caption", Utf8(E.PlacementCaption));
	}
	std::string OwnerId = Root;
	if (E.IsVisual())
		for (auto Id = std::string(Container);;)
		{
			const auto& N = Node(Snapshot.GetDocument(), Id);
			if (N.Frame || !N.InheritedFrom.empty())
			{
				OwnerId = Root;
				break;
			}
			if (Detail::IsPageSheet(N.Class))
				OwnerId = Container;
			if (!N.Parent.Id)
				break;
			Id = *N.Parent.Id;
		}
	TDropSlot Slot;
	if (VisualParent)
	{
		if (auto* Control = PreviewVisual(PreviewReference(Container)); Control && Detail::TControlAccess::IsWindowed(*Control))
		{
			const auto& Panel = static_cast<const TWinControl&>(*Control);
			Slot = DropSlot(Panel, LogicalToPixels(Position, Panel.GetWindowDpi().value()));
		}
	}
	std::optional<std::filesystem::path> Source;
	std::optional<TFormDocument> Frame;
	if (E.Type->GetVisualCapabilities().Frame)
	{
		TModalCommandScope Modal(*this);
		Source = FramePathDecision_ ? FramePathDecision_() : OpenDialog_->Execute(*this);
		if (!Source)
		{
			CancelArmed();
			return;
		}
		Frame = ReadFormFile(*Source, Catalog_, Dcl::Detail::AuthoringLimits, TFormDocumentPolicy::DesignerPreserveUnknown);
		ResolveDesignerModules(*Frame, std::filesystem::absolute(*Source), Catalog_);
	}
	auto Edit = Session_->BeginEdit("Insert " + Utf8(E.DisplayName));
	const auto Id = Edit.Insert(E.Type->GetName(), OwnerId, VisualParent, E.NameSeed, true, Patch, {}, Slot.Index);
	if (Frame)
	{
		const auto Directory = SavedPath_.empty() ? std::filesystem::current_path() : std::filesystem::absolute(SavedPath_).parent_path();
		const auto Relative = std::filesystem::absolute(*Source).lexically_relative(Directory);
		if (Relative.empty())
			throw std::invalid_argument("The frame and host must share a filesystem root.");
		Edit.SetFrameDefinition(Id, std::filesystem::absolute(*Source), Utf8(Relative.generic_wstring()), *Frame, Position);
	}
	if (E.Type->IsA(TSplitContainer::StaticIdentity()))
	{
		Edit.Insert("TPanel", Id, Id, "Panel1", false);
		Edit.Insert("TPanel", Id, Id, "Panel2", false);
	}
	if (E.Type->IsA(TNotebook::StaticIdentity()) || E.Type->GetName() == "TRibbon")
	{
		const auto& Sheet = ComponentCatalog_.Find(Detail::SheetClass(E.Type->GetName()));
		Edit.Insert(Sheet.Type->GetName(), Id, Id, Sheet.NameSeed, true, std::array{ TFormProperty("Caption", std::string("Default")) });
	}
	if (E.Type->GetName() == "TRibbonGroup")
	{
		const auto& Page = Node(Snapshot.GetDocument(), Container);
		if (Page.Class != "TRibbonPage")
			throw std::invalid_argument("Place a ribbon group on a ribbon page.");
		AttachRibbonBar(Edit, *Page.Parent.Id, Id);
	}
	const bool Menu = E.Type->GetName() == "TRibbonApplicationMenuBar";
	if (Menu || E.Type->GetName() == "TRibbonQuickAccessToolbar")
	{
		if (Node(Snapshot.GetDocument(), Container).Class != "TRibbon")
			throw std::invalid_argument("Place this bar on a ribbon.");
		const auto Items = AttachRibbonBar(Edit, std::string(Container), Id);
		// The application button is the menu's root action client; its children form the menu.
		if (Menu)
			Edit.Insert("TActionClientItem", Items, {}, "Client", true,
				std::array{ TFormProperty("Caption", std::string("File")), TFormProperty("KeyTip", std::string("F")) });
	}
	if (E.Type->GetName() == "TRibbonComboBox" || E.Type->GetName() == "TRibbonSpinEdit")
	{
		const auto& Group = Node(Snapshot.GetDocument(), Container);
		if (Group.Class != "TRibbonGroup")
			throw std::invalid_argument("Place a ribbon editor on a ribbon group.");
		const auto Items = std::get<TDocumentReference>(Value(Group, *Catalog_.Find("TRibbonGroup"), "ActionBar")).Id;
		if (!Items)
			throw std::invalid_argument("Link the ribbon group to an action bar first.");
		Edit.Insert("TActionClientItem", *Items, {}, "Client", true, std::array{ TFormProperty("Control", TDocumentReference(Id)) });
	}
	ClaimGridCell(Edit, Container, Id, Slot.Cell);
	Detail::AdoptChildren(Edit, Catalog_, std::array{ Id });
	Session_->Commit(std::move(Edit));
	Session_->Select(std::array<std::string_view, 1>{ Id });
	CancelArmed();
	Status(E.DisplayName + L" placed.");
}

void TDesignerShell::PlaceAt(const TDesignerComponentEntry& Entry, POINT Point)
{
	if (!Entry.IsVisual())
	{
		InsertComponent(Entry);
		return;
	}
	const auto ContainerId = DropContainer(Point, Entry.Type->GetName());
	if (ContainerId.empty())
		throw std::invalid_argument("Choose a container in the form.");
	const auto& Container = *Preview_.GetReference<TWinControl>(ContainerId).Get();
	InsertComponent(Entry, ContainerId, DropPosition(Container, Point));
}

// Double-click or Enter places at the next free default position in the selected container.
void TDesignerShell::ToolboxActivate()
{
	const std::string Key(ToolboxClass(Toolbox_->GetActivatedKey()));
	if (Key.empty())
		return;
	Attempt();
	if (Busy_ || QuestionPhase_ != TQuestionPhase::Idle)
		return;
	TWork Work(*this);
	try
	{
		if (!AcceptPendingProperty())
			return;
		const auto& E = ComponentCatalog_.Find(Key);
		if (!E.IsVisual())
		{
			InsertComponent(E);
			return;
		}
		const auto Container = PlacementContainer(Display_.SelectedId, std::array{ Key });
		TLogicalPoint Position{ 12, 12 };
		const auto Snapshot = Session_->GetSnapshot();
		const auto& Document = Snapshot.GetDocument();
		for (;;)
		{
			const bool Occupied = std::any_of(Document.GetData().Nodes.begin(), Document.GetData().Nodes.end(),
				[&](const auto& N)
				{
					if (N.Opaque || !N.HasParent || !N.Parent.Id || *N.Parent.Id != Container)
						return false;
					const auto& Type = *ComponentCatalog_.RequireNodeEntry(N, "read component presentation").Type;
					return Detail::HasConfiguredPosition(Type) &&
						std::get<TChildGeometry>(std::get<TControlGeometry>(Value(N, Type, "Geometry"))).Position == Position;
				});
			if (!Occupied)
				break;
			if (Position.X > INT_MAX - 12 || Position.Y > INT_MAX - 12)
				throw std::overflow_error("Placement offset exhausted.");
			Position.X += 12;
			Position.Y += 12;
		}
		InsertComponent(E, Container, Position);
	}
	catch (const std::invalid_argument&)
	{
		OperationError_ = std::current_exception();
		Status(ErrorText(OperationError_), TStatusKind::Error);
	}
	catch (const TFormError& Error)
	{
		OperationError_ = std::current_exception();
		Status(Diagnostic(Error), TStatusKind::Error);
	}
}

void TDesignerShell::ToolboxDrag()
{
	const std::string Row(Toolbox_->GetDraggedKey());
	const std::string Key(ToolboxClass(Row));
	if (Key.empty())
		return;
	Attempt();
	if (Busy_ || NativeAdornmentWork_ || QuestionPhase_ != TQuestionPhase::Idle)
		return;
	TWork Work(*this);
	if (!AcceptPendingProperty())
		return;
	if (ArmedClass_ != Key)
	{
		Toolbox_->SetSelectedKey(Row);
		SetArmed(Key);
	}
	if (!Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ || !AdornmentError_.empty() || !IsWindowVisible(Canvas_->GetHandle()) ||
		!IsWindowEnabled(Canvas_->GetHandle()))
		return;
	// The drag keeps one empty adornment plane for its feedback. Nothing may
	// rebind the plane until the release, because a rebind ends the capture.
	ToolDrag_ = true;
	RestoreAdornment();
	if (!Scene_.AdornmentView)
	{
		ToolDrag_ = false;
		return;
	}
	RestorePending_ = false;
	Canvas_->BeginCapture();
	CheckLive();
	if (GetCapture() != Canvas_->GetHandle())
	{
		CancelGesture();
		return;
	}
	Status(ComponentCatalog_.Find(Key).DisplayName + L": release over a container to place it, Escape to cancel.");
}

void TDesignerShell::ToolDragPointer(const TDesignInput& Input)
{
	if (ArmedClass_.empty() || !Scene_.AdornmentView || Input.Generation != Scene_.NativeGeneration || GetCapture() != Canvas_->GetHandle())
	{
		CancelGesture();
		return;
	}
	const auto& Entry = ComponentCatalog_.Find(ArmedClass_);
	const auto Point = MapPoint(HWND_DESKTOP, Canvas_->GetHandle(), { Input.ScreenPosition.X, Input.ScreenPosition.Y });
	const auto& View = *Scene_.AdornmentView;
	std::string Target;
	std::wstring Refusal;
	std::vector<Detail::TDesignAdornmentCell> Cells(0);
	try
	{
		if (Entry.IsVisual())
		{
			Target = DropContainer(Point, Entry.Type->GetName());
		}
		else
		{
			Target = HitVisual(Point);
		}
		if (!Target.empty() && Entry.IsVisual())
		{
			const auto& TargetNode = Node(Session_->GetSnapshot().GetDocument(), Target);
			Entry.Type->ValidateVisualParent(Detail::RequireEditingClass(Catalog_, TargetNode, "place components"));
			const auto& Container = *Preview_.GetReference<TWinControl>(Target).Get();
			if (const auto Client = NativeRect(Container, *Canvas_, true))
			{
				const auto Highlight = ClipAdornment(OutlineAdornment(*Client, View, ::Dcl::SystemColor(COLOR_HOTLIGHT)), Scene_.Viewport, View);
				Cells.insert(Cells.end(), Highlight.Cells.begin(), Highlight.Cells.begin() + Highlight.Count);
			}
			// A component sized by its content shows a one-line outline.
			constexpr int NaturalExtent = 24;
			const auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(*Entry.Type->FindDefault("Geometry")));
			const TLogicalSize LogicalSize{ Geometry.Width.value_or(NaturalExtent), Geometry.Height.value_or(NaturalExtent) };
			const auto Size = LogicalToPixels(LogicalSize, View.Dpi);
			const auto Corner = ContentCanvasPoint(Container, DropPosition(Container, Point));
			const TPixelRect Bounds{ Corner.x, Corner.y, static_cast<std::int64_t>(Corner.x) + Size.Width,
				static_cast<std::int64_t>(Corner.y) + Size.Height };
			const auto Outline =
				ClipAdornment(OutlineAdornment(Bounds, View, ::Dcl::SystemColor(COLOR_HIGHLIGHT)), ContentClip(Container, Scene_.Viewport), View);
			Cells.insert(Cells.end(), Outline.Cells.begin(), Outline.Cells.begin() + Outline.Count);
		}
	}
	catch (const std::invalid_argument&)
	{
		Refusal = ErrorText(std::current_exception());
	}
	catch (const std::out_of_range&)
	{
		Refusal = ErrorText(std::current_exception());
	}
	catch (const TFormError& Error)
	{
		Refusal = Diagnostic(Error);
	}
	if (!Refusal.empty())
	{
		Target.clear();
		Cells.clear();
	}
	if (Input.Kind == TDesignInputKind::PointerUp)
	{
		ToolDrag_ = false;
		RestorePending_ = true;
		Canvas_->EndCapture();
		CheckLive();
		if (Target.empty())
		{
			CancelArmed();
			if (Refusal.empty())
			{
				Status(L"Placement cancelled.");
			}
			else
			{
				Status(L"Placement cancelled: " + Refusal, TStatusKind::Error);
			}
			return;
		}
		PlaceAt(Entry, Point);
		Detail::TFormAccess::Focus(*this, Canvas_->GetHandle());
		return;
	}
	::SetCursor(LoadCursorW(nullptr, Target.empty() ? IDC_NO : IDC_ARROW));
	{
		TVisualWork Native(Busy_, NativeAdornmentWork_);
		Canvas_->Adorn(Cells, TDesignAdornmentUpdate::Feedback);
	}
	CheckLive();
	if (!Refusal.empty())
	{
		Status(Refusal);
	}
	else if (Target.empty())
	{
		Status(Entry.DisplayName + L": release over a container to place it, Escape to cancel.");
	}
	else if (Entry.IsVisual())
	{
		Status(L"Place " + Entry.DisplayName + L" in " + Wide(Node(Session_->GetSnapshot().GetDocument(), Target).Name) + L"; release to place it.");
	}
	else
	{
		Status(L"Release to add " + Entry.DisplayName + L" to the component tray.");
	}
}

namespace
{
	std::vector<TListViewItem> TrayItems(const TFormDocument& Document, const TDesignerComponentCatalog& Catalog)
	{
		std::vector<TListViewItem> Items(0);
		for (const auto& N : Document.GetData().Nodes)
		{
			if (!Catalog.IsTrayNode(N))
				continue;
			const auto Path = OwnerPath(Document, N.Id);
			const auto Text = N.Name.empty() ? L"[" + Wide(N.Id) + L"]" : Wide(N.Name);
			Items.push_back({ N.Id, Text, "", Catalog.NodeImageIndex(N), {}, Path });
		}
		return Items;
	}
}

void TDesignerShell::SyncTray(const TPresentation& P)
{
	const auto Items = TrayItems(P.Snapshot.GetDocument(), ComponentCatalog_);
	const std::string Focus(Tray_->GetFocusedKey());
	Tray_->SetData(Tray_->GetColumns(), TListItemCollection(Items), TListGroupCollection{});
	TListViewSelection Current;
	for (const auto& Id : P.Targets)
		if (Tray_->FindItem(Id))
			Current.Keys.push_back(Id);
	if (Tray_->FindItem(P.SelectedId))
		Current.PrimaryKey = P.SelectedId;
	Current.FocusedKey = Tray_->FindItem(Focus) ? Focus : Current.PrimaryKey;
	Tray_->SetCurrentSelection(Current);
}

void TDesignerShell::TraySelect(bool Background)
{
	const auto Current = Tray_->GetCurrentSelection();
	const auto Context = Tray_->GetSelectionChangeContext();
	if (Busy_ || NativeAdornmentWork_ || QuestionPhase_ != TQuestionPhase::Idle)
	{
		SyncTray(PreparePresentation(*Session_));
		return;
	}
	const bool Control = Context && Context->Control;
	std::vector<std::string> Next;
	const auto Contains = [&](std::string_view Id)
	{
		return std::find(Current.Keys.begin(), Current.Keys.end(), Id) != Current.Keys.end();
	};
	const auto Previous = Session_->GetSelection();
	for (const auto& Id : Previous)
		if (Contains(Id) || (Control && !Tray_->FindItem(Id)))
			Next.push_back(Id);
	for (const auto& Id : Current.Keys)
		if (std::find(Next.begin(), Next.end(), Id) == Next.end())
			Next.push_back(Id);
	const auto Retained = [&](std::string_view Id)
	{
		return std::find(Next.begin(), Next.end(), Id) != Next.end();
	};
	const auto Primary = !Background && Retained(Current.FocusedKey) ? Current.FocusedKey
		: !Previous.empty() && Retained(Previous.back())             ? Previous.back()
		: Next.empty()                                               ? std::string{}
																	 : Next.back();
	if (!Primary.empty())
	{
		std::erase(Next, Primary);
		Next.push_back(Primary);
	}
	if (ArmedClass_.empty() && std::ranges::equal(Next, Previous))
	{
		SyncTray(PreparePresentation(*Session_));
		return;
	}
	std::vector<std::string_view> Ids;
	Ids.reserve(Next.size());
	for (const auto& Id : Next)
		Ids.push_back(Id);
	Attempt();
	TWork Work(*this);
	RequestSelection(Ids);
}

void TDesignerShell::TrayBackground()
{
	if (Busy_ || NativeAdornmentWork_ || QuestionPhase_ != TQuestionPhase::Idle)
	{
		SyncTray(PreparePresentation(*Session_));
		return;
	}
	if (ArmedClass_.empty())
	{
		TraySelect(true);
		return;
	}
	if (ComponentCatalog_.Find(ArmedClass_).IsVisual())
	{
		Attempt();
		SyncTray(PreparePresentation(*Session_));
		Status(L"Visual components go on the form. " +
				std::wstring(!Preview_ ? L"Preview unavailable; use Retry Preview or F5." : L"Click the design canvas to place the armed component."),
			TStatusKind::Error);
		return;
	}
	Attempt();
	TWork Work(*this);
	if (AcceptPendingProperty())
		InsertComponent(ComponentCatalog_.Find(ArmedClass_));
	else
		SyncSelection(Display_);
}

void TDesignerShell::UpdatePreviewState()
{
	auto Text = PreviewError_;
	if (!AdornmentError_.empty())
		Text += (Text.empty() ? std::wstring{} : std::wstring(L"\r\n")) + AdornmentError_;
	if (LayoutFailed_ && Text.empty())
		Text = StatusMessage_;
	const auto Mode = !PreviewError_.empty()        ? TPreviewStateMode::PreviewError
		: LayoutFailed_ || !AdornmentError_.empty() ? TPreviewStateMode::LayoutError
													: TPreviewStateMode::Normal;
	const TPreviewStateLayout Next{ Mode, !Text.empty(), static_cast<bool>(Preview_) && !IsModule() };
	PreviewState_->SetText(Text);
	if (Next == PreviewStateLayout_)
		return;
	const auto Change = [&]
	{
		if (!Next.CanvasVisible)
			Canvas_->Visible = false;
		if (!Next.HelpVisible)
			PreviewState_->Visible = false;
		PreviewState_->Align = Next.Mode == TPreviewStateMode::LayoutError ? TAlign::Top : TAlign::Client;
		Canvas_->Visible = Next.CanvasVisible;
		PreviewState_->Visible = Next.HelpVisible;
		PreviewStateLayout_ = Next;
	};
	if (LayoutReady_ && !LayoutFailed_ && !CoordinatingLayout_)
		CoordinateLayout(Change);
	else
		Change();
}
