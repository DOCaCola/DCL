// Probe: the processor grid and resource list layout, one batch each per refresh, run at an
// accelerated rate. Reports the time per frame, private bytes and threads so cache growth shows.
void TrendBatchMemory(int Frames, TTrendRendering Mode, TDpi Dpi)
{
	TTrendStyle Style;
	Style.Rendering = Mode;
	Style.GridRows = 10;
	Style.Series[0] = { TRgbColor{ 17, 125, 187 }, TRgbColor{ 55, 191, 238 }, true, TTrendLineStyle::Solid, 1, 30 };
	std::vector<TTrendHistory> Histories(15, TTrendHistory(1));
	std::uint32_t Seed = 1;
	const auto Sample = [&]
	{
		Seed = Seed * 1664525u + 1013904223u;
		return static_cast<float>(Seed >> 8) / static_cast<float>(1u << 24) * 100.f;
	};
	TPaintedMemoryDc Grid(380, 600), List(220, 528);
	TTrendRenderer Cells, Rows;
	const auto Private = []
	{
		PROCESS_MEMORY_COUNTERS_EX Counters{ sizeof(Counters) };
		GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&Counters), sizeof(Counters));
		return Counters.PrivateUsage / 1024;
	};
	LARGE_INTEGER Frequency{}, Start{}, Now{};
	QueryPerformanceFrequency(&Frequency);
	QueryPerformanceCounter(&Start);
	for (int Frame = 0; Frame < Frames; ++Frame)
	{
		for (auto& History : Histories)
			History.Push(std::array{ Sample() });
		{
			auto Batch = Cells.Begin(Grid.Get(), { 0, 0, 380, 600 }, Mode, Dpi);
			for (int Cell = 0; Cell < 8; ++Cell)
			{
				const LONG X = 4 + (Cell % 2) * 186, Y = 4 + (Cell / 2) * 146;
				Batch.Paint({ X, Y, X + 180, Y + 140 }, Histories[Cell], Style);
			}
			Batch.End();
		}
		{
			auto Batch = Rows.Begin(List.Get(), { 0, 0, 220, 528 }, Mode, Dpi);
			for (int Row = 0; Row < 7; ++Row)
			{
				const LONG Y = 8 + Row * 72;
				Batch.Paint({ 150, Y, 214, Y + 40 }, Histories[8 + Row], Style);
			}
			Batch.End();
		}
		if (Frame % 1000 == 0 || (Frame < 1000 && Frame % 100 == 0) || Frame + 1 == Frames)
		{
			int Threads = 0;
			const auto Snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
			THREADENTRY32 Entry{ sizeof(Entry) };
			for (BOOL More = Thread32First(Snapshot, &Entry); More; More = Thread32Next(Snapshot, &Entry))
				Threads += Entry.th32OwnerProcessID == GetCurrentProcessId();
			CloseHandle(Snapshot);
			QueryPerformanceCounter(&Now);
			const double Average = 1000. * (Now.QuadPart - Start.QuadPart) / Frequency.QuadPart / (Frame + 1);
			std::printf("TREND_BATCH_MEMORY frame=%d dpi=%u ms_per_frame=%.3f private_kb=%zu threads=%d d2d=%d gdiplus=%d\n", Frame, Dpi.Value,
				Average, Private(), Threads, GetModuleHandleW(L"d2d1.dll") != nullptr, GetModuleHandleW(L"gdiplus.dll") != nullptr);
		}
	}
}

void ResizePaint()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "ResizeForm";
	auto& Graph = Form.Create<TTrendGraph>();
	Graph.Name = "Graph";
	Graph.Parent = &Form;
	Graph.GridRows = 0;
	Graph.GridSpacingSamples = 0;
	auto& Panel = Form.Create<TPanel>();
	Panel.Name = "Panel";
	Panel.Parent = &Form;
	Panel.BevelOuter = TPanelBevel::Raised;
	Panel.ShowCaption = false;
	Panel.SetGeometry(TChildGeometry{ { 0, 60 }, 80, 40 });
	Graph.SetGeometry(TChildGeometry{ { 0, 0 }, 80, 40 });
	Form.Show(SW_SHOWNOACTIVATE);
	CHECK(RedrawWindow(Form.GetHandle(), nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN));

	const std::unique_ptr<std::remove_pointer_t<HRGN>, decltype(&DeleteObject)> Damage(CreateRectRgn(0, 0, 0, 0), DeleteObject);
	CHECK(Damage);
	// Preserve the old pixels and repaint only the actual resize damage into the DIB.
	for (TWinControl* Control : std::array<TWinControl*, 2>{ &Graph, &Panel })
	{
		const auto Window = Control->GetHandle();
		RECT Old{};
		CHECK(GetClientRect(Window, &Old));
		TPaintedMemoryDc Image(Old.right * 3, Old.bottom * 2);
		const auto Print = [&]
		{
			NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT);
		};
		Print();
		const int Y = Old.bottom / 2;
		const auto Interior = Image.Pixel(Old.right / 4, Y);
		const auto Boundary = Image.Pixel(Old.right - 1, Y);
		CHECK(Interior != Boundary);
		CHECK(ValidateRect(Window, nullptr));
		auto Size = std::get<TChildGeometry>(Control->GetGeometry());
		Size.Width = 160;
		Size.Height = 50;
		Control->SetGeometry(Size);
		RECT Client{};
		CHECK(GetClientRect(Window, &Client));
		CHECK(GetUpdateRgn(Window, Damage.get(), FALSE) == SIMPLEREGION);
		RECT Bounds{};
		CHECK(GetRgnBox(Damage.get(), &Bounds) == SIMPLEREGION && EqualRect(&Bounds, &Client));
		CHECK(SelectClipRgn(Image.Get(), Damage.get()) != ERROR);
		Print();
		SelectClipRgn(Image.Get(), nullptr);
		CHECK(Image.Pixel(Old.right - 1, Y) == Interior);
		CHECK(Image.Pixel(Client.right - 1, Y) == Boundary);
	}

	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	CHECK(Save().find("FullRepaint") == std::string::npos);
	Panel.FullRepaint = false;
	const auto Bytes = Save();
	auto Loaded = LoadForm(Lease.Ui(), Bytes);
	CHECK(!dynamic_cast<TPanel&>(*Loaded.GetRoot().FindComponent("Panel")).FullRepaint);
	const auto Window = Panel.GetHandle();
	RECT Old{};
	CHECK(GetClientRect(Window, &Old));
	CHECK(RedrawWindow(Form.GetHandle(), nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN));
	Panel.SetGeometry(TChildGeometry{ { 0, 120 }, 200, 50 });
	CHECK(GetUpdateRgn(Window, Damage.get(), FALSE) == SIMPLEREGION);
	CHECK(PtInRegion(Damage.get(), Old.right - 1, Old.bottom / 2));
	CHECK(!PtInRegion(Damage.get(), Old.right / 2, Old.bottom / 2));
	Panel.Caption = L"Centered";
	Panel.ShowCaption = true;
	CHECK(ValidateRect(Window, nullptr));
	Panel.SetGeometry(TChildGeometry{ { 0, 120 }, 200, 64 });
	RECT Client{}, Bounds{};
	CHECK(GetClientRect(Window, &Client));
	CHECK(GetUpdateRgn(Window, Damage.get(), FALSE) == SIMPLEREGION);
	CHECK(GetRgnBox(Damage.get(), &Bounds) == SIMPLEREGION && EqualRect(&Bounds, &Client));
}

// Line and fill reach both sample edge columns: the inner edge of the frame when
// the history covers the plot, and the first sample's column when it does not.
void TrendFillEdges()
{
	TTrendStyle Style;
	Style.Scale = { TTrendScaleMode::Fixed, 0, 100 };
	Style.VisibleSamples = 5;
	Style.GridSpacingSamples = 0;
	Style.GridRows = 1;
	Style.BackgroundColor = TRgbColor{ 250, 250, 250 };
	Style.FrameColor = TRgbColor{ 8, 10, 12 };
	Style.Series = { { TRgbColor{ 20, 30, 200 }, TRgbColor{ 60, 160, 90 }, true, TTrendLineStyle::Solid, 1 } };
	TTrendHistory Full(1), Partial(1);
	for (int I = 0; I < 5; ++I)
		Full.Push(std::array{ 50.f });
	for (int I = 0; I < 3; ++I)
		Partial.Push(std::array{ 50.f });
	auto Env = Detail::ReadNativeColorEnvironment();
	Env.HighContrast = false;
	const auto Near = [](COLORREF A, COLORREF B)
	{
		return std::abs(GetRValue(A) - GetRValue(B)) <= 3 && std::abs(GetGValue(A) - GetGValue(B)) <= 3 && std::abs(GetBValue(A) - GetBValue(B)) <= 3;
	};
	TTrendRenderer Renderer;
	for (const auto Mode : { TTrendRendering::Aliased, TTrendRendering::Antialiased })
	{
		Style.Rendering = Mode;
		for (const int Opacity : { 100, 30 })
		{
			Style.Series.front().FillOpacity = Opacity;
			const auto Fill = RGB((60 * Opacity + 250 * (100 - Opacity)) / 100, (160 * Opacity + 250 * (100 - Opacity)) / 100,
				(90 * Opacity + 250 * (100 - Opacity)) / 100);
			for (const unsigned Resolution : { 96u, 144u, 192u })
			{
				const TDpi Dpi(Resolution);
				const auto Size = LogicalToPixels(TLogicalSize{ 81, 41 }, Dpi);
				const RECT Bounds{ 0, 0, Size.Width, Size.Height };
				const int Row = Size.Height - 3;
				const int Width = Size.Width - 3;
				for (const bool Batched : { false, true })
				{
					for (const auto* History : { &Full, &Partial })
					{
						TPaintedMemoryDc Image(Size.Width, Size.Height);
						if (Batched)
						{
							auto Batch = Renderer.Begin(Image.Get(), Bounds, Mode, Dpi);
							Batch.Paint(Bounds, *History, Style);
							Batch.End();
						}
						else
							Detail::TTrendPaintAccess::Paint(Renderer, Image.Get(), Bounds, *History, Style, Dpi, Env);
						const int First = Size.Width - 2 - MulDiv(static_cast<int>(History->Count()) - 1, Width, Style.VisibleSamples - 1);
						CHECK(Image.Pixel(0, Row) == RGB(8, 10, 12) && Image.Pixel(Size.Width - 1, Row) == RGB(8, 10, 12));
						CHECK(Near(Image.Pixel(First, Row), Fill) && Near(Image.Pixel(Size.Width - 2, Row), Fill));
						if (First > 1)
							CHECK(Image.Pixel(First - 1, Row) == RGB(250, 250, 250));
					}
				}
			}
		}
	}
}

// Compare complete RGB images against a fresh renderer, including on a reused control bitmap.
void TrendScrollingPixels()
{
	TTrendStyle Style;
	Style.VisibleSamples = 24;
	Style.GridSpacingSamples = 5;
	Style.Series = { { TRgbColor{ 18, 30, 80 }, TRgbColor{ 55, 191, 238 }, true, TTrendLineStyle::Solid, 2, 30 },
		{ TRgbColor{ 180, 90, 45 }, TRgbColor{ 215, 165, 90 }, true, TTrendLineStyle::Solid, 1, 45 } };
	Style.ReferenceLine = TTrendReferenceLine{ 92, TSystemColor::GrayText, L"Target", TSystemColor::WindowText };
	TTrendRenderer Renderer;
	auto Source = std::make_shared<TTrendHistory>(2, 24);
	auto& History = *Source;
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Graph = Form.Create<TTrendGraph>();
	auto& Book = Form.Create<TNotebook>();
	Book.Align = TAlign::Client;
	Book.Parent = &Form;
	auto& Page = Book.AddPage(L"Chart");
	Book.AddPage(L"Other");
	auto& Host = Form.Create<TPanel>();
	Host.Parent = &Page;
	Host.Align = TAlign::Client;
	Graph.Parent = &Host;
	Graph.SetGeometry(TChildGeometry{ { 0, 0 }, 95, 72 });
	Graph.VisibleSamples = Style.VisibleSamples;
	Graph.GridSpacingSamples = Style.GridSpacingSamples;
	Graph.Series = Style.Series;
	Graph.ReferenceLine = Style.ReferenceLine;
	Style.Font = TExplicitFont{ L"Segoe UI", 8 * 64, FW_NORMAL };
	Graph.Font = Style.Font;
	Graph.SetHistory(Source);
	Form.Show(SW_SHOWNOACTIVATE);
	RECT Client{};
	CHECK(GetClientRect(Graph.GetHandle(), &Client));
	TPaintedMemoryDc ControlCopy(Client.right, Client.bottom), ControlExpected(Client.right, Client.bottom);
	const RECT Device{ 0, 0, 290, 90 };
	RECT First{ 5, 5, 100, 77 }, Second{ 81, 14, 201, 88 };
	TPaintedMemoryDc Actual(290, 90), Expected(290, 90);
	std::array<HBITMAP, 2> PreviousSurfaces{};
	for (int I = 0; I < 52; ++I)
	{
		if (I == 34)
		{
			// The same ring object can receive unrelated samples with a consecutive version.
			TTrendHistory Other(2, 24);
			for (std::uint64_t N = 0; N < History.Version(); ++N)
				Other.Push(std::array{ 9.f, 31.f });
			History = Other;
		}
		if (I == 39)
			Second.right += 3;
		if (I == 43)
		{
			Style.Scale = { TTrendScaleMode::Automatic, 0, 25 };
			Graph.Scale = Style.Scale;
		}
		if (I == 47)
		{
			Style.ReferenceLine->Label = L"New target";
			Graph.ReferenceLine = Style.ReferenceLine;
		}
		const TDpi Dpi(I < 30 ? 96 : I < 47 ? 144 : 192);
		History.Push(std::array{ static_cast<float>((I * 23) % 97), static_cast<float>((I * 43) % 103) });
		const auto Paper = RGB(4, I, 14);
		Actual.Fill(Paper);
		Expected.Fill(Paper);
		TTrendRenderer Fresh;
		{
			auto Batch = Renderer.Begin(Actual.Get(), Device, Style.Rendering, Dpi);
			for (const auto& Bounds : { First, Second })
			{
				Batch.Paint(Bounds, History, Style);
				Fresh.Paint(Expected.Get(), Bounds, History, Style, Dpi);
			}
		}
		CHECK(Actual.Equals(Expected));
		for (std::size_t Slot = 0; Slot < PreviousSurfaces.size(); ++Slot)
		{
			const auto Current = Detail::TTrendPaintAccess::ReferenceBitmap(Renderer, Slot);
			CHECK(Current);
			if (I && (Slot == 0 || I != 39))
				CHECK(Current == PreviousSurfaces[Slot]);
			PreviousSurfaces[Slot] = Current;
		}
		CHECK(PreviousSurfaces[0] != PreviousSurfaces[1]);
		Graph.HistoryChanged();
		NativeSendMessage(Graph.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(ControlCopy.Get()), PRF_CLIENT);
		Fresh.Paint(ControlExpected.Get(), Client, History, Style, *Graph.GetWindowDpi());
		CHECK(ControlCopy.Equals(ControlExpected));
	}
	Style.ReferenceLine.reset();
	Renderer.Paint(Actual.Get(), First, History, Style, TDpi(96));
	CHECK(!Detail::TTrendPaintAccess::ReferenceBitmap(Renderer, 0));
	CHECK(!Detail::TTrendPaintAccess::ReferenceBitmap(Renderer, 1));
	const auto Retained = [&]
	{
		return Detail::TTrendPaintAccess::RetainedPixels(Graph);
	};
	CHECK(Retained() == static_cast<std::size_t>(Client.right) * Client.bottom * sizeof(DWORD));
	for (const bool HidePage : { true, false })
	{
		if (HidePage)
			Book.PageIndex = 1;
		else
			Host.Visible = false;
		CHECK(!IsWindowVisible(Graph.GetHandle()) && Retained() == 0);
		NativeSendMessage(Graph.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(ControlCopy.Get()), PRF_CLIENT);
		CHECK(Retained() == 0 && ControlCopy.Equals(ControlExpected));
		if (HidePage)
			Book.PageIndex = 0;
		else
			Host.Visible = true;
		CHECK(UpdateWindow(Graph.GetHandle()) && Retained() > 0);
	}

	TTrendStyle Small;
	Small.VisibleSamples = 60;
	// Exercise separated repair columns as well as a width at which a full redraw is cheaper.
	for (const int Width : { 60, 413, 1261, 1267 })
	{
		TTrendRenderer Cached;
		TTrendHistory Samples(1, 60);
		Small.ReferenceLine.reset();
		const RECT Bounds{ 0, 0, Width, 32 };
		TPaintedMemoryDc Scrolled(Width, 32), Full(Width, 32);
		for (int I = 0; I < 75; ++I)
		{
			if (I == 67)
				Small.ReferenceLine = TTrendReferenceLine{ 42, TSystemColor::GrayText, L"", TSystemColor::WindowText };
			Samples.Push(std::array{ float((I * 23) % 97) });
			Cached.Paint(Scrolled.Get(), Bounds, Samples, Small, TDpi(96));
			TTrendRenderer{}.Paint(Full.Get(), Bounds, Samples, Small, TDpi(96));
			CHECK(Scrolled.Equals(Full));
		}
		CHECK(Detail::TTrendPaintAccess::HasScrollImage(Cached) == (Width != 1267));
	}
}

// A retained batch must give the same pixels as drawing the cells in order on a fresh DC.
void TrendImagePixels()
{
	const TPixelSize Size{ 222, 91 };
	const RECT Client{ 0, 0, Size.Width, Size.Height };
	for (const auto Mode : { TTrendRendering::Aliased, TTrendRendering::Antialiased })
	{
		for (const unsigned Resolution : { 96u, 144u, 192u })
		{
			const TDpi Dpi(Resolution);
			TTrendImage Image;
			CHECK(Image.Resize(Size));
			CHECK(!Image.Resize(Size));
			const auto Paper = RGB(91, 13, 69);
			Image.Clear(Paper);
			TPaintedMemoryDc Expected(Size.Width, Size.Height), Actual(Size.Width, Size.Height);
			TTrendStyle Style;
			Style.Rendering = Mode;
			Style.VisibleSamples = 24;
			Style.GridSpacingSamples = 3;
			Style.Series[0].FillOpacity = 30;
			TTrendHistory History(1, 24);
			for (int I = 0; I < 24; ++I)
				History.Push(std::array{ float((I * 13) % 97) });
			for (int Frame = 0; Frame < 7; ++Frame)
			{
				History.Push(std::array{ float(33 + Frame * 7) });
				Expected.Fill(Paper);
				TTrendRenderer Oracle;
				auto Batch = Image.Begin(Mode, Dpi);
				for (const auto Bounds : { RECT{ 3, 5, 98, 71 }, RECT{ 103, 1, 218, 89 }, RECT{ 70, 29, 122, 79 }, RECT{ 4, 80, 5, 88 } })
				{
					// Start with two disjoint cells, then draw across both while their histories advance.
					if (Bounds.left == 70 && Frame < 3)
						continue;
					auto Cell = Style;
					if (Bounds.left == 103)
						Cell.ReferenceLine = TTrendReferenceLine{ 42, TSystemColor::GrayText, L"Target", TSystemColor::WindowText };
					if (Bounds.left == 70)
					{
						Cell.Series[0].LineStyle = TTrendLineStyle::Dashed;
						Cell.ShowFrame = false;
					}
					const auto Before = Detail::TTrendPaintAccess::CreatedDibs();
					Batch.Paint(Bounds, History, Cell);
					CHECK(Detail::TTrendPaintAccess::CreatedDibs() == Before);
					Oracle.Paint(Expected.Get(), Bounds, History, Cell, Dpi);
				}
				Batch.End();
				Image.Present(Actual.Get(), Client);
				CHECK(Actual.Equals(Expected));
			}
			CHECK(Detail::TTrendPaintAccess::RetainedPixels(Image) == static_cast<std::size_t>(Size.Width * Size.Height * 4));
			Actual.Fill(RGB(0, 1, 2));
			Image.Present(Actual.Get(), { 21, 21, 36, 36 });
			CHECK(Actual.Pixel(20, 21) == RGB(0, 1, 2) && Actual.Pixel(36, 35) == RGB(0, 1, 2));
			CHECK(Actual.Pixel(21, 21) == Expected.Pixel(21, 21) && Actual.Pixel(35, 35) == Expected.Pixel(35, 35));
			CHECK(Image.Resize({ 31, 15 }));
			Image.Clear(Paper);
			Image.Present(Actual.Get(), Client);
			CHECK(Actual.Pixel(30, 14) == Paper && Actual.Pixel(31, 14) == RGB(0, 1, 2));
			Image.Reset();
			CHECK(Detail::TTrendPaintAccess::RetainedPixels(Image) == 0);
		}
	}
}

void TrendGraph()
{
	TrendImagePixels();
	TrendScrollingPixels();
	ResizePaint();
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			TTrendHistory Invalid(0);
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			TTrendHistory Invalid(1, 1);
		}));
	{
		TTrendHistory Many(6, 2);
		Many.Push(std::array{ 1.f, 2.f, 3.f, 4.f, 5.f, 600.f });
		Many.Push(std::array{ 2.f, 3.f, 4.f, 5.f, 6.f, 700.f });
		TTrendStyle Lines;
		Lines.Series.resize(6);
		Lines.Scale = { TTrendScaleMode::Automatic, 0, 1 };
		CHECK(TrendScaleMaximum(Many, Lines) >= 700);
		TPaintedMemoryDc Image(120, 72);
		TTrendRenderer Painter;
		for (auto Mode : { TTrendRendering::Aliased, TTrendRendering::Antialiased })
		{
			Lines.Rendering = Mode;
			Painter.Paint(Image.Get(), { 0, 0, 120, 72 }, Many, Lines, TDpi(96));
		}
	}
	auto History = std::make_shared<TTrendHistory>(2, 3);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			History->Push(std::array{ 1.f });
		}));
	for (float V : { 3.f, 220.f, 12.f, 20.f })
		History->Push(std::array{ V, 900.f });
	CHECK(History->Count() == 3 && History->Capacity() == 3 && History->Version() == 4);
	CHECK(History->Sample(0, 0) == 220 && History->Sample(0, 2) == 20 && History->Sample(1, 1) == 900);
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			History->Sample(2, 0);
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			History->Sample(1, 3);
		}));
	TTrendStyle Style;
	Style.Scale = { TTrendScaleMode::Automatic, -2.5, 1.25 };
	Style.VisibleSamples = 3;
	CHECK(TrendScaleMaximum(*History, Style) == 500);
	Style.VisibleSamples = 2;
	CHECK(TrendScaleMaximum(*History, Style) == 20);
	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "Trends";
	auto& Graph = F.Create<TTrendGraph>();
	Graph.Name = "Cpu";
	Graph.Parent = &F;
	Graph.SetHistory(History);
	Graph.VisibleSamples = 2;
	std::vector<double> Changes;
	Graph.GetOnScaleChange().BindRuntime(F,
		[&](TComponent&, double Maximum)
		{
			Changes.push_back(Maximum);
		});
	Graph.Scale = Style.Scale;
	Graph.HistoryChanged();
	History->Push(std::array{ 21.f, 900.f });
	Graph.HistoryChanged();
	History->Push(std::array{ 0.f, 900.f });
	History->Push(std::array{ 0.f, 900.f });
	Graph.HistoryChanged();
	CHECK((Changes == std::vector<double>{ 20, 50, 2 }));
	CHECK(Graph.EffectiveMaximum == 2);
	Graph.GetOnScaleChange().Clear();
	Graph.AccessibleValue = TExplicitAccessibleText{ L"CPU 12 percent" };
	Graph.AccessibleName = TExplicitAccessibleText{ L"Processor" };
	F.Realize();
	const auto Raw = NativeAccessibleRaw(Graph);
	VARIANT Name{};
	CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"Processor");
	VariantClear(&Name);
	VARIANT Role{};
	CHECK(Raw->GetPropertyValue(UIA_ControlTypePropertyId, &Role) == S_OK && Role.vt == VT_I4 && Role.lVal == UIA_ImageControlTypeId);
	VariantClear(&Role);
	const auto Value = NativeAccessiblePattern<IValueProvider>(*Raw.Get(), UIA_ValuePatternId);
	BOOL ReadOnly = FALSE;
	BSTR Summary = nullptr;
	CHECK(Value && Value->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly);
	CHECK(Value->get_Value(&Summary) == S_OK && std::wstring_view(Summary) == L"CPU 12 percent");
	SysFreeString(Summary);
	TTrendRenderer Renderer;
	{
		TPaintedMemoryDc Image(20, 20);
		TTrendStyle Colors;
		Colors.GridRows = Colors.GridSpacingSamples = 0;
		TTrendHistory Empty(1);
		for (auto Mode : { TColorMode::Light, TColorMode::Dark, TColorMode::Light })
		{
			Lease.App().SetColorMode(Mode);
			Renderer.Paint(Image.Get(), { 0, 0, 20, 20 }, Empty, Colors, TDpi(96));
			CHECK(Image.Pixel(5, 5) == ::Dcl::SystemColor(COLOR_WINDOW));
		}
	}
	Style.Scale = { TTrendScaleMode::Fixed, 0, 100 };
	Style.VisibleSamples = 5;
	Style.GridSpacingSamples = 0;
	Style.GridRows = 2;
	Style.BackgroundColor = TRgbColor{ 2, 4, 6 };
	Style.GridColor = TRgbColor{ 100, 110, 120 };
	Style.FrameColor = TRgbColor{ 8, 10, 12 };
	Style.Series = { { TRgbColor{ 220, 30, 40 }, TRgbColor{ 70, 80, 90 }, true, TTrendLineStyle::Solid, 2 } };
	TTrendHistory Flat(1);
	for (int I = 0; I < 3; ++I)
		Flat.Push(std::array{ 75.f });
	auto Env = Detail::ReadNativeColorEnvironment();
	Env.HighContrast = false;
	const auto Near = [](COLORREF A, COLORREF B)
	{
		return std::abs(GetRValue(A) - GetRValue(B)) <= 3 && std::abs(GetGValue(A) - GetGValue(B)) <= 3 && std::abs(GetBValue(A) - GetBValue(B)) <= 3;
	};
	for (unsigned Resolution : { 96u, 144u, 192u })
	{
		const TDpi Dpi(Resolution);
		const auto Size = LogicalToPixels(TLogicalSize{ 81, 41 }, Dpi);
		TPaintedMemoryDc Image(Size.Width, Size.Height);
		const RECT Area{ 0, 0, Size.Width, Size.Height };
		Style.Rendering = TTrendRendering::Aliased;
		Detail::TTrendPaintAccess::Paint(Renderer, Image.Get(), Area, Flat, Style, Dpi, Env);
		CHECK(Image.Pixel(0, 0) == RGB(8, 10, 12));
		CHECK(Image.Pixel(Size.Width / 4, Size.Height / 3) == RGB(2, 4, 6));
		CHECK(Image.Pixel(3 * Size.Width / 4, 3 * Size.Height / 4) == RGB(70, 80, 90));
		int InkRows = 0;
		for (int Y = 0; Y < Size.Height; ++Y)
			if (Image.Pixel(3 * Size.Width / 4, Y) == RGB(220, 30, 40))
				++InkRows;
		CHECK(InkRows == LogicalToPixels(TLogicalSize{ 2, 2 }, Dpi).Height);
		const int LineY = Size.Height - 2 - std::lround(.75 * (Size.Height - 3));
		CHECK(Image.Pixel(Size.Width - 2, LineY) == RGB(220, 30, 40));
		Style.Rendering = TTrendRendering::Antialiased;
		TPaintedMemoryDc Smooth(Size.Width, Size.Height);
		Detail::TTrendPaintAccess::Paint(Renderer, Smooth.Get(), Area, Flat, Style, Dpi, Env);
		const int GridY = 1 + MulDiv(1, Size.Height - 3, 2);
		for (const POINT P :
			std::array<POINT, 5>{ { { 0, 0 }, { 2, 3 }, { 3, GridY }, { 3 * Size.Width / 4, LineY }, { 3 * Size.Width / 4, 3 * Size.Height / 4 } } })
			CHECK(Near(Smooth.Pixel(P.x, P.y), Image.Pixel(P.x, P.y)));
	}
	auto Marked = Style;
	Marked.VisibleSamples = 3;
	Marked.Series.front().FillOpacity = 30;
	Marked.Font = TExplicitFont{ L"Segoe UI", 8 * 64, FW_NORMAL };
	const TTrendHistory Empty(1);
	for (auto Mode : { TTrendRendering::Aliased, TTrendRendering::Antialiased })
	{
		Marked.Rendering = Mode;
		for (unsigned Resolution : { 96u, 144u })
		{
			const TDpi Dpi(Resolution);
			const auto Size = LogicalToPixels(TLogicalSize{ 110, 67 }, Dpi);
			const RECT Bounds{ 0, 0, Size.Width, Size.Height };
			TPaintedMemoryDc Image(Size.Width, Size.Height);
			for (double Percent : { 70., 95. })
			{
				Marked.ShowFrame = Percent == 70;
				Marked.ReferenceLine = TTrendReferenceLine{ Percent, TRgbColor{ 25, 115, 230 }, L"80 MB/s", TRgbColor{ 0, 200, 30 } };
				Detail::TTrendPaintAccess::Paint(Renderer, Image.Get(), Bounds, Empty, Marked, Dpi, Env);
				const int Y = int(std::floor((Size.Height - 1) * (100 - Percent) / 100));
				const int Inset = LogicalToPixels(TLogicalSize{ 1, 0 }, Dpi).Width;
				const auto Ink = RGB(25, 115, 230);
				CHECK(Image.Pixel(Inset, Y) == Ink && Image.Pixel(Size.Width - 1 - Inset, Y) == Ink);
				CHECK(Image.Pixel(Inset - 1, Y) != Ink && Image.Pixel(Size.Width - Inset, Y) != Ink);
				auto LineOnly = Marked;
				LineOnly.ReferenceLine->Label.clear();
				TPaintedMemoryDc Expected(Size.Width, Size.Height);
				Detail::TTrendPaintAccess::Paint(Renderer, Expected.Get(), Bounds, Empty, LineOnly, Dpi, Env);
				Detail::TNativeFontPool Fonts;
				Detail::TNativeFontSelection Selected(Expected.Get(), Fonts.Prepare(Marked.Font, Dpi));
				constexpr wchar_t Text[] = L"80 MB/s";
				SIZE Extent{};
				CHECK(GetTextExtentPoint32W(Expected.Get(), Text, 7, &Extent));
				const int Gap = LogicalToPixels(TLogicalSize{ 3, 0 }, Dpi).Width;
				const int X = Size.Width - 1 - LogicalToPixels(TLogicalSize{ 4, 0 }, Dpi).Width - Extent.cx;
				const int Top = Percent == 70 ? Y - Gap - Extent.cy : Y + Gap;
				SetBkMode(Expected.Get(), TRANSPARENT);
				SetTextColor(Expected.Get(), RGB(0, 200, 30));
				CHECK(TextOutW(Expected.Get(), X, Top, Text, 7));
				CHECK(Expected.Equals(Image));
				if (Percent == 70)
				{
					Detail::TTrendPaintAccess::Paint(Renderer, Image.Get(), Bounds, Flat, Marked, Dpi, Env);
					CHECK(Near(Image.Pixel(Size.Width / 2, Y), RGB(39, 105, 188)));
				}
			}
			Marked.ReferenceLine->Percent = 100;
			Detail::TTrendPaintAccess::Paint(Renderer, Image.Get(), Bounds, Empty, Marked, Dpi, Env);
			CHECK(Image.Pixel(12, 1) == RGB(2, 4, 6));
		}
	}
	// A diagonal through white contains intermediate coverage only with antialiasing.
	TTrendHistory Slope(1, 2);
	Slope.Push(std::array{ 22.f });
	Slope.Push(std::array{ 85.f });
	auto EdgeStyle = Style;
	EdgeStyle.BackgroundColor = TRgbColor{ 255, 255, 255 };
	EdgeStyle.Series = { { TRgbColor{ 0, 0, 0 } } };
	EdgeStyle.VisibleSamples = 2;
	EdgeStyle.GridRows = 0;
	EdgeStyle.ShowFrame = false;
	for (unsigned Resolution : { 96u, 144u, 192u })
	{
		const TDpi Dpi(Resolution);
		const auto Size = LogicalToPixels(TLogicalSize{ 81, 41 }, Dpi);
		const RECT Inset{ 3, 2, Size.Width - 3, Size.Height - 1 };
		TPaintedMemoryDc Edge(Size.Width, Size.Height), Rebuilt(Size.Width, Size.Height);
		for (auto* Dest : { &Edge, &Rebuilt })
		{
			Dest->Fill(RGB(9, 8, 7));
			Detail::TTrendPaintAccess::Paint(Renderer, Dest->Get(), Inset, Slope, EdgeStyle, Dpi, Env);
			Renderer.Reset();
		}
		CHECK(Edge.Equals(Rebuilt) && Edge.Pixel(2, 2) == RGB(9, 8, 7));
		bool Partial = false;
		for (int Y = Inset.top; Y < Inset.bottom; ++Y)
		{
			const auto Ink = GetRValue(Edge.Pixel(Size.Width / 2, Y));
			if (Ink > 3 && Ink < 252)
				Partial = true;
		}
		CHECK(Partial);
	}
	// A dashed second series leaves gaps along its row while the solid first one stays continuous.
	{
		TTrendHistory Pair(2);
		for (int I = 0; I < 5; ++I)
			Pair.Push(std::array{ 25.f, 75.f });
		auto Dashes = EdgeStyle;
		Dashes.VisibleSamples = 5;
		Dashes.Series = { { TRgbColor{ 0, 0, 0 } }, { TRgbColor{ 0, 0, 0 } } };
		Dashes.Series.back().LineStyle = TTrendLineStyle::Dashed;
		TPaintedMemoryDc Image(81, 41);
		Detail::TTrendPaintAccess::Paint(Renderer, Image.Get(), { 0, 0, 81, 41 }, Pair, Dashes, TDpi(96), Env);
		const int Solid = 40 - std::lround(.25 * 40), Dashed = 40 - std::lround(.75 * 40);
		int Gaps = 0, Inked = 0;
		for (int X = 1; X < 80; ++X)
		{
			CHECK(Image.Pixel(X, Solid) == RGB(0, 0, 0));
			Gaps += Image.Pixel(X, Dashed) == RGB(255, 255, 255);
			Inked += Image.Pixel(X, Dashed) == RGB(0, 0, 0);
		}
		CHECK(Gaps >= 15 && Inked >= 45);
	}
	Env.HighContrast = true;
	TPaintedMemoryDc Contrast(81, 41);
	Style.Series.front().LineStyle = TTrendLineStyle::Dashed;
	for (const auto Mode : { TTrendRendering::Aliased, TTrendRendering::Antialiased })
	{
		Style.Rendering = Mode;
		Detail::TTrendPaintAccess::Paint(Renderer, Contrast.Get(), { 0, 0, 81, 41 }, Flat, Style, TDpi(96), Env);
		const auto System = [&](TSystemColor Color)
		{
			return Detail::ResolveNativeColorToken(Color, Env);
		};
		CHECK(Contrast.Pixel(0, 0) == System(TSystemColor::WindowText));
		CHECK(Contrast.Pixel(62, 30) == System(TSystemColor::Window));
		CHECK(Contrast.Pixel(12, 20) == System(TSystemColor::GrayText));
		CHECK(Near(Contrast.Pixel(43, 10), System(TSystemColor::WindowText)));
		CHECK(Near(Contrast.Pixel(47, 10), System(TSystemColor::Window)));
	}
	Marked.ReferenceLine = TTrendReferenceLine{ 65, TRgbColor{ 25, 115, 230 }, L"", TRgbColor{ 0, 200, 30 } };
	for (auto Mode : { TTrendRendering::Aliased, TTrendRendering::Antialiased })
	{
		Marked.Rendering = Mode;
		Detail::TTrendPaintAccess::Paint(Renderer, Contrast.Get(), { 0, 0, 81, 41 }, Empty, Marked, TDpi(96), Env);
		CHECK(Contrast.Pixel(10, 14) == Detail::ResolveNativeColorToken(TSystemColor::GrayText, Env));
	}
	auto Blended = Style;
	Blended.Series.front().FillColor = TRgbColor{ 55, 191, 238 };
	Blended.BackgroundColor = TRgbColor{ 255, 255, 255 };
	Blended.GridColor = TRgbColor{ 235, 235, 235 };
	Blended.Series.front().FillOpacity = 30;
	const RECT Device{ 3, 2, 183, 43 }, Left{ 3, 2, 84, 43 }, Right{ 102, 2, 183, 43 };
	const auto Untouched = RGB(14, 32, 55);
	for (auto Mode : { TTrendRendering::Aliased, TTrendRendering::Antialiased })
	{
		Blended.Rendering = Mode;
		TPaintedMemoryDc Group(185, 45), Single(185, 45);
		Group.Fill(Untouched);
		Single.Fill(Untouched);
		auto Batch = Renderer.Begin(Group.Get(), Device, Mode, TDpi(96));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Batch.Paint({ 2, 2, 84, 43 }, Flat, Blended);
			}));
		auto Wrong = Blended;
		Wrong.Rendering = Mode == TTrendRendering::Aliased ? TTrendRendering::Antialiased : TTrendRendering::Aliased;
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Batch.Paint(Left, Flat, Wrong);
			}));
		auto Second = Blended;
		Second.Series.front().FillColor = TRgbColor{ 238, 55, 191 };
		Batch.Paint(Left, Flat, Blended);
		Batch.Paint(Right, Flat, Second);
		Batch.End();
		Renderer.Paint(Single.Get(), Left, Flat, Blended, TDpi(96));
		Renderer.Paint(Single.Get(), Right, Flat, Second, TDpi(96));
		CHECK(Group.Equals(Single) && Group.Pixel(93, 20) == Untouched);
		const auto Colors = Detail::ReadNativeColorEnvironment();
		if (!Colors.HighContrast)
		{
			CHECK(Near(Group.Pixel(68, 32), RGB(195, 236, 250)));
			CHECK(Near(Group.Pixel(68, 22), RGB(181, 222, 236)));
			CHECK(Near(Group.Pixel(167, 32), RGB(250, 195, 236)));
		}
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				auto Invalid = Renderer.Begin(Group.Get(), Device, Mode, TDpi(96));
				Wrong = Blended;
				Wrong.Series.front().FillOpacity = 101;
				Invalid.Paint(Left, Flat, Wrong);
			}));
		Blended.Series.front().FillOpacity = 0;
		Detail::TTrendPaintAccess::Paint(Renderer, Single.Get(), Left, Flat, Blended, TDpi(96), {});
		CHECK(Single.Pixel(68, 22) == RGB(235, 235, 235));
		Blended.Series.front().FillOpacity = 30;
	}
	// A clipped, overlapping batch must match presenting each graph in submission order.
	{
		TPaintedMemoryDc Together(120, 80), Separate(120, 80);
		Blended.Rendering = TTrendRendering::Antialiased;
		Marked.Rendering = TTrendRendering::Antialiased;
		Marked.ReferenceLine = TTrendReferenceLine{ 70, TRgbColor{ 25, 115, 230 }, L"70%", TRgbColor{ 0, 200, 30 } };
		const RECT First{ 6, 4, 91, 36 }, Last{ 38, 18, 115, 76 };
		for (auto* Dest : { &Together, &Separate })
		{
			Dest->Fill(Untouched);
			ExcludeClipRect(Dest->Get(), 50, 23, 73, 32);
		}
		auto Batch = Renderer.Begin(Together.Get(), { 0, 0, 120, 80 }, Blended.Rendering, TDpi(96));
		Batch.Paint(First, Flat, Blended);
		Batch.Paint(Last, Flat, Marked);
		Batch.End();
		Renderer.Paint(Separate.Get(), First, Flat, Blended, TDpi(96));
		Renderer.Paint(Separate.Get(), Last, Flat, Marked, TDpi(96));
		SelectClipRgn(Together.Get(), nullptr);
		SelectClipRgn(Separate.Get(), nullptr);
		CHECK(Together.Equals(Separate) && Together.Pixel(57, 27) == Untouched);
	}
	// Compare overlapping spans against native polygon clipping, including a hole in the destination clip.
	TTrendHistory Layers(2);
	Layers.Push(std::array{ 10.f, 92.f });
	Layers.Push(std::array{ 89.f, 17.f });
	Layers.Push(std::array{ 18.f, 73.f });
	auto Overlap = Blended;
	Overlap.VisibleSamples = 3;
	Overlap.Rendering = TTrendRendering::Aliased;
	Overlap.Series.push_back(Overlap.Series.front());
	Overlap.Series.back().FillColor = TRgbColor{ 241, 130, 50 };
	Overlap.Series.back().FillOpacity = 58;
	const RECT Inset{ 3, 2, 78, 40 };
	TPaintedMemoryDc Raster(81, 41), Native(81, 41);
	CHECK(SetGraphicsMode(Native.Get(), GM_ADVANCED));
	for (auto* Dest : { &Raster, &Native })
	{
		Dest->Fill(Untouched);
		ExcludeClipRect(Dest->Get(), 19, 13, 52, 33);
		Detail::TTrendPaintAccess::Paint(Renderer, Dest->Get(), Inset, Layers, Overlap, TDpi(96), {});
		SelectClipRgn(Dest->Get(), nullptr);
	}
	bool Same = true;
	for (int Y = 0; Y < 41; ++Y)
		for (int X = 0; X < 81; ++X)
			Same = Same && Near(Raster.Pixel(X, Y), Native.Pixel(X, Y));
	CHECK(Same && Raster.Pixel(28, 22) == Untouched);
	CHECK(Graph.Rendering == TTrendRendering::Antialiased);
	Graph.Rendering = TTrendRendering::Aliased;
	Graph.Series = Blended.Series;
	Graph.Scale = EdgeStyle.Scale;
	Graph.VisibleSamples = 2;
	auto Source = std::make_shared<TTrendHistory>(Slope);
	Graph.SetHistory(Source);
	RECT Client{};
	GetClientRect(Graph.GetHandle(), &Client);
	TPaintedMemoryDc Original(Client.right, Client.bottom), Refreshed(Client.right, Client.bottom);
	const auto Print = [&](TPaintedMemoryDc& Image)
	{
		NativeSendMessage(Graph.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT);
	};
	F.Show(SW_SHOWNOACTIVATE);
	Print(Original);
	// Equal versions distinguish presentation invalidation from the normal new-sample redraw.
	TTrendHistory Reverse(1, 2);
	Reverse.Push(std::array{ 85.f });
	Reverse.Push(std::array{ 22.f });
	*Source = Reverse;
	Print(Refreshed);
	CHECK(Original.Equals(Refreshed));
	NativeSendMessage(F.GetHandle(), WM_SYSCOLORCHANGE, 0, 0);
	CompleteThemeNotification(F);
	Print(Refreshed);
	CHECK(!Original.Equals(Refreshed));
	Graph.Scale = { TTrendScaleMode::Automatic, -2.5, 1.25 };
	CHECK(!Graph.ReferenceLine);
	Graph.ReferenceLine = TTrendReferenceLine{ 43.75, TRgbColor{ 1, 2, 3 }, L"80 MB/s", TSystemColor::WindowText };
	const auto Doc = CaptureForm(F).GetDocument();
	const auto Bytes = WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog());
	CHECK(Bytes.find("\"fillOpacity\": 30") != Bytes.npos);
	CHECK(Bytes.find("Dashed") != Bytes.npos && Bytes.find("CPU 12 percent") == Bytes.npos);
	auto Loaded = LoadForm(Lease.Ui(), Bytes);
	CHECK(dynamic_cast<TTrendGraph&>(*Loaded.GetRoot().FindComponent("Cpu")).Rendering == TTrendRendering::Aliased);
	CHECK(dynamic_cast<TTrendGraph&>(*Loaded.GetRoot().FindComponent("Cpu")).ReferenceLine == Graph.ReferenceLine);
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	// Only the two current rendering names load.
	auto Retired = Bytes;
	constexpr std::string_view AliasedName = "\"Aliased\"";
	const auto Stored = Retired.find(AliasedName);
	CHECK(Stored != Retired.npos);
	Retired.replace(Stored, AliasedName.size(), "\"Direct2D\"");
	try
	{
		(void)ReadForm(Retired, GetBuiltinFormComponents()->GetCatalog());
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		const auto& Diagnostic = Error.GetDiagnostic();
		CHECK(Diagnostic.Code == TFormErrorCode::InvalidValue && Diagnostic.Path.ends_with("/Rendering") && Diagnostic.Actual == "Direct2D");
	}
	Graph.Rendering = TTrendRendering::Antialiased;
	CHECK(WriteForm(CaptureForm(F).GetDocument(), GetBuiltinFormComponents()->GetCatalog()).find("Rendering") == std::string::npos);
	Graph.ReferenceLine = std::nullopt;
	CHECK(WriteForm(CaptureForm(F).GetDocument(), GetBuiltinFormComponents()->GetCatalog()).find("ReferenceLine") == std::string::npos);
}
