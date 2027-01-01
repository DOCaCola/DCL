class TCommonDialogsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_CommonDialogs::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TButton>("File").Caption = enabled ? L"Choose save location" : L"Choose file";
		// A save dialog always chooses one file, so the open options pause while it is selected.
		Control<TCheckBox>("Views.Example.Options.SeveralFiles").Enabled = !enabled;
		Control<TCheckBox>("Views.Example.Options.PickFolders").Enabled = !enabled;
		Log(sender, L"OnClick", enabled ? L"Save instead of open on" : L"Save instead of open off");
	}

	void Handle_SeveralFilesClick(TComponent& sender)
	{
		const bool several = static_cast<TCheckBox&>(sender).Checked;
		Demo<TFileOpenDialog>("OpenFile").AllowMultiSelect = several;
		Log(sender, L"OnClick", several ? L"The open dialog selects several items" : L"The open dialog selects one item");
	}

	void Handle_PickFoldersClick(TComponent& sender)
	{
		const bool folders = static_cast<TCheckBox&>(sender).Checked;
		Demo<TFileOpenDialog>("OpenFile").PickFolders = folders;
		Log(sender, L"OnClick", folders ? L"The open dialog chooses folders" : L"The open dialog chooses files");
	}

	// Execute returns the first chosen path. Files lists every chosen item in the order the shell reports them.
	void Handle_ChooseFileClick(TComponent& s)
	{
		TFileDialog& dialog = OptionChecked() ? static_cast<TFileDialog&>(Demo<TFileSaveDialog>("SaveFile")) : Demo<TFileOpenDialog>("OpenFile");
		if (!dialog.Execute(HostForm()))
			return;
		std::wstring names;
		for (const auto& path : dialog.Files)
			names += (names.empty() ? L"" : L", ") + path.filename().wstring();
		const auto count = dialog.Files.size();
		Demo<TLabel>("Result").Caption = count == 1 ? names : std::format(L"{} items: {}", count, names);
		Log(s, L"OnClick",
			count == 1 ? dialog.Files.front().wstring() : std::format(L"{} items in {}", count, dialog.Files.front().parent_path().wstring()));
	}

	// The classic dialog asks OnIncludeItem about each item of its file list. Folders stay so that the user can still navigate.
	void Handle_IncludeProof(TComponent&, IShellItem& item, bool& include)
	{
		SFGAOF attributes{};
		if (SUCCEEDED(item.GetAttributes(SFGAO_FOLDER, &attributes)) && (attributes & SFGAO_FOLDER))
			return;
		PWSTR name = nullptr;
		if (FAILED(item.GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &name)))
			return;
		std::wstring lower(name);
		CoTaskMemFree(name);
		std::ranges::transform(lower, lower.begin(), towlower);
		include = lower.find(L"proof") != std::wstring::npos;
	}

	void Handle_ChooseProofClick(TComponent& s)
	{
		auto& dialog = Demo<TOpenDialog>("ProofOpen");
		if (dialog.Execute(HostForm()))
		{
			Demo<TLabel>("Result").Caption = std::filesystem::path(dialog.FileName).filename().wstring();
			Log(s, L"OnClick", dialog.FileName);
		}
	}

	void Handle_ChooseFontClick(TComponent& s)
	{
		auto& dialog = Demo<TFontDialog>("Typeface");
		if (dialog.Execute(HostForm()))
		{
			Demo<TLabel>("Sample").SetFont(dialog.Font);
			Log(s, L"OnClick", L"Font applied");
		}
	}

	void Handle_ChooseColorClick(TComponent& s)
	{
		auto& dialog = Demo<TColorDialog>("Ink");
		if (dialog.Execute(HostForm()))
		{
			Demo<TLabel>("Sample").TextColor = dialog.Color;
			Log(s, L"OnClick", L"Color applied");
		}
	}
};
