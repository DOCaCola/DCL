class TDispatchPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Dispatch::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TLabel>("Header.Threads").Caption = std::format(L"UI thread {}  ·  no worker running", GetCurrentThreadId());
	}

	void EnterPage() override
	{
		if (rows.empty() && Demo<TButton>("Header.Start").Enabled)
			Handle_RenderPagesClick(*this);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		pages = enabled ? 60 : 24;
		Log(sender, L"OnClick", enabled ? L"Render a larger job on" : L"Render a larger job off");
	}

	void Handle_RenderPagesClick(TComponent& s)
	{
		rows.clear();
		Demo<TListView>("Results").SetItems({});
		auto& progress = Demo<TProgressBar>("Header.Progress");
		progress.Max = pages;
		progress.Position = 0;
		Demo<TButton>("Header.Start").Enabled = false;
		worker = std::jthread(
			[dispatch = GetContext().GetDispatcher(), owner = TComponentRef<TComponent>(*this), count = pages, this](std::stop_token stop)
			{
				const auto thread = GetCurrentThreadId();
				for (int page = 1; page <= count && !stop.stop_requested(); ++page)
				{
					std::uint32_t sum = 2166136261u;
					for (int i = 0; i < 400000; ++i)
						sum = (sum ^ static_cast<std::uint32_t>(i * page)) * 16777619u;
					std::this_thread::sleep_for(std::chrono::milliseconds(70));
					dispatch.Queue(owner,
						[this, page, sum, thread, queued = std::chrono::steady_clock::now()]
						{
							Deliver(page, sum, thread, std::chrono::steady_clock::now() - queued);
						});
				}
			});
		Log(s, L"OnClick", std::format(L"Rendering {} pages", pages));
	}

protected:
	int pages = 24;
	std::vector<TListViewItem> rows;
	std::jthread worker;

	void Deliver(int page, std::uint32_t sum, DWORD thread, std::chrono::steady_clock::duration latency)
	{
		TListViewItem row;
		row.Key = std::to_string(page);
		row.Text = std::format(L"Page {}", page);
		row.SubItems = { std::format(L"Thread {}", thread), std::format(L"{:08X}", sum),
			std::format(L"{:.2f} ms", std::chrono::duration<double, std::milli>(latency).count()) };
		rows.push_back(std::move(row));
		auto& results = Demo<TListView>("Results");
		results.SetItems(TListItemCollection(rows));
		results.EnsureVisible(page - 1);
		Demo<TProgressBar>("Header.Progress").Position = page;
		Demo<TLabel>("Header.Threads").Caption =
			std::format(L"UI thread {}  ·  worker thread {}  ·  {} of {} pages delivered", GetCurrentThreadId(), thread, page, pages);
		if (page == Demo<TProgressBar>("Header.Progress").Max)
		{
			Demo<TButton>("Header.Start").Enabled = true;
			Log(*this, L"Queue", std::format(L"{} pages delivered", page));
		}
	}
};
