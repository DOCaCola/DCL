class TPanelsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Panels::Fields FormFields;
	void Handle_OptionClick(TComponent&);
	void Handle_DividerMoved(TComponent&);
	void Handle_ChapterChanged(TComponent&);
	void Handle_BevelClick(TComponent&);
	void Handle_MastheadPlacementClick(TComponent&);

	void ConfigureExample() override
	{
		Demo<TListBox>("Workspace.OutlinePane.Chapters").SetSelectedIndex(1);
	}
};

void TPanelsPage::Handle_DividerMoved(TComponent& sender)
{
	const auto outline = Demo<TPanel>("Workspace.OutlinePane").GetNativeBounds().value();
	const auto notes = Demo<TPanel>("Workspace.ReaderPane.NotesPane").GetNativeBounds().value();
	const auto sizes = L"Outline " + std::to_wstring(outline.Width) + L" px  \u00b7  Notes " + std::to_wstring(notes.Height) + L" px";
	Demo<TPanel>("Workspace.StatusStrip").Caption = sizes;
	Log(sender, L"OnMoved", sizes);
}

void TPanelsPage::Handle_ChapterChanged(TComponent& sender)
{
	struct TChapter
	{
		const wchar_t* Title;
		const wchar_t* Text;
		const wchar_t* Note;
	};

	static constexpr TChapter chapters[] = {
		{ L"Arrival",
			L"The train came in along the coast just after six. From the station steps the town looked like a stack of white boxes "
			L"tipped toward the water.",
			L"Margin note: open on the station steps, not on the train." },
		{ L"The harbour",
			L"Gulls circled the fish market while the morning boats unloaded. The writer kept to the quay, counting masts and "
			L"sketching the cranes against a pale sky.",
			L"Margin note: keep the cranes in the background so the boats lead the eye." },
		{ L"Night ferry",
			L"The last ferry left at eleven with its deck lights burning. Only a few passengers stayed outside, collars up, "
			L"watching the harbour shrink to a line of lamps.",
			L"Margin note: one paragraph of dialogue on deck would slow this nicely." },
		{ L"Island light",
			L"Morning on the island arrived all at once. Shutters opened along the single street and the bakery queue "
			L"reached the lighthouse gate.",
			L"Margin note: check the opening hours of the lighthouse before print." },
		{ L"Return",
			L"On the way back the sea was flat and grey. The notebook was full, and the last page held only a list of "
			L"boats and the times they came home.",
			L"Margin note: end on the list, without a closing line." },
	};
	const auto index = static_cast<TListBox&>(sender).GetCurrentIndex();
	if (!index)
		return;
	const auto& chapter = chapters[*index];
	Demo<TLabel>("Workspace.ReaderPane.PreviewPane.ChapterTitle").Caption = chapter.Title;
	Demo<TLabel>("Workspace.ReaderPane.PreviewPane.ChapterText").Caption = chapter.Text;
	Demo<TLabel>("Workspace.ReaderPane.NotesPane.NoteText").Caption = chapter.Note;
	Log(sender, L"OnSelectionChange", chapter.Title);
}

void TPanelsPage::Handle_BevelClick(TComponent& sender)
{
	auto& choice = static_cast<TRadioButton&>(sender);
	const auto& name = choice.GetName();
	auto& preview = Demo<TPanel>("Workspace.ReaderPane.PreviewPane");
	preview.BevelOuter = name == "NoBevel" ? TPanelBevel::None : name == "LoweredBevel" ? TPanelBevel::Lowered : TPanelBevel::Raised;
	preview.BevelInner = name == "FrameBevel" ? TPanelBevel::Lowered : TPanelBevel::None;
	Log(sender, L"OnClick", std::wstring(choice.GetCaption()) + L" bevel");
}

// Alignment places a panel caption horizontally and VerticalAlignment vertically inside the panel.
void TPanelsPage::Handle_MastheadPlacementClick(TComponent& sender)
{
	auto& choice = static_cast<TRadioButton&>(sender);
	const auto& name = choice.GetName();
	auto& masthead = Demo<TPanel>("Workspace.Masthead");
	if (name == "MastheadLeft" || name == "MastheadCenter" || name == "MastheadRight")
		masthead.Alignment = name == "MastheadLeft" ? TTextAlignment::Left
			: name == "MastheadCenter"              ? TTextAlignment::Center
													: TTextAlignment::Right;
	else
		masthead.VerticalAlignment = name == "MastheadTop" ? TTextLayout::Top : name == "MastheadMiddle" ? TTextLayout::Center : TTextLayout::Bottom;
	Log(sender, L"OnClick", L"Masthead caption " + std::wstring(choice.GetCaption()));
}

void TPanelsPage::Handle_OptionClick(TComponent& sender)
{
	const bool live = OptionChecked();
	Demo<TSplitter>("Workspace.Divider").ResizeStyle = live ? TResizeStyle::Update : TResizeStyle::Line;
	Demo<TSplitter>("Workspace.ReaderPane.NotesDivider").ResizeStyle = live ? TResizeStyle::Update : TResizeStyle::Pattern;
	Log(sender, L"OnClick", live ? L"Live resize" : L"Drag outline");
}
