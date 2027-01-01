// The client area of a window printed into a memory bitmap for pixel reads.
struct TClientPrint
{
	HDC Dc = nullptr;
	HBITMAP Bitmap = nullptr;
	HGDIOBJ Previous = nullptr;

	TClientPrint(HWND Window, UINT Message, LPARAM Flags)
	{
		RECT Client{};
		GetClientRect(Window, &Client);
		const auto Screen = GetDC(nullptr);
		Dc = CreateCompatibleDC(Screen);
		Bitmap = CreateCompatibleBitmap(Screen, Client.right, Client.bottom);
		ReleaseDC(nullptr, Screen);
		Previous = SelectObject(Dc, Bitmap);
		NativeSendMessage(Window, Message, reinterpret_cast<WPARAM>(Dc), Flags);
	}

	~TClientPrint()
	{
		SelectObject(Dc, Previous);
		DeleteObject(Bitmap);
		DeleteDC(Dc);
	}

	bool Contains(RECT Area, COLORREF Color) const
	{
		for (LONG Y = Area.top; Y < Area.bottom; ++Y)
			for (LONG X = Area.left; X < Area.right; ++X)
				if (GetPixel(Dc, X, Y) == Color)
					return true;
		return false;
	}
};

COLORREF ParentPixel(HWND Window, LONG X, LONG Y)
{
	const HWND Parent = GetParent(Window);
	POINT P{ X, Y };
	MapWindowPoints(Window, Parent, &P, 1);
	const TClientPrint Print(Parent, WM_PRINTCLIENT, PRF_CLIENT | PRF_ERASEBKGND);
	return GetPixel(Print.Dc, P.x, P.y);
}

// The designer toolbar paints flat from the dock palette: the hovered button's
// frame and face and the separator line come from the palette table, and its
// buttons are compact.
void CheckFlatToolbar(TToolBar& Tools)
{
	CHECK(Tools.GetDrawingStyle() == TBarDrawingStyle::Flat);
	const auto Window = Tools.GetHandle();
	const auto Dpi = static_cast<int>(GetDpiForWindow(Window));
	RECT Client{};
	GetClientRect(Window, &Client);
	CHECK(Client.bottom >= MulDiv(22, Dpi, 96) && Client.bottom <= MulDiv(24, Dpi, 96));
	CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & CCS_NODIVIDER) != 0);
	RECT Item{};
	RECT Separator{};
	NativeSendMessage(Window, TB_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&Item));
	NativeSendMessage(Window, TB_GETITEMRECT, 3, reinterpret_cast<LPARAM>(&Separator));
	NativeSendMessage(Window, TB_SETHOTITEM, 0, 0);
	const TClientPrint Print(Window, WM_PRINTCLIENT, PRF_CLIENT | PRF_ERASEBKGND);
	NativeSendMessage(Window, TB_SETHOTITEM, static_cast<WPARAM>(-1), 0);
	const auto Middle = (Item.top + Item.bottom) / 2;
	const auto Center = (Separator.left + Separator.right) / 2;
	CHECK(GetPixel(Print.Dc, Item.left, Middle) == RGB(0x33, 0x99, 0xFF));
	CHECK(GetPixel(Print.Dc, Item.left + 1, Item.top + 1) == RGB(0xC9, 0xDE, 0xF5));
	CHECK(GetPixel(Print.Dc, Center - 1, (Separator.top + Separator.bottom) / 2) == RGB(0xCC, 0xCE, 0xDB));
	CHECK(GetPixel(Print.Dc, Client.right - 1, Client.bottom - 1) == ParentPixel(Window, Client.right - 1, Client.bottom - 1));
}

// The toolbar is a band of a flat toolbar tray: the tray has the command bar
// background and the band's dotted drag handle. A band moved toward the end
// of the tray is clipped there, and the toolbar shows its overflow button,
// which lights up under the pointer.
void CheckToolbarTray(TDesignerShell& S, TToolBar& Tools)
{
	auto& Tray = dynamic_cast<TControlBar&>(*Tools.GetParent());
	CHECK(Tray.GetDrawingStyle() == TBarDrawingStyle::Flat);
	const auto TrayWindow = Tray.GetHandle();
	const auto Band = NativeRect(Tools.GetHandle(), TrayWindow);
	{
		const TClientPrint Print(TrayWindow, WM_ERASEBKGND, 0);
		RECT Client{};
		GetClientRect(TrayWindow, &Client);
		CHECK(GetPixel(Print.Dc, Client.right - 1, Client.bottom - 1) == ParentPixel(TrayWindow, Client.right - 1, Client.bottom - 1));
		CHECK(Print.Contains(RECT{ 0, Band.top, Band.left, Band.bottom }, RGB(0x99, 0x99, 0x99)));
	}
	const auto Window = Tools.GetHandle();
	SIZE Content{};
	NativeSendMessage(Window, TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Content));
	const auto Original = Tray.GetBandPosition(Tools);
	RECT TrayClient{};
	GetClientRect(TrayWindow, &TrayClient);
	const auto Dpi = static_cast<int>(GetDpiForWindow(TrayWindow));
	Tray.SetBandPosition(Tools, TLogicalPoint{ MulDiv(TrayClient.right - Content.cx / 2, 96, Dpi), 0 });
	Access::Settle(S);
	RECT Client{};
	GetClientRect(Window, &Client);
	CHECK(Client.right < Content.cx);
	const RECT Overflow{ Client.right - MulDiv(13, Dpi, 96), 0, Client.right, Client.bottom };
	const POINT Pointer{ (Overflow.left + Overflow.right) / 2, Client.bottom / 2 };
	const POINT Face{ Client.right - 2, 1 };
	{
		const TClientPrint Print(Window, WM_PRINTCLIENT, PRF_CLIENT | PRF_ERASEBKGND);
		CHECK(Print.Contains(Overflow, GetSysColor(COLOR_BTNTEXT)));
		CHECK(GetPixel(Print.Dc, Face.x, Face.y) == ParentPixel(Window, Face.x, Face.y));
	}
	NativeSendMessage(Window, WM_MOUSEMOVE, 0, MAKELPARAM(Pointer.x, Pointer.y));
	{
		const TClientPrint Print(Window, WM_PRINTCLIENT, PRF_CLIENT | PRF_ERASEBKGND);
		CHECK(Print.Contains(Overflow, GetSysColor(COLOR_BTNTEXT)));
		CHECK(GetPixel(Print.Dc, Face.x, Face.y) == RGB(0xC9, 0xDE, 0xF5));
	}
	NativeSendMessage(Window, WM_MOUSELEAVE, 0, 0);
	Tray.SetBandPosition(Tools, Original);
	Access::Settle(S);
	GetClientRect(Window, &Client);
	CHECK(Client.right == Content.cx);
}

void ShellOrderDescription()
{
	const auto InitialFailures = Failures;
	TFixture F;
	auto& S = *F.Shell;
	Access::InspectorPage(S, false);
	CommandGlyphOracle::CheckToolbar(F.Control<TToolBar>("Toolbar"),
		{ { 0, 0, "new.ico" }, { 1, 1, "open.ico" }, { 2, 2, "save.ico" }, { 4, 4, "undo.ico" }, { 5, 5, "redo.ico" }, { 7, 32, "edit-cut.ico" },
			{ 8, 33, "edit-copy.ico" }, { 9, 34, "edit-paste.ico" }, { 10, 6, "delete.ico" } });
	CheckFlatToolbar(F.Control<TToolBar>("Toolbar"));
	CheckToolbarTray(S, F.Control<TToolBar>("Toolbar"));
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto Traverse = [&](bool Left = true, bool Tray = true, bool Events = false)
	{
		std::vector<HWND> Expected{ F.Control<TToolBar>("Toolbar").GetHandle() };
		if (Left)
		{
			for (const auto Name : { "ToolboxFilter", "Toolbox" })
				Expected.push_back(dynamic_cast<TWinControl&>(*S.FindComponent(Name)).GetHandle());
			for (const auto Name : { "BrowserProjection", "Components" })
				Expected.push_back(dynamic_cast<TWinControl&>(*S.FindComponent(Name)).GetHandle());
		}
		Expected.push_back(Access::Canvas(S).GetHandle());
		if (Tray)
			Expected.push_back(F.Control<TListView>("ComponentTray").GetHandle());
		Expected.push_back(F.Control<TComboBox>("ComponentSelector").GetHandle());
		Expected.push_back(F.Control<TToolBar>("InspectorToolbar").GetHandle());
		Expected.push_back(F.Control<TPropertyGrid>(Events ? "EventsGrid" : "PropertiesGrid").GetHandle());
		Expected.push_back(Access::DescriptionSplitter(S).GetHandle());
		Expected.push_back(F.Control<TTextEdit>("DescriptionText").GetHandle());
		for (std::size_t I = 0; I < Expected.size(); ++I)
		{
			const auto Forward = GetNextDlgTabItem(S.GetHandle(), Expected[I], FALSE);
			const auto Back = GetNextDlgTabItem(S.GetHandle(), Expected[I], TRUE);
			const auto Name = [](HWND Window)
			{
				const auto Ref = Detail::TCommandTestAccess::ContextSource(Window);
				return Ref ? std::string(Ref.Get()->GetName()) : std::string("(native child)");
			};
			if (Forward != Expected[(I + 1) % Expected.size()] || Back != Expected[(I + Expected.size() - 1) % Expected.size()])
				std::printf("SHELL_TAB index=%zu from=%s actual_next=%s expected_next=%s actual_back=%s expected_back=%s\n", I,
					Name(Expected[I]).c_str(), Name(Forward).c_str(), Name(Expected[(I + 1) % Expected.size()]).c_str(), Name(Back).c_str(),
					Name(Expected[(I + Expected.size() - 1) % Expected.size()]).c_str());
			CHECK(Forward == Expected[(I + 1) % Expected.size()]);
			CHECK(Back == Expected[(I + Expected.size() - 1) % Expected.size()]);
		}
	};
	const auto Captions = [&]
	{
		for (const auto& Pair : std::array{ std::pair{ "ToolboxFilter", "Toolbox" }, std::pair{ "BrowserProjection", "Components" },
				 std::pair{ "ComponentSelector", "InspectorToolbar" }, std::pair{ "DescriptionLabel", "DescriptionText" } })
		{
			auto& A = dynamic_cast<TWinControl&>(*S.FindComponent(Pair.first));
			auto& B = dynamic_cast<TWinControl&>(*S.FindComponent(Pair.second));
			const auto Top = NativeRect(A.GetHandle(), S.GetHandle()), Bottom = NativeRect(B.GetHandle(), S.GetHandle());
			// The lower control follows directly, inset by its own margins.
			const auto Margins = B.GetAlignWithMargins() ? B.GetMargins() : TInsets{};
			const auto Dpi = S.GetWindowDpi().value();
			const auto Px = [&](int Value)
			{
				return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
			};
			CHECK(Top.bottom + Px(Margins.Top) == Bottom.top);
			CHECK(Top.left + Px(Margins.Left) == Bottom.left);
			CHECK(Top.right - Px(Margins.Right) == Bottom.right);
		}
	};
	Traverse();
	Captions();
	Access::InspectorPage(S, true);
	Traverse(true, true, true);
	Access::InspectorPage(S, false);
	Traverse();
	F.Click(K::ToggleToolbox);
	F.Click(K::ToggleComponents);
	Traverse(false);
	F.Click(K::ToggleToolbox);
	F.Click(K::ToggleComponents);
	Traverse();
	Captions();
	auto& Tray = F.Control<TListView>("ComponentTray");
	Tray.Enabled = false;
	Traverse(true, false);
	Tray.Enabled = true;
	Traverse();
	for (const POINT Size : std::array<POINT, 2>{ { { 960, 600 }, { 1280, 800 } } })
	{
		auto Geometry = std::get<TFormGeometry>(S.GetGeometry());
		Geometry.DesktopPosition = { 30, 30 };
		Geometry.ClientSize = PixelsToLogical(TPixelSize{ static_cast<int>(Size.x), static_cast<int>(Size.y) }, S.GetWindowDpi().value());
		S.SetGeometry(Geometry);
		Access::Settle(S);
		Traverse();
		Captions();
		NativeChromeInvariant(S);
	}
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	auto& Description = F.Control<TTextEdit>("DescriptionText");
	const auto Window = Description.GetHandle();
	CHECK(Description.GetAutoHideVerticalScroll() && Description.GetMultiline() && Description.GetVerticalScroll());
	Description.SetText(L"Short description.");
	CHECK(!(GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL));
	std::wstring Long;
	for (unsigned I = 0; I < 80; ++I)
		Long += L"Description line \u03bb \u6f22\u5b57\r\n";
	Description.SetText(Long);
	CHECK(GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL);
	Description.SetText(L"Short again.");
	CHECK(!(GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL));
	CHECK(Description.GetHandle() == Window && !F.App.GetLastException());
	F.Place();
	auto& Grid = F.Grid("Parent");
	CHECK(Grid.SelectRow("property:Parent"));
	CHECK(F.Row("Parent").ReadOnly && Description.GetText().find(F.Row("Parent").Value) != std::wstring::npos);
	CHECK(Description.GetText().find(L"Read-only.") != std::wstring::npos);
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
	std::puts(
		"7S_SHELL_ORDER hidden=1 traversal_forward_back=1 hidden_disabled_skipped=1 captions_above=1 resized=1 description_scroll=derived readonly_value=1");
}

void TrayMultiSelection()
{
	const auto InitialFailures = Failures;
	TFixture F;
	F.Place();
	auto& S = *F.Shell;
	const auto Visual = Access::Selected(S);
	const auto Root = F.Root();
	auto Edit = F.Session().BeginEdit("Tray gesture fixture");
	std::array<std::string, 4> Data;
	for (unsigned I = 0; I < Data.size(); ++I)
		Data[I] = Edit.Insert("TComponent", Root, {}, "Data" + std::to_string(I), false);
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	auto& Tray = F.Control<TListView>("ComponentTray");
	CHECK(Tray.GetMultiSelect() && !(GetWindowLongPtrW(Tray.GetHandle(), GWL_STYLE) & LVS_SINGLESEL));
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto Select = [&](std::initializer_list<std::string_view> Ids)
	{
		F.Session().Select(std::span(Ids.begin(), Ids.size()));
		Access::Settle(S);
	};
	unsigned Step = 0;
	const auto Expected = [&](std::initializer_list<std::string_view> Ids, std::initializer_list<std::string_view> Keys, std::string_view Primary)
	{
		++Step;
		const auto FailuresBefore = Failures;
		const auto Current = Tray.GetCurrentSelection();
		if (!std::ranges::equal(F.Session().GetSelection(), Ids) || !std::ranges::equal(Current.Keys, Keys) || Current.PrimaryKey != Primary)
		{
			std::printf("TRAY_SELECTION step=%u primary=%s expected_primary=%.*s focused=%s session=", Step, Current.PrimaryKey.c_str(),
				static_cast<int>(Primary.size()), Primary.data(), Current.FocusedKey.c_str());
			for (const auto& Id : F.Session().GetSelection())
				std::printf("%s,", Id.c_str());
			std::printf(" expected=");
			for (const auto Id : Ids)
				std::printf("%.*s,", static_cast<int>(Id.size()), Id.data());
			std::printf(" keys=");
			for (const auto& Key : Current.Keys)
				std::printf("%s,", Key.c_str());
			std::puts("");
		}
		CHECK(std::ranges::equal(F.Session().GetSelection(), Ids));
		CHECK(std::ranges::equal(Current.Keys, Keys) && Current.PrimaryKey == Primary);
		for (std::size_t I = 0; I < Tray.GetItems().GetCount(); ++I)
		{
			const auto& Row = Tray.GetItems().Get(I);
			const bool Native = (NativeSendMessage(Tray.GetHandle(), LVM_GETITEMSTATE, I, LVIS_SELECTED) & LVIS_SELECTED) != 0;
			CHECK(Native == (std::find(Keys.begin(), Keys.end(), Row.Key) != Keys.end()));
		}
		if (Failures != FailuresBefore)
			throw TScenarioFailure{};
	};
	const auto Click = [&](std::string_view Key, bool Control = false, bool Shift = false)
	{
		TScopedKeyboardState Keyboard;
		auto Keys = ReadKeyboardTable();
		Keys[VK_CONTROL] = Control ? 0x80 : 0;
		Keys[VK_SHIFT] = Shift ? 0x80 : 0;
		Keyboard.Set(Keys);
		Tray.EnsureVisible(Key);
		std::size_t Index = 0;
		while (Tray.GetItems().Get(Index).Key != Key)
			++Index;
		RECT Icon{ LVIR_ICON };
		CHECK(NativeSendMessage(Tray.GetHandle(), LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Icon)));
		const POINT Hit{ (Icon.left + Icon.right) / 2, (Icon.top + Icon.bottom) / 2 };
		CHECK(Tray.HitTest({ Hit.x, Hit.y }) == Key);
		if (Tray.HitTest({ Hit.x, Hit.y }) != Key)
			throw TScenarioFailure{};
		const auto Point = MAKELPARAM(Hit.x, Hit.y);
		const WPARAM Flags = (Control ? MK_CONTROL : 0) | (Shift ? MK_SHIFT : 0);
		CHECK(PostMessageW(Tray.GetHandle(), WM_LBUTTONUP, Flags, Point));
		NativeSendMessage(Tray.GetHandle(), WM_LBUTTONDOWN, Flags | MK_LBUTTON, Point);
		MSG Up{};
		if (PeekMessageW(&Up, Tray.GetHandle(), WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE))
			DispatchMessageW(&Up);
		CHECK(!GetCapture());
		Access::Settle(S);
	};
	Select({ Data[0], Data[2], Visual });
	Expected({ Data[0], Data[2], Visual }, { Data[0], Data[2] }, "");
	Select({ Data[2], Visual });
	Tray.SetCurrentSelection({ { Data[2] }, "", Data[2] });
	F.Click(K::Pointer);
	CHECK(F.Status() == L"Pointer selected.");
	Click(Data[2]);
	Expected({ Data[2] }, { Data[2] }, Data[2]);
	CHECK(F.Status() == L"Data2 selected.");
	Select({ Visual, Data[0] });
	Click(Data[2], true);
	Expected({ Visual, Data[0], Data[2] }, { Data[0], Data[2] }, Data[2]);
	Click(Data[2], true);
	Expected({ Visual, Data[0] }, { Data[0] }, Data[0]);
	Select({ Data[0], Visual });
	Click(Data[2], true);
	Click(Data[2], true);
	Expected({ Data[0], Visual }, { Data[0] }, "");
	Click(Data[1]);
	Click(Data[3], false, true);
	Expected({ Data[1], Data[2], Data[3] }, { Data[1], Data[2], Data[3] }, Data[3]);
	Click(Data[0], true, true);
	Expected({ Data[1], Data[2], Data[3], Data[0] }, { Data[0], Data[1], Data[2], Data[3] }, Data[0]);
	CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Name"));
	Click(Data[0], true);
	Expected({ Data[1], Data[2], Data[3] }, { Data[1], Data[2], Data[3] }, Data[3]);
	Click(Data[1], true);
	Click(Data[2], true);
	Click(Data[3], true);
	Expected({}, {}, "");
	CHECK(F.Control<TPropertyGrid>("PropertiesGrid").GetRowCount() == 0);
	Select({ Data[0], Visual });
	DesignerTrayBackgroundInput(S);
	Expected({}, {}, "");
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	Select({ Visual });
	F.Type("Geometry.width", L"bad tray candidate");
	Click(Data[2]);
	Expected({ Visual }, {}, "");
	CHECK(F.Grid("Geometry.width").HasPendingEdit());
	F.Cancel();
	F.Type("Geometry.width", L"121");
	const auto AcceptHistory = F.Session().GetUndoCount();
	Click(Data[0]);
	Expected({ Data[0] }, { Data[0] }, Data[0]);
	CHECK(F.Session().GetUndoCount() == AcceptHistory + 1 &&
		std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Visual), "Geometry"))).Width.value() ==
			121);
	Select({ Data[0], Data[2] });
	const auto Selection = Tray.GetCurrentSelection();
	Tray.ReleaseHandle();
	Tray.Realize();
	CHECK(Tray.GetCurrentSelection() == Selection);
	Expected({ Data[0], Data[2] }, { Data[0], Data[2] }, Data[2]);
	F.Click(K::Delete);
	CHECK(!Tray.FindItem(Data[0]) && !Tray.FindItem(Data[2]));
	F.Click(K::Undo);
	Expected({ Data[0], Data[2] }, { Data[0], Data[2] }, Data[2]);
	CHECK(!F.App.GetLastException());
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
	std::puts(
		"7S_TRAY_MULTI whole_set=1 primary_marker=1 visual_retained_by_ctrl=1 primary_outside_tray=1 shift_range=1 ctrl_shift_union=1 empty=1 pending_rejection=1 acceptance=1 recreation=1 delete_undo=1");
}

// The designer tools dock around the design surface: default layout, View
// toggles, a saved layout restored through the store, Reset Layout, and an
// unreadable stored layout that falls back to the default layout.
void ShellDockLayout()
{
	const auto InitialFailures = Failures;
	TFixture F;
	auto& S = *F.Shell;
	auto& Store = dynamic_cast<TMemoryDesignerLayoutStore&>(*Access::LayoutStore(S));
	const auto Default = S.SaveDockLayout();
	CHECK(Default == Access::DefaultLayout(S));
	const auto Rect = [&](TControl& Control)
	{
		return NativeRect(dynamic_cast<TWinControl&>(Control).GetHandle(), S.GetHandle());
	};
	const auto Centre = Rect(Access::Centre(S));
	const auto Toolbox = Rect(Access::Tool(S, 0));
	const auto Components = Rect(Access::Tool(S, 1));
	const auto Inspector = Rect(Access::Tool(S, 2));
	const auto Tray = Rect(Access::Tool(S, 3));
	CHECK(Toolbox.right <= Centre.left && Components.right <= Centre.left);
	CHECK(Components.top >= Toolbox.bottom && Components.left == Toolbox.left);
	CHECK(Inspector.left >= Centre.right && Inspector.top == Toolbox.top);
	const LONG Border = MulDiv(1, static_cast<int>(GetDpiForWindow(S.GetHandle())), 96);
	CHECK(Tray.top >= Centre.bottom && Tray.left == Centre.left + Border && Tray.right == Centre.right - Border);
	// The View menu item shows the check state of its action.
	const auto Checked = [&]
	{
		return Access::MenuItem(S, K::ToggleInspector).GetAction().Get()->GetChecked();
	};
	CHECK(Checked());
	F.Click(K::ToggleInspector);
	Access::Settle(S);
	CHECK(!Access::Tool(S, 2).GetVisible() && !Checked() && Rect(Access::Centre(S)).right > Centre.right);
	F.Click(K::ToggleInspector);
	Access::Settle(S);
	const auto RestoredCentre = Rect(Access::Centre(S));
	CHECK(Access::Tool(S, 2).GetVisible() && Checked() && EqualRect(&RestoredCentre, &Centre));
	// Rearranged: the tray joins the inspector's pane as a tab.
	CHECK(Access::Tool(S, 3).ManualDock(Access::Body(S), TAlign::Client, &Access::Tool(S, 2)));
	Access::Settle(S);
	const auto Rearranged = S.SaveDockLayout();
	CHECK(Rearranged != Default);
	Access::SaveLayout(S);
	CHECK(Store.Value == Rearranged);
	F.Click(K::ResetLayout);
	Access::Settle(S);
	const auto ResetTray = Rect(Access::Tool(S, 3));
	CHECK(S.SaveDockLayout() == Default && EqualRect(&ResetTray, &Tray));
	Access::RestoreLayout(S);
	Access::Settle(S);
	CHECK(S.SaveDockLayout() == Rearranged);
	Store.Value = "{\"format\":";
	Access::RestoreLayout(S);
	Access::Settle(S);
	CHECK(S.SaveDockLayout() == Default);
	CHECK(F.Control<TStatusBar>("StatusBar").GetPanel(3).Kind == TStatusBarPanelKind::Error);
	CHECK(F.Status().find(L"default layout") != std::wstring::npos);
	Store.Value.clear();
	// Dragging the Toolbox caption away from every guide floats it at its docked
	// size; docking it again keeps that size for the next float.
	auto& ToolboxPane = dynamic_cast<TWinControl&>(Access::Tool(S, 0));
	auto& Body = Access::Body(S);
	const auto Dpi = *S.GetWindowDpi();
	const auto Px = [&](int Value)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	};
	RECT Docked{};
	GetWindowRect(ToolboxPane.GetHandle(), &Docked);
	RECT BodyRect{};
	GetWindowRect(Body.GetHandle(), &BodyRect);
	POINT Grip{ Docked.left + Px(10), Docked.top - Px(10) };
	ScreenToClient(Body.GetHandle(), &Grip);
	NativeSendMessage(Body.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Grip.x, Grip.y));
	CHECK(GetCapture() == ToolboxPane.GetHandle());
	POINT Away{ BodyRect.right - Px(4), BodyRect.bottom - Px(4) };
	ScreenToClient(ToolboxPane.GetHandle(), &Away);
	NativeSendMessage(ToolboxPane.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Away.x, Away.y));
	NativeSendMessage(ToolboxPane.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Away.x, Away.y));
	auto* Floating = dynamic_cast<TFloatingDockSite*>(ToolboxPane.GetHostDockSite());
	CHECK(Floating != nullptr);
	RECT FloatingClient{};
	GetClientRect(Floating->GetHandle(), &FloatingClient);
	const auto DockedSize = PixelsToLogical(TPixelSize{ Docked.right - Docked.left, Docked.bottom - Docked.top }, Dpi);
	const auto Expected = LogicalToPixels(DockedSize, Dpi);
	CHECK(FloatingClient.right == Expected.Width && FloatingClient.bottom == Expected.Height);
	CHECK(ToolboxPane.ManualDock(Body, TAlign::Left, &Access::Centre(S)));
	Access::Settle(S);
	CHECK(ToolboxPane.GetHostDockSite() == &Body && ToolboxPane.UndockWidth == DockedSize.Width && ToolboxPane.UndockHeight == DockedSize.Height);
	F.Click(K::ResetLayout);
	Access::Settle(S);
	CHECK(S.SaveDockLayout() == Default);
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
	std::puts("DESIGNER_DOCK_LAYOUT default=1 toggle=1 store_round_trip=1 reset=1 unreadable_default=1 float_toolbox=1");
}
