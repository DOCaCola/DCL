int PopupCapture(const Fs::path& Output, bool Diagnostic)
{
	const auto Folder = Fs::absolute(Output);
	Fs::create_directories(Folder);
	Directory = Folder;
	TFixture F(true);
	auto& S = *F.Shell;
	const auto Path = Folder / L"popup-capture.dclForm";
	SaveFormFile(Path, PopupFixture::Document(true), PopupFixture::Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	auto Edit = F.Session().BeginEdit("Popup capture presentation");
	Edit.SetProperties(ToolbarFixture::Local,
		std::array{
			TFormProperty{ "Hint",
				std::string(
					"Shared popup: local command, separator and nested Action. The arrow opens the menu; the main area retains its local command.") },
			TFormProperty{ "Caption", std::string("Popup commands") } });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	PlaceCaptureRoot(S, 30, 30, 1000, 780);
	Access::Settle(S);
	F.Click(K::Save);
	Access::Settle(S);
	CHECK(!F.Session().IsContentModified() && F.Control<TStatusBar>("StatusBar").GetPanel(0).Text.find(L"saved") != std::wstring::npos);
	CHECK(F.Control<TStatusBar>("StatusBar").GetPanel(0).Text.find(L"modified") == std::wstring::npos);
	const auto Snapshot = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	auto& Canvas = Access::Canvas(S);
	F.Select(PopupFixture::Bound);
	F.Click(K::OpenContextMenu);
	Access::Settle(S);
	const auto Editor = Access::MenuEditor(S, PopupFixture::Menu);
	CHECK(Editor);
	CHECK(IsWindowVisible(Editor.Get()->GetHandle()));
	PlaceCaptureRoot(*Editor.Get(), 1040, 30, std::max(640, EditorMinimumOuterWidth(*Editor.Get())), 420);
	Access::Settle(S);
	Canvas.OpenContextMenu(Access::Preview(S).GetReference<TContextMenu>(PopupFixture::Menu), { 100, 120 },
		Access::Preview(S).GetReference<TMenuItem>(PopupFixture::Bound));
	F.Select(PopupFixture::Menu);
	Access::InspectorPage(S, true);
	Access::Settle(S);
	CHECK(F.Control<TPropertyGrid>("EventsGrid").SelectRow("event:OnOpening"));
	CHECK(F.Row("OnOpening").Value == L"PopupOpening");
	CHECK(Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels == 2);
	CHECK(Canvas.GetOpenContextMenu().GetIdentity() == Access::Preview(S).GetReference<TContextMenu>(PopupFixture::Menu).GetIdentity());
	CHECK(!Canvas.GetOpenContextMenu().Get()->GetHandle());
	CHECK(GetWindow(Editor.Get()->GetHandle(), GW_OWNER) == S.GetHandle());
	CHECK(EditorResizeReceipt(*Editor.Get(), "menu", "capture-before"));
	CaptureWindowScene(S, Editor.Get()->GetHandle(), Folder / L"popup-menu-editor.bmp", false, nullptr, !Diagnostic);
	CHECK(EditorResizeReceipt(*Editor.Get(), "menu", "capture-after"));
	NativeSendMessage(Editor.Get()->GetHandle(), WM_CLOSE, 0, 0);
	Access::Settle(S);
	CHECK(!Editor);
	Canvas.CloseContextMenu();
	F.Select(ToolbarFixture::Local);
	F.Click(K::ToolbarEditor);
	Access::Settle(S);
	const auto ToolbarEditor = Access::ToolbarEditor(S, ToolbarFixture::Bar);
	CHECK(ToolbarEditor);
	CHECK(Access::ToolbarReady(*ToolbarEditor.Get()));
	PlaceCaptureRoot(*ToolbarEditor.Get(), 1040, 30, std::max(640, EditorMinimumOuterWidth(*ToolbarEditor.Get())), 420);
	Access::Settle(S);
	auto& Bar = Access::ToolbarPreview(*ToolbarEditor.Get());
	CHECK(Bar.GetItem(0).GetStyle() == TToolBarButtonStyle::DropDown);
	CHECK(Bar.GetItem(0).GetDropDownMenu());
	auto& Commands = Access::ToolbarCommands(*ToolbarEditor.Get());
	CHECK(RequireComponent<TToolBarButton>(Commands, "AddCheck").GetCaption() == L"Add Check");
	CHECK(RequireComponent<TToolBarButton>(Commands, "AddCheckGroup").GetCaption() == L"Add Check Group");
	CHECK(F.Row("DropDownMenu").ChoiceToken == std::wstring(std::begin(PopupFixture::Menu), std::end(PopupFixture::Menu) - 1));
	Access::InspectorPage(S, false);
	CHECK(F.Control<TPropertyGrid>("PropertiesGrid").SelectRow("property:Hint"));
	CHECK(RequireComponent<TPanel>(S, "DescriptionPane").GetVisible());
	Access::Settle(S);
	CHECK(EditorResizeReceipt(*ToolbarEditor.Get(), "toolbar", "capture-before"));
	CaptureWindowScene(S, ToolbarEditor.Get()->GetHandle(), Folder / L"popup-toolbar-description.bmp", false, nullptr, !Diagnostic);
	CHECK(EditorResizeReceipt(*ToolbarEditor.Get(), "toolbar", "capture-after"));
	CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument());
	CHECK(F.Session().GetUndoCount() == History);
	CHECK(!F.Session().IsContentModified());
	CHECK(F.Questions == 0);
	CHECK(!F.App.GetLastException());
	return Failures ? 1 : 0;
}
