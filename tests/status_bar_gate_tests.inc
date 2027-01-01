// Stage 1 uses the real component without admitting a designer factory.
void StatusGateCheck(bool Value, const char* Expression, int Line)
{
	DclTests::Check(Value, Expression, Line);
	if (!Value)
		throw TScenarioFailure{};
}

#define J_CHECK(X) StatusGateCheck(static_cast<bool>(X), #X, __LINE__)

int StatusGateIconHeight(HICON Icon)
{
	if (!Icon)
		return 0;
	ICONINFO Info{};
	J_CHECK(GetIconInfo(Icon, &Info));

	struct TRelease
	{
		ICONINFO& Info;

		~TRelease()
		{
			if (Info.hbmColor)
				DeleteObject(Info.hbmColor);
			if (Info.hbmMask)
				DeleteObject(Info.hbmMask);
		}
	} Release{ Info };

	BITMAP Bitmap{};
	J_CHECK(GetObjectW(Info.hbmColor ? Info.hbmColor : Info.hbmMask, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap));
	return Info.hbmColor ? Bitmap.bmHeight : Bitmap.bmHeight / 2;
}

void StatusGateContent(TStatusBar& Status, const char* Mode, const char* Step)
{
	MSG Message{};
	while (PeekMessageW(&Message, Status.GetHandle(), WM_APP, 0xBFFF, PM_REMOVE))
		DispatchMessageW(&Message);
	const auto Window = Status.GetHandle();
	J_CHECK(IsThemeActive() && IsAppThemed());
	J_CHECK(GetWindowTheme(Window));
	const auto Theme = OpenThemeData(Window, L"STATUS");
	J_CHECK(Theme);

	struct TTheme
	{
		HTHEME Handle;

		~TTheme()
		{
			CloseThemeData(Handle);
		}
	} ThemeLease{ Theme };

	const auto Dc = GetDC(Window);
	J_CHECK(Dc);
	const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
	J_CHECK(Font);
	const auto Previous = SelectObject(Dc, Font);
	J_CHECK(Previous && Previous != HGDI_ERROR);

	struct TDc
	{
		HWND Window;
		HDC Dc;
		HGDIOBJ Previous;

		~TDc()
		{
			SelectObject(Dc, Previous);
			ReleaseDC(Window, Dc);
		}
	} DcLease{ Window, Dc, Previous };

	TEXTMETRICW Metrics{};
	J_CHECK(GetTextMetricsW(Dc, &Metrics));
	RECT Client{}, Outer{};
	J_CHECK(GetClientRect(Window, &Client) && GetWindowRect(Window, &Outer));
	std::array<int, 3> Borders{};
	J_CHECK(SendMessageW(Window, SB_GETBORDERS, 0, reinterpret_cast<LPARAM>(Borders.data())));
	int Tallest = 0;
	for (std::size_t I = 0; I < Status.GetPanelCount(); ++I)
		Tallest = std::max(Tallest, StatusGateIconHeight(reinterpret_cast<HICON>(SendMessageW(Window, SB_GETICON, I, 0))));
	std::printf("7J_THEME mode=%s step=%s active=1 window_theme=1 outer=%ld client=%ld borders=%d,%d,%d font=%ld icon=%d configured=%d assigned=%d\n",
		Mode, Step, Outer.bottom - Outer.top, Client.bottom, Borders[0], Borders[1], Borders[2], Metrics.tmHeight, Tallest,
		std::get<Dcl::TChildGeometry>(Status.GetGeometry()).Height.value(), Status.GetNativeBounds().value().Height);
	J_CHECK(ToolbarGateNativeBounds(Status) == Status.GetNativeBounds().value());
	const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
	J_CHECK((Style & CCS_NORESIZE) && (Style & CCS_NOPARENTALIGN));
	const auto Root = GetAncestor(Window, GA_ROOT);
	RECT FormClient{};
	POINT Corner{ Outer.right, Outer.bottom };
	J_CHECK(GetClientRect(Root, &FormClient) && ScreenToClient(Root, &Corner));
	const bool Grip = Status.SizeGrip && (GetWindowLongPtrW(Root, GWL_STYLE) & WS_THICKFRAME) && !IsZoomed(Root) && Corner.x == FormClient.right &&
		Corner.y == FormClient.bottom;
	J_CHECK(bool(Style & SBARS_SIZEGRIP) == Grip);
	const auto Assigned = Status.GetNativeBounds().value();
	const auto Raw = CreateWindowExW(0, STATUSCLASSNAMEW, L"", static_cast<DWORD>(Style) & ~WS_VISIBLE, Assigned.Left, Assigned.Top, Assigned.Width,
		Assigned.Height, GetParent(Window), nullptr, GetModuleHandleW(nullptr), nullptr);
	J_CHECK(Raw);

	struct TRaw
	{
		HWND Window;

		~TRaw()
		{
			DestroyWindow(Window);
		}
	} RawLease{ Raw };

	SendMessageW(Raw, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
	std::vector<int> Edges(Status.GetPanelCount());
	J_CHECK(SendMessageW(Window, SB_GETPARTS, Edges.size(), reinterpret_cast<LPARAM>(Edges.data())) == static_cast<LRESULT>(Edges.size()));
	int Edge = 0;
	for (std::size_t I = 0; I < Edges.size(); ++I)
	{
		const auto Width = Status.GetPanel(I).Width;
		if (Width == -1)
			J_CHECK(Edges[I] == -1);
		else
		{
			Edge += Width;
			J_CHECK(Edges[I] == std::min(static_cast<int>(Client.right), LogicalToPixels(TLogicalPoint{ Edge, 0 }, *Status.GetWindowDpi()).X));
		}
	}
	J_CHECK(SendMessageW(Raw, SB_SETPARTS, Edges.size(), reinterpret_cast<LPARAM>(Edges.data())));
	for (std::size_t I = 0; I < Edges.size(); ++I)
	{
		const auto Icon = SendMessageW(Window, SB_GETICON, I, 0);
		J_CHECK(SendMessageW(Raw, SB_SETICON, I, Icon));
		J_CHECK(SendMessageW(Raw, SB_SETTEXTW, I, reinterpret_cast<LPARAM>(Status.GetPanels().GetPanel(I).Text.c_str())));
	}
	const auto RawTheme = OpenThemeData(Raw, L"STATUS");
	J_CHECK(RawTheme);
	TTheme RawThemeLease{ RawTheme };
	for (std::size_t I = 0; I < Status.GetPanelCount(); ++I)
	{
		RECT Part{}, Content{}, RawPart{}, RawContent{};
		J_CHECK(SendMessageW(Window, SB_GETRECT, I, reinterpret_cast<LPARAM>(&Part)));
		J_CHECK(SUCCEEDED(GetThemeBackgroundContentRect(Theme, Dc, SP_PANE, 0, &Part, &Content)));
		J_CHECK(SendMessageW(Raw, SB_GETRECT, I, reinterpret_cast<LPARAM>(&RawPart)));
		J_CHECK(SUCCEEDED(GetThemeBackgroundContentRect(RawTheme, Dc, SP_PANE, 0, &RawPart, &RawContent)));
		std::printf(
			"7J_CONTENT mode=%s step=%s part=%zu bounds=%ld,%ld,%ld,%ld content=%ld,%ld,%ld,%ld raw_content=%ld,%ld,%ld,%ld font=%ld tallest_icon=%d\n",
			Mode, Step, I, Part.left, Part.top, Part.right, Part.bottom, Content.left, Content.top, Content.right, Content.bottom, RawContent.left,
			RawContent.top, RawContent.right, RawContent.bottom, Metrics.tmHeight, Tallest);
		std::fflush(stdout);
		J_CHECK(EqualRect(&Part, &RawPart) && EqualRect(&Content, &RawContent));
		J_CHECK(Content.bottom - Content.top >= Metrics.tmHeight);
		J_CHECK(Content.bottom - Content.top >= Tallest);
	}
}

struct TStatusMessages
{
	struct TPartsCall
	{
		HWND Window = nullptr;
		int ClientWidth = 0;
		std::uint64_t Generation = 0;
		std::size_t Count = 0;
		std::array<int, StatusBarPanelHardBounds::Count> Edges{};
	};

	TStatusBar& Control;
	HWND Root = nullptr, Window = nullptr;
	HHOOK CreationHook = nullptr;
	inline static TStatusMessages* Creating = nullptr;
	unsigned Text = 0, Icon = 0, Parts = 0, GeometryReads = 0;
	std::array<TPartsCall, 16> PartCalls{};

	explicit TStatusMessages(TForm& Form, TStatusBar& Bar)
		: Control(Bar)
		, Root(Form.GetHandle())
		, Window(Bar.GetHandle())
	{
		if (Root)
		{
			J_CHECK(SetWindowSubclass(Root, Parent, 0x7A34, reinterpret_cast<DWORD_PTR>(this)));
			J_CHECK(SetWindowSubclass(Window, Child, 0x7A35, reinterpret_cast<DWORD_PTR>(this)));
		}
		else
		{
			J_CHECK(!Window && !Creating);
			Creating = this;
			CreationHook = SetWindowsHookExW(WH_CALLWNDPROC, CreatingWindow, nullptr, GetCurrentThreadId());
			J_CHECK(CreationHook);
		}
	}

	~TStatusMessages()
	{
		if (CreationHook)
		{
			UnhookWindowsHookEx(CreationHook);
			Creating = nullptr;
		}
		if (Window)
			RemoveWindowSubclass(Window, Child, 0x7A35);
		if (Root)
			RemoveWindowSubclass(Root, Parent, 0x7A34);
	}

	static LRESULT CALLBACK CreatingWindow(int Code, WPARAM W, LPARAM L)
	{
		if (Code >= 0 && !Creating->Root)
		{
			const auto& Message = *reinterpret_cast<CWPSTRUCT*>(L);
			if (Message.message == WM_PARENTNOTIFY && LOWORD(Message.wParam) == WM_CREATE &&
				Message.hwnd == Creating->Control.GetParent()->GetHandle())
			{
				Creating->Root = Message.hwnd;
				J_CHECK(SetWindowSubclass(Message.hwnd, Parent, 0x7A34, reinterpret_cast<DWORD_PTR>(Creating)));
			}
		}
		return CallNextHookEx(nullptr, Code, W, L);
	}

	void Reset()
	{
		Text = Icon = Parts = GeometryReads = 0;
	}

	void Expect(unsigned T, unsigned I, unsigned P, const char* Mutation)
	{
		std::printf("7J_STATUS_DIFF mutation=%s text=%u icon=%u parts=%u\n", Mutation, Text, Icon, Parts);
		if (Text != T || Icon != I || Parts != P)
		{
			for (unsigned Call = 0; Call < std::min<unsigned>(Parts, static_cast<unsigned>(PartCalls.size())); ++Call)
			{
				const auto& Record = PartCalls[Call];
				std::fprintf(stderr, "7J_STATUS_PARTS mutation=%s call=%u hwnd=%p client_width=%d native_generation=%llu count=%zu edges=", Mutation,
					Call, Record.Window, Record.ClientWidth, Record.Generation, Record.Count);
				for (std::size_t Edge = 0; Edge < Record.Count; ++Edge)
					std::fprintf(stderr, "%s%d", Edge ? "," : "", Record.Edges[Edge]);
				std::fputc('\n', stderr);
			}
			if (Parts > PartCalls.size())
				std::fprintf(stderr, "7J_STATUS_PARTS overflow_calls=%zu\n", Parts - PartCalls.size());
		}
		J_CHECK(Text == T && Icon == I && Parts == P);
	}

	static LRESULT CALLBACK Parent(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Self = *reinterpret_cast<TStatusMessages*>(Data);
		if (Message == WM_PARENTNOTIFY && LOWORD(W) == WM_CREATE)
		{
			std::array<wchar_t, 64> Name{};
			const auto ChildWindow = reinterpret_cast<HWND>(L);
			GetClassNameW(ChildWindow, Name.data(), static_cast<int>(Name.size()));
			if (std::wstring_view(Name.data()) == STATUSCLASSNAMEW)
			{
				Self.Window = ChildWindow;
				J_CHECK(SetWindowSubclass(ChildWindow, Child, 0x7A35, Data));
			}
		}
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_NCDESTROY)
		{
			RemoveWindowSubclass(Window, Parent, Id);
			Self.Root = nullptr;
		}
		return Result;
	}

	static LRESULT CALLBACK Child(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Self = *reinterpret_cast<TStatusMessages*>(Data);
		if (Message == SB_GETBORDERS || Message == SB_GETPARTS || Message == SB_GETRECT)
			++Self.GeometryReads;
		if (Message == SB_SETTEXTW)
			++Self.Text;
		if (Message == SB_SETICON)
			++Self.Icon;
		if (Message == SB_SETPARTS)
		{
			const auto Index = Self.Parts++;
			if (Index < Self.PartCalls.size())
			{
				auto& Record = Self.PartCalls[Index];
				RECT Client{};
				J_CHECK(GetClientRect(Window, &Client));
				Record.Window = Window;
				Record.ClientWidth = Client.right;
				Record.Generation = Detail::TLayoutTestAccess::FailureState(Self.Control).NativeGeneration;
				Record.Count = static_cast<std::size_t>(W);
				const auto* Edges = reinterpret_cast<const int*>(L);
				std::copy_n(Edges, Record.Count, Record.Edges.begin());
			}
		}
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_NCDESTROY)
		{
			RemoveWindowSubclass(Window, Child, Id);
			if (Self.Window == Window)
				Self.Window = nullptr;
		}
		return Result;
	}
};

void StatusGateInitialLayout(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Form->Visible = false;
	Form->SetGeometry(TFormGeometry{ { 0, 0 }, { 1000, 720 } });
	auto& Bar = Form->Create<TStatusBar>();
	Bar.Parent = Form.get();
	Bar.SetGeometry(TChildGeometry{ { 23, 31 }, 200, 24 });
	Bar.SetPanels(std::array{ TStatusBarPanel{ L"Normal", 112, TStatusBarPanelKind::Normal },
		TStatusBarPanel{ L"Information", 112, TStatusBarPanelKind::Information }, TStatusBarPanel{ L"Warning", 112, TStatusBarPanelKind::Warning },
		TStatusBarPanel{ L"Error", -1, TStatusBarPanelKind::Error } });
	TStatusMessages Messages(*Form, Bar);
	for (unsigned Pass = 0; Pass < 2; ++Pass)
	{
		Messages.Reset();
		Form->Realize();
		Messages.Expect(4, 4, 1, Pass ? "Initial-parent-recreate" : "Initial-parent-layout");
		RECT Client{};
		J_CHECK(GetClientRect(Bar.GetHandle(), &Client));
		const auto& Published = Messages.PartCalls[0];
		const auto Expected = Detail::ProjectStatusBarPanelEdges(Bar.GetPanels(), *Bar.GetWindowDpi(), Client.right);
		J_CHECK(Published.Window == Bar.GetHandle() && Published.ClientWidth == Client.right && Published.Count == Expected.size());
		J_CHECK(std::equal(Expected.begin(), Expected.end(), Published.Edges.begin()));
		std::array<int, 4> Actual{};
		J_CHECK(SendMessageW(Bar.GetHandle(), SB_GETPARTS, Actual.size(), reinterpret_cast<LPARAM>(Actual.data())) == 4);
		J_CHECK(std::equal(Expected.begin(), Expected.end(), Actual.begin()));
		RECT RootClient{};
		J_CHECK(GetClientRect(Form->GetHandle(), &RootClient));
		J_CHECK(Client.right == RootClient.right && Client.right > LogicalToPixels(TLogicalSize{ 336, 0 }, *Bar.GetWindowDpi()).Width);
		J_CHECK(Access::View(Bar).Applied && !Access::View(Bar).Dirty && !App.GetLastException());
		StatusGateContent(Bar, Mode.GetCreationMode() == TCreationMode::Runtime ? "Runtime" : "Design", Pass ? "initial-recreate" : "initial-layout");
		Form->ReleaseHandle();
	}
}

void StatusGateDiff(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Form->Visible = false;
	Form->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 640, 480 } });
	auto& Bar = Form->Create<TStatusBar>();
	Bar.Parent = Form.get();
	Bar.SetPanels(
		std::array{ TStatusBarPanel{ L"First", 120, TStatusBarPanelKind::Information }, TStatusBarPanel{ L"Last", -1, TStatusBarPanelKind::Error } });
	Form->Realize();
	TStatusMessages Messages(*Form, Bar);
	const auto Icon = [&](std::size_t I)
	{
		return SendMessageW(Bar.GetHandle(), SB_GETICON, I, 0);
	};
	const auto First = Icon(0), Last = Icon(1);
	const auto Counts = Access::Counts();
	Bar.SetPanelText(0, L"Updated");
	Messages.Expect(1, 0, 0, "Text");
	J_CHECK(Icon(0) == First && Icon(1) == Last && Access::Counts().StatusIconsCreated == Counts.StatusIconsCreated &&
		Access::Counts().StatusIconsDestroyed == Counts.StatusIconsDestroyed);
	Messages.Reset();
	Bar.SetPanelKind(0, TStatusBarPanelKind::Warning);
	Messages.Expect(1, 1, 0, "Kind");
	const auto Changed = Access::Counts();
	J_CHECK(Icon(0) != First && Icon(1) == Last && Changed.StatusIconsCreated == Counts.StatusIconsCreated + 1 &&
		Changed.StatusIconsDestroyed == Counts.StatusIconsDestroyed + 1);
	const auto Warning = Icon(0);
	Messages.Reset();
	Bar.SetPanelWidth(0, 160);
	Messages.Expect(0, 0, 1, "Width");
	J_CHECK(Icon(0) == Warning && Icon(1) == Last);
	Messages.Reset();
	Bar.SetPanelWidth(0, 10000);
	Messages.Expect(0, 0, 1, "Width-clamp");
	Messages.Reset();
	Bar.SetPanelWidth(0, 10001);
	Messages.Expect(0, 0, 0, "Width-same-clamp");
	Messages.Reset();
	Form->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 800, 480 } });
	Messages.Expect(0, 0, 1, "Client-width-clamp");
	Messages.Reset();
	Bar.SetPanels(std::array{ Bar.GetPanel(0), TStatusBarPanel{ L"Middle", 80, TStatusBarPanelKind::Normal }, Bar.GetPanel(1) });
	Messages.Expect(3, 3, 1, "Count-grow");
	J_CHECK(Icon(0) == Warning && Icon(1) == 0 && Icon(2));
	const auto BeforeShrink = Access::Counts();
	Messages.Reset();
	Bar.SetPanels(std::array{ Bar.GetPanel(0) });
	Messages.Expect(1, 1, 1, "Count-shrink");
	J_CHECK(Icon(0) == Warning);
	J_CHECK(Access::Counts().StatusIconsDestroyed == BeforeShrink.StatusIconsDestroyed + 1);
	const TStatusBarPanelCollection PreparedPanels(std::array{
		TStatusBarPanel{ L"Prepared", 140, TStatusBarPanelKind::Information }, TStatusBarPanel{ L"Tail", -1, TStatusBarPanelKind::Warning } });
	std::optional<TPreparedPropertyEdit> Stale;
	if (Mode.GetCreationMode() == TCreationMode::Runtime)
		Stale.emplace(Bar.StaticClass().PrepareEdit(Bar, std::array{ TPropertyAssignment{ "Panels", PreparedPanels } }));
	Bar.ReleaseHandle();
	Messages.Reset();
	Bar.Realize();
	Messages.Expect(1, 1, 1, "Recreate-full");
	if (Stale)
	{
		J_CHECK(!Stale->IsCurrent() &&
			Throws<std::logic_error>(
				[&]
				{
					Stale->Apply();
				}) &&
			!Stale->WasPublished());
		const auto BeforePanels = Bar.GetPanels();
		const auto Window = Bar.GetHandle();
		{
			auto Write = Bar.StaticClass().PrepareEdit(Bar, std::array{ TPropertyAssignment{ "Panels", PreparedPanels } });
			J_CHECK(Bar.GetPanels() == BeforePanels);
			Write.Apply();
			J_CHECK(Write.WasPublished());
		}
		J_CHECK(Bar.GetPanels() == PreparedPanels && Bar.GetHandle() == Window);
		std::array<wchar_t, 32> Text{};
		J_CHECK(SendMessageW(Window, SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(Text.data())) == 8 && std::wstring_view(Text.data()) == L"Prepared");
	}
	J_CHECK(Access::View(Bar).Applied && !App.GetLastException());
}

void StatusGateGeometry(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Form->Visible = false;
	Form->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 640, 480 } });
	auto& Status = Form->Create<TStatusBar>();
	Status.Parent = Form.get();
	if (Mode.GetCreationMode() == TCreationMode::Runtime)
		Status.ControlId = 0x711;
	Status.Caption = L"stored caption";
	Status.SetPanels(std::array{ TStatusBarPanel{ L"Ready", 120 }, TStatusBarPanel{ L"Details", -1 } });
	const char* ModeName = Mode.GetCreationMode() == TCreationMode::Runtime ? "Runtime" : "Design";
	Form->Realize();
	J_CHECK(!IsWindowVisible(Form->GetHandle()));
	StatusGateContent(Status, ModeName, "default");
	std::array<wchar_t, 64> Text{};
	J_CHECK(SendMessageW(Status.GetHandle(), SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(Text.data())) == 5);
	J_CHECK(std::wstring_view(Text.data()) == L"Ready");
	Status.Caption = L"changed caption";
	J_CHECK(Status.GetCaption() == L"changed caption");
	SendMessageW(Status.GetHandle(), SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(Text.data()));
	J_CHECK(std::wstring_view(Text.data()) == L"Ready");
	const auto OriginalFont = reinterpret_cast<HFONT>(SendMessageW(Status.GetHandle(), WM_GETFONT, 0, 0));
	LOGFONTW Description{};
	J_CHECK(GetObjectW(OriginalFont, sizeof(Description), &Description) == sizeof(Description));
	Description.lfHeight *= 2;
	const auto Font = CreateFontIndirectW(&Description);
	J_CHECK(Font);

	struct TFont
	{
		TForm& Form;
		HFONT Font;

		~TFont()
		{
			Form.ReleaseHandle();
			DeleteObject(Font);
		}
	} FontLease{ *Form, Font };

	for (const auto Kind :
		{ TStatusBarPanelKind::Normal, TStatusBarPanelKind::Information, TStatusBarPanelKind::Warning, TStatusBarPanelKind::Error })
	{
		Status.SetPanelKind(1, Kind);
		StatusGateContent(Status, ModeName, "kind");
	}
	NativeSendMessage(Status.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
	for (const auto Kind :
		{ TStatusBarPanelKind::Normal, TStatusBarPanelKind::Information, TStatusBarPanelKind::Warning, TStatusBarPanelKind::Error })
	{
		Status.SetPanelKind(1, Kind);
		StatusGateContent(Status, ModeName, "larger-font");
	}
	for (const auto Align : { TAlign::None, TAlign::Top, TAlign::Bottom })
	{
		Status.SetAlign(Align);
		Status.SetGeometry(Dcl::TChildGeometry{ { 17, 19 }, 320, 1 });
		StatusGateContent(Status, ModeName, "small-configured-height");
		Status.SetGeometry(Dcl::TChildGeometry{ { 17, 19 }, 80, 1 });
		StatusGateContent(Status, ModeName, "narrow");
		J_CHECK(Status.GetPanels().GetPanel(0).Width == 120 && Status.GetPanels().GetPanel(1).Width == -1);
	}
	J_CHECK(!App.GetLastException());
}

void StatusGateNotifications(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Form->Visible = false;
	auto& Status = Form->Create<TStatusBar>();
	Status.Parent = Form.get();
	if (Mode.GetCreationMode() == TCreationMode::Runtime)
		Status.ControlId = 0x712;
	Status.SetPanels(std::array{ TStatusBarPanel{ L"First", 120 }, TStatusBarPanel{ L"Last", -1 } });
	unsigned Calls = 0;
	Status.GetOnPanelDoubleClick().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			J_CHECK(&Sender == &Status && Status.GetClickedPanel() == 1);
			++Calls;
			Status.SetPanelText(1, L"changed in callback");
			J_CHECK(!Status.GetClickedPanel());
		});
	Form->Realize();
	const auto Notify = [&](DWORD_PTR Index)
	{
		NMMOUSE Mouse{};
		Mouse.hdr = { Status.GetHandle(), Status.GetControlId(), NM_DBLCLK };
		Mouse.dwItemSpec = Index;
		NativeSendMessage(Form->GetHandle(), WM_NOTIFY, Mouse.hdr.idFrom, reinterpret_cast<LPARAM>(&Mouse));
	};
	Notify(1);
	J_CHECK(Calls == (Mode.GetCreationMode() == TCreationMode::Runtime ? 1u : 0u));
	Notify(2);
	Notify(static_cast<DWORD_PTR>(-1));
	J_CHECK(!Status.GetClickedPanel());
	Status.Enabled = false;
	Notify(1);
	J_CHECK(Calls == (Mode.GetCreationMode() == TCreationMode::Runtime ? 1u : 0u) && !Status.GetClickedPanel());
	J_CHECK(!App.GetLastException());
}

void StatusGateOwnedRelease(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Form->Visible = false;
	auto& Status = Form->Create<TStatusBar>();
	Status.Parent = Form.get();
	Status.SetPanels(std::array{ TStatusBarPanel{ L"Normal", 100, TStatusBarPanelKind::Normal },
		TStatusBarPanel{ L"Information", 100, TStatusBarPanelKind::Information }, TStatusBarPanel{ L"Warning", 100, TStatusBarPanelKind::Warning },
		TStatusBarPanel{ L"Error", -1, TStatusBarPanelKind::Error } });
	const auto Before = Access::Counts();
	Form->Realize();
	const auto Window = Status.GetHandle();
	std::array<HICON, 4> Icons{};
	for (std::size_t I = 0; I < Icons.size(); ++I)
	{
		Icons[I] = reinterpret_cast<HICON>(SendMessageW(Window, SB_GETICON, I, 0));
		J_CHECK((I == 0) == (Icons[I] == nullptr));
	}
	if (Mode.GetCreationMode() == TCreationMode::Design)
	{
		J_CHECK(NativeSendMessage(Window, SB_SETICON, 1, 0) == 0);
		J_CHECK(NativeSendMessage(Window, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(L"external")) == 0);
		J_CHECK(reinterpret_cast<HICON>(SendMessageW(Window, SB_GETICON, 1, 0)) == Icons[1]);
		std::array<wchar_t, 64> Text{};
		J_CHECK(SendMessageW(Window, SB_GETTEXTW, 1, reinterpret_cast<LPARAM>(Text.data())) == 11);
		J_CHECK(std::wstring_view(Text.data()) == L"Information");
		std::printf("7J_DESIGN_RAW icon_return=0 text_return=0 icon_unchanged=1 text_unchanged=1\n");
	}
	const auto Projected = Access::Counts();
	Form->ReleaseHandle();
	const auto Released = Access::Counts();
	J_CHECK(!Form->HandleAllocated() && !Status.HandleAllocated() && !IsWindow(Window));
	J_CHECK(Projected.StatusIconsCreated - Before.StatusIconsCreated == 3);
	J_CHECK(Released.StatusIconsDestroyed - Projected.StatusIconsDestroyed == 3);
	J_CHECK(Released.StatusIconsCreated == Projected.StatusIconsCreated && !App.GetLastException());
	std::printf("7J_OWNED_RELEASE mode=%s owned_icons=3 destroyed_once=3 continued=1\n",
		Mode.GetCreationMode() == TCreationMode::Runtime ? "Runtime" : "Design");
}

void StatusGateRetirement()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	Form->Visible = false;
	auto& Status = Form->Create<TStatusBar>();
	Status.Parent = Form.get();
	Status.ControlId = 0x713;
	auto& Sibling = Form->Create<TButton>();
	Sibling.Parent = Form.get();
	unsigned Calls = 0, SiblingCalls = 0, RetrievedCount = 0;
	Status.GetOnPanelDoubleClick().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Calls;
		});
	Sibling.GetOnClick().BindRuntime(*Form,
		[&](TComponent&)
		{
			++SiblingCalls;
		});
	Form->Realize();
	auto Window = Status.GetHandle();
	NMMOUSE Mouse{};
	Mouse.hdr = { Window, Status.GetControlId(), NM_DBLCLK };
	Mouse.dwItemSpec = 0;
	NativeSendMessage(Form->GetHandle(), WM_NOTIFY, Mouse.hdr.idFrom, reinterpret_cast<LPARAM>(&Mouse));
	J_CHECK(Calls == 1 && Status.GetClickedPanel() == 0);
	J_CHECK(PostMessageW(Window, WM_LBUTTONDBLCLK, 0, MAKELPARAM(10, 10)));
	J_CHECK(PostMessageW(Sibling.GetHandle(), BM_CLICK, 0, 0));
	PostQuitMessage(73101);
	const auto BeforeDisplay = Access::Counters(Status);
	Status.SetPanelText(0, L"new generation");
	J_CHECK(!Status.GetClickedPanel());
	const auto AfterDisplay = Access::Counters(Status);
	MSG Pending{};
	J_CHECK(PeekMessageW(&Pending, Window, WM_MOUSEFIRST, WM_MOUSELAST, PM_NOREMOVE) && Pending.message == WM_LBUTTONDBLCLK);
	J_CHECK(AfterDisplay.Meaning == BeforeDisplay.Meaning && AfterDisplay.CommandMeaning == BeforeDisplay.CommandMeaning && Calls == 1);
	Status.SetPanels(std::array{ TStatusBarPanel{ L"first", 100 }, TStatusBarPanel{ L"second", -1 } });
	const auto AfterMembers = Access::Counters(Status);
	J_CHECK(AfterMembers.Meaning > AfterDisplay.Meaning && AfterMembers.CommandMeaning > AfterDisplay.CommandMeaning && !Status.GetClickedPanel());
	J_CHECK(!PeekMessageW(&Pending, Window, WM_MOUSEFIRST, WM_MOUSELAST, PM_NOREMOVE));
	std::printf("STATUS_INPUT_MEANING queued_display=%llu/%llu membership=%llu calls=%u preserved_then_retired=1%c", BeforeDisplay.Meaning,
		AfterDisplay.Meaning, AfterMembers.Meaning, Calls, 10);
	J_CHECK(Form->HandleAllocated() && Status.GetHandle() == Window);
	J_CHECK(App.Run(*Form) == 73101 && Calls == 1 && SiblingCalls == 1);
	J_CHECK(!Form->HandleAllocated());
	Form->Realize();
	Window = Status.GetHandle();

	struct THook
	{
		~THook()
		{
			Access::Retrieved(nullptr);
			RetrievalActor = {};
		}
	} Hook;

	RetrievalActor = [&](HWND Target, UINT Message)
	{
		if (Target == Window && Message == WM_LBUTTONDBLCLK)
		{
			++RetrievedCount;
			const auto Before = Access::Counters(Status);
			Status.SetPanelText(0, L"retrieved generation");
			const auto Display = Access::Counters(Status);
			J_CHECK(Display.Meaning == Before.Meaning && Display.CommandMeaning == Before.CommandMeaning);
			Status.SetPanels(std::array{ TStatusBarPanel{ L"semantic replacement", -1 } });
			const auto Members = Access::Counters(Status);
			J_CHECK(Members.Meaning > Display.Meaning && Members.CommandMeaning > Display.CommandMeaning);
			std::printf("STATUS_INPUT_MEANING retrieved_display=%llu/%llu membership=%llu preserved_then_retired=1%c", Before.Meaning,
				Display.Meaning, Members.Meaning, 10);
		}
	};
	Access::Retrieved(Retrieved);
	J_CHECK(PostMessageW(Window, WM_LBUTTONDBLCLK, 0, MAKELPARAM(10, 10)));
	J_CHECK(PostMessageW(Sibling.GetHandle(), BM_CLICK, 0, 0));
	PostQuitMessage(73102);
	J_CHECK(App.Run(*Form) == 73102 && RetrievedCount == 1 && Calls == 1 && SiblingCalls == 2);
	J_CHECK(!Status.GetClickedPanel() && !App.GetLastException());
	J_CHECK(!PeekMessageW(&Pending, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE));
	std::printf("7J_RETIREMENT source_purged=1 sibling_delivered=2 retrieved_stale_suppressed=1 quit_codes=73101,73102\n");
}

void StatusGateInjection()
{
	{
		std::printf("7J_INJECTION skipped=Debug iterator allocation bookkeeping unsupported\n");
	}
}

void StatusBarGate()
{
	const auto Before = Access::Counts();

	J_CHECK(TStatusBar::StaticClass().CanConstruct());
	StatusGateInitialLayout(TConstructionMode::Runtime());
	StatusGateInitialLayout(TConstructionMode::Design());
	StatusGateDiff(TConstructionMode::Runtime());
	StatusGateDiff(TConstructionMode::Design());

	StatusGateGeometry(TConstructionMode::Runtime());
	StatusGateGeometry(TConstructionMode::Design());
	StatusGateOwnedRelease(TConstructionMode::Runtime());
	StatusGateOwnedRelease(TConstructionMode::Design());
	StatusGateNotifications(TConstructionMode::Runtime());
	StatusGateNotifications(TConstructionMode::Design());
	StatusGateRetirement();
	StatusGateInjection();
	if (Failures)
		throw TScenarioFailure{};
	ToolbarActionGate();
	const auto After = Access::Counts();
	J_CHECK(After.StatusIconsCreated - Before.StatusIconsCreated == After.StatusIconsDestroyed - Before.StatusIconsDestroyed);
	std::printf("7J_RESOURCES icons_created=%llu icons_destroyed=%llu\n",
		static_cast<unsigned long long>(After.StatusIconsCreated - Before.StatusIconsCreated),
		static_cast<unsigned long long>(After.StatusIconsDestroyed - Before.StatusIconsDestroyed));
}

#undef J_CHECK
