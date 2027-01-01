int ToolbarCapture(const Fs::path& Output)
{
	const auto Folder = Fs::absolute(Output);
	Fs::create_directories(Folder);
	Directory = Folder;
	TFixture F(true);
	auto& S = *F.Shell;
	const auto Source = Folder / L"toolbar-capture.dclForm";
	SaveFormFile(Source, ToolbarFixture::Document(true), ToolbarFixture::Catalog());
	Access::LoadFixture(S, Source);
	Access::Settle(S);
	auto Edit = F.Session().BeginEdit("Toolbar capture presentation");
	Edit.SetProperties(ToolbarFixture::Bar, std::array{ TFormProperty{ "ShowCaptions", true } });
	Edit.SetProperties(ToolbarFixture::Bound, std::array{ TFormProperty{ "Style", std::int64_t{ 2 } } });
	Edit.SetProperties(
		ActionFixture::First, std::array{ TFormProperty{ "Hint", std::string("Shared Action hint") }, TFormProperty{ "Checked", true } });
	const auto Empty =
		Edit.Insert("TToolBarButton", ToolbarFixture::Bar, {}, "EmptyDisabled", false, std::array{ TFormProperty{ "Enabled", false } });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	F.Select(ToolbarFixture::Bound);
	Access::Settle(S);
	F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
	const auto Snapshot = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto& Scene = Access::Scene(S);
	auto& Canvas = Access::Canvas(S);
	CHECK(Scene.Id == ToolbarFixture::Bound && Scene.ToolbarItem && Scene.Fixed && !Scene.Eligible && Scene.Shape.Count == 4 &&
		Scene.Shape.GripCount == 0);
	CHECK(Scene.NativeGeneration == Canvas.GetViewGeneration() && !Access::RestorationPending(S));
	std::array<Detail::TProjectedAdornmentCell, 32> Cells{};
	const auto Count = Detail::TDesignTestAccess::AdornmentCells(Canvas, Cells);
	CHECK(Count == 4);
	const auto Plane = Detail::TDesignTestAccess::Plane(Canvas);
	CHECK(Plane && IsWindowVisible(Plane));
	const std::array Subjects{ Plane, Canvas.GetHandle() };
	const TWindowImage Image(S.GetHandle(), Subjects);
	for (std::size_t I = 0; I < Count; ++I)
	{
		CHECK(Cells[I].Bounds == Scene.Shape.Projected[I].Bounds);
		POINT P{ Cells[I].Bounds.Left + Cells[I].Bounds.Width / 2, Cells[I].Bounds.Top + Cells[I].Bounds.Height / 2 };
		CHECK(ClientToScreen(Canvas.GetHandle(), &P));
		const auto Actual = Image.CheckedPixel(P, Plane, GetSysColor(COLOR_HIGHLIGHT), "typed toolbar item outline");
		std::printf("TOOLBAR_OUTLINE_PIXEL x=%ld y=%ld color=%06lx", P.x, P.y, Actual);
		std::fputc(10, stdout);
	}
	CaptureWindowScene(S, S.GetHandle(), Folder / L"toolbar-item-outline.bmp");
	F.Click(K::ToolbarEditor);
	const auto Editor = Access::ToolbarEditor(S, ToolbarFixture::Bar);
	CHECK(Editor && Access::ToolbarReady(*Editor.Get()));
	CHECK(GetWindow(Editor.Get()->GetHandle(), GW_OWNER) == S.GetHandle() && IsWindowVisible(Editor.Get()->GetHandle()));
	auto& Preview = Access::ToolbarPreview(*Editor.Get());
	CHECK(Preview.GetItemCount() == 4 && Preview.GetItem(3).GetLocalEnabled() == false);
	CaptureWindowScene(S, Editor.Get()->GetHandle(), Folder / L"toolbar-editor.bmp");
	CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument() && F.Session().GetUndoCount() == History && !F.Session().IsContentModified());
	CHECK(Access::Selected(S) == ToolbarFixture::Bound && Node(Snapshot.GetDocument(), Empty).Class == "TToolBarButton" && F.Questions == 0 &&
		!F.App.GetLastException());

	return Failures ? 1 : 0;
}
