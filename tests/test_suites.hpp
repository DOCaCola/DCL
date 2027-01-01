#pragma once
#include <windows.h>
#include <filesystem>
#include <string_view>

namespace DclTests::Geometry
{
	int Units();
	int DpiProjection();
	int ImageVariants();
}

namespace DclTests::VisualStyles
{
	int ColorModes(const std::filesystem::path& Capture = {});
	int NativeInputControls();
	int TabSheetBackgrounds();
	int ControlStates();
	int Manifest(const std::filesystem::path&);
	int Runtime();
	int Recreation();
}

namespace DclTests::Commands
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::Gestures
{
	int Entry(int Argc, char** Argv);
	int MoveCapture(const std::filesystem::path&);
}

namespace DclTests::DesignerShell
{
	int Entry(int Count, wchar_t** Arguments);
}

namespace DclTests::DesignerShell
{
	int StatusCapture(const std::filesystem::path&);
}

namespace DclTests::Docking
{
	int Capture(const std::filesystem::path&);
}

namespace DclTests::DesignerShell
{
	int PopupCapture(const std::filesystem::path&, bool Diagnostic = false);
	int ToolbarCapture(const std::filesystem::path&);
	int ImageCapture(const std::filesystem::path&);
	int TextEditStateCheck();
	int EditorCapture(const std::filesystem::path&);
}

namespace DclTests::DesignerShell
{
	int MenuCapture(const std::filesystem::path&);
	int ActionCapture(const std::filesystem::path&);
	int ListCapture(const std::filesystem::path&);
}

namespace DclTests::DesignerShell
{
	int LayoutCapture(const std::filesystem::path&);
	int ToolboxCapture(const std::filesystem::path&);
	int InspectorCapture(const std::filesystem::path&);
	int ContextCapture(const std::filesystem::path&);
	int ComboCapture(const std::filesystem::path&);
	int TextEditCapture(const std::filesystem::path&);
}

namespace DclTests::Widgets
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::Adornment
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::Surface
{
	int Entry(int Argc, char* Argv[]);
}

namespace DclTests::GraphSuite
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::Editing
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::Files
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::CaptureConsumer
{
	int Entry();
}

namespace DclTests::Capture
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::Forms
{
	int Entry(int Argc, char** Argv);
}

namespace DclTests::Codec
{
	int Entry(std::string_view First = {});
}

namespace DclTests::Writer
{
	int Entry();
}

namespace DclTests::Core
{
	int Entry();
}

namespace DclTests::Bars
{
	int Entry(const char* Scenario);
	void SetToolbarActionGate();
	void SetContextMenuGate();
	void SetStatusBarGate();
	void SetDesignLayoutGate();
	void SetSplitterGate();
}

namespace DclTests::Events
{
	int Entry();
}

namespace DclTests::State
{
	int Entry();
}

namespace DclTests::Metadata
{
	int Entry();
}

namespace DclTests::Windows
{
	int Entry(int Argc, char* Argv[]);
	int AccessibilityPackageLifetime();
	int AccessibilityRuntimeItemLifetime();
	void SetThemeContextGate();
	void SetScopedDisconnectionGate();
}

namespace DclTests::Bindings
{
	int Entry(int Argc, wchar_t** Argv);
}

namespace DclTests::BindingsConsumer
{
	int Entry(int Argc, wchar_t** Argv);
}

namespace DclTests::GeneratedRuntime
{
	int MenuVisibility(const std::filesystem::path&);
	int Entry(int Argc, wchar_t** Argv);
	void SetDesignLayoutGate();
}

namespace DclTests::GeneratedProcess
{
	int Entry(int Argc, wchar_t** Argv);
}

namespace DclTests::GeneratedProcess
{
	int RoundTripWorkflow(const std::filesystem::path&, const std::filesystem::path&);
}

namespace DclTests::GeneratedProcess
{
	int LoadedWorkflow(const std::filesystem::path&, const std::filesystem::path&);
}

namespace DclTests::Collections
{
	int Entry(const char* Name);
}

namespace DclTests::FileDialogs
{
	int Configuration();
	int NativeConfigurationProof();
}

namespace DclTests::FileFilters
{
	int Entry();
}

namespace DclTests::CustomControls
{
	int Foundation();
	int Native();
}

namespace DclTests::CustomControls
{
	int HostBootstrap();
}

namespace DclTests::GeneratedProcess
{
	int CustomDesignerStartup();
}

namespace DclTests::Windows
{
	int AccessibilityIdentity(HWND, std::wstring_view);
	int AccessibilitySentSender(HWND, DWORD, UINT, WPARAM, UINT);
}
