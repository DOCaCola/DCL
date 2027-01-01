class TTimersPageCheck final : public TTimersPage
{
public:
	using TTimersPage::TTimersPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTimer>("Ticker").Interval == 500;
	}

	void VerifyExample() override
	{
		auto& idleTimer = Demo<TIdleTimer>("Idle");
		if (!idleTimer.AutoEnabled || !idleTimer.Enabled)
			throw std::logic_error("The idle timer does not follow idle and input");
		auto& indexer = Demo<TIdleTimer>("Indexer");
		SendMessageW(Demo<TButton>("Index").GetHandle(), BM_CLICK, 0, 0);
		if (!indexer.FireOnIdle || indexedPages != 0)
			throw std::logic_error("Index the archive did not request idle work");
		auto probe = MakeComponent<TForm>(TConstructionContext(GetContext()));
		probe->Caption = L"Idle timer check";
		probe->SetGeometry(TFormGeometry{ { 100, 100 }, { 320, 120 } });
		probe->SetPlacement(TFormPlacement::CenterOwner);
		auto& script = probe->Create<TTimer>();
		script.Interval = 50;
		const auto start = std::chrono::steady_clock::now();
		const auto ticksBefore = ticks, idleBefore = idle;
		bool inputEnded = false;
		unsigned ticksDuringInput = 0, idleDuringInput = 0;
		// The indexing runs in idle passes until the posted input clears its request, and the idle timer resumes it after the input.
		std::optional<unsigned> pagesEarlyInInput;
		unsigned pagesAtInputEnd = 0;
		script.GetOnTimer().BindRuntime(*this,
			[&](TComponent&)
			{
				const auto elapsed = std::chrono::steady_clock::now() - start;
				if (!pagesEarlyInInput && elapsed >= std::chrono::milliseconds(300))
					pagesEarlyInInput = indexedPages;
				if (elapsed < std::chrono::milliseconds(1500))
					PostMessageW(probe->GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(20, 20));
				else if (!inputEnded)
				{
					inputEnded = true;
					ticksDuringInput = ticks;
					idleDuringInput = idle;
					pagesAtInputEnd = indexedPages;
				}
				else if ((elapsed >= std::chrono::milliseconds(3000) && indexedPages == ArchivePages) || elapsed >= std::chrono::milliseconds(8000))
					probe->FinishModal(TModalResult::Accepted);
			});
		probe->ShowModal(HostForm());
		if (ticksDuringInput <= ticksBefore || idleDuringInput != idleBefore)
			throw std::logic_error(std::format("Input did not hold the idle count while the timer counted (ticks {} -> {}, idle periods {} -> {})",
				ticksBefore, ticksDuringInput, idleBefore, idleDuringInput));
		if (idle <= idleDuringInput)
			throw std::logic_error("The idle timer did not fire after the input stopped");
		if (pagesAtInputEnd != *pagesEarlyInInput || pagesAtInputEnd == ArchivePages)
			throw std::logic_error(std::format("Input did not pause the indexing (pages {} -> {})", *pagesEarlyInInput, pagesAtInputEnd));
		if (indexedPages != ArchivePages || indexer.FireOnIdle || !Demo<TLabel>("IndexState").Caption.starts_with(L"1200 of 1200 pages."))
			throw std::logic_error(std::format("The indexing did not resume and finish after the input (pages {})", indexedPages));
	}
};
