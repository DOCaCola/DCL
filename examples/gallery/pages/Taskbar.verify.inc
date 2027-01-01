class TTaskbarPageCheck final : public TTaskbarPage
{
public:
	using TTaskbarPage::TTaskbarPage;

protected:
	// The desktop of the check has no taskbar, so the check reads the component that drives the button.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		const auto press = [](HWND window, WPARAM key)
		{
			SendMessageW(window, WM_KEYDOWN, key, 0);
			SendMessageW(window, WM_KEYUP, key, 0xC0000001);
		};
		const auto click = [this](std::string_view name)
		{
			SendMessageW(Demo<TWinControl>(name).GetHandle(), BM_CLICK, 0, 0);
		};

		for (const auto& [choice, state, details] :
			{ std::tuple{ "StateIndeterminate", TTaskbarProgressState::Indeterminate, L"Progress state: Indeterminate" },
				{ "StateError", TTaskbarProgressState::Error, L"Progress state: Error" },
				{ "StatePaused", TTaskbarProgressState::Paused, L"Progress state: Paused" },
				{ "StateNone", TTaskbarProgressState::None, L"Progress state: None" },
				{ "StateNormal", TTaskbarProgressState::Normal, L"Progress state: Normal" } })
		{
			click(choice);
			expect(taskbar->ProgressState == state && LoggedDetails == details, "Choosing a progress state did not reach the taskbar button");
		}
		const auto value = Demo<TTrackBar>("Value").GetHandle();
		press(value, VK_HOME);
		press(value, VK_RIGHT);
		expect(taskbar->ProgressValue == 1 && taskbar->ProgressMaxValue == 100 && LoggedDetails == L"1 of 100",
			"Moving the value did not reach the taskbar button");

		const auto badge = reinterpret_cast<HWND>(SendMessageW(Demo<TComboBoxEx>("Badge").GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0));
		press(badge, VK_HOME);
		press(badge, VK_DOWN);
		press(badge, VK_DOWN);
		const auto attention = Demo<TImageList>("Badges").GetImages().GetAsset(1);
		expect(taskbar->OverlayIcon.GetCount() == 1 && taskbar->OverlayIcon.GetAsset(0) == attention &&
				taskbar->OverlayHint == L"Export needs attention" && LoggedDetails == taskbar->OverlayHint,
			"Choosing an icon did not reach the taskbar button");
		const auto description = Demo<TTextEdit>("BadgeHint").GetHandle();
		SendMessageW(description, EM_SETSEL, 0, -1);
		SendMessageW(description, WM_CHAR, L'!', 0);
		expect(taskbar->OverlayHint == L"!" && LoggedDetails == L"Description: !", "Typing a description did not reach the taskbar button");

		// Leaving clears the button, and coming back shows the page's settings again.
		SetPageActive(false);
		expect(taskbar->ProgressState == TTaskbarProgressState::None && taskbar->OverlayIcon.GetCount() == 0,
			"Leaving the page did not clear the taskbar button");
		SetPageActive(true);
		expect(taskbar->ProgressState == TTaskbarProgressState::Normal && taskbar->ProgressValue == 1 && taskbar->OverlayIcon.GetCount() == 1,
			"Returning to the page did not show its settings again");

		// The export counts to the end by itself, waits while it is paused, and stops when the page is left.
		const auto waitUntil = [this](auto condition)
		{
			const auto deadline = GetTickCount64() + 10000;
			while (!condition() && GetTickCount64() < deadline)
			{
				MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
				TApplication(GetContext()).ProcessMessages();
			}
		};
		auto& timer = Demo<TTimer>("ExportTimer");
		click("Export");
		expect(taskbar->ProgressValue == 0 && taskbar->OverlayIcon.GetCount() == 0 && LoggedDetails == L"Export started",
			"The export did not start from an empty button");
		waitUntil(
			[this]
			{
				return taskbar->ProgressValue >= 10;
			});
		click("StatePaused");
		const auto paused = taskbar->GetProgressValue();
		const auto later = GetTickCount64() + 300;
		waitUntil(
			[later]
			{
				return GetTickCount64() >= later;
			});
		expect(paused >= 10 && taskbar->ProgressValue == paused, "The paused export kept counting");
		click("StateNormal");
		waitUntil(
			[this]
			{
				return LoggedDetails == L"Export finished";
			});
		expect(!timer.Enabled && taskbar->ProgressState == TTaskbarProgressState::None && taskbar->OverlayIcon.GetCount() == 1 &&
				taskbar->OverlayHint == L"Export finished",
			"The finished export did not show the Done icon");
		click("Export");
		SetPageActive(false);
		expect(!timer.Enabled, "Leaving the page did not stop the export");
		SetPageActive(true);
	}
};
