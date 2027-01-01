class TLabelsLinksPageCheck final : public TLabelsLinksPage
{
public:
	using TLabelsLinksPage::TLabelsLinksPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TLabel>("TopicLabel").BorderStyle == TStaticBorderStyle::Single;
	}

	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		// Opens the guides from the keyboard as a user does: Enter opens the focused link, Tab moves to the next one.
		const auto guides = Demo<TLinkLabel>("Guides").GetHandle();
		auto& topic = Demo<TTextEdit>("Topic");
		auto& summary = Demo<TLabel>("Summary");
		const auto press = [guides](WPARAM key)
		{
			SendMessageW(guides, WM_KEYDOWN, key, 0);
			SendMessageW(guides, WM_KEYUP, key, 0xC0000001);
		};
		SetFocus(guides);
		LITEM first{};
		first.mask = LIF_ITEMINDEX | LIF_STATE;
		first.state = first.stateMask = LIS_FOCUSED;
		SendMessageW(guides, LM_SETITEM, 0, reinterpret_cast<LPARAM>(&first));
		press(VK_RETURN);
		expect(topic.GetEditText() == L"Layout" && summary.Caption.starts_with(L"Align docks"), "Enter did not open the Layout guide");
		press(VK_TAB);
		press(VK_RETURN);
		expect(
			topic.GetEditText() == L"Keyboard" && summary.Caption.starts_with(L"Tab and Shift+Tab"), "Tab and Enter did not open the Keyboard guide");

		const auto height = [&summary]
		{
			RECT bounds{};
			GetWindowRect(summary.GetHandle(), &bounds);
			return bounds.bottom - bounds.top;
		};
		const auto type = [&summary]
		{
			return GetWindowLongPtrW(summary.GetHandle(), GWL_STYLE) & SS_TYPEMASK;
		};
		const auto wrapped = height();
		auto wrap = Control<TCheckBox>("Views.Example.Options.WrapSummary").GetHandle();
		SendMessageW(wrap, BM_CLICK, 0, 0);
		const auto single = height();
		if (type() != SS_LEFTNOWORDWRAP || single * 2 > wrapped)
			throw std::logic_error("Unwrapped summary did not shrink to one line");
		SendMessageW(wrap, BM_CLICK, 0, 0);
		if (type() != SS_LEFT || height() != wrapped)
			throw std::logic_error("Wrapped summary did not grow back to its lines");

		VerifyPlacement();
		VerifyEllipsis();
		VerifyImprintMnemonic();
	}

private:
	static DWORD Style(const TLabel& label)
	{
		return static_cast<DWORD>(GetWindowLongPtrW(label.GetHandle(), GWL_STYLE));
	}

	// Clicks each placement radio and checks the property and the native static style it maps to. Ends at the stored
	// Center and Middle placement.
	void VerifyPlacement()
	{
		auto& placement = Demo<TLabel>("Placement");
		const auto click = [this](const char* name)
		{
			SendMessageW(Control<TRadioButton>(name).GetHandle(), BM_CLICK, 0, 0);
		};
		click("Views.Example.Options.HorizontalGroup.AlignRight");
		if (placement.Alignment != TTextAlignment::Right || (Style(placement) & SS_TYPEMASK) != SS_RIGHT || LoggedDetails != L"Caption placed Right")
			throw std::logic_error("The Right option did not right-align the proof counter");
		click("Views.Example.Options.HorizontalGroup.AlignLeft");
		if (placement.Alignment != TTextAlignment::Left || (Style(placement) & SS_TYPEMASK) != SS_LEFTNOWORDWRAP)
			throw std::logic_error("The Left option did not left-align the proof counter");
		click("Views.Example.Options.VerticalGroup.LayoutBottom");
		if (placement.Layout != TTextLayout::Bottom || (Style(placement) & SS_CENTERIMAGE) || LoggedDetails != L"Caption placed Bottom")
			throw std::logic_error("The Bottom option did not move the proof counter down");
		click("Views.Example.Options.VerticalGroup.LayoutTop");
		if (placement.Layout != TTextLayout::Top || (Style(placement) & SS_CENTERIMAGE))
			throw std::logic_error("The Top option did not move the proof counter up");
		click("Views.Example.Options.HorizontalGroup.AlignCenter");
		click("Views.Example.Options.VerticalGroup.LayoutMiddle");
		if ((Style(placement) & SS_TYPEMASK) != SS_CENTER || !(Style(placement) & SS_CENTERIMAGE))
			throw std::logic_error("Center and Middle did not center the proof counter");
	}

	// Picks each ellipsis from the keyboard on the focused list and checks the native ellipsis style. The label keeps
	// the full path as its text. Ends at the stored Path choice.
	void VerifyEllipsis()
	{
		auto& path = Demo<TLabel>("PathLabel");
		const auto combo = Control<TComboBox>("Views.Example.Options.Ellipsis").GetHandle();
		SetFocus(combo);
		const auto focused = GetFocus();
		const auto press = [focused](WPARAM key)
		{
			SendMessageW(focused, WM_KEYDOWN, key, 0);
			SendMessageW(focused, WM_KEYUP, key, 0xC0000001);
		};
		const auto shows = [&](DWORD ellipsis, std::wstring_view choice)
		{
			return (Style(path) & SS_ELLIPSISMASK) == ellipsis && LoggedDetails == choice;
		};
		press(VK_HOME);
		if (!shows(0, L"No ellipsis") || path.EllipsisPosition != TEllipsisPosition::None)
			throw std::logic_error("Home did not turn the path ellipsis off");
		press(VK_DOWN);
		if (!shows(SS_PATHELLIPSIS, L"Path"))
			throw std::logic_error("Down did not shorten the folders of the path");
		press(VK_DOWN);
		if (!shows(SS_ENDELLIPSIS, L"End of text"))
			throw std::logic_error("Down did not shorten the end of the path");
		press(VK_DOWN);
		if (!shows(SS_WORDELLIPSIS, L"Whole words"))
			throw std::logic_error("Down did not shorten the path at a word");
		std::wstring text(GetWindowTextLengthW(path.GetHandle()), L'\0');
		GetWindowTextW(path.GetHandle(), text.data(), static_cast<int>(text.size() + 1));
		if (text != path.Caption || !text.ends_with(L"Margin notes from the train.docx"))
			throw std::logic_error("The shortened path label lost its full caption");
		press(VK_HOME);
		press(VK_DOWN);
		if (!shows(SS_PATHELLIPSIS, L"Path"))
			throw std::logic_error("The path ellipsis was not restored");
	}

	// The imprint shows its ampersand while the option is off and treats it as a mnemonic while it is on.
	void VerifyImprintMnemonic()
	{
		const auto& imprint = Demo<TLabel>("Imprint");
		const auto option = Control<TCheckBox>("Views.Example.Options.ImprintMnemonic").GetHandle();
		if (!(Style(imprint) & SS_NOPREFIX))
			throw std::logic_error("The imprint does not show its ampersand");
		SendMessageW(option, BM_CLICK, 0, 0);
		if ((Style(imprint) & SS_NOPREFIX) || !imprint.ShowAccelChar || LoggedDetails != L"The ampersand marks a mnemonic")
			throw std::logic_error("The mnemonic option did not turn the ampersand into a mnemonic");
		SendMessageW(option, BM_CLICK, 0, 0);
		if (!(Style(imprint) & SS_NOPREFIX) || imprint.ShowAccelChar)
			throw std::logic_error("Clearing the mnemonic option did not show the ampersand again");
	}
};
