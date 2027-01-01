bool WaitForBrowserEvent(HANDLE Event)
{
	const auto Deadline = GetTickCount64() + 10000;
	for (;;)
	{
		const auto Now = GetTickCount64();
		if (Now >= Deadline)
			return false;
		const auto Result = ::DclTests::WaitWithTestMessages(Event, static_cast<DWORD>(Deadline - Now));
		if (Result != WAIT_OBJECT_0 + 1)
			return Result == WAIT_OBJECT_0;
	}
}

std::wstring LocalBrowserPage(const std::filesystem::path& Page, const char* Title)
{
	std::ofstream(Page) << "<!doctype html><title>" << Title << "</title><p>Local content</p>";
	std::wstring URL(Page.native().size() * 3 + 16, L'\0');
	DWORD Size = static_cast<DWORD>(URL.size());
	CHECK(SUCCEEDED(UrlCreateFromPathW(Page.c_str(), URL.data(), &Size, 0)));
	URL.resize(Size);
	return URL;
}

void WebBrowserControl(const std::filesystem::path& Root)
{
	std::filesystem::create_directories(Root);
	const auto URL = LocalBrowserPage(Root / L"local page.html", "DCL local document");
	const auto Second = LocalBrowserPage(Root / L"second.html", "Second");
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "BrowserForm";
	auto& Browser = Form.Create<TWebBrowser>();
	Browser.Name = "Browser";
	Browser.Parent = &Form;
	Browser.Silent = true;
	Browser.Offline = true;
	CHECK(!Browser.CanGoBack && !Browser.CanGoForward);
	Form.Realize();
	CHECK(!IsWindowVisible(Form.GetHandle()));
	const auto Document = CaptureForm(Form).GetDocument();
	auto Reloaded = LoadForm(Lease.Ui(), WriteForm(Document, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Reloaded).GetDocument() == Document);
	int Changes = 0;
	bool Back = false, Forward = false;
	Browser.GetOnHistoryChanged().BindRuntime(Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Browser);
			CHECK(Back != Browser.CanGoBack || Forward != Browser.CanGoForward);
			Back = Browser.CanGoBack;
			Forward = Browser.CanGoForward;
			++Changes;
		});
	Microsoft::WRL::Wrappers::Event Done(CreateEventW(nullptr, TRUE, FALSE, nullptr));
	CHECK(Done.IsValid());
	bool Completed = false, Cancelled = false, SawRequest = false;
	Browser.GetOnBeforeNavigate2().BindRuntime(Form,
		[&](TComponent&, TBrowserBeforeNavigate& E)
		{
			SawRequest = E.Source && !E.URL.empty();
			if (E.URL == L"about:blank")
			{
				Cancelled = true;
				E.Cancel = true;
				SetEvent(Done.Get());
			}
		});
	Microsoft::WRL::ComPtr<IDispatch> Source, Retired;
	Browser.GetOnDocumentComplete().BindRuntime(Form,
		[&](TComponent&, const TBrowserNavigation& E)
		{
			CHECK(E.Source && !E.URL.empty());
			CHECK(E.Source.Get() != Retired.Get());
			Source = E.Source;
			Completed = true;
			SetEvent(Done.Get());
		});
	Browser.Navigate(URL);
	CHECK(WaitForBrowserEvent(Done.Get()));
	CHECK(SawRequest && Completed);
	Microsoft::WRL::ComPtr<IHTMLDocument2> HTML;
	CHECK(SUCCEEDED(Browser.GetDocument().As(&HTML)));
	BSTR Title = nullptr;
	CHECK(HTML && SUCCEEDED(HTML->get_title(&Title)));
	CHECK(Title && std::wstring_view(Title) == L"DCL local document");
	SysFreeString(Title);
	CHECK(!Browser.LocationName.empty());
	const auto LoadedURL = Browser.LocationURL;
	CHECK(Browser.ReadyState == READYSTATE_COMPLETE && !Browser.Busy);
	ResetEvent(Done.Get());
	Browser.Navigate(L"about:blank");
	CHECK(WaitForBrowserEvent(Done.Get()));
	CHECK(Cancelled && Browser.LocationURL == LoadedURL);
	ResetEvent(Done.Get());
	Browser.Navigate(Second);
	CHECK(WaitForBrowserEvent(Done.Get()));
	CHECK(Changes && Back && !Forward && Browser.CanGoBack && !Browser.CanGoForward);
	const int BeforeBack = Changes;
	ResetEvent(Done.Get());
	Browser.GoBack();
	CHECK(WaitForBrowserEvent(Done.Get()));
	CHECK(Browser.LocationURL == LoadedURL && Changes > BeforeBack && Forward && Browser.CanGoForward);
	Browser.GoForward();
	const int BeforeRelease = Changes;
	Retired = Source;
	Browser.ReleaseHandle();
	CHECK(!Browser.CanGoBack && !Browser.CanGoForward);
	Browser.Realize();
	ResetEvent(Done.Get());
	Browser.Navigate(URL);
	CHECK(WaitForBrowserEvent(Done.Get()));
	CHECK(Browser.LocationURL == LoadedURL);
	CHECK(!Browser.CanGoBack && !Browser.CanGoForward);
	CHECK(Changes == BeforeRelease);
	Browser.GetOnHistoryChanged().Clear();
	Browser.GetOnBeforeNavigate2().Clear();
	Browser.GetOnDocumentComplete().Clear();
	auto Preview = MakeComponent<TWebBrowser>(TConstructionContext(Lease.Ui(), TConstructionMode::Design()));
	Preview->Parent = &Form;
	Preview->Realize();
	CHECK(Preview->HandleAllocated() && !GetWindow(Preview->GetHandle(), GW_CHILD));
	CHECK(!Preview->CanGoBack && !Preview->CanGoForward);
}
