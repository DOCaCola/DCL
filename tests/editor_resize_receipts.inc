int EditorMinimumOuterWidth(TWinControl& Editor)
{
	MINMAXINFO Track{};
	NativeSendMessage(Editor.GetHandle(), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&Track));
	return Track.ptMinTrackSize.x;
}

RECT EditorChildBounds(TWinControl& Root, TWinControl& Child)
{
	RECT R{};
	CHECK(GetWindowRect(Child.GetHandle(), &R));
	MapWindowPoints(HWND_DESKTOP, Root.GetHandle(), reinterpret_cast<POINT*>(&R), 2);
	return R;
}

bool EditorResizeReceipt(TWinControl& Editor, const char* Kind, const char* Phase)
{
	RECT Client{};
	CHECK(GetClientRect(Editor.GetHandle(), &Client));
	const auto Minimum = Editor.GetMinimumClientPixelSize().value();
	auto& Tools = RequireComponent<TToolBar>(Editor, Kind == std::string_view("menu") ? "MenuTools" : "ToolbarTools");
	auto& Tree = RequireComponent<TTreeView>(Editor, Kind == std::string_view("menu") ? "MenuTree" : "ToolbarTree");
	const auto T = EditorChildBounds(Editor, Tools), R = EditorChildBounds(Editor, Tree);
	SIZE Content{};
	CHECK(NativeSendMessage(Tools.GetHandle(), TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Content)));
	RECT BarClient{};
	CHECK(GetClientRect(Tools.GetHandle(), &BarClient));
	bool Contained = true;
	for (std::size_t I = 0; I < Tools.GetItemCount(); ++I)
	{
		const auto Item = Dcl::Detail::PixelBoundsToRect(Tools.GetItemRect(I).value());
		Contained = Contained && Item.left >= 0 && Item.right <= BarClient.right;
	}
	std::printf(
		"EDITOR_RESIZE kind=%s phase=%s logical=%d,%d client=%ld,%ld minimum=%d,%d status=%d tools=%ld,%ld,%ld,%ld tree=%ld,%ld,%ld,%ld content=%ld,%ld contained=%d pending=%d%c",
		Kind, Phase, Editor.GetNativeBounds().value().Width, Editor.GetNativeBounds().value().Height, Client.right, Client.bottom, Minimum.Width,
		Minimum.Height, static_cast<int>(Editor.GetLayoutStatus()), T.left, T.top, T.right, T.bottom, R.left, R.top, R.right, R.bottom, Content.cx,
		Content.cy, Contained, Editor.GetLayoutPending(), 10);
	MINMAXINFO Track{};
	NativeSendMessage(Editor.GetHandle(), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&Track));
	CHECK(Track.ptMinTrackSize.x >= Editor.GetMinWidth());
	return Contained && Editor.GetLayoutStatus() == TLayoutStatus::Ready && T.left == 0 && T.right == Client.right && R.left == 0 &&
		R.right == Client.right && R.bottom == Client.bottom;
}

void RequireEditorPlacement(TWinControl& Editor, TWinControl& Owner)
{
	MONITORINFO Monitor{ sizeof(Monitor) };
	RECT Bounds{};
	CHECK(GetMonitorInfoW(MonitorFromWindow(Owner.GetHandle(), MONITOR_DEFAULTTONEAREST), &Monitor));
	CHECK(GetWindowRect(Editor.GetHandle(), &Bounds));
	const auto& Work = Monitor.rcWork;
	std::printf("EDITOR_PLACEMENT bounds=%ld,%ld,%ld,%ld work=%ld,%ld,%ld,%ld%c", Bounds.left, Bounds.top, Bounds.right, Bounds.bottom, Work.left,
		Work.top, Work.right, Work.bottom, 10);
	CHECK(Bounds.left >= Work.left && Bounds.top >= Work.top && Bounds.right <= Work.right && Bounds.bottom <= Work.bottom);
}

void EditorResizeReceipts()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto Path = Directory / L"editor-resize.dclForm";
	SaveFormFile(Path, PopupFixture::Document(), PopupFixture::Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	MONITORINFO Monitor{ sizeof(Monitor) };
	CHECK(GetMonitorInfoW(MonitorFromWindow(S.GetHandle(), MONITOR_DEFAULTTONEAREST), &Monitor));
	const auto SizeOuter = [&](TForm& Form, TPixelPoint Position, TPixelSize Outer)
	{
		const auto Dpi = Form.GetWindowDpi().value();
		const auto Frame = Detail::FormOuterPixelSize({ 0, 0 }, Dpi, static_cast<DWORD>(GetWindowLongPtrW(Form.GetHandle(), GWL_STYLE)),
			static_cast<DWORD>(GetWindowLongPtrW(Form.GetHandle(), GWL_EXSTYLE)), GetMenu(Form.GetHandle()) != nullptr);
		Form.SetGeometry(TFormGeometry{ Position, PixelsToLogical(TPixelSize{ Outer.Width - Frame.Width, Outer.Height - Frame.Height }, Dpi) });
	};
	const auto CommandMinimum = [&](TForm& Editor, const char* ToolsName)
	{
		auto& Tools = RequireComponent<TToolBar>(Editor, ToolsName);
		CHECK((std::get<TFormGeometry>(Editor.GetGeometry()).ClientSize == TLogicalSize{ 760, 420 }));
		CHECK(Editor.GetMinWidth() == 420 && Tools.GetMinWidth() == 0);
		const auto Canonical = Editor.GetGeometry(), ToolCanonical = Tools.GetGeometry();
		const auto Revision = Detail::TLayoutTestAccess::GeometryRevision(Editor);
		auto& Extra = Tools.AddItem(TToolBarButtonStyle::Push);
		Extra.SetLocalPresentation(
			TToolBarButtonStyle::Push, L"Additional command requiring the complete toolbar content width", L"", -1, true, false);
		Detail::SizeEditorForCommands(Editor, Tools);
		RECT Client{}, ToolClient{};
		SIZE Content{};
		CHECK(GetClientRect(Editor.GetHandle(), &Client) && GetClientRect(Tools.GetHandle(), &ToolClient));
		CHECK(NativeSendMessage(Tools.GetHandle(), TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Content)));
		CHECK(Content.cx > 760 && Client.right >= Content.cx && ToolClient.right >= Content.cx);
		CHECK(Editor.GetGeometry() == Canonical && Tools.GetGeometry() == ToolCanonical && Editor.GetMinWidth() == 420 && Tools.GetMinWidth() == 0 &&
			Detail::TLayoutTestAccess::GeometryRevision(Editor) == Revision);
		Tools.Erase(Extra);
		Detail::SizeEditorForCommands(Editor, Tools);
		CHECK(Editor.GetGeometry() == Canonical && Tools.GetGeometry() == ToolCanonical);
		std::printf("EDITOR_NATIVE_MINIMUM tools=%s canonical_unchanged=1 revision_unchanged=1 content=%ld native_client=%ld dpi=%u\n", ToolsName,
			Content.cx, Client.right, Editor.GetWindowDpi()->GetValue());
	};
	const auto& Work = Monitor.rcWork;
	SizeOuter(S, { static_cast<int>(Work.right - 250), static_cast<int>(Work.bottom - 180) }, { 1000, 780 });
	Access::Settle(S);
	F.Select(PopupFixture::Menu);
	F.Click(K::MenuEditor);
	const auto Menu = Access::MenuEditor(S, PopupFixture::Menu);
	CHECK(Menu);
	RequireEditorPlacement(*Menu.Get(), S);
	bool Aligned = EditorResizeReceipt(*Menu.Get(), "menu", "default");
	CommandMinimum(*Menu.Get(), "MenuTools");
	SizeOuter(*Menu.Get(), { 30, 30 }, { std::max(640, EditorMinimumOuterWidth(*Menu.Get())), 420 });
	Access::Settle(S);
	Aligned = EditorResizeReceipt(*Menu.Get(), "menu", "640") && Aligned;
	SizeOuter(*Menu.Get(), { 30, 30 }, { 920, 520 });
	Access::Settle(S);
	Aligned = EditorResizeReceipt(*Menu.Get(), "menu", "920") && Aligned;
	F.Select(ToolbarFixture::Local);
	F.Click(K::ToolbarEditor);
	const auto Toolbar = Access::ToolbarEditor(S, ToolbarFixture::Bar);
	CHECK(Toolbar);
	RequireEditorPlacement(*Toolbar.Get(), S);
	Aligned = EditorResizeReceipt(*Toolbar.Get(), "toolbar", "default") && Aligned;
	CommandMinimum(*Toolbar.Get(), "ToolbarTools");
	SizeOuter(*Toolbar.Get(), { 30, 30 }, { std::max(640, EditorMinimumOuterWidth(*Toolbar.Get())), 420 });
	Access::Settle(S);
	Aligned = EditorResizeReceipt(*Toolbar.Get(), "toolbar", "640") && Aligned;
	SizeOuter(*Toolbar.Get(), { 30, 30 }, { 920, 520 });
	Access::Settle(S);
	Aligned = EditorResizeReceipt(*Toolbar.Get(), "toolbar", "920") && Aligned;
	CHECK(!F.App.GetLastException());
	CHECK(Aligned);
}
