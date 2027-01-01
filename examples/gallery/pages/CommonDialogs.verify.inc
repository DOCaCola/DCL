class TCommonDialogsPageCheck final : public TCommonDialogsPage
{
public:
	using TCommonDialogsPage::TCommonDialogsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TButton>("File").GetCaption() == L"Choose save location";
	}

	// Real file choosers stay closed. The options are clicked like a user would, and the classic dialog's filter runs through the
	// dialog's own OnIncludeItem event for shell items of temporary files, the same call its file list makes for each row.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& open = Demo<TFileOpenDialog>("OpenFile");
		const auto several = Control<TCheckBox>("Views.Example.Options.SeveralFiles").GetHandle();
		const auto folders = Control<TCheckBox>("Views.Example.Options.PickFolders").GetHandle();
		SendMessageW(several, BM_CLICK, 0, 0);
		expect(open.AllowMultiSelect && !open.PickFolders && LoggedDetails == L"The open dialog selects several items",
			"Select several items did not reach the open dialog");
		SendMessageW(folders, BM_CLICK, 0, 0);
		expect(open.AllowMultiSelect && open.PickFolders && LoggedDetails == L"The open dialog chooses folders",
			"Choose folders did not reach the open dialog");
		ToggleOption();
		expect(!IsWindowEnabled(several) && !IsWindowEnabled(folders), "The open options stayed available for the save dialog");
		ToggleOption();
		SendMessageW(several, BM_CLICK, 0, 0);
		SendMessageW(folders, BM_CLICK, 0, 0);
		expect(IsWindowEnabled(several) && !open.AllowMultiSelect && !open.PickFolders, "The open dialog did not return to one file");

		const auto folder = std::filesystem::temp_directory_path() / L"dcl-gallery-proofs";
		std::filesystem::create_directories(folder / L"Drafts");
		for (const auto* file : { L"Cover proof.pdf", L"Invoice.pdf" })
			CloseHandle(CreateFileW((folder / file).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
		auto& filter = Demo<TOpenDialog>("ProofOpen").GetOnIncludeItem();
		const auto included = [&filter](const std::filesystem::path& path)
		{
			IShellItem* item = nullptr;
			if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item))))
				throw std::logic_error("A temporary proof file has no shell item");
			bool include = true;
			filter.Invoke(*item, include);
			item->Release();
			return include;
		};
		const bool proofShown = included(folder / L"Cover proof.pdf");
		const bool invoiceShown = included(folder / L"Invoice.pdf");
		const bool folderShown = included(folder / L"Drafts");
		std::filesystem::remove_all(folder);
		expect(proofShown && !invoiceShown && folderShown, "The proof filter did not keep only proofs and folders");
	}
};
