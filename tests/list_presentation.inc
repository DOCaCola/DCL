std::function<void(TListDataDialog&)> ListPresentationActor;

void ListClientRenderGate(HWND Root, TListView& List, const char* Name, bool SelectionOutline)
{
	const auto Window = List.GetHandle();
	const auto Header = reinterpret_cast<HWND>(NativeSendMessage(Window, LVM_GETHEADER, 0, 0));
	const std::array Subjects{ Window, Header };
	const TWindowImage Whole(Root, Subjects);
	const auto Bounds = Whole.GetBounds();
	RECT Client{};
	CHECK(GetClientRect(Window, &Client));
	POINT Origin{};
	CHECK(ClientToScreen(Window, &Origin));
	TImageBitmap Actual(Client.right, Client.bottom), Expected(Client.right, Client.bottom);
	CHECK(BitBlt(Actual.Dc, 0, 0, Client.right, Client.bottom, Whole.GetDc(), Origin.x - Bounds.left, Origin.y - Bounds.top, SRCCOPY));
	CHECK(FillRect(Expected.Dc, &Client, GetSysColorBrush(COLOR_WINDOW)));
	NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Expected.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	if (Header && IsWindowVisible(Header))
	{
		RECT H{};
		CHECK(GetClientRect(Header, &H));
		POINT P{};
		CHECK(ClientToScreen(Header, &P));
		const auto Saved = SaveDC(Expected.Dc);
		CHECK(Saved);
		CHECK(SetViewportOrgEx(Expected.Dc, P.x - Origin.x, P.y - Origin.y, nullptr));
		CHECK(IntersectClipRect(Expected.Dc, 0, 0, H.right, H.bottom) != ERROR);
		NativeSendMessage(Header, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Expected.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		CHECK(RestoreDC(Expected.Dc, Saved));
	}
	if (SelectionOutline)
		CHECK(FrameRect(Expected.Dc, &Client, GetSysColorBrush(COLOR_HIGHLIGHT)));
	CHECK(GdiFlush());
	unsigned Different = 0;
	for (int Y = 0; Y < Client.bottom; ++Y)
		for (int X = 0; X < Client.right; ++X)
			if (Actual.Pixel(X, Y) != Expected.Pixel(X, Y))
				++Different;
	std::printf("7O_LIST_RENDER name=%s print0_vs_explicit_client_different=%u pixels=%ld header=%d\n", Name, Different, Client.right * Client.bottom,
		Header && IsWindowVisible(Header));
	if (Different)
	{
		Whole.Report(Window, "List primary versus explicit client and header");
		throw std::runtime_error("List primary client or header pixels differ");
	}
}

void CheckListSelectionOutline(TDesignerShell& Shell, TListView& List, std::string_view Id)
{
	const auto& Scene = Access::Scene(Shell);
	const auto Fresh = Access::PreparedScene(Shell);
	auto& Canvas = Access::Canvas(Shell);
	CHECK(Access::Selected(Shell) == Id && Scene.Id == Id && Scene.Selected.Get() == &List);
	CHECK(List.GetMode() == TCreationMode::Design && List.GetAlign() == TAlign::Client);
	CHECK(Scene.Fixed && !Scene.Eligible && Scene.Shape.GripCount == 0 && Scene.Shape.Count == 4);
	CHECK(Fresh.Id == Scene.Id && Fresh.Fixed && !Fresh.Eligible && Fresh.Shape.GripCount == 0);
	CHECK(Scene.NativeGeneration == Canvas.GetViewGeneration() && Fresh.NativeGeneration == Scene.NativeGeneration);
	CHECK(Scene.DocumentSerial == Fresh.DocumentSerial && Scene.SelectionSerial == Fresh.SelectionSerial);
	CHECK(&Scene.Snapshot.GetDocument() == &Fresh.Snapshot.GetDocument());
	RECT R{}, Client{};
	CHECK(GetWindowRect(List.GetHandle(), &R) && GetClientRect(List.GetHandle(), &Client));
	POINT Origin{};
	CHECK(ClientToScreen(List.GetHandle(), &Origin));
	CHECK(Origin.x == R.left && Origin.y == R.top && Client.right == R.right - R.left && Client.bottom == R.bottom - R.top);
	MapWindowPoints(nullptr, Canvas.GetHandle(), reinterpret_cast<POINT*>(&R), 2);
	CHECK(Scene.Rectangle.Left == R.left && Scene.Rectangle.Top == R.top && Scene.Rectangle.Right == R.right && Scene.Rectangle.Bottom == R.bottom);
	const auto Color = GetSysColor(COLOR_HIGHLIGHT);
	const std::array<Detail::TProjectedAdornmentCell, 4> Expected{ { { { R.left, R.top, R.right - R.left, 1 }, Color },
		{ { R.left, R.bottom - 1, R.right - R.left, 1 }, Color }, { { R.left, R.top + 1, 1, R.bottom - R.top - 2 }, Color },
		{ { R.right - 1, R.top + 1, 1, R.bottom - R.top - 2 }, Color } } };
	std::array<Detail::TProjectedAdornmentCell, 32> Published;
	const auto Count = Detail::TDesignTestAccess::AdornmentCells(Canvas, Published);
	CHECK(Count == Expected.size());
	for (std::size_t I = 0; I < std::min(Count, Expected.size()); ++I)
	{
		CHECK(Published[I].Bounds == Expected[I].Bounds);
		CHECK(Published[I].Color == Expected[I].Color);
	}
}

void ListPresentation(DclDesigner::TDesignerShell& Shell)
{
	std::optional<Fs::path> Folder;
	const auto Length = GetEnvironmentVariableW(L"DCL_7O_CAPTURE_ROOT", nullptr, 0);
	if (Length)
	{
		std::wstring Output(Length, L'\0');
		CHECK(GetEnvironmentVariableW(L"DCL_7O_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
		Output.resize(Length - 1);
		Folder = Fs::absolute(Output);
		Fs::create_directories(*Folder);
	}
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	Access::Settle(Shell);
	auto& Session = Access::Session(Shell);
	const auto Root = Session.GetSnapshot().GetDocument().GetData().Root;
	const std::array SmallEntries{ ImageFixture::Entry(ImageFixture::Bytes(TreePngFixtures::Tree)),
		ImageFixture::Entry(ImageFixture::Bytes(TreePngFixtures::Node)), ImageFixture::Entry(ImageFixture::Bytes(TreePngFixtures::Images)) };
	const auto LargeEntry = ImageFixture::Entry(ImageFixture::Bytes(ToolbarGatePng32), { 32, 32 });
	const std::array LargeEntries{ LargeEntry, LargeEntry, LargeEntry };
	auto Edit = Session.BeginEdit("List presentation fixture");
	// Replace the previous presentation document so the active sheet is uncluttered.
	const auto Prior = Session.GetSnapshot();
	const auto Children = Node(Prior.GetDocument(), Root).Components;
	if (!Children.empty())
	{
		std::vector<std::string_view> Ids;
		for (const auto& Id : Children)
			Ids.push_back(Id);
		Edit.Delete(Ids);
	}
	Edit.SetProperties(Root,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TFormGeometry>(
								std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Root), "Geometry")));
							Geometry.ClientSize.Width = 560;
							Geometry.ClientSize.Height = 390;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("Caption", std::string("List document")) });
	const auto Pages = Edit.Insert("TPageControl", Root, Root, "ListPages", false, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto Sheet = Edit.Insert("TTabSheet", Pages, Pages, "ListSheet", false, std::array{ TFormProperty("Caption", std::string("Report list")) });
	const auto Small =
		Edit.Insert("TImageList", Root, {}, "SmallImages", false, std::array{ TFormProperty("Images", SingleVariantImages(SmallEntries)) });
	const auto Large = Edit.Insert("TImageList", Root, {}, "LargeImages", false,
		std::array{ TFormProperty("DisplayWidth", std::int64_t{ 32 }), TFormProperty("DisplayHeight", std::int64_t{ 32 }),
			TFormProperty("SourceWidth", std::int64_t{ 32 }), TFormProperty("SourceHeight", std::int64_t{ 32 }),
			TFormProperty("Images", SingleVariantImages(LargeEntries)) });
	const TFormListColumnCollection Columns(std::array{ TFormListColumn{ "Component", 180 }, TFormListColumn{ "Details", -1 } });
	const TFormListItemCollection Items(std::array{ TFormListItem{ "form", "Application form", "windows", 0, { "Owned native window" } },
		TFormListItem{ "list", "List view", "windows", 1, { "Columns, groups and subitems" } },
		TFormListItem{ "images", "PNG resources", "resources", 2, { "Shared small / large image index" } } });
	const TFormListGroupCollection Groups(
		std::array{ TFormListGroup{ "windows", "Desktop controls", true, false }, TFormListGroup{ "resources", "Resources", true, false } });
	const auto List = Edit.Insert("TListView", Sheet, Sheet, "DocumentList", false,
		std::array{ TFormProperty("Align", std::int64_t{ 5 }), TFormProperty("Columns", Columns), TFormProperty("Items", Items),
			TFormProperty("Groups", Groups), TFormProperty("SmallImages", TDocumentReference(Small)),
			TFormProperty("LargeImages", TDocumentReference(Large)), TFormProperty("SelectedKey", std::string("form")),
			TFormProperty("FocusedKey", std::string("list")) });
	Edit.SetResultSelection(std::array<std::string_view, 1>{ List });
	CHECK(Session.Commit(std::move(Edit)));
	Access::Settle(Shell);
	Access::InspectorPage(Shell, false);
	auto& Grid = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	for (const auto* Key : { "Style", "SmallImages", "LargeImages", "SelectedKey", "FocusedKey" })
		CHECK(Grid.FindRow(std::string("property:") + Key));
	CHECK(Grid.SelectRow("property:Style"));
	Access::Settle(Shell);
	const auto View = Access::Preview(Shell).GetReference<TListView>(List);
	CHECK(View && View.Get()->GetStyle() == TListViewStyle::Report && View.Get()->GetSmallImages().Get()->GetSourceSize() == TPixelSize(16, 16) &&
		View.Get()->GetLargeImages().Get()->GetSourceSize() == TPixelSize(32, 32));
	RequireCaptureContainment(Shell.GetHandle());
	CheckListReportProjection(*View.Get(), 180, L"Component", L"Details", L"Owned native window");
	CheckListSelectionOutline(Shell, *View.Get(), List);
	ListClientRenderGate(Shell.GetHandle(), *View.Get(), "admitted_active_sheet", true);
	if (Folder)
		CaptureWindowScene(Shell, Shell.GetHandle(), *Folder / L"list-active-sheet-inspector.bmp");
	const auto Before = Session.GetSnapshot();
	const auto History = Session.GetUndoCount();
	unsigned Opened = 0;
	ListPresentationActor = [&](TListDataDialog& E)
	{
		++Opened;
		TModalCompletion Completion(E);
		ApplyDesktop(E.GetHandle(), TDesktopPolicy::VisibleNoActivate);
		CHECK(IsWindowVisible(E.GetHandle()) && GetWindow(E.GetHandle(), GW_OWNER) == Shell.GetHandle() && !IsWindowEnabled(Shell.GetHandle()));
		RequireCaptureContainment(E.GetHandle());
		RequireCaptureContainment(Shell.GetHandle());
		CHECK(Access::ListEditorReady(E));
		auto& Tools = Access::ListEditorTools(E);
		CHECK(Tools.GetItemCount() == 7);
		ListTool(E, 0);
		ListField(E, "ItemKey", L"accepted");
		ListField(E, "ItemText", L"Accepted editor item");
		ListChoice(E, "ItemGroup", 1);
		ListTool(E, 2);
		ListTool(E, 3);
		ListTool(E, 1);
		ListSelect(E, 0);
		ListField(E, "ItemText", L"Application form (edited)");
		ListTool(E, 6);
		CHECK(Access::ListEditorReady(E) && Access::ListEditorFieldsValid(E));
		RECT Client{};
		CHECK(GetClientRect(Tools.GetHandle(), &Client));
		for (std::size_t I = 0; I < 7; ++I)
		{
			const auto R = Dcl::Detail::PixelBoundsToRect(Tools.GetItemRect(I).value());
			CHECK(R.left >= 0 && R.right <= Client.right && R.top >= 0 && R.bottom <= Client.bottom);
		}
		CHECK(&Session.GetSnapshot().GetDocument() == &Before.GetDocument() && Session.GetUndoCount() == History);
		CheckListReportProjection(Access::ListEditorRows(E), 130, L"Entry", L"Details", L"Application form (edited); group=windows");
		ListClientRenderGate(E.GetHandle(), Access::ListEditorRows(E), "modal_draft", false);
		if (Folder)
			CaptureWindowScene(Shell, E.GetHandle(), *Folder / L"list-items-editor-side-by-side.bmp", false, nullptr, true, nullptr, true);

		ListButton(E, "ListOK");
	};
	Access::ListEditorVisibility(Shell, SW_SHOWNOACTIVATE);
	Access::ListEditorOpened(
		Shell,
		+[](TListDataDialog& E)
		{
			ListPresentationActor(E);
		});
	DesignerCommandInput(Shell, K::ListItems);
	ListPresentationActor = {};
	Access::Settle(Shell);
	CHECK(Opened == 1 && Session.GetUndoCount() == History + 1 &&
		ListDocumentItems(Session.GetSnapshot().GetDocument(), List).Get(0).Text == "Application form (edited)");

	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.Redo());
	Access::Settle(Shell);
	std::printf(
		"7O_LIST_PRESENTATION single_history_exact_undo=1 real_toolbar=7 groups_subitems_shared_image=1 immutable_png_sizes=16,32 primary_flags=0 captured_images=%d\n",
		Folder ? 2 : 0);
}
