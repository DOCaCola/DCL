class TPressDashboard final : public TShowcaseWindow
{
public:
	using TShowcaseWindow::TShowcaseWindow;
	DclForm_PressDashboard::Fields FormFields;

	void Configure(TStudioSession& session) override
	{
		settings = &session.Settings;
		graphs = { FormFields.Field_Graph0.Get(), FormFields.Field_Graph1.Get() };
		loads = { FormFields.Field_Load0.Get(), FormFields.Field_Load1.Get() };
		for (size_t i = 0; i < graphs.size(); ++i)
		{
			histories[i] = std::make_shared<TTrendHistory>(1);
			TTrendSeriesStyle series;
			series.Filled = true;
			series.LineColor = TSystemColor::Highlight;
			series.FillColor = TSystemColor::Highlight;
			series.FillOpacity = 30;
			graphs[i]->Series = { series };
			for (int j = 0; j < 60; ++j)
			{
				auto value = Sample(j, i);
				histories[i]->Push(std::span(&value, 1));
			}
			graphs[i]->SetHistory(histories[i]);
			loads[i]->Position = static_cast<int>(histories[i]->Sample(0, 59));
		}
		auto& rates = *FormFields.Field_Rates.Get();
		rates.GetOnData().BindRuntime(*this,
			[this](TComponent&, TListDataArgs& cell)
			{
				if (cell.Text.empty())
					return;
				const auto row = cell.Row;
				const int load = loads.at(row)->Position;
				const std::wstring text = cell.Column == 0 ? (row ? L"Digital press" : L"Offset press")
					: cell.Column == 1                     ? std::format(L"{}%", load)
														   : std::to_wstring(load * (row ? 4 : 7));
				*std::ranges::copy(text | std::views::take(cell.Text.size() - 1), cell.Text.begin()).out = 0;
			});
		rates.SetItemCount(2);
	}

	void Opened() override
	{
		Update();
		if (worker.joinable())
			return;
		auto dispatcher = GetContext().GetDispatcher();
		TComponentRef<TComponent> owner(*this);
		worker = std::jthread(
			[this, owner, dispatcher](std::stop_token stop)
			{
				std::mutex mutex;
				std::condition_variable_any wake;
				std::unique_lock lock(mutex);
				while (!stop.stop_requested())
				{
					if (!dispatcher.Queue(owner,
							[this]
							{
								if (HandleAllocated() && Visible)
									Update();
							}))
						break;
					wake.wait_for(lock, stop, std::chrono::milliseconds(750),
						[]
						{
							return false;
						});
				}
			});
	}

	void VerifyExample() override
	{
		auto first = tick;
		TApplication app(GetContext());
		const auto end = GetTickCount64() + 3000;
		while (tick == first && GetTickCount64() < end)
		{
			MsgWaitForMultipleObjectsEx(0, nullptr, 50, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
			Pump(app);
		}
		Require(tick > first && FormFields.Field_Rates.Get()->GetItemCount() == 2, "Dashboard dispatch did not publish data");
	}

protected:
	void ApplyVisible(bool visible) override
	{
		if (!visible)
			worker = std::jthread{};
		TForm::ApplyVisible(visible);
	}

private:
	static float Sample(uint64_t index, size_t line)
	{
		return static_cast<float>(55 + 24 * std::sin(index * .16 + line * 2) + 18 * std::cos(index * .37 + line));
	}

	void Update()
	{
		bool atCapacity = false;
		int total = 0;
		for (size_t i = 0; i < graphs.size(); ++i)
		{
			auto value = Sample(tick, i);
			histories[i]->Push(std::span(&value, 1));
			graphs[i]->HistoryChanged();
			loads[i]->Position = static_cast<int>(value);
			atCapacity |= value >= 90;
			total += loads[i]->Position * (i ? 4 : 7);
		}
		++tick;
		FormFields.Field_Rates.Get()->UpdateAll();
		auto info = settings->DisplayName + L"   ·   Simulated live production";
		if (settings->ShowTotals)
			info += std::format(L"   ·   {} sheets/min", total);
		if (settings->CapacityAlert && atCapacity)
			info += L"   ·   Near capacity";
		FormFields.Field_Legend.Get()->Caption = info;
	}

	TStudioSettings* settings{};
	std::array<TTrendGraph*, 2> graphs{};
	std::array<TProgressBar*, 2> loads{};
	std::array<std::shared_ptr<TTrendHistory>, 2> histories;
	uint64_t tick = 60;
	std::jthread worker;
};
