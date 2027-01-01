class TFileExplorer final : public TShowcaseWindow
{
public:
	using TShowcaseWindow::TShowcaseWindow;
	DclForm_FileExplorer::Fields FormFields;

	void Configure(TStudioSession&) override
	{
		auto& folders = *FormFields.Field_Folders.Get();
		auto& files = *FormFields.Field_Files.Get();
		folders.GetOnChange().BindRuntime(*this,
			[this](TComponent&)
			{
				Refresh();
			});
		files.GetOnData().BindRuntime(*this,
			[this](TComponent&, TListDataArgs& cell)
			{
				if (cell.Text.empty())
					return;
				const auto& entry = entries.at(cell.Row);
				std::wstring_view text = cell.Column == 0 ? entry.name : cell.Column == 1 ? entry.kind : entry.size;
				*std::ranges::copy(text.substr(0, cell.Text.size() - 1), cell.Text.begin()).out = 0;
			});
		files.GetOnActivate().BindRuntime(*this,
			[this](TComponent&)
			{
				auto row = FormFields.Field_Files.Get()->GetActivatedRow();
				if (row >= 0 && entries.at(row).folder)
					FormFields.Field_Folders.Get()->SetDirectory(FormFields.Field_Folders.Get()->GetDirectory() / entries[row].name);
			});
		folders.SetDirectory(fs::current_path());
		Refresh();
	}

	void VerifyExample() override
	{
		const auto folder = FormFields.Field_Folders.Get()->GetDirectory();
		Require(fs::is_directory(folder) && FormFields.Field_Files.Get()->GetItemCount() == static_cast<int>(entries.size()),
			"File browser directory listing differs");
		if (folder.has_parent_path() && folder.parent_path() != folder)
		{
			FormFields.Field_Folders.Get()->SetDirectory(folder.parent_path());
			Require(FormFields.Field_Status.Get()->GetSimpleText().find(folder.parent_path().wstring()) != std::wstring::npos,
				"Directory change did not refresh the listing");
			FormFields.Field_Folders.Get()->SetDirectory(folder);
		}
	}

private:
	struct TEntry
	{
		std::wstring name, kind, size;
		bool folder;
	};

	std::vector<TEntry> entries;

	void Refresh()
	{
		const auto folder = FormFields.Field_Folders.Get()->GetDirectory();
		std::vector<TEntry> next;
		std::error_code error;
		for (fs::directory_iterator it(folder, error), end; it != end && !error; it.increment(error))
		{
			std::error_code itemError;
			const bool dir = it->is_directory(itemError);
			const auto name = it->path().filename();
			std::wstring size;
			if (!dir && it->is_regular_file(itemError))
			{
				const auto bytes = it->file_size(itemError);
				if (!itemError)
					size = std::format(L"{} B", bytes);
			}
			auto ext = name.extension().wstring();
			next.push_back({ name.wstring(), dir ? L"Folder" : ext.empty() ? L"File" : ext.substr(1) + L" file", std::move(size), dir });
		}
		std::ranges::sort(next,
			[](const auto& a, const auto& b)
			{
				if (a.folder != b.folder)
					return a.folder;
				return CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) == CSTR_LESS_THAN;
			});
		entries.swap(next);
		auto& files = *FormFields.Field_Files.Get();
		files.SetItemCount(static_cast<int>(entries.size()));
		files.UpdateAll();
		FormFields.Field_Status.Get()->SimpleText =
			folder.wstring() + (error ? L"   ·   Unable to read directory" : std::format(L"   ·   {} entries", entries.size()));
	}
};
