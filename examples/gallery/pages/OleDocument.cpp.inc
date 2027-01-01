class TOleDocumentPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_OleDocument::Fields FormFields;

	// CanPaste only reads the formats on the clipboard. The page asks again twice a second so the buttons follow copies made in
	// other programs.
	void EnterPage() override
	{
		ShowClipboard();
		Demo<TTimer>("ClipboardWatch").Enabled = true;
	}

	void LeavePage() override
	{
		Demo<TTimer>("ClipboardWatch").Enabled = false;
	}

	void Handle_ClipboardWatchTick(TComponent&)
	{
		ShowClipboard();
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool iconic = OptionChecked();
		Demo<TOleContainer>("Document").Iconic = iconic;
		Log(sender, L"OnClick", iconic ? L"The object shows as an icon" : L"The object shows its content");
	}

	// Paste embeds the clipboard object, or links it when the source offers only a link. The current object stays if the paste fails.
	void Handle_PasteClick(TComponent& sender)
	{
		ShowResult(sender, Demo<TOleContainer>("Document").Paste(), L"Pasted from the clipboard");
	}

	// Paste Special lets the user choose the format, embedding or linking, and Display as Icon.
	void Handle_PasteSpecialClick(TComponent& sender)
	{
		ShowResult(sender, Demo<TOleContainer>("Document").PasteSpecialDialog(HostForm().GetHandle()), L"Pasted with Paste Special");
	}

	void Handle_InsertClick(TComponent& sender)
	{
		ShowResult(sender, Demo<TOleContainer>("Document").InsertObjectDialog(HostForm().GetHandle()), L"Inserted a new object");
	}

	void Handle_RemoveClick(TComponent& sender)
	{
		Demo<TOleContainer>("Document").DestroyObject();
		ShowClipboard();
		Log(sender, L"OnClick", L"Object removed");
	}

protected:
	void ShowResult(TComponent& sender, bool changed, std::wstring_view done)
	{
		ShowClipboard();
		Log(sender, L"OnClick", changed ? done : L"Nothing changed");
	}

	void ShowClipboard()
	{
		const auto& document = Demo<TOleContainer>("Document");
		const bool canPaste = document.CanPaste;
		Demo<TButton>("Paste").Enabled = canPaste;
		Demo<TButton>("PasteSpecial").Enabled = canPaste;
		Demo<TButton>("Remove").Enabled = document.State != TOleState::Empty;
		Demo<TLabel>("Clipboard").Caption = canPaste ? L"The clipboard holds an object that the sheet can embed."
													 : L"The clipboard holds nothing to embed. Copy a picture or a document excerpt.";
	}
};
