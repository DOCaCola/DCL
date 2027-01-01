void NativeChildBackgrounds()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Panel = Root.Create<TPanel>();
	Panel.Parent = &Root;
	Panel.SetGeometry(TChildGeometry{ { 8, 8 }, 320, 180 });
	Panel.SetBevelOuter(TPanelBevel::None);
	Panel.BackgroundColor = TSystemColor::Window;
	auto& Tabs = Root.Create<TTabControl>();
	Tabs.Parent = &Panel;
	Tabs.SetGeometry(TChildGeometry{ { 5, 5 }, 260, 72 });
	Tabs.SetTabs(TStringList(std::array<std::wstring_view, 1>{ L"One" }));
	auto& Link = Root.Create<TLinkLabel>();
	Link.Parent = &Panel;
	Link.SetGeometry(TChildGeometry{ { 5, 85 }, 180, 24 });
	auto& Check = Root.Create<TCheckBox>();
	Check.Parent = &Panel;
	Check.SetGeometry(TChildGeometry{ { 5, 120 }, 180, 24 });
	auto& Track = Root.Create<TTrackBar>();
	Track.Parent = &Panel;
	Track.SetGeometry(TChildGeometry{ { 5, 147 }, 180, 28 });
	auto& Group = Root.Create<TGroupBox>();
	Group.Parent = &Root;
	Group.Caption = L"Options";
	auto& GroupCheck = Root.Create<TCheckBox>();
	GroupCheck.Parent = &Group;
	GroupCheck.SetGeometry(TChildGeometry{ { 8, 24 }, 120, 22 });
	auto& GroupLabel = Root.Create<TLabel>();
	GroupLabel.Parent = &Group;
	GroupLabel.SetGeometry(TChildGeometry{ { 8, 50 }, 120, 22 });
	Root.Realize();
	CHECK(!IsWindowVisible(Root.GetHandle()));

	const auto BackgroundPixel = [](const TWinControl& Control, int Y)
	{
		RECT Client{};
		CHECK(GetClientRect(Control.GetHandle(), &Client));
		TImageBitmap Image(Client.right, Client.bottom);
		std::fill_n(Image.Pixels, static_cast<std::size_t>(Client.right) * Client.bottom, 0x213447u);
		NativeSendMessage(Control.GetHandle(), WM_PRINT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		return GetPixel(Image.Dc, Client.right - 4, Y);
	};
	const auto Environment = Detail::ReadNativeColorEnvironment();
	const auto Color = [&](TSystemColor Token)
	{
		return Detail::ProjectNativeColor(Token, TSystemColor::ControlFace, Environment).Color;
	};
	const auto Window = Color(TSystemColor::Window);
	const auto CheckGroup = [&](COLORREF Expected)
	{
		CHECK(BackgroundPixel(Group, 40) == Expected);
		CHECK(BackgroundPixel(GroupCheck, 10) == Expected);
		CHECK(BackgroundPixel(GroupLabel, 10) == Expected);
	};
	CheckGroup(Color(TSystemColor::ControlFace));
	Group.BackgroundColor = TSystemColor::Highlight;
	CheckGroup(Color(TSystemColor::Highlight));
	Group.Parent = &Panel;
	Group.BackgroundColor = TParentColor{};
	CheckGroup(Window);
	RECT Tab{};
	CHECK(TabCtrl_GetItemRect(Tabs.GetHandle(), 0, &Tab));
	CHECK(BackgroundPixel(Tabs, (Tab.top + Tab.bottom) / 2) == Window);
	CHECK(BackgroundPixel(Link, 6) == Window);
	CHECK(BackgroundPixel(Check, 6) == Window);
	Track.BackgroundColor = TParentColor{};
	CHECK(BackgroundPixel(Track, 6) == Window);
	Panel.BackgroundColor = TSystemColor::Highlight;
	CHECK(BackgroundPixel(Link, 6) == Color(TSystemColor::Highlight));
	Link.BackgroundColor = TSystemColor::Window;
	CHECK(BackgroundPixel(Link, 6) == Window);
}

void LinkLabel()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Label = Root.Create<TLinkLabel>();
	Label.Parent = &Root;
	Label.Caption = L"Read <a href=\"https://example.com/\">the guide</a> or <a id=\"help\" "
					L"href=\"about:blank\">get help</a>.";
	std::vector<std::pair<std::wstring, TSysLinkType>> Calls;
	Label.GetOnLinkClick().BindRuntime(Root,
		[&](TComponent&, const std::wstring& Text, TSysLinkType Type)
		{
			Calls.emplace_back(Text, Type);
		});
	Root.Realize();
	CHECK(!IsWindowVisible(Root.GetHandle()));
	const auto Activate = [&](UINT Code, int Index)
	{
		NMLINK Notification{};
		Notification.hdr = { Label.GetHandle(), static_cast<UINT_PTR>(GetDlgCtrlID(Label.GetHandle())), Code };
		Notification.item.iLink = Index;
		NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Notification.hdr.idFrom, reinterpret_cast<LPARAM>(&Notification));
	};
	Activate(NM_CLICK, 0);
	Activate(NM_RETURN, 1);
	const auto Peer = Detail::TAccessibilityAccess::Create(Label);
	const auto Links = Peer->Children(0);
	CHECK(Links.size() == 2);
	CHECK(Peer->Read(0).Name == L"Read the guide or get help.");
	if (Links.size() == 2)
	{
		const auto First = Peer->Read(Links.front().Part);
		CHECK(First.Role == TAccessibleRole::Link && First.Name == L"the guide");
		CHECK(First.Patterns.Contains(TAccessiblePattern::Invoke));
		CHECK(Peer->Read(Links.back().Part).Name == L"get help");
		Peer->Execute({ Links.back().Part, TAccessibleOperation::Invoke });
		Label.Caption = L"<a id=\"new\">New link</a>";
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				Peer->Read(Links.front().Part);
			}));
		CHECK(Peer->Children(0).size() == 1);
	}
	const std::vector<std::pair<std::wstring, TSysLinkType>> Expected{ { L"https://example.com/", TSysLinkType::URL }, { L"help", TSysLinkType::ID },
		{ L"help", TSysLinkType::ID } };
	CHECK(Calls == Expected);
}

void RichEditLineReads()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Edit = Root.Create<TRichEdit>();
	Root.Name = "Document";
	Edit.Name = "Editor";
	Edit.Parent = &Root;
	Edit.WordWrap = false;
	const std::wstring Text(66000, L'x');
	Edit.Lines = TStringList(std::array<std::wstring_view, 1>{ Text });
	Root.Realize();
	const auto W = Edit.GetHandle();
	int Reads = 0;
	const auto Count = +[](HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR, DWORD_PTR Data) -> LRESULT
	{
		if (Message == EM_GETTEXTEX || Message == WM_GETTEXT)
			++*reinterpret_cast<int*>(Data);
		return DefSubclassProc(Window, Message, WParam, LParam);
	};
	int Changes = 0;
	bool Read = false;
	std::wstring Last;
	Edit.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
			if (Read)
				Last = Edit.GetLines().GetItem(0);
		});
	Edit.SetSelection({ Text.size(), Text.size() });
	CHECK(SetWindowSubclass(W, Count, 1, reinterpret_cast<DWORD_PTR>(&Reads)));
	NativeSendMessage(W, WM_CHAR, L'a', 1);
	CHECK(Reads == 0 && Changes == 1);
	const auto& Lines = Edit.GetLines();
	CHECK(Lines.GetItem(0) == Text + L"a" && Reads == 1);
	CHECK(&Edit.GetLines() == &Lines && Reads == 1);
	Read = true;
	NativeSendMessage(W, EM_STOPGROUPTYPING, 0, 0);
	NativeSendMessage(W, WM_CHAR, L'b', 1);
	CHECK(Last == Text + L"ab" && Changes == 2 && Reads == 2);
	NativeSendMessage(W, WM_UNDO, 0, 0);
	CHECK(Last == Text + L"a" && Changes == 3 && Reads == 3);
	Edit.SetLines(Edit.GetLines());
	CHECK(Changes == 3 && Reads == 3);
	Read = false;
	NativeSendMessage(W, WM_CHAR, L'c', 1);
	NativeSendMessage(W, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"d"));
	CHECK(Changes == 5 && Reads == 3);
	CHECK(RemoveWindowSubclass(W, Count, 1));
	const auto Current = Text + L"acd";
	SetWindowTextW(W, Current.c_str());
	CHECK(Changes == 5);
	Edit.SetSelection({ Current.size(), Current.size() });
	NativeSendMessage(W, WM_CHAR, L'e', 1);
	Edit.ReleaseHandle();
	Edit.Realize();
	CHECK(Edit.GetLines().GetItem(0) == Text + L"acde");
	Edit.GetOnChange().Clear();
	Edit.SetSelection({ 0, 1 });
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'z', 1);
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'y', 1);
	auto Loaded = LoadForm(Lease.Ui(), CaptureForm(Root).GetDocument());
	const auto& Copy = static_cast<TRichEdit&>(*Loaded.GetRoot().FindComponent("Editor"));
	CHECK(Copy.GetLines().GetItem(0).starts_with(L"zyx"));
}

void RichEditLinkColor(TApplication& App, TRichEdit& Edit, std::size_t Start)
{
	const auto OriginalMode = App.GetColorMode();
	const auto HasLinkInk = [&]
	{
		const auto Window = Edit.GetHandle();
		RECT Client{};
		GetClientRect(Window, &Client);
		TPaintedMemoryDc Memory(Client.right, Client.bottom);
		Memory.Fill(SystemColor(COLOR_WINDOW));
		NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Get()), PRF_CLIENT | PRF_ERASEBKGND);
		POINTL First{}, Last{};
		NativeSendMessage(Window, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&First), static_cast<LPARAM>(Start));
		NativeSendMessage(Window, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&Last), static_cast<LPARAM>(Start + 8));
		const auto Link = SystemColor(COLOR_HOTLIGHT);
		for (int Y = First.y; Y < Client.bottom; ++Y)
		{
			for (int X = First.x; X < Last.x; ++X)
				if (Memory.Pixel(X, Y) == Link)
					return true;
		}
		return false;
	};
	for (bool Plain : { true, false })
	{
		Edit.PlainText = Plain;
		Edit.SetSelection({ 0, 0 });
		App.SetColorMode(TColorMode::Dark);
		if (App.IsDarkModeEnabled())
		{
			CHECK(HasLinkInk());
			const auto Window = Edit.GetHandle();
			const auto Before = Edit.GetLines();
			NativeSendMessage(Window, EM_EMPTYUNDOBUFFER, 0, 0);
			NativeSendMessage(Window, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"!"));
			NativeSendMessage(Window, EM_SETMODIFY, FALSE, 0);
			Edit.SetSelection({ 1, 3 });
			Edit.DetectUrls = false;
			CHECK((Edit.GetSelection() == TTextSelection{ 1, 3 }));
			CHECK(!HasLinkInk());
			CHECK(Edit.GetHandle() == Window && !NativeSendMessage(Window, EM_GETMODIFY, 0, 0) && NativeSendMessage(Window, EM_CANUNDO, 0, 0));
			CHECK(NativeSendMessage(Window, EM_UNDO, 0, 0) && Edit.GetLines() == Before);
			Edit.DetectUrls = true;
			CHECK(HasLinkInk());
			Edit.RecreateHandle();
			CHECK(HasLinkInk());
		}
		App.SetColorMode(TColorMode::Light);
		CHECK(HasLinkInk());
	}
	App.SetColorMode(OriginalMode);
}

void RichEditLinks()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Document";
	auto& Edit = Form.Create<TRichEdit>();
	Edit.Name = "Editor";
	Edit.Parent = &Form;
	Edit.SetGeometry(TChildGeometry{ { 0, 0 }, 410, 78 });
	const std::wstring Prefix = L"\U0001F4D6 Read ";
	const std::wstring Address = L"https://example.org/guide";
	const auto Line = Prefix + Address + L" more";
	Edit.Lines = TStringList(std::array<std::wstring_view, 1>{ Line });
	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	CHECK(!Edit.DetectUrls && Save().find("DetectUrls") == std::string::npos);
	Form.Realize();
	std::vector<TRichEditLink> Clicks;
	Edit.GetOnLinkClick().BindRuntime(Form,
		[&](TComponent& Sender, const TRichEditLink& Link)
		{
			CHECK(&Sender == &Edit);
			Clicks.push_back(Link);
		});
	const auto Click = [&](std::size_t Index, bool Right = false)
	{
		POINTL Point{};
		const auto Window = Edit.GetHandle();
		NativeSendMessage(Window, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&Point), static_cast<LPARAM>(Index));
		const auto Position = MAKELPARAM(Point.x + 1, Point.y + 3);
		NativeSendMessage(Window, WM_MOUSEMOVE, 0, Position);
		NativeSendMessage(Window, Right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, Right ? MK_RBUTTON : MK_LBUTTON, Position);
		NativeSendMessage(Window, Right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, Position);
	};
	Click(Prefix.size() + 2);
	CHECK(Clicks.empty());
	Edit.DetectUrls = true;
	CHECK(NativeSendMessage(Edit.GetHandle(), EM_GETAUTOURLDETECT, 0, 0) != 0);
	Click(Prefix.size() + 2);
	CHECK(Clicks.size() == 1 && Clicks.front().Text == Address);
	Clicks.clear();
	Edit.SetSelection({ 0, 0 });
	NativeSendMessage(Edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"See "));
	const auto Start = 4 + Prefix.size();
	Click(Start + 2);
	CHECK(Clicks.size() == 1 && Clicks.front().Text == Address && Clicks.front().Button == TMouseButton::Left &&
		(Clicks.front().Range == TTextSelection{ Start, Start + Address.size() }));
	Edit.RecreateHandle();
	CHECK(NativeSendMessage(Edit.GetHandle(), EM_GETAUTOURLDETECT, 0, 0) != 0);
	Click(Start + 2, true);
	CHECK(Clicks.size() == 2 && Clicks.back().Text == Address && Clicks.back().Button == TMouseButton::Right);
	Edit.DetectUrls = false;
	Click(Start + 2);
	CHECK(Clicks.size() == 2);
	Edit.GetOnLinkClick().Clear();
	Edit.DetectUrls = true;
	auto Loaded = LoadForm(Lease.Ui(), Save());
	CHECK(GetFormComponent<TRichEdit>(Loaded.GetRoot(), "Editor").Get()->DetectUrls);
	RichEditLinkColor(Lease.App(), Edit, Start);
}

void RichEdit()
{
	RichEditLinks();
	RichEditLineReads();
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Edit = Root.Create<TRichEdit>();
	Edit.Parent = &Root;
	const TStringList Lines(std::array<std::wstring_view, 3>{ L"{\\rtf1 literal}", L"\u03a9", L"" });
	Edit.Lines = Lines;
	Root.Realize();
	const auto Window = Edit.GetHandle();
	wchar_t Class[64]{};
	GetClassNameW(Window, Class, 64);
	CHECK(!IsWindowVisible(Root.GetHandle()) && std::wstring_view(Class) == MSFTEDIT_CLASS);
	int Changes{};
	int Selections{};
	Edit.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	Edit.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Selections;
		});
	Edit.SetSelection({ 1, 4 });
	Edit.PlainText = true;
	CHECK((NativeSendMessage(Window, EM_GETTEXTMODE, 0, 0) & TM_PLAINTEXT) != 0);
	CHECK((Edit.GetSelection() == TTextSelection{ 1, 4 }));
	Edit.PlainText = false;
	CHECK((NativeSendMessage(Window, EM_GETTEXTMODE, 0, 0) & TM_RICHTEXT) != 0);
	wchar_t Copy[64]{};
	GETTEXTEX Request{ sizeof(Copy), GT_DEFAULT, 1200 };
	NativeSendMessage(Window, EM_GETTEXTEX, reinterpret_cast<WPARAM>(&Request), reinterpret_cast<LPARAM>(Copy));
	CHECK(std::wstring_view(Copy) == L"{\\rtf1 literal}\r\u03a9\r");
	const std::wstring Paragraph(250, L'w');
	Edit.Lines = TStringList(std::array<std::wstring_view, 1>{ Paragraph });
	CHECK(NativeSendMessage(Window, EM_GETLINECOUNT, 0, 0) > 1);
	Edit.WordWrap = false;
	Edit.ScrollBars = TScrollBars::Both;
	CHECK(NativeSendMessage(Window, EM_GETLINECOUNT, 0, 0) == 1 && (GetWindowLongW(Window, GWL_STYLE) & WS_HSCROLL));
	Edit.MaxLength = 5;
	CHECK(NativeSendMessage(Window, EM_GETLIMITTEXT, 0, 0) == 5);
	Edit.Lines = TStringList(std::array<std::wstring_view, 1>{ L"text" });
	Edit.SetSelection({ 4, 4 });
	NativeSendMessage(Window, WM_CHAR, L'!', 1);
	NativeSendMessage(Window, WM_CHAR, L'?', 1);
	CHECK(Edit.GetLines().GetItem(0) == L"text!" && Changes == 3 && Selections > 0);
	Edit.SetSelection({ 0, 1 });
	Edit.ReadOnly = true;
	// Verify native protection without typing into a read-only control, which sounds the Windows alert.
	CHECK(NativeSendMessage(Window, EM_GETOPTIONS, 0, 0) & ECO_READONLY);
	const auto Peer = Detail::TAccessibilityAccess::Create(Edit);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Peer->Execute({ 0, TAccessibleOperation::SetValue, std::wstring(L"x") });
		}));
	const auto Value = Peer->Read(0);
	CHECK(Value.ReadOnly && Value.Value == L"text!" && Value.Patterns.Contains(TAccessiblePattern::Value));

	Edit.ReadOnly = false;
	CHECK(!(NativeSendMessage(Window, EM_GETOPTIONS, 0, 0) & ECO_READONLY));
	Edit.MaxLength = 0;
	std::istringstream Rtf(R"({\rtf1\ansi\b Example\b0  text})");
	Edit.LoadFromStream(Rtf);
	CHECK(Edit.GetLines().GetItem(0) == L"Example text");
	CHECK(Edit.FindText(L"text", 0, 12) == 8);
	Edit.SetSelection({ 0, 7 });
	CHECK(Edit.GetSelAttributes().dwEffects & CFE_BOLD);
	PARAFORMAT2 Format{ sizeof(Format) };
	Format.dwMask = PFM_ALIGNMENT;
	Format.wAlignment = PFA_RIGHT;
	Edit.Paragraph = Format;
	std::ostringstream Saved;
	Edit.SaveToStream(Saved);
	CHECK(Saved.str().starts_with(R"({\rtf)"));
	CHECK(Edit.GetParagraph().wAlignment == PFA_RIGHT);
	Edit.ReleaseHandle();
	Edit.Realize();
	CHECK(Edit.GetSelAttributes().dwEffects & CFE_BOLD);
	Edit.PlainText = true;
	const auto File = std::filesystem::absolute(std::filesystem::path(DCL_TEST_WORK_ROOT) / "rich-edit.txt");
	Edit.SaveToFile(File);
	Edit.Lines = {};
	Edit.LoadFromFile(File);
	CHECK(Edit.GetLines().GetItem(0) == L"Example text");
	std::filesystem::remove(File);
	TPrinter Device;
	const auto Printers = Device.GetPrinters();
	auto Values = Printers.GetValues();
	const auto Pdf = std::ranges::find(Values, L"Microsoft Print to PDF");
	if (Pdf != Values.end())
	{
		std::puts("Printing the rich edit to a PDF file.");
		Device.PrinterIndex = static_cast<int>(Pdf - Values.begin());
		const auto Output = File.parent_path() / "rich-edit.pdf";
		std::filesystem::remove(Output);
		Edit.Print(L"Rich edit", Device, Output);
		CHECK(Device.PageWidth > 0 && Device.PageHeight > 0 && !Device.GetPrinting());
		CHECK(std::filesystem::file_size(Output) > 0);
		std::filesystem::remove(Output);
	}
}
