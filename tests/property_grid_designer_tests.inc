#define GRID_DESIGN_CHECK(E)                                                                                                                         \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

std::string PlacePropertyGrid(TFixture& F)
{
	DesignerToolboxInput(*F.Shell, "TPropertyGrid");
	F.Pointer(F.Root(), 23, 31);
	Access::Settle(*F.Shell);
	const auto Id = Access::Selected(*F.Shell);
	GRID_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Id).Class == "TPropertyGrid");
	return Id;
}

TPropertyGrid& GridPreview(TFixture& F, std::string_view Id)
{
	const auto Ref = Access::Preview(*F.Shell).GetReference<TPropertyGrid>(Id);
	GRID_DESIGN_CHECK(Ref);
	return *Ref.Get();
}

bool GridNoNewDeferred(TFixture& F)
{
	const auto Current = Access::DeferredTotal(*F.Shell);
	if (Current == F.DeferredOnEntry)
		return true;
	const auto Failure = F.App.GetLastDeferredFailure();
	std::fprintf(stderr, "GRID_DESIGN_DEFERRED entry=%llu current=%llu last_source=%d\n", static_cast<unsigned long long>(F.DeferredOnEntry),
		static_cast<unsigned long long>(Current), Failure ? static_cast<int>(Failure->Source) : -1);
	if (Failure)
		try
		{
			std::rethrow_exception(Failure->Exception);
		}
		catch (const std::exception& E)
		{
			std::fprintf(stderr, "GRID_DESIGN_DEFERRED what=%s\n", E.what());
		}
		catch (...)
		{
			std::fprintf(stderr, "GRID_DESIGN_DEFERRED nonstandard=1\n");
		}
	return false;
}

void PropertyGridDesignerFoundation()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto& Catalog = Access::Catalog(S);
	const auto& Entry = Catalog.Find("TPropertyGrid");
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	unsigned Placeable = 0;
	for (std::size_t I = 0; I < Catalog.GetCount(); ++I)
		Placeable += Catalog.GetEntry(I).IsPlaceable() ? 1 : 0;

	GRID_DESIGN_CHECK(F.Control<TListView>("Toolbox").GetItems().GetCount() == 2 * Placeable + 1);
	GRID_DESIGN_CHECK(Entry.DisplayName == L"Property Grid" && Entry.Category == L"Data & Grids" && Entry.NameSeed == "PropertyGrid");
	GRID_DESIGN_CHECK(Entry.IsVisual() && Entry.IsPlaceable() && !Entry.TrayItem && !Entry.Type->GetVisualCapabilities().AcceptsChildren);
	GRID_DESIGN_CHECK(Entry.IconResource != Catalog.Find("TListView").IconResource);
	const auto Initial = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto Id = PlacePropertyGrid(F);
	const auto Placed = F.Snapshot();
	const auto& N = Node(Placed.GetDocument(), Id);
	GRID_DESIGN_CHECK(N.Name == "PropertyGrid1" && N.Parent.Id == F.Root() && N.Components.empty());
	GRID_DESIGN_CHECK(std::get<std::int64_t>(Value(N, "Divider")) == 120 && std::get<std::string>(Value(N, "Caption")) == "Property Grid");
	GRID_DESIGN_CHECK(F.Session().GetUndoCount() == History + 1 && Access::BrowserNode(S, Id));
	GRID_DESIGN_CHECK(!F.Control<TListView>("ComponentTray").FindItem(Id));
	F.Select(F.Root());
	F.Select(Id);
	Access::Settle(S);
	auto& Preview = GridPreview(F, Id);
	const auto Identity = Preview.GetIdentity();
	const auto Window = Preview.GetHandle();
	GRID_DESIGN_CHECK(Preview.GetMode() == TCreationMode::Design && Preview.GetRowCount() == 0 && Preview.GetControlCount() == 0 &&
		Preview.GetComponentCount() == 0);
	for (const auto Name : { "Name", "Caption", "Divider", "Geometry.x", "Geometry.y", "Geometry.width", "Geometry.height", "Align", "LayoutOrder",
			 "MinWidth", "MinHeight", "Enabled", "Visible", "OnSelectionChange", "OnAccepted", "OnError" })
		GRID_DESIGN_CHECK(!F.Row(Name).ReadOnly);
	GRID_DESIGN_CHECK(F.Row("Owner").ReadOnly && F.Row("Parent").ReadOnly);
	for (const auto Name : { "Rows", "SelectedKey" })
		GRID_DESIGN_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow(std::string("property:") + Name));
	GRID_DESIGN_CHECK(F.Row("Images").Editor == TPropertyEditorKind::Reference && !F.Row("Images").ReadOnly);
	GRID_DESIGN_CHECK(F.Row("Target").Editor == TPropertyEditorKind::Reference && !F.Row("Target").ReadOnly);
	GRID_DESIGN_CHECK(F.Control<TPropertyGrid>("PropertiesGrid").GetMode() == TCreationMode::Runtime &&
		F.Control<TPropertyGrid>("EventsGrid").GetMode() == TCreationMode::Runtime);
	GRID_DESIGN_CHECK(F.Control<TPropertyGrid>("PropertiesGrid").GetRowCount() > 0 && Preview.GetRowCount() == 0);
	NativeSendMessage(Window, WM_KEYDOWN, VK_F2, 0);
	GRID_DESIGN_CHECK(!Preview.BeginEdit() && !Preview.AcceptEdit());
	Preview.CancelEdit();
	GRID_DESIGN_CHECK(!Preview.HasPendingEdit() && Preview.GetControlCount() == 0 && F.Snapshot().GetDocument() == Placed.GetDocument());
	F.Type("Divider", L"177");
	F.Commit();
	Access::Settle(S);
	GRID_DESIGN_CHECK(GridPreview(F, Id).GetDivider() == 177 && F.Session().GetUndoCount() == History + 2);
	for (const auto Text : { L"-1", L"2147483648" })
	{
		const auto Before = F.Snapshot();
		const auto Count = F.Session().GetUndoCount();
		F.Type("Divider", Text);
		F.Commit();
		GRID_DESIGN_CHECK(F.Grid("Divider").HasPendingEdit() && !F.Grid("Divider").GetError().empty());
		GRID_DESIGN_CHECK(
			F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == Count && GridPreview(F, Id).GetDivider() == 177);
		F.Cancel();
	}
	const auto MaximumDivider =
		static_cast<int>(std::min<std::int64_t>(INT_MAX, static_cast<std::int64_t>(INT_MAX) * 96 / GridPreview(F, Id).GetWindowDpi()->Value));
	for (const auto Value : { 0, MaximumDivider, 177 })
	{
		const auto Count = F.Session().GetUndoCount();
		F.Type("Divider", std::to_wstring(Value));
		F.Commit();
		Access::Settle(S);
		GRID_DESIGN_CHECK(GridPreview(F, Id).GetDivider() == Value && F.Session().GetUndoCount() == Count + 1);
	}
	F.Type("Caption", L"Application properties");
	F.Commit();
	Access::Settle(S);
	for (const auto& [Event, Symbol] : std::array{ std::pair{ "OnSelectionChange", L"GridSelected" }, std::pair{ "OnAccepted", L"GridAccepted" },
			 std::pair{ "OnError", L"GridError" }, std::pair{ "OnGetRowImage", L"GridRowImage" } })
	{
		const auto Count = F.Session().GetUndoCount();
		F.Type(Event, Symbol);
		F.Commit();
		Access::Settle(S);
		GRID_DESIGN_CHECK(F.Session().GetUndoCount() == Count + 1 && F.Row(Event).Value == Symbol);
	}
	Access::InspectorPage(S, false);
	auto& Inspector = F.Control<TPropertyGrid>("PropertiesGrid");
	GRID_DESIGN_CHECK(Inspector.SelectRow("property:Target") && Inspector.BeginEdit());
	const auto Choices = F.Choices("Target");
	const auto RootId = F.Root();
	const auto RootToken = std::wstring(RootId.begin(), RootId.end());
	const auto At = std::find_if(Choices.begin(), Choices.end(),
		[&](const auto& Choice)
		{
			return Choice.Token == RootToken;
		});
	GRID_DESIGN_CHECK(At != Choices.end());
	GRID_DESIGN_CHECK(std::none_of(Choices.begin(), Choices.end(),
		[&](const auto& Choice)
		{
			return Choice.Token == std::wstring(Id.begin(), Id.end());
		}));
	auto& Field = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Inspector.GetEditControl());
	Field.SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
	NativeSendMessage(Field.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(S);
	GRID_DESIGN_CHECK(GridPreview(F, Id).GetTarget().Get() == Access::Preview(S).GetReference(F.Root()).Get());
	GRID_DESIGN_CHECK(GridPreview(F, Id).FindRow("property:Caption") && !GridPreview(F, Id).BeginEdit() && GridPreview(F, Id).GetControlCount() == 0);
	auto Seed = F.Session().BeginEdit("Bind row images");
	const auto Images = Seed.Insert("TImageList", F.Root(), {}, "RowImages");
	Seed.SetProperties(Id, std::array{ TFormProperty("Images", TDocumentReference(Images)) });
	GRID_DESIGN_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	GRID_DESIGN_CHECK(GridPreview(F, Id).GetImages().Get() == Access::Preview(S).GetReference(Images).Get());
	const auto BeforeRefresh = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	const TComponentRef<TPropertyGrid> Old(GridPreview(F, Id));
	const auto Generation = Access::Canvas(S).GetViewGeneration();
	Access::Refresh(S);
	Access::Settle(S);
	GRID_DESIGN_CHECK(GridPreview(F, Id).GetImages().Get() == Access::Preview(S).GetReference(Images).Get());
	GRID_DESIGN_CHECK(!Old && GridPreview(F, Id).GetIdentity() != Identity && Access::Canvas(S).GetViewGeneration() != Generation);
	GRID_DESIGN_CHECK(GridPreview(F, Id).FindRow("property:Caption") && GridPreview(F, Id).GetControlCount() == 0);
	GRID_DESIGN_CHECK(F.Snapshot().GetDocument() == BeforeRefresh.GetDocument() && F.Session().GetUndoCount() == Count);
	F.Click(K::Undo);
	F.Click(K::Redo);
	GRID_DESIGN_CHECK(F.Snapshot().GetDocument() == BeforeRefresh.GetDocument());
	GRID_DESIGN_CHECK(!F.App.GetLastException() && GridNoNewDeferred(F) && !IsWindowVisible(S.GetHandle()));
	GRID_DESIGN_CHECK(Initial.GetDocument() != Placed.GetDocument());
	std::printf(
		"7Q_DESIGN_FOUNDATION counts=30/26/20/21 leaf=1 preview_empty=1 inspector_runtime=1 divider=1 images=1 events=4 rebind_retirement=1 hidden=1\n");
}

void PropertyGridDesignerGeometry()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto Id = PlacePropertyGrid(F);
	const auto NativeGeometry = [&]
	{
		auto& Grid = GridPreview(F, Id);
		const auto Bounds = Grid.GetNativeBounds().value();
		RECT Native{};
		GRID_DESIGN_CHECK(GetWindowRect(Grid.GetHandle(), &Native));
		MapWindowPoints(nullptr, Grid.GetParent()->GetHandle(), reinterpret_cast<POINT*>(&Native), 2);
		std::printf("7Q_GRID_NATIVE model=%d,%d,%d,%d native=%ld,%ld,%ld,%ld\n", Bounds.Left, Bounds.Top, Bounds.Width, Bounds.Height, Native.left,
			Native.top, Native.right - Native.left, Native.bottom - Native.top);
		GRID_DESIGN_CHECK(Native.left == Bounds.Left);
		GRID_DESIGN_CHECK(Native.top == Bounds.Top);
		GRID_DESIGN_CHECK(Native.right - Native.left == Bounds.Width);
		GRID_DESIGN_CHECK(Native.bottom - Native.top == Bounds.Height);
	};
	for (const bool Resize : { false, true })
	{
		const auto Scene = Access::PreparedScene(S);
		GRID_DESIGN_CHECK(Scene.Eligible && !Scene.Fixed && Scene.Shape.GripCount == 8);
		GRID_DESIGN_CHECK(!Access::Scene(S).Snapshot && !Access::Active(S));
		NativeGeometry();
		const auto Before = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		auto Expected = std::get<Dcl::TChildGeometry>(GridPreview(F, Id).GetGeometry());
		if (Resize)
		{
			*Expected.Width += 17;
			*Expected.Height += 13;
		}
		else
		{
			Expected.Position.X += 17;
			Expected.Position.Y += 13;
		}
		auto Edit = F.Session().BeginEdit(Resize ? "Resize grid geometry" : "Move grid geometry");
		Edit.SetProperties(Id, std::array{ TFormProperty("Geometry", Dcl::TControlGeometry{ Expected }) });
		GRID_DESIGN_CHECK(F.Session().Commit(std::move(Edit)));
		Access::Settle(S);
		GRID_DESIGN_CHECK(GridPreview(F, Id).GetGeometry() == Dcl::TControlGeometry(Expected) && F.Session().GetUndoCount() == History + 1);
		NativeGeometry();
		GRID_DESIGN_CHECK(!Access::Active(S) && !GetCapture() && GridPreview(F, Id).GetRowCount() == 0);
		F.Click(K::Undo);
		GRID_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
		F.Click(K::Redo);
	}
	auto Seed = F.Session().BeginEdit("Grid page reveal");
	const auto Pages = Seed.Insert("TPageControl", F.Root(), F.Root(), "Pages", false,
		std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 400, 260 } }) });
	const auto First = Seed.Insert("TTabSheet", Pages, Pages, "First");
	const auto Second = Seed.Insert("TTabSheet", Pages, Pages, "Second");
	Seed.SetProperties(Pages, std::array{ TFormProperty("ActivePage", TDocumentReference(First)) });
	Seed.SetParent(Id, Second);
	Seed.SetProperties(Id, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	Seed.SetResultSelection(std::array<std::string_view, 1>{ F.Root() });
	GRID_DESIGN_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	const auto Before = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	F.Select(Id);
	Access::Settle(S);
	const auto PageView = Access::Preview(S).GetReference<TPageControl>(Pages);
	GRID_DESIGN_CHECK(PageView.Get()->GetActivePage().GetIdentity() == Access::Preview(S).GetReference<TTabSheet>(Second).GetIdentity());
	GRID_DESIGN_CHECK(PageView.Get()->GetConfiguredActivePage().GetIdentity() == Access::Preview(S).GetReference<TTabSheet>(First).GetIdentity());
	GRID_DESIGN_CHECK(Access::BrowserNode(S, Id) && Access::BrowserMapCount(S) == Before.GetDocument().GetData().Nodes.size());
	const auto Scene = Access::PreparedScene(S);
	GRID_DESIGN_CHECK(Scene.Fixed && Scene.Shape.GripCount == 0);
	RECT Client{};
	auto& Grid = GridPreview(F, Id);
	GRID_DESIGN_CHECK(GetClientRect(Grid.GetParent()->GetHandle(), &Client));
	GRID_DESIGN_CHECK(Grid.GetNativeBounds().value() == (TPixelBounds{ 0, 0, Client.right, Client.bottom }) && Grid.GetRowCount() == 0 &&
		Grid.GetControlCount() == 0);
	GRID_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == Count);
	GRID_DESIGN_CHECK(!F.App.GetLastException() && GridNoNewDeferred(F) && !IsWindowVisible(S.GetHandle()));
	std::printf(
		"7Q_DESIGN_GEOMETRY graph_move_resize=1 native_geometry=1 prepared_grips=8 one_history=1 client_align=1 inactive_sheet_reveal=1 configured_page_preserved=1\n");
}

#undef GRID_DESIGN_CHECK
