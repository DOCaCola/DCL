#include "showcases.hpp"
#include "StudioEditor.hpp"
#include "StudioSettings.hpp"
#include "PressDashboard.hpp"
#include "FileExplorer.hpp"
#include "DockWorkspace.hpp"
#include "document_search.hpp"
#include "../../src/platform/windows/command_glyphs.hpp"
#include <dcl/windows_color_mode.hpp>
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <fstream>
#include <format>
#include <thread>
#include <ranges>

namespace Gallery
{
	void Pump(TApplication&);

	namespace
	{
		namespace fs = std::filesystem;

		void Require(bool value, const char* message)
		{
			if (!value)
				throw std::logic_error(message);
		}

#include "showcases/StudioEditor.cpp.inc"
#include "showcases/PressDashboard.cpp.inc"
#include "showcases/StudioSettings.cpp.inc"
#include "showcases/FileExplorer.cpp.inc"
#include "showcases/DockWorkspace.cpp.inc"

		TShowcase Showcase(std::string name, std::wstring title, std::vector<std::wstring> tags,
			TLoadedForm (*load)(TUiContext&, const TCompiledFormLoadOptions&), auto adapter)
		{
			return { std::move(name), std::move(title), std::move(tags), [load, adapter](TUiContext& ui)
				{
					TCompiledFormLoadOptions options;
					options.RuntimeAdapter = &adapter;
					return load(ui, options);
				} };
		}
	} // namespace

	std::vector<TShowcase> ShowcaseCatalog()
	{
		return {
			Showcase("StudioEditor", L"Text editor", { L"Text", L"Commands", L"Dialogs" }, DclForm_StudioEditor::Load,
				DclForm_StudioEditor::MakeAdapter<TStudioEditor>()),
			Showcase("PressDashboard", L"Live dashboard", { L"Data", L"Feedback", L"Numbers" }, DclForm_PressDashboard::Load,
				DclForm_PressDashboard::MakeAdapter<TPressDashboard>()),
			Showcase("StudioSettings", L"Settings dialog", { L"Dialogs", L"Choice", L"Input" }, DclForm_StudioSettings::Load,
				DclForm_StudioSettings::MakeAdapter<TStudioSettingsDialog>()),
			Showcase("FileExplorer", L"File browser", { L"Navigation", L"Lists", L"System" }, DclForm_FileExplorer::Load,
				DclForm_FileExplorer::MakeAdapter<TFileExplorer>()),
			Showcase("DockWorkspace", L"Docking layout", { L"Layout", L"Container", L"Navigation" }, DclForm_DockWorkspace::Load,
				DclForm_DockWorkspace::MakeAdapter<TDockWorkspace>()),
		};
	}
} // namespace Gallery
