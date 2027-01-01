class TFindReplacePage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;

	void LeavePage() override
	{
		Demo<TFindDialog>("Search").CloseDialog();
		Demo<TReplaceDialog>("Substitute").CloseDialog();
	}

	DclForm_FindReplace::Fields FormFields;

	void ConfigureExample() override
	{
		auto& find = Demo<TFindDialog>("Search");
		auto& sub = Demo<TReplaceDialog>("Substitute");
		for (auto* d : { &find, static_cast<TFindDialog*>(&sub) })
			d->GetOnFind().BindRuntime(*this,
				[this, d](TComponent&)
				{
					Match(*d, false);
				});
		sub.GetOnReplace().BindRuntime(*this,
			[this, &sub](TComponent&)
			{
				Match(sub, true);
			});
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TRichEdit>("Proof").ReadOnly = enabled;
		Demo<TButton>("Footer.Replace").Enabled = !enabled;
		Log(sender, L"OnClick", enabled ? L"Read-only proof on" : L"Read-only proof off");
	}

	// DetectUrls lets the rich edit mark web addresses as links. The page only reports a click, so no browser opens.
	void Handle_DetectLinksClick(TComponent& sender)
	{
		const bool detect = static_cast<TCheckBox&>(sender).Checked;
		Demo<TRichEdit>("Proof").DetectUrls = detect;
		Log(sender, L"OnClick", detect ? L"Web addresses become links" : L"Web addresses stay plain text");
	}

	// The range counts characters from the start of the proof, the same way as the selection does.
	void Handle_LinkClicked(TComponent& sender, const TRichEditLink& link)
	{
		const auto details = std::format(L"{} (characters {} to {})", link.Text, link.Range.Start, link.Range.End);
		Demo<TLabel>("Footer.Result").Caption = L"Link clicked: " + details;
		Log(sender, L"OnLinkClick", details);
	}

	void Handle_FindClick(TComponent&)
	{
		Demo<TFindDialog>("Search").Execute(HostForm());
	}

	void Handle_ReplaceClick(TComponent&)
	{
		Demo<TReplaceDialog>("Substitute").Execute(HostForm());
	}

	void Match(TFindDialog& dialog, bool replace)
	{
		auto& edit = Demo<TRichEdit>("Proof");
		const auto matches = MatchDocument(edit, dialog, replace);
		Log(dialog, replace ? L"OnReplace" : L"OnFind", matches ? std::format(L"{} · {}", dialog.GetFindText(), matches) : L"No match");
	}
};
