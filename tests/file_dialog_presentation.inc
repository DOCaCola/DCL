void FileDialogPresentation(DclDesigner::TDesignerShell& Shell)
{
	std::optional<Fs::path> Folder;
	const auto Length = GetEnvironmentVariableW(L"DCL_7P_CAPTURE_ROOT", nullptr, 0);
	if (Length)
	{
		std::wstring Output(Length, L'\0');
		CHECK(GetEnvironmentVariableW(L"DCL_7P_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
		Output.resize(Length - 1);
		Folder = Fs::absolute(Output);
		Fs::create_directories(*Folder);
	}
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	auto& Session = Access::Session(Shell);
	const auto Prior = Session.GetSnapshot();
	const auto Root = Prior.GetDocument().GetData().Root;
	auto Edit = Session.BeginEdit("File dialog presentation fixture");
	const auto Children = Node(Prior.GetDocument(), Root).Components;
	if (!Children.empty())
	{
		std::vector<std::string_view> Ids;
		for (const auto& Id : Children)
			Ids.push_back(Id);
		Edit.Delete(Ids);
	}
	Edit.SetProperties(Root,
		std::array{ TFormProperty{ "Caption", std::string("File dialog components") },
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry = std::get<Dcl::TFormGeometry>(
						std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Root), "Geometry")));
					Geometry.ClientSize.Width = 560;
					Geometry.ClientSize.Height = 390;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
	const TFormFileDialogFilterCollection Filters(
		std::array{ TFormFileDialogFilter{ "Forms", "*.dclForm" }, TFormFileDialogFilter{ "All files", "*.*" } });
	const auto Open = Edit.Insert("TFileOpenDialog", Root, {}, "OpenForm", false,
		std::array{ TFormProperty{ "Filters", Filters }, TFormProperty{ "FilterIndex", std::int64_t{ 1 } },
			TFormProperty{ "Title", std::string("Open a component form") } });
	const auto Save = Edit.Insert("TFileSaveDialog", Root, {}, "SaveForm", false,
		std::array{ TFormProperty{ "Filters", Filters }, TFormProperty{ "Title", std::string("Save a component form") } });
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Open });
	CHECK(Session.Commit(std::move(Edit)));
	Access::InspectorPage(Shell, false);
	Access::Settle(Shell);
	const auto Before = Session.GetSnapshot();
	const auto History = Session.GetUndoCount();

	const int Visibility = FilterAccess::Visibility();
	FilterAccess::Visibility(SW_SHOWNOACTIVATE);

	struct TReset
	{
		int Visibility;

		~TReset()
		{
			FilterAccess::Visibility(Visibility);
			FilterAccess::Opened(nullptr);
			DesignerFiltersActor = {};
		}
	} Reset{ Visibility };

	unsigned Opened = 0;
	DesignerFiltersActor = [&](TFileFiltersDialog& D)
	{
		++Opened;
		ApplyDesktop(D.GetHandle(), TDesktopPolicy::VisibleNoActivate);
		CHECK(IsWindowVisible(D.GetHandle()) && GetWindow(D.GetHandle(), GW_OWNER) == Shell.GetHandle());
		CHECK(!IsWindowEnabled(Shell.GetHandle()) && D.GetDialogActive());
		RequireCaptureContainment(Shell.GetHandle());
		RequireCaptureContainment(D.GetHandle());
		auto& Tools = FilterAccess::Toolbar(D);
		CHECK(Tools.GetItemCount() == 4);
		CommandGlyphOracle::CheckToolbar(
			Tools, { { 0, 0, "menu-add-item.ico" }, { 1, 1, "delete.ico" }, { 2, 2, "menu-move-up.ico" }, { 3, 3, "menu-move-down.ico" } });
		CHECK(Tools.GetItem(2).GetEnabled() && !Tools.GetItem(3).GetEnabled());
		if (const auto Path = PolishCapturePath(L"file-filters-command-images.bmp"))
			CaptureWindowScene(Shell, D.GetHandle(), *Path, false, nullptr, true, nullptr, true);
		std::puts("7S_FILTERS_PRESENTATION glyphs=4 native_binding=exact disabled_down=1 existing_show=1");
		RECT Client{};
		CHECK(GetClientRect(Tools.GetHandle(), &Client));
		for (std::size_t I = 0; I < 4; ++I)
		{
			const auto R = Dcl::Detail::PixelBoundsToRect(Tools.GetItemRect(I).value());
			CHECK(R.left >= 0 && R.right <= Client.right && R.top >= 0 && R.bottom <= Client.bottom);
		}
		FilterTool(D, 2);
		CHECK(FilterAccess::Draft(D).FilterIndex == 0);
		FilterTool(D, 3);
		CHECK(FilterAccess::Draft(D).FilterIndex == 1);
		FilterText(FilterAccess::Caption(D), L"All supported files");
		CHECK(FilterAccess::Draft(D).Filters.Get(1).Caption == L"All supported files" && !FilterAccess::Pending(D));
		CheckListReportProjection(FilterAccess::Grid(D), 240, L"Caption", L"Pattern", L"*.dclForm");
		ListClientRenderGate(D.GetHandle(), FilterAccess::Grid(D), "file_filters", false);
		CHECK(Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.GetUndoCount() == History);
		if (Folder)
			CaptureWindowScene(Shell, D.GetHandle(), *Folder / L"file-filters-editor-side-by-side.bmp", false, nullptr, true, nullptr, true);
		NativeSendMessage(FilterAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
	};
	FilterAccess::Opened(DesignerFiltersOpened);
	DesignerCommandInput(Shell, K::FileFilters);
	DesignerFiltersActor = {};
	FilterAccess::Opened(nullptr);
	Access::Settle(Shell);
	CHECK(Opened == 1 && !Shell.GetDialogActive() && IsWindowEnabled(Shell.GetHandle()));
	CHECK(Session.GetUndoCount() == History + 1);
	CHECK(std::get<TFormFileDialogFilterCollection>(Value(Node(Session.GetSnapshot().GetDocument(), Open), "Filters")).Get(1).Caption ==
		"All supported files");
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Before.GetDocument() && Session.Redo());
	Access::Settle(Shell);
	Session.Select(std::array<std::string_view, 1>{ Open });
	Access::Settle(Shell);
	auto& Grid = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	for (const auto* Key :
		{ "Filters", "FilterIndex", "Title", "FileName", "DefaultExtension", "InitialFolder", "PathMustExist", "AddToRecent", "ClientGuid" })
		CHECK(Grid.FindRow(std::string("property:") + Key));
	CHECK(Grid.FindRow("property:Filters")->Editor == TPropertyEditorKind::Dialog && Grid.SelectRow("property:Filters"));
	auto& Tray = RequireComponent<TListView>(Shell, "ComponentTray");
	CHECK(Session.GetSelection().size() == 1 && Session.GetSelection().front() == Open);
	CHECK(Tray.GetItems().GetCount() == 2 && Tray.GetSelectedKey() == Open);
	CHECK(NativeSendMessage(Tray.GetHandle(), LVM_GETSELECTEDCOUNT, 0, 0) == 1);
	std::printf("7P_FILTERS_TRAY SessionTargets=1 TrayEntries=2 NativeSelected=1 primary=Open FiltersRowDialog=1 row_readonly=%d\n",
		Grid.FindRow("property:Filters")->ReadOnly);
	if (Folder)
		CaptureWindowScene(Shell, Shell.GetHandle(), *Folder / L"file-dialog-tray-inspector.bmp");
}
