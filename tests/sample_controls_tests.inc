void SampleControls(const std::filesystem::path& Root)
{
	namespace fs = std::filesystem;
	const auto Original = fs::current_path();
	fs::create_directories(Root / L"branch" / L"leaf");
	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "Samples";
	auto& Grid = F.Create<TColorGrid>();
	Grid.Name = "Colors";
	Grid.Parent = &F;
	auto& Edit = F.Create<TNumericUpDown>();
	Edit.Name = "Quantity";
	Edit.Parent = &F;
	Edit.Minimum = -20;
	Edit.Value = -15;
	CHECK(Edit.Value == -15);
	Edit.SetRange(0, 10, 0);
	Edit.Increment = 3;
	Edit.ReadOnly = true;
	auto& Spin = F.Create<TSpinButton>();
	Spin.Name = "Stepper";
	Spin.Parent = &F;
	Spin.FocusControl = TComponentRef<TWinControl>(Edit);
	auto& Calendar = F.Create<TCalendar>();
	Calendar.Name = "Month";
	Calendar.Parent = &F;
	Calendar.CalendarDate = TCivilDate(2024, 1, 31);
	Calendar.NextMonth();
	CHECK(Calendar.Day == 29 && Calendar.Month == 2);
	auto& Tree = F.Create<TDirectoryOutline>();
	Tree.Name = "Folders";
	Tree.Parent = &F;
	Tree.Directory = Root;
	auto& Header = F.Create<THeader>();
	Header.Name = "Columns";
	Header.Parent = &F;
	Header.Sections = TStringList(std::array<std::wstring_view, 2>{ L"Name", L"Size" });
	auto& Player = F.Create<TMediaPlayer>();
	Player.Name = "Player";
	Player.Parent = &F;
	auto& Activity = F.Create<TActivityIndicator>();
	Activity.Name = "Busy";
	Activity.Parent = &F;
	F.Realize();
	auto Editor = FindWindowExW(Edit.GetHandle(), nullptr, L"Edit", nullptr);
	CHECK(Editor && (GetWindowLongPtrW(Editor, GWL_STYLE) & ES_READONLY));
	NativeSendMessage(Editor, WM_KEYDOWN, VK_UP, 1);
	CHECK(Edit.Value == 3);
	int Clicks = 0;
	Spin.GetOnDownClick().BindRuntime(F,
		[&](TComponent&)
		{
			++Clicks;
		});
	NativeSendMessage(Spin.GetHandle(), WM_KEYDOWN, VK_DOWN, 1);
	CHECK(Clicks == 1);
	Spin.GetOnDownClick().Clear();
	int Changed = 0;
	Grid.GetOnChange().BindRuntime(F,
		[&](TComponent&)
		{
			++Changed;
		});
	Grid.ForegroundEnabled = false;
	Grid.ClickEnablesColor = true;
	NativeSendMessage(Grid.GetHandle(), WM_KEYDOWN, VK_END, 1);
	NativeSendMessage(Grid.GetHandle(), WM_KEYDOWN, 'F', 1);
	CHECK(Grid.ForegroundEnabled && Grid.ForegroundIndex == 15 && Changed >= 1);
	Grid.GetOnChange().Clear();
	auto GridPeer = Detail::TAccessibilityAccess::Create(Grid);
	const auto Cells = GridPeer->Children(0);
	CHECK(GridPeer->Read(0).Role == TAccessibleRole::Table && Cells.size() == 16);
	const auto White = GridPeer->Read(Cells[15].Part);
	CHECK(White.Name == L"White" && White.Selected);
	GridPeer->Execute({ Cells[0].Part, TAccessibleOperation::Select });
	CHECK(Grid.ForegroundIndex == 0);
	auto SpinPeer = Detail::TAccessibilityAccess::Create(Spin);
	const auto Halves = SpinPeer->Children(0);
	CHECK(SpinPeer->Read(0).Role == TAccessibleRole::Spinner && Halves.size() == 2);
	CHECK(SpinPeer->Read(Halves[0].Part).Name == L"Up");
	int Ups = 0;
	Spin.GetOnUpClick().BindRuntime(F,
		[&](TComponent&)
		{
			++Ups;
		});
	SpinPeer->Execute({ Halves[0].Part, TAccessibleOperation::Invoke });
	CHECK(Ups == 1);
	Spin.GetOnUpClick().Clear();
	auto HeaderPeer = Detail::TAccessibilityAccess::Create(Header);
	const auto Sections = HeaderPeer->Children(0);
	CHECK(HeaderPeer->Read(0).Role == TAccessibleRole::Header && Sections.size() == 2);
	CHECK(HeaderPeer->Read(Sections[1].Part).Name == L"Size");
	auto PlayerPeer = Detail::TAccessibilityAccess::Create(Player);
	const auto Buttons = PlayerPeer->Children(0);
	CHECK(PlayerPeer->Read(0).Role == TAccessibleRole::ToolBar && Buttons.size() == 9);
	CHECK(PlayerPeer->Read(Buttons[0].Part).Name == L"Play");
	CHECK(Detail::TAccessibilityAccess::Create(Activity)->Read(0).Role == TAccessibleRole::ProgressBar);
	Calendar.StartOfWeek = TCalendarWeekStart::Monday;
	Calendar.ReadOnly = true;
	NativeSendMessage(Calendar.GetHandle(), WM_KEYDOWN, VK_LEFT, 1);
	CHECK(Calendar.Day == 29);
	Calendar.ReadOnly = false;
	NativeSendMessage(Calendar.GetHandle(), WM_KEYDOWN, VK_LEFT, 1);
	CHECK(Calendar.Day == 28);
	int Branch = -1;
	for (int I = 0; I < Tree.GetItemCount(); ++I)
		if (Tree.GetNode(I).Text == L"branch")
			Branch = I;
	CHECK(Branch >= 0);
	Tree.SetExpanded(Branch, true);
	CHECK(Tree.GetNode(Branch + 1).Text == L"leaf");
	Tree.SetSelectedIndex(Branch + 1);
	CHECK(Tree.Directory == Root / L"branch" / L"leaf" && fs::current_path() == Original);
	const auto Document = CaptureForm(F).GetDocument();
	auto Loaded = LoadForm(Lease.Ui(), WriteForm(Document, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Document);
}
