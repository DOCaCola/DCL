class TTaskbarPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Taskbar::Fields FormFields;

	bool HasOptions() const override
	{
		return false;
	}

	// A TTaskbar belongs to a form, and a form can own only one. This page is a frame, so it creates the component for the
	// Gallery window when it first opens. ProgressMaxValue comes first because it limits ProgressValue.
	void EnterPage() override
	{
		if (!taskbar)
		{
			taskbar = &HostForm().Create<TTaskbar>();
			taskbar->ProgressMaxValue = Demo<TTrackBar>("Value").Max;
		}
		ShowProgress();
		ShowBadge();
	}

	// The taskbar button belongs to the whole window, so the page clears it for the other pages. An unfinished export stops.
	void LeavePage() override
	{
		Demo<TTimer>("ExportTimer").Enabled = false;
		taskbar->ProgressState = TTaskbarProgressState::None;
		taskbar->OverlayIcon = {};
	}

	void Handle_StateClick(TComponent& sender)
	{
		ShowProgress();
		Log(sender, L"OnClick", std::format(L"Progress state: {}", static_cast<TRadioButton&>(sender).GetCaption()));
	}

	void Handle_ValueChanged(TComponent& sender)
	{
		ShowProgress();
		Log(sender, L"OnChange", Demo<TLabel>("ValueText").GetCaption());
	}

	void Handle_BadgeChanged(TComponent& sender)
	{
		ChooseBadge(Demo<TComboBoxEx>("Badge").ItemIndex);
		Log(sender, L"OnSelectionChange", taskbar->OverlayIcon.GetCount() ? taskbar->OverlayHint : L"Overlay icon removed");
	}

	void Handle_BadgeHintChanged(TComponent& sender)
	{
		ShowBadge();
		Log(sender, L"OnEditChange", std::format(L"Description: {}", taskbar->OverlayHint));
	}

	void Handle_ExportClick(TComponent& sender)
	{
		Demo<TRadioButton>("StateNormal").Checked = true;
		Demo<TTrackBar>("Value").Position = 0;
		ShowProgress();
		ChooseBadge(NoBadge);
		Demo<TTimer>("ExportTimer").Enabled = true;
		Log(sender, L"OnClick", L"Export started");
	}

	void Handle_ExportStep(TComponent& sender)
	{
		if (taskbar->ProgressState != TTaskbarProgressState::Normal)
			return;
		auto& value = Demo<TTrackBar>("Value");
		value.Position = std::min(value.Position + 5, value.Max);
		if (value.Position == value.Max)
		{
			Demo<TTimer>("ExportTimer").Enabled = false;
			Demo<TRadioButton>("StateNone").Checked = true;
			ChooseBadge(DoneBadge);
			Log(sender, L"OnTimer", L"Export finished");
		}
		ShowProgress();
	}

protected:
	TTaskbar* taskbar = nullptr;

private:
	static constexpr int NoBadge = 0, DoneBadge = 1;

	void ShowProgress()
	{
		constexpr std::array choices{ std::pair{ "StateNone", TTaskbarProgressState::None },
			std::pair{ "StateIndeterminate", TTaskbarProgressState::Indeterminate }, std::pair{ "StateNormal", TTaskbarProgressState::Normal },
			std::pair{ "StateError", TTaskbarProgressState::Error }, std::pair{ "StatePaused", TTaskbarProgressState::Paused } };
		for (const auto& [choice, state] : choices)
			if (Demo<TRadioButton>(choice).Checked)
				taskbar->ProgressState = state;
		taskbar->ProgressValue = Demo<TTrackBar>("Value").Position;
		Demo<TLabel>("ValueText").Caption = std::format(L"{} of {}", taskbar->GetProgressValue(), taskbar->GetProgressMaxValue());
	}

	// Selects an icon and suggests a description for it, which can then be edited.
	void ChooseBadge(int index)
	{
		constexpr std::array descriptions{ L"", L"Export finished", L"Export needs attention", L"Export failed" };
		Demo<TComboBoxEx>("Badge").ItemIndex = index;
		Demo<TTextEdit>("BadgeHint").Text = descriptions[index];
		ShowBadge();
	}

	// OverlayIcon takes one image with its size variants, here from the page's image list. An empty collection removes the icon.
	void ShowBadge()
	{
		const int index = Demo<TComboBoxEx>("Badge").ItemIndex;
		taskbar->OverlayHint = Demo<TTextEdit>("BadgeHint").GetEditText();
		taskbar->OverlayIcon =
			index == NoBadge ? TImageCollection{} : TImageCollection(std::array{ Demo<TImageList>("Badges").GetImages().GetAsset(index - 1) });
	}
};
