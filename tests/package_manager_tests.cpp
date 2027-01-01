#include "command_glyph_oracle.hpp"
#include "../src/platform/windows/window_geometry.hpp"
#include "test_support.hpp"
#include "desktop_policy.hpp"
#include "native_callback.hpp"
#include "modal_completion.hpp"
#include "designer_test_access.hpp"
#include "designer_grid_fixture.hpp"
#include "package_fixture_paths.hpp"
#include "../designer/app/package_manager.hpp"
#include <dcl/component_packages.hpp>
#include <fstream>
#include <functional>

#include "package_manager_test_access.hpp"

namespace DclTests::Packages
{
	namespace
	{
		using namespace Dcl;
		using namespace DclDesigner;
		using MAccess = TPackageManagerTestAccess;
		using Access = TDesignerTestAccess;
		using namespace PackageFixturePaths;
		std::function<void(TPackageManager&)> ManagerActor;

		void Opened(TPackageManager& Manager)
		{
			ApplyDesktop(Manager.GetHandle(), TDesktopPolicy::Hidden);
			TModalCompletion Completion(Manager);
			CHECK(Manager.GetDialogActive());
			CHECK(!IsWindowVisible(Manager.GetHandle()));
			ManagerActor(Manager);
		}

		void Button(TPackageManager& Manager, std::string_view Name)
		{
			auto& Control = RequireComponent<TButton>(Manager, Name);
			NativeSendMessage(Control.GetHandle(), BM_CLICK, 0, 0);
		}

		void State(TPackageManager& Manager, const char* Phase)
		{
			auto& Bar = MAccess::Tools(Manager);
			const auto Action = Bar.GetItem(1).GetAction();
			const auto Id = Bar.GetItem(1).GetNativeCommandId();
			const std::string Key(MAccess::Rows(Manager).GetSelectedKey());
			const auto Focused = NativeSendMessage(MAccess::Rows(Manager).GetHandle(), LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED);
			const auto Enabled = NativeSendMessage(Bar.GetHandle(), TB_ISBUTTONENABLED, Id, 0);
			const auto Checked = NativeSendMessage(Bar.GetHandle(), TB_ISBUTTONCHECKED, Id, 0);
			const auto NativeState = NativeSendMessage(Bar.GetHandle(), TB_GETSTATE, Id, 0);
			std::printf(
				"PACKAGE_MANAGER_COMMAND phase=%s key=%s focused=%lld id=%u logical_enabled=%d logical_checked=%d native_enabled=%lld native_checked=%lld native_state=%lld\n",
				Phase, Key.c_str(), static_cast<long long>(Focused), Id, Action.Get()->GetEnabled(), Action.Get()->GetChecked(),
				static_cast<long long>(Enabled), static_cast<long long>(Checked), static_cast<long long>(NativeState));
		}

		void Tool(TPackageManager& Manager, unsigned Index)
		{
			State(Manager, Index == 1 ? "before-toggle" : "before-tool");
			auto& Bar = MAccess::Tools(Manager);
			const auto R = Dcl::Detail::PixelBoundsToRect(Bar.GetItemRect(Index).value());
			CHECK(R.right > R.left && R.bottom > R.top);
			const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
			NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
			NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, Point);
			State(Manager, Index == 1 ? "after-toggle" : "after-tool");
		}

		void SelectFirst(TPackageManager& Manager)
		{
			auto& Rows = MAccess::Rows(Manager);
			const auto Window = Rows.GetHandle();
			const auto Action = MAccess::Tools(Manager).GetItem(1).GetAction();
			State(Manager, "before-selection");
			SetFocus(Window);
			CHECK(GetFocus() == Window);
			NativeSendMessage(Window, WM_KEYDOWN, VK_HOME, 0);
			NativeSendMessage(Window, WM_KEYUP, VK_HOME, 0);
			State(Manager, "after-selection");
			CHECK(Rows.GetSelectedKey() == "dcl.example.meter");
			CHECK(NativeSendMessage(Window, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED) == 0);
			CHECK(Action.Get()->GetEnabled());
		}

		std::string FileBytes(const std::filesystem::path& Path)
		{
			std::ifstream File(Path, std::ios::binary);
			File.exceptions(std::ios::badbit);
			if (!File)
				throw std::runtime_error("Package Manager fixture file unavailable.");
			return { std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
		}
	}

	int Manager(const std::filesystem::path& ParentDirectory)
	{
		const auto Directory = ParentDirectory / ("manager-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(Directory);
		Run("Components Packages modal command saves next-launch configuration only",
			[&]
			{
				const auto Path = Directory / L"settings.json";
				const TComponentPackageConfiguration Original{ { { "dcl.example.meter", dcl_meter_package_test, true } } };
				WriteComponentPackageConfiguration(Path, Original);
				const auto Profile = LoadComponentPackages(std::array{ dcl_meter_package_test });
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				TDesignerHostOptions Options;
				Options.Components = Profile.GetComponents();
				Options.GridSettings = std::make_shared<TMemoryDesignerGridSettings>();
				Options.AdditionalPresentation = Profile.GetPresentation();
				Options.PackageConfigurationPath = Path;
				auto Shell = MakeComponent<TDesignerShell>(TConstructionContext(Ui), Options);
				Shell->InstallDeferredFailureHandler(App);
				Shell->Start(SW_HIDE, false);
				ApplyDesktop(Shell->GetHandle(), TDesktopPolicy::Hidden);
				Access::Settle(*Shell);
				auto& Session = Access::Session(*Shell);
				auto Edit = Session.BeginEdit("Keep this document dirty");
				Edit.SetProperties(Session.GetSnapshot().GetDocument().GetData().Nodes.front().Id,
					std::array{ TFormProperty("Caption", std::string("Package manager preserves this edit")) });
				Session.Commit(std::move(Edit));
				Access::Settle(*Shell);
				const auto Snapshot = Session.GetSnapshot();
				const auto* Identity = &Snapshot.GetDocument();
				const auto Undo = Session.GetUndoCount(), Redo = Session.GetRedoCount();
				const auto Modified = Session.IsContentModified();
				const std::vector<std::string> Selection(Session.GetSelection().begin(), Session.GetSelection().end());
				const auto Before = FileBytes(Path);
				const auto Open = [&](std::function<void(TPackageManager&)> Actor)
				{
					ManagerActor = std::move(Actor);
					MAccess::Opened(*Shell, Opened);
					CHECK(Access::MenuItem(*Shell, TDesignerCommandKey::Packages).Execute());
					ManagerActor = {};
					Access::Settle(*Shell);
					CHECK(&Session.GetSnapshot().GetDocument() == Identity);
					CHECK(Session.GetSnapshot().GetDocument() == Snapshot.GetDocument());
					CHECK(Session.GetUndoCount() == Undo && Session.GetRedoCount() == Redo);
					CHECK(Session.IsContentModified() == Modified);
					CHECK(std::equal(Session.GetSelection().begin(), Session.GetSelection().end(), Selection.begin(), Selection.end()));
					CHECK(Access::Catalog(*Shell).GetFormCatalog().Find("TExampleMeter") ==
						Profile.GetComponents()->GetRegistry().Find("TExampleMeter"));
					CHECK(!App.GetLastException());
				};
				Open(
					[](TPackageManager& M)
					{
						CHECK(MAccess::Tools(M).GetItemCount() == 3);
						CommandGlyphOracle::CheckToolbar(
							MAccess::Tools(M), { { 0, 0, "command-browse.ico" }, { 1, 1, "command-check.ico" }, { 2, 2, "delete.ico" } });
						std::array<wchar_t, 64> Class{};
						CHECK(GetClassNameW(MAccess::Tools(M).GetHandle(), Class.data(), static_cast<int>(Class.size())) > 0);
						CHECK(std::wstring_view(Class.data()) == TOOLBARCLASSNAMEW);
						CHECK(MAccess::Rows(M).GetColumns().GetCount() == 5);
						SelectFirst(M);
						Tool(M, 1);
						CHECK(!MAccess::Draft(M).Packages.at(0).Enabled);
						Button(M, "CancelPackages");
					});
				CHECK(FileBytes(Path) == Before);
				Open(
					[](TPackageManager& M)
					{
						SelectFirst(M);
						Tool(M, 1);
						CHECK(!MAccess::Draft(M).Packages.at(0).Enabled);
						Button(M, "SavePackages");
					});
				const auto Saved = ReadComponentPackageConfiguration(Path);
				CHECK(Saved.Packages.size() == 1);
				CHECK(!Saved.Packages.at(0).Enabled);
				CHECK(Profile.GetComponents()->GetRegistry().Find("TExampleMeter") != nullptr);
				CHECK(GetModuleHandleW(dcl_meter_package_test.filename().c_str()) != nullptr);
				{
					std::ofstream Invalid(Path, std::ios::binary | std::ios::trunc);
					Invalid << "{broken";
					if (!Invalid)
						throw std::runtime_error("Invalid manager settings fixture write failed.");
				}
				Open(
					[](TPackageManager& M)
					{
						CHECK(MAccess::Draft(M).Packages.empty());
						CHECK(MAccess::Status(M).find(L"configuration") != std::wstring_view::npos);
						CHECK(MAccess::Error(M));
						MAccess::Add(M, dcl_meter_package_test);
						Button(M, "CancelPackages");
					});
				CHECK(FileBytes(Path) == "{broken");
				Open(
					[](TPackageManager& M)
					{
						CHECK(MAccess::Draft(M).Packages.empty());
						MAccess::Add(M, dcl_meter_package_test);
						Tool(M, 2);
						CHECK(MAccess::Draft(M).Packages.empty());
						MAccess::Add(M, dcl_meter_package_test);
						Button(M, "SavePackages");
					});
				CHECK(ReadComponentPackageConfiguration(Path) == Original);
			});
		Run("Package Manager refusal keeps its draft and dialog usable",
			[&]
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
				Owner->Visible = false;
				Owner->Realize();
				ApplyDesktop(Owner->GetHandle(), TDesktopPolicy::Hidden);
				const auto ProfilePath = Directory / L"dependencies.json";
				auto Dependencies = MakeComponent<TPackageManager>(TConstructionContext(Ui), ProfilePath);
				ManagerActor = [](TPackageManager& M)
				{
					MAccess::Add(M, dcl_package_derived);
					const auto Draft = MAccess::Draft(M);
					Button(M, "SavePackages");
					CHECK(M.GetDialogActive());
					CHECK(MAccess::Draft(M) == Draft);
					CHECK(MAccess::Status(M).find(L"Select required package") != std::wstring_view::npos);
					MAccess::Add(M, dcl_meter_package_test);
					CHECK(MAccess::Draft(M).Packages.size() == 2);
					MAccess::Add(M, dcl_meter_package_test);
					CHECK(M.GetDialogActive());
					CHECK(MAccess::Draft(M).Packages.size() == 2);
					CHECK(MAccess::Status(M).find(L"Duplicate") != std::wstring_view::npos);
					CHECK(MAccess::Error(M));
					try
					{
						std::rethrow_exception(MAccess::Error(M));
					}
					catch (const std::exception& E)
					{
						CHECK(std::string_view(E.what()).find("Duplicate") != std::string_view::npos);
					}
					Button(M, "SavePackages");
				};
				MAccess::Opened(*Dependencies, Opened);
				CHECK(Dependencies->Execute(*Owner, SW_HIDE) == TModalResult::Accepted);
				ManagerActor = {};
				CHECK(ReadComponentPackageConfiguration(ProfilePath).Packages.size() == 2);
				const auto Blocked = Directory / L"file-parent";
				{
					std::ofstream File(Blocked, std::ios::binary);
					File << "sentinel";
					if (!File)
						throw std::runtime_error("Blocked file fixture write failed.");
				}
				auto Failure = MakeComponent<TPackageManager>(TConstructionContext(Ui), Blocked / L"settings.json");
				ManagerActor = [](TPackageManager& M)
				{
					MAccess::Add(M, dcl_meter_package_test);
					const auto Draft = MAccess::Draft(M);
					Button(M, "SavePackages");
					CHECK(M.GetDialogActive());
					CHECK(MAccess::Draft(M) == Draft);
					CHECK(MAccess::Error(M));
					try
					{
						std::rethrow_exception(MAccess::Error(M));
					}
					catch (const TComponentPackageError& E)
					{
						CHECK(E.GetStage() == TComponentPackageStage::Configuration && !E.GetPath().empty());
						bool Native = false;
						try
						{
							std::rethrow_if_nested(E);
						}
						catch (const std::system_error& Cause)
						{
							Native = true;
							CHECK(MAccess::Status(M).find(L"system error " + std::to_wstring(Cause.code().value())) != std::wstring_view::npos);
						}
						CHECK(Native);
					}
					CHECK(!MAccess::Status(M).empty());
					Button(M, "CancelPackages");
				};
				MAccess::Opened(*Failure, Opened);
				CHECK(Failure->Execute(*Owner, SW_HIDE) == TModalResult::Cancelled);
				ManagerActor = {};
				CHECK(FileBytes(Blocked) == "sentinel");
				CHECK(!App.GetLastException());
			});
		return Failures ? 1 : 0;
	}
}
