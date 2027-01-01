class TTimersPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Timers::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TTimer>("Ticker").GetOnTimer().BindRuntime(*this,
			[this](TComponent& s)
			{
				++ticks;
				ShowCounts();
				Log(s, L"OnTimer", Demo<TLabel>("Ticks").GetCaption());
			});
		Demo<TIdleTimer>("Idle").GetOnTimer().BindRuntime(*this,
			[this](TComponent& s)
			{
				++idle;
				ShowCounts();
				Log(s, L"OnTimer", Demo<TLabel>("Idles").GetCaption());
				ResumeIndexing();
			});
		ShowCounts();
		ShowIndexing(L"Index the archive to start.");
	}

	void EnterPage() override
	{
		Run(true);
	}

	void LeavePage() override
	{
		Run(false);
	}

	// Idle edges come from the application message loop, so the check runs in a modal loop. Posted mouse input keeps
	// restarting the idle interval while the standard timer ticks on. Once the input stops, the idle timer fires.

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		const auto interval = enabled ? 500 : 1000;
		Demo<TTimer>("Ticker").Interval = interval;
		Demo<TIdleTimer>("Idle").Interval = interval;
		Demo<TLabel>("TimerNote").Caption = std::format(L"Every {} ms", interval);
		Demo<TLabel>("IdleNote").Caption = std::format(L"After {} ms without input", interval);
		Log(sender, L"OnClick", enabled ? L"Half-second interval on" : L"Half-second interval off");
	}

	void Handle_PauseResumeClick(TComponent& s)
	{
		Run(!Demo<TTimer>("Ticker").Enabled);
		Log(s, L"OnClick", Demo<TTimer>("Ticker").Enabled ? L"Counting" : L"Paused");
	}

	// FireOnIdle asks for OnTimer once per idle pass of the message loop, so long work runs in small chunks between messages. Input
	// clears the request, and the idle timer above sets it again once the user has been idle for its interval.
	void Handle_IndexClick(TComponent& sender)
	{
		if (indexedPages == ArchivePages)
			indexedPages = 0;
		indexing = true;
		Demo<TIdleTimer>("Indexer").FireOnIdle = true;
		ShowIndexing(IndexingNote);
		Log(sender, L"OnClick", std::format(L"Indexing from page {}", indexedPages + 1));
	}

	void Handle_IndexArchiveChunk(TComponent& sender)
	{
		const auto chunkEnd = std::min(indexedPages + PagesPerChunk, ArchivePages);
		for (; indexedPages < chunkEnd; ++indexedPages)
			IndexPage();
		if (indexedPages < ArchivePages)
		{
			ShowIndexing(IndexingNote);
			return;
		}
		static_cast<TIdleTimer&>(sender).FireOnIdle = false;
		indexing = false;
		ShowIndexing(L"The archive is indexed.");
		Log(sender, L"OnTimer", std::format(L"Indexed {} pages", ArchivePages));
	}

protected:
	static constexpr unsigned ArchivePages = 1200, PagesPerChunk = 12;
	static constexpr std::wstring_view IndexingNote = L"Input pauses the work until the Gallery is idle again.";
	unsigned ticks = 0, idle = 0;
	unsigned indexedPages = 0;
	bool indexing = false;

	// Stands in for real work of about a millisecond per page, such as reading a page and adding its words to a search index.
	static void IndexPage()
	{
		const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(1);
		while (std::chrono::steady_clock::now() < until)
		{
		}
	}

	void ShowIndexing(std::wstring_view state)
	{
		Demo<TProgressBar>("IndexProgress").Position = static_cast<int>(indexedPages);
		Demo<TLabel>("IndexState").Caption = std::format(L"{} of {} pages. {}", indexedPages, ArchivePages, state);
	}

	// Input during the indexing cleared FireOnIdle. The idle period resumes the work where it stopped.
	void ResumeIndexing()
	{
		auto& indexer = Demo<TIdleTimer>("Indexer");
		if (!indexing || indexer.FireOnIdle)
			return;
		indexer.FireOnIdle = true;
		Log(indexer, L"FireOnIdle", std::format(L"Resumed at page {}", indexedPages + 1));
	}

	void Run(bool running)
	{
		Demo<TTimer>("Ticker").Enabled = running;
		Demo<TIdleTimer>("Idle").Enabled = running;
		Demo<TIdleTimer>("Indexer").Enabled = running;
		Demo<TButton>("Run").Caption = running ? L"Pause" : L"Resume";
	}

	void ShowCounts()
	{
		SYSTEMTIME now{};
		GetLocalTime(&now);
		Demo<TLabel>("Clock").Caption = std::format(L"{:02}:{:02}:{:02}", now.wHour, now.wMinute, now.wSecond);
		Demo<TLabel>("Ticks").Caption = std::format(L"{} {}", ticks, ticks == 1 ? L"tick" : L"ticks");
		Demo<TLabel>("Idles").Caption = std::format(L"{} idle {}", idle, idle == 1 ? L"period" : L"periods");
	}
};
