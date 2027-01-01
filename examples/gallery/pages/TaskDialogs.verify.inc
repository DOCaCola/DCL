class TTaskDialogsPageCheck final : public TTaskDialogsPage
{
public:
	using TTaskDialogsPage::TTaskDialogsPage;

protected:
	struct TAnswer
	{
		std::function<bool()> Ready;
		std::function<void()> Act;
	};

	// Gives the answers one after another, each once its condition holds.
	static void AnswerInTurn(std::vector<TAnswer> answers)
	{
		AnswerWhen(answers.front().Ready,
			[answers]
			{
				answers.front().Act();
				if (answers.size() > 1)
					AnswerInTurn({ answers.begin() + 1, answers.end() });
			});
	}

	void ClickTaskButton(std::string_view page, int id)
	{
		SendMessageW(Demo<TTaskDialog>(page).GetHandle(), TDM_CLICK_BUTTON, id, 0);
	}

	void Click(std::string_view sample)
	{
		SendMessageW(Demo<TButton>("Samples." + std::string(sample)).GetHandle(), BM_CLICK, 0, 0);
	}

	void Expect(std::wstring_view result, const char* failure)
	{
		if (Control<TLabel>("Views.Example.Options.Result").Caption != result)
			throw std::logic_error(failure);
	}

	bool OptionApplied() override
	{
		return std::ranges::all_of(Samples,
			[this](std::string_view name)
			{
				return (Demo<TTaskDialog>(name).Options & TDF_POSITION_RELATIVE_TO_WINDOW) != 0;
			});
	}

	void VerifyExample() override
	{
		const HWND host = HostForm().GetHandle();
		HWND owner = nullptr;
		AnswerNextDialog(
			[&owner](HWND box)
			{
				owner = GetWindow(box, GW_OWNER);
				PostMessageW(box, WM_COMMAND, IDNO, 0);
			});
		SetActiveWindow(host);
		if (Ask() != IDNO || owner != host)
			throw std::logic_error("Message box did not return its button or is not owned by the Gallery window");

		AnswerNextDialog(
			[](HWND dialog)
			{
				SendMessageW(dialog, TDM_CLICK_RADIO_BUTTON, 101, 0);
				SendMessageW(dialog, TDM_CLICK_BUTTON, 100, 0);
			});
		Click("Content.ShowPrintRange");
		Expect(L"Print range: Print, Current chapter, Always print this way: off",
			"Task dialog did not report its button, radio button and verification state");

		// The upload error shows its status link with the stored information icon in the footer.
		bool footerShown = false;
		AnswerNextDialog(
			[this, &footerShown](HWND dialog)
			{
				const auto& upload = Demo<TTaskDialog>("UploadFailed");
				footerShown = upload.FooterIcon == TTaskDialogIcon::Information && upload.GetHandle() == dialog;
				SendMessageW(dialog, TDM_CLICK_BUTTON, IDRETRY, 0);
			});
		Click("Content.ShowUploadFailed");
		if (!footerShown)
			throw std::logic_error("The upload error did not open with its footer icon");
		Expect(L"Upload failed: Retry", "The upload error did not report Retry");

		// Pause and resume the export, then open the folder once the timer has exported every page.
		bool paused = false;
		AnswerNextDialog(
			[this, &paused](HWND dialog)
			{
				const auto& export_ = Demo<TTaskDialog>("ExportProgress");
				SendMessageW(dialog, TDM_CLICK_BUTTON, ExportPause, 0);
				paused = export_.ProgressState == TProgressBarState::Paused && export_.DisabledButtons.Contains(ExportPause) &&
					!export_.DisabledButtons.Contains(ExportResume);
				SendMessageW(dialog, TDM_CLICK_BUTTON, ExportResume, 0);
				AnswerWhen(
					[this]
					{
						return exported == ExportPages;
					},
					[dialog]
					{
						SendMessageW(dialog, TDM_CLICK_BUTTON, ExportOpenFolder, 0);
					});
			});
		Click("Live.ShowExportProgress");
		if (!paused)
			throw std::logic_error("The export did not pause");
		Expect(L"Export progress: Open folder", "The export did not finish and enable its Open folder button");

		Click("Live.ShowSignOut");
		Expect(L"Sign out: Sign out now", "The sign-out countdown did not close its dialog");

		bool shielded = false;
		AnswerNextDialog(
			[this, &shielded](HWND dialog)
			{
				const auto& apply = Demo<TTaskDialog>("ApplySettings");
				SendMessageW(dialog, TDM_CLICK_VERIFICATION, TRUE, FALSE);
				shielded = apply.ElevationRequiredButtons.Contains(ApplyForAllUsers) && apply.ElevationRequiredButtons.Contains(ApplyForMe);
				SendMessageW(dialog, TDM_CLICK_BUTTON, ApplyForMe, 0);
			});
		Click("Live.ShowApplySettings");
		if (!shielded)
			throw std::logic_error("The verification check box did not put a shield on both commands");
		Expect(L"Apply settings: Apply only for me, Also update the shared printer profiles: on", "The settings dialog did not report its choice");

		// Choose the reviewers, go back to the first page and forward again, then publish and close the last page.
		// Each click waits until its page is the one shown.
		const auto shown = [this](std::string_view page)
		{
			return [this, page]
			{
				return Demo<TTaskDialog>(page).GetHandle() != nullptr;
			};
		};
		AnswerInTurn({
			{ shown("PublishStart"),
				[this]
				{
					SendMessageW(Demo<TTaskDialog>("PublishStart").GetHandle(), TDM_CLICK_RADIO_BUTTON, 103, 0);
					ClickTaskButton("PublishStart", WizardNext);
				} },
			{ shown("PublishReview"),
				[this]
				{
					ClickTaskButton("PublishReview", WizardBack);
				} },
			{ [this]
				{
					return Demo<TTaskDialog>("PublishReview").GetHandle() == nullptr;
				},
				[this]
				{
					ClickTaskButton("PublishStart", WizardNext);
				} },
			{ shown("PublishReview"),
				[this]
				{
					ClickTaskButton("PublishReview", WizardPublish);
				} },
			{ shown("PublishDone"),
				[this]
				{
					ClickTaskButton("PublishDone", IDCLOSE);
				} },
		});
		Click("Live.ShowPublishStart");
		if (Demo<TTaskDialog>("PublishStart").DefaultRadioButton != 103)
			throw std::logic_error("The wizard did not keep the choice when going back");
		Expect(L"Publish wizard: Published to the reviewers", "The wizard did not reach its last page");

		AnswerNextDialog(
			[](HWND dialog)
			{
				SendMessageW(dialog, TDM_CLICK_BUTTON, 100, 0);
			});
		Click("Live.ShowProofApproved");
		Expect(L"Proof approved: Order prints", "The custom icon dialog did not report its button");
	}
};
