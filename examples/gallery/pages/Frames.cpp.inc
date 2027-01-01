class TFramesPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Frames::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TTextEdit>("Reviewer.ContactName").ReadOnly = enabled;
		Log(sender, L"OnClick", enabled ? L"Reviewer locked" : L"Reviewer editable");
	}

	void Handle_CopyAuthorClick(TComponent& sender)
	{
		const auto author = Demo<TTextEdit>("Author.ContactName").GetEditText();
		Demo<TTextEdit>("Reviewer.ContactName").Caption = author;
		Log(sender, L"OnClick", author);
	}
};
