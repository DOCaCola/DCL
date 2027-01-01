class TSplitContainerPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_SplitContainer::Fields FormFields;

	void ConfigureExample() override
	{
		const std::array first{ 1 };
		Demo<TListView>("Mailbox.Panel2.Reader.Panel1.Messages").SetSelectedRows(first);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool locked = OptionChecked();
		Mailbox().IsSplitterFixed = locked;
		Reader().IsSplitterFixed = locked;
		Log(sender, L"OnClick", locked ? L"Dividers locked" : L"Dividers movable");
	}

	// A collapsed panel is hidden and the other panel fills the container. The divider returns to its distance when the panel shows again.
	void Handle_HideFoldersClick(TComponent& sender)
	{
		const bool hidden = static_cast<TCheckBox&>(sender).Checked;
		Mailbox().Panel1Collapsed = hidden;
		Log(sender, L"OnClick", hidden ? L"Folder pane collapsed" : L"Folder pane shown");
	}

	void Handle_LayoutClick(TComponent& sender)
	{
		auto& choice = static_cast<TRadioButton&>(sender);
		const auto& name = choice.GetName();
		if (name == "PaneOff")
		{
			Reader().Panel2Collapsed = true;
		}
		else if (name == "PaneBelow" || name == "PaneRight")
		{
			// The message list keeps a height when the pane is below it and a readable width when the pane is beside it.
			const bool beside = name == "PaneRight";
			Reader().Panel2Collapsed = false;
			Reader().Orientation = beside ? TSplitOrientation::Vertical : TSplitOrientation::Horizontal;
			Reader().SplitterDistance = beside ? 180 : 110;
		}
		else
		{
			Mailbox().FixedPanel = name == "KeepFolders" ? TFixedPanel::Panel1 : name == "KeepMail" ? TFixedPanel::Panel2 : TFixedPanel::None;
		}
		ShowDistances();
		Log(sender, L"OnClick", name == "PaneOff" ? L"Reading pane collapsed" : choice.GetCaption());
	}

	void Handle_DividerMoving(TComponent& sender, TSplitterMovingArgs& args)
	{
		const auto text = std::format(L"{} divider at {}", PaneName(sender), args.Distance);
		Demo<TStatusBar>("Status").SetPanelText(3, text);
		Log(sender, L"OnSplitterMoving", text);
	}

	void Handle_DividerMoved(TComponent& sender, int distance)
	{
		ShowDistances();
		Log(sender, L"OnSplitterMoved", std::format(L"{} now {}", PaneName(sender), distance));
	}

	void Handle_FolderChanged(TComponent& sender)
	{
		if (auto node = static_cast<TTreeView&>(sender).GetSelectedNode())
			Log(sender, L"OnSelectionChange", node.Get()->GetText());
	}

	void Handle_MessageChanged(TComponent& sender)
	{
		struct TMessage
		{
			const wchar_t* Subject;
			const wchar_t* Sender;
			const wchar_t* Body;
		};

		static constexpr TMessage messages[] = {
			{ L"Ferry timetable for May", L"Harbour office  \u00b7  today at 09:12",
				L"The summer timetable starts on 1 May. The evening ferry now leaves at 23:00, and the first boat on Sundays at 08:30." },
			{ L"Margin notes for chapter 3", L"Mira Jensen  \u00b7  today at 08:47",
				L"Hi, I went through chapter 3 on the train. The night ferry scene works, but the deck dialogue could run one paragraph "
				L"longer. I left the rest of my notes in the margin file. Talk on Thursday?" },
			{ L"Proof ready for approval", L"Print shop  \u00b7  yesterday at 16:20",
				L"The cover proof is ready. Please check the spine width and the colour of the title before we start the run." },
			{ L"Photos from the quay", L"Tom Okafor  \u00b7  yesterday at 11:05",
				L"Twelve photos from Saturday morning, mostly the cranes and the fish market. Pick any you like for the chapter openers." },
			{ L"Reading on Thursday at seven", L"Library events  \u00b7  Monday at 10:00",
				L"Your reading is confirmed for Thursday at 19:00 in the upstairs room. We expect about forty guests." },
			{ L"Summer opening hours", L"Lighthouse trust  \u00b7  Monday at 09:30",
				L"From June the lighthouse is open daily from 10:00 to 18:00. The gallery closes half an hour earlier in strong wind." },
		};
		const auto rows = static_cast<TListView&>(sender).GetSelectedRows();
		if (rows.empty())
			return;
		const auto& message = messages[rows.front()];
		Demo<TLabel>("Mailbox.Panel2.Reader.Panel2.Subject").Caption = message.Subject;
		Demo<TLabel>("Mailbox.Panel2.Reader.Panel2.Sender").Caption = message.Sender;
		Demo<TLabel>("Mailbox.Panel2.Reader.Panel2.Body").Caption = message.Body;
		Log(sender, L"OnSelectionChange", message.Subject);
	}

	void Handle_SyncTick(TComponent&)
	{
		auto& sync = Demo<TProgressBar>("Status.Sync");
		sync.Position = std::min(sync.Position + 4, sync.Max);
		if (sync.Position == sync.Max)
		{
			Demo<TTimer>("SyncTimer").Enabled = false;
			Demo<TStatusBar>("Status").SetPanelText(1, L"6 messages  \u00b7  2 unread");
		}
	}

	void Handle_CheckMailClick(TComponent& sender)
	{
		Demo<TProgressBar>("Status.Sync").Position = 0;
		Demo<TStatusBar>("Status").SetPanelText(1, L"Checking for new mail\u2026");
		Demo<TTimer>("SyncTimer").Enabled = true;
		Log(sender, L"OnClick", L"Checking for new mail");
	}

protected:
	TSplitContainer& Mailbox()
	{
		return Demo<TSplitContainer>("Mailbox");
	}

	TSplitContainer& Reader()
	{
		return Demo<TSplitContainer>("Mailbox.Panel2.Reader");
	}

	const wchar_t* PaneName(TComponent& split)
	{
		return &split == &Mailbox() ? L"Folders" : L"List";
	}

	void ShowDistances()
	{
		Demo<TStatusBar>("Status").SetPanelText(
			3, std::format(L"Folders {}  \u00b7  List {}", Mailbox().SplitterDistance, Reader().SplitterDistance));
	}
};
