#include "fixture_groups.hpp"
#include "scoped_keyboard_state.hpp"
#include "desktop_policy.hpp"
#include "process_ready.hpp"
#include "test_support.hpp"
#include "scenario_failure.hpp"
#include "test_suites.hpp"
#include "native_failure_diagnostics.hpp"
#include "clipboard_scope.hpp"
#include "private_desktop.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include "../src/platform/windows/widget_test_access.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include "../src/platform/windows/string_list_dialog_test_access.hpp"
#include "../src/platform/windows/status_bar_panels_dialog_test_access.hpp"
#include "../src/platform/windows/image_dialog_test_access.hpp"
#include "quiet_dialogs.hpp"
#include "../src/platform/windows/accessibility_text_dialog_test_access.hpp"
#include <filesystem>
#include <cstdlib>
#ifdef _DEBUG
#include <crtdbg.h>
#endif
#include <array>
#include <barrier>
#include <string>
#include <vector>
#include <algorithm>

namespace DclTests::Codec
{
	int SelectionModes();
}

namespace DclTests::Bindings
{
	int CheckedControlsGeneration();
}

namespace DclTests::Packages
{
	int Admission();
	int Lifetime();
	int NativeLifetime();
	int ScopeFailures();
}

namespace DclTests::Packages
{
	int Configuration(const std::filesystem::path&);
}

namespace DclTests::Packages
{
	int StartupOptions(const std::filesystem::path&);
}

namespace DclTests::Packages
{
	int Manager(const std::filesystem::path&);
}

namespace DclTests::GeneratedProcess
{
	int PackageDesignerStartup(const std::filesystem::path&);
}

using namespace DclTests;

namespace
{
	namespace Fs = std::filesystem;
	Fs::path Work;
	std::string CodecFirst;
	using TNarrow = int (*)(int, char**);
	using TWide = int (*)(int, wchar_t**);

	int Invoke(TNarrow Entry, std::vector<std::string> Args)
	{
		std::vector<char*> Values;
		for (auto& A : Args)
			Values.push_back(A.data());
		return Entry(static_cast<int>(Values.size()), Values.data());
	}

	int Invoke(TWide Entry, std::vector<std::wstring> Args)
	{
		std::vector<wchar_t*> Values;
		for (auto& A : Args)
			Values.push_back(A.data());
		return Entry(static_cast<int>(Values.size()), Values.data());
	}

	struct TScenario
	{
		const char* Name;
		const char* Group;
		int (*Call)();
		bool Deferred = false;
	};

	void ResetHooks();

	int Cases(int (*Call)(int, char**), std::initializer_list<const char*> Names)
	{
		for (const auto Name : Names)
		{
			ResetHooks();
			if (Invoke(Call, { "dcl_tests", Name }))
				return 1;
		}
		return 0;
	}

	const std::array Scenarios{
    // Cold-process package scenarios run first because loaded fixture packages stay pinned until process exit.
    TScenario{"component_package_options","Packages",+[]()->int{return Packages::StartupOptions(Work/L"package-options");}},
    TScenario{"component_package_unknown_workflow","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"unknown_package",(Work/L"unknown-package-designer").wstring()});}},
    TScenario{"designer_input_keyboard_focus","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"input_keyboard_focus",(Work/L"designer-shell").wstring()});}},
    TScenario{"control_input_designer","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"control_input",(Work/L"designer-shell").wstring()});}},
    TScenario{"control_input_keyboard_focus","Input",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","control-input-keyboard-focus"});}},
    TScenario{"control_input_mouse","Input",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","control-input-mouse"});}},
    TScenario{"painted_controls","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","painted-controls"});}},
    TScenario{"painted_invalidation_visible","NativeControls",+[]()->int{return OnPrivateDesktop([] { return Invoke(Windows::Entry,{"dcl_tests","painted-invalidation-visible"}); });}},
    TScenario{"scrolling_controls","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","scrolling-controls"});}},
    TScenario{"native_ranges","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","native-ranges"});}},
    TScenario{"scroll_bar","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","scroll-bar"});}},
    TScenario{"balloon_hint","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","balloon-hint"});}},
    TScenario{"designer_balloon_hint","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"balloon_hint",(Work/L"designer-shell").wstring()});}},
    TScenario{"tray_icon","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","tray-icon"});}},
    TScenario{"designer_tray_icon","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"tray_icon",(Work/L"designer-shell").wstring()});}},
    TScenario{"application_clipboard", "Services", +[] { return Invoke(Windows::Entry, {"dcl_tests", "application-clipboard"}); }},
    TScenario{"ui_dispatcher", "Services", +[] { return Invoke(Windows::Entry, {"dcl_tests", "ui-dispatcher"}); }},
    TScenario{"application_events","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","application-events"});}},
    TScenario{"application_properties","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","application-properties"});}},
    TScenario{"popup_notifier","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","popup-notifier"});}},
    TScenario{"html_help","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","html-help"});}},
    TScenario{"async_process_detach","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","async-process-detach"});}},
    TScenario{"async_process_pipes","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","async-process-pipes"});}},
    TScenario{"async_process_pipe_teardown","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","async-process-pipe-teardown"});}},
    TScenario{"civil_value_codec","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","civil-value-codec"});}},
    TScenario{"date_time_picker","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","date-time-picker"});}},
    TScenario{"button_variants","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","button-variants"});}},
    TScenario{"edit_family","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","edit-family"});}},
    TScenario{"designer_edit_family","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"edit_family",(Work/L"designer-shell").wstring()});}},
    TScenario{"picker_family","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","picker-family"});}},
    TScenario{"link_label","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","link-label"});}},
    TScenario{"shared_controls","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","shared-controls"});}},
    TScenario{"splitter_resize","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","splitter-resize"});}},
    TScenario{"layout_spacing","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","layout-spacing"});}},
    TScenario{"notebook","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","notebook"});}},
    TScenario{"tab_control","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","tab-control"});}},
    TScenario{"tab_set","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","tab-set"});}},
    TScenario{"drag_drop", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "drag-drop"}); }},
    TScenario{"dock_bar_transfer", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "dock-bar-transfer"}); }},
    TScenario{"value_list_editor", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "value_list_editor"}); }},
    TScenario{"customize_actions", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "customize_actions"}); }},
    TScenario{"com_admin_catalog", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "com_admin_catalog"}); }},
    TScenario{"dde_conversations", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "dde_conversations"}); }},
    TScenario{"ole_container", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "ole_container"}); }},
    TScenario{"ribbon", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "ribbon"}); }},
    TScenario{"action_bands", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "action_bands"}); }},
    TScenario{"button_collections", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "button_collections"}); }},
    TScenario{"media_controls", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "media_controls"}); }},
    TScenario{"header_sections", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "header_sections"}); }},
    TScenario{"grid_interaction", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "grid_interaction"}); }},
    TScenario{"grid_cells_roundtrip", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "grid_cells_roundtrip"}); }},
    TScenario{"grid_accessibility", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "grid_accessibility"}); }},
    TScenario{"dock_layout", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "dock-layout"}); }},
    TScenario{"dock_guides", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "dock-guides"}); }},
    TScenario{"dock_auto_hide", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "dock-auto-hide"}); }},
    TScenario{"band_controls", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "band-controls"}); }},
    TScenario{"designer_customize", "ComponentDesigner", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"customize_actions", (Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_ribbon", "ComponentDesigner", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"ribbon", (Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_catalog_sweep", "CatalogSweep", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"catalog_sweep", (Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_action_bands", "ComponentDesigner", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"action_bands", (Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_button_collections", "ComponentDesigner", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"button_collections", (Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_bands", "ComponentDesigner", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"bands", (Work/L"designer-shell").wstring()}); }},
    TScenario{"category_panels", "NativeControls", +[]() -> int { return Invoke(Windows::Entry, {"dcl_tests", "category-panels"}); }},
    TScenario{"flow_panel","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","flow-panel"});}},
    TScenario{"grid_panel","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","grid-panel"});}},
    TScenario{"modern_panels_numbers","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","modern-panels-numbers"});}},
    TScenario{"designer_calendar_pickers","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"calendar-pickers",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_cards","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"cards",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_classic_book", "ComponentDesigner", +[] { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"classic-book", (Work/L"designer-shell").wstring()}); }},
    TScenario{"gesture_controls", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "gesture-controls"}); }},
    TScenario{"touch", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "touch"}); }},
    TScenario{"edge_browser", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "edge-browser", (Work/L"edge-browser").string()}); }},
    TScenario{"web_browser", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "web-browser", (Work/L"web-browser").string()}); }},
    TScenario{"trend_graph", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "trend-graph"}); }},
    TScenario{"sample_controls", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "samples", (Work/L"samples").string()}); }},
    TScenario{"classic_controls", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "classic-controls"}); }},
    TScenario{"classic_files", "NativeControls", +[] { return Invoke(Windows::Entry, {"dcl_tests", "classic-files", (Work/L"classic-files").string()}); }},
    TScenario{"calendar_view_pickers","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","calendar-view-pickers"});}},
    TScenario{"modern_controls","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","modern-controls"});}},
    TScenario{"rich_edit","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","rich-edit"});}},
    TScenario{"designer_picker_family","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"picker_family",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_text_controls","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"text_controls",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_layout_spacing","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"layout_spacing",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_categories", "ComponentDesigner", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"categories", (Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_frame", "ComponentDesigner", +[]() -> int { return Invoke(DesignerShell::Entry, {L"dcl_tests", L"frame", (Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_notebook","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"notebook",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_relative_panel","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"relative_panel",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_layout_panels","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"layout_panels",(Work/L"designer-shell").wstring()});}},
    TScenario{"checked_items","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","checked-items"});}},
    TScenario{"checked_items_accessibility","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","checked-items-accessibility"});}},
    TScenario{"speed_button_groups","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","speed-button-groups"});}},
    TScenario{"month_calendar","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","month-calendar"});}},
    TScenario{"month_calendar_day_state","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","month-calendar-day-state"});}},
    TScenario{"date_time_picker_accessibility","Accessibility",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","date-time-picker-accessibility"});}},
    TScenario{"month_calendar_accessibility","Accessibility",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","month-calendar-accessibility"});}},
    TScenario{"async_process","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","async-process"});}},
    TScenario{"idle_timer","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","idle-timer"});}},
    TScenario{"timer","Services",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","timer"});}},
    TScenario{"designer_application_events","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"application_events",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_application_properties","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"application_properties",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_popup_notifier","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"popup_notifier",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_html_help","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"html_help",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_async_process","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"async_process",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_date_time_picker","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"date_time_picker",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_month_calendar","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"month_calendar",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_button_variants","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"button_variants",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_checked_items","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"checked_items",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_async_process_pipes","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"async_process_pipes",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_idle_timer","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"idle-timer",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_timer","DesignerServices",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"timer",(Work/L"designer-shell").wstring()});}},
    TScenario{"page_scroller","NativeControls",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","page-scroller"});}},
    TScenario{"checkbox_radio_generation","Bindings",&Bindings::CheckedControlsGeneration},
    TScenario{"checkbox_radio_model","Widgets",+[]()->int{return Invoke(Widgets::Entry,{"dcl_tests","checkbox_radio_model"});}},
    TScenario{"checkbox_radio_native","Widgets",+[]()->int{return Invoke(Widgets::Entry,{"dcl_tests","checkbox_radio_native"});}},
    TScenario{"checkbox_radio_keyboard","Widgets",+[]()->int{return Invoke(Widgets::Entry,{"dcl_tests","checkbox_radio_keyboard"});}},
    TScenario{"checkbox_radio_designer","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"checkbox_radio",(Work/L"designer-shell").wstring()});}},
    TScenario{"checkbox_radio_accessibility","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","checkbox-radio"});}},
    TScenario{"checkbox_radio_actions","Widgets",+[]()->int{return Invoke(Widgets::Entry,{"dcl_tests","checkbox_radio_actions"});}},
    TScenario{"selection_modes_model","Codec",&Codec::SelectionModes},
    TScenario{"selection_modes_native","Widgets",+[]()->int{return Invoke(Widgets::Entry,{"dcl_tests","selection_modes"});}},
    TScenario{"selection_modes_designer","ComponentDesigner",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"selection_modes",(Work/L"designer-shell").wstring()});}},
    TScenario{"selection_modes_accessibility","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-modes"});}},
    TScenario{"selection_events_shared","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-events-shared"});}},
    TScenario{"selection_events_tree","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-events-tree"});}},
    TScenario{"selection_events_pages","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-events-pages"});}},
    TScenario{"selection_events_combo","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-events-combo"});}},
    TScenario{"selection_events_toolbar","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-events-toolbar"});}},
    TScenario{"selection_events_grid","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-events-grid"});}},
    TScenario{"selection_events_listview","AccessibleSelection",+[]()->int{return Invoke(Windows::Entry,{"dcl_tests","selection-events-listview"});}},
    TScenario{"accessibility_sent_destruction","Accessibility",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-sent-destruction"}); }},
    TScenario{"accessibility_presentation","Accessibility",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-presentation"}); }},
    TScenario{"accessibility-splitter","Accessibility",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-splitter"}); }},
    TScenario{"accessibility-modal-publication","Accessibility",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-modal-publication"}); }},
    TScenario{"accessibility-action-projection","AccessibleCommands",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-action-projection"}); }},
    TScenario{"accessibility-meter","Accessibility",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-meter"}); }},
    TScenario{"accessibility-menus","AccessibleCommands",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-menus"}); }},
    TScenario{"accessibility_edit_changes","AccessibleCommands",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-edit-changes"}); }},
    TScenario{"accessibility-toolbar","AccessibleCommands",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-toolbar"}); }},
    TScenario{"accessibility-statusbar","AccessibleCommands",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","accessibility-statusbar"}); }},
    TScenario{"geometry_units","Geometry",&Geometry::Units},
    TScenario{"dpi_projection","Geometry",&Geometry::DpiProjection},
    TScenario{"image_variants","Geometry",&Geometry::ImageVariants},
    TScenario{"font_presentation","Geometry",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","font-presentation"}); }},
    TScenario{"color_presentation","Geometry",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","color-presentation"}); }},
    TScenario{"component_package_configuration","Packages",+[]()->int{return Packages::Configuration(Work/L"package-settings");}},
    TScenario{"component_package_manager","Packages",+[]()->int{return Packages::Manager(Work/L"package-manager");}},
    TScenario{"component_package_stock_startup","Packages",+[]()->int{return GeneratedProcess::PackageDesignerStartup(Work/L"package-startup");}},
    TScenario{"component_packages_admission","Packages",&Packages::Admission},
    TScenario{"component_packages_lifetime","Packages",+[]()->int {
        if(Packages::Lifetime())return 1;
        return Windows::AccessibilityPackageLifetime();
    }},
    // Counts process-wide accessibility provider residue on the private test desktop.
    TScenario{"runtime_module_lifetime","Packages",+[]()->int {
        return OnPrivateDesktop([] {
            if(Packages::NativeLifetime())return 1;
            return Windows::AccessibilityRuntimeItemLifetime();
        });
    }},
    TScenario{"callback_scope_modules","Packages",&Packages::ScopeFailures},
    TScenario{"package_designer_foundation","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"package_foundation",(Work/L"package-designer").wstring()});}},
    TScenario{"package_designer_documents","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"package_documents",(Work/L"package-designer").wstring()});}},
    TScenario{"package_designer_geometry","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"package_geometry",(Work/L"package-designer").wstring()});}},
    TScenario{"package_designer_references","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"package_references",(Work/L"package-designer").wstring()});}},
    TScenario{"package_designer_resources","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"package_resources",(Work/L"package-designer").wstring()});}},
    TScenario{"custom_designer_foundation","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"custom_foundation",(Work/L"designer-shell").wstring()});}},
    TScenario{"custom_designer_documents","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"custom_documents",(Work/L"designer-shell").wstring()});}},
    TScenario{"custom_designer_geometry","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"custom_geometry",(Work/L"designer-shell").wstring()});}},
    TScenario{"custom_designer_metadata","DesignerPackages",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"custom_metadata",(Work/L"designer-shell").wstring()});}},
    TScenario{"custom_designer_startup","CustomControls",&CustomControls::HostBootstrap},
    TScenario{"custom_designer_process","CustomControls",&GeneratedProcess::CustomDesignerStartup},
    TScenario{"custom_control_foundation","CustomControls",&CustomControls::Foundation},
    TScenario{"custom_control_native","CustomControls",&CustomControls::Native},
    TScenario{"file_dialog_configuration","FileDialogs",&FileDialogs::Configuration},
    TScenario{"file_filters_editor","FileFilters",&FileFilters::Entry},
    TScenario{"designer_file_dialogs","DesignerServices",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"file_dialogs",(Work/L"designer-shell").wstring()});}},
    TScenario{"native_collection_models","Collections",+[]()->int { return Collections::Entry("models"); }},
    TScenario{"native_bar_controls","Bars",+[]()->int { return Bars::Entry("controls"); }},
    TScenario{"windows_collections_visible","Collections",+[]()->int{return Collections::Entry("visible");}},
    TScenario{"property_grid_foundation","Collections",+[]()->int{return Collections::Entry("grid_foundation");}},
    TScenario{"property_grid_editors","Collections",+[]()->int{return Collections::Entry("grid_editors");}},
    TScenario{"property_grid_reentrant","Collections",+[]()->int{return Collections::Entry("grid_reentrant");}},
    TScenario{"property_grid_intrinsic_failure","Collections",+[]()->int{return Collections::Entry("grid_intrinsic_failure");}},
    TScenario{"pages_intrinsic_reentrant","Collections",+[]()->int{return Collections::Entry("pages_intrinsic_reentrant");}},
    TScenario{"control_bounds_publication","Collections",+[]()->int{return Collections::Entry("control_bounds_publication");}},
    TScenario{"control_other_publication","Collections",+[]()->int{return Collections::Entry("control_other_publication");}},
    TScenario{"windows_layout","Bars",+[]()->int{return Bars::Entry("layout");},true},
    TScenario{"status_bar_panels_editor","Bars",+[]()->int{return Bars::Entry("panels");}},
    TScenario{"windows_bars_requests","Bars",+[]()->int{return Bars::Entry("requests");}},
    TScenario{"windows_bars_dropdown","Bars",+[]()->int{return Bars::Entry("dropdown");},true},
    TScenario{"windows_bars_input_meaning","Bars",+[]()->int{return Bars::Entry("input_meaning");},true},
    TScenario{"windows_bars_tooltip","Bars",+[]()->int{return Bars::Entry("tooltip");}},
    TScenario{"windows_bars_reentrant","Bars",+[]()->int{return Bars::Entry("reentrant");}},
    TScenario{"visual_styles_manifest","VisualStyles",+[]()->int {return VisualStyles::Manifest(Work/L"visual-styles");}},
    TScenario{"color_modes","VisualStyles",+[]()->int {return VisualStyles::ColorModes();}},
    TScenario{"native_input_controls","VisualStyles",+[]()->int {return VisualStyles::NativeInputControls();}},
    TScenario{"tab_sheet_backgrounds","VisualStyles",+[]()->int {return VisualStyles::TabSheetBackgrounds();}},
    TScenario{"control_states","VisualStyles",+[]()->int {return VisualStyles::ControlStates();}},
    TScenario{"visual_styles_runtime","VisualStyles",+[]()->int {return VisualStyles::Runtime();}},
    TScenario{"visual_styles_recreation","VisualStyles",+[]()->int {return VisualStyles::Recreation();}},
    TScenario{"commands_logical","Commands",+[]()->int { return Invoke(Commands::Entry,{"dcl_tests","logical"}); }},
    TScenario{"commands_native","Commands",+[]()->int {
        return OnPrivateDesktop([] {
            return Cases(Commands::Entry,{"native","reentrant","retired","translation","update_changes","failure","composition","retrieved"});
        });
    }},
    TScenario{"commands_menu_structure","Commands",+[]()->int { return Invoke(Commands::Entry,{"dcl_tests","menu_structure"}); }},
    TScenario{"commands_menu_structure_native","Commands",+[]()->int { return OnPrivateDesktop([] { return Invoke(Commands::Entry,{"dcl_tests","menu_structure_native"}); }); }},
    TScenario{"commands_keyboard","Commands",+[]()->int {
        return OnPrivateDesktop([] {
            return Cases(Commands::Entry,{"keyboard","editor","canvas_keys","editor_undo"});
        });
    }},
    TScenario{"toolbar_mnemonics","Commands",+[]()->int {
        return Invoke(Commands::Entry,{"dcl_tests","toolbar_mnemonics"});
    }},
    TScenario{"commands_mnemonic_expired","Commands",+[]()->int {
        return OnPrivateDesktop([] { return Invoke(Commands::Entry,{"dcl_tests","mnemonic_expired"}); });
    }},
    TScenario{"commands_menu","Commands",+[]()->int {
        return OnPrivateDesktop([] { return Cases(Commands::Entry,{"alt","f10","disposal"}); });
    }},
    TScenario{"commands_popup","Commands",+[]()->int {
        return OnPrivateDesktop([] { return Cases(Commands::Entry,{"popup_cancel","popup_dispose","popup_select"}); });
    }},
    TScenario{"designer_gesture_arithmetic","Gestures",+[]()->int { return Invoke(Gestures::Entry,{"dcl_tests","arithmetic"}); }},
    TScenario{"designer_gesture_behavior","Gestures",+[]()->int {
        return Cases(Gestures::Entry,{"move","cancel","resize","reentrant","geometry","completion","commands","failure"});
    },true},
    TScenario{"designer_scrolling_controls","DesignerShell",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"scrolling_controls",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_painted_controls","DesignerShell",+[]()->int{return Invoke(DesignerShell::Entry,{L"dcl_tests",L"painted_controls",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_component_catalog","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"catalog",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_property_grid","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"property_grid",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_shell_toolbox", "DesignerShell", +[]() -> int {
        if (const auto Result = Invoke(DesignerShell::Entry, {L"dcl_tests", L"toolbox", (Work / L"designer-shell").wstring()}))
            return Result;
        return OnPrivateDesktop([] { return Invoke(Gestures::Entry, {"dcl_tests", "toolbox-drop"}); });
    }},
    TScenario{"designer_shell_workflow","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"workflow",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_shell_inspector","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"inspector",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_status_bar_panels","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"status_bar_panels",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_menu_editor","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"menu_editor",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_native_menu_routes","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"native_menus",(Work/L"designer-shell").wstring()});},true},
    TScenario{"designer_deferred_output_reentrancy","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"deferred-output",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_deferred_failure","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"deferred",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_observer_restoration","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"observer_restoration",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_list_editor","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"list_editor",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_tree_editor","DesignerShell",+[]()->int {return Invoke(DesignerShell::Entry,{L"dcl_tests",L"tree_editor",(Work/L"designer-shell").wstring()});}},
    TScenario{"designer_shell_transitions","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"transitions",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_shell_files","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"files",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_shell_browser","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"browser",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_shell_preview","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"preview",(Work/L"designer-shell").wstring()}); }},
    TScenario{"designer_shell_presentation","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"presentation",(Work/L"designer-shell").wstring()}); },true},
    TScenario{"designer_shell_layout","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"layout",(Work/L"designer-shell").wstring()}); },true},
    TScenario{"designer_layout_toolbar_visible","DesignerShell",+[]()->int { return Invoke(DesignerShell::Entry,{L"dcl_tests",L"layout_toolbar_visible",(Work/L"designer-shell").wstring()}); },true},
    TScenario{"shell_widgets_behavior","Widgets",+[]()->int {
        return Cases(Widgets::Entry,{"text","list","keyboard","retirement","reentrant"});
    }},
    TScenario{"shell_widgets_faults","Widgets",+[]()->int {
        return Cases(Widgets::Entry,{"failure","native_failure"});
    }},
    TScenario{"design_adornment_behavior","Adornment",+[]()->int { return Invoke(Adornment::Entry,{"dcl_tests","behavior"}); },true},
    TScenario{"design_surface_geometry","Surface",+[]()->int { return Invoke(Surface::Entry,{"dcl_tests","geometry"}); },true},
    TScenario{"design_surface_behavior","Surface",+[]()->int {
        return Cases(Surface::Entry,{"admission","lifecycle","input","reentrant","retirement"});
    }},
    // Counts process-wide GDI and USER objects on the private test desktop.
    TScenario{"design_surface_faults","Surface",+[]()->int {
        return OnPrivateDesktop([] {
            return Cases(Surface::Entry,{"failure"});
        });
    }},
    TScenario{"designer_graph_behavior","Graph",+[]()->int {
        return Cases(GraphSuite::Entry,{"behavior"});
    }},
    TScenario{"designer_change_envelopes","Editing",+[]()->int {return Invoke(Editing::Entry,{"dcl_tests","envelopes"});}},
    TScenario{"designer_editing_behavior","Editing",+[]()->int {
        return Cases(Editing::Entry,{"behavior"});
    }},
    TScenario{"form_files_io","Files",+[]()->int { return Invoke(Files::Entry,{"dcl_tests","io",(Work/"form-file-tests").string()}); }},
    TScenario{"form_capture_consumer","CaptureConsumer",+[]()->int { return CaptureConsumer::Entry(); }},
    TScenario{"capture_behavior","Capture",+[]()->int {
        return Cases(Capture::Entry,{"identity","failure"});
    }},
    TScenario{"status_bar_persistence","Forms",+[]()->int {return Invoke(Forms::Entry,{"dcl_tests","status"});}},
    TScenario{"image_list_persistence","Forms",+[]()->int {return Invoke(Forms::Entry,{"dcl_tests","images"});}},
    TScenario{"frames", "Forms", +[]() -> int { return Invoke(Forms::Entry, {"dcl_tests", "frame"}); }},
    TScenario{"forms_behavior","Forms",+[]()->int {
        return Cases(Forms::Entry,{"runtime","failure","disposal"});
    }},
    TScenario{"form_codec","Codec",+[]()->int { return Codec::Entry(CodecFirst); }},
    TScenario{"form_writer","Writer",&Writer::Entry},
    TScenario{"component_core","Core",+[]()->int { return Core::Entry(); }},
    TScenario{"component_events","Events",+[]()->int { return Events::Entry(); }},
    TScenario{"component_state","State",+[]()->int { return State::Entry(); }},
    TScenario{"persistence_metadata","Metadata",+[]()->int { return Metadata::Entry(); }},
    TScenario{"windows_lifecycle","Windows",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","lifecycle"}); },true},
    TScenario{"windows_hidden","Windows",+[]()->int {
        return Cases(Windows::Entry,{"close","dispose","exception","recreate","ownership","routing","owned-modal"});
    }},
    TScenario{"windows_state","Windows",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","state"}); }},
    TScenario{"windows_deferred_failure","Windows",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","deferred-failure"}); }},
    TScenario{"windows_pump_storage","Windows",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","pump-storage"}); }},
    TScenario{"form_window_types", "Windows", +[] { return Invoke(Windows::Entry, {"dcl_tests", "form-window-types"}); }},
    TScenario{"windows_modal_setup","Windows",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","modal-setup"}); }},
    TScenario{"windows_order","Windows",+[]()->int { return Invoke(Windows::Entry,{"dcl_tests","order"}); },true},
    TScenario{"form_binding_identifiers","Bindings",+[]()->int { return Invoke(Bindings::Entry,{L"dcl_tests",L"identifiers",(Work/L"bindings"/L"identifiers").wstring()}); }},
    TScenario{"form_bindings_plan","Bindings",+[]()->int { return Invoke(Bindings::Entry,{L"dcl_tests",L"plan",(Work/L"bindings"/L"plan").wstring()}); }},
    TScenario{"form_bindings_publication","Bindings",+[]()->int { return Invoke(Bindings::Entry,{L"dcl_tests",L"publication",(Work/L"bindings"/L"publication").wstring()}); }},
    TScenario{"form_bindings_paths","Bindings",+[]()->int { return Invoke(Bindings::Entry,{L"dcl_tests",L"paths",(Work/L"bindings"/L"paths").wstring()}); }},
    TScenario{"form_bindings_consumer","BindingsConsumer",+[]()->int {
        const auto Input=Fs::path(DCL_BINARY_ROOT)/L"generated"/Fs::path(DCL_TEST_WORK_ROOT).filename()/L"fixtures";
        std::printf("BINDINGS_CONSUMER_FIXTURE_ROOT path=[%ls]%c",Input.c_str(),10);
        return Invoke(BindingsConsumer::Entry,{L"dcl_tests",Input.wstring()});
    }},
    TScenario{"generated_menu_visibility","GeneratedRuntime",+[]()->int {return GeneratedRuntime::MenuVisibility(Fs::path(DCL_EXAMPLE_SOURCE)/L"MainForm.dclForm");}},
    TScenario{"generated_form_runtime","GeneratedRuntime",+[]()->int { return Invoke(GeneratedRuntime::Entry,{L"dcl_tests",(Fs::path(DCL_EXAMPLE_SOURCE)/L"MainForm.dclForm").wstring()}); }},
};

	std::wstring_view Suite(const TScenario& Scenario)
	{
		const std::string_view Group = Scenario.Group;
		if (Group == "DesignerShell")
			return L"designer";
		if (Group == "DesignerPackages")
			return L"designer_packages";
		if (Group == "DesignerServices")
			return L"designer_services";
		if (Group == "ComponentDesigner")
			return L"designer_components";
		if (Group == "CatalogSweep")
			return L"catalog";
		if (Group == "Accessibility")
			return L"accessibility";
		if (Group == "Input")
			return L"input";
		if (Group == "NativeControls")
			return L"native_controls";
		if (Group == "Services")
			return L"services";
		if (Group == "AccessibleCommands")
			return L"accessible_commands";
		if (Group == "AccessibleSelection")
			return L"accessible_selection";
		if (Group == "Geometry")
			return L"presentation";
		if (Group == "Windows")
			return L"windows";
		if (Group == "Commands")
			return L"commands";
		if (Group == "Collections" || Group == "Widgets" || Group == "Bars")
			return L"controls";
		if (Group == "Forms" || Group == "Bindings" || Group == "BindingsConsumer" || Group == "GeneratedRuntime")
			return L"forms";
		return L"core";
	}

	void ResetHooks()
	{
		const std::exception_ptr RetrievedFailures[] = { Dcl::Detail::TWidgetTestAccess::TakeRetrievedFailure(),
			Dcl::Detail::TBarTestAccess::TakeRetrievedFailure(), Dcl::Detail::TDesignTestAccess::TakeRetrievedFailure() };
		for (const auto& Error : RetrievedFailures)
			if (Error)
			{
				++Failures;
				std::fputs("FAIL retrieved mutation actor exception\n", stderr);
			}
		Dcl::Detail::TAccessibleTextDialogAccess::Opened(nullptr);
		Dcl::Detail::TAccessibleTextDialogAccess::Visibility(SW_HIDE);
		Dcl::Detail::TStatusBarPanelsDialogAccess::Opened(nullptr);
		Dcl::Detail::TStatusBarPanelsDialogAccess::Visibility(SW_HIDE);
		Dcl::Detail::TStringListDialogAccess::Opened(nullptr);
		Dcl::Detail::TStringListDialogAccess::Visibility(SW_HIDE);
		Dcl::Detail::TImageListDialogAccess::Opened(nullptr);
		Dcl::Detail::TImageListDialogAccess::Visibility(SW_HIDE);
		Dcl::Detail::TQuestionTestAccess::Created(nullptr);
		Dcl::Detail::TDesignTestAccess::Fail(Dcl::Detail::TDesignFault::None);
		Dcl::Detail::TDesignTestAccess::BeforeProjection(Dcl::Detail::TDesignProjectionPhase::Attach, nullptr);
		Dcl::Detail::TDesignTestAccess::BeforeProjection(Dcl::Detail::TDesignProjectionPhase::Refresh, nullptr);
		Dcl::Detail::TDesignTestAccess::BeforeQueue(nullptr);
		Dcl::Detail::TDesignTestAccess::AfterRetrieve(nullptr);
		Dcl::Detail::TDesignTestAccess::AfterRegion(nullptr);
		Dcl::Detail::TWidgetTestAccess::Fail(Dcl::Detail::TWidgetFault::None);
		Dcl::Detail::TWidgetTestAccess::AfterRetrieve(nullptr);
		Dcl::Detail::TCommandTestAccess::Fail(Dcl::Detail::TCommandFault::None);
		Dcl::Detail::TBarTestAccess::Fail(Dcl::Detail::TBarFault::None);
		Dcl::Detail::TBarTestAccess::BeforeImageDestroy(nullptr);
		Dcl::Detail::TBarTestAccess::Retrieved(nullptr);
	}

	bool Execute(const TScenario& Scenario)
	{
		static std::string_view Group;
		if (Group != Scenario.Group)
		{
			TFixtureGroups::ReleaseAll();
			Group = Scenario.Group;
		}
		std::printf("SCENARIO %s\n", Scenario.Name);
		constexpr std::array VisibleHosts{ "painted_invalidation_visible", "designer_shell_native_question", "windows_layout",
			"windows_collections_visible", "designer_shell_layout", "designer_layout_toolbar_visible", "designer_gesture_behavior",
			"design_adornment_behavior", "design_surface_geometry", "windows_lifecycle", "windows_order" };
		HostVisibility = std::find(VisibleHosts.begin(), VisibleHosts.end(), std::string_view(Scenario.Name)) != VisibleHosts.end()
			? TDesktopPolicy::VisibleNoActivate
			: TDesktopPolicy::Hidden;
		const auto Before = Failures;
		const auto Directory = Fs::current_path();
		ResetHooks();
		const auto TerminateHandler = std::get_terminate();
		try
		{
			const auto Aborted = CountScenarioAbort(
				[&]
				{
					if (Scenario.Call() != 0 && Failures == Before)
						++Failures;
				},
				Failures);
			if (Aborted)
				std::fprintf(stderr, "FAIL %s: scenario aborted\n", Scenario.Name);
		}
		catch (const std::exception& E)
		{
			++Failures;
			std::fprintf(stderr, "FAIL %s: %s\n", Scenario.Name, E.what());
		}
		if (std::get_terminate() != TerminateHandler)
		{
			++Failures;
			std::fputs("FAIL scenario leaked terminate handler", stderr);
		}
		ResetHooks();
		Fs::current_path(Directory);
		return Before == Failures;
	}
}

int RunTestCommands(int Count, wchar_t** Arguments)
{
	try
	{
		if (Count < 2)
			return 2;
		const std::wstring_view Mode = Arguments[1];
		if ((Mode == L"--accessibility-identity" || Mode == L"--accessibility-proxy-text" || Mode == L"--accessibility-virtual-report" ||
				Mode == L"--accessibility-grid-selection" || Mode == L"--accessibility-item-input" || Mode == L"--accessibility-custom-report" ||
				Mode == L"--accessibility-write-edit") &&
			Count == 3)
		{
			wchar_t* End = nullptr;
			const auto Value = std::wcstoull(Arguments[2], &End, 10);
			if (End == Arguments[2] || *End || !Value)
				throw std::invalid_argument("Identity client requires a window handle.");
			return Windows::AccessibilityIdentity(reinterpret_cast<HWND>(static_cast<std::uintptr_t>(Value)), Mode);
		}
		if (Mode == L"--accessibility-sent-sender" && Count == 7)
		{
			return Windows::AccessibilitySentSender(reinterpret_cast<HWND>(static_cast<std::uintptr_t>(std::stoull(Arguments[2]))),
				static_cast<DWORD>(std::stoul(Arguments[3])), static_cast<UINT>(std::stoul(Arguments[4])),
				static_cast<WPARAM>(std::stoull(Arguments[5])), static_cast<UINT>(std::stoul(Arguments[6])));
		}
		if (Mode == L"--trend-batch-memory" && (Count == 4 || Count == 5))
		{
			const auto Frames = std::to_string(std::stoi(Arguments[2]));
			const std::wstring_view Name = Arguments[3];
			if (Name != L"aliased" && Name != L"antialiased")
				throw std::invalid_argument("Expected aliased or antialiased for the trend batch probe.");
			const auto Dpi = std::to_string(Count == 5 ? std::stoi(Arguments[4]) : 96);
			return Invoke(
				Windows::Entry, { "dcl_tests", "trend-batch-memory", Frames.c_str(), Name == L"aliased" ? "aliased" : "antialiased", Dpi.c_str() });
		}
		if (Mode == L"--termination-capture-proof" && Count == 2)
		{
			TestTerminationCaptureProof();
		}
		Work = Fs::path(DCL_TEST_WORK_ROOT) / L"manual";
		for (int I = 2; I + 1 < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--work-root")
				Work = Fs::absolute(Arguments[++I]);
		if (Mode == L"--list")
		{
			for (const auto& S : Scenarios)
				std::printf("%s%s\n", S.Name, S.Deferred ? " [deferred]" : "");
			return 0;
		}
		for (int I = 2; I + 1 < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--codec-first")
			{
				const std::wstring_view Name = Arguments[++I];
				CodecFirst.clear();
				CodecFirst.reserve(Name.size());
				for (const auto C : Name)
				{
					if (C > 127)
						throw std::invalid_argument("Codec case name must be ASCII.");
					CodecFirst.push_back(static_cast<char>(C));
				}
			}
		for (int I = 2; I < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--toolbar-action-gate")
				Bars::SetToolbarActionGate();
		for (int I = 2; I < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--popup-menu-gate")
				Bars::SetContextMenuGate();
		for (int I = 2; I < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--status-bar-gate")
				Bars::SetStatusBarGate();
		for (int I = 2; I < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--design-layout-gate")
			{
				Bars::SetDesignLayoutGate();
				GeneratedRuntime::SetDesignLayoutGate();
			}
		for (int I = 2; I < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--splitter-gate")
				Bars::SetSplitterGate();
		for (int I = 2; I < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--theme-context-gate")
				Windows::SetThemeContextGate();
		for (int I = 2; I < Count; ++I)
			if (std::wstring_view(Arguments[I]) == L"--scoped-disconnection-gate")
				Windows::SetScopedDisconnectionGate();
		Fs::create_directories(Work);
		if (Mode == L"--scenario" && Count >= 3)
		{
			for (int I = 2; I < Count && !std::wstring_view(Arguments[I]).starts_with(L"--"); ++I)
			{
				const std::wstring Name = Arguments[I];
				const auto Scenario = std::find_if(Scenarios.begin(), Scenarios.end(),
					[&](const auto& S)
					{
						return std::wstring(S.Name, S.Name + std::char_traits<char>::length(S.Name)) == Name;
					});
				if (Scenario == Scenarios.end())
					return 2;
				if (!Execute(*Scenario))
					return 1;
			}
			return 0;
		}
		if (Mode == L"--file-dialog-configuration-proof" && Count == 2)
		{
			const TScenario Proof{ "file_dialog_configuration_proof", "FileDialogs", &FileDialogs::NativeConfigurationProof };
			return Execute(Proof) ? 0 : 1;
		}
		if (Mode == L"--question-proof")
		{
			const TScenario Proof{ "designer_shell_native_question", "DesignerShell", +[]() -> int
				{
					return Invoke(DesignerShell::Entry, { L"dcl_tests", L"native_question", (Work / L"designer-shell").wstring() });
				} };
			return Execute(Proof) ? 0 : 1;
		}
		if (Mode == L"--popup-capture" && Count == 3)
			return DesignerShell::PopupCapture(Arguments[2]);
		if (Mode == L"--status-capture" && Count == 3)
			return DesignerShell::StatusCapture(Arguments[2]);
		if (Mode == L"--popup-print-diagnostic" && Count == 3)
			return DesignerShell::PopupCapture(Arguments[2], true);
		if (Mode == L"--toolbar-capture" && Count == 3)
			return DesignerShell::ToolbarCapture(Arguments[2]);
		if (Mode == L"--image-capture" && Count == 3)
			return DesignerShell::ImageCapture(Arguments[2]);
		if (Mode == L"--editor-capture" && Count == 3)
			return OnPrivateDesktop(
				[&]
				{
					return DesignerShell::EditorCapture(Arguments[2]);
				});
		if (Mode == L"--context-capture" && Count == 3)
			return DesignerShell::ContextCapture(Arguments[2]);
		if (Mode == L"--combo-capture" && Count == 3)
			return DesignerShell::ComboCapture(Arguments[2]);
		if (Mode == L"--menu-capture" && Count == 3)
			return DesignerShell::MenuCapture(Arguments[2]);
		if (Mode == L"--action-capture" && Count == 3)
			return DesignerShell::ActionCapture(Arguments[2]);
		if (Mode == L"--list-capture" && Count == 3)
			return DesignerShell::ListCapture(Arguments[2]);
		if (Mode == L"--text-edit-capture" && Count == 3)
			return DesignerShell::TextEditCapture(Arguments[2]);
		if (Mode == L"--text-edit-state-check" && Count == 2)
			return DesignerShell::TextEditStateCheck();
		if (Mode == L"--layout-capture" && Count == 3)
			return DesignerShell::LayoutCapture(Arguments[2]);
		if (Mode == L"--toolbox-capture" && Count == 3)
			return OnPrivateDesktop(
				[&]
				{
					return DesignerShell::ToolboxCapture(Arguments[2]);
				});
		if (Mode == L"--inspector-capture" && Count == 3)
			return DesignerShell::InspectorCapture(Arguments[2]);
		if (Mode == L"--catalog-theme-capture" && Count == 4)
			return OnPrivateDesktop(
				[&]
				{
					const std::wstring_view Scheme(Arguments[2]);
					if (Scheme != L"light" && Scheme != L"dark")
						return 2;
					TFixtureRunScope Fixtures;
					Dcl::TUiContext Ui;
					Dcl::TApplication App(Ui);
					App.ColorMode = Scheme == L"dark" ? Dcl::TColorMode::Dark : Dcl::TColorMode::Light;
					return Invoke(DesignerShell::Entry, { L"dcl_tests", L"catalog_capture", std::wstring(Arguments[3]) });
				});
		if (Mode == L"--color-mode-capture" && Count == 3)
			return VisualStyles::ColorModes(Arguments[2]);
		if (Mode == L"--dock-capture" && Count == 3)
			return Docking::Capture(Arguments[2]);
		if (Mode == L"--move-capture" && Count == 3)
			return Gestures::MoveCapture(Arguments[2]);
		if (Mode == L"--example-workflows" && Count >= 7)
		{
			if (GeneratedProcess::LoadedWorkflow(Arguments[2], Arguments[5]))
				return 1;
			if (Invoke(GeneratedProcess::Entry, { L"dcl_tests", L"runtime", Arguments[3], Arguments[6] }))
				return 1;
			return GeneratedProcess::RoundTripWorkflow(Arguments[4], Work / L"form-roundtrip-tests");
		}
		if (Mode == L"--in-process" || (Mode == L"--suite" && Count >= 3))
		{
			bool Found = false;
			for (const auto& S : Scenarios)
			{
				if (S.Deferred || (Mode == L"--suite" && Suite(S) != Arguments[2]))
					continue;
				Found = true;
				if (!Execute(S))
					return 1;
			}
			return Found ? 0 : 2;
		}
		return 2;
	}
	catch (const std::exception& E)
	{
		std::fprintf(stderr, "FAIL runner: %s\n", E.what());
		return 1;
	}
}

int wmain(int Count, wchar_t** Arguments)
{
	Dcl::Tests::QuietDialogs();
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
	_set_abort_behavior(0, _CALL_REPORTFAULT);
#ifdef _DEBUG
	for (const int Report : { _CRT_WARN, _CRT_ERROR, _CRT_ASSERT })
	{
		_CrtSetReportMode(Report, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(Report, _CRTDBG_FILE_STDERR);
	}
#endif

	InstallTestTerminationCapture();
	if ((Count == 3 &&
			(std::wstring_view(Arguments[1]) == L"--accessibility-identity" || std::wstring_view(Arguments[1]) == L"--accessibility-proxy-text" ||
				std::wstring_view(Arguments[1]) == L"--accessibility-virtual-report" ||
				std::wstring_view(Arguments[1]) == L"--accessibility-grid-selection" ||
				std::wstring_view(Arguments[1]) == L"--accessibility-item-input" ||
				std::wstring_view(Arguments[1]) == L"--accessibility-custom-report" ||
				std::wstring_view(Arguments[1]) == L"--accessibility-write-edit")) ||
		(Count == 7 && std::wstring_view(Arguments[1]) == L"--accessibility-sent-sender"))
		return RunTestCommands(Count, Arguments);
	TTestClipboardScope Clipboard;
	int Result = 0;
	{
		TFixtureRunScope Fixtures;
		Result = RunTestCommands(Count, Arguments);
	}
	return Result;
}
