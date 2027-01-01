// The search box's button lies in its edit window's frame, right of the text.
POINT SearchButtonPoint(HWND Editor)
{
	RECT Window{};
	GetWindowRect(Editor, &Window);
	RECT Client{};
	GetClientRect(Editor, &Client);
	POINT Edge{ Client.right, Client.bottom / 2 };
	ClientToScreen(Editor, &Edge);
	return POINT{ Edge.x + (Window.right - Edge.x) / 2, Edge.y };
}

void PressSearchButton(HWND Editor)
{
	const auto Point = SearchButtonPoint(Editor);
	CHECK(NativeSendMessage(Editor, WM_NCHITTEST, 0, MAKELPARAM(Point.x, Point.y)) == HTBORDER);
	NativeSendMessage(Editor, WM_NCLBUTTONDOWN, HTBORDER, MAKELPARAM(Point.x, Point.y));
	POINT Client = Point;
	ScreenToClient(Editor, &Client);
	NativeSendMessage(Editor, WM_LBUTTONUP, 0, MAKELPARAM(Client.x, Client.y));
}

namespace
{
	void CheckSearchClearButton(TApplication& App, TForm& Form, TSearchBox& Search, TTextEdit& Other)
	{
		using Microsoft::WRL::ComPtr;
		const HWND Editor = GetDlgItem(Search.GetHandle(), 1);
		const auto OriginalMode = App.GetColorMode();
		SetActiveWindow(Form.GetHandle());
		CHECK(!Search.GetClearButton());
		Search.SetClearButton(true);
		int Changes = 0;
		Search.GetOnChange().BindRuntime(Form,
			[&](TComponent&)
			{
				++Changes;
			});
		ComPtr<IRawElementProviderFragment> Root, Child;
		CHECK(NativeAccessibleRaw(Search).As(&Root) == S_OK);
		CHECK(Root->Navigate(NavigateDirection_FirstChild, &Child) == S_OK && Child);
		if (!Child)
			throw TScenarioFailure{};
		ComPtr<IRawElementProviderSimple> Button;
		CHECK(Child.As(&Button) == S_OK);
		auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Button.Get(), UIA_InvokePatternId);
		const auto Name = [&](PROPERTYID Property)
		{
			VARIANT V{};
			CHECK(Button->GetPropertyValue(Property, &V) == S_OK && V.vt == VT_BSTR);
			std::wstring Text = V.vt == VT_BSTR ? V.bstrVal : L"";
			VariantClear(&V);
			return Text;
		};
		const auto Glyph = [&]
		{
			RECT Window{};
			GetWindowRect(Editor, &Window);
			const POINT Center = SearchButtonPoint(Editor);
			TPaintedMemoryDc Image(Window.right - Window.left, Window.bottom - Window.top);
			NativeSendMessage(Editor, WM_PRINT, reinterpret_cast<WPARAM>(Image.Get()), PRF_NONCLIENT | PRF_CLIENT);
			std::vector<COLORREF> Pixels;
			const int Radius = MulDiv(8, GetDpiForWindow(Editor), 96);
			for (int Y = -Radius; Y < Radius; ++Y)
				for (int X = -Radius; X < Radius; ++X)
					Pixels.push_back(GetPixel(Image.Get(), Center.x - Window.left + X, Center.y - Window.top + Y));
			return Pixels;
		};
		unsigned FramePaints = 0;
		CHECK(SetWindowSubclass(Editor, CountFramePaint, 1, reinterpret_cast<DWORD_PTR>(&FramePaints)));
		for (auto Mode : { TColorMode::Light, TColorMode::Dark })
		{
			App.SetColorMode(Mode);
			Search.SetText(L"");
			Detail::TFormAccess::Focus(Search, Editor);
			const auto Point = SearchButtonPoint(Editor);
			NativeSendMessage(Editor, WM_NCMOUSEMOVE, HTBORDER, MAKELPARAM(Point.x, Point.y));
			const auto Empty = Glyph();
			const auto SearchName = Name(UIA_NamePropertyId);
			CHECK(SearchName == L"Search" || SearchName == L"Suchen");
			UpdateWindow(Editor);
			FramePaints = 0;
			Search.SetText(L"abc");
			UpdateWindow(Editor);
			CHECK(FramePaints > 0);
			const auto Full = Glyph();
			CHECK(Full != Empty);
			const auto Clear = Name(UIA_NamePropertyId);
			CHECK((Clear == L"Clear" || Clear == L"Löschen") && Name(UIA_HelpTextPropertyId) == Clear);
			POINT Client = Point;
			ScreenToClient(Search.GetHandle(), &Client);
			const auto Hint = Search.GetHintAt({ Client.x, Client.y });
			CHECK(Hint && Hint->Text == Clear);
			Changes = 0;
			Detail::TFormAccess::Focus(Other, Other.GetHandle());
			CHECK(GetFocus() != Editor);
			PressSearchButton(Editor);
			CHECK(Search.GetText().empty() && Changes == 1 && GetFocus() == Editor && Glyph() == Empty);
			Search.SetText(L"uia");
			CHECK(Glyph() == Full);
			Changes = 0;
			CHECK(Invoke->Invoke() == S_OK);
			DrainAccessibleSourceCommands();
			CHECK(Search.GetText().empty() && Changes == 1 && GetFocus() == Editor && Name(UIA_NamePropertyId) == SearchName);
			Search.SetText(L"readonly");
			Search.SetReadOnly(true);
			CHECK(Name(UIA_NamePropertyId) == SearchName);
			Search.SetReadOnly(false);
			Search.SetText(L"");
			CHECK(Glyph() == Empty);
		}
		CHECK(RemoveWindowSubclass(Editor, CountFramePaint, 1));
		Search.GetOnChange().Clear();
		App.SetColorMode(OriginalMode);
	}
}

// The left frame pixel of an edit window printed with its frame.
COLORREF PrintedFramePixel(HWND Editor)
{
	RECT Window{};
	GetWindowRect(Editor, &Window);
	const int Width = Window.right - Window.left;
	const int Height = Window.bottom - Window.top;
	const auto WindowDc = GetDC(Editor);
	const auto Dc = CreateCompatibleDC(WindowDc);
	const auto Bitmap = CreateCompatibleBitmap(WindowDc, Width, Height);
	const auto Previous = SelectObject(Dc, Bitmap);
	NativeSendMessage(Editor, WM_PRINT, reinterpret_cast<WPARAM>(Dc), PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND);
	const auto Color = GetPixel(Dc, 0, Height / 2);
	SelectObject(Dc, Previous);
	DeleteObject(Bitmap);
	DeleteDC(Dc);
	ReleaseDC(Editor, WindowDc);
	return Color;
}

// The first frame of each activity indicator style, drawn antialiased with the
// ink weights of the style over a mid-gray background.
void ActivityIndicatorFrames()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "IndicatorForm";
	// Indicators show their parent's background.
	const int Gray = 128;
	Form.SetBackgroundColor(TRgbColor{ Gray, Gray, Gray });
	const auto Add = [&](const char* Name, TActivityIndicatorType Type, TActivityIndicatorColor Color, int Left) -> TActivityIndicator&
	{
		auto& Indicator = Form.Create<TActivityIndicator>();
		Indicator.Name = Name;
		Indicator.Parent = &Form;
		Indicator.IndicatorType = Type;
		Indicator.IndicatorSize = TActivityIndicatorSize::XLarge;
		Indicator.IndicatorColor = Color;
		Indicator.SetGeometry(TChildGeometry{ { Left, 0 }, 64, 64 });
		Indicator.Animate = true;
		return Indicator;
	};
	auto& Dots = Add("Dots", TActivityIndicatorType::MomentumDots, TActivityIndicatorColor::Black, 0);
	auto& Sector = Add("Sector", TActivityIndicatorType::RotatingSector, TActivityIndicatorColor::Black, 70);
	auto& Ring = Add("Ring", TActivityIndicatorType::SectorRing, TActivityIndicatorColor::Black, 140);
	auto& WhiteRing = Add("WhiteRing", TActivityIndicatorType::SectorRing, TActivityIndicatorColor::White, 210);
	Form.Realize();
	CHECK(!IsWindowVisible(Form.GetHandle()));
	RECT Client{};
	GetClientRect(Dots.GetHandle(), &Client);
	const int S = Client.right;
	CHECK(S > 0 && Client.bottom == S);
	// Green channel of each printed pixel, which is the same as red and blue
	// for black and white ink over gray.
	const auto Print = [&](TActivityIndicator& Indicator)
	{
		TPaintedMemoryDc Image(S, S);
		NativeSendMessage(Indicator.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT | PRF_ERASEBKGND);
		std::vector<int> Values(static_cast<std::size_t>(S) * S);
		for (int Y = 0; Y < S; ++Y)
		{
			for (int X = 0; X < S; ++X)
				Values[static_cast<std::size_t>(Y) * S + X] = GetGValue(GetPixel(Image.Get(), X, Y));
		}
		return Values;
	};
	const auto Near = [](int Actual, double Expected)
	{
		return std::abs(Actual - Expected) <= 12;
	};
	// Expected value of ink with weight Alpha blended over the gray background.
	const auto Blend = [&](double Alpha, int Ink)
	{
		return Ink * Alpha + Gray * (1 - Alpha);
	};
	// Pixel at the middle of the ring at an angle clockwise from the top.
	const auto RingPoint = [&](const std::vector<int>& Values, double Degrees)
	{
		const double Radius = 0.405 * S, Angle = Degrees * 3.141592653589793 / 180;
		const int X = static_cast<int>(S / 2.0 + Radius * std::sin(Angle));
		const int Y = static_cast<int>(S / 2.0 - Radius * std::cos(Angle));
		return Values[static_cast<std::size_t>(Y) * S + X];
	};

	// One dot sits at the bottom of its orbit with a soft edge, the top is empty.
	const auto DotPixels = Print(Dots);
	CHECK(Near(DotPixels[0], Gray));
	const int DotRow = static_cast<int>(S / 2.0 + S / 2.0 - S * 3.5 / 64);
	CHECK(Near(DotPixels[static_cast<std::size_t>(DotRow) * S + S / 2], 0));
	CHECK(Near(DotPixels[static_cast<std::size_t>(2) * S + S / 2], Gray));
	bool Soft = false;
	for (int X = 0; X < S; ++X)
	{
		const int Value = DotPixels[static_cast<std::size_t>(DotRow) * S + X];
		Soft = Soft || (Value > 20 && Value < 108);
	}
	CHECK(Soft);

	// The rotating sector darkens its first segment, the others stay faint.
	const auto SectorPixels = Print(Sector);
	CHECK(Near(RingPoint(SectorPixels, 22.5), Blend(0.85, 0)));
	CHECK(Near(RingPoint(SectorPixels, 202.5), Blend(0.24, 0)));
	CHECK(Near(SectorPixels[static_cast<std::size_t>(S / 2) * S + S / 2], Gray));

	// The sector ring lights its first segment fully, white ink for dark surfaces.
	const auto RingPixels = Print(Ring);
	CHECK(Near(RingPoint(RingPixels, 22.5), 0));
	CHECK(Near(RingPoint(RingPixels, 112.5), Blend(0.25, 0)));
	const auto WhitePixels = Print(WhiteRing);
	CHECK(Near(RingPoint(WhitePixels, 22.5), 255));
	CHECK(Near(RingPoint(WhitePixels, 112.5), Blend(0.25, 255)));
	CHECK(!Lease.App().GetLastException());
}

int ActivityVisibility()
{
	using Access = Detail::TWidgetTestAccess;
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Book = Form.Create<TNotebook>();
	Book.Align = TAlign::Client;
	Book.Parent = &Form;
	auto& Page = Book.AddPage(L"Indicator");
	Book.AddPage(L"Other");
	auto& Host = Form.Create<TPanel>();
	Host.Parent = &Page;
	Host.Align = TAlign::Client;
	auto& Busy = Form.Create<TActivityIndicator>();
	Busy.Parent = &Host;
	Busy.Animate = true;
	Form.Show(SW_SHOWNOACTIVATE);
	const auto CheckVisible = [&]
	{
		UpdateWindow(Busy.GetHandle());
		const auto Id = Access::AnimationTimer(Busy);
		CHECK(Id);
		InvalidateRect(Busy.GetHandle(), nullptr, FALSE);
		UpdateWindow(Busy.GetHandle());
		CHECK(Access::AnimationTimer(Busy) == Id);
	};
	CheckVisible();
	Book.PageIndex = 1;
	CHECK(Busy.HandleAllocated() && !Access::AnimationTimer(Busy));
	Book.PageIndex = 0;
	CheckVisible();
	Host.Visible = false;
	CHECK(!Access::AnimationTimer(Busy));
	Busy.FrameDelay = 80;
	CHECK(!Access::AnimationTimer(Busy));
	Host.Visible = true;
	CheckVisible();
	Busy.RecreateHandle();
	CheckVisible();
	Busy.Animate = false;
	CHECK(!Access::AnimationTimer(Busy));
	return 0;
}

void ModernControls()
{
	OnPrivateDesktop(ActivityVisibility);
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "ModernForm";
	auto& Split = Form.Create<TSplitView>();
	Split.Name = "Navigation";
	Split.Parent = &Form;
	Split.OpenedWidth = 110;
	Split.CompactWidth = 30;
	Split.CloseStyle = TSplitViewCloseStyle::Compact;
	Split.UseAnimation = false;
	auto& Panel = Form.Create<TRelativePanel>();
	Panel.Name = "Content";
	Panel.Align = TAlign::Client;
	Panel.Parent = &Form;
	auto& Indicator = Form.Create<TActivityIndicator>();
	Indicator.Name = "Busy";
	Indicator.Parent = &Panel;
	Indicator.Animate = true;
	auto& Switch = Form.Create<TToggleSwitch>();
	Switch.Name = "EnabledSwitch";
	Switch.Parent = &Panel;
	auto& Search = Form.Create<TSearchBox>();
	Search.Name = "Search";
	Search.Parent = &Panel;
	Search.Text = L"Query";
	Panel.SetAlignWithPanel(Indicator, TRelativeEdge::Left, true);
	Panel.SetRelation(Switch, TRelativeRelation::RightOf, &Indicator);
	Panel.SetRelation(Search, TRelativeRelation::Below, &Switch);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Panel.SetRelation(Indicator, TRelativeRelation::Below, &Search);
		}));
	// A tool docked later shows its search field in the tool-window look.
	auto& Site = Form.Create<TPanel>();
	Site.Name = "ToolSite";
	Site.Parent = &Form;
	Site.DockSite = true;
	Site.UseDockManager = true;
	Site.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 120 });
	auto& Tool = Form.Create<TPanel>();
	Tool.Name = "Tool";
	Tool.Caption = L"Tool";
	Tool.Parent = &Form;
	Tool.DragKind = TDragKind::Dock;
	auto& Filter = Form.Create<TSearchBox>();
	Filter.Name = "Filter";
	Filter.Parent = &Tool;
	Filter.Align = TAlign::Top;
	Filter.SetClearButton(true);
	Filter.Text = L"Panel";
	Form.Realize();
	CHECK(!IsWindowVisible(Form.GetHandle()) && Indicator.Animate);
	const auto Busy = Indicator.GetNativeBounds().value();
	CHECK(Switch.GetNativeBounds()->Left == Busy.Left + Busy.Width);
	CHECK(Search.GetNativeBounds()->Top == Switch.GetNativeBounds()->Top + Switch.GetNativeBounds()->Height);
	const auto Docked = Panel.GetNativeBounds()->Left;
	int Events = 0;
	Split.GetOnClosing().BindRuntime(Form,
		[&](TComponent&)
		{
			CHECK(Events == 0);
			++Events;
		});
	Split.GetOnClosed().BindRuntime(Form,
		[&](TComponent&)
		{
			CHECK(Events == 1);
			++Events;
		});
	CHECK(Split.AnimationDelay == 15 && Split.AnimationStep == 20);
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Split.AnimationStep = 0;
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Split.AnimationDelay = -1;
		}));
	Split.AnimationDelay = 50;
	Split.AnimationStep = 13;
	Split.UseAnimation = true;
	Split.Close();
	CHECK(Events == 1);
	const auto Receivers = TimerReceivers();
	const auto Timer = Detail::TWidgetTestAccess::AnimationTimer(Split);
	CHECK(Receivers.size() == 1 && Timer);
	NativeSendMessage(*Receivers.begin(), WM_TIMER, Timer, 0);
	CHECK(Split.GetNativeBounds()->Width == NativeLength(Split, 97) && Events == 1);
	Split.UseAnimation = false;
	const auto Compact = Panel.GetNativeBounds()->Left;
	CHECK(Events == 2 && Compact < Docked && Compact > 0);
	Split.DisplayMode = TSplitViewDisplayMode::Overlay;
	Split.Open();
	CHECK(Panel.GetNativeBounds()->Left == Compact && Split.GetNativeBounds()->Width == Docked);
	auto Peer = Detail::TAccessibilityAccess::Create(Switch);
	CHECK(Peer->Read(0).Patterns.Contains(TAccessiblePattern::Toggle));
	Peer->Execute({ 0, TAccessibleOperation::Toggle });
	CHECK(Switch.State == TToggleSwitchState::On && Peer->Read(0).Toggle == TAccessibleToggleState::On);
	Switch.ReadOnly = true;
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Peer->Execute({ 0, TAccessibleOperation::Toggle });
		}));
	int Searches = 0;
	Search.GetOnInvokeSearch().BindRuntime(Form,
		[&](TComponent&)
		{
			++Searches;
		});
	const auto Editor = GetDlgItem(Search.GetHandle(), 1);
	CHECK(GetWindow(Search.GetHandle(), GW_CHILD) == Editor && !GetWindow(Editor, GW_HWNDNEXT));
	RECT Before{}, After{};
	const int Width = Search.GetButtonWidth();
	CHECK(GetClientRect(Editor, &Before));
	Search.ButtonWidth = Width + 8;
	CHECK(GetClientRect(Editor, &After) && After.right < Before.right);
	Search.ButtonWidth = Width;
	CHECK(GetClientRect(Editor, &After) && EqualRect(&Before, &After));
	NativeSendMessage(Editor, WM_CHAR, VK_RETURN, 1);
	Search.SearchIndicator = TSearchBoxIndicator::Audio;
	PressSearchButton(Editor);
	CHECK(Searches == 2 && Search.GetEditText() == L"Query");
	Search.GetOnInvokeSearch().Clear();
	Search.SetClearButton(true);
	Search.TextHint = L"Search items";
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Search.TextHint = L"Two\nlines";
		}));
	wchar_t Cue[32]{};
	NativeSendMessage(Editor, EM_GETCUEBANNER, reinterpret_cast<WPARAM>(Cue), 32);
	CHECK(std::wstring_view(Cue) == L"Search items");
	Split.GetOnClosing().Clear();
	Split.GetOnClosed().Clear();
	Split.AnimationDelay = 0;
	Split.UseAnimation = true;
	Split.Close();
	CHECK(!Detail::TWidgetTestAccess::AnimationTimer(Split) && Split.GetNativeBounds()->Width == Compact);
	Split.Open();
	Split.AnimationDelay = 35;
	const auto Doc = CaptureForm(Form).GetDocument();
	auto Loaded = LoadForm(Lease.Ui(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	const auto& Navigation = static_cast<TSplitView&>(*Loaded.GetRoot().FindComponent("Navigation"));
	CHECK(Navigation.AnimationDelay == 35 && Navigation.AnimationStep == 13);
	const auto& Copy = static_cast<TRelativePanel&>(*Loaded.GetRoot().FindComponent("Content"));
	const auto& Child = static_cast<TSearchBox&>(*Loaded.GetRoot().FindComponent("Search"));
	CHECK(Copy.GetRelation(Child, TRelativeRelation::Below) == Loaded.GetRoot().FindComponent("EnabledSwitch"));
	CHECK(Child.GetTextHint() == L"Search items" && Child.GetClearButton());

	// Inside a docked tool the field is flat with the unfocused tool-window
	// border, and the button clears the text it shows a cross for.
	const COLORREF ToolBorder = RGB(0xCC, 0xCE, 0xDB);
	const auto Themed = PrintedFramePixel(GetDlgItem(Filter.GetHandle(), 1));
	CHECK(Themed != CLR_INVALID && Themed != ToolBorder);
	CHECK(Tool.ManualDock(Site));
	const auto FilterEditor = GetDlgItem(Filter.GetHandle(), 1);
	CHECK(PrintedFramePixel(FilterEditor) == ToolBorder);
	PressSearchButton(FilterEditor);
	CHECK(Filter.GetEditText().empty());
}

void ModernPanelsAndNumbers()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "ModernForm";
	auto& Cards = Form.Create<TCardPanel>();
	Cards.Name = "Cards";
	Cards.Parent = &Form;
	auto& First = Cards.AddCard(L"First");
	First.Name = "First";
	auto& Second = Cards.AddCard(L"Second");
	Second.Name = "Second";
	auto& Stack = Form.Create<TStackPanel>();
	Stack.Name = "Stack";
	Stack.Parent = &Form;
	auto& Label = Form.Create<TButton>();
	Label.Name = "Label";
	Label.Parent = &Stack;
	auto& Box = Form.Create<TNumberBox>();
	Box.Name = "Amount";
	Box.Parent = &Stack;
	Stack.SetControlHorizontalPositioning(Box, TStackHorizontalPosition::Fill);
	Form.Realize();
	CHECK(!IsWindowVisible(Form.GetHandle()));
	int Changes = 0;
	Cards.GetOnCardChange().BindRuntime(Form,
		[&](TComponent&, const TCardChangeArgs& Args)
		{
			CHECK(Args.Next.Get() == Cards.ActiveCard.Get() && Args.Previous.Get() != Args.Next.Get());
			++Changes;
		});
	Cards.PreviousCard();
	CHECK(Cards.ActiveCard.Get() == &Second);
	Cards.Loop = false;
	Cards.NextCard();
	CHECK(Changes == 1 && Cards.ActiveCard.Get() == &Second);
	CHECK(Box.GetNativeBounds()->Width > Label.GetNativeBounds()->Width);
	CHECK(Box.GetNativeBounds()->Top ==
		Label.GetNativeBounds()->Top + Label.GetNativeBounds()->Height + LogicalToPixels(TLogicalPoint{ 0, Stack.Spacing }, *Stack.GetWindowDpi()).Y);
	Stack.Orientation = TStackOrientation::Horizontal;
	CHECK(Box.GetNativeBounds()->Left > Label.GetNativeBounds()->Left);
	CHECK(Box.UseUpDownKeys && !Box.UseMouseWheel);
	const HWND Input = GetDlgItem(Box.GetHandle(), 1);
	Box.Value = 5;
	int Steps = 0;
	Box.GetOnChangeValue().BindRuntime(Form,
		[&](TComponent&)
		{
			++Steps;
		});
	const auto Key = [&](WPARAM Code)
	{
		NativeSendMessage(Input, WM_KEYDOWN, Code, 1);
	};
	const auto Wheel = [&](int Delta)
	{
		NativeSendMessage(Input, WM_MOUSEWHEEL, MAKEWPARAM(0, Delta), 0);
	};
	SetWindowTextW(Input, L"12");
	Box.Step(0);
	CHECK(Box.GetEditText() == L"12" && Steps == 0);
	Key(VK_UP);
	CHECK(Box.Value == 13 && Steps == 1);
	NativeSendMessage(Input, WM_KILLFOCUS, 0, 0);
	CHECK(Box.Value == 13 && Steps == 1);
	SetWindowTextW(Input, L"25");
	Key(VK_NEXT);
	CHECK(Box.Value == 15 && Steps == 2);
	SetWindowTextW(Input, L"12");
	Wheel(120);
	CHECK(Box.GetEditText() == L"12" && Steps == 2);
	Box.UseMouseWheel = true;
	Wheel(-60);
	CHECK(Box.GetEditText() == L"12" && Steps == 2);
	Wheel(-60);
	CHECK(Box.Value == 11 && Steps == 3);
	Box.UseUpDownKeys = false;
	SetWindowTextW(Input, L"17");
	Key(VK_DOWN);
	Key(VK_PRIOR);
	CHECK(Box.GetEditText() == L"17" && Steps == 3);
	Key(VK_ESCAPE);
	CHECK(Box.Value == 11 && Box.GetEditText() == L"11" && Steps == 3);
	Box.ReadOnly = true;
	Wheel(120);
	CHECK(Box.Value == 11 && Steps == 3);
	Box.ReadOnly = false;
	Box.UseUpDownKeys = true;
	Box.GetOnChangeValue().Clear();

	Box.Mode = TNumberBoxMode::Float;
	Box.MinValue = -10;
	Box.MaxValue = 20;
	Box.SmallStep = 0.5;
	Box.SpinButtonPlacement = TNumberSpinPlacement::Inline;
	Box.AcceptExpressions = true;
	int Values = 0;
	Box.GetOnChangeValue().BindRuntime(Form,
		[&](TComponent&)
		{
			++Values;
		});
	HWND Editor = GetDlgItem(Box.GetHandle(), 1);
	SetWindowTextW(Editor, L"2+");
	Key(VK_UP);
	CHECK(Box.GetEditText() == L"2+" && Values == 0);
	Key(VK_ESCAPE);
	SetWindowTextW(Editor, L"(1+2)*3/2");
	NativeSendMessage(Editor, WM_CHAR, VK_RETURN, 1);
	CHECK(Box.Value == 4.5 && Values == 1);
	SetWindowTextW(Editor, L"1/0");
	NativeSendMessage(Editor, WM_CHAR, VK_RETURN, 1);
	CHECK(Box.Value == 4.5 && Values == 1);
	SetWindowTextW(Editor, L"2*3");
	NativeSendMessage(Box.GetHandle(), WM_COMMAND, MAKEWPARAM(4, BN_CLICKED), reinterpret_cast<LPARAM>(GetDlgItem(Box.GetHandle(), 4)));
	CHECK(Box.Value == 6.5 && Values == 2);
	Box.Value = 5;
	Box.DisplayFormat = L"0.000";
	CHECK(Box.GetEditText().ends_with(L"000"));
	Box.Mode = TNumberBoxMode::Currency;
	NativeSendMessage(Editor, WM_KEYDOWN, VK_PRIOR, 1);
	CHECK(Box.Value == 15);
	Cards.ErasePage(Second);
	CHECK(Cards.ActiveCard.Get() == &First && Changes == 2);
	Cards.ActiveCard = TComponentRef<TCard>(First);
	Cards.GetOnCardChange().Clear();
	auto& Skip = Cards.AddCard(L"Skip");
	Skip.Name = "Skipped";
	Skip.CardVisible = false;
	auto& Final = Cards.AddCard(L"End");
	Final.Name = "Final";
	Cards.NextCard();
	CHECK(Cards.ActiveCard.Get() == &Final);
	Cards.PreviousCard();
	CHECK(Cards.ActiveCard.Get() == &First);
	Cards.Loop = true;
	First.CardVisible = false;
	CHECK(Cards.ActiveCard.Get() == &Final);
	Final.CardVisible = false;
	CHECK(!Cards.ActiveCard && !Final.GetVisible());
	auto Retained = MakeComponent<TCard>(TConstructionContext(Lease.Ui()));
	Retained->CardVisible = false;
	auto& Inactive = Cards.Adopt(std::move(Retained));
	CHECK(!Cards.ActiveCard && !Inactive.GetVisible());
	Cards.ErasePage(Inactive);
	Cards.NextCard();
	CHECK(!Cards.ActiveCard);
	First.CardVisible = true;
	Cards.NextCard();
	CHECK(Cards.ActiveCard.Get() == &First && Cards.GetCardCount() == 3);
	Box.GetOnChangeValue().Clear();
	Box.UseUpDownKeys = false;
	auto Document = CaptureForm(Form).GetDocument();
	auto Loaded = LoadForm(Lease.Ui(), WriteForm(Document, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Document);
	auto& Restored = static_cast<TCardPanel&>(*Loaded.GetRoot().FindComponent("Cards"));
	CHECK(Restored.ActiveCard.Get() == Restored.FindComponent("First"));
	CHECK(!Restored.GetCard(1).CardVisible && !Restored.GetCard(2).CardVisible);
	auto& Copy = static_cast<TNumberBox&>(*Loaded.GetRoot().FindComponent("Amount"));
	CHECK(!Copy.UseUpDownKeys && Copy.UseMouseWheel);
	CHECK(Copy.Value == 15 && static_cast<TStackPanel*>(Copy.GetParent())->GetControlHorizontalPositioning(Copy) == TStackHorizontalPosition::Fill);
}
