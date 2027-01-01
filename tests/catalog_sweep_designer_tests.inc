// Every placeable toolbox class goes through one designer session: placement
// from the toolbox into a valid parent, one inspector edit, copy and paste, undo
// and redo. The resulting form and its field bindings must equal the checked-in
// catalog form, whose generated bindings the static workbench compiles and loads.
enum class TSweepParent
{
	Root,
	Tray,
	CategoryGroup,
	Ribbon,
	RibbonPage,
	RibbonGroup
};
enum class TSweepEdit
{
	Text,
	Choice
};

struct TSweepCase
{
	const char* Class;
	TSweepParent Parent;
	const char* Property;
	const wchar_t* Value;
	TSweepEdit Edit = TSweepEdit::Text;
	// A form holds one ribbon and one application properties component, and a
	// ribbon hosts one application menu and one Quick Access Toolbar, so pasting
	// a second one is refused.
	bool SingleInstance = false;
};

constexpr auto Choice = TSweepEdit::Choice;
constexpr std::array SweepCases{
	TSweepCase{ "TComponent", TSweepParent::Tray, "Name", L"Service" },
	TSweepCase{ "TGestureManager", TSweepParent::Tray, "Sensitivity", L"70" },
	TSweepCase{ "TCOMAdminCatalog", TSweepParent::Tray, "Name", L"AdminCatalog" },
	TSweepCase{ "TDdeClientConv", TSweepParent::Tray, "FormatChars", L"true", Choice },
	TSweepCase{ "TDdeClientItem", TSweepParent::Tray, "DdeItem", L"Value" },
	TSweepCase{ "TDdeServerConv", TSweepParent::Tray, "Name", L"ServerTopic" },
	TSweepCase{ "TDdeServerItem", TSweepParent::Tray, "Name", L"ServerValue" },
	TSweepCase{ "TOpenDialog", TSweepParent::Tray, "Title", L"Open document" },
	TSweepCase{ "TSaveDialog", TSweepParent::Tray, "Title", L"Save document" },
	TSweepCase{ "TOpenPictureDialog", TSweepParent::Tray, "Title", L"Open picture" },
	TSweepCase{ "TSavePictureDialog", TSweepParent::Tray, "Title", L"Save picture" },
	TSweepCase{ "TOpenTextFileDialog", TSweepParent::Tray, "Title", L"Open text" },
	TSweepCase{ "TSaveTextFileDialog", TSweepParent::Tray, "Title", L"Save text" },
	TSweepCase{ "TFontDialog", TSweepParent::Tray, "MaxFontSize", L"48" },
	TSweepCase{ "TColorDialog", TSweepParent::Tray, "Name", L"Colors" },
	TSweepCase{ "TPrinterSetupDialog", TSweepParent::Tray, "Name", L"PrinterSetup" },
	TSweepCase{ "TPrintDialog", TSweepParent::Tray, "Copies", L"2" },
	TSweepCase{ "TPageSetupDialog", TSweepParent::Tray, "MarginLeft", L"1000" },
	TSweepCase{ "TFindDialog", TSweepParent::Tray, "FindText", L"needle" },
	TSweepCase{ "TReplaceDialog", TSweepParent::Tray, "ReplaceText", L"thread" },
	TSweepCase{ "TTaskDialog", TSweepParent::Tray, "Title", L"Confirm" },
	TSweepCase{ "TFileOpenDialog", TSweepParent::Tray, "Name", L"OpenFile" },
	TSweepCase{ "TFileSaveDialog", TSweepParent::Tray, "Name", L"SaveFile" },
	TSweepCase{ "TActionList", TSweepParent::Tray, "Name", L"Actions" },
	TSweepCase{ "TMainMenu", TSweepParent::Tray, "Name", L"Menu" },
	TSweepCase{ "TContextMenu", TSweepParent::Tray, "Name", L"Popup" },
	TSweepCase{ "TActionManager", TSweepParent::Tray, "Name", L"Manager" },
	TSweepCase{ "TCustomizeDlg", TSweepParent::Tray, "Name", L"Customize" },
	TSweepCase{ "TStandardColorMap", TSweepParent::Tray, "Name", L"StandardColors" },
	TSweepCase{ "TXPColorMap", TSweepParent::Tray, "Name", L"XPColors" },
	TSweepCase{ "TTwilightColorMap", TSweepParent::Tray, "Name", L"TwilightColors" },
	TSweepCase{ "TFlatLightColorMap", TSweepParent::Tray, "Name", L"FlatLightColors" },
	TSweepCase{ "TPopupActionBar", TSweepParent::Tray, "Name", L"PopupBar" },
	TSweepCase{ "TBalloonHint", TSweepParent::Tray, "Delay", L"300" },
	TSweepCase{ "TTaskbar", TSweepParent::Tray, "OverlayHint", L"Active", TSweepEdit::Text, true },
	TSweepCase{ "TTrayIcon", TSweepParent::Tray, "Hint", L"Status" },
	TSweepCase{ "THTMLBrowserHelpViewer", TSweepParent::Tray, "Name", L"HelpViewer" },
	TSweepCase{ "TAsyncProcess", TSweepParent::Tray, "Executable", L"tool.exe" },
	TSweepCase{ "THTMLHelpDatabase", TSweepParent::Tray, "KeywordPrefix", L"dcl" },
	TSweepCase{ "TPopupNotifier", TSweepParent::Tray, "Title", L"Notice" },
	TSweepCase{ "TApplicationEvents", TSweepParent::Tray, "Name", L"Events" },
	TSweepCase{ "TApplicationProperties", TSweepParent::Tray, "HintPause", L"600", TSweepEdit::Text, true },
	TSweepCase{ "TIdleTimer", TSweepParent::Tray, "Interval", L"2000" },
	TSweepCase{ "TTimer", TSweepParent::Tray, "Interval", L"250" },
	TSweepCase{ "TImageList", TSweepParent::Tray, "Name", L"Images" },
	TSweepCase{ "TScreenTipsManager", TSweepParent::Tray, "Footer", L"Press F1 for help" },
	TSweepCase{ "TScreenTipsPopup", TSweepParent::Tray, "Name", L"TipPopup" },
	TSweepCase{ "TPanel", TSweepParent::Root, "Caption", L"Details" },
	TSweepCase{ "TCoolBar", TSweepParent::Root, "Hint", L"Bands" },
	TSweepCase{ "TControlBar", TSweepParent::Root, "RowSize", L"30" },
	TSweepCase{ "TCategoryPanelGroup", TSweepParent::Root, "HeaderHeight", L"28" },
	TSweepCase{ "TButtonGroup", TSweepParent::Root, "Hint", L"Buttons" },
	TSweepCase{ "TCategoryButtons", TSweepParent::Root, "Hint", L"Categories" },
	TSweepCase{ "TAnimate", TSweepParent::Root, "Repetitions", L"3" },
	TSweepCase{ "TEdgeBrowser", TSweepParent::Root, "ZoomFactor", L"1.25" },
	TSweepCase{ "TWebBrowser", TSweepParent::Root, "Silent", L"true", Choice },
	TSweepCase{ "TOleContainer", TSweepParent::Root, "Hint", L"Document" },
	TSweepCase{ "TMediaPlayer", TSweepParent::Root, "Hint", L"Player" },
	TSweepCase{ "THeaderControl", TSweepParent::Root, "HotTrack", L"true", Choice },
	TSweepCase{ "TDrawGrid", TSweepParent::Root, "ColCount", L"6" },
	TSweepCase{ "TStringGrid", TSweepParent::Root, "RowCount", L"8" },
	TSweepCase{ "TValueListEditor", TSweepParent::Root, "Hint", L"Settings" },
	TSweepCase{ "TActivityIndicator", TSweepParent::Root, "FrameDelay", L"80" },
	TSweepCase{ "TToggleSwitch", TSweepParent::Root, "SwitchWidth", L"60" },
	TSweepCase{ "TSearchBox", TSweepParent::Root, "ButtonWidth", L"30" },
	TSweepCase{ "TSplitView", TSweepParent::Root, "OpenedWidth", L"220" },
	TSweepCase{ "TRelativePanel", TSweepParent::Root, "Hint", L"Relative" },
	TSweepCase{ "TGridPanel", TSweepParent::Root, "Hint", L"Grid" },
	TSweepCase{ "TFlowPanel", TSweepParent::Root, "Hint", L"Flow" },
	TSweepCase{ "TScrollBox", TSweepParent::Root, "Hint", L"Scroll" },
	TSweepCase{ "TButton", TSweepParent::Root, "Caption", L"Apply" },
	TSweepCase{ "TCheckBox", TSweepParent::Root, "Caption", L"Enabled" },
	TSweepCase{ "TBitBtn", TSweepParent::Root, "Spacing", L"6" },
	TSweepCase{ "TSpeedButton", TSweepParent::Root, "GroupIndex", L"2" },
	TSweepCase{ "TToggleBox", TSweepParent::Root, "Caption", L"Bold" },
	TSweepCase{ "TRadioButton", TSweepParent::Root, "Caption", L"First" },
	TSweepCase{ "TGroupBox", TSweepParent::Root, "Caption", L"Options" },
	TSweepCase{ "TMaskEdit", TSweepParent::Root, "EditMask", L"00-00" },
	TSweepCase{ "TLinkLabel", TSweepParent::Root, "Caption", L"<a>Documentation</a>" },
	TSweepCase{ "TRichEdit", TSweepParent::Root, "MaxLength", L"500" },
	TSweepCase{ "TColorBox", TSweepParent::Root, "Hint", L"Color" },
	TSweepCase{ "TColorListBox", TSweepParent::Root, "Hint", L"Colors" },
	TSweepCase{ "TComboBoxEx", TSweepParent::Root, "Hint", L"Pictures" },
	TSweepCase{ "TIPAddress", TSweepParent::Root, "Address", L"192.0.2.1" },
	TSweepCase{ "THotKey", TSweepParent::Root, "HotKey", L"Ctrl+K" },
	TSweepCase{ "TLabeledEdit", TSweepParent::Root, "LabelCaption", L"Name" },
	TSweepCase{ "TButtonedEdit", TSweepParent::Root, "RightButtonCaption", L"Find" },
	TSweepCase{ "TPathEdit", TSweepParent::Root, "DialogTitle", L"Choose a folder" },
	TSweepCase{ "TNumericUpDown", TSweepParent::Root, "Value", L"12" },
	TSweepCase{ "TDomainUpDown", TSweepParent::Root, "Hint", L"Direction" },
	TSweepCase{ "TCheckGroup", TSweepParent::Root, "Columns", L"2" },
	TSweepCase{ "TRadioGroup", TSweepParent::Root, "Columns", L"2" },
	TSweepCase{ "TTrackBar", TSweepParent::Root, "Position", L"4" },
	TSweepCase{ "TProgressBar", TSweepParent::Root, "Position", L"30" },
	TSweepCase{ "TUpDown", TSweepParent::Root, "Position", L"5" },
	TSweepCase{ "TDateTimePicker", TSweepParent::Root, "Hint", L"Date" },
	TSweepCase{ "TMonthCalendar", TSweepParent::Root, "Hint", L"Calendar" },
	TSweepCase{ "TScrollBar", TSweepParent::Root, "Position", L"10" },
	TSweepCase{ "TPageScroller", TSweepParent::Root, "ButtonSize", L"16" },
	TSweepCase{ "TPaintBox", TSweepParent::Root, "Hint", L"Canvas" },
	TSweepCase{ "TBevel", TSweepParent::Root, "Hint", L"Divider" },
	TSweepCase{ "TShape", TSweepParent::Root, "Hint", L"Marker" },
	TSweepCase{ "TImage", TSweepParent::Root, "Stretch", L"true", Choice },
	TSweepCase{ "TLabel", TSweepParent::Root, "Caption", L"Title" },
	TSweepCase{ "TTextEdit", TSweepParent::Root, "MaxLength", L"40" },
	TSweepCase{ "TComboBox", TSweepParent::Root, "DropDownCount", L"12" },
	TSweepCase{ "TListBox", TSweepParent::Root, "Hint", L"Choices" },
	TSweepCase{ "TCheckListBox", TSweepParent::Root, "AllowGrayed", L"true", Choice },
	TSweepCase{ "TActionToolBar", TSweepParent::Root, "Hint", L"Tools" },
	// A visible action main menu bar would claim the form menu the ribbon needs.
	TSweepCase{ "TActionMainMenuBar", TSweepParent::Root, "Visible", L"false", Choice },
	TSweepCase{ "TToolBar", TSweepParent::Root, "ShowCaptions", L"true", Choice },
	TSweepCase{ "TStatusBar", TSweepParent::Root, "Hint", L"Status" },
	TSweepCase{ "TTabControl", TSweepParent::Root, "Multiline", L"true", Choice },
	TSweepCase{ "TTabSet", TSweepParent::Root, "SoftTop", L"true", Choice },
	TSweepCase{ "TDockTabSet", TSweepParent::Root, "Hint", L"Docked" },
	TSweepCase{ "TPageControl", TSweepParent::Root, "Hint", L"Pages" },
	TSweepCase{ "TNotebook", TSweepParent::Root, "Hint", L"Notebook" },
	TSweepCase{ "TCardPanel", TSweepParent::Root, "Loop", L"false", Choice },
	TSweepCase{ "TStackPanel", TSweepParent::Root, "Spacing", L"4" },
	TSweepCase{ "TOutline", TSweepParent::Root, "Hint", L"Outline" },
	TSweepCase{ "THeader", TSweepParent::Root, "Hint", L"Sections" },
	TSweepCase{ "TTabbedNotebook", TSweepParent::Root, "TabsPerRow", L"4" },
	TSweepCase{ "TFileListBox", TSweepParent::Root, "Mask", L"*.txt" },
	TSweepCase{ "TDirectoryListBox", TSweepParent::Root, "Hint", L"Folders" },
	TSweepCase{ "TDriveComboBox", TSweepParent::Root, "Hint", L"Drives" },
	TSweepCase{ "TFilterComboBox", TSweepParent::Root, "Filter", L"Text files (*.txt)|*.txt" },
	TSweepCase{ "TTrendGraph", TSweepParent::Root, "GridRows", L"3" },
	TSweepCase{ "TSpinButton", TSweepParent::Root, "Hint", L"Spin" },
	TSweepCase{ "TCalendar", TSweepParent::Root, "ReadOnly", L"true", Choice },
	TSweepCase{ "TColorGrid", TSweepParent::Root, "ForegroundIndex", L"3" },
	TSweepCase{ "TDirectoryOutline", TSweepParent::Root, "Hint", L"Tree" },
	TSweepCase{ "TCalendarView", TSweepParent::Root, "MinYear", L"1990" },
	TSweepCase{ "TDatePicker", TSweepParent::Root, "MinYear", L"1990" },
	TSweepCase{ "TCalendarPicker", TSweepParent::Root, "Hint", L"Pick a date" },
	TSweepCase{ "TTimePicker", TSweepParent::Root, "MinuteIncrement", L"5" },
	TSweepCase{ "TNumberBox", TSweepParent::Root, "SmallStep", L"2" },
	TSweepCase{ "TSplitContainer", TSweepParent::Root, "SplitterWidth", L"7" },
	TSweepCase{ "TSplitter", TSweepParent::Root, "Hint", L"Resize" },
	TSweepCase{ "TTreeView", TSweepParent::Root, "ReadOnly", L"true", Choice },
	TSweepCase{ "TListView", TSweepParent::Root, "Hint", L"Items" },
	TSweepCase{ "TGestureListView", TSweepParent::Root, "Hint", L"Gestures" },
	TSweepCase{ "TGestureRecorder", TSweepParent::Root, "Hint", L"Record" },
	TSweepCase{ "TGesturePreview", TSweepParent::Root, "Hint", L"Preview" },
	TSweepCase{ "TTouchKeyboard", TSweepParent::Root, "RepeatDelay", L"450" },
	TSweepCase{ "TPropertyGrid", TSweepParent::Root, "Divider", L"90" },
	TSweepCase{ "TRibbon", TSweepParent::Root, "UseCustomFrame", L"false", Choice, true },
	TSweepCase{ "TCategoryPanel", TSweepParent::CategoryGroup, "Caption", L"General" },
	TSweepCase{ "TRibbonApplicationMenuBar", TSweepParent::Ribbon, "Hint", L"File", TSweepEdit::Text, true },
	TSweepCase{ "TRibbonQuickAccessToolbar", TSweepParent::Ribbon, "Hint", L"Quick", TSweepEdit::Text, true },
	TSweepCase{ "TRibbonGroup", TSweepParent::RibbonPage, "KeyTip", L"G" },
	TSweepCase{ "TRibbonComboBox", TSweepParent::RibbonGroup, "Hint", L"Zoom" },
	TSweepCase{ "TRibbonSpinEdit", TSweepParent::RibbonGroup, "Hint", L"Size" },
	TSweepCase{ "TCheckComboBox", TSweepParent::Root, "DropDownWidth", L"250" },
	TSweepCase{ "TLookupComboBox", TSweepParent::Root, "KeyValue", L"Key1" },
	TSweepCase{ "TPopupMemoEdit", TSweepParent::Root, "Text", L"Memo" },
	TSweepCase{ "TDataGrid", TSweepParent::Root, "DefaultRowHeight", L"28" },
	// The frame instance is placed last because its size comes from the frame file.
	TSweepCase{ "TFrame", TSweepParent::Root, "Hint", L"Address" },
};

// Containers that later cases place into stay on the base form; every other
// class returns to the base form by undo after its step.
bool SweepContainer(std::string_view Class)
{
	return Class == "TCategoryPanelGroup" || Class == "TRibbon" || Class == "TRibbonGroup";
}
// Owners whose child items the sweep adds through the owner's collection editor
// or command, so that copy, paste and undo carry them.
enum class TSweepItems
{
	None,
	Action,
	Item,
	Page,
	TreeNodes,
	Bands,
	Buttons,
	Categories
};
constexpr std::array<std::pair<std::string_view, TSweepItems>, 19> SweepItemSteps{ {
	{ "TActionList", TSweepItems::Action },
	{ "TMainMenu", TSweepItems::Item },
	{ "TContextMenu", TSweepItems::Item },
	{ "TActionManager", TSweepItems::Item },
	{ "TGestureManager", TSweepItems::Item },
	{ "TScreenTipsManager", TSweepItems::Item },
	{ "TToolBar", TSweepItems::Item },
	{ "TRibbonApplicationMenuBar", TSweepItems::Item },
	{ "TRibbonQuickAccessToolbar", TSweepItems::Item },
	{ "TRibbonGroup", TSweepItems::Item },
	{ "TPageControl", TSweepItems::Page },
	{ "TNotebook", TSweepItems::Page },
	{ "TCardPanel", TSweepItems::Page },
	{ "TTabbedNotebook", TSweepItems::Page },
	{ "TRibbon", TSweepItems::Page },
	{ "TTreeView", TSweepItems::TreeNodes },
	{ "TCoolBar", TSweepItems::Bands },
	{ "TButtonGroup", TSweepItems::Buttons },
	{ "TCategoryButtons", TSweepItems::Categories },
} };

TSweepItems SweepItemsOf(std::string_view Class)
{
	for (const auto& [Owner, Items] : SweepItemSteps)
	{
		if (Owner == Class)
			return Items;
	}
	return TSweepItems::None;
}

int Align4(int Value)
{
	return (Value + 3) / 4 * 4;
}

// Free positions on the form for the classes placed on the root, derived from
// their default sizes. Aligned classes move to their form edge, so the free area
// starts after the edges they occupy.
struct TSweepLayout
{
	std::map<std::string, TLogicalPoint> Slots;
	// A slot no kept container occupies, where every class placed and removed
	// again during its sweep step goes.
	TLogicalPoint Free;
	int ClientWidth = 0;
	int ClientHeight = 0;
};

TSweepLayout SweepLayout(const TDesignerComponentCatalog& Catalog)
{
	constexpr int Gap = 8;
	constexpr int ShelfWidth = 1600;
	int Top = 0;
	int Left = 0;
	int Bottom = 0;
	std::vector<std::pair<const TSweepCase*, TLogicalSize>> Sizes;
	for (const auto& Case : SweepCases)
	{
		if (Case.Parent != TSweepParent::Root)
			continue;
		const auto& Type = *Catalog.Find(Case.Class).Type;
		const auto& Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(*Type.FindDefault("Geometry")));
		const TLogicalSize Size{ Geometry.Width.value_or(24), Geometry.Height.value_or(24) };
		const auto* AlignDefault = Type.FindDefault("Align");
		const auto Align = AlignDefault ? std::get<std::int64_t>(*AlignDefault) : 0;
		if (Align == 1)
			Top += Size.Height;
		if (Align == 2)
			Bottom += Size.Height;
		if (Align == 3)
			Left += Size.Width;
		Sizes.emplace_back(&Case, Size);
	}
	TSweepLayout Layout;
	const int StartX = Align4(Left + Gap * 2);
	const int StartY = Align4(Top + Gap * 2);
	int X = StartX;
	int Y = StartY;
	int RowHeight = 0;
	for (const auto& [Case, Size] : Sizes)
	{
		if (X > StartX && X + Size.Width > StartX + ShelfWidth)
		{
			X = StartX;
			Y = Align4(Y + RowHeight + Gap);
			RowHeight = 0;
		}
		Layout.Slots.emplace(Case->Class, TLogicalPoint{ X, Y });
		X = Align4(X + Size.Width + Gap);
		RowHeight = std::max(RowHeight, Size.Height);
	}
	const auto Free = std::ranges::find_if(Sizes,
		[](const auto& Entry)
		{
			return !SweepContainer(Entry.first->Class);
		});
	Layout.Free = Layout.Slots.at(Free->first->Class);
	Layout.ClientWidth = StartX + ShelfWidth + Gap * 2;
	Layout.ClientHeight = Align4(Y + RowHeight + Bottom + Gap * 2);
	return Layout;
}

// Scrolls the design view so that a point inside a container lies in view, then
// clicks it with the armed toolbox class.
void SweepClick(TFixture& F, std::string_view ContainerId, TLogicalPoint Local)
{
	auto& Preview = Access::Preview(*F.Shell);
	auto& Root = *Preview.GetReference<TWinControl>(F.Root()).Get();
	auto& Container = *Preview.GetReference<TWinControl>(ContainerId).Get();
	const POINT Target = NativePoint(Container, Local);
	POINT InRootPixels = Target;
	MapWindowPoints(Container.GetHandle(), Root.GetHandle(), &InRootPixels, 1);
	const auto InRoot = PixelsToLogical(TPixelPoint{ InRootPixels.x, InRootPixels.y }, *Root.GetWindowDpi());
	const TLogicalPoint Origin{ 32 - InRoot.X, 32 - InRoot.Y };
	if (Access::Canvas(*F.Shell).GetViewOrigin() != Origin)
		Access::Origin(*F.Shell, Origin);
	F.Pointer(ContainerId, Target.x, Target.y);
	Access::Settle(*F.Shell);
}

std::string ChildOfClass(const TFormDocument& Document, std::string_view Parent, std::string_view Class)
{
	for (const auto& N : Document.GetData().Nodes)
	{
		if (N.Class == Class && N.Parent.Id == Parent)
			return N.Id;
	}
	throw std::logic_error("Missing sweep container: " + std::string(Class));
}

std::string SweepFileBytes(const Fs::path& Path)
{
	std::ifstream File(Path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(File), {});
}

// A swept file must equal its checked-in counterpart; the produced file stays in
// the work folder to replace the checked-in one after an intended change.
void SweepGolden(const Fs::path& Produced)
{
	const auto Golden = Fs::path(DCL_CATALOG_SOURCE) / Produced.filename();
	const bool Same = SweepFileBytes(Produced) == SweepFileBytes(Golden);
	if (!Same)
		std::printf("CATALOG_GOLDEN_DIFFERS produced=%ls golden=%ls\n", Produced.c_str(), Golden.c_str());
	CHECK(Same);
}

// Classes are swept in toolbox catalog order, after the containers they need.
int SweepRank(const TSweepCase& Case)
{
	if (Case.Parent == TSweepParent::RibbonGroup)
		return 3;
	if (Case.Parent != TSweepParent::Root && Case.Parent != TSweepParent::Tray)
		return 2;
	if (SweepContainer(Case.Class))
		return 1;
	return 0;
}

std::vector<const TSweepCase*> SweepOrder(const TDesignerComponentCatalog& Catalog)
{
	std::vector<const TSweepCase*> Order;
	for (std::size_t I = 0; I < Catalog.GetCount(); ++I)
	{
		const auto& Entry = Catalog.GetEntry(I);
		if (!Entry.IsPlaceable())
			continue;
		const auto Name = Entry.Type->GetName();
		const auto Case = std::ranges::find_if(SweepCases,
			[&](const TSweepCase& Candidate)
			{
				return Name == Candidate.Class;
			});
		if (Case == SweepCases.end())
		{
			std::printf("CATALOG_SWEEP_MISSING class=%s\n", std::string(Name).c_str());
			CHECK(false);
			continue;
		}
		Order.push_back(&*Case);
	}
	// Every table row names a placeable catalog class.
	CHECK(Order.size() == SweepCases.size());
	std::ranges::stable_sort(Order, {},
		[](const TSweepCase* Case)
		{
			return SweepRank(*Case);
		});
	return Order;
}

// The value an inspector edit produced, applied again when the catalog form is built.
struct TSweepValue
{
	std::optional<std::string> Name;
	std::vector<TFormProperty> Patch;
};

// Adds one child item to an owner through its collection editor or command.
void SweepItems(TFixture& F, TSweepItems Items)
{
	switch (Items)
	{
		case TSweepItems::None:
			break;
		case TSweepItems::Action:
			F.Click(K::AddAction);
			break;
		case TSweepItems::Item:
			F.Click(K::AddItem);
			break;
		case TSweepItems::Page:
			F.Click(K::AddPage);
			break;
		case TSweepItems::TreeNodes:
			TreeEdit(F,
				[](TTreeItemsEditor& E)
				{
					TreeTool(E, 0);
					TreeButton(E, "TreeOK");
				});
			break;
		case TSweepItems::Bands:
			EditCheckedItems(F, "Bands",
				[](TForm& Dialog)
				{
					CheckedEditorButton(Dialog, "Add");
					CheckedEditorButton(Dialog, "OK");
				});
			break;
		case TSweepItems::Buttons:
			EditCheckedItems(F, "Items",
				[](TForm& Dialog)
				{
					CheckedEditorButton(Dialog, "AddItem");
					CheckedEditorButton(Dialog, "OK");
				});
			break;
		case TSweepItems::Categories:
			EditCheckedItems(F, "Categories",
				[](TForm& Dialog)
				{
					CheckedEditorButton(Dialog, "AddCategory");
					CheckedEditorButton(Dialog, "AddItem");
					CheckedEditorButton(Dialog, "OK");
				});
			break;
	}
	Access::Settle(*F.Shell);
}

Fs::path CatalogCapture;

void CaptureStockControl(TFixture& F, const TSweepCase& Case, const std::string& Id)
{
	HWND Window{};
	RECT Crop{};
	bool Cropped = Case.Parent == TSweepParent::Tray;
	if (Case.Parent == TSweepParent::Tray)
	{
		auto& Tray = F.Control<TListView>("ComponentTray");
		Window = Tray.GetHandle();
		const auto Item = Tray.GetItemRect(Id).value();
		Crop = { Item.Left, Item.Top, Item.Left + Item.Width, Item.Top + Item.Height };
	}
	else
	{
		auto& C = *Access::Preview(*F.Shell).GetReference<TControl>(Id).Get();
		if (auto* Peer = dynamic_cast<TWinControl*>(&C))
			Window = Peer->GetHandle();
		else
		{
			Window = C.GetParent()->GetHandle();
			const auto Item = C.GetNativeBounds().value();
			Crop = { Item.Left, Item.Top, Item.Left + Item.Width, Item.Top + Item.Height };
			Cropped = true;
		}
	}
	if (!Window)
		throw std::runtime_error(std::string("No capture window for ") + Case.Class);
	RECT Bounds{};
	GetWindowRect(Window, &Bounds);
	TImageBitmap Image(std::max<LONG>(1, Bounds.right - Bounds.left), std::max<LONG>(1, Bounds.bottom - Bounds.top));
	const RECT Area{ 0, 0, Image.Width, Image.Height };
	FillRect(Image.Dc, &Area, SystemColorBrush(COLOR_BTNFACE));
	SendMessageW(Window, WM_PRINT, reinterpret_cast<WPARAM>(Image.Dc), PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
	GdiFlush();
	if (Cropped)
	{
		TImageBitmap Result(std::max<LONG>(1, Crop.right - Crop.left), std::max<LONG>(1, Crop.bottom - Crop.top));
		BitBlt(Result.Dc, 0, 0, Result.Width, Result.Height, Image.Dc, Crop.left, Crop.top, SRCCOPY);
		Result.Save(CatalogCapture / (std::string(Case.Class) + ".bmp"));
	}
	else
		Image.Save(CatalogCapture / (std::string(Case.Class) + ".bmp"));
}

TSweepValue SweepClass(TFixture& F, const TSweepCase& Case, const TSweepLayout& Layout, std::map<std::string, std::string>& Placed)
{
	const auto Expect = [&](bool Value, const char* Step)
	{
		if (!Value)
			std::printf("CATALOG_SWEEP_FAILURE class=%s step=%s status=%ls\n", Case.Class, Step, F.Status().c_str());
		CHECK(Value);
	};
	const auto Base = F.Snapshot();
	const auto& Document = Base.GetDocument();
	const auto BaseUndo = F.Session().GetUndoCount();
	DesignerToolboxInput(*F.Shell, Case.Class);
	switch (Case.Parent)
	{
		case TSweepParent::Tray:
			SweepClick(F, F.Root(), Layout.Free);
			break;
		case TSweepParent::Root:
			SweepClick(F, F.Root(), SweepContainer(Case.Class) ? Layout.Slots.at(Case.Class) : Layout.Free);
			break;
		case TSweepParent::CategoryGroup:
			SweepClick(F, Placed.at("TCategoryPanelGroup"), { 8, 8 });
			break;
		case TSweepParent::Ribbon:
		{
			const auto Ribbon = Placed.at("TRibbon");
			auto& Control = *Access::Preview(*F.Shell).GetReference<TWinControl>(Ribbon).Get();
			RECT Client{};
			GetClientRect(Control.GetHandle(), &Client);
			const auto Width = PixelsToLogical(TPixelPoint{ Client.right, 0 }, *Control.GetWindowDpi()).X;
			SweepClick(F, Ribbon, { Width - 24, 8 });
			break;
		}
		case TSweepParent::RibbonPage:
			SweepClick(F, ChildOfClass(Document, Placed.at("TRibbon"), "TRibbonPage"), { 8, 8 });
			break;
		case TSweepParent::RibbonGroup:
			SweepClick(F, Placed.at("TRibbonGroup"), { 8, 8 });
			break;
	}
	const auto Id = Access::Selected(*F.Shell);
	const auto PlacedSnapshot = F.Snapshot();
	const bool Inserted = PlacedSnapshot.GetDocument() != Document && Node(PlacedSnapshot.GetDocument(), Id).Class == Case.Class;
	Expect(Inserted, "place");
	if (!Inserted)
		throw TScenarioFailure{};
	Placed.insert_or_assign(Case.Class, Id);
	if (std::string_view(Case.Class) == "TSplitContainer")
	{
		const auto& Panels = Node(PlacedSnapshot.GetDocument(), Id).Components;
		Expect(Panels.size() == 2, "created panels");
		Access::Place(*F.Shell, "TButton", Id, { 100, 8 });
		const auto WithChild = F.Snapshot();
		const auto& Child = Node(WithChild.GetDocument(), Access::Selected(*F.Shell));
		Expect(Child.Class == "TButton" && Child.Parent.Id == Panels.at(1), "place inside second panel");
		F.Click(K::Undo);
		F.Select(Id);
	}
	if (Case.Edit == TSweepEdit::Choice)
	{
		CustomChoose(F, Case.Property, Case.Value);
	}
	else
	{
		F.Type(Case.Property, Case.Value);
		F.Commit();
		Access::Settle(*F.Shell);
	}
	if (std::string_view(Case.Class) == "TPathEdit")
	{
		CustomChoose(F, "PathKind", L"1");
		CustomChoose(F, "AutoCompleteMode", L"3");
		const auto Snapshot = F.Snapshot();
		const auto& Path = Node(Snapshot.GetDocument(), Id);
		Expect(std::get<std::int64_t>(Value(Path, "PathKind")) == 1 && std::get<std::int64_t>(Value(Path, "AutoCompleteMode")) == 3, "path options");
	}
	if (std::string_view(Case.Class) == "TTaskbar")
	{
		Expect(F.Row("OverlayIcon").Editor == TPropertyEditorKind::Dialog, "taskbar icon editor");
		F.Type("ProgressMaxValue", L"100");
		F.Commit();
		Access::Settle(*F.Shell);
		F.Type("ProgressValue", L"45");
		F.Commit();
		Access::Settle(*F.Shell);
		CustomChoose(F, "ProgressState", L"4");
		const auto Snapshot = F.Snapshot();
		const auto& Bar = Node(Snapshot.GetDocument(), Id);
		Expect(std::get<std::int64_t>(Value(Bar, "ProgressMaxValue")) == 100 && std::get<std::int64_t>(Value(Bar, "ProgressValue")) == 45 &&
				std::get<std::int64_t>(Value(Bar, "ProgressState")) == 4,
			"taskbar progress");
	}
	if (std::string_view(Case.Class) == "TListView")
	{
		Expect(F.Row("Items").Editor == TPropertyEditorKind::Dialog, "list items editor");
		auto Edit = F.Session().BeginEdit("Define list items");
		TFormListItem Item{ "paused", "Unavailable" };
		Item.Enabled = false;
		Edit.SetProperties(Id, std::array{ TFormProperty("Items", TFormListItemCollection(std::array{ Item })) });
		F.Session().Commit(std::move(Edit));
		Access::Settle(*F.Shell);
	}
	if (std::string_view(Case.Class) == "TDataGrid")
	{
		Expect(F.Row("Columns").Editor == TPropertyEditorKind::Dialog, "columns editor");
		auto Definitions = std::array{ TDataGridColumn{ L"Name", 160, 24, THeaderAlignment::Left, true, true },
			TDataGridColumn{ L"Amount", 100, 48, THeaderAlignment::Left, true, false, 7, TDataGridColumnKind::Currency, L"C2" } };
		Definitions[1].AllowFilter = false;
		Definitions[1].Hint = L"Price|Ticket price including tax";
		const TDataGridColumns Columns(Definitions);
		auto Edit = F.Session().BeginEdit("Define columns");
		const TStringList Records(std::array<std::wstring_view, 4>{ L"Ticket", L"9.5000", L"Pass", L"12.0000" });
		Edit.SetProperties(Id,
			std::array{ TFormProperty("AllowFiltering", true), TFormProperty("Columns", Columns),
				TFormProperty("HeaderHintWidth", std::int64_t{ 200 }), TFormProperty("LockFrozenColumns", true),
				TFormProperty("Rows", TFormStringList(std::array<std::string_view, 4>{ "Ticket", "9.5000", "Pass", "12.0000" })) });
		F.Session().Commit(std::move(Edit));
		Access::Settle(*F.Shell);
		Expect(std::get<TDataGridColumns>(F.Row("Columns").DialogValue) == Columns, "column records");
		Expect(F.Row("Rows").Editor == TPropertyEditorKind::Dialog, "rows editor");
		const auto Rows = std::get<TGridCellsEditValue>(F.Row("Rows").DialogValue);
		Expect(Rows.Cells == Records && Rows.Columns == 2 && Rows.Rows == 2 && Rows.Headers.GetCount() == 2, "stored rows");
	}
	if (!CatalogCapture.empty())
		CaptureStockControl(F, Case, Id);
	const auto Edited = F.Snapshot();
	const auto EditedUndo = F.Session().GetUndoCount();
	Expect(Edited.GetDocument() != PlacedSnapshot.GetDocument(), "inspector edit");
	const auto& EditedNode = Node(Edited.GetDocument(), Id);
	TSweepValue Value;
	if (std::string_view(Case.Property) == "Name")
	{
		Value.Name = EditedNode.Name;
	}
	else
	{
		const auto Edit = std::ranges::find_if(EditedNode.Properties,
			[&](const TFormProperty& Property)
			{
				return Property.Name == Case.Property;
			});
		Expect(Edit != EditedNode.Properties.end(), "edited value");
		if (Edit != EditedNode.Properties.end())
			Value.Patch.push_back(*Edit);
		if (std::string_view(Case.Class) == "TPathEdit")
		{
			for (const auto* Name : { "PathKind", "AutoCompleteMode" })
				Value.Patch.push_back(*std::ranges::find(EditedNode.Properties, Name, &TFormProperty::Name));
		}
		if (std::string_view(Case.Class) == "TTaskbar")
			for (const auto* Name : { "ProgressMaxValue", "ProgressValue", "ProgressState" })
				Value.Patch.push_back(*std::ranges::find(EditedNode.Properties, Name, &TFormProperty::Name));
		if (std::string_view(Case.Class) == "TListView")
			Value.Patch.push_back(*std::ranges::find(EditedNode.Properties, "Items", &TFormProperty::Name));
		if (std::string_view(Case.Class) == "TDataGrid")
		{
			Value.Patch.emplace_back("AllowFiltering", true);
			Value.Patch.emplace_back("Columns", std::get<TDataGridColumns>(F.Row("Columns").DialogValue));
			for (const auto* Name : { "HeaderHintWidth", "LockFrozenColumns", "Rows" })
				Value.Patch.push_back(*std::ranges::find(EditedNode.Properties, Name, &TFormProperty::Name));
		}
	}
	if (CatalogCapture.empty())
	{
		const auto Items = SweepItemsOf(Case.Class);
		if (Items != TSweepItems::None)
		{
			SweepItems(F, Items);
			Expect(F.Session().GetUndoCount() == EditedUndo + 1, "add child item");
			F.Select(Id);
		}
		const auto Owner = F.Snapshot();
		F.Click(K::Copy);
		Expect(F.Status() == L"Components copied.", "copy");
		const auto& Parent = EditedNode.Parent.Id;
		F.Select(Parent ? *Parent : F.Root());
		F.Click(K::Paste);
		const auto Pasted = F.Snapshot();
		if (Case.SingleInstance)
		{
			Expect(Pasted.GetDocument() == Owner.GetDocument(), "refused paste");
		}
		else
		{
			const auto Copy = Access::Selected(*F.Shell);
			const bool Added = Pasted.GetDocument().GetData().Nodes.size() > Owner.GetDocument().GetData().Nodes.size();
			Expect(Added && Copy != Id && Node(Pasted.GetDocument(), Copy).Class == Case.Class, "paste");
			Expect(Node(Pasted.GetDocument(), Copy).Components.size() == Node(Owner.GetDocument(), Id).Components.size(), "pasted items");
			F.Click(K::Undo);
			Expect(F.Snapshot().GetDocument() == Owner.GetDocument(), "undo paste");
			F.Click(K::Redo);
			Expect(F.Snapshot().GetDocument() == Pasted.GetDocument(), "redo paste");
		}
	}
	// Containers that later classes need stay with their edit; everything
	// else returns to the base form.
	const bool Keep = SweepContainer(Case.Class);
	Access::CommandWork(*F.Shell,
		[&]
		{
			while (F.Session().GetUndoCount() > (Keep ? EditedUndo : BaseUndo))
				F.Session().Undo();
		});
	Access::Settle(*F.Shell);
	Expect(F.Snapshot().GetDocument() == (Keep ? Edited.GetDocument() : Document), "undo to base");
	return Value;
}

// Places one container level and applies the swept inspector edits of its
// classes in one edit, so that later levels see the edited state.
void SweepBuildRank(TFixture& F, std::span<const TSweepCase* const> Order, const std::map<std::string, TSweepValue>& Values,
	const TSweepLayout& Layout, int Rank, std::map<std::string, std::string>& Placed)
{
	std::vector<std::pair<const TSweepCase*, std::string>> Ids;
	for (const auto* Case : Order)
	{
		if (SweepRank(*Case) != Rank)
			continue;
		std::string Container = F.Root();
		TLogicalPoint Position{ 8, 8 };
		switch (Case->Parent)
		{
			case TSweepParent::Tray:
				break;
			case TSweepParent::Root:
				Position = Layout.Slots.at(Case->Class);
				break;
			case TSweepParent::CategoryGroup:
				Container = Placed.at("TCategoryPanelGroup");
				break;
			case TSweepParent::Ribbon:
				Container = Placed.at("TRibbon");
				break;
			case TSweepParent::RibbonPage:
				Container = ChildOfClass(F.Snapshot().GetDocument(), Placed.at("TRibbon"), "TRibbonPage");
				break;
			case TSweepParent::RibbonGroup:
				Container = Placed.at("TRibbonGroup");
				break;
		}
		Access::Place(*F.Shell, Case->Class, Container, Position);
		const auto Id = std::string(F.Session().GetSelection().back());
		CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Case->Class);
		Placed.emplace(Case->Class, Id);
		Ids.push_back({ Case, Id });
	}
	auto Edit = F.Session().BeginEdit("Apply swept edits");
	for (const auto& [Case, Id] : Ids)
	{
		const auto& Value = Values.at(Case->Class);
		if (Value.Name)
			Edit.Rename(Id, *Value.Name);
		else
			Edit.SetProperties(Id, Value.Patch);
	}
	F.Session().Commit(std::move(Edit));
}

// Builds the catalog form with one designer command per group of container
// levels: each class goes through the toolbox insertion and receives the value
// its swept inspector edit produced. Classes inside containers wait until their
// container is realized. The action main menu bar is hidden before the ribbon
// arrives.
void SweepBuild(TFixture& F, std::span<const TSweepCase* const> Order, const std::map<std::string, TSweepValue>& Values, const TSweepLayout& Layout)
{
	std::map<std::string, std::string> Placed;
	for (const auto Ranks : { std::array{ 0, 1 }, std::array{ 2, 2 }, std::array{ 3, 3 } })
	{
		Access::CommandWork(*F.Shell,
			[&]
			{
				for (int Rank = Ranks[0]; Rank <= Ranks[1]; ++Rank)
					SweepBuildRank(F, Order, Values, Layout, Rank, Placed);
			});
		Access::Settle(*F.Shell);
	}
	CHECK(Placed.size() == Order.size());
}

void DesignerCatalogSweep()
{
	TFixture F;
	const auto Order = SweepOrder(Access::Catalog(*F.Shell));
	if (!CatalogCapture.empty())
	{
		const auto CaptureMode = F.App.GetColorMode();
		F.Click(CaptureMode == TColorMode::Dark ? K::ColorLight : K::ColorDark);
		F.Click(CaptureMode == TColorMode::Dark ? K::ColorDark : K::ColorLight);
		CHECK(F.App.GetColorMode() == CaptureMode);
	}
	const auto Folder = Directory / L"catalog";
	Fs::create_directories(Folder);
	const auto FrameFile = Folder / L"CatalogFrame.dclForm";
	const auto FormFile = Folder / L"Catalog.dclForm";
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::NewFrame);
	DesignerToolboxInput(*F.Shell, "TButton");
	SweepClick(F, F.Root(), { 12, 12 });
	F.Type("Caption", L"Street");
	F.Commit();
	if (!CatalogCapture.empty())
	{
		ShowWindow(F.Shell->GetHandle(), SW_SHOWNOACTIVATE);
		const auto Window = F.Shell->GetHandle();
		PaintPendingScene(Window);
		RECT Bounds{};
		WindowCaptureRequire(GetWindowRect(Window, &Bounds), "Whole designer bounds");
		TImageBitmap Image(Bounds.right - Bounds.left, Bounds.bottom - Bounds.top);
		WindowCaptureRequire(PrintWindow(Window, Image.Dc, PW_RENDERFULLCONTENT), "Whole designer capture");
		GdiFlush();
		Image.Save(CatalogCapture.parent_path() / (CatalogCapture.filename().wstring() + L"-designer.bmp"));
		ShowWindow(F.Shell->GetHandle(), SW_HIDE);
	}
	F.Path(FrameFile);
	F.Click(K::SaveAs);
	Access::FramePathDecision(*F.Shell,
		[FrameFile]
		{
			return std::optional<Fs::path>(FrameFile);
		});
	const auto Layout = SweepLayout(Access::Catalog(*F.Shell));
	// The form is saved before frames are placed so that the frame path is
	// stored relative to it.
	const auto StartForm = [&]
	{
		F.Decide(TQuestionResult::DontSave);
		F.Click(K::New);
		F.Path(FormFile);
		F.Click(K::SaveAs);
		F.Select(F.Root());
		F.Type("Name", L"Catalog");
		F.Commit();
		F.Type("Geometry.clientWidth", std::to_wstring(Layout.ClientWidth));
		F.Commit();
		F.Type("Geometry.clientHeight", std::to_wstring(Layout.ClientHeight));
		F.Commit();
		Access::Settle(*F.Shell);
	};
	StartForm();
	std::map<std::string, std::string> Placed;
	std::map<std::string, TSweepValue> Values;
	for (const auto* Case : Order)
		Values.emplace(Case->Class, SweepClass(F, *Case, Layout, Placed));
	if (!CatalogCapture.empty())
		return;
	StartForm();
	SweepBuild(F, Order, Values, Layout);
	Access::FramePathDecision(*F.Shell, {});
	F.Click(K::Save);
	const auto Saved = F.Snapshot();
	const auto Bytes = SweepFileBytes(FormFile);
	F.Click(K::New);
	Open(F, FormFile);
	CHECK(SameFile(F.Snapshot().GetDocument(), Saved.GetDocument(), Access::Catalog(*F.Shell).GetFormCatalog()));
	const auto Reopened = Folder / L"Reopened.dclForm";
	F.Path(Reopened);
	F.Click(K::SaveAs);
	CHECK(SweepFileBytes(Reopened) == Bytes);
	SweepGolden(FormFile);
	SweepGolden(FrameFile);
	CHECK(!F.App.GetLastException());
}
