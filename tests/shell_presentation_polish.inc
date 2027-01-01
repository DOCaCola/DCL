std::optional<Fs::path> PolishCapturePath(const wchar_t* Name)
{
	const auto Length = GetEnvironmentVariableW(L"DCL_7S_CAPTURE_ROOT", nullptr, 0);
	if (!Length)
		return {};
	std::wstring Text(Length, L'\0');
	CHECK(GetEnvironmentVariableW(L"DCL_7S_CAPTURE_ROOT", Text.data(), Length) == Length - 1);
	Text.resize(Length - 1);
	const auto Folder = Fs::absolute(Text);
	Fs::create_directories(Folder);
	return Folder / Name;
}

struct TPresentationFont
{
	HWND Window;
	WPARAM Original;
	HFONT Font;

	explicit TPresentationFont(HWND W, int Height = 18)
		: Window(W)
		, Original(NativeSendMessage(W, WM_GETFONT, 0, 0))
	{
		LOGFONTW Value{};
		CHECK(GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(Value), &Value) == sizeof(Value));
		Value.lfHeight = -MulDiv(Height, static_cast<int>(GetDpiForWindow(W)), 96);
		Value.lfQuality = NONANTIALIASED_QUALITY;
		Font = CreateFontIndirectW(&Value);
		CHECK(Font);
		if (!Font)
			throw TScenarioFailure{};
		NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
		CHECK(NativeSendMessage(Window, WM_GETFONT, 0, 0) == reinterpret_cast<LRESULT>(Font));
	}

	~TPresentationFont()
	{
		NativeSendMessage(Window, WM_SETFONT, Original, FALSE);
		CHECK(DeleteObject(Font));
	}
};

void CheckPresentationText(TCustomControl& Control, HFONT Font, std::wstring_view Text, RECT Area, UINT Flags, const char* Name)
{
	RECT Client{};
	CHECK(GetClientRect(Control.GetHandle(), &Client));
	TImageBitmap Actual(Client.right, Client.bottom), Expected(Client.right, Client.bottom);
	const auto Original = GetCurrentObject(Actual.Dc, OBJ_FONT);
	NativeSendMessage(Control.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Actual.Dc), PRF_CLIENT);
	CHECK(GetCurrentObject(Actual.Dc, OBJ_FONT) == Original);
	CHECK(FillRect(Expected.Dc, &Client, GetSysColorBrush(COLOR_BTNFACE)));
	const auto Old = SelectObject(Expected.Dc, Font);
	CHECK(Old && Old != HGDI_ERROR);
	SetBkMode(Expected.Dc, TRANSPARENT);
	SetTextColor(Expected.Dc, GetSysColor(COLOR_WINDOWTEXT));
	auto DrawArea = Area;
	CHECK(DrawTextW(Expected.Dc, Text.data(), static_cast<int>(Text.size()), &DrawArea, Flags));
	SelectObject(Expected.Dc, Old);
	CHECK(GdiFlush());
	unsigned Compared = 0, Different = 0, Ink = 0;
	const auto Background = GetSysColor(COLOR_BTNFACE);
	const auto BackgroundRgb = ((Background & 255) << 16) | (Background & 0xff00) | ((Background >> 16) & 255);
	for (LONG Y = Area.top; Y < Area.bottom; ++Y)
		for (LONG X = Area.left; X < Area.right; ++X)
		{
			const auto Index = Y * Client.right + X;
			const auto Pixel = Expected.Pixels[Index] & 0xffffff;
			++Compared;
			if (Pixel != BackgroundRgb)
				++Ink;
			if ((Actual.Pixels[Index] & 0xffffff) != Pixel)
				++Different;
		}
	std::printf(
		"7S_CUSTOM_TEXT kind=%s font=borrowed native_getfont=exact pixels=%u different=%u ink=%u dc_restored=1\n", Name, Compared, Different, Ink);
	CHECK(Compared && Ink && Different == 0);
	if (!Compared || !Ink || Different)
		throw TScenarioFailure{};
}

void PolishChromePresentation(TDesignerShell& Shell)
{
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	auto& Session = Access::Session(Shell);
	const auto Root = Session.GetSnapshot().GetDocument().GetData().Root;
	auto Edit = Session.BeginEdit("Polished chrome presentation");
	Edit.SetProperties(Root,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TFormGeometry>(
								std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Root), "Geometry")));
							Geometry.ClientSize.Width = 480;
							Geometry.ClientSize.Height = 320;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("Caption", std::string("Aligned component layout")) });
	const auto Id = Edit.Insert("TButton", Root, Root, "TopCommand", false,
		std::array{ TFormProperty("Align", static_cast<std::int64_t>(TAlign::Top)),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
					Geometry.Width = 140;
					Geometry.Height = 46;
					return Dcl::TControlGeometry{ Geometry };
				}()),
			TFormProperty("Caption", std::string("Top aligned command")) });
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
	CHECK(Session.Commit(std::move(Edit)));
	Access::InspectorPage(Shell, false);
	Access::Settle(Shell);
	CHECK(RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid").SelectRow("property:Enabled"));
	Access::Settle(Shell);
	const auto& Status = RequireComponent<TStatusBar>(Shell, "StatusBar");
	const auto Geometry = std::get<TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Id), "Geometry"));
	const auto& Live = *Access::Preview(Shell).GetReference<TButton>(Id).Get();
	const auto Assigned = Live.GetNativeBounds().value();
	CHECK(std::get<TChildGeometry>(Geometry).Width == 140 && std::get<TChildGeometry>(Geometry).Height == 46 && Live.GetGeometry() == Geometry);
	const auto& Authored = std::get<TChildGeometry>(Geometry);
	const auto Expected = std::to_wstring(Authored.Position.X) + L", " + std::to_wstring(Authored.Position.Y) + L"  140 \u00d7 46";
	if (Status.GetPanel(2).Text != Expected)
		std::fprintf(stderr, "CHROME_DESCRIPTION expected=[%ls] actual=[%ls]\n", Expected.c_str(), Status.GetPanel(2).Text.c_str());
	CHECK(Status.GetPanelCount() == 4 && Status.GetPanel(2).Text == Expected);
	CHECK(Status.GetPanel(3).Text == L"TopCommand selected.");
	CHECK(!(GetWindowLongPtrW(RequireComponent<TTextEdit>(Shell, "DescriptionText").GetHandle(), GWL_STYLE) & WS_VSCROLL));
	NativeChromeInvariant(Shell);
	if (const auto Path = PolishCapturePath(L"chrome-footer-hint.bmp"))
		CaptureWindowScene(Shell, Shell.GetHandle(), *Path);

	std::puts("7S_CHROME_PRESENTATION four_panels=1 cfg_assigned=1 current_hint=1 short_description_no_scroll=1 extra_shows=0 extra_hosts=0");
}

void PolishEventPresentation(TDesignerShell& Shell, DclExample::TMeter& Design, DclExample::TMeter& Runtime)
{
	auto& Pane = RequireComponent<TPanel>(Shell, "DescriptionPane");
	const auto Height = Pane.GetNativeBounds().value().Height;
	auto& Description = RequireComponent<TTextEdit>(Shell, "DescriptionText");
	auto Geometry = std::get<Dcl::TChildGeometry>(Pane.GetGeometry());
	Geometry.Height = Pane.GetMinHeight();
	Pane.SetGeometry(Geometry);
	{
		TPresentationFont DesignFont(Design.GetHandle()), RuntimeFont(Runtime.GetHandle()), DescriptionFont(Description.GetHandle());
		Access::Settle(Shell);
		CHECK(Description.GetText().find(L"After Level changes on a ready Runtime Meter.") != std::wstring::npos);
		CHECK(GetWindowLongPtrW(Description.GetHandle(), GWL_STYLE) & WS_VSCROLL);
		for (auto* Meter : { &Design, &Runtime })
		{
			RECT Client{};
			CHECK(GetClientRect(Meter->GetHandle(), &Client));
			CheckPresentationText(*Meter, Meter == &Design ? DesignFont.Font : RuntimeFont.Font,
				Meter == &Design ? L"Design component — 65 percent" : L"Runtime application component — 75 percent", { 4, 2, Client.right - 4, 22 },
				DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS, Meter == &Design ? "design_meter" : "runtime_meter");
		}
		if (const auto Path = PolishCapturePath(L"event-description-custom-text.bmp"))
			CaptureWindowScene(Shell, Shell.GetHandle(), *Path);
		std::puts("7S_EVENT_PRESENTATION described_event=OnLevelChange description_overflow=1 custom_fonts=2 extra_shows=0 extra_hosts=0");
	}
	Geometry.Height = PixelsToLogical(Dcl::TPixelSize{ 0, Height }, *Pane.GetWindowDpi()).Height;
	Pane.SetGeometry(Geometry);
	Access::Settle(Shell);
}
