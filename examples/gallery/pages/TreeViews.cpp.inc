// The archive is read on demand: a folder lists its contents only when it opens for the first time.
// Image indices refer to the Icons list: 0 closed folder, 1 open folder, 3 PDF document, 4 text file.
struct TArchiveItem
{
	std::wstring_view Folder;
	std::wstring_view Name;
	std::size_t Image;
};

constexpr std::size_t FolderImage = 0;
constexpr std::size_t OpenFolderImage = 1;

constexpr std::array ArchiveItems{
	TArchiveItem{ L"Archive", L"2025 season", FolderImage },
	TArchiveItem{ L"Archive", L"2024 season", FolderImage },
	TArchiveItem{ L"Archive", L"Retired covers", FolderImage },
	TArchiveItem{ L"2025 season", L"Catalogue 2025.pdf", 3 },
	TArchiveItem{ L"2025 season", L"Press kit.pdf", 3 },
	TArchiveItem{ L"2025 season", L"Launch notes.txt", 4 },
	TArchiveItem{ L"2024 season", L"Catalogue 2024.pdf", 3 },
	TArchiveItem{ L"2024 season", L"Launch notes.txt", 4 },
};

class TTreeViewsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_TreeViews::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TTreeNode>("Files.Proofs").TextColor = enabled ? TColorValue(TSystemColor::HotText) : TColorValue(TParentColor{});
		Log(sender, L"OnClick", enabled ? L"Review highlighted" : L"Inherited text color");
	}

	void Handle_FileChecked(TComponent& sender, const TTreeCheckChange& change)
	{
		Log(sender, L"OnCheckStateChanged", change.Node.Get()->GetText());
	}

	void Handle_FileSelected(TComponent& sender)
	{
		auto node = static_cast<TTreeView&>(sender).GetSelectedNode();
		if (node)
			Log(sender, L"OnSelectionChange", node.Get()->GetText());
	}

	// OnExpanding runs before a folder opens, from the mouse, the keyboard or UI Automation. HasChildren shows the
	// expand button of an archive folder before its contents exist, and Allow = false keeps the folder closed.
	void Handle_FolderExpanding(TComponent& sender, TTreeExpansion& request)
	{
		auto& folder = *request.Node.Get();
		auto& refuse = Control<TCheckBox>("Views.Example.Options.RefuseExpansion");
		if (refuse.Checked)
		{
			request.Allow = false;
			refuse.Checked = false;
			Log(sender, L"OnExpanding", std::format(L"Kept {} closed", folder.GetText()));
			return;
		}
		// A folder that already holds nodes was loaded before or is stored in the form.
		if (folder.GetChildCount() > 0)
			return;
		auto& tree = static_cast<TTreeView&>(sender);
		std::size_t loaded = 0;
		for (const auto& item : ArchiveItems)
		{
			if (item.Folder != folder.GetText())
				continue;
			auto& node = tree.AddNode(request.Node, item.Name);
			node.SetImageIndex(item.Image);
			node.SetSelectedImageIndex(item.Image == FolderImage ? OpenFolderImage : item.Image);
			node.HasChildren = item.Image == FolderImage;
			++loaded;
		}
		if (loaded == 0)
		{
			folder.HasChildren = false;
			request.Allow = false;
			Log(sender, L"OnExpanding", std::format(L"{} is empty", folder.GetText()));
			return;
		}
		Log(sender, L"OnExpanding", std::format(L"Loaded {} items into {}", loaded, folder.GetText()));
	}

	void Handle_RefuseExpansionClick(TComponent& sender)
	{
		const bool refuse = static_cast<TCheckBox&>(sender).Checked;
		Log(sender, L"OnClick", refuse ? L"The next expansion is refused" : L"Folders open normally");
	}
};
