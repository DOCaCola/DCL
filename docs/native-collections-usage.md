# Trees, combo boxes and pages

This guide covers `TTreeView` (`dcl/windows_tree.hpp`), `TComboBox` (`dcl/windows_widgets.hpp`), and `TPageControl`, `TNotebook` and `TCardPanel` (`dcl/windows_pages.hpp`).

## Tree views

```cpp
auto& Tree = Form.Create<Dcl::TTreeView>();
Tree.Parent = &Form;
auto& Root = Tree.AddNode({}, L"Projects");
Tree.AddNode(Dcl::TComponentRef<Dcl::TTreeNode>(Root), L"Website");
Root.Expanded = true;
```

Every `TTreeNode` is a component that belongs to the tree. An empty reference as the first argument of `AddNode` adds a root. Nodes keep the order in which you add them, and several nodes can have the same text. A node text is one line. `MoveNode` moves a node with its children to another parent and position. `EraseNode` deletes a node with its children, and `ClearNodes` deletes all of them. Walk the tree with `GetRoot`, `GetChild`, `GetChildCount` and `GetParentNode`. Form files can store trees up to 64 levels deep.

Put many changes between `BeginUpdate()` and `EndUpdate()` to redraw only once.

### Selection and events

`GetSelectedNode()` is the selected node. `OnSelectionChange` runs when the user selects another one. `OnActivate` runs when the user presses Enter or double-clicks a node, and `GetActivatedNode()` returns that node. `OnExpandedChange` on a node runs after the user has opened or closed it.

Changes from code raise no events. Selecting a node from code opens its parents. Closing a parent of the selected node selects that parent. Deleting the selected node leaves nothing selected. `MakeVisible()` opens the parents of a node and scrolls to it.

### Loading children on demand

Set `HasChildren` on a node to show the open button before the children exist, and add them in `OnExpanding`.

```cpp
Tree.GetOnExpanding().BindRuntime(Form,
	[&](Dcl::TComponent&, Dcl::TTreeExpansion& Request)
	{
		if (Request.Node.Get()->GetChildCount() == 0)
			Tree.AddNode(Request.Node, L"First child");
	});
```

`OnExpanding` runs each time a node opens, so check whether the children are already there. Set `Request.Allow` to false to keep the node closed. If a node turns out to have no children, set `HasChildren` to false.

### Check boxes

`CheckBoxes` adds a check box to every node, and `CheckStyles` adds the states `Partial`, `Dimmed` and `Exclusion`. Read and set `Checked` or `CheckState` on the node. `OnCheckStateChanging` runs before a change by the user and can refuse it with `Allow = false`. `OnCheckStateChanged` runs after it.

### Editing labels

F2 or `BeginLabelEdit(Node)` edits the text of a node. Enter accepts and Escape cancels. `OnEditing` can prevent the edit. `OnEdited` receives the new text, and can change it or refuse it. `ReadOnly` turns editing off.

### Appearance

`ShowButtons`, `ShowLines` and `ShowRoot` control the open buttons and lines. `TextColor` on a node replaces the color of the tree. Set `Images` on the tree, and `ImageIndex` and `SelectedImageIndex` on the nodes, to show [images](image-sources.md).

`SetViewMarks` draws further nodes as if they were selected, for example for a multiple selection that your program manages. `GetSelectedNode()` stays the only selected node of the tree. An empty list removes the marks.

## Combo boxes

```cpp
constexpr std::wstring_view Sizes[] = { L"Small", L"Medium", L"Large" };
Size.SetItems(Sizes, 1);
Size.GetOnSelectionChange().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		if (const auto index = Size.GetCurrentIndex())
			Resize(*index);
	});
```

`Style` is `DropDownList` (default, choosing only) or `DropDown` (choosing and typing). The rows work like those of a list box.

`GetCurrentIndex()` and `GetEditText()` return what the user has chosen or typed. `GetSelectedIndex()` and `GetText()` return what your program has set and what the form stores. `SetSelectedIndex` and `SetText` set both. `SetText` clears the stored index in a combo box with an edit field. In a `DropDownList`, choose a row by its index.

`OnSelectionChange` runs when the user chooses another row, `OnEditChange` when the user types. Changes from code raise no events.

### The drop-down list

`OnDropDown` runs before the list opens, so you can fill it there. `OnCloseUp` passes true when the user chose with Enter or a click, and false when the list was dismissed. It runs even if the same row was chosen. The order of `OnCloseUp` and `OnSelectionChange` is not fixed. `DroppedDown` opens and closes the list from code.

- `DropDownCount` is the number of visible rows, 1 to 4096, default 8.
- `DropDownWidth` is the smallest width of the list in logical pixels, 0 to 32767. With 0 it is as wide as the field.
- `DropDownSizing` switches from `Rows` (default) to `Height`. `DropDownHeight` (1 to 32767, default 160) then sets the height in logical pixels.

Windows makes the list smaller if it does not fit on the screen. The height of the closed field depends on the font and cannot be set.

### Typing

`AutoComplete` (default true) finds rows by their first letters. Upper and lower case do not matter, accents do. In a `DropDownList` the letters typed within `AutoCompleteDelay` milliseconds (default 500) form one search text. With a delay of 0 every letter starts a new search. In an editable combo box, the rest of the first matching row is added and selected while the user types. Set `AutoComplete` to false for the standard Windows behavior.

`MaxLength` limits what the user can type into the edit field. 0 means no limit.

`TComboBoxEx` adds images and indents, and `TColorBox` shows colors. Both have the same options for the drop-down list. `TColorBox` reports a new choice with `OnChange`.

## Page controls

```cpp
auto& Pages = Form.Create<Dcl::TPageControl>();
Pages.Parent = &Form;
auto& General = Pages.AddPage(L"General");
auto& Advanced = Pages.AddPage(L"Advanced");
Name.Parent = &General;
Pages.GetOnPageChanging().BindRuntime(Form,
	[&](Dcl::TComponent&, bool& Allow)
	{
		Allow = CanLeavePage();
	});
```

Each `TTabSheet` is a container for the controls of one page. `AddPage` and `ErasePage` change the pages. `ActivePage` is the visible page. Without a stored value the first visible tab is shown. Deleting the active page shows the next one, or the previous one at the end.

`TabPosition` is `Top` (default), `Bottom`, `Left` or `Right`. `Images` and the `ImageIndex` of a sheet add images to the tabs. The sheet fills the page area, so `Align`, `Visible` and the parent of a sheet cannot be changed.

### Hiding tabs

Set `TabVisible` on a sheet to false to hide its tab. The sheet and its controls stay. If the hidden tab is active, the next visible one becomes active, or the previous one at the end. If no tab is left, the current page stays visible. Code can show a sheet whose tab is hidden.

### Changing pages

When the user changes the page, these events run in this order.

1. `OnPageChanging` on the page control. Set `Allow` to false to stay on the page.
2. `OnShow` on the new sheet.
3. `OnHide` on the old sheet.
4. `OnPageChange` on the page control.

Changing `ActivePage` from code runs only `OnShow` and `OnHide`. `OnShow` also runs when the page control appears for the first time.

Ctrl+Tab and Ctrl+Page Down go to the next tab, and Ctrl+Shift+Tab and Ctrl+Page Up go to the previous one. They skip hidden and disabled tabs and continue at the other end. The keys work while the focus is inside the page control. `SelectNextPage(Forward)` does the same from code. When a page is shown again, the focus returns to the control that had it.

## Notebooks and card panels

`TNotebook` shows one page at a time without tabs. Switch with `ActivePage` or `PageIndex`.

`TCardPanel` adds `NextCard()` and `PreviousCard()`. `Loop` continues at the other end. Cards with `CardVisible` set to false are skipped. Hiding the active card shows the next visible one, and if there is none, the panel is empty. `OnCardChange` reports the old and the new card.

Sheets, pages and cards all raise `OnShow` and `OnHide`.
