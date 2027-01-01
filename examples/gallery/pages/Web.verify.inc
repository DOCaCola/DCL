class TWebPageCheck final : public TWebPage
{
public:
	using TWebPage::TWebPage;

	void PrepareCapture() override
	{
		WaitForBrowser();
	}

protected:
	bool OptionApplied() override
	{
		return Demo<TEdgeBrowser>("Browser").ZoomFactor == 1.25;
	}

	// A section link adds a history entry, so Back becomes available. Back then offers Forward, and Forward returns to the section. Without
	// a browser engine, as on the private verification desktop, there is no history and both buttons stay disabled.
	void VerifyExample() override
	{
		WaitForBrowser();
		auto& browser = Demo<TEdgeBrowser>("Browser");
		auto& back = Demo<TButton>("Footer.Back");
		auto& forward = Demo<TButton>("Footer.Forward");
		if (!browser.GetWebView())
		{
			if (back.Enabled || forward.Enabled || browser.CanGoBack || browser.CanGoForward)
				throw std::logic_error("Back or Forward is available without a browser engine");
			return;
		}
		if (Demo<TLabel>("Footer.State").Caption != L"Local proof loaded")
			throw std::runtime_error("Gallery WebView did not load the proof");
		if (back.Enabled != browser.CanGoBack || forward.Enabled || browser.CanGoForward)
			throw std::logic_error("Back and Forward do not match the history of the loaded proof");
		browser.ExecuteScript(LR"(document.querySelector('a[href="#comments"]').click())");
		WaitUntil(
			[&]
			{
				return back.Enabled && !forward.Enabled && LoggedDetails == L"Back available, Forward unavailable";
			},
			"Following a section link did not make Back available");
		SendMessageW(back.GetHandle(), BM_CLICK, 0, 0);
		WaitUntil(
			[&]
			{
				return forward.Enabled && browser.CanGoForward && LoggedDetails.ends_with(L"Forward available");
			},
			"Back did not make Forward available");
		SendMessageW(forward.GetHandle(), BM_CLICK, 0, 0);
		WaitUntil(
			[&]
			{
				return back.Enabled && !forward.Enabled && !browser.CanGoForward;
			},
			"Forward did not return to the section");
	}

	// The footer shows its starting and loading captions until the browser reports a result.
	void WaitForBrowser()
	{
		auto& state = Demo<TLabel>("Footer.State");
		WaitUntil(
			[&state]
			{
				return state.Caption != L"Starting WebView2\u2026" && state.Caption != L"Loading the proof\u2026";
			},
			"Gallery WebView did not complete navigation");
	}

	void WaitUntil(const std::function<bool()>& done, const char* failure)
	{
		const auto deadline = GetTickCount64() + 15000;
		while (!done())
		{
			const auto now = GetTickCount64();
			if (now >= deadline)
				throw std::runtime_error(failure);
			MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(deadline - now), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
			TApplication(GetContext()).ProcessMessages();
		}
	}
};
