LRESULT CALLBACK CountClientSwapResize(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
{
	if (Message == WM_SIZE)
		++*reinterpret_cast<unsigned*>(Data);
	if (Message == WM_NCDESTROY)
		RemoveWindowSubclass(Window, CountClientSwapResize, Id);
	return DefSubclassProc(Window, Message, W, L);
}

std::function<void()> CustomRetrieval;

void RetrievedCustom()
{
	if (CustomRetrieval)
		CustomRetrieval();
}

void CaptionLayout()
{
	struct TCaptionTag
	{
	};

	TNativeFixtureLease<TCaptionTag> Lease;
	auto& Form = *Lease.Host();
	Form.Name = "CaptionLayout";
	auto& Label = Form.Create<TLabel>();
	Label.Parent = &Form;
	Label.Name = "Instruction";
	auto& Panel = Form.Create<TPanel>();
	Panel.Parent = &Form;
	Panel.Name = "Frame";
	Panel.Caption = L"Center";
	Panel.SetGeometry(TChildGeometry{ { 0, 170 }, 150, 70 });
	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	const auto Defaults = Save();
	CHECK(Defaults.find("Alignment") == std::string::npos && Defaults.find("EllipsisPosition") == std::string::npos &&
		Defaults.find("ShowAccelChar") == std::string::npos);
	Form.Visible = false;
	Form.Realize();
	const auto Window = Label.GetHandle();
	const auto CheckInk = [](TWinControl& Control, HFONT Font, UINT Flags, bool Fit = false)
	{
		const auto Bounds = *Control.GetNativeBounds();
		TImageBitmap Image(Bounds.Width, Bounds.Height), Expected(Bounds.Width, Bounds.Height);
		SendMessageW(Control.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		const auto Text = Control.GetCaption();
		const int Length = static_cast<int>(Text.size());
		auto Previous = SelectObject(Expected.Dc, Font);
		RECT Area{ 0, 0, Bounds.Width, Bounds.Height };
		RECT Measure = Area;
		DrawTextW(Expected.Dc, Text.data(), Length, &Measure, (Flags & ~(DT_CENTER | DT_RIGHT)) | DT_CALCRECT);
		if (Fit)
			CHECK(Measure.bottom == Bounds.Height);
		FillRect(Expected.Dc, &Area, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
		SetBkMode(Expected.Dc, TRANSPARENT);
		DrawTextW(Expected.Dc, Text.data(), Length, &Area, Flags);
		SelectObject(Expected.Dc, Previous);
		GdiFlush();
		const auto Ink = [&](const TImageBitmap& Bitmap)
		{
			const auto Paper = Bitmap.Pixel(0, 0);
			RECT R{ Bounds.Width, Bounds.Height, 0, 0 };
			for (LONG Y = 0; Y < Bounds.Height; ++Y)
			{
				for (LONG X = 0; X < Bounds.Width; ++X)
				{
					if (Bitmap.Pixel(X, Y) == Paper)
						continue;
					R = { std::min(X, R.left), std::min(Y, R.top), std::max(X + 1, R.right), std::max(Y + 1, R.bottom) };
				}
			}
			return R;
		};
		const auto Actual = Ink(Image), Wanted = Ink(Expected);
		CHECK(!IsRectEmpty(&Wanted) && EqualRect(&Actual, &Wanted));
	};
	Detail::TNativeFontPool Fonts;
	for (TDpi Dpi : { TDpi(96), TDpi(144) })
	{
		const auto Font = Fonts.Prepare(TSystemMessageFont{}, Dpi);
		const auto Width = LogicalToPixels(TLogicalSize{ 80, 0 }, Dpi).Width;
		const auto Size = PixelsToLogical(TPixelSize{ Width, 120 }, *Label.GetWindowDpi());
		SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font->GetHandle()), FALSE);
		Label.SetGeometry(TChildGeometry{ { 0, 0 }, Size.Width, Size.Height });
		Label.Caption = L"Open window open window";
		Label.Alignment = TTextAlignment::Right;
		Label.Layout = TTextLayout::Top;
		Label.WordWrap = true;
		Label.AutoSize = true;
		CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & (SS_TYPEMASK | SS_ELLIPSISMASK)) == SS_RIGHT);
		CheckInk(Label, Font->GetHandle(), DT_RIGHT | DT_EXPANDTABS | DT_WORDBREAK, true);
		Label.AutoSize = false;
		Label.WordWrap = false;
		Label.Alignment = TTextAlignment::Left;
		Label.EllipsisPosition = TEllipsisPosition::End;
		CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & SS_ELLIPSISMASK) == SS_ENDELLIPSIS);
		CheckInk(Label, Font->GetHandle(), DT_SINGLELINE | DT_END_ELLIPSIS);
		Label.EllipsisPosition = TEllipsisPosition::Word;
		CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & SS_ELLIPSISMASK) == SS_WORDELLIPSIS);
		CheckInk(Label, Font->GetHandle(), DT_SINGLELINE | DT_WORD_ELLIPSIS);
		Label.Caption = LR"(C:\Documents\Example\notes.txt)";
		Label.EllipsisPosition = TEllipsisPosition::Path;
		CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & SS_ELLIPSISMASK) == SS_PATHELLIPSIS);
		CheckInk(Label, Font->GetHandle(), DT_SINGLELINE | DT_PATH_ELLIPSIS);
		Label.EllipsisPosition = TEllipsisPosition::End;
		Label.Layout = TTextLayout::Bottom;
		Label.Alignment = TTextAlignment::Center;
		Label.ShowAccelChar = false;
		Label.Caption = L"A&B";
		CheckInk(Label, Font->GetHandle(), DT_SINGLELINE | DT_END_ELLIPSIS | DT_BOTTOM | DT_CENTER | DT_NOPREFIX);
		CHECK(Label.GetHandle() == Window);
		Label.ClearNativeFontOverride();
	}
	const auto PanelFont = Fonts.Prepare(TSystemMessageFont{}, *Panel.GetWindowDpi());
	CheckInk(Panel, PanelFont->GetHandle(), DT_SINGLELINE | DT_CENTER | DT_VCENTER);
	Panel.Alignment = TTextAlignment::Right;
	Panel.VerticalAlignment = TTextLayout::Top;
	CheckInk(Panel, PanelFont->GetHandle(), DT_SINGLELINE | DT_RIGHT);
	auto Copy = LoadForm(Lease.Ui(), Save());
	auto& Text = *GetFormComponent<TLabel>(Copy.GetRoot(), "Instruction").Get();
	auto& Frame = *GetFormComponent<TPanel>(Copy.GetRoot(), "Frame").Get();
	CHECK(!Text.ShowAccelChar && Text.Alignment == TTextAlignment::Center && Text.Layout == TTextLayout::Bottom &&
		Text.EllipsisPosition == TEllipsisPosition::End);
	CHECK(Frame.VerticalAlignment == TTextLayout::Top && Frame.Alignment == TTextAlignment::Right);
}

void LayoutControls()
{
	CaptionLayout();
	using LayoutAccess = Detail::TLayoutTestAccess;
	TFixture F("Custom input callback failure");
	F.Toolbar.Visible = false;
	auto& Host = F.Form->Create<TPanel>();
	Host.Parent = F.Form.get();
	Host.SetGeometry(Dcl::TChildGeometry{ { 10, 50 }, 700, 500 });
	Host.BeginLayoutUpdate();
	auto& Edge = F.Form->Create<TPanel>();
	Edge.Parent = &Host;
	Edge.Align = TAlign::Left;
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Edge.GetGeometry());
		Geometry.Width = 240;
		Edge.SetGeometry(Geometry);
	}
	Edge.MinWidth = 120;
	auto& Client = F.Form->Create<TPanel>();
	Client.Parent = &Host;
	Client.Align = TAlign::Client;
	Client.MinWidth = 200;
	Client.MinHeight = 150;
	auto& Split = F.Form->Create<TSplitter>();
	Split.Parent = &Host;
	Split.Align = TAlign::Left;
	Split.LayoutOrder = 1;
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	Host.EndLayoutUpdate();
	auto& Probe = F.Form->Create<TCustomProbe>();
	Probe.Parent = &Client;
	Probe.Align = TAlign::Client;
	auto& Nested = F.Form->Create<TPanel>();
	Nested.Parent = &Edge;
	Nested.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 96, 80 });
	Nested.Align = TAlign::Client;
	auto& NestedTop = F.Form->Create<TLabel>();
	NestedTop.Parent = &Nested;
	NestedTop.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 96, 20 });
	NestedTop.Align = TAlign::Top;
	F.Form->SetGeometry(Dcl::TFormGeometry{ { 20, 20 }, { 1000, 720 } });
	F.Realize(true);
	unsigned HostChanges = 0;
	Host.GetOnResize().BindRuntime(*F.Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Host && Host.HandleAllocated());
			++HostChanges;
		});
	const auto Original = Host.GetGeometry();
	Host.SetGeometry(Original);
	CHECK(!HostChanges);
	Host.SetGeometry(TChildGeometry{ { 10, 50 }, 720, 500 });
	CHECK(HostChanges == 1);
	Host.SetGeometry(TChildGeometry{ { 15, 50 }, 720, 500 });
	CHECK(HostChanges == 1);
	Host.SetGeometry(Original);
	CHECK(HostChanges == 2);
	Host.GetOnResize().Clear();
	RECT NestedClient{}, TopClient{};
	CHECK(GetClientRect(Nested.GetHandle(), &NestedClient) && GetClientRect(NestedTop.GetHandle(), &TopClient));
	CHECK(NestedClient.right == NativeLength(Nested, 240) && NestedTop.GetNativeBounds().value().Width == NestedClient.right &&
		TopClient.right == NestedClient.right && !Nested.GetLayoutPending());
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 240) && Split.GetNativeBounds().value().Left == NativeLength(Split, 240) &&
		Client.GetNativeBounds().value().Left == NativeLength(Client, 245));
	CHECK(Host.GetMinimumClientPixelSize().value().Width == NativeLength(Host, 325) &&
		Host.GetMinimumClientPixelSize().value().Height >= NativeLength(Host, 150));
	auto& Other = F.Form->Create<TPanel>();
	Other.Parent = &Host;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Other.Align = TAlign::Client;
		}));
	CHECK(Other.Align == TAlign::None);
	Other.Visible = false;
	Other.Align = TAlign::Client;
	Other.Realize();
	const auto ClientBefore = Client.GetNativeBounds().value(), OtherBefore = Other.GetNativeBounds().value();
	const auto RevisionBefore = LayoutAccess::Observe(Host).Revision;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Other.Visible = true;
		}));
	CHECK(!Other.GetVisible() && LayoutAccess::Observe(Host).Revision == RevisionBefore && Client.GetNativeBounds().value() == ClientBefore &&
		Other.GetNativeBounds().value() == OtherBefore);
	unsigned ClientResizes = 0, OtherResizes = 0;
	CHECK(SetWindowSubclass(Client.GetHandle(), CountClientSwapResize, 0xDCC, reinterpret_cast<DWORD_PTR>(&ClientResizes)));
	CHECK(SetWindowSubclass(Other.GetHandle(), CountClientSwapResize, 0xDCC, reinterpret_cast<DWORD_PTR>(&OtherResizes)));
	Host.BeginLayoutUpdate();
	Other.Visible = true;
	Client.Visible = false;
	Host.EndLayoutUpdate();
	CHECK(Other.GetNativeBounds().value() == ClientBefore && OtherResizes == 1 && ClientResizes == 0 && !Host.GetLayoutPending());
	Host.BeginLayoutUpdate();
	Other.Visible = false;
	Client.Visible = true;
	Host.EndLayoutUpdate();
	CHECK(Client.GetNativeBounds().value() == ClientBefore && OtherResizes == 1 && ClientResizes == 0 && !Host.GetLayoutPending());
	Host.BeginLayoutUpdate();
	Other.Visible = true;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Host.EndLayoutUpdate();
		}));
	CHECK(Client.GetNativeBounds().value() == ClientBefore && Other.GetNativeBounds().value() == ClientBefore && OtherResizes == 1 &&
		ClientResizes == 0);
	Other.Visible = false;
	CHECK(!Host.GetLayoutPending());
	CHECK(RemoveWindowSubclass(Client.GetHandle(), CountClientSwapResize, 0xDCC) &&
		RemoveWindowSubclass(Other.GetHandle(), CountClientSwapResize, 0xDCC));
	Other.Align = TAlign::None;
	Other.Visible = true;

	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Split.SetPanes(TComponentRef<TControl>(Client), TComponentRef<TControl>(Edge));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Split.Align = TAlign::None;
		}));
	{
		auto Custom = MakeComponent<TCustomControl>(TConstructionContext(F.Ui, TConstructionMode::Design()));
		CHECK(Custom->GetMode() == TCreationMode::Design);
		CHECK(!Custom->HandleAllocated());
	}
	auto Design = MakeComponent<TPanel>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	Design->Align = TAlign::Client;
	CHECK(Design->GetAlign() == TAlign::Client);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Design->Align = static_cast<TAlign>(6);
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Edge.MinWidth = -1;
		}));
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = 400;
		Host.SetGeometry(Geometry);
	}
	CHECK(Edge.GetNativeBounds().value().Width < NativeLength(Edge, 240) &&
		std::get<Dcl::TChildGeometry>(LayoutAccess::AuthoredGeometry(Edge)).Width == 240);
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = 700;
		Host.SetGeometry(Geometry);
	}
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 240));
	const auto E = Edge.GetNativeBounds().value(), C = Client.GetNativeBounds().value();
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = 300;
		Host.SetGeometry(Geometry);
	}
	CHECK(Host.GetLayoutStatus() == TLayoutStatus::Overflow && Edge.GetNativeBounds().value() == E && Client.GetNativeBounds().value() == C);
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = 700;
		Host.SetGeometry(Geometry);
	}
	CHECK(Host.GetLayoutStatus() == TLayoutStatus::Ready);
	Edge.Visible = false;
	CHECK(Host.GetMinimumClientPixelSize().value().Width == NativeLength(Host, 205) &&
		Client.GetNativeBounds().value().Left == NativeLength(Client, 5));
	Edge.Visible = true;
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 240) && Client.GetNativeBounds().value().Left == NativeLength(Client, 245));
	const std::array<TComponentRef<TControl>, 4> Order{ TComponentRef<TControl>(Other), TComponentRef<TControl>(Client),
		TComponentRef<TControl>(Split), TComponentRef<TControl>(Edge) };
	Host.ReorderControls(Order);
	CHECK(Edge.GetNativeBounds().value().Left == 0 && Split.GetNativeBounds().value().Left == NativeLength(Split, 240));
	Probe.Invalidate();
	UpdateWindow(Probe.GetHandle());
	CHECK(Probe.Paints > 0 && LayoutAccess::Observe(Probe).SystemPaints > 0);
	Probe.Themed = true;
	Probe.Invalidate();
	UpdateWindow(Probe.GetHandle());
	CHECK(LayoutAccess::Observe(Probe).ThemePaints > 0);
	const auto PW = Probe.GetHandle();
	Probe.OnInput = [&]
	{
		Probe.RecreateHandle();
	};
	NativeSendMessage(PW, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
	CHECK(Probe.Inputs == 1 && Probe.GetHandle() != PW && !F.App.GetLastException());
	Probe.OnInput = {};
	bool Reentered = false;
	Probe.OnResize = [&]
	{
		if (!Reentered)
		{
			Reentered = true;
			Edge.MinWidth = 130;
		}
	};
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = 650;
		Host.SetGeometry(Geometry);
	}
	std::printf("LAYOUT_REENTRY entered=%d status=%d pending=%d probe_resizes=%u client_width=%d probe_width=%d\n", Reentered,
		static_cast<int>(Host.GetLayoutStatus()), Host.GetLayoutPending(), Probe.Resizes, Client.GetNativeBounds().value().Width,
		Probe.GetNativeBounds().value().Width);
	CHECK(Reentered && Host.GetLayoutStatus() == TLayoutStatus::Ready && !Host.GetLayoutPending());
	Probe.OnResize = {};
	unsigned Moved = 0;
	Split.GetOnMoved().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Moved;
		});
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 20 }));
	NativeSendMessage(Split.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, NativePointMessage(Split, { 42, 20 }));
	Windows::ValidateAccessibleSplitterInput(Split);
	CHECK(Split.GetIsResizing() && Split.GetProposedExtent() == 280 && Edge.GetNativeBounds().value().Width == NativeLength(Edge, 240));
	const auto Ghost = LayoutAccess::Observe(Split);
	CHECK(Ghost.Ghost && GetParent(Ghost.Ghost) == Host.GetHandle() && (GetWindowLongPtrW(Ghost.Ghost, GWL_STYLE) & WS_CHILD) &&
		IsWindowVisible(Ghost.Ghost));
	CheckGhostFramePixels(F.Form->GetHandle(), Ghost.Ghost);
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(!Split.GetIsResizing() && Edge.GetNativeBounds().value().Width == NativeLength(Edge, 240) && Moved == 0 && !IsWindowVisible(Ghost.Ghost));
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 20 }));
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONUP, 0, NativePointMessage(Split, { 42, 20 }));
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 280) && Moved == 1 && !Split.GetIsResizing());
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 130));
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_END, 0);
	CHECK(Client.GetNativeBounds().value().Width == NativeLength(Client, 200) && Edge.GetNativeBounds().value().Width > NativeLength(Edge, 130));
	const auto Before = Edge.GetNativeBounds().value().Width;
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 20 }));
	ReleaseCapture();
	CHECK(!Split.GetIsResizing() && Edge.GetNativeBounds().value().Width == Before);
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 20 }));
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = 700;
		Host.SetGeometry(Geometry);
	}
	CHECK(Split.GetIsResizing() && GetCapture() == Split.GetHandle());
	Edge.Align = TAlign::Top;
	CHECK(!Split.GetIsResizing() && GetCapture() != Split.GetHandle());
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Edge.GetGeometry());
		Geometry.Height = 180;
		Edge.SetGeometry(Geometry);
	}
	Edge.MinHeight = 100;
	Edge.MinWidth = 0;
	Split.Align = TAlign::Top;
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
	CHECK(Edge.GetNativeBounds().value().Height == NativeLength(Edge, 100));
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
	CHECK(Edge.GetNativeBounds().value().Height == NativeLength(Edge, 101));
	Edge.Align = TAlign::Bottom;
	Split.Align = TAlign::Bottom;
	Host.Realign();
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_UP, 0);
	CHECK(Edge.GetNativeBounds().value().Height == NativeLength(Edge, 102));
	Edge.Align = TAlign::Right;
	Edge.MinHeight = 0;
	Edge.MinWidth = 130;
	Split.Align = TAlign::Right;
	Host.Realign();
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 130));
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_LEFT, 0);
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 131));
	const auto Calls = Moved;
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
	CHECK(Moved == Calls + 1);
	TScopedKeyboardState Keyboard;
	auto Keys = ReadKeyboardTable();
	Keys[VK_SHIFT] |= 0x80;
	Keyboard.Set(Keys);
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_LEFT, 0);
	Keyboard.Restore();
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 140));
	NativeSendMessage(Probe.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(-12, -7));
	CHECK(Probe.LastInput.Kind == TCustomInputKind::PointerMove && Probe.LastInput.ClientPosition.X == -12 && Probe.LastInput.ClientPosition.Y == -7);
	// A disposal during borrowed paint or input retires the sender without another callback.
	auto& Painted = F.Form->Create<TCustomProbe>();
	Painted.Parent = &Host;
	Painted.SetGeometry(Dcl::TChildGeometry{ { 10, 10 }, 20, 20 });
	Painted.Realize();
	const TComponentRef<TCustomProbe> PaintedRef(Painted);
	Painted.OnPaint = [&]
	{
		F.Form->Erase(Painted);
	};
	Painted.Invalidate();
	UpdateWindow(Painted.GetHandle());
	CHECK(!PaintedRef && !F.App.GetLastException());
	auto& Removed = F.Form->Create<TCustomProbe>();
	Removed.Parent = &Host;
	Removed.SetGeometry(Dcl::TChildGeometry{ { 10, 10 }, 20, 20 });
	Removed.Realize();
	const TComponentRef<TCustomProbe> RemovedRef(Removed);
	Removed.OnInput = [&]
	{
		F.Form->Erase(Removed);
	};
	NativeSendMessage(Removed.GetHandle(), WM_CHAR, L'X', 0);
	CHECK(!RemovedRef && !F.App.GetLastException());
	const auto EdgeRef = TComponentRef<TControl>(Edge);
	{
		CHECK(Host.GetLayoutPending());
		NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 20 }));
		CHECK(!Split.GetIsResizing() && GetCapture() != Split.GetHandle());
		unsigned Delivered = 0;
		int QuitCode = 0;
		while (Host.GetLayoutPending())
		{
			MSG Queued{};
			CHECK(PeekMessageW(&Queued, nullptr, 0, 0, PM_NOREMOVE));
			CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(*F.Form, QuitCode));
			++Delivered;
		}
		CHECK(Delivered > 0 && Host.GetLayoutStatus() == TLayoutStatus::Ready);
		std::printf("7M_LAYOUT_DELIVERY synthetic_pending_refused=1 production_steps=%u pending_after=0\n", Delivered);
	}
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 20 }));
	CHECK(Split.GetIsResizing());
	F.Form->Erase(Edge);
	CHECK(!EdgeRef && !Split.GetIsResizing());
	CHECK(!Split.GetEdgePane());
	F.Form->Realign();
	const auto Characters = Probe.Characters;
	bool Retired = false;
	CustomRetrieval = [&]
	{
		if (!Retired)
		{
			Retired = true;
			{
				auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
				Geometry.Width = 680;
				Host.SetGeometry(Geometry);
			}
		}
	};
	Detail::TWidgetTestAccess::AfterRetrieve(RetrievedCustom);
	CHECK(PostMessageW(Probe.GetHandle(), WM_CHAR, L'Z', 0));
	CHECK(PostMessageW(F.Form->GetHandle(), WM_CLOSE, 0, 0));
	const auto RunResult = F.App.Run(*F.Form);
	std::printf("CUSTOM_RETRIEVAL run=%d retired=%d characters_before=%u after=%u\n", RunResult, Retired, Characters, Probe.Characters);
	CHECK(RunResult == 0 && Retired && Probe.Characters == Characters);
	Detail::TWidgetTestAccess::AfterRetrieve(nullptr);
	CustomRetrieval = {};
	CHECK(!F.App.GetLastException());
	F.Form->Visible = false;
	F.Form->Realize();
	const TComponentRef<TPanel> ClientRef(Client);
	Probe.OnResize = [&]
	{
		F.Form->Erase(Client);
	};
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = Geometry.Width.value() + 1;
		Host.SetGeometry(Geometry);
	}
	CHECK(!ClientRef && !Probe.GetParent() && !F.App.GetLastException());
	Probe.OnResize = {};
	Probe.Align = TAlign::None;
	Probe.Parent = &Host;
	Probe.Realize();
	Probe.OnInput = []
	{
		throw std::runtime_error("Custom input callback failure");
	};
	NativeSendMessage(Probe.GetHandle(), WM_CHAR, L'X', 0);
	CHECK(F.App.GetLastException() && F.App.Run(*F.Form) == 1);
	CHECK(Detail::TLayoutTestAccess::FailureState(*F.Form).Quiescent);
}

// A hidden aligned control keeps out of Runtime layout and keeps its authored
// projection there. The Design projection shows it, so Design layout aligns it.
void HiddenAlignedLayout(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
	Shell->Visible = false;
	auto& Canvas = Shell->Create<TDesignSurface>();
	Canvas.Parent = Shell.get();
	Canvas.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 700, 520 });
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Form->Visible = false;
	Form->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 640, 480 } });
	auto& Host = Form->Create<TPanel>();
	Host.Parent = Form.get();
	Host.SetGeometry(Dcl::TChildGeometry{ { 20, 30 }, 480, 320 });
	auto& Hidden = Form->Create<TPanel>();
	Hidden.Parent = &Host;
	Hidden.SetGeometry(Dcl::TChildGeometry{ { 7, 9 }, 45, 30 });
	Hidden.Align = TAlign::Top;
	Hidden.Visible = false;
	auto& Sibling = Form->Create<TPanel>();
	Sibling.Parent = &Host;
	Sibling.SetGeometry(Dcl::TChildGeometry{ { 10, 12 }, 49, 40 });
	Sibling.Align = TAlign::Top;
	const bool Design = Mode.GetCreationMode() == TCreationMode::Design;
	if (Design)
	{
		Shell->Realize();
		Canvas.Attach(*Form);
		Canvas.RefreshView();
	}
	else
		Form->Realize();
	unsigned Notifications = 0;
	if (Design)
	{
		Host.GetOnResize().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Notifications;
			});
		Host.GetOnMouseWheel().BindRuntime(*Form,
			[&](TComponent&, const TMouseWheelArgs&, bool&)
			{
				++Notifications;
			});
		Host.GetOnContextPopup().BindRuntime(*Form,
			[&](TComponent&, const TContextPopupArgs&, bool&)
			{
				++Notifications;
			});
		NativeSendMessage(Host.GetHandle(), WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
		NativeSendMessage(Host.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Host.GetHandle()), 0);
		Host.SetGeometry(TChildGeometry{ { 20, 30 }, 490, 320 });
		Host.SetGeometry(TChildGeometry{ { 20, 30 }, 480, 320 });
		CHECK(Notifications == 0);
	}

	const auto Bounds = [](TControl& C)
	{
		return C.GetNativeBounds().value();
	};
	CHECK(Hidden.HandleAllocated() && Sibling.HandleAllocated());
	CHECK(Bounds(Hidden) == (Design ? NativeBounds(Hidden, { 0, 0, 480, 30 }) : NativeBounds(Hidden, { 7, 9, 45, 30 })));
	CHECK(Bounds(Sibling) == NativeBounds(Sibling, { 0, Design ? 30 : 0, 480, 40 }));
	Hidden.Visible = true;
	CHECK(Bounds(Hidden) == NativeBounds(Hidden, { 0, 0, 480, 30 }) && Bounds(Sibling) == NativeBounds(Sibling, { 0, 30, 480, 40 }));
	Hidden.Visible = false;
	CHECK(Bounds(Sibling) == NativeBounds(Sibling, { 0, Design ? 30 : 0, 480, 40 }));
	if (Design)
		CHECK(Bounds(Hidden) == NativeBounds(Hidden, { 0, 0, 480, 30 }));
	Hidden.SetGeometry(Dcl::TChildGeometry{ { 7, 9 }, 45, 50 });
	CHECK(Bounds(Sibling) == NativeBounds(Sibling, { 0, Design ? 50 : 0, 480, 40 }));
	if (Design)
		CHECK(Bounds(Hidden) == NativeBounds(Hidden, { 0, 0, 480, 50 }));
	// Leaving alignment places a control at its authored geometry, hidden or shown.
	Hidden.Align = TAlign::None;
	CHECK(Bounds(Hidden) == NativeBounds(Hidden, { 7, 9, 45, 50 }) && Bounds(Sibling) == NativeBounds(Sibling, { 0, 0, 480, 40 }));
	Sibling.Align = TAlign::None;
	CHECK(Bounds(Sibling) == NativeBounds(Sibling, { 10, 12, 49, 40 }));
	if (Design)
		Canvas.Detach();
	else
		Form->ReleaseHandle();
	CHECK(!Form->HandleAllocated() && !App.GetLastException());
	std::printf("LAYOUT_HIDDEN_ALIGNED mode=%u participates=%d\n", static_cast<unsigned>(Mode.GetCreationMode()), Design);
}
