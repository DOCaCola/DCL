void EdgeBrowserControl(const std::filesystem::path& Root)
{
	std::filesystem::create_directories(Root);
	const auto Profile = Root / L"profile";
	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "EdgeHost";
	auto& Edge = F.Create<TEdgeBrowser>();
	Edge.Name = "Edge";
	Edge.Parent = &F;
	Edge.UserDataFolder = Profile.native();
	Edge.ZoomFactor = 1.25;
	Edge.DevToolsEnabled = false;
	Microsoft::WRL::Wrappers::Event Signal(CreateEventW(nullptr, FALSE, FALSE, nullptr));
	auto Exited = std::make_shared<Microsoft::WRL::Wrappers::Event>(CreateEventW(nullptr, FALSE, FALSE, nullptr));
	auto Await = [&](const char* Operation)
	{
		if (!WaitForBrowserEvent(Signal.Get()))
			throw std::runtime_error(Operation);
	};
	const auto Document = CaptureForm(F).GetDocument();
	auto Loaded = LoadForm(Lease.Ui(), WriteForm(Document, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Document);
	HRESULT Created = E_PENDING;
	Edge.GetOnCreateWebViewCompleted().BindRuntime(F,
		[&](TComponent&, HRESULT R)
		{
			Created = R;
			SetEvent(Signal.Get());
		});
	CHECK(!Edge.CanGoBack && !Edge.CanGoForward);
	F.Realize();
	CHECK(!IsWindowVisible(F.GetHandle()));
	Await("WebView2 creation timed out");
	if (FAILED(Created))
		throw std::system_error(Created, std::system_category(), "Create the installed WebView2 Runtime");
	CHECK(Edge.ZoomFactor == 1.25);
	Microsoft::WRL::ComPtr<ICoreWebView2Environment5> Environment;
	CHECK(SUCCEEDED(Edge.GetEnvironment()->QueryInterface(IID_PPV_ARGS(&Environment))));
	EventRegistrationToken Token{};
	auto ExitHandler = Microsoft::WRL::Callback<ICoreWebView2BrowserProcessExitedEventHandler>(
		[Exited](ICoreWebView2Environment*, ICoreWebView2BrowserProcessExitedEventArgs*) -> HRESULT
		{
			SetEvent(Exited->Get());
			return S_OK;
		});
	CHECK(SUCCEEDED(Environment->add_BrowserProcessExited(ExitHandler.Get(), &Token)));
	Edge.GetOnNavigationCompleted().BindRuntime(F,
		[&](TComponent&, const TEdgeNavigationResult& V)
		{
			CHECK(V.Success);
			SetEvent(Signal.Get());
		});
	Edge.NavigateToString(L"<!doctype html><title>Local Edge</title><script>chrome.webview.addEventListener('message', "
						  L"e => chrome.webview.postMessage(e.data));</script>");
	Await("WebView2 local navigation timed out");
	CHECK(Edge.GetDocumentTitle() == L"Local Edge");
	Edge.GetOnExecuteScript().BindRuntime(F,
		[&](TComponent&, HRESULT R, const std::wstring& JSON)
		{
			CHECK(SUCCEEDED(R) && JSON == L"42");
			SetEvent(Signal.Get());
		});
	Edge.ExecuteScript(L"6 * 7");
	Await("WebView2 script completion timed out");
	Edge.GetOnWebMessageReceived().BindRuntime(F,
		[&](TComponent&, const TEdgeWebMessage& E)
		{
			CHECK(E.JSON == LR"("local")");
			SetEvent(Signal.Get());
		});
	Edge.PostWebMessage(L"local");
	Await("WebView2 message reply timed out");
	// A page without a background shows a white canvas, and the preferred color scheme follows the application.
	auto PreferredScheme = [&]
	{
		Microsoft::WRL::ComPtr<ICoreWebView2_13> Profiled;
		Microsoft::WRL::ComPtr<ICoreWebView2Profile> BrowserProfile;
		COREWEBVIEW2_PREFERRED_COLOR_SCHEME Scheme = COREWEBVIEW2_PREFERRED_COLOR_SCHEME_AUTO;
		CHECK(SUCCEEDED(Edge.GetWebView()->QueryInterface(IID_PPV_ARGS(&Profiled))));
		CHECK(SUCCEEDED(Profiled->get_Profile(&BrowserProfile)));
		CHECK(SUCCEEDED(BrowserProfile->get_PreferredColorScheme(&Scheme)));
		return Scheme;
	};
	auto AwaitScheme = [&](COREWEBVIEW2_PREFERRED_COLOR_SCHEME Expected)
	{
		const auto Deadline = GetTickCount64() + 10000;
		while (PreferredScheme() != Expected && GetTickCount64() < Deadline)
			::DclTests::WaitWithTestMessages(Signal.Get(), 20);
		CHECK(PreferredScheme() == Expected);
	};
	CHECK(PreferredScheme() == COREWEBVIEW2_PREFERRED_COLOR_SCHEME_LIGHT);
	Edge.NavigateToString(L"<!doctype html><title>Plain</title><p>Plain text</p>");
	Await("WebView2 unstyled navigation timed out");
	const auto Preview = Root / L"unstyled.png";
	HRESULT Captured = E_PENDING;
	Edge.CapturePreview(Preview, TEdgePreviewFormat::PNG,
		[&](HRESULT R)
		{
			Captured = R;
			SetEvent(Signal.Get());
		});
	Await("WebView2 preview timed out");
	CHECK(SUCCEEDED(Captured));
	{
		Microsoft::WRL::ComPtr<IWICImagingFactory> Codecs;
		Microsoft::WRL::ComPtr<IWICBitmapDecoder> Decoder;
		Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> Frame;
		Microsoft::WRL::ComPtr<IWICFormatConverter> Converter;
		CHECK(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Codecs))));
		CHECK(SUCCEEDED(Codecs->CreateDecoderFromFilename(Preview.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &Decoder)));
		CHECK(SUCCEEDED(Decoder->GetFrame(0, &Frame)));
		CHECK(SUCCEEDED(Codecs->CreateFormatConverter(&Converter)));
		CHECK(SUCCEEDED(
			Converter->Initialize(Frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)));
		UINT Width = 0, Height = 0;
		CHECK(SUCCEEDED(Converter->GetSize(&Width, &Height)));
		const WICRect Corner{ static_cast<INT>(Width) - 4, static_cast<INT>(Height) - 4, 1, 1 };
		std::array<BYTE, 4> Pixel{};
		CHECK(SUCCEEDED(Converter->CopyPixels(&Corner, 4, 4, Pixel.data())));
		CHECK(Pixel == (std::array<BYTE, 4>{ 255, 255, 255, 255 }));
	}
	Lease.App().ColorMode = TColorMode::Dark;
	AwaitScheme(COREWEBVIEW2_PREFERRED_COLOR_SCHEME_DARK);
	Lease.App().ColorMode = TColorMode::Light;
	AwaitScheme(COREWEBVIEW2_PREFERRED_COLOR_SCHEME_LIGHT);
	const auto First = LocalBrowserPage(Root / L"first.html", "First");
	const auto Second = LocalBrowserPage(Root / L"second.html", "Second");
	int History = 0;
	bool Back = false, Forward = false;
	Edge.GetOnHistoryChanged().BindRuntime(F,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Edge);
			Back = Edge.CanGoBack;
			Forward = Edge.CanGoForward;
			++History;
		});
	Edge.Navigate(First);
	Await("First history page timed out");
	CHECK(History && !Forward);
	const int FirstChange = History;
	Edge.Navigate(Second);
	Await("Second history page timed out");
	CHECK(History > FirstChange && Back && !Forward && Edge.CanGoBack);
	const int BeforeBack = History;
	Edge.GoBack();
	Await("WebView2 back navigation timed out");
	CHECK(History > BeforeBack && Forward && Edge.CanGoForward && Edge.GetDocumentTitle() == L"First");
	auto& Browser = F.Create<TWebBrowser>();
	Browser.Name = "EngineSelection";
	Browser.SelectedEngine = TBrowserEngine::EdgeIfAvailable;
	Browser.EdgeUserDataFolder = Profile.native();
	Browser.Parent = &F;
	std::wstring ExpectedURL = L"about:blank";
	Browser.GetOnDocumentComplete().BindRuntime(F,
		[&](TComponent&, const TBrowserNavigation& E)
		{
			CHECK(!E.Source && E.URL == ExpectedURL);
			SetEvent(Signal.Get());
		});
	Browser.Realize();
	int EngineHistory = 0;
	Browser.GetOnHistoryChanged().BindRuntime(F,
		[&](TComponent&)
		{
			++EngineHistory;
		});
	Browser.Navigate(ExpectedURL);
	Await("Selected Edge engine navigation timed out");
	CHECK(!Browser.Document && Browser.ReadyState == READYSTATE_COMPLETE);
	ExpectedURL = First;
	Browser.Navigate(First);
	Await("Selected Edge engine first local page timed out");
	ExpectedURL = Second;
	Browser.Navigate(Second);
	Await("Selected Edge engine second navigation timed out");
	CHECK(EngineHistory >= 2 && Browser.CanGoBack && !Browser.CanGoForward);
	ExpectedURL = First;
	Browser.GoBack();
	Await("Selected Edge engine back navigation timed out");
	CHECK(Browser.CanGoForward && Browser.LocationName == L"First");
	Edge.GoForward();
	const int BeforeRelease = History;
	Edge.ReleaseHandle();
	CHECK(!Edge.CanGoBack && !Edge.CanGoForward);
	Created = E_PENDING;
	Edge.Realize();
	Await("Recreating WebView2 timed out");
	CHECK(SUCCEEDED(Created) && !Edge.CanGoBack && !Edge.CanGoForward && History == BeforeRelease);
	Edge.Navigate(First);
	Await("Recreated WebView2 navigation timed out");
	CHECK(History == BeforeRelease + 1 && !Back && !Forward);
	Browser.GetOnHistoryChanged().Clear();
	Browser.GetOnDocumentComplete().Clear();
	Browser.ReleaseHandle();
	CHECK(!Browser.CanGoBack && !Browser.CanGoForward);
	Edge.CloseWebView();
	CHECK(WaitForBrowserEvent(Exited->Get()));
	CHECK(SUCCEEDED(Environment->remove_BrowserProcessExited(Token)));
	Environment.Reset();
	Edge.BrowserExecutableFolder = (Root / L"absent-runtime").native();
	Created = S_OK;
	Edge.CreateWebView();
	Await("WebView2 missing-runtime result timed out");
	CHECK(FAILED(Created) && !Edge.GetWebView());
	CHECK(!Edge.CanGoBack && !Edge.CanGoForward);
	Edge.GetOnHistoryChanged().Clear();
	Edge.GetOnCreateWebViewCompleted().Clear();
	Edge.GetOnNavigationCompleted().Clear();
	Edge.GetOnExecuteScript().Clear();
	Edge.GetOnWebMessageReceived().Clear();
}
