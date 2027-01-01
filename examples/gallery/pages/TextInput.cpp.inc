class TTextInputPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_TextInput::Fields FormFields;
	void Handle_OptionClick(TComponent&);
	void Handle_NameEdit(TComponent&);
	void Handle_FieldEdited(TComponent&);
	void Handle_QuantityChanged(TComponent&);
	void Handle_RateChanged(TComponent&);
	void Handle_SearchInvoked(TComponent&);
	void Handle_ShortcutChanged(TComponent&);
	void Handle_NotesEdited(TComponent&);
	void Handle_AddressChanged(TComponent&);
	void Handle_RecipientChanged(TComponent&);
	void Handle_ClearRecipientClick(TComponent&);
	void Handle_ContactClick(TComponent&);
	void Handle_PasswordEdited(TComponent&);
	void Handle_WrapNotesClick(TComponent&);
	void Handle_NotesScrollBarClick(TComponent&);
	void Handle_GroupDigitsClick(TComponent&);
};

void TTextInputPage::Handle_NameEdit(TComponent& sender)
{
	Log(sender, L"OnEditChange", static_cast<TTextEdit&>(sender).GetEditText());
}

void TTextInputPage::Handle_FieldEdited(TComponent& sender)
{
	Log(sender, L"OnChange", static_cast<TCustomEditBox&>(sender).GetEditText());
}

void TTextInputPage::Handle_QuantityChanged(TComponent& sender)
{
	Log(sender, L"OnValueChanged", static_cast<TNumericUpDown&>(sender).GetEditText());
}

void TTextInputPage::Handle_RateChanged(TComponent& sender)
{
	Log(sender, L"OnChangeValue", static_cast<TNumberBox&>(sender).GetEditText());
}

void TTextInputPage::Handle_SearchInvoked(TComponent& sender)
{
	Log(sender, L"OnInvokeSearch", static_cast<TSearchBox&>(sender).GetEditText());
}

void TTextInputPage::Handle_ShortcutChanged(TComponent& sender)
{
	const auto shortcut = static_cast<THotKey&>(sender).GetHotKey();
	if (!shortcut)
	{
		Log(sender, L"OnChange", L"No shortcut");
		return;
	}
	std::wstring text;
	if (shortcut->Control)
		text += L"Ctrl+";
	if (shortcut->Shift)
		text += L"Shift+";
	if (shortcut->Alt)
		text += L"Alt+";
	const bool printable = (shortcut->Key >= L'0' && shortcut->Key <= L'9') || (shortcut->Key >= L'A' && shortcut->Key <= L'Z');
	text += printable ? std::wstring(1, static_cast<wchar_t>(shortcut->Key)) : std::format(L"key code {}", shortcut->Key);
	Log(sender, L"OnChange", text);
}

void TTextInputPage::Handle_NotesEdited(TComponent& sender)
{
	const auto text = static_cast<TTextEdit&>(sender).GetEditText();
	const auto lines = 1 + std::ranges::count(text, L'\n');
	Log(sender, L"OnEditChange", std::format(L"{} lines, {} characters", lines, text.size()));
}

// FilledFieldCount counts the octets that hold digits. The address itself stays empty until all four are filled.
void TTextInputPage::Handle_AddressChanged(TComponent& sender)
{
	const auto& server = static_cast<TIPAddress&>(sender);
	const int filled = server.FilledFieldCount;
	Log(sender, L"OnChange", filled == 4 ? server.GetAddress() : std::format(L"{} of 4 fields filled", filled));
}

// The recipient field shows its TextHint while empty and turns typed letters into lower case (CharCase). The left button opens the
// contact menu (LeftButtonDropDownMenu), and the right button clears the field. It is only enabled while there is text to clear.
// The edit buttons run their handlers whether or not the field is read-only, so locking the field also disables them.
void TTextInputPage::Handle_RecipientChanged(TComponent& sender)
{
	auto& recipient = static_cast<TButtonedEdit&>(sender);
	recipient.RightButtonEnabled = !recipient.Text.empty();
	Log(sender, L"OnChange", recipient.GetEditText());
}

void TTextInputPage::Handle_ClearRecipientClick(TComponent& sender)
{
	auto& recipient = static_cast<TButtonedEdit&>(sender);
	recipient.Text = L"";
	recipient.RightButtonEnabled = false;
	Log(sender, L"OnRightButtonClick", L"Recipient cleared");
}

// Each contact keeps its address in the menu item's Hint.
void TTextInputPage::Handle_ContactClick(TComponent& sender)
{
	const auto& contact = static_cast<TMenuItem&>(sender);
	auto& recipient = Demo<TButtonedEdit>("Recipient");
	recipient.Text = contact.Hint;
	recipient.RightButtonEnabled = true;
	Log(sender, L"OnClick", std::format(L"Send notes to {}", contact.Caption));
}

void TTextInputPage::Handle_PasswordEdited(TComponent& sender)
{
	Log(sender, L"OnEditChange", std::format(L"{} hidden characters", static_cast<TTextEdit&>(sender).GetEditText().size()));
}

// WordWrap breaks long lines at the edge of the field. Without it a long line scrolls sideways with the caret, and HorizontalScroll adds a
// scroll bar. The field keeps the scroll bar setting while it wraps, so the option is only offered when lines do not wrap.
void TTextInputPage::Handle_WrapNotesClick(TComponent& sender)
{
	const bool wrap = static_cast<TCheckBox&>(sender).Checked;
	Demo<TTextEdit>("Notes").WordWrap = wrap;
	Control<TCheckBox>("Views.Example.Options.NotesScrollBar").Enabled = !wrap;
	Log(sender, L"OnClick", wrap ? L"Long lines wrap" : L"Long lines scroll sideways");
}

void TTextInputPage::Handle_NotesScrollBarClick(TComponent& sender)
{
	const bool shown = static_cast<TCheckBox&>(sender).Checked;
	Demo<TTextEdit>("Notes").HorizontalScroll = shown;
	Log(sender, L"OnClick", shown ? L"Horizontal scroll bar shown" : L"Horizontal scroll bar hidden");
}

// ThousandsSeparator groups the digits with the separator from the user's regional settings. The value itself stays the same.
void TTextInputPage::Handle_GroupDigitsClick(TComponent& sender)
{
	auto& copies = Demo<TNumericUpDown>("Copies");
	copies.ThousandsSeparator = static_cast<TCheckBox&>(sender).Checked;
	Log(sender, L"OnClick", L"Copies shows " + copies.GetEditText());
}

void TTextInputPage::Handle_OptionClick(TComponent& sender)
{
	const bool locked = OptionChecked();
	Demo<TTextEdit>("ProjectName").ReadOnly = locked;
	Demo<TLabeledEdit>("OwnerName").ReadOnly = locked;
	Demo<TMaskEdit>("Code").ReadOnly = locked;
	Demo<TNumericUpDown>("Copies").ReadOnly = locked;
	Demo<TNumberBox>("Rate").ReadOnly = locked;
	Demo<TSearchBox>("Find").ReadOnly = locked;
	Demo<TTextEdit>("Notes").ReadOnly = locked;
	Demo<TIPAddress>("Server").ReadOnly = locked;
	Demo<TTextEdit>("ServerPassword").ReadOnly = locked;
	Demo<THotKey>("Shortcut").ReadOnly = locked;
	auto& recipient = Demo<TButtonedEdit>("Recipient");
	recipient.ReadOnly = locked;
	recipient.LeftButtonEnabled = !locked;
	recipient.RightButtonEnabled = !locked && !recipient.Text.empty();
	Log(sender, L"OnClick", locked ? L"Fields locked" : L"Fields editable");
}
