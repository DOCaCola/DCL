#pragma once
#include <dcl/forms.hpp>

namespace Dcl
{
	class TComboBox;
	class TListBox;
	class TImageList;
	class TMenuItem;
	class TRadioGroup;
	class TTextEdit;
	class TToolBarButton;
	class TStatusBar;

	class TAction;
	class TActionMainMenuBar;
	class TAnimate;
	class TBitBtn;
	class TCalendar;
	class TCalendarView;
	class TCheckComboBox;
	class TCheckGroup;
	class TCheckListBox;
	class TComboBoxEx;
	class TControl;
	class TCustomCalendarControl;
	class TCustomColorList;
	class TCustomTabs;
	class TDatePicker;
	class TDateTimePicker;
	class TDdeClientConv;
	class TDomainUpDown;
	class TDataGrid;
	class TDrawGrid;
	class TFileDialog;
	class THeader;
	class TIPAddress;
	class TImage;
	class TListView;
	class TMaskEdit;
	class TMediaPlayer;
	class TMonthCalendar;
	class TNumberBox;
	class TNumericUpDown;
	class TOleContainer;
	class TProgressBar;
	class TScrollBar;
	class TScrollingWinControl;
	class TShape;
	class TSpeedButton;
	class TStringGrid;
	class TTabControl;
	class TTabSet;
	class TTabSheet;
	class TTaskbar;
	class TTimePicker;
	class TTrackBar;
	class TTreeNode;
	class TTreeView;
	class TUpDown;
	class TValueListEditor;
	class THotKey;
	class TGestureManager;
	class TGestureRecorder;
	class TGestureListView;
	class TEdgeBrowser;

	class TButton;

	struct TCompiledFormReads
	{
		DCL_API static bool ShowHint(const TControl&);
		DCL_API static TCivilPropertyValue DateTime(const TDateTimePicker&);
		DCL_API static TCivilPropertyValue Date(const TMonthCalendar&);
		DCL_API static TCivilPropertyValue EndDate(const TMonthCalendar&);
		DCL_API static int CalendarYear(const TCalendar&);
		DCL_API static int CalendarMonth(const TCalendar&);
		DCL_API static int CalendarDay(const TCalendar&);
		DCL_API static TCivilPropertyValue CalendarValue(const TCustomCalendarControl&);
		DCL_API static bool RelativeEdge(const TControl&, std::size_t);
		DCL_API static TComponentRef<TControl> RelativeRelation(const TControl&, std::size_t);
		DCL_API static std::wstring MinValue(const TNumberBox& C);
		DCL_API static std::wstring MaxValue(const TNumberBox& C);
		DCL_API static std::wstring SmallStep(const TNumberBox& C);
		DCL_API static std::wstring LargeStep(const TNumberBox& C);
		DCL_API static std::wstring Value(const TNumberBox& C);
		DCL_API static TStringList ColWidths(const TDrawGrid& C);
		DCL_API static TStringList RowHeights(const TDrawGrid& C);
		DCL_API static TStringList Options(const TDrawGrid& C);
		DCL_API static TStringList Cells(const TStringGrid& C);
		DCL_API static TStringList KeyOptions(const TValueListEditor& C);
		DCL_API static TStringList DisplayOptions(const TValueListEditor& C);
		DCL_API static std::int64_t ColorDepth(const TImageList& C);
		DCL_API static int SourceWidth(const TImageList& C);
		DCL_API static int SourceHeight(const TImageList& C);
		DCL_API static int DisplayWidth(const TImageList& C);
		DCL_API static int DisplayHeight(const TImageList& C);
		DCL_API static TColorValue TextColor(const TControl& C);
		DCL_API static TColorValue BackgroundColor(const TControl& C);
		DCL_API static std::string Layout(const TBitBtn& C);
		DCL_API static std::string Layout(const TSpeedButton& C);
		DCL_API static std::string Kind(const TBitBtn& C);
		DCL_API static std::string ModalResult(const TButton& C);
		DCL_API static std::wstring Shortcut(const TAction& C);
		DCL_API static std::wstring PasswordChar(const TTextEdit& C);
		DCL_API static int IconSpacingWidth(const TListView& C);
		DCL_API static int IconSpacingHeight(const TListView& C);
		DCL_API static std::wstring HotKey(const THotKey& C);
		DCL_API static int BandLeft(const TControl&);
		DCL_API static int BandTop(const TControl&);
		DCL_API static int ControlHorizontalPositioning(const TControl&);
		DCL_API static int ControlVerticalPositioning(const TControl&);
		DCL_API static int Column(const TControl& C);
		DCL_API static int Row(const TControl& C);
		DCL_API static int ColumnSpan(const TControl& C);
		DCL_API static int RowSpan(const TControl& C);
		DCL_API static int Field1Maximum(const TIPAddress& C);
		DCL_API static int Field1Minimum(const TIPAddress& C);
		DCL_API static int Field2Maximum(const TIPAddress& C);
		DCL_API static int Field2Minimum(const TIPAddress& C);
		DCL_API static int Field3Maximum(const TIPAddress& C);
		DCL_API static int Field3Minimum(const TIPAddress& C);
		DCL_API static int Field4Maximum(const TIPAddress& C);
		DCL_API static int Field4Minimum(const TIPAddress& C);
		DCL_API static TStringList SectionWidths(const THeader& C);
		DCL_API static std::string ClientGuid(const TFileDialog& C);
		DCL_API static std::string FirstDayOfWeek(const TMonthCalendar& C);
		DCL_API static std::wstring ZoomFactor(const TEdgeBrowser& C);
	};

	struct TCompiledFormWrites
	{
		static DCL_API void Geometry(TControl&, const TControlGeometry&);
		static DCL_API void ModalResult(TButton&, const std::string&);
		static DCL_API void Panels(TStatusBar&, const TStatusBarPanelCollection&);
		static DCL_API void TextStyle(TTextEdit& Control, const std::wstring& Caption, bool Multiline, bool ReadOnly, bool VerticalScroll,
			bool Border, bool AutoHideVerticalScroll, std::int64_t MaxLength, const std::wstring& PasswordChar, bool WordWrap, bool HorizontalScroll);
		static DCL_API void ComboData(TComboBox& Control, std::int64_t Style, const TStringList& Items, std::int64_t SelectedIndex,
			const std::wstring& Caption, std::int64_t DropDownHeight, std::int64_t DropDownCount, std::int64_t DropDownSizing);
		static DCL_API void ListData(TListBox& Control, const TStringList& Items, std::int64_t Mode, const TIndexSet& Selected);
		static DCL_API void RadioData(TRadioGroup& Control, const TStringList& Items, std::int64_t Index, std::int64_t Columns);
		static DCL_API void MenuPresentation(TMenuItem& Control, std::int64_t Kind, const std::wstring& Caption, bool Enabled, bool Checked,
			bool Visible, bool Radio, std::int64_t Group);
		static DCL_API void ToolbarPresentation(TToolBarButton& Control, std::int64_t Style, const std::wstring& Caption, const std::wstring& Hint,
			std::int64_t ImageIndex, bool Enabled, bool Checked);
		static DCL_API void ContentColors(TControl&, const TColorValue&, const TColorValue&);
		static DCL_API void Shortcut(TAction&, const std::wstring&);
		static DCL_API void ImageData(TImageList&, std::int64_t SourceWidth, std::int64_t SourceHeight, std::int64_t DisplayWidth,
			std::int64_t DisplayHeight, std::int64_t ColorDepth, const TImageCollection& Images);
		static DCL_API void RelativeEdge(TControl&, unsigned, bool);
		static DCL_API void ControlHorizontalPositioning(TControl&, std::int64_t);
		static DCL_API void ControlVerticalPositioning(TControl&, std::int64_t);
		static DCL_API void BandLeft(TControl&, std::int64_t);
		static DCL_API void BandTop(TControl&, std::int64_t);
		static DCL_API void GestureManager(TControl&, TGestureManager&);
		static DCL_API void SourceManager(TGestureListView&, TGestureManager&);
		static DCL_API void SourceManager(TGestureRecorder&, TGestureManager&);
		static DCL_API void InteractiveGestures(TControl&, std::int64_t);
		static DCL_API void InteractiveGestureOptions(TControl&, std::int64_t);
		static DCL_API void ZoomFactor(TEdgeBrowser&, const std::wstring&);
		static DCL_API void HotKey(THotKey&, const std::wstring&);
		static DCL_API void Layout(TBitBtn&, const std::string&);
		static DCL_API void Layout(TSpeedButton&, const std::string&);
		static DCL_API void Scrolling(
			TScrollingWinControl& Control, bool AutoScroll, const TControlScrollBarValue& HorzScrollBar, const TControlScrollBarValue& VertScrollBar);
		static DCL_API void HintVisibility(TControl& Control, bool ShowHint, bool ParentShowHint);
		static DCL_API void TabletSettings(TControl& Control, std::int64_t TabletOptions, bool ParentTabletOptions);
		static DCL_API void Accessibility(TControl& Control, const TAccessibleText& AccessibleName, const TAccessibleText& AccessibleDescription,
			TAccessibleRole AccessibleRole, std::int64_t AccessibleView);
		static DCL_API void AnimationSettings(TAnimate& Control, const std::wstring& FileName, const std::wstring& ResName, std::int64_t ResID,
			const std::wstring& ResourceModule, bool Active, bool Center, bool Transparent, std::int64_t Repetitions, std::int64_t StartFrame,
			std::int64_t StopFrame, bool Timers);
		static DCL_API void Connection(TDdeClientConv& Control, const std::wstring& DdeService, const std::wstring& DdeTopic,
			std::int64_t ConnectMode, bool FormatChars, std::int64_t TextFormat);
		static DCL_API void OleContent(TOleContainer& Control, std::int64_t AutoActivate, bool AllowInPlace, bool Iconic, std::int64_t SizeMode,
			std::int64_t BorderStyle, const std::wstring& ObjectData, const std::wstring& LinkPath);
		static DCL_API void PlayerSettings(TMediaPlayer& Control, std::int64_t DeviceType, const std::wstring& FileName, bool AutoOpen,
			bool AutoEnable, bool AutoRewind, bool Shareable, std::int64_t VisibleButtons, std::int64_t EnabledButtons, std::int64_t ColoredButtons);
		static DCL_API void DataGridData(TDataGrid& Control, const TDataGridColumns& Columns, const TStringList& Rows);
		static DCL_API void GridData(TDrawGrid& Control, std::int64_t ColCount, std::int64_t RowCount, std::int64_t FixedCols, std::int64_t FixedRows,
			std::int64_t DefaultColWidth, std::int64_t DefaultRowHeight, const TStringList& ColWidths, const TStringList& RowHeights,
			const TStringList& Options);
		static DCL_API void StringGridData(TStringGrid& Control, std::int64_t ColCount, std::int64_t RowCount, std::int64_t FixedCols,
			std::int64_t FixedRows, std::int64_t DefaultColWidth, std::int64_t DefaultRowHeight, const TStringList& ColWidths,
			const TStringList& RowHeights, const TStringList& Options, const TStringList& Cells);
		static DCL_API void ValueListData(TValueListEditor& Control, const TStringList& Strings, const TStringList& TitleCaptions,
			const TStringList& KeyOptions, const TStringList& DisplayOptions, const TValueItemProps& ItemProps);
		static DCL_API void GridPlacement(TControl& Control, std::int64_t Column, std::int64_t Row, std::int64_t ColumnSpan, std::int64_t RowSpan);
		static DCL_API void ButtonPreset(TBitBtn& Control, const std::string& Kind, const std::wstring& Caption, const std::string& ModalResult);
		static DCL_API void SpeedGroup(TSpeedButton& Control, std::int64_t GroupIndex, bool Down, bool AllowAllUp);
		static DCL_API void MaskText(TMaskEdit& Control, const std::wstring& EditMask, const std::wstring& Caption);
		static DCL_API void Palette(TCustomColorList& Control, bool StandardColors, bool ExtendedColors, bool SystemColors, bool ShowCustomColor,
			const TStringList& CustomColors, const TColorValue& Selected);
		static DCL_API void ComboSelection(TComboBoxEx& Control, const TComboExItems& Items, std::int64_t ItemIndex);
		static DCL_API void IPv4Fields(TIPAddress& Control, const std::wstring& Address, std::int64_t Field1Minimum, std::int64_t Field1Maximum,
			std::int64_t Field2Minimum, std::int64_t Field2Maximum, std::int64_t Field3Minimum, std::int64_t Field3Maximum,
			std::int64_t Field4Minimum, std::int64_t Field4Maximum);
		static DCL_API void DecimalRange(TNumericUpDown& Control, std::int64_t DecimalPlaces, const std::wstring& Minimum,
			const std::wstring& Maximum, const std::wstring& Increment, const std::wstring& Value);
		static DCL_API void DomainSelection(TDomainUpDown& Control, const TStringList& Items, std::int64_t ItemIndex);
		static DCL_API void CheckComboData(TCheckComboBox&, const TStringList&, const TIndexSet&, const TIndexSet&);
		static DCL_API void CheckGroupData(
			TCheckGroup& Control, const TStringList& Items, const TIndexSet& CheckedIndices, std::int64_t Columns, const TIndexSet& DisabledIndices);
		static DCL_API void RangeData(TTrackBar& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position, std::int64_t SelStart,
			std::int64_t SelEnd, std::int64_t Frequency, std::int64_t TickStyle);
		static DCL_API void TaskbarRange(TTaskbar&, std::int64_t Maximum, std::int64_t Value);
		static DCL_API void RangeData(TProgressBar& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position);
		static DCL_API void RangeData(TUpDown& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position);
		static DCL_API void PickerSettings(TDateTimePicker& Control, std::int64_t Kind, std::int64_t DateFormat, const std::wstring& Format,
			std::int64_t DateMode, const TCivilPropertyValue& MinDate, const TCivilPropertyValue& MaxDate, const TCivilPropertyValue& DateTime,
			bool ShowCheckBox, bool Checked, bool ParseInput);
		static DCL_API void CalendarSettings(TMonthCalendar& Control, const TCivilPropertyValue& Date, const TCivilPropertyValue& EndDate,
			const TCivilPropertyValue& MinDate, const TCivilPropertyValue& MaxDate, bool MultiSelect, std::int64_t MaxSelectRange,
			const std::string& FirstDayOfWeek, bool WeekNumbers, bool ShowToday, bool ShowTodayCircle);
		static DCL_API void RangeData(TScrollBar& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position, std::int64_t PageSize);
		static DCL_API void ShapeStyle(TShape& Control, std::int64_t Shape, const TPenValue& Pen, const TBrushValue& Brush);
		static DCL_API void PictureData(
			TImage& Control, const TImageCollection& Picture, bool Stretch, bool Center, bool Proportional, bool Transparent, bool AutoSize);
		static DCL_API void FileDialogConfiguration(TFileDialog& Control, const TFileDialogFilterCollection& Filters, std::int64_t FilterIndex,
			const std::wstring& Title, const std::wstring& FileName, const std::wstring& DefaultExtension, const std::wstring& InitialFolder,
			bool PathMustExist, bool AddToRecent, const std::string& ClientGuid);
		static DCL_API void CheckedListData(TCheckListBox& Control, const TStringList& Items, std::int64_t SelectionMode,
			const TIndexSet& SelectedIndices, const TIndexSet& CheckedIndices, const TIndexSet& GrayedIndices, const TIndexSet& DisabledIndices,
			bool AllowGrayed);
		static DCL_API void ActionCheck(TAction& Control, bool Checked, std::int64_t GroupIndex);
		static DCL_API void MenuFont(TActionMainMenuBar& Control, const TFontValue& Font, bool UseSystemFont);
		static DCL_API void Accessibility(
			TMenuItem& Control, const TAccessibleText& AccessibleName, const TAccessibleText& AccessibleDescription, TAccessibleRole AccessibleRole);
		static DCL_API void Accessibility(TToolBarButton& Control, const TAccessibleText& AccessibleName,
			const TAccessibleText& AccessibleDescription, TAccessibleRole AccessibleRole);
		static DCL_API void TabAppearance(TTabControl& Control, std::int64_t TabPosition, std::int64_t Style, bool Multiline);
		static DCL_API void TabSelection(TCustomTabs& Control, const TStringList& Tabs, std::int64_t TabIndex);
		static DCL_API void TabAppearance(TTabSet& Control, std::int64_t TabPosition, std::int64_t Style, bool SoftTop);
		static DCL_API void SheetCaption(TTabSheet& Control, const std::wstring& Caption);
		static DCL_API void HeaderLayout(THeader& Control, const TStringList& Sections, const TStringList& SectionWidths);
		static DCL_API void CalendarDate(TCalendar& Control, std::int64_t Year, std::int64_t Month, std::int64_t Day, bool UseCurrentDate);
		static DCL_API void PickerRange(TCalendarView& Control, const TCivilPropertyValue& Date, std::int64_t MinYear, std::int64_t MaxYear);
		static DCL_API void PickerRange(TDatePicker& Control, const TCivilPropertyValue& Date, std::int64_t MinYear, std::int64_t MaxYear);
		static DCL_API void PickerTime(TTimePicker& Control, const TCivilPropertyValue& Time);
		static DCL_API void NumberRange(TNumberBox& Control, std::int64_t Mode, const std::wstring& MinValue, const std::wstring& MaxValue,
			const std::wstring& Value, const std::wstring& SmallStep, const std::wstring& LargeStep);
		static DCL_API void TreeChecks(TTreeView& Control, bool CheckBoxes, std::int64_t CheckStyles);
		static DCL_API void NodeCheck(TTreeNode& Control, bool Checked, std::int64_t CheckState);
		static DCL_API void Accessibility(
			TTreeNode& Control, const TAccessibleText& AccessibleName, const TAccessibleText& AccessibleDescription, TAccessibleRole AccessibleRole);
		static DCL_API void ListData(TListView& Control, std::int64_t Style, bool ShowColumnHeaders, const TListColumnCollection& Columns,
			const TListItemCollection& Items, const TListGroupCollection& Groups, const std::string& SelectedKey, const std::string& FocusedKey,
			std::int64_t IconSpacingWidth, std::int64_t IconSpacingHeight, bool MultiSelect, bool OwnerData, bool AllowColumnReorder, bool LabelTips,
			bool HideSelection, bool CheckBoxes, bool HeaderTabStop);
	};
}
