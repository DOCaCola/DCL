int StatusCapture(const Fs::path& Output)
{
	const auto Folder = Fs::absolute(Output);
	Fs::create_directories(Folder);
	Directory = Folder;
	TFixture F(true);
	auto& S = *F.Shell;
	auto Source = StatusFixture::Document(true);
	Source.GetData().Nodes[0].Properties = { { "Visible", true }, { "Caption", std::string("Status Bar preview") },
		{ "Geometry", TControlGeometry{ TFormGeometry{ { 100, 100 }, { 420, 360 } } } } };
	Source.GetData().Nodes[1].Properties = { { "Panels",
		TFormStatusBarPanelCollection(
			std::array{ TFormStatusBarPanel{ "Ready", 100 }, TFormStatusBarPanel{ "Completed", 130, TStatusBarPanelKind::Information },
				TFormStatusBarPanel{ "Warnings", -1, TStatusBarPanelKind::Warning } }) } };
	const auto Path = Folder / L"StatusBarPreview.dclForm";
	SaveFormFile(Path, Source, StatusFixture::Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	PlaceCaptureRoot(S, 30, 30, 1000, 780);
	Access::Settle(S);
	F.Select(StatusFixture::Bar);
	auto& Properties = F.Grid("Panels");
	PANELS_CHECK(Properties.SelectRow("property:Panels"));
	PANELS_CHECK(F.Row("Panels").Value == L"3 panels" && !Properties.FindRow("property:Caption"));
	PANELS_CHECK(F.Control<TStatusBar>("StatusBar").GetPanel(0).Text.find(L"saved") != std::wstring::npos);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	DesignerPanelsActor = [&](TStatusBarPanelsDialog& D)
	{
		PANELS_CHECK(IsWindowVisible(D.GetHandle()) && !IsWindowEnabled(S.GetHandle()));
		PlaceCaptureRoot(D, 1040, 40, 700, 520);
		Access::Settle(S);
		NativeSendMessage(PanelAccess::Grid(D).GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
		NativeSendMessage(PanelAccess::Grid(D).GetHandle(), WM_KEYUP, VK_DOWN, 0);
		PANELS_CHECK(PanelAccess::Text(D).GetEditText() == L"Completed" && PanelAccess::Width(D).GetEditText() == L"130" &&
			PanelAccess::Kind(D).GetCurrentIndex() == 1);
		PANELS_CHECK(PanelAccess::Toolbar(D).GetItemCount() == 4);
		const auto Preview = Access::Preview(S).GetReference<TStatusBar>(StatusFixture::Bar);
		PANELS_CHECK(
			Preview && IsWindowVisible(Preview.Get()->GetHandle()) && Preview.Get()->GetPanelCount() == 3 && !Preview.Get()->GetClickedPanel());
		RequireCaptureContainment(S.GetHandle());
		RequireCaptureContainment(D.GetHandle());
		CaptureWindowScene(S, D.GetHandle(), Folder / L"status-panels-editor.bmp", false, nullptr, true, nullptr, true);
		NativeSendMessage(PanelAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
	};
	PanelAccess::Visibility(SW_SHOWNOACTIVATE);
	PanelAccess::Opened(+[](TStatusBarPanelsDialog& D)
		{
			TModalCompletion Completion(D);
			DesignerPanelsActor(D);
		});

	struct TReset
	{
		~TReset()
		{
			PanelAccess::Opened(nullptr);
			PanelAccess::Visibility(SW_HIDE);
			DesignerPanelsActor = {};
		}
	} Reset;

	PANELS_CHECK(Properties.BeginEdit());
	Access::Settle(S);
	PANELS_CHECK(!S.GetDialogActive() && IsWindowEnabled(S.GetHandle()));
	PANELS_CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History && !F.Session().IsContentModified());
	PANELS_CHECK(!F.App.GetLastException() && !F.Questions);

	std::printf(
		"7J_STATUS_CAPTURE images=1 separate_root_renders=1 side_by_side=1 inspector_readable=1 contained_roots=1 modal_cancel_preserved=1\n");
	return Failures ? 1 : 0;
}
