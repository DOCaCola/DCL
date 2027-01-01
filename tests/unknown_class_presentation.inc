void UnknownClassPresentation(DclDesigner::TDesignerShell& Shell)
{
	namespace Data = UnknownPackageFixture;

	const auto Window = Shell.GetHandle();
	const auto Work = CaptureWorkArea(Window);
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	// This existing presentation host includes Meter for its preceding package scene.
	// An independently absent class exercises unavailable presentation in the same host.
	auto Text = Data::Text();
	for (const auto Class : { Data::MeterClass, std::string_view(R"("TExampleMeter")") })
	{
		const auto At = Text.find(Class);
		CHECK(At != Text.npos);
		if (At == Text.npos)
			throw TScenarioFailure{};
		Text.replace(At, Class.size(), R"("MissingMeter")");
	}
	const auto Path = Directory / L"unknown-presentation.dclForm";
	{
		std::ofstream File(Path, std::ios::binary);
		File << Text;
		File.close();
		CHECK(File.good());
	}
	Access::LoadFixture(Shell, Path);
	Access::Select(Shell, Data::Meter);
	auto& Session = Access::Session(Shell);
	auto TrayEdit = Session.BeginEdit("Whole tray selection presentation");
	const auto First = TrayEdit.Insert("TComponent", Data::Root, {}, "FirstData", false);
	const auto Primary = TrayEdit.Insert("TComponent", Data::Root, {}, "PrimaryData", false);
	CHECK(Session.Commit(std::move(TrayEdit)));
	Access::Select(Shell, Data::Meter);
	Access::InspectorPage(Shell, false);
	Access::Settle(Shell);
	auto& Grid = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	Grid.SetDivider(140);
	CHECK(Grid.SelectRow("opaque:class"));
	Access::Settle(Shell);
	const auto Before = Session.GetSnapshot();
	const auto History = Session.GetUndoCount();
	CHECK(Node(Before.GetDocument(), Data::Meter).Opaque && Node(Before.GetDocument(), Data::Second).Opaque);
	const auto* Class = Grid.FindRow("opaque:class");
	const auto* Level = Grid.FindRow("opaque:property:1");
	CHECK(Class && Class->ReadOnly && Class->Value == L"MissingMeter");
	CHECK(Level && Level->ReadOnly && Level->Name == L"Level" && Level->Value == L"67");
	CHECK(!Grid.FindRow("property:Level") && !Grid.FindRow("property:Geometry"));
	const auto* Event = RequireComponent<TPropertyGrid>(Shell, "EventsGrid").FindRow("opaque:event:0");
	CHECK(Event && Event->ReadOnly && Event->Name == L"OnLevelChange");
	const auto Scene = Access::Scene(Shell), Fresh = Access::PreparedScene(Shell);
	CHECK(!Scene.Eligible && Scene.Fixed && Scene.Shape.GripCount == 0 && Scene.Id == Data::Meter);
	CHECK(!Fresh.Eligible && Fresh.Fixed && Fresh.Id == Scene.Id && Fresh.NativeGeneration == Scene.NativeGeneration);
	CHECK(Fresh.Rectangle.Left == Scene.Rectangle.Left && Fresh.Rectangle.Top == Scene.Rectangle.Top &&
		Fresh.Rectangle.Right == Scene.Rectangle.Right && Fresh.Rectangle.Bottom == Scene.Rectangle.Bottom);
	const auto Placeholder = Access::Preview(Shell).GetReference<TCustomControl>(Data::Meter);
	const auto Button = Access::Preview(Shell).GetReference<TButton>(Data::Button);
	const auto List = Access::Preview(Shell).GetReference<TListView>(Data::List);
	CHECK(Placeholder && Button && List);
	if (!Placeholder || !Button || !List)
		throw TScenarioFailure{};
	CHECK(IsWindowVisible(Placeholder.Get()->GetHandle()) && IsWindowVisible(Button.Get()->GetHandle()) && IsWindowVisible(List.Get()->GetHandle()));
	POINT Center{ 105, 36 };
	SetLastError(0);
	CHECK(MapWindowPoints(Placeholder.Get()->GetHandle(), Access::Canvas(Shell).GetHandle(), &Center, 1) || !GetLastError());
	CHECK(Access::HitVisual(Shell, Center) == Data::Meter);
	RequireCaptureContainment(Window);
	{
		TPresentationFont Font(Placeholder.Get()->GetHandle());
		RECT Client{};
		CHECK(GetClientRect(Placeholder.Get()->GetHandle(), &Client));
		CheckPresentationText(*Placeholder.Get(), Font.Font, L"MissingMeter\nMeter\nUnavailable", { 5, 4, Client.right - 5, Client.bottom - 4 },
			DT_LEFT | DT_WORDBREAK | DT_NOPREFIX, "placeholder");
		Session.Select(std::array<std::string_view, 3>{ Data::Meter, First, Primary });
		Access::Settle(Shell);
		auto& Tray = RequireComponent<TListView>(Shell, "ComponentTray");
		const auto Current = Tray.GetCurrentSelection();
		CHECK(Current.Keys == std::vector<std::string>({ First, Primary }) && Current.PrimaryKey == Primary);
		CHECK(NativeSendMessage(Tray.GetHandle(), LVM_GETSELECTEDCOUNT, 0, 0) == 2);
		const auto Whole = Access::PreparedScene(Shell);
		CHECK(Whole.Marks.size() == 3 && Whole.Marks[0].Id == Data::Meter && Whole.Marks[0].Shape.Count == 4 && Whole.Marks[0].Shape.GripCount == 0 &&
			Whole.Marks[2].Primary && !Whole.Marks[2].Control && !Whole.Eligible);
		const auto Plane = FindWindowExW(GetParent(Access::Canvas(Shell).GetHandle()), nullptr, L"Dcl.Native.DesignAdornment", nullptr);
		CHECK(Plane && Whole.Cells.size() == 4);
		std::vector<Detail::TProjectedAdornmentCell> Cells(Whole.Cells.size());
		CHECK(Detail::TDesignTestAccess::AdornmentCells(Access::Canvas(Shell), Cells) == Cells.size());
		RECT View{};
		CHECK(GetClientRect(Access::Canvas(Shell).GetHandle(), &View));
		TImageBitmap Memory(View.right, View.bottom);
		CHECK(FillRect(Memory.Dc, &View, GetSysColorBrush(COLOR_WINDOW)));
		NativeSendMessage(Plane, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
		CHECK(GdiFlush());
		for (std::size_t I = 0; I < Cells.size(); ++I)
		{
			CHECK(Detail::ProjectAdornment(Whole.Cells[I], Whole.AdornmentView, Whole.AdornmentView->Generation).value() == Cells[I]);
			const auto& R = Cells[I].Bounds;
			CHECK(Memory.Pixel(R.Left + R.Width / 2, R.Top + R.Height / 2) == Cells[I].Color);
		}
		CHECK(RequireComponent<TTreeView>(Shell, "Components").GetViewMarks().size() == 3);
		CHECK(Access::HitVisual(Shell, Center) == Data::Meter);
		std::puts(
			"7T_WHOLE_SELECTION_PRESENTATION nonvisual_primary=1 secondary_placeholder_outline=4 browser_selected=3 owned_memory_cells=exact root_hit=exact extra_shows=0 extra_hosts=0");
		if (const auto Output = PolishCapturePath(L"tray-selection-placeholder-font.bmp"))
			CaptureWindowScene(Shell, Window, *Output);
		std::puts(
			"7S_TRAY_PRESENTATION whole_selection=2 primary_marker=1 visual_selection_retained=1 placeholder_font=borrowed extra_shows=0 extra_hosts=0");
		Access::Select(Shell, Data::Meter);
		Access::Settle(Shell);
	}
	const auto Length = GetEnvironmentVariableW(L"DCL_7V_CAPTURE_ROOT", nullptr, 0);
	if (Length)
	{
		std::wstring Output(Length, L'\0');
		CHECK(GetEnvironmentVariableW(L"DCL_7V_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
		Output.resize(Length - 1);
		const auto Folder = Fs::absolute(Output);
		Fs::create_directories(Folder);
		CaptureWindowScene(Shell, Window, Folder / L"unknown-class-placeholder.bmp");
	}
	CHECK(&Session.GetSnapshot().GetDocument() == &Before.GetDocument() && Session.GetUndoCount() == History);
	CHECK(Shell.GetHandle() == Window);
	std::printf(
		"7V_UNKNOWN_PRESENTATION selected=MissingMeter fixed_outline=1 grips=0 known_button_list=visible inspector=read_only root_hit=exact extra_shows=0 extra_hosts=0 owned_memory=1 images=%d\n",
		Length ? 1 : 0);
}
