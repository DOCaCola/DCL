template<class T>
concept TPublicContentColors = requires(T& C, const TColorValue& V) {
	C.GetBackgroundColor();
	C.GetTextColor();
	C.SetBackgroundColor(V);
	C.SetTextColor(V);
};
static_assert(TPublicContentColors<TForm> && TPublicContentColors<TPanel> && TPublicContentColors<TLabel>);
static_assert(TPublicContentColors<TListBox> && TPublicContentColors<TTreeView> && TPublicContentColors<TListView> &&
	TPublicContentColors<TComboBox> && TPublicContentColors<TPropertyGrid>);
static_assert(TPublicContentColors<DclExample::TMeter> && TPublicContentColors<TTextEdit>);
static_assert(!TPublicContentColors<TControl> && !TPublicContentColors<TCustomControl> && !TPublicContentColors<TButton> &&
	!TPublicContentColors<TToolBar> && !TPublicContentColors<TStatusBar> && !TPublicContentColors<TPageControl> && !TPublicContentColors<TTabSheet> &&
	!TPublicContentColors<TSplitter>);

class TContentColorProbe final : public TCustomControl
{
public:
	explicit TContentColorProbe(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}

	using TControl::GetBackgroundColor;
	using TControl::SetBackgroundColor;
	using TControl::BackgroundColor;
	using TControl::GetTextColor;
	using TControl::SetTextColor;
	using TControl::TextColor;
	COLORREF PaintedText = 0, PaintedBackground = 0;
	std::function<void(const TPresentationChange&)> Changed;

protected:
	std::optional<TContentColorDefaults> GetContentColorDefaults() const override
	{
		return TContentColorDefaults{};
	}

	std::optional<TThemeElement> GetThemeElement() const override
	{
		return TThemeElement{ L"REBAR", RP_SPLITTER };
	}

	int GetThemeState() const override
	{
		return SPLITS_NORMAL;
	}

	void Paint(HDC Dc, const RECT&) override
	{
		PaintedText = ::GetTextColor(Dc);
		PaintedBackground = GetBkColor(Dc);
	}

	void PresentationChanged(const TPresentationChange& Change) override
	{
		if (Changed)
			Changed(Change);
	}
};

class TColorNotificationPanel final : public TPanel
{
public:
	explicit TColorNotificationPanel(TConstructionKey Key)
		: TPanel(Key)
	{
	}

	std::function<void(const TPresentationChange&)> Changed;

protected:
	void PresentationChanged(const TPresentationChange& Change) override
	{
		if (Changed)
			Changed(Change);
	}
};

class TUncoloredContentProbe final : public TCustomControl
{
public:
	explicit TUncoloredContentProbe(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}

	void AttemptColor()
	{
		SetBackgroundColor(TRgbColor{ 1, 2, 3 });
	}
};

struct TContentColorFixtureTag
{
};

struct TNativeBrushLeaseActor
{
	TLabel* Target;
	bool Called = false;
	HBRUSH Entry = nullptr, Middle = nullptr;
	std::weak_ptr<const Detail::TNativeContentColors> EntryView, MiddleView;
	std::weak_ptr<const Detail::TNativeColorResource> EntryLease, MiddleLease;
	unsigned Consumers = 0;
	std::exception_ptr Error;
};

LRESULT CALLBACK ContentBrushLeaseProcedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
{
	auto& Actor = *reinterpret_cast<TNativeBrushLeaseActor*>(Data);
	if (Message != WM_CTLCOLORSTATIC || reinterpret_cast<HWND>(L) != Actor.Target->GetHandle() || Actor.Called)
		return DefSubclassProc(Window, Message, W, L);
	Actor.Called = true;
	try
	{
		Actor.Entry = reinterpret_cast<HBRUSH>(DefSubclassProc(Window, Message, W, L));
		Actor.EntryView = Detail::TNativeContentTestAccess::View(*Actor.Target);
		Actor.Consumers = Detail::TNativeContentTestAccess::ConsumerCount(*Actor.Target);
		Actor.EntryLease = Actor.EntryView.lock()->Background;
		Actor.Target->SetBackgroundColor(TRgbColor{ 73, 79, 83 });
		Actor.Middle = reinterpret_cast<HBRUSH>(DefSubclassProc(Window, Message, W, L));
		Actor.MiddleView = Detail::TNativeContentTestAccess::View(*Actor.Target);
		Actor.MiddleLease = Actor.MiddleView.lock()->Background;
		Actor.Target->SetBackgroundColor(TRgbColor{ 89, 97, 101 });
		LOGBRUSH Entry{}, Middle{};
		CHECK(GetObjectW(Actor.Entry, sizeof(Entry), &Entry) == sizeof(Entry));
		CHECK(GetObjectW(Actor.Middle, sizeof(Middle), &Middle) == sizeof(Middle));
		const auto Env = Detail::ReadNativeColorEnvironment();
		CHECK(Entry.lbColor == Detail::ProjectNativeColor(TRgbColor{ 61, 67, 71 }, TSystemColor::ControlFace, Env).Color);
		CHECK(Middle.lbColor == Detail::ProjectNativeColor(TRgbColor{ 73, 79, 83 }, TSystemColor::ControlFace, Env).Color);
		CHECK(Actor.Consumers > 0);
		CHECK(!Actor.EntryView.expired() && !Actor.MiddleView.expired());
		return reinterpret_cast<LRESULT>(Actor.Middle);
	}
	catch (...)
	{
		Actor.Error = std::current_exception();
		return 0;
	}
}

struct TContentDesignFixtureTag
{
};

void NativeContentDesignColors()
{
	using namespace Detail;
	TNativeFixtureLease<TContentDesignFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	const auto Before = NativeColorCounts();
	auto& A = Root.Create<TPanel>();
	A.Parent = &Root;
	A.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 100 });
	auto& B = Root.Create<TPanel>();
	B.Parent = &Root;
	B.SetGeometry(TChildGeometry{ { 220, 0 }, 200, 100 });
	A.BackgroundColor = TRgbColor{ 13, 23, 37 };
	B.BackgroundColor = TRgbColor{ 41, 61, 83 };
	auto& Label = A.Create<TLabel>();
	Label.Parent = &A;
	Label.SetGeometry(TChildGeometry{ { 0, 0 }, 140, 32 });
	Label.BackgroundColor = TParentColor{};
	auto& Meter = Root.Create<DclExample::TMeter>();
	Meter.Parent = &Root;
	Meter.SetGeometry(TChildGeometry{ { 0, 110 }, 180, 64 });
	Meter.BackgroundColor = TRgbColor{ 19, 31, 47 };
	Meter.TextColor = TRgbColor{ 71, 97, 127 };
	auto& Grid = Root.Create<TPropertyGrid>();
	Grid.Parent = &Root;
	Grid.SetGeometry(TChildGeometry{ { 220, 110 }, 240, 90 });
	Grid.SetPropertySort(TPropertySort::Unsorted);
	Grid.BackgroundColor = TRgbColor{ 29, 43, 67 };
	Grid.TextColor = TRgbColor{ 89, 113, 151 };
	RealizeHost(Root, TDesktopPolicy::Hidden);
	{
		const auto Environment = ReadNativeColorEnvironment();
		TImageBitmap Image(240, 100);
		NativeSendMessage(Meter.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
		CHECK(Image.Pixel(0, 0) == ProjectNativeColor(Meter.GetBackgroundColor(), TSystemColor::ControlFace, Environment).Color);
		CHECK(TNativeContentTestAccess::View(Meter)->ResolvedText == Meter.GetTextColor());
		NativeSendMessage(Grid.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
		CHECK(Image.Pixel(0, 0) == ProjectNativeColor(Grid.GetBackgroundColor(), TSystemColor::Window, Environment).Color);
		CHECK(TNativeContentTestAccess::View(Grid)->Defaults.Text == TSystemColor::WindowText);
		auto Design = MakeComponent<TForm>(TConstructionContext(Fixture.Ui(), TConstructionMode::Design()));
		Design->Visible = false;
		Design->SetGeometry(TFormGeometry{ { 0, 0 }, { 220, 140 } });
		Design->BackgroundColor = TRgbColor{ 31, 47, 73 };
		auto& Pane = Design->Create<TPanel>();
		Pane.Parent = Design.get();
		Pane.BackgroundColor = TParentColor{};
		auto& Text = Design->Create<TLabel>();
		Text.Parent = &Pane;
		Text.BackgroundColor = TParentColor{};
		Design->Realize();
		CHECK(TNativeContentTestAccess::View(Text)->ResolvedBackground == Design->GetBackgroundColor());
		const auto Font = Text.GetFont();
		const auto Geometry = Text.GetGeometry();
		const auto Epoch = TNativeContentTestAccess::View(Text)->Epoch;
		NativeSendMessage(Design->GetHandle(), WM_SYSCOLORCHANGE, 0, 0);
		CompleteThemeNotification(*Design);
		CompleteThemeNotification(Root);
		CHECK(TNativeContentTestAccess::View(Text)->Epoch > Epoch &&
			TNativeContentTestAccess::View(Text)->ResolvedBackground == Design->GetBackgroundColor());
		CHECK(Text.GetFont() == Font && Text.GetGeometry() == Geometry);
		Design->ReleaseHandle();
		auto& Surface = Root.Create<TDesignSurface>();
		Surface.Parent = &Root;
		Surface.SetGeometry(TChildGeometry{ { 0, 220 }, 300, 200 });
		Surface.Realize();
		Surface.Attach(*Design);
		Surface.RefreshView();
		Design->BackgroundColor = TRgbColor{ 53, 79, 109 };
		CHECK(TNativeContentTestAccess::View(Text)->ResolvedBackground == Design->GetBackgroundColor());
		const auto Generation = TNativeContentTestAccess::View(Text)->NativeGeneration;
		Surface.RefreshView();
		CHECK(Text.GetHandle() && TNativeContentTestAccess::View(Text)->NativeGeneration > Generation &&
			TNativeContentTestAccess::View(Text)->Window == Text.GetHandle() &&
			TNativeContentTestAccess::View(Text)->ResolvedBackground == Design->GetBackgroundColor());
		NativeSendMessage(Root.GetHandle(), WM_THEMECHANGED, 0, 0);
		CompleteThemeNotification(Root);
		CHECK(Text.GetFont() == Font && Text.GetGeometry() == Geometry);
		Surface.Detach();
		Design.reset();
	}
	{
		auto& Parent = Root.Create<TColorNotificationPanel>();
		Parent.Parent = &Root;
		Parent.SetGeometry(TChildGeometry{ { 450, 220 }, 180, 100 });
		auto& Child = Root.Create<TContentColorProbe>();
		Child.Parent = &Parent;
		Child.BackgroundColor = TParentColor{};
		Parent.Realize();
		const auto OriginalFont = Root.GetFont();
		unsigned ChildColors = 0, ChildFonts = 0;
		bool Nested = false;
		Child.Changed = [&](const TPresentationChange& C)
		{
			if (C.Flags == TPresentationChangeFlags::Colors)
				++ChildColors;
			if (C.Flags == TPresentationChangeFlags::Font)
				++ChildFonts;
		};
		Parent.Changed = [&](const TPresentationChange& C)
		{
			if (C.Flags == TPresentationChangeFlags::Colors && !Nested)
			{
				Nested = true;
				Root.SetFont(TExplicitFont{ L"Segoe UI", 640, 400, false, false, false });
			}
		};
		Parent.BackgroundColor = TRgbColor{ 61, 89, 127 };
		CHECK(Nested && ChildFonts == 1 && ChildColors == 0);
		Parent.Changed = {};
		Child.Changed = {};
		Root.SetFont(OriginalFont);
		Nested = false;
		ChildColors = 0;
		ChildFonts = 0;
		Child.Changed = [&](const TPresentationChange& C)
		{
			if (C.Flags == TPresentationChangeFlags::Colors)
				++ChildColors;
			if (C.Flags == TPresentationChangeFlags::Font)
				++ChildFonts;
		};
		Parent.Changed = [&](const TPresentationChange& C)
		{
			if (C.Flags == TPresentationChangeFlags::Font && !Nested)
			{
				Nested = true;
				Parent.BackgroundColor = TRgbColor{ 71, 103, 149 };
			}
		};
		Root.SetFont(TExplicitFont{ L"Segoe UI", 704, 400, false, false, false });
		CHECK(Nested && ChildColors == 1 && ChildFonts == 0);
		CHECK(TNativeContentTestAccess::View(Child)->ResolvedBackground == Parent.GetBackgroundColor());
		Parent.Changed = {};
		Child.Changed = {};
		Root.SetFont(OriginalFont);
		std::printf("NATIVE_CONTENT_NOTIFICATIONS color_to_font=1 font_to_color=1 obsolete_callbacks_stopped=1 newest_views_retained=1\n");
	}

	Root.ReleaseHandle();
	const auto After = NativeColorCounts();
	CHECK(After.Created - Before.Created == After.Destroyed - Before.Destroyed && !Fixture.App().GetLastException());
	std::printf("NATIVE_CONTENT_DESIGN standalone=1 hosted=1 refreshed=1 settings=1 meter=1 grid=1 requested_preserved=1 resources_balanced=1\n");
}

void NativeContentColors()
{
	using namespace Detail;
	TNativeFixtureLease<TContentColorFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	const auto Before = NativeColorCounts();
	const auto Environment = ReadNativeColorEnvironment();
	const auto Project = [&](const TColorValue& V, TSystemColor Role)
	{
		return ProjectNativeColor(V, Role, Environment).Color;
	};
	const auto View = [](const TWinControl& C)
	{
		return TNativeContentTestAccess::View(C);
	};
	Root.SetGeometry(TFormGeometry{ { 0, 0 }, { 700, 480 } });
	auto& A = Root.Create<TPanel>();
	A.Parent = &Root;
	A.SetGeometry(TChildGeometry{ { 0, 0 }, 160, 100 });
	auto& B = Root.Create<TPanel>();
	B.Parent = &Root;
	B.SetGeometry(TChildGeometry{ { 180, 0 }, 160, 100 });
	A.BackgroundColor = TRgbColor{ 11, 17, 23 };
	B.BackgroundColor = TRgbColor{ 29, 31, 37 };
	A.TextColor = TRgbColor{ 41, 43, 47 };
	B.TextColor = TRgbColor{ 53, 59, 61 };
	auto& Label = A.Create<TLabel>();
	Label.Parent = &B;
	Label.SetGeometry(TChildGeometry{ { 4, 4 }, 120, 32 });
	Label.BackgroundColor = TParentColor{};
	Label.TextColor = TParentColor{};
	auto& Edit = Root.Create<TTextEdit>();
	Edit.Parent = &Root;
	Edit.SetGeometry(TChildGeometry{ { 350, 260 }, 160, 26 });
	Edit.BackgroundColor = TRgbColor{ 37, 71, 109 };
	Edit.TextColor = TRgbColor{ 127, 149, 173 };
	auto& Tabs = Root.Create<TPageControl>();
	Tabs.Parent = &Root;
	Tabs.SetGeometry(TChildGeometry{ { 0, 130 }, 300, 140 });
	auto& Page = Tabs.AddPage(L"Uncolored parent");
	auto& Selection = Root.Create<TListBox>();
	Selection.Parent = &Root;
	Selection.SetGeometry(TChildGeometry{ { 350, 0 }, 140, 90 });
	Selection.SetItems(std::array<std::wstring_view, 2>{ L"first", L"second" });
	auto& Tree = Root.Create<TTreeView>();
	Tree.Parent = &Root;
	Tree.SetGeometry(TChildGeometry{ { 510, 0 }, 160, 100 });
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 350, 110 }, 300, 120 });
	auto& Combo = Root.Create<TComboBox>();
	Combo.Parent = &Root;
	Combo.SetStyle(TComboBoxStyle::DropDown);
	Combo.SetGeometry(TChildGeometry{ { 0, 300 }, 160, std::nullopt });
	Combo.SetItems(std::array<std::wstring_view, 2>{ L"one", L"two" });
	auto& ClosedCombo = Root.Create<TComboBox>();
	ClosedCombo.Parent = &Root;
	ClosedCombo.SetGeometry(TChildGeometry{ { 180, 300 }, 160, std::nullopt });
	auto& Probe = Root.Create<TContentColorProbe>();
	Probe.Parent = &B;
	Probe.SetGeometry(TChildGeometry{ { 4, 45 }, 100, 32 });
	auto& Unsupported = Root.Create<TUncoloredContentProbe>();
	Unsupported.Parent = &Root;
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Unsupported.AttemptColor();
		}));
	CHECK(Root.GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace });
	CHECK(Selection.GetBackgroundColor() == TColorValue{ TSystemColor::Window });
	CHECK(Tree.GetTextColor() == TColorValue{ TSystemColor::WindowText });
	CHECK(std::holds_alternative<TParentColor>(Label.GetBackgroundColor()));
	RealizeHost(Root, TDesktopPolicy::Hidden);
	{
		TImageBitmap Image(128, 40);
		const auto CheckBrush = [&](TWinControl& Parent, HWND Child, UINT Message, COLORREF Background, COLORREF Text)
		{
			const auto Brush = reinterpret_cast<HBRUSH>(
				NativeSendMessage(Parent.GetHandle(), Message, reinterpret_cast<WPARAM>(Image.Dc), reinterpret_cast<LPARAM>(Child)));
			LOGBRUSH Native{};
			CHECK(Brush && GetObjectW(Brush, sizeof(Native), &Native) == sizeof(Native));
			CHECK(Native.lbColor == Background && GetBkColor(Image.Dc) == Background && ::GetTextColor(Image.Dc) == Text);
		};
		CheckBrush(Root, Edit.GetHandle(), WM_CTLCOLOREDIT, Project(Edit.GetBackgroundColor(), TSystemColor::Window),
			Project(Edit.GetTextColor(), TSystemColor::WindowText));
		Edit.ReadOnly = true;
		CheckBrush(Root, Edit.GetHandle(), WM_CTLCOLORSTATIC, Project(Edit.GetBackgroundColor(), TSystemColor::Window),
			Project(Edit.GetTextColor(), TSystemColor::WindowText));
		Edit.Enabled = false;
		CheckBrush(Root, Edit.GetHandle(), WM_CTLCOLORSTATIC, Project(Edit.GetBackgroundColor(), TSystemColor::Window),
			Project(TSystemColor::GrayText, TSystemColor::GrayText));
		Edit.Enabled = true;
		std::puts("NATIVE_TEXT_COLOR ordinary=1 readonly=1 disabled=1 shared_consumer=1");
		Root.BackgroundColor = TRgbColor{ 7, 13, 19 };
		NativeSendMessage(Root.GetHandle(), WM_ERASEBKGND, reinterpret_cast<WPARAM>(Image.Dc), 0);
		CHECK(Image.Pixel(0, 0) == Project(Root.GetBackgroundColor(), TSystemColor::ControlFace));
		NativeSendMessage(A.GetHandle(), WM_ERASEBKGND, reinterpret_cast<WPARAM>(Image.Dc), 0);
		// The panel's bevel occupies its edge pixels; the interior shows the background.
		CHECK(Image.Pixel(8, 8) == Project(A.GetBackgroundColor(), TSystemColor::ControlFace));
		CHECK(View(Label)->ResolvedBackground == B.GetBackgroundColor() && View(Label)->ResolvedText == B.GetTextColor());
		CheckBrush(B, Label.GetHandle(), WM_CTLCOLORSTATIC, Project(B.GetBackgroundColor(), TSystemColor::ControlFace),
			Project(B.GetTextColor(), TSystemColor::ControlText));
		Label.Parent = &A;
		CHECK(View(Label)->ResolvedBackground == A.GetBackgroundColor());
		Label.Parent = &Page;
		CHECK(View(Label)->ResolvedBackground == TColorValue{ TSystemColor::ControlFace });
		CHECK(View(Label)->ResolvedText == TColorValue{ TSystemColor::ControlText });
		Label.Parent = &B;
		const auto CanonicalFont = Label.GetFont();
		const auto CanonicalGeometry = Label.GetGeometry();
		B.SetBackgroundColor(TRgbColor{ 103, 107, 109 });
		CHECK(View(Label)->ResolvedBackground == B.GetBackgroundColor());
		CHECK(Label.GetFont() == CanonicalFont && Label.GetGeometry() == CanonicalGeometry &&
			std::holds_alternative<TParentColor>(Label.GetBackgroundColor()));
		Label.SetBackgroundColor(TRgbColor{ 113, 127, 131 });
		auto Stale = TNativeContentTestAccess::Prepare(Label, false, TParentColor{});
		B.SetBackgroundColor(TRgbColor{ 137, 139, 149 });
		CHECK((!Stale->IsCurrent() && Label.GetBackgroundColor() == TColorValue{ TRgbColor{ 113, 127, 131 } }));
		Stale.reset();
		Selection.SetBackgroundColor(TRgbColor{ 151, 157, 163 });
		Selection.SetTextColor(TRgbColor{ 167, 173, 179 });
		CheckBrush(Root, Selection.GetHandle(), WM_CTLCOLORLISTBOX, Project(Selection.GetBackgroundColor(), TSystemColor::Window),
			Project(Selection.GetTextColor(), TSystemColor::WindowText));
		Selection.Parent = &Page;
		Selection.BackgroundColor = TParentColor{};
		CHECK(View(Selection)->ResolvedBackground == TColorValue{ TSystemColor::Window });
		Selection.Parent = &Root;
		CHECK(View(Selection)->ResolvedBackground == Root.GetBackgroundColor());
		Tree.SetBackgroundColor(TRgbColor{ 181, 191, 193 });
		Tree.SetTextColor(TRgbColor{ 197, 199, 211 });
		CHECK(static_cast<COLORREF>(NativeSendMessage(Tree.GetHandle(), TVM_GETBKCOLOR, 0, 0)) ==
			Project(Tree.GetBackgroundColor(), TSystemColor::Window));
		CHECK(static_cast<COLORREF>(NativeSendMessage(Tree.GetHandle(), TVM_GETTEXTCOLOR, 0, 0)) ==
			Project(Tree.GetTextColor(), TSystemColor::WindowText));
		List.SetBackgroundColor(TRgbColor{ 17, 37, 67 });
		List.SetTextColor(TRgbColor{ 83, 107, 137 });
		CHECK(static_cast<COLORREF>(NativeSendMessage(List.GetHandle(), LVM_GETBKCOLOR, 0, 0)) ==
			Project(List.GetBackgroundColor(), TSystemColor::Window));
		CHECK(static_cast<COLORREF>(NativeSendMessage(List.GetHandle(), LVM_GETTEXTBKCOLOR, 0, 0)) ==
			Project(List.GetBackgroundColor(), TSystemColor::Window));
		CHECK(static_cast<COLORREF>(NativeSendMessage(List.GetHandle(), LVM_GETTEXTCOLOR, 0, 0)) ==
			Project(List.GetTextColor(), TSystemColor::WindowText));
		for (auto* C : std::array{ &Combo, &ClosedCombo })
		{
			C->BackgroundColor = TRgbColor{ 19, 41, 71 };
			C->TextColor = TRgbColor{ 89, 113, 149 };
			COMBOBOXINFO Info{ sizeof(Info) };
			CHECK(GetComboBoxInfo(C->GetHandle(), &Info));
			CheckBrush(Root, Info.hwndList, WM_CTLCOLORLISTBOX, Project(C->GetBackgroundColor(), TSystemColor::Window),
				Project(C->GetTextColor(), TSystemColor::WindowText));
			if (C->GetStyle() == TComboBoxStyle::DropDown)
				CheckBrush(*C, Info.hwndItem, WM_CTLCOLOREDIT, Project(C->GetBackgroundColor(), TSystemColor::Window),
					Project(C->GetTextColor(), TSystemColor::WindowText));
		}
		Label.SetEnabled(false);
		CheckBrush(B, Label.GetHandle(), WM_CTLCOLORSTATIC, Project(Label.GetBackgroundColor(), TSystemColor::ControlFace),
			Project(TSystemColor::GrayText, TSystemColor::GrayText));
		Label.SetEnabled(true);
		Probe.SetBackgroundColor(TRgbColor{ 23, 47, 79 });
		Probe.SetTextColor(TRgbColor{ 97, 127, 157 });
		const auto OldText = ::GetTextColor(Image.Dc), OldBackground = GetBkColor(Image.Dc);
		NativeSendMessage(Probe.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
		CHECK(Probe.PaintedText == Project(Probe.GetTextColor(), TSystemColor::ControlText) &&
			Probe.PaintedBackground == Project(Probe.GetBackgroundColor(), TSystemColor::ControlFace));
		CHECK(Image.Pixel(0, 0) == Project(Probe.GetBackgroundColor(), TSystemColor::ControlFace));
		CHECK(::GetTextColor(Image.Dc) == OldText && GetBkColor(Image.Dc) == OldBackground);
		CHECK(!TNativeThemeTestAccess::View(Probe)->UseTheme);
		const auto Face = GetSysColor(COLOR_BTNFACE);
		Probe.BackgroundColor = TRgbColor{ GetRValue(Face), GetGValue(Face), GetBValue(Face) };
		CHECK(!TNativeThemeTestAccess::View(Probe)->UseTheme);
		Probe.BackgroundColor = TSystemColor::ControlFace;
		CHECK(TNativeThemeTestAccess::View(Probe)->UseTheme);
		Probe.BackgroundColor = TParentColor{};
		CHECK(!TNativeThemeTestAccess::View(Probe)->UseTheme);
		B.BackgroundColor = TSystemColor::ControlFace;
		CHECK(TNativeThemeTestAccess::View(Probe)->UseTheme);
		const auto Authored = Probe.GetBackgroundColor();
		auto HighContrast = Environment;
		HighContrast.HighContrast = true;
		CHECK(ProjectNativeColor(View(Probe)->ResolvedBackground, TSystemColor::ControlFace, HighContrast).Color ==
			HighContrast.Colors[static_cast<unsigned>(TSystemColor::ControlFace)]);
		CHECK(Probe.GetBackgroundColor() == Authored);
	}
	Label.SetBackgroundColor(TRgbColor{ 61, 67, 71 });
	const auto EntryBrush = View(Label)->Background->GetHandle();
	TNativeBrushLeaseActor Actor{ &Label };
	constexpr UINT_PTR Observer = 0xDC7C;
	CHECK(SetWindowSubclass(B.GetHandle(), ContentBrushLeaseProcedure, Observer, reinterpret_cast<DWORD_PTR>(&Actor)));
	{
		TImageBitmap Image(128, 40);
		NativeSendMessage(Label.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	}
	CHECK(RemoveWindowSubclass(B.GetHandle(), ContentBrushLeaseProcedure, Observer));
	if (Actor.Error)
		std::rethrow_exception(Actor.Error);
	CHECK(Actor.Called && Actor.Entry == EntryBrush && Actor.Consumers > 0);
	// GDI can cache and reuse a deleted solid brush. Check the actual resource leases, not stale handle values.
	CHECK(Actor.EntryView.expired() && Actor.MiddleView.expired());
	if (!Environment.HighContrast)
		CHECK(Actor.EntryLease.expired() && Actor.MiddleLease.expired());
	CHECK(TNativeContentTestAccess::ConsumerCount(Root) == 0);
	std::printf("NATIVE_CONTENT_COLOR_LEASE actual_native_paint=1 initial_and_later_generations=1 views_retired_after_return=1\n");
	Root.ReleaseHandle();
	Root.BackgroundColor = TSystemColor::ControlFace;
	Root.BackgroundColor = TSystemColor::ControlFace;
	const auto After = NativeColorCounts();
	CHECK(After.Created - Before.Created == After.Destroyed - Before.Destroyed);
	CHECK(!Fixture.App().GetLastException());
	std::printf(
		"NATIVE_CONTENT_COLORS public_surface=1 default_tokens=1 visual_parent=1 unsupported_boundary=1 reparent=1 stale_preparation=1 native_families=7 combo_edit_list=1 theme_token_precedence=1 hdc_restore=1 disabled_semantics=1 private_high_contrast_operand=1 canonical_preserved=1 balanced=1\n");
}
