void CustomControlPresentation(DclDesigner::TDesignerShell& Shell)
{
	const auto RootWindow = Shell.GetHandle();
	const auto Work = CaptureWorkArea(RootWindow);
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	auto& Session = Access::Session(Shell);
	const auto Prior = Session.GetSnapshot();
	const auto Root = Prior.GetDocument().GetData().Root;
	auto Edit = Session.BeginEdit("Custom application component presentation");
	const auto Children = Node(Prior.GetDocument(), Root).Components;
	if (!Children.empty())
	{
		std::vector<std::string_view> Ids(Children.begin(), Children.end());
		Edit.Delete(Ids);
	}
	Edit.SetProperties(Root,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TFormGeometry>(
								std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Root), "Geometry")));
							Geometry.ClientSize.Width = 460;
							Geometry.ClientSize.Height = 270;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("Caption", std::string("Design application Meter")) });
	const auto Id = Edit.Insert("TExampleMeter", Root, Root, "ApplicationMeter", false,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TChildGeometry>(
								std::get<Dcl::TControlGeometry>(*DclExample::TMeter::StaticClass().FindDefault("Geometry")));
							Geometry.Position.X = 32;
							Geometry.Position.Y = 50;
							Geometry.Width = 340;
							Geometry.Height = 88;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("Level", std::int64_t{ 65 }), TFormProperty("Emphasized", false),
			TFormProperty("Caption", std::string("Design component — 65 percent")) });
	Edit.SetEventSymbol(Id, "OnLevelChange", "ApplicationLevelChanged");
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
	CHECK(Session.Commit(std::move(Edit)));
	Access::InspectorPage(Shell, false);
	Access::Settle(Shell);
	auto& Properties = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	Properties.SetDivider(150);
	CHECK(Properties.SelectRow("property:Level"));
	const auto Preview = Access::Preview(Shell).GetReference<DclExample::TMeter>(Id);
	CHECK(Preview);
	if (!Preview)
		throw TScenarioFailure{};
	auto& Design = *Preview.Get();
	CHECK(typeid(Design) == typeid(DclExample::TMeter) && Design.GetMode() == TCreationMode::Design);
	CHECK(Design.GetLevel() == 65 && !Design.GetEmphasized() && Design.GetCaption() == L"Design component — 65 percent");
	CHECK(Design.GetOnLevelChange().GetBindingKind() == TEventBindingKind::Empty);
	const auto Scene = Access::Scene(Shell), Fresh = Access::PreparedScene(Shell);
	CHECK(Scene.Eligible && !Scene.Fixed && Scene.Shape.GripCount == 8 && Scene.Id == Id);
	CHECK(Fresh.Eligible && Fresh.Id == Scene.Id && Fresh.NativeGeneration == Scene.NativeGeneration && Fresh.Bounds == Scene.Bounds);
	CHECK(Fresh.Selected.GetIdentity() == Scene.Selected.GetIdentity() && &Fresh.Snapshot.GetDocument() == &Scene.Snapshot.GetDocument());
	const auto* Level = Properties.FindRow("property:Level");
	const auto* Emphasized = Properties.FindRow("property:Emphasized");
	CHECK(Level && Level->Value == L"65" && !Level->ReadOnly);
	CHECK(Emphasized && Emphasized->Choices.size() == 2 && !Emphasized->ReadOnly);
	const auto CanvasBounds = NativeRect(Access::Canvas(Shell).GetHandle(), RootWindow);
	const auto& Components = TPackageMeterDesignerTag::Profile().GetComponents();
	auto Pending = Components->GetRegistry().Create("TExampleMeter", TConstructionContext(Shell.GetContext()));
	auto& Runtime = dynamic_cast<DclExample::TMeter&>(Shell.Adopt(std::move(Pending)));
	CHECK(&Components->Describe(Runtime) == Components->GetRegistry().Find("TExampleMeter"));
	Runtime.Name = "RuntimeApplicationMeter";
	Runtime.Parent = &Shell;
	Runtime.SetGeometry(TChildGeometry{
		PixelsToLogical(TPixelPoint{ static_cast<int>(CanvasBounds.left + 32), static_cast<int>(CanvasBounds.bottom - 140) }, *Shell.GetWindowDpi()),
		340, 96 });
	Runtime.SetCaption(L"Runtime application component — 75 percent");
	Runtime.SetLevel(75);
	Runtime.SetEmphasized(true);
	Runtime.Realize();
	std::vector<TComponentRef<TControl>> Order;
	for (std::size_t I = 0; I < Shell.GetControlCount(); ++I)
		if (&Shell.GetControl(I) != &Runtime)
			Order.emplace_back(Shell.GetControl(I));
	Order.emplace_back(Runtime);
	Shell.ReorderControls(Order);
	Access::Settle(Shell);
	CHECK(Runtime.GetMode() == TCreationMode::Runtime && Runtime.GetParent() == &Shell && GetParent(Runtime.GetHandle()) == RootWindow);
	RECT Client{};
	CHECK(GetClientRect(RootWindow, &Client));
	const auto RuntimeBounds = NativeRect(Runtime.GetHandle(), RootWindow);
	CHECK(RuntimeBounds.left >= 0 && RuntimeBounds.top >= 0 && RuntimeBounds.right <= Client.right && RuntimeBounds.bottom <= Client.bottom);
	const auto DesignBounds = NativeRect(Design.GetHandle(), RootWindow);
	RECT Intersection{};
	CHECK(!IntersectRect(&Intersection, &RuntimeBounds, &DesignBounds));
	CHECK(RuntimeBounds.left == CanvasBounds.left + 32 && RuntimeBounds.top == CanvasBounds.bottom - 140 &&
		RuntimeBounds.right - RuntimeBounds.left == 340 && RuntimeBounds.bottom - RuntimeBounds.top == 96);
	CHECK(IsWindowVisible(RootWindow) && IsWindowVisible(Runtime.GetHandle()) && IsWindowVisible(Design.GetHandle()));
	PackagePresentationIcon(Shell);
	const auto Before = Session.GetSnapshot();
	const auto History = Session.GetUndoCount();
	const std::array Subjects{ Runtime.GetHandle(), Design.GetHandle() };
	const TWindowImage PropertiesImage(RootWindow, Subjects);
	const auto ImageBounds = PropertiesImage.GetBounds();
	const auto Paint = [&](DclExample::TMeter& Meter, const char* Name)
	{
		RECT R{};
		CHECK(GetClientRect(Meter.GetHandle(), &R));
		POINT Origin{};
		CHECK(ClientToScreen(Meter.GetHandle(), &Origin));
		const auto Filled = (static_cast<std::int64_t>(R.right - 8) * Meter.GetLevel()) / 100;
		unsigned Different = 0, Compared = 0;
		for (int Y = 24; Y < R.bottom - 4; ++Y)
			for (int X = 4; X < R.right - 4; ++X)
			{
				const auto Expected = GetSysColor(X < 4 + Filled ? (Meter.GetEmphasized() ? COLOR_HIGHLIGHT : COLOR_WINDOWTEXT) : COLOR_3DSHADOW);
				if (PropertiesImage.PixelAtScreen({ Origin.x + X, Origin.y + Y }) != Expected)
					++Different;
				++Compared;
			}
		std::printf("7R_CUSTOM_PAINT kind=%s hwnd=%p parent=%p origin=%ld,%ld client=%ld,%ld level=%lld emphasized=%d compared=%u different=%u\n",
			Name, Meter.GetHandle(), GetParent(Meter.GetHandle()), Origin.x, Origin.y, R.right, R.bottom, static_cast<long long>(Meter.GetLevel()),
			Meter.GetEmphasized(), Compared, Different);
		CHECK(Compared > 0);
		if (Different)
		{
			PropertiesImage.Report(Meter.GetHandle(), Name);
			CHECK(Different == 0);
			throw TScenarioFailure{};
		}
	};
	Paint(Runtime, "runtime");
	Paint(Design, "design");
	std::optional<Fs::path> Folder;
	const auto Length = GetEnvironmentVariableW(L"DCL_7U_CAPTURE_ROOT", nullptr, 0);
	if (Length)
	{
		std::wstring Output(Length, L'\0');
		CHECK(GetEnvironmentVariableW(L"DCL_7U_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
		Output.resize(Length - 1);
		Folder = Fs::absolute(Output);
		Fs::create_directories(*Folder);
	}
	Access::InspectorPage(Shell, true);
	Access::Settle(Shell);
	auto& Events = RequireComponent<TPropertyGrid>(Shell, "EventsGrid");
	Events.SetDivider(150);
	const auto* Event = Events.FindRow("event:OnLevelChange");
	CHECK(Event && Event->Value == L"ApplicationLevelChanged" && !Event->ReadOnly);
	CHECK(Events.SelectRow("event:OnLevelChange"));
	CHECK(Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.GetUndoCount() == History && Access::Selected(Shell) == Id);
	const TWindowImage EventsImage(RootWindow, Subjects);
	PolishEventPresentation(Shell, Design, Runtime);
	CHECK(Shell.GetHandle() == RootWindow);
	std::printf(
		"7R_CUSTOM_PRESENTATION show_delta=0 host_delta=0 runtime_parent=shell design_parent=preview selected_exact=1 scene=1 property=Level65 event=ApplicationLevelChanged paint_bars=2 capture_images=%d\n",
		Folder ? 2 : 0);
	const auto ManagerImage = PackageManagerPresentation(Shell);
	if (Folder)
	{
		const auto Width = ImageBounds.right - ImageBounds.left, Height = ImageBounds.bottom - ImageBounds.top;
		const auto ManagerBounds = ManagerImage->GetBounds();
		const auto ManagerWidth = ManagerBounds.right - ManagerBounds.left, ManagerHeight = ManagerBounds.bottom - ManagerBounds.top;
		TImageBitmap Context(Width + 16 + ManagerWidth, (std::max)(Height, ManagerHeight)), Composite(Width * 2 + 16, Height);
		const RECT ContextArea{ 0, 0, Context.Width, Context.Height };
		CHECK(FillRect(Context.Dc, &ContextArea, GetSysColorBrush(COLOR_APPWORKSPACE)));
		CHECK(BitBlt(Context.Dc, 0, 0, Width, Height, PropertiesImage.GetDc(), 0, 0, SRCCOPY));
		CHECK(BitBlt(Context.Dc, Width + 16, 0, ManagerWidth, ManagerHeight, ManagerImage->GetDc(), 0, 0, SRCCOPY));
		const RECT Area{ 0, 0, Composite.Width, Composite.Height };
		CHECK(FillRect(Composite.Dc, &Area, GetSysColorBrush(COLOR_APPWORKSPACE)));
		CHECK(BitBlt(Composite.Dc, 0, 0, Width, Height, PropertiesImage.GetDc(), 0, 0, SRCCOPY));
		CHECK(BitBlt(Composite.Dc, Width + 16, 0, Width, Height, EventsImage.GetDc(), 0, 0, SRCCOPY));
		CHECK(GdiFlush());
		Context.Save(*Folder / L"package-runtime-design-manager.bmp");
		Composite.Save(*Folder / L"package-designer-properties-events.bmp");
		std::printf("7U_PACKAGE_CAPTURE images=2 owned_memory=1 semantics_pixels_before_save=1 manager_pending=1\n");
	}
	Shell.Erase(Runtime);
	CHECK(Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.GetUndoCount() == History);
}
