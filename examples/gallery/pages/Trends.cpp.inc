class TTrendsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Trends::Fields FormFields;

	void ConfigureExample() override
	{
		auto& graph = Demo<TTrendGraph>("Graph");
		TTrendSeries series;
		for (const auto& channel : channels)
		{
			TTrendSeriesStyle style;
			style.Filled = true;
			style.LineColor = channel.Color;
			style.FillColor = channel.Color;
			style.LineWidth = 2;
			style.FillOpacity = Demo<TTrackBar>("Controls.Fill").Position;
			series.push_back(style);
		}
		graph.Series = series;
		graph.ReferenceLine = TTrendReferenceLine{ 70, TSystemColor::GrayText, L"Target 70%", TSystemColor::GrayText };
		for (int i = 0; i < 60; ++i)
			Sample();
		graph.SetHistory(history);
		graph.GetOnScaleChange().BindRuntime(*this,
			[this](TComponent& s, double maximum)
			{
				Log(s, L"OnScaleChange", std::format(L"Maximum {:.0f}%", maximum));
			});
		Demo<TTimer>("Clock").GetOnTimer().BindRuntime(*this,
			[this](TComponent&)
			{
				Sample();
				Demo<TTrendGraph>("Graph").HistoryChanged();
			});
	}

	void EnterPage() override
	{
		Run(true);
	}

	void LeavePage() override
	{
		Run(false);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TTrendGraph>("Graph").Rendering = enabled ? TTrendRendering::Aliased : TTrendRendering::Antialiased;
		Log(sender, L"OnClick", enabled ? L"Aliased drawing on" : L"Aliased drawing off");
	}

	void Handle_PauseResumeClick(TComponent& s)
	{
		Run(!Demo<TTimer>("Clock").Enabled);
		Log(s, L"OnClick", Demo<TTimer>("Clock").Enabled ? L"Sampling" : L"Paused");
	}

	void Handle_ScaleChanged(TComponent& s)
	{
		auto& graph = Demo<TTrendGraph>("Graph");
		TTrendScale scale;
		scale.Mode = Demo<TComboBox>("Controls.Scale").GetSelectedIndex() == 1 ? TTrendScaleMode::Automatic : TTrendScaleMode::Fixed;
		graph.Scale = scale;
		Log(s, L"OnSelectionChange", scale.Mode == TTrendScaleMode::Automatic ? L"Automatic scale" : L"Fixed scale 0-100%");
	}

	void Handle_Opacity(TComponent& s)
	{
		auto& graph = Demo<TTrendGraph>("Graph");
		auto series = graph.Series;
		const int opacity = Demo<TTrackBar>("Controls.Fill").Position;
		for (auto& style : series)
			style.FillOpacity = opacity;
		graph.Series = series;
		Log(s, L"OnChange", std::format(L"Fill opacity {}%", opacity));
	}

private:
	struct TChannel
	{
		const char* Name;
		TRgbColor Color;
		double Base, Swing, Period;
	};

	static constexpr std::array<TChannel, 3> channels{ TChannel{ "Tiles.OffsetValue", { 0x2A, 0x9D, 0x8F }, 58, 16, 0.11 },
		TChannel{ "Tiles.DigitalValue", { 0xE9, 0xA2, 0x3B }, 38, 12, 0.23 }, TChannel{ "Tiles.WideValue", { 0xE7, 0x6F, 0x51 }, 22, 9, 0.07 } };
	std::shared_ptr<TTrendHistory> history = std::make_shared<TTrendHistory>(channels.size());
	std::array<float, 3> latest{};

	void Run(bool running)
	{
		Demo<TTimer>("Clock").Enabled = running;
		Demo<TButton>("Controls.Run").Caption = running ? L"Pause" : L"Resume";
	}

	void Sample()
	{
		const auto step = static_cast<double>(history->Version());
		for (std::size_t i = 0; i < channels.size(); ++i)
		{
			const auto& channel = channels[i];
			const double wave = std::sin(step * channel.Period) + 0.35 * std::sin(step * channel.Period * 3.7 + i);
			latest[i] = static_cast<float>(channel.Base + channel.Swing * wave);
		}
		history->Push(latest);
		ShowValues();
	}

	void ShowValues()
	{
		for (std::size_t i = 0; i < channels.size(); ++i)
			Demo<TLabel>(channels[i].Name).Caption = std::format(L"{:.0f}% load", latest[i]);
	}
};
