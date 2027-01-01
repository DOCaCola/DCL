void PopupDesignerWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto Path = Directory / L"popup-designer.dclForm";
	auto FinishInvocationListener = Windows::PrepareToolbarInvocationListener(S);
	SaveFormFile(Path, PopupFixture::Document(true), PopupFixture::Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	auto& Surface = RequireComponent<TDesignSurface>(S, "Canvas");
	F.Select(PopupFixture::Bound);
	const auto Before = F.Snapshot();
	const auto Undo = F.Session().GetUndoCount();
	F.Click(K::OpenContextMenu);
	CHECK(Surface.GetOpenContextMenu().GetIdentity() == Access::Preview(S).GetReference<TContextMenu>(PopupFixture::Menu).GetIdentity());
	CHECK(Access::Selected(S) == PopupFixture::Bound && &F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Undo);
	CHECK(Access::MenuEditor(S, PopupFixture::Menu) && Detail::TDesignTestAccess::MenuGeometry(Surface).Panels == 2);
	const auto Item = Access::Preview(S).GetReference<TMenuItem>(PopupFixture::Bound);
	const auto Cell = Detail::TDesignTestAccess::MenuCell(Surface, *Item.Get());
	CHECK(Cell.right > Cell.left);
	F.Type("Caption", L"Changed popup local");
	F.Commit();
	Access::Settle(S);
	CHECK(Surface.GetOpenContextMenu() && Detail::TDesignTestAccess::MenuGeometry(Surface).Panels == 2);
	const auto Previous = Surface.GetOpenContextMenu().GetIdentity();
	const auto Generation = Surface.GetViewGeneration();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Surface.OpenContextMenu(Surface.GetOpenContextMenu(), { 0, 0 }, Access::Preview(S).GetReference<TMenuItem>(PopupFixture::OtherItem));
		}));
	CHECK(Surface.GetOpenContextMenu().GetIdentity() == Previous && Surface.GetViewGeneration() == Generation &&
		Detail::TDesignTestAccess::MenuGeometry(Surface).Panels == 2);
	NativeSendMessage(Surface.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	Access::Settle(S);
	CHECK(!Surface.GetOpenContextMenu());
	F.Type("Caption", L"Still closed");
	F.Commit();
	Access::Settle(S);
	CHECK(!Surface.GetOpenContextMenu());
	const auto Explicit = F.Snapshot();
	auto Inherit = F.Session().BeginEdit("Inherit root popup");
	Inherit.SetProperties(ToolbarFixture::Button, std::array{ TFormProperty("ContextMenu", TDocumentReference{}) });
	CHECK(F.Session().Commit(std::move(Inherit)));
	Access::Settle(S);
	F.Select(ToolbarFixture::Button);
	CHECK(F.Row("ContextMenu").ChoiceToken.empty());
	CHECK(
		F.Row("ContextMenu").Description.find(L" from " + DclDesigner::Wide(Node(F.Snapshot().GetDocument(), F.Root()).Name)) != std::wstring::npos);
	CHECK(!Access::Preview(S).GetReference<TButton>(ToolbarFixture::Button).Get()->GetContextMenu());
	F.Click(K::OpenContextMenu);
	CHECK(Surface.GetOpenContextMenu().GetIdentity() == Access::Preview(S).GetReference<TContextMenu>(PopupFixture::Menu).GetIdentity());
	Surface.CloseContextMenu();
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Explicit.GetDocument());
	F.Select(ToolbarFixture::Button);
	CHECK(!F.Row("ContextMenu").ReadOnly && F.Choices("ContextMenu").size() == 3);
	F.Click(K::OpenContextMenu);
	CHECK(Surface.GetOpenContextMenu() && Access::Selected(S) == PopupFixture::Menu);
	RECT View{};
	CHECK(GetClientRect(Surface.GetHandle(), &View));
	NativeSendMessage(Surface.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(View.right - 1, View.bottom - 1));
	Access::Settle(S);
	CHECK(!Surface.GetOpenContextMenu());
	F.Select(PopupFixture::Local);
	F.Type("Caption", L"Outside closed");
	F.Commit();
	Access::Settle(S);
	CHECK(!Surface.GetOpenContextMenu());
	F.Select(ToolbarFixture::Local);
	F.Click(K::ToolbarEditor);
	const auto Editor = Access::ToolbarEditor(S, ToolbarFixture::Bar);
	CHECK(Editor);
	if (!Access::ToolbarReady(*Editor.Get()))
		std::fprintf(stderr, "POPUP_TOOLBAR_PREVIEW_FAILURE status=[%ls]\n", F.Status().c_str());
	CHECK(Access::ToolbarReady(*Editor.Get()));
	if (!Access::ToolbarReady(*Editor.Get()))
		throw std::runtime_error("Popup toolbar preview failed; original status printed.");
	auto& Bar = Access::ToolbarPreview(*Editor.Get());
	CHECK(Bar.GetItem(0).GetStyle() == TToolBarButtonStyle::DropDown && Bar.GetItem(0).GetDropDownMenu());
	auto& Tools = Access::ToolbarCommands(*Editor.Get());
	CHECK(RequireComponent<TToolBarButton>(Tools, "AddCheck").GetCaption() == L"Add Check" &&
		RequireComponent<TToolBarButton>(Tools, "AddCheckGroup").GetCaption() == L"Add Check Group");
	F.Click(K::AddDropDown);
	const auto Added = Access::Selected(S);
	CHECK(std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), Added), "Style")) == 4 &&
		!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Added), "DropDownMenu")).Id);
	F.Select(ToolbarFixture::Bound);
	CHECK(F.Row("DropDownMenu").ReadOnly);
	F.Select(PopupFixture::Menu);
	F.Click(K::OpenContextMenu);
	CHECK(Surface.GetOpenContextMenu());
	auto Clear = F.Session().BeginEdit("Delete explicitly cleared popup");
	for (const auto Id : { ActionFixture::Root, ToolbarFixture::Button })
		Clear.SetProperties(Id, std::array{ TFormProperty("ContextMenu", TDocumentReference{}) });
	Clear.SetProperties(ToolbarFixture::Local, std::array{ TFormProperty("DropDownMenu", TDocumentReference{}) });
	Clear.Delete(std::array<std::string_view, 1>{ PopupFixture::Menu });
	CHECK(F.Session().Commit(std::move(Clear)));
	Access::Settle(S);
	CHECK(!Surface.GetOpenContextMenu() && !Access::MenuEditor(S, PopupFixture::Menu) && !F.App.GetLastException());
	FinishInvocationListener();
	std::puts("ACCESSIBILITY_TOOLBAR_FRESH_DESIGNER listening=1 pending_commands_normal=1 workflow_complete=1");
}

void PopupVisibilityWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	auto& Surface = Access::Canvas(S);
	const auto Path = Directory / L"popup-visible.dclForm";
	SaveFormFile(Path, PopupFixture::Document(true), PopupFixture::Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	F.Select(PopupFixture::Bound);
	F.Click(K::OpenContextMenu);
	const auto Editor = Access::MenuEditor(S, PopupFixture::Menu);
	CHECK(Editor);
	const auto Inspect = [&](const char* Stage, std::size_t Panels, bool Open)
	{
		const auto Preview = static_cast<bool>(Access::Preview(S));
		std::printf("MENU_PREVIEW_VISIBILITY stage=%s preview=%d active=%d selected=%s open=%d panels=%zu/%zu editor_node=%d%c", Stage, Preview,
			Surface.IsViewActive(), Access::Selected(S).c_str(), static_cast<bool>(Surface.GetOpenContextMenu()),
			Detail::TDesignTestAccess::MenuGeometry(Surface).Panels, Panels, static_cast<bool>(Access::MenuNode(*Editor.Get(), PopupFixture::Bound)),
			10);
		CHECK(Preview && Surface.IsViewActive() && Access::Selected(S) == PopupFixture::Bound);
		CHECK(static_cast<bool>(Surface.GetOpenContextMenu()) == Open && Detail::TDesignTestAccess::MenuGeometry(Surface).Panels == Panels);
		CHECK(Access::MenuNode(*Editor.Get(), PopupFixture::Bound) &&
			Access::MenuTree(*Editor.Get()).GetSelectedNode().GetIdentity() == Access::MenuNode(*Editor.Get(), PopupFixture::Bound).GetIdentity());
		CHECK(!F.App.GetLastException());
	};
	Inspect("initial", 2, true);
	CHECK(!F.Row("Visible").ReadOnly && F.Row("Visible").Value == L"true");
	auto& Grid = F.Grid("Visible");
	CHECK(Grid.SelectRow("property:Visible") && Grid.BeginEdit());
	const auto Choices = Grid.ResolveChoices(Grid.GetSelectedKey());
	const auto False = std::find_if(Choices.begin(), Choices.end(),
		[](const auto& C)
		{
			return C.Token == L"false";
		});
	CHECK(False != Choices.end());
	auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	Combo.SetSelectedIndex(static_cast<std::size_t>(False - Choices.begin()));
	NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(S);
	CHECK(!std::get<bool>(Value(Node(F.Snapshot().GetDocument(), PopupFixture::Bound), "Visible")));
	Inspect("hidden-leaf", 1, true);
	F.Click(K::Undo);
	Inspect("undo-leaf", 2, true);
	F.Click(K::Redo);
	Inspect("redo-leaf", 1, true);
	F.Click(K::Undo);
	auto Hide = F.Session().BeginEdit("Hide popup ancestor");
	Hide.SetProperties(PopupFixture::Submenu, std::array{ TFormProperty("Visible", false) });
	CHECK(F.Session().Commit(std::move(Hide)));
	Access::Settle(S);
	Inspect("hidden-ancestor", 1, true);
	CHECK(Node(F.Snapshot().GetDocument(), PopupFixture::Submenu).Components == std::vector<std::string>{ PopupFixture::Bound });
	SaveFormFile(Path, F.Snapshot().GetDocument(), PopupFixture::Catalog());
	const auto Saved = ReadFormFile(Path, PopupFixture::Catalog());
	CHECK(Saved == F.Snapshot().GetDocument() && !std::get<bool>(Value(Node(Saved, PopupFixture::Submenu), "Visible")));
	F.Click(K::Undo);
	Inspect("undo-ancestor", 2, true);
	auto Empty = F.Session().BeginEdit("Hide popup rows");
	for (const auto Id : { PopupFixture::Local, PopupFixture::Separator, PopupFixture::Submenu })
		Empty.SetProperties(Id, std::array{ TFormProperty("Visible", false) });
	CHECK(F.Session().Commit(std::move(Empty)));
	Access::Settle(S);
	Inspect("all-hidden", 0, false);
	CHECK(Access::MenuTree(*Editor.Get()).GetRootCount() == 1 && Access::MenuTree(*Editor.Get()).GetRoot(0).GetChildCount() == 3);
	F.Click(K::OpenContextMenu);
	Inspect("explicit-all-hidden", 0, false);
	F.Click(K::Undo);
	CHECK(!Surface.GetOpenContextMenu());
	F.Click(K::OpenContextMenu);
	Inspect("reopened", 2, true);
	std::puts(
		"MENU_PREVIEW_VISIBLE inspector=1 undo_redo=1 hidden_leaf=1 hidden_ancestor=1 empty_closes=1 canonical_selection=1 editor_nodes_kept=1 save_load=1");
}

void MenuPreviewReplacementWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	auto& Canvas = Access::Canvas(S);
	auto Seed = F.Session().BeginEdit("Menu preview bookmark fixture");
	const auto Main = Seed.Insert("TMainMenu", F.Root(), {}, "Main");
	const auto Top = Seed.Insert(
		"TMenuItem", Main, {}, "Top", false, std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("Top")) });
	const auto Sub = Seed.Insert(
		"TMenuItem", Top, {}, "Sub", false, std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("Sub")) });
	const auto Leaf = Seed.Insert("TMenuItem", Sub, {}, "Leaf", false, std::array{ TFormProperty("Caption", std::string("Leaf")) });
	const auto Other = Seed.Insert("TMenuItem", Main, {}, "Other", false,
		std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("Other")) });
	Seed.SetProperties(F.Root(), std::array{ TFormProperty("MainMenu", TDocumentReference(Main)) });
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	const auto Click = [&](const std::string& Id)
	{
		const auto Item = Access::Preview(S).GetReference<TMenuItem>(Id);
		const auto Cell = Detail::TDesignTestAccess::MenuCell(Canvas, *Item.Get());
		POINT Point{ Cell.left + 1, Cell.top + 1 };
		const auto Window = Access::Preview(S).GetRoot().GetHandle();
		SetLastError(0);
		CHECK(MapWindowPoints(Canvas.GetHandle(), Window, &Point, 1) || !GetLastError());
		NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Point.x, Point.y));
		Access::Settle(S);
	};
	const auto Inspect = [&](const char* Stage, std::size_t Panels)
	{
		std::printf("MENU_PREVIEW_REPLACEMENT stage=%s panels=%zu/%zu selected=%s active=%d\n", Stage,
			Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels, Panels, Access::Selected(S).c_str(), Canvas.IsViewActive());
		CHECK(Access::Preview(S) && Canvas.IsViewActive() && Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels == Panels);
		CHECK(!GetMenu(Access::Preview(S).GetRoot().GetHandle()) && !F.App.GetLastException());
	};
	const auto Open = [&]
	{
		Click(Top);
		Click(Sub);
		Click(Leaf);
		Inspect("open", 2);
		CHECK(Access::Selected(S) == Leaf);
	};
	Open();
	Access::Refresh(S);
	Access::Refresh(S);
	Inspect("repeat-replacement", 2);
	auto Hide = F.Session().BeginEdit("Hide requested ancestor");
	Hide.SetProperties(Sub, std::array{ TFormProperty("Visible", false) });
	CHECK(F.Session().Commit(std::move(Hide)));
	Access::Settle(S);
	Inspect("hidden-ancestor", 0);
	CHECK(Access::Selected(S) == Leaf);
	F.Click(K::Undo);
	Inspect("undo-hidden", 2);
	F.Click(K::Redo);
	Inspect("redo-hidden", 0);
	F.Click(K::Undo);
	const auto BeforeOrder = Node(F.Snapshot().GetDocument(), Main).Components;
	const auto BeforeVisual = F.Snapshot().GetDocument().GetData().ZOrder;
	CHECK(BeforeOrder == std::vector<std::string>({ Top, Other }));
	std::printf("MENU_PREVIEW_ORDER phase=before first=%s second=%s expected=%s,%s%c", BeforeOrder.at(0).c_str(), BeforeOrder.at(1).c_str(),
		Top.c_str(), Other.c_str(), 10);
	auto Order = F.Session().BeginEdit("Reorder source");
	Order.MoveOwner(Other, Main, 0);
	CHECK(F.Session().Commit(std::move(Order)));
	Access::Settle(S);
	const auto AfterOrder = Node(F.Snapshot().GetDocument(), Main).Components;
	const bool SameVisual = F.Snapshot().GetDocument().GetData().ZOrder == BeforeVisual;
	std::printf("MENU_PREVIEW_ORDER phase=after first=%s second=%s expected=%s,%s visual_unchanged=%d%c", AfterOrder.at(0).c_str(),
		AfterOrder.at(1).c_str(), Other.c_str(), Top.c_str(), SameVisual, 10);
	CHECK(AfterOrder == std::vector<std::string>({ Other, Top }) && SameVisual);
	Inspect("reordered", 2);
	auto Move = F.Session().BeginEdit("Reparent requested ancestor");
	Move.MoveOwner(Sub, Other);
	CHECK(F.Session().Commit(std::move(Move)));
	Access::Settle(S);
	Inspect("reparent-clipped", 0);
	CHECK(Access::Selected(S) == Leaf);
	F.Click(K::Undo);
	Inspect("undo-reparent-stays-clipped", 1);
	Open();
	auto Kind = F.Session().BeginEdit("Change ancestor kind");
	Kind.MoveOwner(Leaf, Top);
	Kind.SetProperties(Sub, std::array{ TFormProperty("Kind", std::int64_t{ 0 }) });
	CHECK(F.Session().Commit(std::move(Kind)));
	Access::Settle(S);
	Inspect("kind-clipped", 1);
	CHECK(Access::Selected(S) == Leaf);
	F.Click(K::Undo);
	Open();
	auto Empty = F.Session().BeginEdit("Hide all source rows");
	for (const auto& Id : { Top, Other })
		Empty.SetProperties(Id, std::array{ TFormProperty("Visible", false) });
	CHECK(F.Session().Commit(std::move(Empty)));
	Access::Settle(S);
	Inspect("all-hidden", 0);
	F.Click(K::Undo);
	Inspect("undo-empty-closed", 0);
	Open();
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	Access::Settle(S);
	Access::Refresh(S);
	Inspect("explicit-closed", 0);
	Open();
	auto Detach = F.Session().BeginEdit("Detach source");
	Detach.SetProperties(F.Root(), std::array{ TFormProperty("MainMenu", TDocumentReference{}) });
	CHECK(F.Session().Commit(std::move(Detach)));
	Access::Settle(S);
	Inspect("source-detached", 0);
	F.Click(K::Undo);
	Inspect("undo-source-closed", 0);
	Open();
	auto Replacement = F.Snapshot().GetDocument();
	for (auto& Node : Replacement.GetData().Nodes)
		if (Node.Id == Main)
			Node.Class = "TContextMenu";
	for (auto& Node : Replacement.GetData().Nodes)
		if (Node.Id == F.Root())
			for (auto& Property : Node.Properties)
				if (Property.Name == "MainMenu")
					Property.Value = TDocumentReference{};
	const auto Path = Directory / L"menu-preview-replaced-source.dclForm";
	SaveFormFile(Path, Replacement, Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	Inspect("same-id-new-source-class", 0);
	CHECK(!Canvas.GetOpenContextMenu());
	std::puts(
		"MENU_PREVIEW_REPLACEMENT main_path=1 hidden_undo=1 reordering=1 reparent_clip=1 kind_clip=1 source_class_replacement=1 explicit_closed=1 canonical_selection=1 native_menu=0");
}
