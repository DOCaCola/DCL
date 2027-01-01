class TListViewsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_ListViews::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TListView>("VirtualReport").SetItemCount(100000);
		ShowPackedWeight();
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TListView>("VirtualReport").ReadOnly = !enabled;
		Log(sender, L"OnClick", enabled ? L"F2 renames the focused record" : L"Records are read-only");
	}

	// The views show the same rows. Icon uses the large image list, Small icons and List the small one, and only Report shows the columns.
	void Handle_FilesViewChanged(TComponent& sender)
	{
		static constexpr TListViewStyle styles[] = { TListViewStyle::Report, TListViewStyle::Icon, TListViewStyle::SmallIcon, TListViewStyle::List };
		const auto& view = static_cast<TComboBox&>(sender);
		if (const auto index = view.GetCurrentIndex())
		{
			Demo<TListView>("Files").SetStyle(styles[*index]);
			Log(sender, L"OnSelectionChange", view.GetItem(*index));
		}
	}

	// The report has no rows of its own. OnData reads each visible cell from the records, including renamed ones.
	void Handle_ReadRecord(TComponent&, TListDataArgs& cell)
	{
		if (cell.Text.empty())
			return;
		const auto capacity = cell.Text.size() - 1;
		const auto renamed = renamedRecords.find(cell.Row);
		wchar_t* end;
		if (cell.Column != 0)
			end = std::format_to_n(cell.Text.data(), capacity, L"{}", cell.Row % 2 ? L"Published" : L"Review").out;
		else if (renamed != renamedRecords.end())
			end = std::format_to_n(cell.Text.data(), capacity, L"{}", renamed->second).out;
		else
			end = std::format_to_n(cell.Text.data(), capacity, L"Document {:06}", cell.Row + 1).out;
		*end = wchar_t{};
	}

	// A virtual list keeps no copy of an edited label. OnEdited writes the accepted name to the records, and the list reads it back through
	// OnData.
	void Handle_RecordRenamed(TComponent& sender, TListLabelEdit& edit)
	{
		const auto first = edit.Text.find_first_not_of(L' ');
		if (first == std::wstring::npos)
		{
			edit.Allow = false;
			Log(sender, L"OnEdited", L"A record needs a name");
			return;
		}
		renamedRecords[edit.Row] = edit.Text.substr(first, edit.Text.find_last_not_of(L' ') - first + 1);
		Log(sender, L"OnEdited", std::format(L"Record {} renamed to {}", edit.Row + 1, renamedRecords[edit.Row]));
	}

	void Handle_LastRecordClick(TComponent& sender)
	{
		auto& list = Demo<TListView>("VirtualReport");
		const int last = list.GetItemCount() - 1;
		list.EnsureVisible(last);
		list.SetFocusedRow(last);
		list.SetSelectedRows(std::span(&last, 1));
		Log(sender, L"OnClick", L"Document 100000");
	}

	void Handle_RecordOpened(TComponent& sender)
	{
		auto& list = static_cast<TListView&>(sender);
		Log(sender, L"OnActivate", L"Record " + std::to_wstring(list.GetActivatedRow() + 1));
	}

	void Handle_ItemChecked(TComponent& sender, int row, bool checked)
	{
		Log(sender, L"OnItemChecked", std::format(L"Document {} {}", row + 1, checked ? L"checked" : L"unchecked"));
	}

	void Handle_FilesSelectionChange(TComponent& sender)
	{
		Log(sender, L"OnSelectionChange", L"Document selection changed");
	}

	void Handle_GridLinesClick(TComponent& sender)
	{
		const bool shown = static_cast<TCheckBox&>(sender).Checked;
		Demo<TListView>("VirtualReport").GridLines = shown;
		Log(sender, L"OnClick", shown ? L"Report grid lines shown" : L"Report grid lines hidden");
	}

	// With ReadOnly off, F2 or a slow second click on a document starts renaming it.
	void Handle_FileRenaming(TComponent& sender, TListLabelEdit& edit)
	{
		Log(sender, L"OnEditing", L"Renaming " + edit.Text);
	}

	// OnEdited may amend the new name or reject it with Allow = false, which keeps the old name.
	void Handle_FileRenamed(TComponent& sender, TListLabelEdit& edit)
	{
		const auto first = edit.Text.find_first_not_of(L' ');
		if (first == std::wstring::npos)
		{
			edit.Allow = false;
			Log(sender, L"OnEdited", L"A document needs a name");
			return;
		}
		edit.Text = edit.Text.substr(first, edit.Text.find_last_not_of(L' ') - first + 1);
		Log(sender, L"OnEdited", L"Renamed to " + edit.Text);
	}

	// Both packing lists drag their selected rows on their own (ItemDragMode Automatic) and accept drops (AllowDrop). DropMode sets
	// the place a list proposes, and OnDragDrop moves the rows in the data. Disabled rows, the boots and the passport, cannot be
	// selected or dragged. Effect keeps its last value while the pointer moves, so each position accepts or refuses anew.
	// The suitcase keeps its order. Its first row stays on top, so the place above it is refused.
	void Handle_SuitcaseDragOver(TComponent& sender, TDragArgs& drag)
	{
		const bool abovePinned = IsPackingRow(drag) && drag.DropPosition.Index == 0;
		drag.Effect = IsPackingRow(drag) && !abovePinned ? TDragEffect::Move : TDragEffect::None;
		if (abovePinned && !pinnedRefused)
			Log(sender, L"OnDragOver", L"Passport and tickets stay on top");
		pinnedRefused = abovePinned;
	}

	// Index counts the rows before the dragged ones leave, so a move further down lands one place higher for each dragged row
	// above the drop.
	void Handle_SuitcaseDrop(TComponent& sender, TDragArgs& drop)
	{
		auto& suitcase = static_cast<TListView&>(sender);
		const bool reordered = drop.Source == &suitcase;
		int index = drop.DropPosition.Index;
		const auto before = suitcase.GetItems().GetValues().first(index);
		if (reordered)
			index -= static_cast<int>(std::ranges::count_if(before,
				[&](const TListViewItem& item)
				{
					return Contains(drop.Data.GetKeys(), item.Key);
				}));
		auto moved = TakeRows(static_cast<TListView&>(*drop.Source), drop.Data.GetKeys());
		for (auto& item : moved)
			item.GroupKey.clear();
		const auto values = suitcase.GetItems().GetValues();
		std::vector<TListViewItem> packed(values.begin(), values.end());
		packed.insert(packed.begin() + index, moved.begin(), moved.end());
		suitcase.SetItems(TListItemCollection(packed));
		const auto rows = Describe(moved);
		Log(sender, L"OnDragDrop", reordered ? std::format(L"{} moved to position {}", rows, index + 1) : rows + L" packed");
		ShowPackedWeight();
	}

	// The available items take rows from the suitcase as a whole, without an insertion line, and put each back at the end of its
	// category. The category is the start of the key.
	void Handle_AvailableDragOver(TComponent& sender, TDragArgs& drag)
	{
		drag.Effect = IsPackingRow(drag) && drag.Source != &sender ? TDragEffect::Move : TDragEffect::None;
	}

	void Handle_ItemsUnpacked(TComponent& sender, TDragArgs& drop)
	{
		auto& available = static_cast<TListView&>(sender);
		const auto moved = TakeRows(static_cast<TListView&>(*drop.Source), drop.Data.GetKeys());
		const auto values = available.GetItems().GetValues();
		std::vector<TListViewItem> items(values.begin(), values.end());
		for (auto item : moved)
		{
			item.GroupKey = item.Key.substr(0, item.Key.find('.'));
			const auto lastOfGroup = std::ranges::find(items | std::views::reverse, item.GroupKey, &TListViewItem::GroupKey);
			items.insert(lastOfGroup.base(), item);
		}
		available.SetItems(TListItemCollection(items));
		Log(sender, L"OnDragDrop", Describe(moved) + L" unpacked");
		ShowPackedWeight();
	}

protected:
	std::map<int, std::wstring> renamedRecords;
	bool pinnedRefused = false;

	// The packing lists take each other's rows. Files, text and other controls are refused.
	bool IsPackingRow(const TDragArgs& drag)
	{
		return drag.Source && (drag.Source == &Demo<TListView>("Available") || drag.Source == &Demo<TListView>("Suitcase"));
	}

	static bool Contains(std::span<const std::string> keys, std::string_view key)
	{
		return std::ranges::find(keys, key) != keys.end();
	}

	// Removes the dragged rows from their list and returns them in the order they were dragged.
	static std::vector<TListViewItem> TakeRows(TListView& list, std::span<const std::string> keys)
	{
		const auto values = list.GetItems().GetValues();
		std::vector<TListViewItem> rest(values.begin(), values.end()), taken;
		for (const auto& key : keys)
			taken.push_back(*std::ranges::find(rest, key, &TListViewItem::Key));
		std::erase_if(rest,
			[keys](const TListViewItem& item)
			{
				return Contains(keys, item.Key);
			});
		list.SetItems(TListItemCollection(rest));
		return taken;
	}

	static std::wstring Describe(std::span<const TListViewItem> rows)
	{
		return rows.size() == 1 ? rows.front().Text : std::format(L"{} items", rows.size());
	}

	// The weight column holds grams, for example "450 g".
	void ShowPackedWeight()
	{
		int grams = 0;
		for (const auto& item : Demo<TListView>("Suitcase").GetItems().GetValues())
			grams += std::stoi(item.SubItems.front());
		Demo<TLabel>("PackedWeight").Caption = std::format(L"Suitcase weight {:.2f} kg", grams / 1000.0);
	}
};
