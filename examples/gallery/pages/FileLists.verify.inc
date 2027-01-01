class TFileListsPageCheck final : public TFileListsPage
{
public:
	using TFileListsPage::TFileListsPage;

protected:
	bool OptionApplied() override
	{
		return (static_cast<unsigned>(Demo<TFileListBox>("Files").FileType) & static_cast<unsigned>(TFileType::Hidden)) != 0;
	}

	// The attribute options change what the file list includes, the keyboard selection fills in the file name, and a double click
	// in the folder list opens a subfolder.
	void VerifyExample() override
	{
		auto& files = Demo<TFileListBox>("Files");
		const auto listed = [&files]
		{
			std::vector<std::wstring> names;
			for (std::size_t index = 0; index < files.GetItemCount(); ++index)
				names.emplace_back(files.GetItem(index));
			return names;
		};
		const auto expectListed = [&](std::vector<std::wstring> expected, const char* failure)
		{
			auto names = listed();
			std::ranges::sort(names);
			std::ranges::sort(expected);
			if (names != expected)
			{
				std::string shown;
				for (const auto& name : names)
					shown += (shown.empty() ? "" : ", ") + Dcl::Detail::Utf8(name);
				throw std::logic_error(std::format("{} (listed: {})", failure, shown));
			}
		};
		const auto click = [this](const char* option)
		{
			SendMessageW(Control<TCheckBox>(std::string("Views.Example.Options.") + option).GetHandle(), BM_CLICK, 0, 0);
		};
		const std::vector<std::wstring> ordinary{ L"Back cover proof.pdf", L"Contents.txt", L"Cover proof.pdf", L"Spread 12-13.pdf" };
		expectListed(ordinary, "The file list does not show the ordinary files");
		click("Option");
		expectListed({ L"Back cover proof.pdf", L"Contents.txt", L"Cover proof.pdf", L"Index.dat", L"Spread 12-13.pdf" },
			"Show hidden files did not add the hidden file");
		click("ShowSystem");
		expectListed({ L"Back cover proof.pdf", L"Contents.txt", L"Cover proof.pdf", L"Index.dat", L"Spread 12-13.pdf", L"Thumbs.db" },
			"Show system files did not add the hidden system file");
		click("ShowFolders");
		expectListed({ L"Back cover proof.pdf", L"Contents.txt", L"Cover proof.pdf", L"Index.dat", L"Spread 12-13.pdf", L"Thumbs.db", L"[.]", L"[..]",
						 L"[.versions]", L"[Approved]", L"[Drafts]" },
			"Show folders did not add the folders");
		if (LoggedDetails != std::format(L"{} entries listed", files.GetItemCount()))
			throw std::logic_error("The attribute options did not log the entry count");
		for (const auto* option : { "Option", "ShowSystem", "ShowFolders" })
			click(option);
		click("ReadOnlyOnly");
		expectListed({ L"Contents.txt" }, "Only read-only files listed other files");
		click("ReadOnlyOnly");
		expectListed(ordinary, "The ordinary files did not come back");

		// The stored list shows file icons, and its rows are tall enough for a small icon at the window's scale.
		const auto iconSize = GetSystemMetricsForDpi(SM_CYSMICON, GetDpiForWindow(files.GetHandle()));
		const auto rowHeight = [&files]
		{
			return static_cast<int>(SendMessageW(files.GetHandle(), LB_GETITEMHEIGHT, 0, 0));
		};
		if (!files.ShowGlyphs || rowHeight() < iconSize)
			throw std::logic_error("The file list does not show file icons");
		click("ShowIcons");
		if (files.ShowGlyphs || LoggedDetails != L"File icons hidden")
			throw std::logic_error("Show file icons did not hide the icons");
		click("ShowIcons");
		if (!files.ShowGlyphs || rowHeight() < iconSize || LoggedDetails != L"File icons shown")
			throw std::logic_error("Show file icons did not bring the icons back");

		SetFocus(files.GetHandle());
		SendMessageW(files.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
		const auto first = std::wstring(files.GetItem(0));
		if (Demo<TTextEdit>("FileName").GetEditText() != first || LoggedDetails != first)
			throw std::logic_error("Selecting a file did not fill in its name");

		auto& folders = Demo<TDirectoryListBox>("Folders");
		const auto proofs = folders.Directory;
		const auto openFolder = [&folders](std::wstring_view name)
		{
			for (std::size_t index = 0; index < folders.GetItemCount(); ++index)
			{
				if (folders.GetItem(index) != name)
					continue;
				// The path above the proof folder can be deep, so a user scrolls the folder into view first.
				SendMessageW(folders.GetHandle(), LB_SETTOPINDEX, index, 0);
				RECT item{};
				SendMessageW(folders.GetHandle(), LB_GETITEMRECT, index, reinterpret_cast<LPARAM>(&item));
				const auto point = MAKELPARAM(item.left + 8, (item.top + item.bottom) / 2);
				SendMessageW(folders.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, point);
				SendMessageW(folders.GetHandle(), WM_LBUTTONUP, 0, point);
				SendMessageW(folders.GetHandle(), WM_LBUTTONDBLCLK, MK_LBUTTON, point);
				SendMessageW(folders.GetHandle(), WM_LBUTTONUP, 0, point);
				return;
			}
			throw std::logic_error("The folder list does not show a proof folder");
		};
		openFolder(L"Drafts");
		if (files.Directory != proofs / L"Drafts" || LoggedDetails != L"Drafts")
			throw std::logic_error("Opening Drafts did not show its files");
		expectListed({ L"Cover proof v2.pdf" }, "The Drafts folder lists other files");
		openFolder(L"Harbour proofs");
		if (folders.Directory != proofs)
			throw std::logic_error("The proof folder did not open again");
		VerifyPaths(proofs);
	}

	// Types into the two path fields and switches their options. F4 is pressed only on a read-only field, where it opens nothing.
	void VerifyPaths(const std::filesystem::path& proofs)
	{
		const auto expect = [this](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(std::format("{} (logged: {})", failure, Dcl::Detail::Utf8(LoggedDetails)));
		};
		TApplication app(GetContext());
		const auto press = [&app](WPARAM key)
		{
			PostMessageW(GetFocus(), WM_KEYDOWN, key, 1);
			PostMessageW(GetFocus(), WM_KEYUP, key, 0xC0000001);
			app.ProcessMessages();
		};
		const auto type = [&app](TPathEdit& field, WPARAM selectionStart, std::wstring_view text)
		{
			const auto editor = GetDlgItem(field.GetHandle(), 1);
			SetFocus(editor);
			SendMessageW(editor, EM_SETSEL, selectionStart, -1);
			for (const auto character : text)
				PostMessageW(editor, WM_CHAR, character, 1);
			app.ProcessMessages();
		};
		const auto browseButton = [](TPathEdit& field)
		{
			return GetDlgItem(field.GetHandle(), 4);
		};
		auto& files = Demo<TFileListBox>("Files");
		auto& folders = Demo<TDirectoryListBox>("Folders");
		auto& folderPath = Demo<TPathEdit>("FolderPath");
		auto& filePath = Demo<TPathEdit>("FilePath");
		auto& suggestions = Control<TComboBox>("Views.Example.Options.Suggestions");
		auto& readOnly = Control<TCheckBox>("Views.Example.Options.ReadOnlyPaths");
		expect(folderPath.PathKind == TPathKind::Folder && filePath.PathKind == TPathKind::File && folderPath.Text == proofs.wstring(),
			"The folder path does not name the open folder");

		SetFocus(suggestions.GetHandle());
		press(VK_HOME);
		expect(folderPath.AutoCompleteMode == TAutoCompleteMode::None && filePath.AutoCompleteMode == TAutoCompleteMode::None &&
				LoggedDetails == L"Suggestions: None",
			"Choosing None did not turn the suggestions off");

		const auto end = proofs.wstring().size();
		type(folderPath, end, L"\\Drafts");
		const auto drafts = (proofs / L"Drafts").wstring();
		expect(folderPath.Text == drafts && folders.Directory == drafts && LoggedDetails == L"Found: " + drafts,
			"Typing a folder path did not open the folder");
		type(folderPath, 0, L"?");
		expect(folderPath.Text == L"?" && folders.Directory == drafts && LoggedDetails == L"Not found: ?",
			"A path without a folder was not kept as typed");
		folders.Directory = proofs;
		expect(folderPath.Text == proofs.wstring(), "Opening a folder in the list did not fill in the folder path");

		SetFocus(files.GetHandle());
		press(VK_HOME);
		press(VK_END);
		const auto selected = files.FileName.wstring();
		expect(files.GetItemCount() > 1 && filePath.Text == selected, "Selecting a file did not fill in the file path");
		type(filePath, selected.size(), L"x");
		expect(LoggedDetails == L"Not found: " + selected + L"x", "Typing a file path did not log the change");

		SendMessageW(readOnly.GetHandle(), BM_CLICK, 0, 0);
		expect(folderPath.ReadOnly && filePath.ReadOnly && !IsWindowEnabled(browseButton(folderPath)) && !IsWindowEnabled(browseButton(filePath)),
			"Read-only paths left a button enabled");
		type(filePath, 0, L"y");
		press(VK_F4);
		expect(filePath.Text == selected + L"x" && !filePath.Browse() && LoggedDetails == L"Paths are read-only", "A read-only path changed");
		SendMessageW(readOnly.GetHandle(), BM_CLICK, 0, 0);
		expect(!filePath.ReadOnly && IsWindowEnabled(browseButton(filePath)), "The paths stayed read-only");
		type(filePath, 0, (proofs / L"Cover proof.pdf").wstring());
		expect(LoggedDetails == L"Found: " + (proofs / L"Cover proof.pdf").wstring(), "Typing the path of a proof did not find it");

		SetFocus(suggestions.GetHandle());
		press(VK_DOWN);
		expect(folderPath.AutoCompleteMode == TAutoCompleteMode::Suggest && filePath.AutoCompleteMode == TAutoCompleteMode::Suggest,
			"Choosing Suggest did not turn the suggestion list on");
	}
};
