#pragma once
#include <windows.h>
#include <cstdint>

namespace DclDesigner
{
	// Private read-only process-probe synchronization and command identities.
	inline constexpr UINT QueryCommandReady = WM_APP + 44;
	inline constexpr UINT ProbeStartupMessage = WM_APP + 46;
	inline constexpr UINT QueryToolbarCommandId = WM_APP + 47;
	inline constexpr UINT QueryControlWindow = WM_APP + 51;
	inline constexpr UINT QueryWidgetWindow = WM_APP + 52, QueryPaneWindow = WM_APP + 53, QuerySplitterWindow = WM_APP + 54;
	inline constexpr std::uint16_t ToolbarControlId = 0x0401, StatusControlId = 0x0402, ToolbarTrayControlId = 0x0403, CanvasControlId = 0x0404,
								   ComponentsControlId = 0x0405, ToolboxControlId = 0x0406, TrayControlId = 0x0407;
	inline constexpr UINT QuestionMessage = WM_APP + 0x4E3, ImageEditorMessage = WM_APP + 0x4E4;
	inline constexpr UINT ModelErrorMessage = WM_APP + 0x4E1;
	inline constexpr UINT RestoreAdornmentMessage = WM_APP + 0x4D7;
	enum class TDesignerCommandKey : std::uint16_t
	{
		New = 0x1101,
		Open,
		Save,
		SaveAs,
		Exit,
		Undo,
		Redo,
		Delete,
		RetryPreview,
		Pointer,
		StatusDetails = 0x110E,
		ToggleToolbox,
		ToggleComponents,
		ToggleInspector,
		ToggleTray,
		ToggleDescription,
		BringFront,
		SendBack,
		Properties,
		Cut,
		Copy,
		Paste,
		AddAction,
		MoveUp,
		MoveDown,
		AddItem,
		AddSeparator,
		AddSubmenu,
		MenuEditor,
		ImageEditor,
		ToolbarEditor,
		AddCheck,
		AddCheckGroup,
		AddDropDown,
		OpenContextMenu,
		AddPage,
		InsertPage,
		DeletePage,
		MovePageLeft,
		MovePageRight,
		SetActivePage,
		TreeItems,
		ListColumns,
		ListItems,
		ListGroups,
		ListSpacing,
		FileFilters,
		Packages,
		MoveToParent,
		RevealSelection,
		SnapToGrid,
		ShowGrid,
		GridSpacing,
		NewFrame,
		NewModule,
		AddModule,
		EditFrame,
		RevertFrame,
		InsertObject,
		RibbonEditor,
		AddRibbonGroup,
		AlignLefts,
		AlignCenters,
		AlignRights,
		AlignTops,
		AlignMiddles,
		AlignBottoms,
		SameWidth,
		SameHeight,
		SameSize,
		CenterHorizontally,
		CenterVertically,
		About,
		ResetLayout,
		ColorLight,
		ColorDark,
		ColorSystem
	};
}
