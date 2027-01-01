class TWebPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;

	void PresentationChanged(const TPresentationChange& change) override
	{
		TExamplePage::PresentationChanged(change);
		if (active && (change.Flags & TPresentationChangeFlags::Colors) != TPresentationChangeFlags::None &&
			Demo<TEdgeBrowser>("Browser").GetWebView())
			Document();
	}

	void EnterPage() override
	{
		if (Demo<TEdgeBrowser>("Browser").GetWebView())
			Document();
	}

	DclForm_Web::Fields FormFields;

	void ConfigureExample() override
	{
		auto& b = Demo<TEdgeBrowser>("Browser");
		b.GetOnCreateWebViewCompleted().BindRuntime(*this,
			[this](TComponent& s, HRESULT hr)
			{
				if (SUCCEEDED(hr))
					Document();
				else
					Demo<TLabel>("Footer.State").Caption = std::format(L"WebView2 unavailable (0x{:08X})", static_cast<unsigned>(hr));
				Log(s, L"OnCreateWebViewCompleted", SUCCEEDED(hr) ? L"Browser ready" : L"Unavailable");
			});
		b.GetOnNavigationCompleted().BindRuntime(*this,
			[this](TComponent& s, const TEdgeNavigationResult& e)
			{
				auto text = e.Success ? L"Local proof loaded" : L"Navigation failed";
				Demo<TLabel>("Footer.State").Caption = text;
				Log(s, L"OnNavigationCompleted", text);
			});
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TEdgeBrowser>("Browser").ZoomFactor = enabled ? 1.25 : 1.0;
		Log(sender, L"OnClick", enabled ? L"Zoom to 125% on" : L"Zoom to 125% off");
	}

	// Each section link and each loaded proof adds a history entry. OnHistoryChanged is the moment to read CanGoBack and CanGoForward.
	void Handle_BrowserHistoryChanged(TComponent& sender)
	{
		const auto& browser = static_cast<TEdgeBrowser&>(sender);
		Demo<TButton>("Footer.Back").Enabled = browser.CanGoBack;
		Demo<TButton>("Footer.Forward").Enabled = browser.CanGoForward;
		Log(sender, L"OnHistoryChanged",
			std::format(
				L"Back {}, Forward {}", browser.CanGoBack ? L"available" : L"unavailable", browser.CanGoForward ? L"available" : L"unavailable"));
	}

	void Handle_BackClick(TComponent&)
	{
		Demo<TEdgeBrowser>("Browser").GoBack();
	}

	void Handle_ForwardClick(TComponent&)
	{
		Demo<TEdgeBrowser>("Browser").GoForward();
	}

	void Document()
	{
		Demo<TLabel>("Footer.State").Caption = L"Loading the proof\u2026";
		const bool dark = TApplication(GetContext()).IsDarkModeEnabled();
		std::wstring page = LR"(<!doctype html><html lang=en class=)";
		page += dark ? L"dark" : L"light";
		page += LR"(><meta charset=utf-8><title>Studio proof</title><style>
:root{color-scheme:light;--paper:#fbfaf7;--ink:#1f2633;--muted:#5d6676;--line:#e4e1da;--card:#ffffff}
:root.dark{color-scheme:dark;--paper:#1e2127;--ink:#e8eaee;--muted:#a3a9b5;--line:#343944;--card:#262a31}
body{margin:0;background:var(--paper);color:var(--ink);font:13px/1.5 'Segoe UI',sans-serif}
header{padding:16px 22px 12px;background:linear-gradient(120deg,#264653,#2a9d8f 70%,#8ab17d);color:#fff}
header small{font-size:11px;letter-spacing:.12em;text-transform:uppercase;opacity:.85}
header h1{margin:2px 0 0;font:600 22px 'Segoe UI',sans-serif}
nav{margin-top:8px}nav a{color:#fff;margin-right:16px;font-size:12px}
main{display:grid;grid-template-columns:repeat(3,1fr);gap:12px;padding:14px 22px}
.card{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:10px 12px}
.card span{color:var(--muted);font-size:12px}.card b{display:block;font-size:20px;font-weight:600}
.bar{height:6px;border-radius:3px;background:var(--line);margin-top:6px}.bar i{display:block;height:100%;border-radius:3px}
p{margin:0 22px 14px;color:var(--muted)}
section{margin:0 22px 14px;padding-top:6px;border-top:1px solid var(--line)}h2{font:600 15px 'Segoe UI',sans-serif;margin:6px 0}
li{margin-bottom:4px}
</style><header><small>Edition 03 &middot; Proof 2</small><h1>Autumn field guide</h1>
<nav><a href="#comments">Open comments</a><a href="#schedule">Press schedule</a></nav></header><main>
<div class=card><span>Pages proofed</span><b>36 of 48</b><div class=bar><i style="width:75%;background:#2a9d8f"></i></div></div>
<div class=card><span>Open comments</span><b>7</b><div class=bar><i style="width:30%;background:#e9a23b"></i></div></div>
<div class=card><span>Press date</span><b>14 Dec</b><div class=bar><i style="width:60%;background:#e76f51"></i></div></div>
</main><p>This page is HTML rendered by WebView2 inside a TEdgeBrowser. It follows the Gallery's light or dark color mode.</p>
<section id=comments><h2>Open comments</h2><ul><li>Page 12: the fern caption runs into the margin.</li>
<li>Page 18: replace the low-resolution heron photograph.</li><li>Page 27: check the Latin name of the field maple.</li>
<li>Page 31: the map legend needs the new trail colors.</li></ul></section>
<section id=schedule><h2>Press schedule</h2><ul><li>9 Dec: final corrections from the editors</li>
<li>11 Dec: color proof approved by the print shop</li><li>14 Dec: plates made and the run starts</li></ul></section></html>)";
		Demo<TEdgeBrowser>("Browser").NavigateToString(page);
	}

	void Handle_ReloadClick(TComponent&)
	{
		auto& b = Demo<TEdgeBrowser>("Browser");
		if (b.GetWebView())
			Document();
		else
			b.CreateWebView();
	}
};
