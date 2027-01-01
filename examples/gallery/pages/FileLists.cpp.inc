class TFileListsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_FileLists::Fields FormFields;

	// The form links the lists: the folder list drives the file list (FileList) and shows its path in a label (DirLabel), the
	// filter list sets the file list's mask, and the file list writes the chosen name into the edit below it (FileEdit).
	void ConfigureExample() override
	{
		auto& folders = Demo<TDirectoryListBox>("Folders");
		folders.Directory = PrepareProofFolder();
		Demo<TPathEdit>("FolderPath").Text = folders.Directory.wstring();
		Demo<TPathEdit>("FilePath").Text = (folders.Directory / L"Cover proof.pdf").wstring();
	}

	void Handle_OptionClick(TComponent& sender)
	{
		ApplyFileType(sender);
	}

	void Handle_ShowSystemClick(TComponent& sender)
	{
		ApplyFileType(sender);
	}

	void Handle_ShowFoldersClick(TComponent& sender)
	{
		ApplyFileType(sender);
	}

	void Handle_ReadOnlyOnlyClick(TComponent& sender)
	{
		ApplyFileType(sender);
	}

	// ShowGlyphs draws an icon beside each file name: the application icon for programs, the document icon otherwise.
	// Folder rows always show folder icons.
	void Handle_ShowIconsClick(TComponent& sender)
	{
		const bool shown = static_cast<TCheckBox&>(sender).Checked;
		Demo<TFileListBox>("Files").ShowGlyphs = shown;
		Log(sender, L"OnClick", shown ? L"File icons shown" : L"File icons hidden");
	}

	// A folder opened in the list goes into the folder path. A path that already names the folder keeps the user's spelling.
	void Handle_FolderChanged(TComponent& sender)
	{
		const auto folder = static_cast<TDirectoryListBox&>(sender).Directory;
		auto& path = Demo<TPathEdit>("FolderPath");
		std::error_code error;
		if (!std::filesystem::equivalent(std::filesystem::path(path.Text), folder, error))
			path.Text = folder.wstring();
		Log(sender, L"OnChange", folder.filename().wstring());
	}

	void Handle_FileChanged(TComponent& sender)
	{
		const auto file = static_cast<TFileListBox&>(sender).FileName;
		if (!file.empty())
			Demo<TPathEdit>("FilePath").Text = file.wstring();
		Log(sender, L"OnChange", file.filename().wstring());
	}

	// OnChange runs for every typed character, for an accepted suggestion, for a choice in the picker and for text set from code.
	// A path edit accepts any text, so the program checks the path when it needs it.
	void Handle_FolderPathChanged(TComponent& sender)
	{
		const std::filesystem::path path(static_cast<TPathEdit&>(sender).Text);
		std::error_code error;
		const std::filesystem::directory_iterator entries(path, error);
		const bool found = path.is_absolute() && !error;
		if (found)
			Demo<TDirectoryListBox>("Folders").Directory = path;
		LogPath(sender, found);
	}

	void Handle_FilePathChanged(TComponent& sender)
	{
		std::error_code error;
		LogPath(sender, std::filesystem::is_regular_file(std::filesystem::path(static_cast<TPathEdit&>(sender).Text), error));
	}

	// A read-only path edit offers no suggestions, and its button and F4 do nothing. Code can still set the text.
	void Handle_ReadOnlyPathsClick(TComponent& sender)
	{
		const bool locked = static_cast<TCheckBox&>(sender).Checked;
		Demo<TPathEdit>("FolderPath").ReadOnly = locked;
		Demo<TPathEdit>("FilePath").ReadOnly = locked;
		Log(sender, L"OnClick", locked ? L"Paths are read-only" : L"Paths can be edited");
	}

	// Suggest opens a list below the field, Append completes the text behind the caret, and SuggestAppend does both.
	void Handle_SuggestionsChanged(TComponent& sender)
	{
		static constexpr TAutoCompleteMode modes[] = { TAutoCompleteMode::None, TAutoCompleteMode::Suggest, TAutoCompleteMode::Append,
			TAutoCompleteMode::SuggestAppend };
		const auto& choice = static_cast<TComboBox&>(sender);
		if (const auto index = choice.GetCurrentIndex())
		{
			Demo<TPathEdit>("FolderPath").AutoCompleteMode = modes[*index];
			Demo<TPathEdit>("FilePath").AutoCompleteMode = modes[*index];
			Log(sender, L"OnSelectionChange", L"Suggestions: " + std::wstring(choice.GetItem(*index)));
		}
	}

protected:
	void LogPath(TComponent& sender, bool found)
	{
		Log(sender, L"OnChange", (found ? L"Found: " : L"Not found: ") + std::wstring(static_cast<TPathEdit&>(sender).Text));
	}

	// Normal lists ordinary files, including read-only and archived ones. Hidden files, system files and folders each need
	// their own flag. Without Normal, the list shows only entries that carry at least one of the chosen attributes.
	void ApplyFileType(TComponent& sender)
	{
		const auto option = [this](const char* name)
		{
			return Control<TCheckBox>(std::string("Views.Example.Options.") + name).Checked;
		};
		TFileType type = option("ReadOnlyOnly") ? TFileType::ReadOnly : TFileType::Normal;
		if (option("Option"))
			type = type | TFileType::Hidden;
		if (option("ShowSystem"))
			type = type | TFileType::System;
		if (option("ShowFolders"))
			type = type | TFileType::Directory;
		auto& files = Demo<TFileListBox>("Files");
		files.FileType = type;
		Log(sender, L"OnClick", std::format(L"{} entries listed", files.GetItemCount()));
	}

	// A small folder of proofs in the temporary folder, with read-only, hidden and system files and a hidden folder.
	static std::filesystem::path PrepareProofFolder()
	{
		const auto folder = std::filesystem::temp_directory_path() / L"DCL Gallery" / L"Harbour proofs";
		for (const auto* subfolder : { L"Approved", L"Drafts", L".versions" })
			std::filesystem::create_directories(folder / subfolder);
		SetFileAttributesW((folder / L".versions").c_str(), FILE_ATTRIBUTE_HIDDEN);

		struct TSampleFile
		{
			const wchar_t* Name;
			DWORD Attributes;
		};

		for (const auto [name, attributes] :
			{ TSampleFile{ L"Cover proof.pdf", FILE_ATTRIBUTE_NORMAL }, TSampleFile{ L"Back cover proof.pdf", FILE_ATTRIBUTE_ARCHIVE },
				TSampleFile{ L"Contents.txt", FILE_ATTRIBUTE_READONLY }, TSampleFile{ L"Spread 12-13.pdf", FILE_ATTRIBUTE_NORMAL },
				TSampleFile{ L"Index.dat", FILE_ATTRIBUTE_HIDDEN }, TSampleFile{ L"Thumbs.db", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM },
				TSampleFile{ L"Drafts\\Cover proof v2.pdf", FILE_ATTRIBUTE_NORMAL } })
		{
			const auto path = folder / name;
			CloseHandle(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
			SetFileAttributesW(path.c_str(), attributes);
		}
		return folder;
	}
};
