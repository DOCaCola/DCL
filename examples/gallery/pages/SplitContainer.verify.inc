class TSplitContainerPageCheck final : public TSplitContainerPage
{
public:
	using TSplitContainerPage::TSplitContainerPage;

	void PrepareCapture() override
	{
		Demo<TProgressBar>("Status.Sync").Position = 64;
	}

protected:
	bool OptionApplied() override
	{
		return Mailbox().IsSplitterFixed && Reader().IsSplitterFixed;
	}

	void VerifyExample() override
	{
		const auto verify = [](bool ok, const char* message)
		{
			if (!ok)
				throw std::logic_error(message);
		};
		auto& mailbox = Mailbox();
		const auto px = [&](int units)
		{
			return MulDiv(units, GetDpiForWindow(mailbox.GetHandle()), 96);
		};
		const auto matches = [](int a, int b)
		{
			return std::abs(a - b) <= 1;
		};
		const auto drag = [&](int to)
		{
			const auto from = px(mailbox.SplitterDistance + 1);
			SendMessageW(mailbox.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(from, 8));
			SendMessageW(mailbox.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(px(to + 1), 8));
			SendMessageW(mailbox.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(px(to + 1), 8));
		};
		const int start = mailbox.SplitterDistance;
		verify(matches(mailbox.Panel1.GetNativeBounds()->Width, px(start)), "Folder pane does not follow the splitter distance");
		drag(start + 40);
		verify(matches(mailbox.SplitterDistance, start + 40), "Dragging the divider did not move it");
		verify(Demo<TStatusBar>("Status").GetPanel(3).Text.find(std::to_wstring(mailbox.SplitterDistance)) != std::wstring::npos,
			"OnSplitterMoved did not report");
		ToggleOption();
		const int locked = mailbox.SplitterDistance;
		drag(start);
		verify(mailbox.SplitterDistance == locked, "A locked divider moved");
		ToggleOption();
		drag(start);
		verify(matches(mailbox.SplitterDistance, start), "The divider did not move back");

		const auto click = [&](std::string_view path)
		{
			SendMessageW(Control<TRadioButton>("Views.Example.Options." + std::string(path)).GetHandle(), BM_CLICK, 0, 0);
		};
		auto& reader = Reader();
		click("PaneGroup.PaneRight");
		verify(reader.Orientation == TSplitOrientation::Vertical &&
				reader.Panel2.GetNativeBounds()->Left >= reader.Panel1.GetNativeBounds()->Left + reader.Panel1.GetNativeBounds()->Width,
			"Reading pane did not move beside the messages");
		click("PaneGroup.PaneBelow");
		verify(reader.Orientation == TSplitOrientation::Horizontal &&
				reader.Panel2.GetNativeBounds()->Top >= reader.Panel1.GetNativeBounds()->Top + reader.Panel1.GetNativeBounds()->Height,
			"Reading pane did not move below the messages");
		click("KeepGroup.KeepRatio");
		verify(mailbox.FixedPanel == TFixedPanel::None, "Proportional resize was not selected");
		click("KeepGroup.KeepFolders");
		verify(mailbox.FixedPanel == TFixedPanel::Panel1, "Folder pane is not fixed");

		// A collapsed panel is hidden and the other panel takes the whole container.
		const auto hideFolders = Control<TCheckBox>("Views.Example.Options.HideFolders").GetHandle();
		SendMessageW(hideFolders, BM_CLICK, 0, 0);
		verify(mailbox.Panel1Collapsed && !IsWindowVisible(mailbox.Panel1.GetHandle()) &&
				matches(mailbox.Panel2.GetNativeBounds()->Width, mailbox.GetNativeBounds()->Width),
			"Hide the folders did not collapse the folder pane");
		SendMessageW(hideFolders, BM_CLICK, 0, 0);
		verify(!mailbox.Panel1Collapsed && IsWindowVisible(mailbox.Panel1.GetHandle()) &&
				matches(mailbox.Panel1.GetNativeBounds()->Width, px(mailbox.SplitterDistance)),
			"Showing the folders did not restore the folder pane at its distance");
		click("PaneGroup.PaneOff");
		verify(reader.Panel2Collapsed && !IsWindowVisible(reader.Panel2.GetHandle()) &&
				matches(reader.Panel1.GetNativeBounds()->Height, reader.GetNativeBounds()->Height),
			"Turning the reading pane off did not collapse it");
		click("PaneGroup.PaneBelow");
		verify(!reader.Panel2Collapsed && IsWindowVisible(reader.Panel2.GetHandle()), "The reading pane did not return below the messages");

		auto& status = Demo<TStatusBar>("Status");
		for (const auto& [index, path] : { std::pair{ 0, "Status.MailTools" }, { 2, "Status.Sync" } })
		{
			auto& hosted = Demo<TWinControl>(path);
			const auto cell = status.GetPanelRect(index).value();
			const auto bounds = hosted.GetNativeBounds().value();
			verify(IsWindowVisible(hosted.GetHandle()) && bounds.Left >= cell.Left && bounds.Top >= cell.Top &&
					bounds.Left + bounds.Width <= cell.Left + cell.Width && bounds.Top + bounds.Height <= cell.Top + cell.Height,
				"A hosted control is not inside its status bar panel");
		}
	}
};
