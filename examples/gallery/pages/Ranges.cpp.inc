class TRangesPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;

	DclForm_Ranges::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TProgressBar>("Progress").State = enabled ? TProgressBarState::Paused : TProgressBarState::Normal;
		Log(sender, L"OnClick", enabled ? L"Transfer paused" : L"Transfer running");
	}

	void SetLevel(TComponent& sender, int level, std::wstring_view event)
	{
		Demo<TTrackBar>("Level").Position = level;
		Demo<TScrollBar>("Fine").Position = level;
		Demo<TScrollBar>("Tilt").Position = level;
		Demo<TLabel>("TiltValue").Caption = std::to_wstring(level) + L"%";
		Demo<TUpDown>("Steps").Position = level;
		Demo<TProgressBar>("Progress").Position = level;
		Demo<TTextEdit>("Amount").Caption = std::to_wstring(level);
		Log(sender, event, std::to_wstring(level) + L"%");
	}

	void Handle_TrackChanged(TComponent& sender)
	{
		SetLevel(sender, Demo<TTrackBar>("Level").Position, L"OnChange");
	}

	void Handle_TipClick(TComponent& sender)
	{
		auto& choice = static_cast<TRadioButton&>(sender);
		const auto& name = choice.GetName();
		Demo<TTrackBar>("Level").PositionToolTip = name == "TipAbove" ? TTrackBarPositionToolTip::Top
			: name == "TipBelow"                                      ? TTrackBarPositionToolTip::Bottom
																	  : TTrackBarPositionToolTip::None;
		Log(sender, L"OnClick", L"Position tip: " + std::wstring(choice.GetCaption()));
	}

	void Handle_ScrollChanged(TComponent& sender)
	{
		SetLevel(sender, Demo<TScrollBar>("Fine").Position, L"OnChange");
	}

	void Handle_TiltChanged(TComponent& sender)
	{
		SetLevel(sender, Demo<TScrollBar>("Tilt").Position, L"OnChange");
	}

	void Handle_StepChanged(TComponent& sender, TUpDownDirection)
	{
		SetLevel(sender, Demo<TUpDown>("Steps").Position, L"OnClick");
	}
};
