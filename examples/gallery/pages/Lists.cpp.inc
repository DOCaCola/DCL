class TListsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Lists::Fields FormFields;
	void Handle_OptionClick(TComponent&);
	void Handle_CollectionChanged(TComponent&);
	void Handle_BooksChanged(TComponent&);
	void Handle_EditionChanged(TComponent&);
	void Handle_ShipEdited(TComponent&);
	void Handle_ShipDropDown(TComponent&);
	void Handle_ShipCloseUp(TComponent&, bool accepted);
	void Handle_DestinationChanged(TComponent&);
	void Handle_LongDropDownClick(TComponent&);
	void Handle_ScrollTitlesClick(TComponent&);
	void Handle_WideShipListClick(TComponent&);
};

void TListsPage::Handle_CollectionChanged(TComponent& sender)
{
	const auto& collection = static_cast<TComboBox&>(sender);
	static constexpr std::wstring_view titles[][4] = { { L"The Art of Seeing", L"A Field Guide to Type", L"Colour and Light",
														   L"Maps and Measures: Charting the Northern Coast from Lighthouse to Harbour" },
		{ L"City Sketchbooks", L"The Printed Page", L"Patterns in Nature: Shells, Ferns, Frost and the Geometry of Growth", L"Studio Notes" },
		{ L"Open Spaces", L"Drawing in Ink", L"Everyday Objects", L"Paper Structures: Folding, Cutting and Binding Small Books by Hand" } };
	if (const auto index = collection.GetCurrentIndex())
	{
		Demo<TListBox>("Books").SetItems(titles[*index], TIndexSet{});
		Log(sender, L"OnSelectionChange", collection.GetItem(*index));
	}
}

void TListsPage::Handle_BooksChanged(TComponent& sender)
{
	const auto count = static_cast<TListBox&>(sender).GetCurrentSelectedCount();
	Log(sender, L"OnSelectionChange", std::to_wstring(count) + L" selected");
}

void TListsPage::Handle_EditionChanged(TComponent& sender)
{
	const auto& edition = static_cast<TComboBoxEx&>(sender);
	Log(sender, L"OnSelectionChange", edition.GetItems().GetValues()[edition.GetItemIndex()].Caption);
}

void TListsPage::Handle_ShipEdited(TComponent& sender)
{
	Log(sender, L"OnEditChange", static_cast<TComboBox&>(sender).GetEditText());
}

// OnDropDown runs before the list appears, so the recent cities are loaded the first time it opens. The typed city stays in the field,
// and the stored MaxLength keeps typed and pasted names to 40 characters.
void TListsPage::Handle_ShipDropDown(TComponent& sender)
{
	auto& ship = static_cast<TComboBox&>(sender);
	if (ship.GetItemCount() > 0)
		return;
	static constexpr std::array<std::wstring_view, 6> recent{ L"Gda\u0144sk, Poland", L"Lisbon, Portugal", L"Oslo, Norway",
		L"Rotterdam Europoort, Netherlands", L"Valencia, Spain", L"Vienna International Airport, Austria" };
	ship.SetItems(recent);
	Log(sender, L"OnDropDown", std::format(L"Loaded {} recent cities", recent.size()));
}

// OnCloseUp tells whether the list closed with a choice (Enter or a click on a row) or without one (Escape or a click elsewhere).
void TListsPage::Handle_ShipCloseUp(TComponent& sender, bool accepted)
{
	Log(sender, L"OnCloseUp", accepted ? L"Closed with a choice" : L"Closed without a choice");
}

void TListsPage::Handle_DestinationChanged(TComponent& sender)
{
	const auto& destination = static_cast<TComboBox&>(sender);
	if (const auto index = destination.GetCurrentIndex())
		Log(sender, L"OnSelectionChange", destination.GetItem(*index));
}

// DropDownCount is the number of rows the open list shows before it scrolls.
void TListsPage::Handle_LongDropDownClick(TComponent& sender)
{
	const bool longList = static_cast<TCheckBox&>(sender).Checked;
	Demo<TComboBox>("Destination").DropDownCount = longList ? 20 : 8;
	Log(sender, L"OnClick", longList ? L"The destination list shows 20 rows" : L"The destination list shows 8 rows");
}

// HorizontalExtent is the width of a row in logical pixels. When it exceeds the list, a horizontal scroll bar reaches the end of long titles.
void TListsPage::Handle_ScrollTitlesClick(TComponent& sender)
{
	const bool scroll = static_cast<TCheckBox&>(sender).Checked;
	Demo<TListBox>("Books").HorizontalExtent = scroll ? 560 : 0;
	Log(sender, L"OnClick", scroll ? L"Titles scroll sideways across 560 pixels" : L"Long titles end at the edge of the list");
}

// DropDownWidth is the smallest width of the open list in logical pixels, so long rows fit beside a narrow field. Zero follows the field.
void TListsPage::Handle_WideShipListClick(TComponent& sender)
{
	const bool wide = static_cast<TCheckBox&>(sender).Checked;
	Demo<TComboBox>("Ship").DropDownWidth = wide ? 250 : 0;
	Log(sender, L"OnClick", wide ? L"The Ship to list opens 250 pixels wide" : L"The Ship to list opens as wide as the field");
}

void TListsPage::Handle_OptionClick(TComponent& sender)
{
	Demo<TListBox>("Books").SelectionMode = OptionChecked() ? TSelectionMode::MultiExtended : TSelectionMode::One;
	Log(sender, L"OnClick", OptionChecked() ? L"Multiple selection" : L"Single selection");
}
