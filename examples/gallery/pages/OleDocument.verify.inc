class TOleDocumentPageCheck final : public TOleDocumentPage
{
public:
	using TOleDocumentPage::TOleDocumentPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TOleContainer>("Document").Iconic;
	}

	// The clipboard belongs to the user, so the check only reads it: after the watch timer has run, the paste commands follow
	// CanPaste and the empty sheet offers nothing to remove.
	void VerifyExample() override
	{
		const auto& document = Demo<TOleContainer>("Document");
		const auto deadline = GetTickCount64() + 700;
		while (GetTickCount64() < deadline)
		{
			MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
			TApplication(GetContext()).ProcessMessages();
		}
		const bool canPaste = document.CanPaste;
		if (document.State != TOleState::Empty || IsWindowEnabled(Demo<TButton>("Remove").GetHandle()))
			throw std::logic_error("The proof sheet does not start empty");
		if ((IsWindowEnabled(Demo<TButton>("Paste").GetHandle()) != FALSE) != canPaste ||
			(IsWindowEnabled(Demo<TButton>("PasteSpecial").GetHandle()) != FALSE) != canPaste ||
			Demo<TLabel>("Clipboard").Caption.starts_with(L"The clipboard holds an object") != canPaste)
			throw std::logic_error("The paste commands do not follow the clipboard");
	}
};
