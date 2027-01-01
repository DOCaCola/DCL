std::function<void(TTreeItemsEditor&)> TreePresentationActor;

void TreeClientRenderGate(HWND Root, TTreeView& Tree, const char* Name)
{
	const TWindowImage Whole(Root, Tree.GetHandle());
	const auto Bounds = Whole.GetBounds();
	RECT Client{};
	CHECK(GetClientRect(Tree.GetHandle(), &Client));
	POINT Origin{};
	CHECK(ClientToScreen(Tree.GetHandle(), &Origin));
	TImageBitmap Actual(Client.right, Client.bottom), Expected(Client.right, Client.bottom);
	CHECK(BitBlt(Actual.Dc, 0, 0, Client.right, Client.bottom, Whole.GetDc(), Origin.x - Bounds.left, Origin.y - Bounds.top, SRCCOPY));
	CHECK(FillRect(Expected.Dc, &Client, GetSysColorBrush(COLOR_WINDOW)));
	const auto Saved = SaveDC(Expected.Dc);
	CHECK(Saved);
	NativeSendMessage(Tree.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Expected.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	CHECK(RestoreDC(Expected.Dc, Saved) && GdiFlush());
	unsigned Different = 0;
	for (int Y = 0; Y < Client.bottom; ++Y)
		for (int X = 0; X < Client.right; ++X)
			if (Actual.Pixel(X, Y) != Expected.Pixel(X, Y))
				++Different;
	std::printf("7N_TREE_RENDER name=%s print0_vs_explicit_client_different=%u pixels=%ld\n", Name, Different, Client.right * Client.bottom);
	if (Different)
	{
		Whole.Report(Tree.GetHandle(), "Tree primary versus explicit client");
		throw std::runtime_error("Tree primary client pixels differ");
	}
}

void TreePresentation(DclDesigner::TDesignerShell& Shell)
{
	const auto Length = GetEnvironmentVariableW(L"DCL_7N_CAPTURE_ROOT", nullptr, 0);
	std::optional<Fs::path> Folder;
	if (Length)
	{
		std::wstring Output(Length, L'\0');
		CHECK(GetEnvironmentVariableW(L"DCL_7N_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
		Output.resize(Length - 1);
		Folder = Fs::absolute(Fs::path(Output));
		Fs::create_directories(*Folder);
	}
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	Access::Settle(Shell);
	auto& Session = Access::Session(Shell);
	const auto Root = Session.GetSnapshot().GetDocument().GetData().Root;
	const std::array Entries{ ImageFixture::Entry(ImageFixture::Bytes(TreePngFixtures::Tree)),
		ImageFixture::Entry(ImageFixture::Bytes(TreePngFixtures::Node)), ImageFixture::Entry(ImageFixture::Bytes(TreePngFixtures::Images)) };
	auto Edit = Session.BeginEdit("Tree presentation fixture");
	Edit.SetProperties(Root,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TFormGeometry>(
								std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Root), "Geometry")));
							Geometry.ClientSize.Width = 460;
							Geometry.ClientSize.Height = 360;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("Caption", std::string("Tree document")) });
	const auto Pages = Edit.Insert("TPageControl", Root, Root, "TreePages", false, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto Sheet = Edit.Insert("TTabSheet", Pages, Pages, "TreeSheet", false, std::array{ TFormProperty("Caption", std::string("Tree")) });
	const auto Images = Edit.Insert("TImageList", Root, {}, "TreeImages", false, std::array{ TFormProperty("Images", SingleVariantImages(Entries)) });
	const auto Tree = Edit.Insert("TTreeView", Sheet, Sheet, "DocumentTree", false,
		std::array{ TFormProperty("Align", std::int64_t{ 5 }), TFormProperty("Images", TDocumentReference(Images)) });
	const auto Branch = Edit.Insert("TTreeNode", Tree, {}, "Projects", false,
		std::array{ TFormProperty("Text", std::string("Projects")), TFormProperty("ImageIndex", std::int64_t{ 0 }),
			TFormProperty("SelectedImageIndex", std::int64_t{ 1 }) });
	const auto Child = Edit.Insert("TTreeNode", Tree, {}, "NativeComponents", false,
		std::array{ TFormProperty("Text", std::string("Native desktop components")), TFormProperty("ParentNode", TDocumentReference(Branch)),
			TFormProperty("ImageIndex", std::int64_t{ 1 }), TFormProperty("SelectedImageIndex", std::int64_t{ 2 }) });
	Edit.Insert("TTreeNode", Tree, {}, "Resources", false,
		std::array{ TFormProperty("Text", std::string("Images and resources")), TFormProperty("NodeOrder", std::int64_t{ 1 }),
			TFormProperty("ImageIndex", std::int64_t{ 2 }) });
	Edit.SetProperties(Tree, std::array{ TFormProperty("SelectedNode", TDocumentReference(Child)) });
	Edit.SetEventSymbol(Branch, "OnExpandedChange", "KeepProjectExpansion");
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Tree });
	CHECK(Session.Commit(std::move(Edit)));
	Access::Settle(Shell);
	Access::InspectorPage(Shell, false);
	auto& Grid = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	CHECK(Grid.SelectRow("property:SelectedNode"));
	Access::Settle(Shell);
	CHECK(Grid.FindRow("property:Images") && Grid.FindRow("property:SelectedNode"));
	auto View = Access::Preview(Shell).GetReference<TTreeView>(Tree);
	CHECK(View && View.Get()->GetImages() &&
		View.Get()->GetConfiguredSelectedNode().GetIdentity() == Access::Preview(Shell).GetReference<TTreeNode>(Child).GetIdentity());
	RequireCaptureContainment(Shell.GetHandle());
	TreeClientRenderGate(Shell.GetHandle(), *View.Get(), "admitted_active_sheet");
	if (Folder)
		CaptureWindowScene(Shell, Shell.GetHandle(), *Folder / L"tree-active-sheet-inspector.bmp");
	const auto Before = Session.GetSnapshot();
	const auto History = Session.GetUndoCount();
	std::string Added;
	unsigned Opened = 0;
	TreePresentationActor = [&](TTreeItemsEditor& Editor)
	{
		++Opened;
		TModalCompletion Completion(Editor);
		ApplyDesktop(Editor.GetHandle(), TDesktopPolicy::VisibleNoActivate);
		CHECK(IsWindowVisible(Editor.GetHandle()) && GetWindow(Editor.GetHandle(), GW_OWNER) == Shell.GetHandle() &&
			!IsWindowEnabled(Shell.GetHandle()));
		RequireCaptureContainment(Editor.GetHandle());
		RequireCaptureContainment(Shell.GetHandle());
		CHECK(Access::TreeReady(Editor) && Access::TreeToolbar(Editor).GetItemCount() == 8);
		TreeEditorSelect(Editor, Child);
		TreeTool(Editor, 1);
		Added = Access::TreeSelection(Editor);
		TreeField(Editor, "NodeName", L"AcceptedTreeItem");
		TreeField(Editor, "NodeText", L"Accepted from the Tree Items Editor");
		TreeField(Editor, "NodeImage", L"1");
		TreeField(Editor, "NodeSelectedImage", L"2");
		TreeTool(Editor, 6);
		TreeTool(Editor, 3);
		TreeTool(Editor, 4);
		TreeTool(Editor, 5);
		TreeTool(Editor, 6);
		CHECK(Access::TreeFieldsValid(Editor) && Access::TreeReady(Editor));
		RECT Client{};
		CHECK(GetClientRect(Access::TreeToolbar(Editor).GetHandle(), &Client));
		for (std::size_t I = 0; I < 8; ++I)
		{
			const auto R = Dcl::Detail::PixelBoundsToRect(Access::TreeToolbar(Editor).GetItemRect(I).value());
			CHECK(R.left >= 0 && R.right <= Client.right);
		}
		CHECK(TreeParent(Access::TreeDraft(Editor), Added) == Branch);
		CHECK(&Session.GetSnapshot().GetDocument() == &Before.GetDocument() && Session.GetUndoCount() == History);
		TreeClientRenderGate(Editor.GetHandle(), Access::EditorTree(Editor), "modal_draft");
		if (Folder)
			CaptureWindowScene(Shell, Editor.GetHandle(), *Folder / L"tree-items-editor-side-by-side.bmp", false, nullptr, true, nullptr, true);

		TreeButton(Editor, "TreeOK");
	};
	Access::TreeEditorVisibility(Shell, SW_SHOWNOACTIVATE);
	Access::TreeEditorOpened(
		Shell,
		+[](TTreeItemsEditor& E)
		{
			TreePresentationActor(E);
		});
	DesignerCommandInput(Shell, K::TreeItems);
	TreePresentationActor = {};
	Access::Settle(Shell);
	CHECK(Opened == 1 && !Added.empty() && Session.GetUndoCount() == History + 1 &&
		Node(Session.GetSnapshot().GetDocument(), Added).Name == "AcceptedTreeItem");
	CHECK(Node(Session.GetSnapshot().GetDocument(), Branch).Events == Node(Before.GetDocument(), Branch).Events);

	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.Redo());
	Access::Settle(Shell);
	std::printf(
		"7N_TREE_PRESENTATION one_visible_owned_modal=1 one_history_exact_undo=1 inherited_provenance_delta=1 actual_commands=1 source_icons=1 roots_inside_work=1 captured_images=%d primary_flags=0 explicit_client=1\n",
		Folder ? 2 : 0);
}
