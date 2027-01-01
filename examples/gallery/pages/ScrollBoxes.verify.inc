class TScrollBoxesPageCheck final : public TScrollBoxesPage
{
public:
	using TScrollBoxesPage::TScrollBoxesPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TScrollBox>("Checklist").BorderStyle == TBorderStyle::None;
	}

	void VerifyExample() override
	{
		auto& box = Demo<TScrollBox>("Checklist");
		const auto initial = box.GetScrollOffset();
		SCROLLBARINFO first{ sizeof(first) }, last{ sizeof(last) };
		if (!GetScrollBarInfo(box.GetHandle(), OBJID_VSCROLL, &first))
			throw std::logic_error("Scroll box has no vertical scroll bar");
		SendMessageW(Demo<TButton>("Jump").GetHandle(), BM_CLICK, 0, 0);
		if (!GetScrollBarInfo(box.GetHandle(), OBJID_VSCROLL, &last) || last.xyThumbTop <= first.xyThumbTop)
			throw std::logic_error("Scroll box thumb did not follow its content");
		box.SetScrollOffset(initial);
		VerifyWheel(box);
		VerifyTracking(box);
		VerifyStepMenu();
		VerifyResize(box);
	}

	static void Expect(bool ok, const char* failure)
	{
		if (!ok)
			throw std::logic_error(failure);
	}

	static LPARAM ScreenCenter(HWND window)
	{
		RECT bounds{};
		GetWindowRect(window, &bounds);
		return MAKELPARAM((bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2);
	}

	// The wheel scrolls the box, and with the option on the handler keeps it in place.
	void VerifyWheel(TScrollBox& box)
	{
		const auto initial = box.GetScrollOffset();
		const auto turn = [&box]
		{
			TurnWheel(box.GetHandle(), 1);
		};
		turn();
		const auto scrolled = box.GetScrollOffset();
		Expect(scrolled.Y > initial.Y && LoggedDetails == L"Delta -120, the box scrolls", "The wheel did not scroll the checklist");
		const auto option = Control<TCheckBox>("Views.Example.Options.HandleWheel").GetHandle();
		SendMessageW(option, BM_CLICK, 0, 0);
		turn();
		Expect(box.GetScrollOffset().Y == scrolled.Y && LoggedDetails == L"Delta -120, handled without scrolling",
			"The handled wheel still scrolled the checklist");
		SendMessageW(option, BM_CLICK, 0, 0);
		box.SetScrollOffset(initial);
	}

	// Scroll bars track the thumb by default, and the option switches the vertical bar's Tracking off and on again.
	void VerifyTracking(TScrollBox& box)
	{
		const auto option = Control<TCheckBox>("Views.Example.Options.Tracking").GetHandle();
		Expect(box.VertScrollBar.Tracking && SendMessageW(option, BM_GETCHECK, 0, 0) == BST_CHECKED,
			"The checklist does not track the thumb by default");
		SendMessageW(option, BM_CLICK, 0, 0);
		Expect(!box.VertScrollBar.Tracking && LoggedDetails == L"The steps move when the thumb is released",
			"Turning off Scroll while dragging did not stop tracking");
		SendMessageW(option, BM_CLICK, 0, 0);
		Expect(box.VertScrollBar.Tracking && LoggedDetails == L"The steps move while the thumb is dragged",
			"Turning on Scroll while dragging did not restore tracking");
	}

	// Keys for the open context menu, posted when the menu reports that it has opened so that its own message loop reads them.
	inline static std::vector<WPARAM> MenuKeys;

	static void CALLBACK MenuOpened(HWINEVENTHOOK, DWORD, HWND menu, LONG, LONG, DWORD, DWORD)
	{
		for (const auto key : MenuKeys)
		{
			PostMessageW(menu, WM_KEYDOWN, key, 1);
			PostMessageW(menu, WM_KEYUP, key, 0xC0000001);
		}
		MenuKeys.clear();
	}

	// Context requests come from the keyboard on the focused step and from the pointer on another step. The keys close the menu
	// or choose one of its commands while it is open.
	void VerifyStepMenu()
	{
		const auto request = [](HWND step, LPARAM at, std::initializer_list<WPARAM> keys)
		{
			MenuKeys.assign(keys);
			const auto hook = SetWinEventHook(EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, MenuOpened, GetCurrentProcessId(),
				GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT);
			SendMessageW(step, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(step), at);
			UnhookWinEvent(hook);
			Expect(MenuKeys.empty(), "The step context menu did not open");
		};
		const auto steps = [this](bool done)
		{
			for (int step = 0; step < StepCount; ++step)
				if (Demo<TCheckBox>(std::format("Checklist.Step{}", step)).Checked != done)
					return false;
			return true;
		};
		const auto first = Demo<TCheckBox>("Checklist.Step0").GetHandle();
		const auto third = Demo<TCheckBox>("Checklist.Step2").GetHandle();
		const LPARAM keyboard = MAKELPARAM(-1, -1);
		SetFocus(first);
		request(first, keyboard, { VK_ESCAPE });
		Expect(LoggedDetails == L"Requested from the keyboard", "The keyboard context request was not reported");
		request(third, ScreenCenter(third), { VK_ESCAPE });
		Expect(LoggedDetails.starts_with(L"Requested by the pointer at "), "The pointer context request was not reported");
		request(first, keyboard, { VK_DOWN, VK_RETURN });
		Expect(steps(true) && LoggedDetails == L"Every step checked", "Check every step did not check the steps");
		request(first, keyboard, { VK_DOWN, VK_DOWN, VK_RETURN });
		Expect(steps(false) && LoggedDetails == L"Every step cleared", "Clear every step did not clear the steps");
	}

	// The checklist is anchored on all sides, so a wider example area widens it and raises OnResize with the new size.
	// Hiding the navigation pane, as View > Navigation does, widens the page on any display, also when the Gallery already
	// fills the work area. A narrower window would scroll the example area instead.
	void VerifyResize(TScrollBox& box)
	{
		auto& navigation = *GetFormComponent<TPanel>(HostForm(), "NavigationPane").Get();
		const auto before = box.GetNativeBounds()->Width;
		navigation.Visible = false;
		TApplication(GetContext()).ProcessMessages();
		RECT client{};
		GetClientRect(box.GetHandle(), &client);
		Expect(box.GetNativeBounds()->Width > before && LoggedDetails == std::format(L"Client area {} \u00d7 {} pixels", client.right, client.bottom),
			"A wider page did not report the new checklist size");
		navigation.Visible = true;
		TApplication(GetContext()).ProcessMessages();
		Expect(box.GetNativeBounds()->Width == before, "The checklist did not return to its size");
	}
};
