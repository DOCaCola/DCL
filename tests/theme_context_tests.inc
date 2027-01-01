void NativeThemeContextEquivalence()
{
	TNativeFixtureLease<TNativeThemeFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	CHECK(Detail::ReadNativeThemeEnvironment().Enabled);
	if (!Detail::ReadNativeThemeEnvironment().Enabled)
		throw TScenarioFailure{};
	auto& Pages = Form.Create<TPageControl>();
	Pages.Parent = &Form;
	Pages.SetGeometry(TChildGeometry{ { 10, 10 }, 240, 140 });
	auto& Sheet = Pages.AddPage(L"Theme context");
	auto& Vertical = Form.Create<TSplitter>();
	Vertical.Parent = &Form;
	auto& Horizontal = Form.Create<TSplitter>();
	Horizontal.Align = TAlign::Top;
	Horizontal.Parent = &Form;
	auto& Layout = Form.Create<TCustomProbe>();
	Layout.Themed = true;
	Layout.Parent = &Form;
	Layout.SetGeometry(TChildGeometry{ { 10, 180 }, 120, 30 });
	RealizeHost(Form, TDesktopPolicy::Hidden);

	struct TCase
	{
		const char* Name;
		TWinControl* Control;
		const wchar_t* Class;
		int Part, State;
	};

	const std::array Cases{ TCase{ "TabSheet", &Sheet, L"TAB", TABP_BODY, 0 },
		TCase{ "SplitterVertical", &Vertical, L"REBAR", RP_SPLITTERVERT, SPLITS_NORMAL },
		TCase{ "SplitterHorizontal", &Horizontal, L"REBAR", RP_SPLITTER, SPLITS_NORMAL },
		TCase{ "LayoutProbe", &Layout, L"REBAR", RP_SPLITTER, SPLITS_NORMAL } };
	for (const auto& Case : Cases)
	{
		const auto Window = Case.Control->GetHandle();
		const auto Dpi = GetDpiForWindow(Window);
		CHECK(Window && Dpi == GetDpiForWindow(Form.GetHandle()));
		const auto Bound = OpenThemeDataForDpi(Window, Case.Class, Dpi);

		struct TClose
		{
			HTHEME Value;

			~TClose()
			{
				if (Value && FAILED(CloseThemeData(Value)))
					std::terminate();
			}
		} CloseBound{ Bound };

		const auto Unbound = OpenThemeDataForDpi(nullptr, Case.Class, Dpi);
		TClose CloseUnbound{ Unbound };
		CHECK(Bound && Unbound);
		if (!Bound || !Unbound)
			throw TScenarioFailure{};
		CHECK(IsThemePartDefined(Bound, Case.Part, 0) && IsThemePartDefined(Unbound, Case.Part, 0));
		TImageBitmap A(64, 48), B(64, 48);
		constexpr std::size_t Pixels = 64 * 48;
		std::fill_n(A.Pixels, Pixels, 0xFF213447u);
		std::fill_n(B.Pixels, Pixels, 0xFF213447u);
		const RECT Bounds{ 0, 0, 64, 48 };
		const auto Draw = [&](HTHEME Theme, TImageBitmap& Image, const char* Route)
		{
			if (IsThemeBackgroundPartiallyTransparent(Theme, Case.Part, Case.State))
			{
				const auto Result = DrawThemeParentBackground(Window, Image.Dc, &Bounds);
				if (FAILED(Result))
					std::printf("THEME_CONTEXT_DRAW_FAILURE case=%s route=%s phase=parent hr=%lx\n", Case.Name, Route, Result);
				CHECK(SUCCEEDED(Result));
				if (FAILED(Result))
					throw TScenarioFailure{};
			}
			const auto Result = DrawThemeBackground(Theme, Image.Dc, Case.Part, Case.State, &Bounds, &Bounds);
			if (FAILED(Result))
				std::printf("THEME_CONTEXT_DRAW_FAILURE case=%s route=%s phase=element hr=%lx\n", Case.Name, Route, Result);
			CHECK(SUCCEEDED(Result));
			if (FAILED(Result))
				throw TScenarioFailure{};
		};
		Draw(Bound, A, "window");
		Draw(Unbound, B, "null");
		CHECK(GdiFlush());
		std::size_t Differences = 0;
		for (std::size_t I = 0; I < Pixels; ++I)
			if (A.Pixels[I] != B.Pixels[I])
			{
				if (Differences < 4)
					std::printf(
						"THEME_CONTEXT_PIXEL case=%s x=%zu y=%zu window=%08x null=%08x\n", Case.Name, I % 64, I / 64, A.Pixels[I], B.Pixels[I]);
				++Differences;
			}
		std::printf("THEME_CONTEXT_PAIR case=%s class=%ls part=%d state=%d dpi=%u pixels=%zu differences=%zu owned_memory=1\n", Case.Name, Case.Class,
			Case.Part, Case.State, Dpi, Pixels, Differences);
		CHECK(Differences == 0);
		if (Differences)
			throw TScenarioFailure{};
	}
	CHECK(!Fixture.App().GetLastException());
	std::printf("THEME_CONTEXT_EQUIVALENCE pairs=4 pixels=12288 exact_rgba=1 actual_dpi=1 null_window=1 window_bound=1 owned_memory=1\n");
}
