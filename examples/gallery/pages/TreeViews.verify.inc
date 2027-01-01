class TTreeViewsPageCheck final : public TTreeViewsPage
{
public:
	using TTreeViewsPage::TTreeViewsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTreeNode>("Files.Proofs").TextColor == TColorValue(TSystemColor::HotText);
	}

	// Opens the archive from the keyboard as a user does: Right opens the selected folder, Left closes it, Down moves to the next row.
	// The check removes the loaded nodes again, so the next pass starts from the loaded page.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& files = Demo<TTreeView>("Files");
		auto& archive = Demo<TTreeNode>("Files.Archive");
		const auto tree = files.GetHandle();
		const auto previous = files.GetSelectedNode();
		const auto press = [tree](WPARAM key)
		{
			SendMessageW(tree, WM_KEYDOWN, key, 0);
			SendMessageW(tree, WM_KEYUP, key, 0xC0000001);
		};

		// The stored tree is taller than the view. From the top, the wheel scrolls it and leaves the selection alone.
		const auto firstVisible = [tree]
		{
			return SendMessageW(tree, TVM_GETNEXTITEM, TVGN_FIRSTVISIBLE, 0);
		};
		const auto root = SendMessageW(tree, TVM_GETNEXTITEM, TVGN_ROOT, 0);
		SendMessageW(tree, WM_VSCROLL, SB_TOP, 0);
		expect(firstVisible() == root, "The tree did not scroll to its first folder");
		TurnWheel(tree, 2);
		expect(firstVisible() != root && files.GetSelectedNode().Get() == previous.Get(), "The mouse wheel did not scroll the tree");
		TurnWheel(tree, -2);
		expect(firstVisible() == root, "Turning the wheel back did not return to the first folder");

		auto& refuse = Control<TCheckBox>("Views.Example.Options.RefuseExpansion");
		SendMessageW(refuse.GetHandle(), BM_CLICK, 0, 0);
		expect(refuse.Checked && LoggedDetails == L"The next expansion is refused", "The refuse option did not report its state");
		files.SetSelectedNode(TComponentRef<TTreeNode>(archive));
		SetFocus(tree);
		expect(archive.HasChildren && archive.GetChildCount() == 0, "The archive is not an unloaded folder");
		press(VK_RIGHT);
		expect(!archive.GetExpanded() && !refuse.Checked && LoggedDetails == L"Kept Archive closed", "The refused expansion opened the archive");
		press(VK_RIGHT);
		expect(archive.GetExpanded() && archive.GetChildCount() == 3 && LoggedDetails == L"Loaded 3 items into Archive",
			"Opening the archive did not load its folders");
		press(VK_LEFT);
		press(VK_RIGHT);
		expect(archive.GetExpanded() && archive.GetChildCount() == 3, "Reopening the archive loaded its folders twice");
		auto& retired = archive.GetChild(2);
		press(VK_DOWN);
		press(VK_DOWN);
		press(VK_DOWN);
		expect(files.GetSelectedNode().Get() == &retired, "Down did not reach the last archive folder");
		press(VK_RIGHT);
		expect(!retired.GetExpanded() && !retired.HasChildren && LoggedDetails == L"Retired covers is empty",
			"The empty archive folder kept its expand button");

		files.SetSelectedNode(previous);
		archive.SetExpanded(false);
		while (archive.GetChildCount() > 0)
			files.EraseNode(archive.GetChild(archive.GetChildCount() - 1));
		archive.HasChildren = true;
	}
};
