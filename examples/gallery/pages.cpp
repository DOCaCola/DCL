#include "pages.hpp"
#include "document_search.hpp"
#include "external_drag.hpp"
#include <dcl/windows_scrolling.hpp>
#include "Buttons.hpp"
#include "TextInput.hpp"
#include "Lists.hpp"
#include "Pickers.hpp"
#include "Panels.hpp"
#include "SplitContainer.hpp"
#include "DateTime.hpp"
#include "Ranges.hpp"
#include "LabelsLinks.hpp"
#include "Hints.hpp"
#include "DragDrop.hpp"
#include "PagesTabs.hpp"
#include "Layouts.hpp"
#include "ScrollBoxes.hpp"
#include "Frames.hpp"
#include "Groups.hpp"
#include "ListViews.hpp"
#include "TreeViews.hpp"
#include "Grids.hpp"
#include "Editors.hpp"
#include "PropertyGrid.hpp"
#include "ValueEditor.hpp"
#include "DataGridRows.hpp"
#include "DataGridColumns.hpp"
#include "DataGridFilter.hpp"
#include "DataGridTree.hpp"
#include "DataGridEditing.hpp"
#include "DataGridAppearance.hpp"
#include "DataGridStored.hpp"
#include "NativeMenus.hpp"
#include "ActionMenus.hpp"
#include "Toolbars.hpp"
#include "Ribbon.hpp"
#include "WindowsForms.hpp"
#include "DataModules.hpp"
#include "SharedImages.hpp"
#include "PriorityGuide.hpp"
#include "TaskDialogs.hpp"
#include "CommonDialogs.hpp"
#include "FileLists.hpp"
#include "Printing.hpp"
#include "FindReplace.hpp"
#include "Images.hpp"
#include "Painting.hpp"
#include "Trends.hpp"
#include "Animation.hpp"
#include "MediaPlayer.hpp"
#include "Timers.hpp"
#include "Dispatch.hpp"
#include "Tray.hpp"
#include "Taskbar.hpp"
#include "OleDocument.hpp"
#include "Docking.hpp"
#include "Gestures.hpp"
#include "Keyboard.hpp"
#include "Web.hpp"
#include "AppSamples.hpp"
#include "GallerySources.hpp"
#include "PageIndex/Buttons.hpp"
#include "PageIndex/TextInput.hpp"
#include "PageIndex/Lists.hpp"
#include "PageIndex/Pickers.hpp"
#include "PageIndex/DateTime.hpp"
#include "PageIndex/Ranges.hpp"
#include "PageIndex/LabelsLinks.hpp"
#include "PageIndex/Hints.hpp"
#include "PageIndex/DragDrop.hpp"
#include "PageIndex/Panels.hpp"
#include "PageIndex/SplitContainer.hpp"
#include "PageIndex/PagesTabs.hpp"
#include "PageIndex/Layouts.hpp"
#include "PageIndex/ScrollBoxes.hpp"
#include "PageIndex/Frames.hpp"
#include "PageIndex/Groups.hpp"
#include "PageIndex/ListViews.hpp"
#include "PageIndex/TreeViews.hpp"
#include "PageIndex/Grids.hpp"
#include "PageIndex/Editors.hpp"
#include "PageIndex/PropertyGrid.hpp"
#include "PageIndex/ValueEditor.hpp"
#include "PageIndex/DataGridRows.hpp"
#include "PageIndex/DataGridColumns.hpp"
#include "PageIndex/DataGridFilter.hpp"
#include "PageIndex/DataGridTree.hpp"
#include "PageIndex/DataGridEditing.hpp"
#include "PageIndex/DataGridAppearance.hpp"
#include "PageIndex/DataGridStored.hpp"
#include "PageIndex/NativeMenus.hpp"
#include "PageIndex/ActionMenus.hpp"
#include "PageIndex/Toolbars.hpp"
#include "PageIndex/Ribbon.hpp"
#include "PageIndex/TaskDialogs.hpp"
#include "PageIndex/CommonDialogs.hpp"
#include "PageIndex/FileLists.hpp"
#include "PageIndex/Printing.hpp"
#include "PageIndex/FindReplace.hpp"
#include "PageIndex/Images.hpp"
#include "PageIndex/Painting.hpp"
#include "PageIndex/Trends.hpp"
#include "PageIndex/Animation.hpp"
#include "PageIndex/MediaPlayer.hpp"
#include "PageIndex/WindowsForms.hpp"
#include "PageIndex/DataModules.hpp"
#include "PageIndex/Timers.hpp"
#include "PageIndex/Dispatch.hpp"
#include "PageIndex/Tray.hpp"
#include "PageIndex/Taskbar.hpp"
#include "PageIndex/OleDocument.hpp"
#include "PageIndex/Docking.hpp"
#include "PageIndex/Gestures.hpp"
#include "PageIndex/Keyboard.hpp"
#include "PageIndex/Web.hpp"
#include "PageIndex/AppSamples.hpp"
#include "../../src/platform/windows/command_glyphs.hpp"
#include "../../src/platform/windows/tray_icon_test_access.hpp"
#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_color_mode.hpp>
#include <dcl/windows_pickers.hpp>
#include <dcl/windows_popup_edits.hpp>
#include <format>
#include "../../src/platform/windows/utf_conversion.hpp"
#include <algorithm>
#include <sstream>
#include <thread>
#include <cmath>
#include <dcl/windows_ribbon.hpp>
#include <dcl/windows_application_events.hpp>
#include <dcl/windows_taskbar.hpp>
#include <psapi.h>
#include <chrono>

namespace Gallery
{
	using Dcl::Detail::Wide;

	namespace
	{
#include "pages/Buttons.cpp.inc"
#include "pages/TextInput.cpp.inc"
#include "pages/Lists.cpp.inc"
#include "pages/Pickers.cpp.inc"
#include "pages/Panels.cpp.inc"
#include "pages/SplitContainer.cpp.inc"
#include "pages/DateTime.cpp.inc"
#include "pages/Ranges.cpp.inc"
#include "pages/LabelsLinks.cpp.inc"
#include "pages/Hints.cpp.inc"
#include "pages/DragDrop.cpp.inc"
#include "pages/PagesTabs.cpp.inc"
#include "pages/Layouts.cpp.inc"
#include "pages/ScrollBoxes.cpp.inc"
#include "pages/Frames.cpp.inc"
#include "pages/Groups.cpp.inc"
#include "pages/ListViews.cpp.inc"
#include "pages/TreeViews.cpp.inc"
#include "pages/Grids.cpp.inc"
#include "pages/Editors.cpp.inc"
#include "pages/PropertyGrid.cpp.inc"
#include "pages/ValueEditor.cpp.inc"
#include "pages/DataGridRows.cpp.inc"
#include "pages/DataGridColumns.cpp.inc"
#include "pages/DataGridFilter.cpp.inc"
#include "pages/DataGridTree.cpp.inc"
#include "pages/DataGridEditing.cpp.inc"
#include "pages/DataGridAppearance.cpp.inc"
#include "pages/DataGridStored.cpp.inc"

#include "pages/NativeMenus.cpp.inc"
#include "pages/ActionMenus.cpp.inc"
#include "pages/Toolbars.cpp.inc"
#include "pages/Ribbon.cpp.inc"
#include "pages/WindowsForms.cpp.inc"
#include "pages/DataModules.cpp.inc"
#include "pages/TaskDialogs.cpp.inc"
#include "pages/CommonDialogs.cpp.inc"
#include "pages/FileLists.cpp.inc"
#include "pages/Printing.cpp.inc"
#include "pages/FindReplace.cpp.inc"
#include "pages/Images.cpp.inc"
#include "pages/Painting.cpp.inc"
#include "pages/Trends.cpp.inc"
#include "pages/Animation.cpp.inc"
#include "pages/MediaPlayer.cpp.inc"
#include "pages/Timers.cpp.inc"
#include "pages/Dispatch.cpp.inc"
#include "pages/Tray.cpp.inc"
#include "pages/Taskbar.cpp.inc"
#include "pages/OleDocument.cpp.inc"
#include "pages/Docking.cpp.inc"
#include "pages/Gestures.cpp.inc"
#include "pages/Keyboard.cpp.inc"
#include "pages/Web.cpp.inc"
#include "pages/AppSamples.cpp.inc"

		HWND FindDialog()
		{
			HWND dialog = nullptr;
			EnumThreadWindows(
				GetCurrentThreadId(),
				[](HWND window, LPARAM found)
				{
					wchar_t name[8]{};
					if (!IsWindowVisible(window) || !GetClassNameW(window, name, 8) || std::wstring_view(name) != L"#32770")
						return TRUE;
					*reinterpret_cast<HWND*>(found) = window;
					return FALSE;
				},
				reinterpret_cast<LPARAM>(&dialog));
			return dialog;
		}

		// Runs an answer from inside the modal loop of the dialog being verified once its condition holds, as a user would.
		void AnswerWhen(std::function<bool()> ready, std::function<void()> answer)
		{
			static thread_local std::function<bool()> condition;
			static thread_local std::function<void()> pending;
			condition = std::move(ready);
			pending = std::move(answer);
			const auto poll = [](HWND, UINT, UINT_PTR timer, DWORD)
			{
				if (!condition())
					return;
				KillTimer(nullptr, timer);
				// The answer may queue the next one.
				auto run = std::move(pending);
				run();
			};
			if (!SetTimer(nullptr, 0, 50, poll))
				throw std::system_error(GetLastError(), std::system_category(), "Start dialog answer timer");
		}

		void AnswerNextDialog(std::function<void(HWND)> answer)
		{
			AnswerWhen(
				[]
				{
					return FindDialog() != nullptr;
				},
				[answer = std::move(answer)]
				{
					answer(FindDialog());
				});
		}

#include "pages/Buttons.verify.inc"
#include "pages/TextInput.verify.inc"
#include "pages/Lists.verify.inc"
#include "pages/Pickers.verify.inc"
#include "pages/Panels.verify.inc"
#include "pages/SplitContainer.verify.inc"
#include "pages/DateTime.verify.inc"
#include "pages/Ranges.verify.inc"
#include "pages/LabelsLinks.verify.inc"
#include "pages/Hints.verify.inc"
#include "pages/DragDrop.verify.inc"
#include "pages/PagesTabs.verify.inc"
#include "pages/Layouts.verify.inc"
#include "pages/ScrollBoxes.verify.inc"
#include "pages/Frames.verify.inc"
#include "pages/Groups.verify.inc"
#include "pages/ListViews.verify.inc"
#include "pages/TreeViews.verify.inc"
#include "pages/Grids.verify.inc"
#include "pages/Editors.verify.inc"
#include "pages/PropertyGrid.verify.inc"
#include "pages/ValueEditor.verify.inc"
#include "pages/DataGridRows.verify.inc"
#include "pages/DataGridColumns.verify.inc"
#include "pages/DataGridFilter.verify.inc"
#include "pages/DataGridTree.verify.inc"
#include "pages/DataGridEditing.verify.inc"
#include "pages/DataGridAppearance.verify.inc"
#include "pages/DataGridStored.verify.inc"
#include "pages/NativeMenus.verify.inc"
#include "pages/ActionMenus.verify.inc"
#include "pages/Toolbars.verify.inc"
#include "pages/Ribbon.verify.inc"
#include "pages/WindowsForms.verify.inc"
#include "pages/DataModules.verify.inc"
#include "pages/TaskDialogs.verify.inc"
#include "pages/CommonDialogs.verify.inc"
#include "pages/FileLists.verify.inc"
#include "pages/Printing.verify.inc"
#include "pages/FindReplace.verify.inc"
#include "pages/Images.verify.inc"
#include "pages/Painting.verify.inc"
#include "pages/Trends.verify.inc"
#include "pages/Animation.verify.inc"
#include "pages/MediaPlayer.verify.inc"
#include "pages/Timers.verify.inc"
#include "pages/Dispatch.verify.inc"
#include "pages/Tray.verify.inc"
#include "pages/Taskbar.verify.inc"
#include "pages/OleDocument.verify.inc"
#include "pages/Docking.verify.inc"
#include "pages/Gestures.verify.inc"
#include "pages/Keyboard.verify.inc"
#include "pages/Web.verify.inc"

		template<class TAdapter>
		TPageEntry Page(
			const TPageIndex& index, TLoadedForm (*load)(TUiContext&, const TCompiledFormLoadOptions&), TAdapter adapter, const char* handlers)
		{
			TPageEntry entry;
			entry.Category = index.Category;
			entry.Title = index.Title;
			entry.Description = index.Description;
			entry.Name = index.Name;
			entry.Terms.assign(index.Terms.begin(), index.Terms.end());
			entry.Tags.assign(index.Tags.begin(), index.Tags.end());
			for (const auto piece : index.FormSource)
				entry.FormSource += piece;
			entry.HandlerSource = handlers;
			entry.Load = [load, adapter](TUiContext& ui)
			{
				TCompiledFormLoadOptions options;
				options.RuntimeAdapter = &adapter;
				return load(ui, options);
			};
			return entry;
		}

		// Shown above the code of every page.
		constexpr std::string_view CodeIntroduction =
			"// Each Gallery page is a frame class derived from TExamplePage (pages.hpp).\n"
			"// Demo<T>(name) returns a control of the example area, Control<T>(path) any control of the page.\n"
			"// Log(sender, event, details) adds a row to the event log, and OptionChecked() reads the\n"
			"// Options check box. HostForm() is the Gallery window that owns dialogs and popups.\n\n";

		void SourceText(TRichEdit& edit, const std::string& text)
		{
			const auto wide = Wide(text);
			std::vector<std::wstring_view> lines;
			std::wstring_view rest(wide);
			while (!rest.empty())
			{
				const auto next = rest.find(L'\n');
				auto line = rest.substr(0, next);
				if (line.ends_with(L'\r'))
					line.remove_suffix(1);
				lines.push_back(line);
				if (next == rest.npos)
					break;
				rest.remove_prefix(next + 1);
			}
			edit.SetLines(TStringList(lines));
		}
	} // namespace

	TLoadedForm LoadSharedImages(TUiContext& ui)
	{
		const auto adapter = DclForm_SharedImages::MakeAdapter<TSharedImages>();
		TCompiledFormLoadOptions options;
		options.RuntimeAdapter = &adapter;
		return DclForm_SharedImages::Load(ui, options);
	}

	std::vector<TPageEntry> PageCatalog()
	{
		return { Page(PageIndex::Buttons, DclForm_Buttons::Load, DclForm_Buttons::MakeAdapter<TButtonsPageCheck>(), Sources::Buttons),
			Page(PageIndex::TextInput, DclForm_TextInput::Load, DclForm_TextInput::MakeAdapter<TTextInputPageCheck>(), Sources::TextInput),
			Page(PageIndex::Lists, DclForm_Lists::Load, DclForm_Lists::MakeAdapter<TListsPageCheck>(), Sources::Lists),
			Page(PageIndex::Pickers, DclForm_Pickers::Load, DclForm_Pickers::MakeAdapter<TPickersPageCheck>(), Sources::Pickers),
			Page(PageIndex::DateTime, DclForm_DateTime::Load, DclForm_DateTime::MakeAdapter<TDateTimePageCheck>(), Sources::DateTime),
			Page(PageIndex::Ranges, DclForm_Ranges::Load, DclForm_Ranges::MakeAdapter<TRangesPageCheck>(), Sources::Ranges),
			Page(PageIndex::LabelsLinks, DclForm_LabelsLinks::Load, DclForm_LabelsLinks::MakeAdapter<TLabelsLinksPageCheck>(), Sources::LabelsLinks),
			Page(PageIndex::Hints, DclForm_Hints::Load, DclForm_Hints::MakeAdapter<THintsPageCheck>(), Sources::Hints),
			Page(PageIndex::DragDrop, DclForm_DragDrop::Load, DclForm_DragDrop::MakeAdapter<TDragDropPageCheck>(), Sources::DragDrop),
			Page(PageIndex::Panels, DclForm_Panels::Load, DclForm_Panels::MakeAdapter<TPanelsPageCheck>(), Sources::Panels),
			Page(PageIndex::SplitContainer, DclForm_SplitContainer::Load, DclForm_SplitContainer::MakeAdapter<TSplitContainerPageCheck>(),
				Sources::SplitContainer),
			Page(PageIndex::PagesTabs, DclForm_PagesTabs::Load, DclForm_PagesTabs::MakeAdapter<TPagesTabsPageCheck>(), Sources::PagesTabs),
			Page(PageIndex::Layouts, DclForm_Layouts::Load, DclForm_Layouts::MakeAdapter<TLayoutsPageCheck>(), Sources::Layouts),
			Page(PageIndex::ScrollBoxes, DclForm_ScrollBoxes::Load, DclForm_ScrollBoxes::MakeAdapter<TScrollBoxesPageCheck>(), Sources::ScrollBoxes),
			Page(PageIndex::Frames, DclForm_Frames::Load, DclForm_Frames::MakeAdapter<TFramesPageCheck>(), Sources::Frames),
			Page(PageIndex::Groups, DclForm_Groups::Load, DclForm_Groups::MakeAdapter<TGroupsPageCheck>(), Sources::Groups),
			Page(PageIndex::ListViews, DclForm_ListViews::Load, DclForm_ListViews::MakeAdapter<TListViewsPageCheck>(), Sources::ListViews),
			Page(PageIndex::TreeViews, DclForm_TreeViews::Load, DclForm_TreeViews::MakeAdapter<TTreeViewsPageCheck>(), Sources::TreeViews),
			Page(PageIndex::Grids, DclForm_Grids::Load, DclForm_Grids::MakeAdapter<TGridsPageCheck>(), Sources::Grids),
			Page(PageIndex::Editors, DclForm_Editors::Load, DclForm_Editors::MakeAdapter<TEditorsPageCheck>(), Sources::Editors),
			Page(PageIndex::PropertyGrid, DclForm_PropertyGrid::Load, DclForm_PropertyGrid::MakeAdapter<TPropertyGridPageCheck>(),
				Sources::PropertyGrid),
			Page(PageIndex::ValueEditor, DclForm_ValueEditor::Load, DclForm_ValueEditor::MakeAdapter<TValueEditorPageCheck>(), Sources::ValueEditor),
			Page(PageIndex::DataGridRows, DclForm_DataGridRows::Load, DclForm_DataGridRows::MakeAdapter<TDataGridRowsPageCheck>(),
				Sources::DataGridRows),
			Page(PageIndex::DataGridColumns, DclForm_DataGridColumns::Load, DclForm_DataGridColumns::MakeAdapter<TDataGridColumnsPageCheck>(),
				Sources::DataGridColumns),
			Page(PageIndex::DataGridFilter, DclForm_DataGridFilter::Load, DclForm_DataGridFilter::MakeAdapter<TDataGridFilterPageCheck>(),
				Sources::DataGridFilter),
			Page(PageIndex::DataGridTree, DclForm_DataGridTree::Load, DclForm_DataGridTree::MakeAdapter<TDataGridTreePageCheck>(),
				Sources::DataGridTree),
			Page(PageIndex::DataGridEditing, DclForm_DataGridEditing::Load, DclForm_DataGridEditing::MakeAdapter<TDataGridEditingPageCheck>(),
				Sources::DataGridEditing),
			Page(PageIndex::DataGridAppearance, DclForm_DataGridAppearance::Load,
				DclForm_DataGridAppearance::MakeAdapter<TDataGridAppearancePageCheck>(), Sources::DataGridAppearance),
			Page(PageIndex::DataGridStored, DclForm_DataGridStored::Load, DclForm_DataGridStored::MakeAdapter<TDataGridStoredPageCheck>(),
				Sources::DataGridStored),
			Page(PageIndex::NativeMenus, DclForm_NativeMenus::Load, DclForm_NativeMenus::MakeAdapter<TNativeMenusPageCheck>(), Sources::NativeMenus),
			Page(PageIndex::ActionMenus, DclForm_ActionMenus::Load, DclForm_ActionMenus::MakeAdapter<TActionMenusPageCheck>(), Sources::ActionMenus),
			Page(PageIndex::Toolbars, DclForm_Toolbars::Load, DclForm_Toolbars::MakeAdapter<TToolbarsPageCheck>(), Sources::Toolbars),
			Page(PageIndex::Ribbon, DclForm_Ribbon::Load, DclForm_Ribbon::MakeAdapter<TRibbonPageCheck>(), Sources::Ribbon),
			Page(PageIndex::TaskDialogs, DclForm_TaskDialogs::Load, DclForm_TaskDialogs::MakeAdapter<TTaskDialogsPageCheck>(), Sources::TaskDialogs),
			Page(PageIndex::CommonDialogs, DclForm_CommonDialogs::Load, DclForm_CommonDialogs::MakeAdapter<TCommonDialogsPageCheck>(),
				Sources::CommonDialogs),
			Page(PageIndex::FileLists, DclForm_FileLists::Load, DclForm_FileLists::MakeAdapter<TFileListsPageCheck>(), Sources::FileLists),
			Page(PageIndex::Printing, DclForm_Printing::Load, DclForm_Printing::MakeAdapter<TPrintingPageCheck>(), Sources::Printing),
			Page(PageIndex::FindReplace, DclForm_FindReplace::Load, DclForm_FindReplace::MakeAdapter<TFindReplacePageCheck>(), Sources::FindReplace),
			Page(PageIndex::Images, DclForm_Images::Load, DclForm_Images::MakeAdapter<TImagesPageCheck>(), Sources::Images),
			Page(PageIndex::Painting, DclForm_Painting::Load, DclForm_Painting::MakeAdapter<TPaintingPageCheck>(), Sources::Painting),
			Page(PageIndex::Trends, DclForm_Trends::Load, DclForm_Trends::MakeAdapter<TTrendsPageCheck>(), Sources::Trends),
			Page(PageIndex::Animation, DclForm_Animation::Load, DclForm_Animation::MakeAdapter<TAnimationPageCheck>(), Sources::Animation),
			Page(PageIndex::MediaPlayer, DclForm_MediaPlayer::Load, DclForm_MediaPlayer::MakeAdapter<TMediaPlayerPageCheck>(), Sources::MediaPlayer),
			Page(PageIndex::WindowsForms, DclForm_WindowsForms::Load, DclForm_WindowsForms::MakeAdapter<TWindowsFormsPageCheck>(),
				Sources::WindowsForms),
			Page(PageIndex::DataModules, DclForm_DataModules::Load, DclForm_DataModules::MakeAdapter<TDataModulesPageCheck>(), Sources::DataModules),
			Page(PageIndex::Timers, DclForm_Timers::Load, DclForm_Timers::MakeAdapter<TTimersPageCheck>(), Sources::Timers),
			Page(PageIndex::Dispatch, DclForm_Dispatch::Load, DclForm_Dispatch::MakeAdapter<TDispatchPageCheck>(), Sources::Dispatch),
			Page(PageIndex::Tray, DclForm_Tray::Load, DclForm_Tray::MakeAdapter<TTrayPageCheck>(), Sources::Tray),
			Page(PageIndex::Taskbar, DclForm_Taskbar::Load, DclForm_Taskbar::MakeAdapter<TTaskbarPageCheck>(), Sources::Taskbar),
			Page(PageIndex::OleDocument, DclForm_OleDocument::Load, DclForm_OleDocument::MakeAdapter<TOleDocumentPageCheck>(), Sources::OleDocument),
			Page(PageIndex::Docking, DclForm_Docking::Load, DclForm_Docking::MakeAdapter<TDockingPageCheck>(), Sources::Docking),
			Page(PageIndex::Gestures, DclForm_Gestures::Load, DclForm_Gestures::MakeAdapter<TGesturesPageCheck>(), Sources::Gestures),
			Page(PageIndex::Keyboard, DclForm_Keyboard::Load, DclForm_Keyboard::MakeAdapter<TKeyboardPageCheck>(), Sources::Keyboard),
			Page(PageIndex::Web, DclForm_Web::Load, DclForm_Web::MakeAdapter<TWebPageCheck>(), Sources::Web),
			Page(PageIndex::AppSamples, DclForm_AppSamples::Load, DclForm_AppSamples::MakeAdapter<TAppSamplesPage>(), Sources::AppSamples) };
	}

	bool TPageEntry::Matches(std::wstring_view query) const
	{
		std::wistringstream words{ std::wstring(query) };
		for (std::wstring word; words >> word;)
		{
			const bool tag = word.starts_with(L'#');
			if (tag)
				word.erase(0, 1);
			const auto match = [&](const std::wstring& value)
			{
				return word.empty() ||
					FindStringOrdinal(tag ? FIND_STARTSWITH : FIND_FROMSTART, value.data(), static_cast<int>(value.size()), word.data(),
						static_cast<int>(word.size()), TRUE) >= 0;
			};
			if (!std::ranges::any_of(Tags, match) && (tag || !std::ranges::any_of(Terms, match)))
				return false;
		}
		return true;
	}

	TForm& TExamplePage::HostForm()
	{
		TWinControl* root = this;
		while (root->GetParent())
			root = root->GetParent();
		return dynamic_cast<TForm&>(*root);
	}

	TPixelPoint TExamplePage::Below(TWinControl& control)
	{
		RECT r{};
		if (!GetWindowRect(control.GetHandle(), &r))
			throw std::system_error(GetLastError(), std::system_category(), "Read popup anchor");
		return { r.left, r.bottom };
	}

	void TExamplePage::TurnWheel(HWND window, double notches)
	{
		RECT r{};
		GetWindowRect(window, &r);
		const auto delta = static_cast<short>(std::lround(-notches * WHEEL_DELTA));
		SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, delta), MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2));
	}

	// A sixth of a notch moves a smooth grid by pixels and leaves the first row partly hidden, and a key that moves to the
	// first row brings it fully back. Without smooth scrolling the same turn waits for the rest of the notch, which then
	// moves three whole rows.
	COLORREF TExamplePage::PaintedColor(HWND window, POINT point)
	{
		RECT client{};
		GetClientRect(window, &client);
		BITMAPINFO info{};
		info.bmiHeader = { sizeof(BITMAPINFOHEADER), client.right, -client.bottom, 1, 32, BI_RGB };
		void* bits = nullptr;
		const auto bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
		const auto memory = CreateCompatibleDC(nullptr);
		const auto old = SelectObject(memory, bitmap);
		SendMessageW(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(memory), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
		const auto pixel = static_cast<const DWORD*>(bits)[point.y * client.right + point.x];
		SelectObject(memory, old);
		DeleteDC(memory);
		DeleteObject(bitmap);
		return RGB(GetBValue(pixel), GetGValue(pixel), GetRValue(pixel));
	}

	void TExamplePage::VerifySmoothScroll(TDataGrid& grid, TGridCoord start, UINT key)
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		const auto window = grid.GetHandle();
		const int column = start.Col;
		const auto dataTop = [&]
		{
			return grid.CellRect({ column, -1 }).bottom;
		};
		const auto clickOption = [this]
		{
			SendMessageW(Control<TWinControl>("Views.Example.Options.SmoothScroll").GetHandle(), BM_CLICK, 0, 0);
		};
		expect(grid.SmoothScroll == TDataGridScrollMode::Both && Control<TCheckBox>("Views.Example.Options.SmoothScroll").Checked,
			"The grid does not store smooth scrolling");
		grid.TopRow = 0;
		grid.SelectCell(start);
		TurnWheel(window, 1.0 / 6);
		const auto first = grid.CellRect({ column, 0 });
		expect(
			grid.TopRow == 0 && first.top < dataTop() && first.bottom > dataTop(), "Part of a wheel notch did not leave the first row partly hidden");
		SendMessageW(window, WM_KEYDOWN, key, 0);
		SendMessageW(window, WM_KEYUP, key, 0xC0000001);
		expect(grid.GetCurrentCell().Row == 0 && grid.CellRect({ column, 0 }).top == dataTop(),
			"The keyboard did not bring the partly hidden row into view");

		clickOption();
		expect(grid.SmoothScroll == TDataGridScrollMode::None && LoggedDetails == L"Scrolling by whole rows",
			"The option did not turn smooth scrolling off");
		TurnWheel(window, 1.0 / 6);
		expect(grid.TopRow == 0 && grid.CellRect({ column, 0 }).top == dataTop(), "Part of a notch moved a grid that scrolls by whole rows");
		TurnWheel(window, 5.0 / 6);
		expect(grid.TopRow == 3 && grid.CellRect({ column, 3 }).top == dataTop(), "A whole notch did not move three whole rows");
		clickOption();
		expect(grid.SmoothScroll == TDataGridScrollMode::Both && LoggedDetails == L"Smooth scrolling by pixels",
			"The option did not turn smooth scrolling back on");
	}

	bool TExamplePage::OptionChecked()
	{
		return Control<TCheckBox>("Views.Example.Options.Option").Checked;
	}

	void TExamplePage::Log(TComponent& sender, std::wstring_view event, std::wstring_view details)
	{
		LoggedDetails = details;
		++LoggedCount;
		if (Logger)
			Logger(sender, event, details);
	}

	void TExamplePage::OpenSample(std::string_view name)
	{
		SampleOpener(name);
	}

	void TExamplePage::Connect(
		const TPageEntry& page, TLog log, std::function<void(std::wstring)> search, std::function<void(std::string_view)> openSample)
	{
		Logger = std::move(log);
		SampleOpener = std::move(openSample);
		ConfigureExample();
		Control<TLinkLabel>("Tags").GetOnLinkClick().BindRuntime(*this,
			[search = std::move(search)](TComponent&, const std::wstring& tag, TSysLinkType)
			{
				search(L"#" + tag);
			});
		SourceText(Control<TRichEdit>("Views.FormSource.FormText"), page.FormSource);
		SourceText(Control<TRichEdit>("Views.CodeSource.CppText"), std::string(CodeIntroduction) + page.HandlerSource);
	}

	void TExamplePage::Place(TWinControl& host)
	{
		// Laid out at its stored size first, the frame places the example's controls where they were designed.
		Parent = &host;
		auto& demo = Control<TPanel>("Views.Example.Demo");
		demo.Realize();
		if (HasOptions())
			Control<TPanel>("Views.Example.Options").Realize();
		const int dpi = static_cast<int>(GetDpiForWindow(demo.GetHandle()));
		const auto logical = [dpi](int pixels)
		{
			return (pixels * 96 + dpi - 1) / dpi;
		};
		// The room a panel's visible controls need, measured the way a scroll box measures its range: a control that keeps its
		// place at the left or top edge counts with its far edge, a control aligned to the right or bottom adds its size, and
		// controls that stretch or follow the far edge give way to a smaller panel. In logical pixels, with the 8 pixel page
		// margin.
		const auto extent = [&logical](TPanel& panel)
		{
			int right = 0, bottom = 0, alignedWidth = 0, alignedHeight = 0;
			for (std::size_t index = 0; index < panel.GetControlCount(); ++index)
			{
				const auto& control = panel.GetControl(index);
				if (!control.Visible)
					continue;
				const auto placed = control.GetNativeBounds().value();
				const auto anchors = static_cast<unsigned>(control.Anchors);
				const auto keepsPlace = [anchors](TAnchors nearEdge, TAnchors farEdge)
				{
					return (anchors & (static_cast<unsigned>(nearEdge) | static_cast<unsigned>(farEdge))) == static_cast<unsigned>(nearEdge);
				};
				switch (control.Align)
				{
					case TAlign::None:
						if (keepsPlace(TAnchors::Left, TAnchors::Right))
							right = std::max(right, placed.Left + placed.Width);
						if (keepsPlace(TAnchors::Top, TAnchors::Bottom))
							bottom = std::max(bottom, placed.Top + placed.Height);
						break;
					case TAlign::Left:
						right = std::max(right, placed.Left + placed.Width);
						break;
					case TAlign::Top:
						bottom = std::max(bottom, placed.Top + placed.Height);
						break;
					case TAlign::Right:
						alignedWidth += placed.Width;
						break;
					case TAlign::Bottom:
						alignedHeight += placed.Height;
						break;
					case TAlign::Client:
						break;
				}
			}
			return std::pair{ logical(right + alignedWidth) + 8, logical(bottom + alignedHeight) + 8 };
		};
		// The example scrolls only when the window leaves it less room than its fixed controls need.
		const auto [demoWidth, demoHeight] = extent(demo);
		demo.MinWidth = demoWidth;
		demo.MinHeight = demoHeight;
		auto& sheet = Control<TTabSheet>("Views.Example");
		if (HasOptions())
		{
			// The options keep their column and scroll vertically when the event log leaves them too little height.
			auto& options = Control<TPanel>("Views.Example.Options");
			const int optionsHeight = extent(options).second;
			const int optionsWidth = std::get<TChildGeometry>(options.GetGeometry()).Width.value();
			auto& settings = sheet.Create<TScrollBox>();
			settings.BorderStyle = TBorderStyle::None;
			auto horizontal = settings.HorzScrollBar;
			horizontal.Visible = false;
			settings.HorzScrollBar = horizontal;
			settings.SetGeometry(TChildGeometry{ {}, optionsWidth + GetSystemMetricsForDpi(SM_CXVSCROLL, USER_DEFAULT_SCREEN_DPI), optionsHeight });
			settings.Align = TAlign::Right;
			options.Align = TAlign::None;
			options.SetGeometry(TChildGeometry{ {}, optionsWidth, optionsHeight });
			options.Parent = &settings;
			settings.Parent = &sheet;
		}
		auto& viewport = sheet.Create<TScrollBox>();
		viewport.BorderStyle = TBorderStyle::None;
		viewport.Align = TAlign::Client;
		demo.Parent = &viewport;
		viewport.Parent = &sheet;
		Align = TAlign::Client;
	}

	void TExamplePage::ToggleOption()
	{
		SendMessageW(Control<TCheckBox>("Views.Example.Options.Option").GetHandle(), BM_CLICK, 0, 0);
	}

	void TExamplePage::Verify()
	{
		auto& tabs = Control<TPageControl>("Views");
		const auto verify = [](bool ok)
		{
			if (!ok)
				throw std::logic_error("Gallery page template or option failed verification");
		};
		verify(tabs.GetPageCount() == 3 && !Control<TLabel>("Title").GetCaption().empty() && !Control<TLabel>("Description").GetCaption().empty() &&
			!Control<TLinkLabel>("Tags").GetCaption().empty() && Control<TPanel>("Header").GetHandle() &&
			Control<TPanel>("Views.Example.Demo").GetControlCount());
		VerifyExample();
		if (HasOptions())
		{
			const auto button = Control<TCheckBox>("Views.Example.Options.Option").GetHandle();
			verify(button && !OptionChecked() && !OptionApplied());
			ToggleOption();
			verify(OptionChecked() && OptionApplied());
			ToggleOption();
			verify(!OptionChecked() && !OptionApplied());
		}
		for (const auto& [index, path] : { std::pair{ 1, "Views.FormSource.FormText" }, { 2, "Views.CodeSource.CppText" } })
		{
			tabs.SetActivePage(TComponentRef<TTabSheet>(tabs.GetPage(index)));
			auto& source = Control<TRichEdit>(path);
			verify(source.ReadOnly && source.GetLines().GetCount() > 1 && source.GetHandle());
		}
		tabs.SetActivePage(TComponentRef<TTabSheet>(tabs.GetPage(0)));
	}
} // namespace Gallery
