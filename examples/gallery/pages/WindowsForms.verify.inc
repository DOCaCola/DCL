class TWindowsFormsPageCheck final : public TWindowsFormsPage
{
public:
	using TWindowsFormsPage::TWindowsFormsPage;

protected:
	bool OptionApplied() override
	{
		return Lab ? Lab->FormStyle == TFormStyle::StayOnTop : OptionChecked();
	}

	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		const auto style = [](TForm& form)
		{
			return GetWindowLongPtrW(form.GetHandle(), GWL_STYLE);
		};
		const auto extended = [](TForm& form)
		{
			return GetWindowLongPtrW(form.GetHandle(), GWL_EXSTYLE);
		};
		const auto click = [this](std::string_view button)
		{
			SendMessageW(Demo<TBitBtn>(button).GetHandle(), BM_CLICK, 0, 0);
		};
		auto& maximized = Demo<TCheckBox>("Samples.Desk.OpenMaximized");
		maximized.Checked = true;
		click("Samples.Desk.OpenDesk");
		auto& desk = *Desk;
		auto* lead = desk.ActiveMDIChild.Get();
		expect(desk.MDIChildCount == 3 && lead->Caption == L"City desk" && IsZoomed(lead->GetHandle()), "The lead story did not open maximized");
		const auto menu = GetMenu(desk.GetHandle());
		wchar_t heading[16]{};
		GetMenuStringW(menu, 2, heading, 16, MF_BYPOSITION);
		expect(std::wstring_view(heading) == L"&Story" && GetMenuItemID(menu, GetMenuItemCount(menu) - 1) == SC_CLOSE,
			"The maximized story did not merge its menu and caption buttons into the frame menu bar");
		auto& commands = *desk.GetActionList().Get();
		commands.GetAction(0).Execute();
		auto& story = *desk.ActiveMDIChild.Get();
		expect(desk.MDIChildCount == 4 && story.Caption == L"Untitled 1", "New story did not open a document");
		commands.GetAction(5).Execute();
		expect(desk.TileMode == TTileMode::Vertical && !IsZoomed(story.GetHandle()), "Tile vertically did not arrange the stories");
		SendMessageW(GetWindow(story.GetHandle(), GW_CHILD), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"Harbour bridge"));
		expect(story.Caption == L"Untitled 1 *", "Typing did not mark the story unsaved");
		AnswerNextDialog(
			[](HWND box)
			{
				SendMessageW(box, WM_COMMAND, IDCANCEL, 0);
			});
		story.Close();
		expect(story.HandleAllocated() && desk.MDIChildCount == 4, "Cancel did not keep the unsaved story open");
		AnswerNextDialog(
			[](HWND box)
			{
				SendMessageW(box, WM_COMMAND, IDNO, 0);
			});
		story.Close();
		expect(!story.HandleAllocated() && desk.MDIChildCount == 3, "Don't save did not close the story");
		desk.Close();
		expect(!desk.HandleAllocated(), "The issue desk did not close");

		auto& nativeMenu = Demo<TRadioButton>("Samples.Desk.NativeMenu");
		auto& actionMenu = Demo<TRadioButton>("Samples.Desk.ActionMenu");
		nativeMenu.Checked = false;
		actionMenu.Checked = true;
		click("Samples.Desk.OpenDesk");
		expect(!GetMenu(Desk->GetHandle()) && Desk->MDIChildCount == 3 && IsZoomed(Desk->ActiveMDIChild.Get()->GetHandle()),
			"The action menu desk did not open its maximized lead story");
		Desk->Close();
		actionMenu.Checked = false;
		nativeMenu.Checked = true;
		maximized.Checked = false;

		click("Samples.Types.ToolPalette");
		expect((extended(*Palette) & WS_EX_TOOLWINDOW) && (style(*Palette) & WS_THICKFRAME), "The palette is not a sizable tool window");
		Palette->Close();
		click("Samples.Types.SplashScreen");
		expect(!(style(*Splash) & WS_CAPTION) && (extended(*Splash) & WS_EX_LAYERED), "The splash screen is not a borderless layered window");
		Splash->Close();

		LONG_PTR setupStyle = 0;
		AnswerWhen(
			[this]
			{
				return Setup && Setup->HandleAllocated() && IsWindowVisible(Setup->GetHandle());
			},
			[this, &setupStyle, extended]
			{
				setupStyle = extended(*Setup);
				SendMessageW(static_cast<TButton&>(*Setup->FindComponent("Ok")).GetHandle(), BM_CLICK, 0, 0);
			});
		click("Samples.Types.PageSetup");
		expect((setupStyle & WS_EX_CONTEXTHELP) && PageSetup == L"A4 (210 \u00d7 297 mm), portrait, Normal (20 mm)",
			"Page setup did not show the help button or return its choice");

		click("Samples.Types.WindowLab");
		auto& border = static_cast<TComboBox&>(*Lab->FindComponent("Border"));
		const auto window = Lab->GetHandle();
		RECT originalClient{}, originalWindow{};
		GetClientRect(window, &originalClient);
		GetWindowRect(window, &originalWindow);
		SetFocus(border.GetHandle());
		for (auto value : { TFormBorderStyle::Dialog, TFormBorderStyle::ToolWindow, TFormBorderStyle::None, TFormBorderStyle::Single,
				 TFormBorderStyle::SizeToolWindow, TFormBorderStyle::Window })
		{
			SendMessageW(border.GetHandle(), WM_KEYDOWN, value == TFormBorderStyle::Window ? VK_HOME : VK_DOWN, 0);
			const auto actualStyle = style(*Lab);
			const bool sizable = value == TFormBorderStyle::Window || value == TFormBorderStyle::Dialog || value == TFormBorderStyle::SizeToolWindow;
			const bool tool = value == TFormBorderStyle::ToolWindow || value == TFormBorderStyle::SizeToolWindow;
			expect(Lab->BorderStyle == value && bool(actualStyle & WS_THICKFRAME) == sizable && bool(extended(*Lab) & WS_EX_TOOLWINDOW) == tool &&
					bool(actualStyle & WS_CAPTION) == (value != TFormBorderStyle::None),
				"Border selection did not change the shown frame");
			RECT client{}, outer{};
			GetClientRect(Lab->GetHandle(), &client);
			GetWindowRect(Lab->GetHandle(), &outer);
			expect(EqualRect(&client, &originalClient) && outer.left == originalWindow.left && outer.top == originalWindow.top &&
					GetFocus() == border.GetHandle(),
				"Changing a border moved the window, resized its client or lost keyboard focus");
		}
		SendMessageW(static_cast<TCheckBox&>(*Lab->FindComponent("Cutout")).GetHandle(), BM_CLICK, 0, 0);
		SendMessageW(static_cast<TTrackBar&>(*Lab->FindComponent("Opacity")).GetHandle(), WM_KEYDOWN, VK_HOME, 0);
		BYTE alpha = 0;
		DWORD flags = 0;
		COLORREF key = 0;
		expect(GetLayeredWindowAttributes(Lab->GetHandle(), &key, &alpha, &flags) && (flags & LWA_COLORKEY) && (flags & LWA_ALPHA) && alpha == 76 &&
				key == RGB(Glass.Red, Glass.Green, Glass.Blue),
			"The window lab did not apply its transparent color and opacity");
		Lab->Close();
		VerifyProofEvents(expect, click);
	}

	// Each step acts like the user: buttons, a switch to the Gallery, and the proof window's own Close button.
	template<class TExpect, class TClick>
	void VerifyProofEvents(const TExpect& expect, const TClick& click)
	{
		const auto sequence = [this](std::size_t from)
		{
			std::wstring text;
			for (const auto& step : std::span(ProofEvents).subspan(from))
				text += (text.empty() ? L"" : L" ") + step;
			return text;
		};
		const auto check = [&](std::size_t from, std::wstring_view wanted, const char* failure)
		{
			expect(sequence(from) == wanted, failure);
		};
		click("Samples.Events.OpenProof");
		check(0, L"Show Activate Shown", "The proof window did not report its first presentation");
		auto from = ProofEvents.size();
		SetActiveWindow(HostForm().GetHandle());
		check(from, L"Deactivate", "Switching to the Gallery did not deactivate the proof window");
		from = ProofEvents.size();
		click("Samples.Events.HideProof");
		check(from, L"Hide", "Hide did not report the hidden proof window");
		from = ProofEvents.size();
		click("Samples.Events.OpenProof");
		check(from, L"Show Activate", "Showing the proof window again did not report Show without Shown");

		const auto veto = Control<TCheckBox>("Views.Example.Options.VetoClose").GetHandle();
		const auto closeButton = static_cast<TButton&>(*Proof->FindComponent("Close")).GetHandle();
		// A click into another window activates that window before the control sees the press.
		const auto clickIn = [](TForm& window, HWND control)
		{
			SetActiveWindow(window.GetHandle());
			SendMessageW(control, BM_CLICK, 0, 0);
		};
		const auto clickClose = [&]
		{
			SetActiveWindow(Proof->GetHandle());
			from = ProofEvents.size();
			SendMessageW(closeButton, BM_CLICK, 0, 0);
		};
		clickIn(HostForm(), veto);
		clickClose();
		check(from, L"CloseQuery refused", "The refused close did not keep the proof window open");
		expect(IsWindowVisible(Proof->GetHandle()), "The refused close hid the proof window");
		clickIn(HostForm(), veto);
		clickClose();
		check(from, L"CloseQuery Close Deactivate Hide", "The accepted close did not report its events");
		expect(!Proof->HandleAllocated() && Demo<TLabel>("Samples.Events.Timeline").Caption.ends_with(L"Hide"),
			"The proof window did not close or the timeline missed the last step");
	}
};
