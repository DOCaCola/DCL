class TLabelsLinksPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_LabelsLinks::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TLabel>("TopicLabel").BorderStyle = enabled ? TStaticBorderStyle::Single : TStaticBorderStyle::None;
		Log(sender, L"OnClick", enabled ? L"Label framed" : L"Label border removed");
	}

	void Handle_WrapSummaryClick(TComponent& sender)
	{
		const bool wrap = static_cast<TCheckBox&>(sender).Checked;
		Demo<TLabel>("Summary").WordWrap = wrap;
		Log(sender, L"OnClick", wrap ? L"The summary wraps between words and grows to fit" : L"The summary stays on one line");
	}

	// Alignment places the caption horizontally and Layout vertically inside the label's bounds.
	void Handle_PlacementClick(TComponent& sender)
	{
		auto& counter = Demo<TLabel>("Placement");
		const auto& name = sender.GetName();
		if (name == "AlignLeft" || name == "AlignCenter" || name == "AlignRight")
			counter.Alignment = name == "AlignLeft" ? TTextAlignment::Left : name == "AlignCenter" ? TTextAlignment::Center : TTextAlignment::Right;
		else
			counter.Layout = name == "LayoutTop" ? TTextLayout::Top : name == "LayoutMiddle" ? TTextLayout::Center : TTextLayout::Bottom;
		Log(sender, L"OnClick", L"Caption placed " + std::wstring(static_cast<TRadioButton&>(sender).GetCaption()));
	}

	// EllipsisPosition shortens a caption that does not fit. Path keeps the file name and shortens the folders, End
	// stops at the last character that fits and Whole words at the last word. The label keeps its full caption.
	// The list follows the order of TEllipsisPosition.
	void Handle_EllipsisChanged(TComponent& sender)
	{
		const auto& choice = static_cast<TComboBox&>(sender);
		if (const auto index = choice.GetCurrentIndex())
		{
			Demo<TLabel>("PathLabel").EllipsisPosition = static_cast<TEllipsisPosition>(*index);
			Log(sender, L"OnSelectionChange", choice.GetItem(*index));
		}
	}

	// With ShowAccelChar off, the imprint shows its ampersand. With it on, & marks the next letter as a mnemonic.
	void Handle_ImprintMnemonicClick(TComponent& sender)
	{
		const bool mnemonic = static_cast<TCheckBox&>(sender).Checked;
		Demo<TLabel>("Imprint").ShowAccelChar = mnemonic;
		Log(sender, L"OnClick", mnemonic ? L"The ampersand marks a mnemonic" : L"The ampersand is shown as text");
	}

	// The link ID names the guide, so each link in the caption needs a summary here.
	void Handle_GuideLinkClick(TComponent& sender, const std::wstring& guide, TSysLinkType)
	{
		std::wstring_view summary;
		if (guide == L"Layout")
			summary = L"Align docks a control to an edge of its parent or fills the space that is left, and the order of the aligned controls "
					  L"decides which one gets an edge first. Anchors keep a control at a fixed distance from the edges you choose, so it moves "
					  L"or stretches when its parent is resized.";
		else if (guide == L"Keyboard")
			summary = L"Tab and Shift+Tab move through the controls in their tab order. Alt with the underlined letter of a label moves the focus "
					  L"to the field the label names, and Enter and Esc press the default and cancel buttons of a dialog.";
		else
			throw std::invalid_argument("The link names no guide");
		Demo<TTextEdit>("Topic").Caption = guide;
		Demo<TLabel>("Summary").Caption = summary;
		Log(sender, L"OnLinkClick", guide);
	}
};
