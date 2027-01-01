class TToolbarsPageCheck final : public TToolbarsPage
{
public:
	using TToolbarsPage::TToolbarsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TControlBar>("Tray").DrawingStyle == TBarDrawingStyle::Flat;
	}

	void VerifyExample() override
	{
		auto& bands = Demo<TCoolBar>("Bands");
		auto& document = Demo<TToolBar>("Bands.DocumentTools");
		REBARBANDINFOW info{ sizeof(info) };
		info.fMask = RBBIM_CHILD;
		if (bands.GetBandCount() != 2 || document.GetItemCount() != 3 ||
			!SendMessageW(bands.GetHandle(), RB_GETBANDINFOW, 0, reinterpret_cast<LPARAM>(&info)) || info.hwndChild != document.GetHandle())
			throw std::logic_error("Cool bar does not host the Document toolbar in its first band");
		auto& bar = Demo<TToolBar>("Tray.Commands");
		for (auto style : { TBarDrawingStyle::Flat, TBarDrawingStyle::Normal })
		{
			bar.SetDrawingStyle(style);
			const auto button = bar.GetItemRect(0).value();
			const auto bounds = bar.GetNativeBounds().value();
			if (button.Height < MulDiv(22, GetDpiForWindow(bar.GetHandle()), 96) || button.Top + button.Height > bounds.Height || bounds.Left <= 0)
				throw std::logic_error("Toolbar band clipped a button or its grip");
		}
		VerifyChevron(bands, document);
		VerifyLineTools();
	}

private:
	// The side toolbar stacks its buttons, its commands act on the caret line, and the option moves it to the other side.
	void VerifyLineTools()
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& lineTools = Demo<TToolBar>("LineTools");
		auto& draft = Demo<TTextEdit>("Draft");
		const auto bar = lineTools.GetHandle();
		const auto first = lineTools.GetItemRect(0).value(), second = lineTools.GetItemRect(1).value();
		expect((GetWindowLongPtrW(bar, GWL_STYLE) & CCS_VERT) != 0 && lineTools.GetItemCount() == 4 && second.Left == first.Left &&
				second.Top >= first.Top + first.Height,
			"The line toolbar does not stack its buttons vertically");
		const auto side = [&]
		{
			RECT tools{}, text{};
			GetWindowRect(bar, &tools);
			GetWindowRect(draft.GetHandle(), &text);
			return tools.right <= text.left ? -1 : tools.left >= text.right ? 1 : 0;
		};
		expect(side() == -1, "The line toolbar is not left of the draft");

		TApplication app(GetContext());
		const auto click = [&](std::size_t button)
		{
			const auto bounds = lineTools.GetItemRect(button).value();
			const auto point = MAKELPARAM(bounds.Left + bounds.Width / 2, bounds.Top + bounds.Height / 2);
			PostMessageW(bar, WM_LBUTTONDOWN, MK_LBUTTON, point);
			PostMessageW(bar, WM_LBUTTONUP, 0, point);
			app.ProcessMessages();
		};
		const auto original = draft.GetEditText();
		const auto firstLine = original.substr(0, original.find(L"\r\n"));
		SendMessageW(draft.GetHandle(), EM_SETSEL, 0, 0);
		click(3);
		const auto moved = draft.GetEditText();
		expect(moved.find(L"\r\n" + firstLine + L"\r\n") != std::wstring::npos && !moved.starts_with(firstLine) &&
				LoggedDetails.starts_with(L"Move line down: "),
			"Move line down did not move the caret line");
		click(0);
		expect(draft.GetEditText().find(L"\r\n\t" + firstLine) != std::wstring::npos, "Indent line did not indent the moved line");
		click(1);
		click(2);
		expect(draft.GetEditText() == original, "Outdent line and Move line up did not restore the draft");

		const auto option = Control<TCheckBox>("Views.Example.Options.LinesOnRight").GetHandle();
		SendMessageW(option, BM_CLICK, 0, 0);
		expect(side() == 1 && (GetWindowLongPtrW(lineTools.GetHandle(), GWL_STYLE) & CCS_VERT) != 0 &&
				LoggedDetails == L"Line tools on the right of the draft",
			"The option did not move the vertical line toolbar to the right");
		SendMessageW(option, BM_CLICK, 0, 0);
		expect(side() == -1, "The option did not move the line toolbar back to the left");
	}

	// Captions of the overflow menu, read when it opens. The posted keys then choose its last command.
	inline static std::vector<std::wstring> MenuCaptions;

	static void CALLBACK MenuOpened(HWINEVENTHOOK, DWORD, HWND window, LONG, LONG, DWORD, DWORD)
	{
		const auto menu = reinterpret_cast<HMENU>(SendMessageW(window, MN_GETHMENU, 0, 0));
		const int count = GetMenuItemCount(menu);
		MenuCaptions.clear();
		for (int index = 0; index < count; ++index)
		{
			wchar_t caption[80]{};
			GetMenuStringW(menu, index, caption, 80, MF_BYPOSITION);
			std::wstring text(caption);
			text.erase(std::min(text.find(L'\t'), text.size()));
			std::erase(text, L'&');
			MenuCaptions.push_back(text);
		}
		for (int index = 0; index < count; ++index)
			PostMessageW(window, WM_KEYDOWN, VK_DOWN, 0);
		PostMessageW(window, WM_KEYDOWN, VK_RETURN, 0);
	}

	// Runs input that opens the overflow menu and expects it to list the clipped buttons and to run the last one.
	void ExpectOverflowMenu(const std::vector<std::wstring>& clipped, const std::function<void()>& input, const char* failure)
	{
		MenuCaptions.clear();
		LoggedDetails.clear();
		const auto hook = SetWinEventHook(EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, MenuOpened, GetCurrentProcessId(),
			GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT);
		input();
		UnhookWinEvent(hook);
		if (MenuCaptions != clipped || !LoggedDetails.starts_with(clipped.back() + L": the draft has "))
			throw std::logic_error(failure);
	}

	// The index of the band that holds a child window. Dragging a grip across another band's grip reorders the bands.
	static int BandOf(HWND rebar, HWND child)
	{
		const int count = static_cast<int>(SendMessageW(rebar, RB_GETBANDCOUNT, 0, 0));
		for (int index = 0; index < count; ++index)
		{
			REBARBANDINFOW band{ sizeof(band) };
			band.fMask = RBBIM_CHILD;
			SendMessageW(rebar, RB_GETBANDINFOW, index, reinterpret_cast<LPARAM>(&band));
			if (band.hwndChild == child)
				return index;
		}
		throw std::logic_error("The cool bar lost the Document toolbar");
	}

	// The rectangle and the header (grip and caption) of a band, in cool bar client coordinates.
	static std::pair<RECT, RECT> BandParts(HWND rebar, int index)
	{
		RECT band{}, header{};
		SendMessageW(rebar, RB_GETRECT, index, reinterpret_cast<LPARAM>(&band));
		SendMessageW(rebar, RB_GETBANDBORDERS, index, reinterpret_cast<LPARAM>(&header));
		return { band, header };
	}

	// Drags the grip of the band after the Document band within its row to a client x of the cool bar and returns where the grip
	// started.
	static int DragFindGrip(HWND rebar, HWND toolbar, int to)
	{
		const auto [band, header] = BandParts(rebar, BandOf(rebar, toolbar) + 1);
		const int from = band.left + header.left / 2;
		const int row = (band.top + band.bottom) / 2;
		SendMessageW(rebar, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(from, row));
		SendMessageW(rebar, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM((from + to) / 2, row));
		SendMessageW(rebar, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(to, row));
		SendMessageW(rebar, WM_LBUTTONUP, 0, MAKELPARAM(to, row));
		return from;
	}

	// Dragging the Find band's grip up to the Document band's header narrows the Document band below its toolbar. A click on the
	// chevron and F4 on the toolbar then open the overflow menu with the buttons that do not fit, and the option removes the chevron
	// and brings it back.
	void VerifyChevron(TCoolBar& bands, TToolBar& document)
	{
		const auto rebar = bands.GetHandle();
		const auto toolbar = document.GetHandle();
		const auto [documentBand, documentHeader] = BandParts(rebar, BandOf(rebar, toolbar));
		const int openedGrip = DragFindGrip(rebar, toolbar, documentBand.left + documentHeader.left + 1);
		const std::array<std::wstring, 3> captions{ L"New", L"Open", L"Save" };
		RECT client{};
		GetClientRect(toolbar, &client);
		std::vector<std::wstring> clipped;
		for (int index = 0; index < static_cast<int>(captions.size()); ++index)
		{
			RECT button{};
			SendMessageW(toolbar, TB_GETITEMRECT, index, reinterpret_cast<LPARAM>(&button));
			if (button.right > client.right)
				clipped.push_back(captions[index]);
		}
		REBARBANDINFOW band{ sizeof(band) };
		band.fMask = RBBIM_STYLE | RBBIM_CHEVRONLOCATION;
		const auto readBand = [&]
		{
			SendMessageW(rebar, RB_GETBANDINFOW, BandOf(rebar, toolbar), reinterpret_cast<LPARAM>(&band));
			return (band.fStyle & RBBS_USECHEVRON) != 0;
		};
		if (clipped.empty() || !readBand() || IsRectEmpty(&band.rcChevronLocation))
			throw std::logic_error("Narrowing the Document band did not show its chevron");

		const auto chevron = MAKELPARAM(
			(band.rcChevronLocation.left + band.rcChevronLocation.right) / 2, (band.rcChevronLocation.top + band.rcChevronLocation.bottom) / 2);
		ExpectOverflowMenu(
			clipped,
			[rebar, chevron]
			{
				SendMessageW(rebar, WM_MOUSEMOVE, 0, chevron);
				SendMessageW(rebar, WM_LBUTTONDOWN, MK_LBUTTON, chevron);
				SendMessageW(rebar, WM_LBUTTONUP, 0, chevron);
			},
			"The chevron menu did not offer and run the clipped buttons");
		SetFocus(toolbar);
		ExpectOverflowMenu(
			clipped,
			[this, toolbar]
			{
				PostMessageW(toolbar, WM_KEYDOWN, VK_F4, 0x003E0001);
				PostMessageW(toolbar, WM_KEYUP, VK_F4, 0xC03E0001);
				TApplication(GetContext()).ProcessMessages();
			},
			"F4 on the Document toolbar did not open the overflow menu");
		if (GetFocus() != toolbar)
			throw std::logic_error("The overflow menu took the focus from the Document toolbar");

		const auto option = Control<TCheckBox>("Views.Example.Options.ShowChevron").GetHandle();
		SendMessageW(option, BM_CLICK, 0, 0);
		if (readBand() || LoggedDetails != L"Clipped buttons stay hidden")
			throw std::logic_error("Turning off Show the band chevron kept the chevron");
		SendMessageW(option, BM_CLICK, 0, 0);
		if (!readBand() || LoggedDetails != L"Clipped buttons are offered by the chevron")
			throw std::logic_error("Turning on Show the band chevron did not restore the chevron");
		DragFindGrip(rebar, toolbar, openedGrip);
	}
};
