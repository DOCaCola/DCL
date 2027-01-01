struct TInactiveDisableFocusObservation
{
	using A = Dcl::Detail::TNativeAccessibilityTestAccess;
	inline static TInactiveDisableFocusObservation* Current = nullptr;
	A::TObserver Previous;
	unsigned Calls = 0;

	TInactiveDisableFocusObservation()
		: Previous(A::Observe(Observe))
	{
		Current = this;
	}

	~TInactiveDisableFocusObservation()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		if (std::string_view(O.Event) == "native-focus-call")
			++Current->Calls;
		if (Current->Previous)
			Current->Previous(O);
	}
};

void PropertyGridPresentation(DclDesigner::TDesignerShell& Shell)
{
	std::optional<Fs::path> Folder;
	const auto Length = GetEnvironmentVariableW(L"DCL_7Q_CAPTURE_ROOT", nullptr, 0);
	if (Length)
	{
		std::wstring Output(Length, L'\0');
		CHECK(GetEnvironmentVariableW(L"DCL_7Q_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
		Output.resize(Length - 1);
		Folder = Fs::absolute(Output);
		Fs::create_directories(*Folder);
	}
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	auto& Session = Access::Session(Shell);
	const auto Prior = Session.GetSnapshot();
	const auto Root = Prior.GetDocument().GetData().Root;
	auto Edit = Session.BeginEdit("Property Grid presentation");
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
			TFormProperty("Caption", std::string("Property Grid application form")) });
	const auto Id = Edit.Insert("TPropertyGrid", Root, Root, "ApplicationProperties", false,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TChildGeometry>(
								std::get<Dcl::TControlGeometry>(*Dcl::TPropertyGrid::StaticClass().FindDefault("Geometry")));
							Geometry.Position.X = 40;
							Geometry.Position.Y = 50;
							Geometry.Width = 380;
							Geometry.Height = 240;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("Divider", std::int64_t{ 180 }), TFormProperty("Caption", std::string("Application properties")) });
	Edit.SetEventSymbol(Id, "OnSelectionChange", "GridSelected");
	Edit.SetEventSymbol(Id, "OnAccepted", "GridAccepted");
	Edit.SetEventSymbol(Id, "OnError", "GridError");
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
	CHECK(Session.Commit(std::move(Edit)));
	Access::InspectorPage(Shell, false);
	Access::Settle(Shell);
	auto& Properties = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	Properties.SetDivider(150);
	CHECK(Properties.SelectRow("property:Divider"));
	const auto Before = Session.GetSnapshot();
	const auto History = Session.GetUndoCount();
	const auto Preview = Access::Preview(Shell).GetReference<TPropertyGrid>(Id);
	CHECK(Preview);
	CHECK(Preview.Get()->GetMode() == TCreationMode::Design && Preview.Get()->GetRowCount() == 0 && Preview.Get()->GetControlCount() == 0 &&
		!Preview.Get()->HasPendingEdit());
	CHECK(Preview.Get()->GetDivider() == 180 && Preview.Get()->GetCaption() == L"Application properties");
	CHECK(Properties.FindRow("property:Divider")->Value == L"180" && !Properties.FindRow("property:Divider")->ReadOnly);
	const auto Scene = Access::Scene(Shell);
	CHECK(Scene.Eligible);
	CHECK(Scene.Shape.GripCount == 8);
	CHECK(Scene.Id == Id);
	const auto Fresh = Access::PreparedScene(Shell);
	CHECK(Fresh.Eligible && Fresh.Shape.GripCount == 8 && Fresh.Id == Scene.Id);
	CHECK(&Fresh.Snapshot.GetDocument() == &Scene.Snapshot.GetDocument());
	CHECK(Fresh.DocumentSerial == Scene.DocumentSerial && Fresh.SelectionSerial == Scene.SelectionSerial);
	CHECK(Fresh.NativeGeneration == Scene.NativeGeneration && Fresh.LayoutRevision == Scene.LayoutRevision &&
		Fresh.ParentRevision == Scene.ParentRevision);
	CHECK(Fresh.Selected.GetIdentity() == Scene.Selected.GetIdentity() && Fresh.Parent.GetIdentity() == Scene.Parent.GetIdentity());
	CHECK(Fresh.Bounds == Scene.Bounds && Fresh.Shape.Count == Scene.Shape.Count);
	for (std::size_t I = 0; I < std::min(Fresh.Shape.Count, Scene.Shape.Count); ++I)
	{
		CHECK(Fresh.Shape.Projected[I].Bounds == Scene.Shape.Projected[I].Bounds);
		CHECK(Fresh.Shape.Cells[I].Color == Scene.Shape.Cells[I].Color);
	}

	auto Form = MakeComponent<TForm>(TConstructionContext(Shell.GetContext()));
	Form->Caption = L"Application Property Grid";
	Form->SetWindowOwner(TComponentRef<TForm>(Shell));
	Form->SetGeometry(Dcl::TFormGeometry{ { Work.left + 40, Work.top + 40 }, { 540, 380 } });
	auto& Help = Form->Create<TLabel>();
	Help.Parent = Form.get();
	Help.Align = TAlign::Bottom;
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Help.GetGeometry());
		Geometry.Height = 42;
		Help.SetGeometry(Geometry);
	}
	Help.Caption = L"Edit values inline. Dialog properties open a separate editor.";
	auto& Grid = Form->Adopt(MakeComponent<TPropertyGrid>(TConstructionContext(Form->GetContext(), {}, GetBuiltinFormComponents())));
	Grid.Parent = Form.get();
	Grid.Align = TAlign::Client;
	Grid.SetDivider(210);
	Grid.SetPropertySort(TPropertySort::Unsorted);
	TPropertyGridRow Group;
	Group.Key = "general";
	Group.Name = L"General";
	Group.Editor = TPropertyEditorKind::Parent;
	TPropertyGridRow Title;
	Title.Key = "title";
	Title.Parent = Group.Key;
	Title.Name = L"Document title";
	Title.Value = L"Quarterly report";
	TPropertyGridRow State;
	State.Key = "state";
	State.Parent = Group.Key;
	State.Name = L"Publication";
	State.Value = L"Draft";
	State.Editor = TPropertyEditorKind::Choice;
	State.Choices = { { L"Draft", L"Draft" }, { L"Published", L"Published" } };
	TPropertyGridRow Reference;
	Reference.Key = "workspace";
	Reference.Parent = Group.Key;
	Reference.Name = L"Workspace";
	Reference.Value = L"Current project";
	Reference.ChoiceToken = L"current";
	Reference.Editor = TPropertyEditorKind::Reference;
	Reference.Choices = { { L"Current project", L"current" }, { L"Shared workspace", L"shared" } };
	TPropertyGridRow Dialog;
	Dialog.Key = "tags";
	Dialog.Parent = Group.Key;
	Dialog.Name = L"Tags";
	Dialog.Value = L"2 items";
	Dialog.Editor = TPropertyEditorKind::Dialog;
	Dialog.DialogValue = TStringList(std::array<std::wstring_view, 2>{ L"Reports", L"Review" });
	TPropertyGridRow ReadOnly;
	ReadOnly.Key = "version";
	ReadOnly.Parent = Group.Key;
	ReadOnly.Name = L"Build number";
	ReadOnly.Value = L"2026.10";
	ReadOnly.ReadOnly = true;
	Grid.SetRows(std::array{ Group, Title, State, Reference, Dialog, ReadOnly });
	RealizeHost(*Form, TDesktopPolicy::VisibleNoActivate);
	CHECK(GetWindow(Form->GetHandle(), GW_OWNER) == Shell.GetHandle() && IsWindowEnabled(Shell.GetHandle()));

	CHECK(GetActiveWindow() == Form->GetHandle() && Grid.SelectRow("title") && Grid.BeginEdit());
	CHECK(GetFocus() == Grid.GetEditControl()->GetHandle());
	Grid.CancelEdit();
	SetActiveWindow(Shell.GetHandle());
	CHECK(GetActiveWindow() == Shell.GetHandle());

	const auto ActiveBeforeEditor = GetActiveWindow(), FocusBeforeEditor = GetFocus();
	CHECK(IsWindowVisible(Form->GetHandle()) && ActiveBeforeEditor != Form->GetHandle());
	CHECK(Grid.SelectRow("title") && Grid.BeginEdit());
	CHECK(GetActiveWindow() == ActiveBeforeEditor && GetFocus() == FocusBeforeEditor);
	{
		TInactiveDisableFocusObservation Observation;
		const auto CaptureBefore = GetCapture();
		const auto InitialFailures = Failures;
		Grid.SetEnabled(false);
		Grid.SetEnabled(true);
		CHECK(Observation.Calls == 0 && IsWindowVisible(Form->GetHandle()));
		CHECK(GetFocus() == FocusBeforeEditor && GetActiveWindow() == ActiveBeforeEditor && GetCapture() == CaptureBefore);
		if (Failures == InitialFailures)
			std::puts("DISABLED_FOCUS_INACTIVE visible=1 no_focus_call=1 focus_active_foreground_capture_preserved=1");
	}
	std::puts("7T_GRID_INACTIVE_EDIT background_active_focuses=1 visible_inactive=1 foreground_active_focus_preserved=1");
	auto* Text = dynamic_cast<TTextEdit*>(Grid.GetEditControl());
	CHECK(Text);
	if (!Text)
		throw TScenarioFailure{};
	Text->SelectAll();
	NativeSendMessage(Text->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"Quarterly report - review"));
	CHECK(Grid.GetRowCount() == 6 && Grid.GetSelectedKey() == "title" && Grid.HasPendingEdit());
	CHECK(Grid.FindRow("title")->Value == L"Quarterly report" && Text->GetEditText() == L"Quarterly report - review");
	CHECK(Grid.FindRow("general")->Expanded && Grid.FindRow("version")->ReadOnly);
	CHECK(Grid.FindRow("state")->Editor == TPropertyEditorKind::Choice && Grid.FindRow("workspace")->ChoiceToken == L"current");
	CHECK(Grid.FindRow("tags")->Editor == TPropertyEditorKind::Dialog && std::get<TStringList>(Grid.FindRow("tags")->DialogValue).GetCount() == 2);
	CHECK(Grid.GetComponentCount() == 0 && Grid.GetControlCount() == 3);
	for (std::size_t I = 0; I < Grid.GetControlCount(); ++I)
		if (auto* Combo = dynamic_cast<Dcl::Detail::TGridPickEdit*>(&Grid.GetControl(I)))
			CHECK(!Combo->GetDroppedDown());
	RECT Client{}, Native{};
	CHECK(GetClientRect(Grid.GetHandle(), &Client) && GetWindowRect(Text->GetHandle(), &Native));
	MapWindowPoints(nullptr, Grid.GetHandle(), reinterpret_cast<POINT*>(&Native), 2);
	CHECK(Native.left == LogicalToPixels(TLogicalPoint{ 210, 0 }, Grid.GetWindowDpi().value()).X + 1 && Native.right == Client.right &&
		Native.bottom > Native.top);
	CHECK(Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.GetUndoCount() == History);

	if (Folder)
	{
		CaptureWindowScene(Shell, Form->GetHandle(), *Folder / L"property-grid-runtime-owner.bmp", false, nullptr, true, nullptr, true);
		const TWindowImage PropertiesImage(Shell.GetHandle());
		const auto Bounds = PropertiesImage.GetBounds();
		Access::InspectorPage(Shell, true);
		Access::Settle(Shell);
		auto& Events = RequireComponent<TPropertyGrid>(Shell, "EventsGrid");
		Events.SetDivider(150);
		for (const auto& [Name, Value] : std::array{ std::pair{ "OnSelectionChange", L"GridSelected" }, std::pair{ "OnAccepted", L"GridAccepted" },
				 std::pair{ "OnError", L"GridError" } })
		{
			const auto* Row = Events.FindRow(std::string("event:") + Name);
			CHECK(Row && Row->Value == Value && !Row->ReadOnly);
		}
		CHECK(Events.SelectRow("event:OnAccepted") && !Events.HasPendingEdit());
		CHECK(Access::Selected(Shell) == Id && Preview.Get()->GetRowCount() == 0 && Preview.Get()->GetControlCount() == 0);
		CHECK(Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.GetUndoCount() == History);
		const TWindowImage EventsImage(Shell.GetHandle());
		TImageBitmap Composite((Bounds.right - Bounds.left) * 2 + 16, Bounds.bottom - Bounds.top);
		const RECT Area{ 0, 0, Composite.Width, Composite.Height };
		CHECK(FillRect(Composite.Dc, &Area, GetSysColorBrush(COLOR_APPWORKSPACE)));
		CHECK(BitBlt(Composite.Dc, 0, 0, Bounds.right - Bounds.left, Composite.Height, PropertiesImage.GetDc(), 0, 0, SRCCOPY));
		CHECK(BitBlt(
			Composite.Dc, Bounds.right - Bounds.left + 16, 0, Bounds.right - Bounds.left, Composite.Height, EventsImage.GetDc(), 0, 0, SRCCOPY));
		CHECK(GdiFlush());
		Composite.Save(*Folder / L"property-grid-designer-inspectors.bmp");
		std::printf("7Q_GRID_CAPTURE images=2 owned_memory=1 configuration_events_views=1 preview_empty=1 semantics_before_render=1 extra_shows=0\n");
	}
	Grid.CancelEdit();
	Form.reset();
	CHECK(Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.GetUndoCount() == History);
}
