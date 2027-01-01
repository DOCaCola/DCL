class TLayoutsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Layouts::Fields FormFields;

	void ConfigureExample() override
	{
		auto& panel = Demo<TRelativePanel>("Deck.Player.Relative");
		const auto part = [this](const char* name) -> TControl&
		{
			return Demo<TControl>(std::string("Deck.Player.Relative.") + name);
		};
		auto& cover = part("Cover");
		panel.SetAlignWithPanel(cover, TRelativeEdge::Left, true);
		panel.SetAlignWithPanel(cover, TRelativeEdge::Top, true);
		panel.SetRelation(part("TrackTitle"), TRelativeRelation::RightOf, &cover);
		panel.SetRelation(part("TrackTitle"), TRelativeRelation::AlignTopWith, &cover);
		panel.SetRelation(part("Artist"), TRelativeRelation::RightOf, &cover);
		panel.SetRelation(part("Artist"), TRelativeRelation::Below, &part("TrackTitle"));
		panel.SetRelation(part("Elapsed"), TRelativeRelation::RightOf, &cover);
		panel.SetRelation(part("Elapsed"), TRelativeRelation::Below, &part("Artist"));
		panel.SetRelation(part("Previous"), TRelativeRelation::RightOf, &cover);
		panel.SetRelation(part("Play"), TRelativeRelation::RightOf, &part("Previous"));
		panel.SetRelation(part("Next"), TRelativeRelation::RightOf, &part("Play"));
		for (const auto name : { "Previous", "Play", "Next" })
			panel.SetRelation(part(name), TRelativeRelation::AlignBottomWith, &cover);
		panel.SetRelation(part("UpNext"), TRelativeRelation::Below, &cover);
		panel.SetRelation(part("UpNext"), TRelativeRelation::AlignLeftWith, &cover);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool reversed = OptionChecked();
		Demo<TFlowPanel>("Deck.Topics.Flow").FlowStyle = reversed ? TFlowStyle::RightLeftTopBottom : TFlowStyle::LeftRightTopBottom;
		Log(sender, L"OnClick", reversed ? L"Chips flow right to left" : L"Chips flow left to right");
	}

	void Handle_CardClick(TComponent& sender)
	{
		const auto& tab = static_cast<TSpeedButton&>(sender);
		const auto& name = tab.GetName();
		auto& cards = Demo<TCardPanel>("Deck");
		const std::size_t index = name == "TopicsTab" ? 0 : name == "ContactTab" ? 1 : 2;
		cards.SetActiveCard(TComponentRef<TCard>(cards.GetCard(index)));
		Log(sender, L"OnClick", tab.GetCaption());
	}

	void Handle_TopicClick(TComponent& sender)
	{
		const auto& chip = static_cast<TSpeedButton&>(sender);
		Log(sender, L"OnClick", std::wstring(chip.GetCaption()) + (chip.GetDown() ? L" added" : L" removed"));
	}

	void Handle_SendClick(TComponent& sender)
	{
		Log(sender, L"OnClick", L"Message queued for " + std::wstring(Demo<TTextEdit>("Deck.Contact.Form.EmailEdit").GetCaption()));
	}

	void Handle_PlayerClick(TComponent& sender)
	{
		struct TTrack
		{
			const wchar_t* Title;
			const wchar_t* Length;
		};

		static constexpr TTrack tracks[] = { { L"Harbour Lights", L"3:12" }, { L"Morning Boats", L"4:40" }, { L"Night Ferry", L"4:05" },
			{ L"Island Light", L"3:58" }, { L"Fish Market", L"2:51" }, { L"Cranes", L"5:20" }, { L"Quay Walk", L"3:33" },
			{ L"The Last Bell", L"4:12" }, { L"Return", L"6:02" } };
		constexpr int count = static_cast<int>(std::size(tracks));
		auto& button = static_cast<TSpeedButton&>(sender);
		const auto& name = button.GetName();
		if (name == "Play")
		{
			playing = !playing;
			button.Caption = playing ? L"Pause" : L"Play";
			Log(sender, L"OnClick", playing ? L"Playing" : L"Paused");
			return;
		}
		track = (track + (name == "Next" ? 1 : count - 1)) % count;
		const auto& current = tracks[track];
		const auto& next = tracks[(track + 1) % count];
		const auto prefix = std::string("Deck.Player.Relative.");
		Demo<TLabel>(prefix + "TrackTitle").Caption = current.Title;
		Demo<TLabel>(prefix + "Artist").Caption =
			L"The Harbour Sessions  \u00b7  track " + std::to_wstring(track + 1) + L" of " + std::to_wstring(count);
		Demo<TLabel>(prefix + "Elapsed").Caption = L"0:00 / " + std::wstring(current.Length);
		Demo<TLabel>(prefix + "UpNext").Caption = L"Up next: " + std::wstring(next.Title) + L"  \u00b7  " + next.Length;
		Log(sender, L"OnClick", current.Title);
	}

private:
	int track = 2;
	bool playing = true;
};
