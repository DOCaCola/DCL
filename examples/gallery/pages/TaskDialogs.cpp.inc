class TTaskDialogsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_TaskDialogs::Fields FormFields;

	void Handle_ShowSampleClick(TComponent& sender)
	{
		// Each Show<Sample> button opens the task dialog named <Sample>.
		auto& dialog = Demo<TTaskDialog>(sender.GetName().substr(4));
		dialog.Execute(HostForm());
		std::wstring result = ButtonCaption(dialog, dialog.ModalResult);
		if (dialog.RadioButtons.GetCount())
			result += L", " + Plain(dialog.RadioButtons.GetItem((dialog.RadioButton - 101) / 2));
		if (!dialog.VerificationText.empty())
			result += std::format(L", {}: {}", dialog.VerificationText, dialog.Verified ? L"on" : L"off");
		ShowResult(sender, result);
	}

	void Handle_MessageBoxClick(TComponent& sender)
	{
		const int id = Ask();
		const std::wstring answer = id == IDYES ? L"Yes" : id == IDNO ? L"No" : L"Cancel";
		Log(sender, L"MessageBox", answer);
		ShowResult(sender, answer);
	}

	void Handle_DialogButton(TComponent& sender, int id, bool&)
	{
		Log(sender, L"OnButtonClicked", ButtonCaption(static_cast<TTaskDialog&>(sender), id));
	}

	void Handle_UploadButton(TComponent& sender, int id, bool& close)
	{
		auto& dialog = static_cast<TTaskDialog&>(sender);
		if (id == CopyDetails)
		{
			// The dialog stays open, so the user can still retry after copying the details.
			TApplication(GetContext()).Clipboard.SetText(dialog.ExpandedText);
			close = false;
		}
		Log(sender, L"OnButtonClicked", ButtonCaption(dialog, id));
	}

	void Handle_DialogChoice(TComponent& sender, int id)
	{
		Log(sender, L"OnRadioButtonClicked", Plain(static_cast<TTaskDialog&>(sender).RadioButtons.GetItem((id - 101) / 2)));
	}

	void Handle_DialogVerified(TComponent& sender, bool checked)
	{
		Log(sender, L"OnVerificationClicked", checked ? L"Checked" : L"Cleared");
	}

	void Handle_DialogExpanded(TComponent& sender, bool expanded)
	{
		Log(sender, L"OnExpanded", expanded ? L"Details shown" : L"Details hidden");
	}

	void Handle_DialogLink(TComponent& sender, const std::wstring& link)
	{
		Log(sender, L"OnHyperlinkClicked", link);
	}

	// The export advances one page per timer tick, about five pages a second, until it is paused or finished.
	void Handle_ExportShow(TComponent& sender)
	{
		auto& dialog = static_cast<TTaskDialog&>(sender);
		exported = 0;
		exportPaused = false;
		dialog.DisabledButtons = TIndexSet{ ExportResume, ExportOpenFolder };
		dialog.ProgressPosition = 0;
		dialog.ProgressState = TProgressBarState::Normal;
		dialog.Title = L"Exporting page images";
		dialog.Text = ExportText();
	}

	void Handle_ExportTick(TComponent& sender, unsigned int, bool&)
	{
		if (exportPaused || exported == ExportPages)
			return;
		auto& dialog = static_cast<TTaskDialog&>(sender);
		dialog.ProgressPosition = ++exported;
		dialog.Text = ExportText();
		if (exported == ExportPages)
		{
			dialog.Title = L"Export finished";
			dialog.DisabledButtons = TIndexSet{ ExportPause, ExportResume };
			Log(sender, L"OnTimer", L"Export finished");
		}
	}

	void Handle_ExportButton(TComponent& sender, int id, bool& close)
	{
		auto& dialog = static_cast<TTaskDialog&>(sender);
		if (id == ExportPause || id == ExportResume)
		{
			// Pause and Resume take turns being enabled, and the dialog stays open.
			exportPaused = id == ExportPause;
			dialog.SetButtonEnabled(ExportPause, !exportPaused);
			dialog.SetButtonEnabled(ExportResume, exportPaused);
			dialog.ProgressState = exportPaused ? TProgressBarState::Paused : TProgressBarState::Normal;
			dialog.Title = exportPaused ? L"Export paused" : L"Exporting page images";
			close = false;
		}
		Log(sender, L"OnButtonClicked", ButtonCaption(dialog, id));
	}

	void Handle_SignOutShow(TComponent& sender)
	{
		auto& dialog = static_cast<TTaskDialog&>(sender);
		dialog.ProgressPosition = SignOutMilliseconds;
		ShowCountdown(dialog, SignOutMilliseconds);
	}

	// The bar runs down with the elapsed time and turns yellow for the last three seconds. At zero the dialog signs out by itself.
	void Handle_SignOutTick(TComponent& sender, unsigned int elapsed, bool&)
	{
		auto& dialog = static_cast<TTaskDialog&>(sender);
		if (elapsed >= SignOutMilliseconds)
		{
			dialog.Close(SignOutNow);
			return;
		}
		dialog.ProgressPosition = SignOutMilliseconds - elapsed;
		ShowCountdown(dialog, SignOutMilliseconds - elapsed);
	}

	void Handle_ApplyShow(TComponent& sender)
	{
		static_cast<TTaskDialog&>(sender).ElevationRequiredButtons = TIndexSet{ ApplyForAllUsers };
	}

	// The shared printer profiles need administrator approval, so with them included both commands carry the shield.
	void Handle_ApplyVerified(TComponent& sender, bool checked)
	{
		static_cast<TTaskDialog&>(sender).SetButtonElevationRequired(ApplyForMe, checked);
		Log(sender, L"OnVerificationClicked", checked ? L"Both commands need approval" : L"Only all users needs approval");
	}

	// The wizard's pages are separate task dialogs that take turns in one window.
	void Handle_OpenWizard(TComponent& sender)
	{
		auto& start = Demo<TTaskDialog>("PublishStart");
		destination = FirstDestination;
		start.DefaultRadioButton = FirstDestination;
		start.Execute(HostForm());
		ShowResult(sender, start.ModalResult == IDCLOSE ? L"Published to " + std::wstring(Destination()) : ButtonCaption(start, start.ModalResult));
	}

	void Handle_PublishChoice(TComponent& sender, int id)
	{
		destination = id;
		Handle_DialogChoice(sender, id);
	}

	void Handle_PublishStartButton(TComponent& sender, int id, bool&)
	{
		auto& start = static_cast<TTaskDialog&>(sender);
		Log(sender, L"OnButtonClicked", ButtonCaption(start, id));
		if (id != WizardNext)
			return;
		auto& review = Demo<TTaskDialog>("PublishReview");
		review.Text = std::format(L"Proof 12 goes to {}.", Destination());
		start.Navigate(review);
	}

	void Handle_PublishReviewButton(TComponent& sender, int id, bool&)
	{
		auto& review = static_cast<TTaskDialog&>(sender);
		Log(sender, L"OnButtonClicked", ButtonCaption(review, id));
		if (id == WizardBack)
		{
			auto& start = Demo<TTaskDialog>("PublishStart");
			start.DefaultRadioButton = destination;
			review.Navigate(start);
		}
		else if (id == WizardPublish)
		{
			auto& progress = Demo<TTaskDialog>("PublishProgress");
			published = 0;
			progress.ProgressPosition = 0;
			progress.Text = UploadText();
			review.Navigate(progress);
		}
	}

	void Handle_PublishTick(TComponent& sender, unsigned int, bool&)
	{
		auto& progress = static_cast<TTaskDialog&>(sender);
		published = std::min(published + 3, ExportPages);
		progress.ProgressPosition = published;
		progress.Text = UploadText();
		if (published < ExportPages)
			return;
		auto& done = Demo<TTaskDialog>("PublishDone");
		done.Text = std::format(L"Proof 12 is now with {}.", Destination());
		progress.Navigate(done);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool centered = OptionChecked();
		for (const auto name : Samples)
		{
			auto& dialog = Demo<TTaskDialog>(name);
			dialog.Options =
				centered ? dialog.Options | TDF_POSITION_RELATIVE_TO_WINDOW : dialog.Options & ~std::int64_t{ TDF_POSITION_RELATIVE_TO_WINDOW };
		}
		Log(sender, L"OnClick", centered ? L"Task dialogs center on this window" : L"Task dialogs center on the screen");
	}

protected:
	static constexpr int CopyDetails = 100;
	static constexpr int ExportPause = 100, ExportResume = 102, ExportOpenFolder = 104;
	static constexpr int SignOutNow = 102;
	static constexpr int ApplyForAllUsers = 100, ApplyForMe = 102;
	static constexpr int WizardNext = 100, WizardBack = 100, WizardPublish = 102;
	static constexpr int FirstDestination = 101;
	static constexpr int ExportPages = 24;
	static constexpr unsigned int SignOutMilliseconds = 10000;
	static constexpr std::array<std::string_view, 12> Samples{ "SaveChanges", "ExportChoice", "PrintRange", "UploadFailed", "ExportProgress",
		"Waiting", "WhatsNew", "InstallFonts", "SignOut", "ApplySettings", "PublishStart", "ProofApproved" };

	int exported = 0;
	bool exportPaused = false;
	int destination = FirstDestination;
	int published = 0;

	// A command link's note follows its first line, and & marks the access key.
	static std::wstring Plain(std::wstring_view caption)
	{
		std::wstring text(caption.substr(0, caption.find(L'\n')));
		std::erase(text, L'&');
		return text;
	}

	// Custom buttons have the IDs 100, 102, ... in the order of the Buttons list.
	static std::wstring ButtonCaption(TTaskDialog& dialog, int id)
	{
		switch (id)
		{
			case IDOK:
				return L"OK";
			case IDCANCEL:
				return L"Cancel";
			case IDRETRY:
				return L"Retry";
			case IDYES:
				return L"Yes";
			case IDNO:
				return L"No";
			case IDCLOSE:
				return L"Close";
			default:
				return Plain(dialog.Buttons.GetItem((id - 100) / 2));
		}
	}

	std::wstring ExportText() const
	{
		const int secondsLeft = (ExportPages - exported + 4) / 5;
		if (exported == ExportPages)
			return std::format(L"All {} page images are saved.", ExportPages);
		if (secondsLeft == 1)
			return std::format(L"Page {} of {}, almost done.", exported, ExportPages);
		return std::format(L"Page {} of {}, about {} seconds left.", exported, ExportPages, secondsLeft);
	}

	// The title changes once a second; the bar turns yellow for the last three seconds.
	static void ShowCountdown(TTaskDialog& dialog, unsigned int millisecondsLeft)
	{
		const unsigned int seconds = (millisecondsLeft + 999) / 1000;
		const auto title = std::format(L"You will be signed out in {} {}", seconds, seconds == 1 ? L"second" : L"seconds");
		if (dialog.Title == title)
			return;
		dialog.Title = title;
		dialog.ProgressState = seconds <= 3 ? TProgressBarState::Paused : TProgressBarState::Normal;
	}

	std::wstring UploadText() const
	{
		return std::format(L"Uploading page {} of {}.", published, ExportPages);
	}

	std::wstring_view Destination() const
	{
		static constexpr std::array<std::wstring_view, 3> destinations{ L"the print shop", L"the reviewers", L"the shared archive" };
		return destinations[(destination - FirstDestination) / 2];
	}

	void ShowResult(TComponent& sample, const std::wstring& result)
	{
		Control<TLabel>("Views.Example.Options.Result").Caption = std::format(L"{}: {}", static_cast<TButton&>(sample).Caption, result);
	}

	int Ask()
	{
		return TApplication(GetContext())
			.MessageBox(L"The print shop already has a proof of Harbour Notes.\n\nReplace it with the current version?", L"Harbour Notes",
				MB_YESNOCANCEL | MB_ICONWARNING);
	}
};
