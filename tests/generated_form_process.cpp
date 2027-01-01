#include <dcl/windows_bars.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/component_package_config.hpp>
#include "package_fixture_paths.hpp"
#include <iterator>
#include "test_suites.hpp"
#include "process_ready.hpp"
#include "window_appearance.hpp"
#include "native_fixture.hpp"
#include "native_failure_diagnostics.hpp"
#include "../designer/app/shell.hpp"
// Bounded native process acceptance for the generated form example.
#include <dcl/form_files.hpp>
#include <dcl/windows.hpp>
#include "../designer/app/window_messages.hpp"
#include "../src/platform/windows/window_geometry.hpp"
#include <array>
#include "image_list_document.hpp"
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <fstream>
#include <cstring>
#include <dwmapi.h>

namespace DclTests::GeneratedProcess
{
	namespace
	{
		void ReportChildFailure();

		void Require(bool Value, const char* Phase)
		{
			if (!Value)
				throw std::runtime_error(std::string(Phase) + " native=" + std::to_string(GetLastError()));
		}

		LRESULT Send(HWND Window, UINT Message, WPARAM W = 0, LPARAM L = 0)
		{
			DWORD_PTR Result = 0;
			SetLastError(0);
			const auto Transport = SendMessageTimeoutW(Window, Message, W, L, SMTO_ABORTIFHUNG | SMTO_BLOCK, 2000, &Result);
			const auto Error = GetLastError();
			if (!Transport)
			{
				DWORD Pid = 0;
				const auto Thread = GetWindowThreadProcessId(Window, &Pid);
				std::fprintf(stderr,
					"SEND_FAILURE hwnd=%p message=%04x wparam=%llu lparam=%lld reply=%llu error=%lu "
					"iswindow=%d pid=%lu thread=%lu\n",
					Window, Message, static_cast<unsigned long long>(W), static_cast<long long>(L), static_cast<unsigned long long>(Result), Error,
					IsWindow(Window), Pid, Thread);
				ReportChildFailure();
				SetLastError(Error);
			}
			Require(Transport != 0, "native message transport");
			return static_cast<LRESULT>(Result);
		}

		std::wstring Text(HWND Window)
		{
			std::array<wchar_t, 2048> Buffer{};
			Send(Window, WM_GETTEXT, Buffer.size(), reinterpret_cast<LPARAM>(Buffer.data()));
			return Buffer.data();
		}

		struct Process
		{
			PROCESS_INFORMATION Info{};
			TProcessReady ReadyEvent;
			inline static Process* DiagnosticChild = nullptr;
			inline static Process* Active = nullptr;
			Process* Previous = nullptr;
			std::filesystem::path StderrPath;
			std::wstring Stage = L"constructor";

			void WaitReady()
			{
				try
				{
					ReadyEvent.Wait(Info.hProcess);
				}
				catch (...)
				{
					ChildProcessFailure(Info.hProcess, Info.dwProcessId, Info.dwThreadId, Stage.c_str());
					throw;
				}
			}

			Process(const std::filesystem::path& Exe, std::wstring Args = {}, bool WaitForGuiIdle = true, bool CaptureDesignerStderr = false,
				bool RequireDesignerReady = true)
				: ReadyEvent(CaptureDesignerStderr && RequireDesignerReady)
			{
				std::wstring Command = L"\"" + Exe.native() + L"\" " + Args;
				if (ReadyEvent.Get())
					Command += L" " + ReadyEvent.Argument();
				STARTUPINFOW Startup{};
				Startup.cb = sizeof(Startup);

				struct InheritedHandles
				{
					HANDLE Error = INVALID_HANDLE_VALUE, Null = INVALID_HANDLE_VALUE;

					~InheritedHandles()
					{
						if (Error != INVALID_HANDLE_VALUE)
							CloseHandle(Error);
						if (Null != INVALID_HANDLE_VALUE)
							CloseHandle(Null);
					}
				};

				{
					InheritedHandles Handles;
					if (CaptureDesignerStderr)
					{
						static unsigned Launch = 0;
						const auto Directory = std::filesystem::absolute(Exe).parent_path() / L"generated-form-process-logs";
						std::filesystem::create_directories(Directory);
						StderrPath = Directory /
							(L"designer-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-" +
								std::to_wstring(++Launch) + L".stderr.log");
						SECURITY_ATTRIBUTES Security{ sizeof(Security), nullptr, TRUE };
						Handles.Error = CreateFileW(StderrPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &Security, CREATE_NEW,
							FILE_ATTRIBUTE_NORMAL, nullptr);
						Require(Handles.Error != INVALID_HANDLE_VALUE, "designer stderr log");
						Handles.Null = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &Security, OPEN_EXISTING,
							FILE_ATTRIBUTE_NORMAL, nullptr);
						Require(Handles.Null != INVALID_HANDLE_VALUE, "designer standard input/output");
						Startup.dwFlags = STARTF_USESTDHANDLES;
						Startup.hStdError = Handles.Error;
						Startup.hStdInput = Handles.Null;
						Startup.hStdOutput = RequireDesignerReady ? Handles.Null : Handles.Error;
					}
					Startup.dwFlags |= STARTF_USESHOWWINDOW;
					Startup.wShowWindow = SW_HIDE;
					Require(CreateProcessW(Exe.c_str(), Command.data(), nullptr, nullptr, (CaptureDesignerStderr || ReadyEvent.Get()) ? TRUE : FALSE,
								0, nullptr, nullptr, &Startup, &Info) != 0,
						"launch");
				}
				try
				{
					if (WaitForGuiIdle)
					{
						SetLastError(0);
						const auto Idle = WaitForInputIdle(Info.hProcess, 5000);
						const auto Error = GetLastError();
						std::fprintf(stderr, "INIT_IDLE pid=%lu result=%lu error=%lu timeout_ms=5000\n", Info.dwProcessId, Idle, Error);
						if (Idle != 0)
						{
							throw std::runtime_error(
								"Native application initialization failed: idle=" + std::to_string(Idle) + " native=" + std::to_string(Error));
						}
					}
					if (ReadyEvent.Get())
						WaitReady();
				}
				catch (...)
				{
					if (WaitForSingleObject(Info.hProcess, 0) == WAIT_TIMEOUT)
					{
						TerminateProcess(Info.hProcess, 1);
						WaitForSingleObject(Info.hProcess, 5000);
					}
					CloseHandle(Info.hThread);
					CloseHandle(Info.hProcess);
					throw;
				}
				Previous = Active;
				Active = this;
				if (CaptureDesignerStderr)
				{
					DiagnosticChild = this;
					std::fprintf(stderr, "DESIGNER_STDERR pid=%lu file=[%ls]\n", Info.dwProcessId, StderrPath.c_str());
				}
			}

			~Process()
			{
				if (DiagnosticChild == this)
					DiagnosticChild = nullptr;
				if (Active == this)
					Active = Previous;
				Stop();
				CloseHandle(Info.hThread);
				CloseHandle(Info.hProcess);
			}

			void Stop()
			{
				if (WaitForSingleObject(Info.hProcess, 0) == WAIT_TIMEOUT)
				{
					TerminateProcess(Info.hProcess, 1);
					WaitForSingleObject(Info.hProcess, 5000);
				}
			}

			void Finished(DWORD ExpectedExit = 0)
			{
				Require(WaitForSingleObject(Info.hProcess, 10000) == WAIT_OBJECT_0, "orderly process exit");
				DWORD Code = 0;
				SetLastError(0);
				const auto Read = GetExitCodeProcess(Info.hProcess, &Code);
				const auto Error = Read ? 0 : GetLastError();
				std::printf("PROCESS_EXIT_OPERANDS pid=%lu read=%d actual=%lu hex=%08lx expected=%lu error=%lu", Info.dwProcessId, Read, Code, Code,
					ExpectedExit, Error);
				std::fputc(10, stdout);
				if (!Read || Code != ExpectedExit)
					ReportChildFailure();
				Require(Read != 0 && Code == ExpectedExit, "expected process exit");
			}
		};

		void ReportChildFailure()
		{
			const auto Child = Process::DiagnosticChild;
			if (!Child)
				return;
			ChildProcessFailure(Child->Info.hProcess, Child->Info.dwProcessId, Child->Info.dwThreadId, Child->Stage.c_str());
			const auto Wait = WaitForSingleObject(Child->Info.hProcess, 0);
			DWORD Code = 0;
			const auto ReadCode = GetExitCodeProcess(Child->Info.hProcess, &Code);
			const auto Error = ReadCode ? 0 : GetLastError();
			std::fprintf(stderr, "CHILD_FAILURE stage=[%ls] pid=%lu exited=%d wait=%lu exit_code_read=%d exit_code=%lu error=%lu\n",
				Child->Stage.c_str(), Child->Info.dwProcessId, Wait == WAIT_OBJECT_0, Wait, ReadCode, Code, Error);
			std::fprintf(stderr, "CHILD_STDERR_BEGIN file=[%ls]\n", Child->StderrPath.c_str());
			FILE* Log = nullptr;
			const auto OpenError = _wfopen_s(&Log, Child->StderrPath.c_str(), L"rb");
			if (!OpenError)
			{
				std::array<char, 4096> Buffer{};
				while (const auto Count = std::fread(Buffer.data(), 1, Buffer.size(), Log))
					std::fwrite(Buffer.data(), 1, Count, stderr);
				std::fclose(Log);
			}
			else
				std::fprintf(stderr, "CHILD_STDERR_READ_FAILED errno=%d\n", OpenError);
			std::fputs("\nCHILD_STDERR_END\n", stderr);
		}

		struct StageScope
		{
			Process& Child;
			std::wstring Previous;

			StageScope(Process& Value, std::wstring Label)
				: Child(Value)
				, Previous(Value.Stage)
			{
				Child.Stage += L"/" + Label;
				std::fprintf(stderr, "STAGE pid=%lu label=[%ls]\n", Child.Info.dwProcessId, Child.Stage.c_str());
			}

			~StageScope()
			{
				Child.Stage = std::move(Previous);
			}
		};

		struct Search
		{
			DWORD Pid;
			std::wstring Title;
			HWND Found = nullptr;
		};

		BOOL CALLBACK Window(HWND H, LPARAM L)
		{
			auto& S = *reinterpret_cast<Search*>(L);
			DWORD Pid = 0;
			GetWindowThreadProcessId(H, &Pid);
			if (Pid != S.Pid || GetWindow(H, GW_OWNER))
				return TRUE;
			wchar_t Caption[256]{};
			GetWindowTextW(H, Caption, 256);
			if (Caption == S.Title)
			{
				S.Found = H;
				return FALSE;
			}
			return TRUE;
		}

		HWND Find(Process& Child, std::wstring Title, const wchar_t* Status = nullptr)
		{
			Search S{ Child.Info.dwProcessId, std::move(Title) };
			TWindowAppearance Ready(
				Child.Info.hProcess, S.Pid,
				[&]
				{
					EnumWindows(Window, reinterpret_cast<LPARAM>(&S));
					return S.Found && (!Status || FindWindowExW(S.Found, nullptr, L"STATIC", Status));
				},
				EVENT_OBJECT_CREATE, EVENT_OBJECT_NAMECHANGE);
			Ready.Wait();
			return S.Found;
		}

		Dcl::TFormClassCatalog Catalog()
		{
			const std::array Types{ &Dcl::TComponent::StaticClass(), &Dcl::TForm::StaticClass(), &Dcl::TPanel::StaticClass(),
				&Dcl::TButton::StaticClass(), &Dcl::TLabel::StaticClass(), &Dcl::TTextEdit::StaticClass(), &Dcl::TComboBox::StaticClass(),
				&Dcl::TListBox::StaticClass(), &Dcl::TCheckBox::StaticClass(), &Dcl::TGroupBox::StaticClass(), &Dcl::TRadioButton::StaticClass(),
				&Dcl::TRadioGroup::StaticClass(), &Dcl::TActionList::StaticClass(), &Dcl::TAction::StaticClass(), &Dcl::TMainMenu::StaticClass(),
				&Dcl::TContextMenu::StaticClass(), &Dcl::TMenuItem::StaticClass(), &Dcl::TImageList::StaticClass(), &Dcl::TToolBar::StaticClass(),
				&Dcl::TToolBarButton::StaticClass(), &Dcl::TStatusBar::StaticClass() };
			return Dcl::TFormClassCatalog(Types);
		}

		std::wstring Wide(std::string_view S)
		{
			const auto Count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, S.data(), static_cast<int>(S.size()), nullptr, 0);
			Require(Count != 0, "UTF-8 text");
			std::wstring R(Count, L'\0');
			Require(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, S.data(), static_cast<int>(S.size()), R.data(), Count) == Count,
				"UTF-8 conversion");
			return R;
		}

		const Dcl::TFormValue& SavedProperty(const Dcl::TFormNode& Node, std::string_view Name)
		{
			const auto Property = std::find_if(Node.Properties.begin(), Node.Properties.end(),
				[&](const auto& P)
				{
					return P.Name == Name;
				});
			if (Property == Node.Properties.end())
				throw std::logic_error("Missing saved test property '" + std::string(Name) + "' at nodes[id=" + Node.Id + ",name=" + Node.Name +
					"]/properties/" + std::string(Name));
			return Property->Value;
		}

		std::string Caption(const Dcl::TFormNode& Node)
		{
			return std::get<std::string>(SavedProperty(Node, "Caption"));
		}

		RECT Rectangle(HWND H, HWND Target)
		{
			RECT R{};
			Require(GetWindowRect(H, &R) != 0, "native rectangle");
			MapWindowPoints(nullptr, Target, reinterpret_cast<POINT*>(&R), 2);
			return R;
		}

		const Dcl::TControlGeometry& SavedGeometry(const Dcl::TFormNode& Node)
		{
			return std::get<Dcl::TControlGeometry>(SavedProperty(Node, "Geometry"));
		}

		Dcl::TPixelBounds SavedChildPixels(HWND Window, const Dcl::TFormNode& Node)
		{
			const auto& Geometry = std::get<Dcl::TChildGeometry>(SavedGeometry(Node));
			Require(Geometry.Width.has_value(), "saved child has an authored width");
			return Dcl::LogicalToPixels(Dcl::TLogicalBounds{ Geometry.Position.X, Geometry.Position.Y, *Geometry.Width, Geometry.Height.value_or(0) },
				Dcl::TDpi(GetDpiForWindow(Window)));
		}

		bool SavedChildMatches(HWND Root, HWND Window, const Dcl::TFormNode& Node)
		{
			const auto Expected = SavedChildPixels(Window, Node);
			const auto Actual = Rectangle(Window, Root);
			const auto& Geometry = std::get<Dcl::TChildGeometry>(SavedGeometry(Node));
			return Actual.left == Expected.Left && Actual.top == Expected.Top && Actual.right - Actual.left == Expected.Width &&
				(Geometry.Height ? Actual.bottom - Actual.top == Expected.Height : Actual.bottom > Actual.top);
		}

		void PrintChildGeometry(HWND Root, HWND Window, const Dcl::TFormNode& Node, std::wstring_view EffectiveCaption)
		{
			const auto& Geometry = std::get<Dcl::TChildGeometry>(SavedGeometry(Node));
			const auto Expected = SavedChildPixels(Window, Node);
			const auto Actual = Rectangle(Window, Root);
			std::fprintf(stderr,
				"EXAMPLE_CHILD_GEOMETRY id=%s hwnd=%p saved_caption=[%ls] expected_caption=[%.*ls] actual_caption=[%ls] "
				"expected_canonical=child(%d,%d,width=%d,height=%s) actual_canonical=unavailable_cross_process "
				"expected_native=%d,%d,%d,%d actual_native=%ld,%ld,%ld,%ld dpi=%u\n",
				Node.Id.c_str(), Window, Wide(Caption(Node)).c_str(), static_cast<int>(EffectiveCaption.size()), EffectiveCaption.data(),
				Text(Window).c_str(), Geometry.Position.X, Geometry.Position.Y, *Geometry.Width,
				Geometry.Height ? std::to_string(*Geometry.Height).c_str() : "intrinsic", Expected.Left, Expected.Top, Expected.Width,
				Expected.Height, Actual.left, Actual.top, Actual.right - Actual.left, Actual.bottom - Actual.top, GetDpiForWindow(Window));
		}

		void VerifyChildGeometry(HWND Root, HWND Window, const Dcl::TFormNode& Node, const char* Phase)
		{
			const auto Matches = SavedChildMatches(Root, Window, Node);
			if (!Matches)
				PrintChildGeometry(Root, Window, Node, Wide(Caption(Node)));
			Require(Matches, Phase);
		}

		void VerifyRootGeometry(HWND Root, const Dcl::TFormNode& Node)
		{
			const auto& Geometry = std::get<Dcl::TFormGeometry>(SavedGeometry(Node));
			const auto Dpi = Dcl::TDpi(GetDpiForWindow(Root));
			const auto ExpectedClient = Dcl::LogicalToPixels(Geometry.ClientSize, Dpi);
			const auto ExpectedOuter =
				Dcl::Detail::FormOuterPixelSize(Geometry.ClientSize, Dpi, static_cast<DWORD>(GetWindowLongPtrW(Root, GWL_STYLE)),
					static_cast<DWORD>(GetWindowLongPtrW(Root, GWL_EXSTYLE)), GetMenu(Root) != nullptr);
			RECT Client{}, Outer{};
			Require(GetClientRect(Root, &Client) && GetWindowRect(Root, &Outer), "runtime root rectangles");
			const bool Matches = Client.right == ExpectedClient.Width && Client.bottom == ExpectedClient.Height &&
				Outer.left == Geometry.DesktopPosition.X && Outer.top == Geometry.DesktopPosition.Y &&
				Outer.right - Outer.left == ExpectedOuter.Width && Outer.bottom - Outer.top == ExpectedOuter.Height;
			if (!Matches)
				std::fprintf(stderr,
					"EXAMPLE_ROOT_GEOMETRY hwnd=%p saved_caption=[%ls] actual_caption=[%ls] "
					"expected_canonical=form(%d,%d,client=%d,%d) actual_canonical=unavailable_cross_process "
					"expected_native=%d,%d,%d,%d actual_native=%ld,%ld,%ld,%ld "
					"expected_client=%d,%d actual_client=%ld,%ld dpi=%u\n",
					Root, Wide(Caption(Node)).c_str(), Text(Root).c_str(), Geometry.DesktopPosition.X, Geometry.DesktopPosition.Y,
					Geometry.ClientSize.Width, Geometry.ClientSize.Height, Geometry.DesktopPosition.X, Geometry.DesktopPosition.Y,
					ExpectedOuter.Width, ExpectedOuter.Height, Outer.left, Outer.top, Outer.right - Outer.left, Outer.bottom - Outer.top,
					ExpectedClient.Width, ExpectedClient.Height, Client.right, Client.bottom, Dpi.GetValue());
			Require(Matches, "runtime exact saved root client size, derived outer size and desktop position");
		}

		void ClickAndWait(Process& Child, HWND Parent, HWND Button, HWND Output, std::wstring_view Expected)
		{
			TWindowAppearance Changed(
				Child.Info.hProcess, Child.Info.dwProcessId,
				[&]
				{
					return Text(Output) == Expected;
				},
				EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE);
			Require(PostMessageW(Parent, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(Button), BN_CLICKED), reinterpret_cast<LPARAM>(Button)),
				"post native button notification");
			Changed.Wait();
		}

		HWND SavedButton(Process& App, HWND Root, const Dcl::TFormNode& Node)
		{
			HWND Result = nullptr;
			const auto CaptionText = Wide(Caption(Node));
			TWindowAppearance Placed(
				App.Info.hProcess, App.Info.dwProcessId,
				[&]
				{
					for (HWND Button = FindWindowExW(Root, nullptr, L"BUTTON", CaptionText.c_str()); Button;
						Button = FindWindowExW(Root, Button, L"BUTTON", CaptionText.c_str()))
					{
						if (SavedChildMatches(Root, Button, Node))
						{
							Result = Button;
							return true;
						}
					}
					return false;
				},
				EVENT_OBJECT_CREATE, EVENT_OBJECT_NAMECHANGE);
			Placed.Wait();
			return Result;
		}

		void VerifyNative(Process& App, HWND Root, const Dcl::TFormDocument& Document)
		{
			Require(!IsWindowVisible(Root), "hidden example root");
			const auto& Data = Document.GetData();
			const auto Button = SavedButton(App, Root, Data.Nodes[1]);
			ClickAndWait(App, Root, Button, Root, L"Apply clicks: 1 | Choice: Second | List: Last");
			VerifyRootGeometry(Root, Data.Nodes[0]);
			Require(PostMessageW(Root, WM_CLOSE, 0, 0), "close generated example");
		}
	} // namespace

	int Entry(int Argc, wchar_t** Argv)
	{
		if (Argc != 4 || std::wstring_view(Argv[1]) != L"runtime")
			return 2;
		try
		{
			const auto Doc = Dcl::ReadFormFile(Argv[3], Catalog());
			Process App(Argv[2], {}, true, true, false);
			const auto Root = Find(App, Wide(Caption(Doc.GetData().Nodes[0])));

			VerifyNative(App, Root, Doc);
			App.Finished();
			return 0;
		}
		catch (const std::exception& E)
		{
			std::fprintf(stderr, "FAIL generated example: %s\n", E.what());
			return 1;
		}
	}

	int LoadedWorkflow(const std::filesystem::path& Exe, const std::filesystem::path& Path)
	{
		try
		{
			const auto Doc = ReadFormFile(Path, Catalog());
			Process Child(Exe, L"\"" + Path.native() + L"\"", true);
			const auto Title = Wide(Caption(Doc.GetData().Nodes[0]));
			const auto Root = Find(Child, Title, L"Click the button to verify command dispatch.");

			Require(!IsWindowVisible(Root), "hidden example root");
			const auto& Nodes = Doc.GetData().Nodes;
			const auto It = std::find_if(Nodes.begin(), Nodes.end(),
				[](const Dcl::TFormNode& N)
				{
					return N.Class == "TButton";
				});
			Require(It != Nodes.end(), "loaded form button");
			const auto Button = SavedButton(Child, Root, *It);
			const auto Status = FindWindowExW(Root, nullptr, L"STATIC", nullptr);
			Require(Status && Text(Status) == L"Click the button to verify command dispatch.", "loaded initial status");
			ClickAndWait(Child, Root, Button, Status, L"Button clicks: 1");
			Require(PostMessageW(Root, WM_CLOSE, 0, 0), "loaded posted close");
			Child.Finished();
			std::puts("PASS loaded form/native bound clicks/orderly close; one process");
			return 0;
		}
		catch (const std::exception& E)
		{
			std::fprintf(stderr, "FAIL loaded example: %s\n", E.what());
			return 1;
		}
	}

	int RoundTripWorkflow(const std::filesystem::path& Exe, const std::filesystem::path& ParentDirectory)
	{
		try
		{
			std::filesystem::create_directories(ParentDirectory);
			const auto Directory = ParentDirectory / (L"run-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
			Require(!std::filesystem::exists(Directory), "roundtrip requires a new owned directory");
			Process Child(Exe, L"\"" + Directory.native() + L"\"", false);
			const auto Root = Find(Child, L"DCL saved edit", L"Edited before saving");
			Require(!IsWindowVisible(Root), "hidden example root");
			const auto Runtime = ReadFormFile(Directory / L"runtime.dclForm", Catalog());
			const auto Design = ReadFormFile(Directory / L"design.dclForm", Catalog());
			const auto& Data = Runtime.GetData();
			const auto Button = SavedButton(Child, Root, Data.Nodes[1]);
			const auto Status = FindWindowExW(Root, nullptr, L"STATIC", nullptr);
			Require(Button && Status && IsWindowEnabled(Button), "roundtrip native child controls");
			Require(
				Text(Root) == Wide(Caption(Data.Nodes[0])) && Text(Button) == Wide(Caption(Data.Nodes[1])), "roundtrip exact saved native captions");
			VerifyChildGeometry(Root, Button, Data.Nodes[1], "roundtrip exact saved native button geometry");
			ClickAndWait(Child, Root, Button, Status, L"Button clicks: 1");
			Require(PostMessageW(Root, WM_CLOSE, 0, 0) != FALSE, "roundtrip posted close");
			Child.Finished();
			Require(ReadFormFile(Directory / L"runtime.dclForm", Catalog()) == Runtime &&
					ReadFormFile(Directory / L"design.dclForm", Catalog()) == Design,
				"roundtrip published documents remain unchanged");
			std::vector<std::filesystem::path> Files;
			for (const auto& Entry : std::filesystem::directory_iterator(Directory))
				Files.push_back(Entry.path().filename());
			std::sort(Files.begin(), Files.end());
			Require(Files == std::vector<std::filesystem::path>{ L"design.dclForm", L"runtime.dclForm" }, "roundtrip owned directory contents");
			Require(std::filesystem::remove(Directory / L"runtime.dclForm") && std::filesystem::remove(Directory / L"design.dclForm") &&
					std::filesystem::remove(Directory),
				"roundtrip owned fixture cleanup");
			std::puts("PASS external roundtrip hidden root/native clicks/published files/orderly exit/owned cleanup");
			return 0;
		}
		catch (const std::exception& E)
		{
			ReportChildFailure();
			std::fprintf(stderr, "FAIL roundtrip workflow: %s\n", E.what());
			return 1;
		}
	}

	int CustomDesignerStartup()
	{
		std::array<wchar_t, 32768> Path{};
		Require(GetModuleFileNameW(nullptr, Path.data(), static_cast<DWORD>(Path.size())) != 0, "Current executable path");
		const auto Exe = std::filesystem::path(Path.data()).parent_path() / L"dcl_custom_designer.exe";
		const auto Form = std::filesystem::path(DCL_FIXTURES).parent_path().parent_path() / L"examples/custom-meter/Meter.dclForm";
		Process Host(Exe, L"--hidden --form " + std::wstring(1, L'"') + Form.native() + L'"', false);
		Host.Finished();
		std::puts("PASS external configured designer hidden startup");
		return 0;
	}

	int PackageDesignerStartup(const std::filesystem::path& ParentDirectory)
	{
		const auto Directory = std::filesystem::absolute(ParentDirectory) / (L"startup-" + std::to_wstring(GetTickCount64()));
		std::filesystem::create_directories(Directory);
		using namespace PackageFixturePaths;
		const auto Exe = dcl_meter_package.parent_path() / L"dcl_designer.exe";
		const auto Form = std::filesystem::path(DCL_FIXTURES).parent_path().parent_path() / L"examples/custom-meter/Meter.dclForm";
		const auto Quote = [](const std::filesystem::path& P)
		{
			return L"\"" + P.native() + L"\"";
		};
		const auto Profile = Directory / L"packages.json", Malformed = Directory / L"malformed.json";
		const auto Wrong = Directory / L"wrong-id.json", Disabled = Directory / L"disabled.json";
		Dcl::WriteComponentPackageConfiguration(Profile, { { { "dcl.example.meter", dcl_meter_package, true } } });
		Dcl::WriteComponentPackageConfiguration(Wrong, { { { "dcl.wrong", dcl_meter_package, true } } });
		Dcl::WriteComponentPackageConfiguration(Disabled, { { { "dcl.example.meter", dcl_meter_package, false } } });
		{
			std::ofstream File(Malformed);
			File << "{broken";
			Require(static_cast<bool>(File), "Malformed startup fixture write");
		}
		const auto Launch = [&](std::wstring Args, DWORD Exit, std::string_view Expected)
		{
			Process Host(Exe, L"--hidden " + Args, false, true, false);
			std::printf("PACKAGE_PROCESS_START pid=%lu expected_exit=%lu\n", Host.Info.dwProcessId, Exit);
			Host.Finished(Exit);
			std::ifstream File(Host.StderrPath, std::ios::binary);
			const std::string Text{ std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
			Require(!Text.empty(), "Hidden designer emitted no diagnostic receipt");
			Require(Text.find(Expected) != Text.npos, "Hidden designer profile receipt differs");
			std::printf("PACKAGE_PROCESS_RESULT pid=%lu exit=%lu output=%s\n", Host.Info.dwProcessId, Exit, Text.c_str());
		};
		constexpr auto Stock = "packages=0 visible=0 document=0";
		constexpr auto Meter = "packages=1 visible=0 document=1";
		Launch(L"--no-packages", 0, Stock);
		Launch(L"--package " + Quote(dcl_meter_package) + L" --form " + Quote(Form), 0, Meter);
		Launch(L"--package-config " + Quote(Profile) + L" --form " + Quote(Form), 0, Meter);
		Launch(L"--package-config " + Quote(Disabled), 0, Stock);
		Launch(L"--package-config " + Quote(Directory / L"missing.json"), 1, "DCL package configuration");
		Launch(L"--package-config " + Quote(Malformed), 1, "DCL package configuration");
		Launch(L"--package-config " + Quote(Wrong), 1, "Configured package ID expected=dcl.wrong actual=dcl.example.meter");
		Launch(L"--package " + Quote(dcl_meter_package) + L" --package " + Quote(dcl_meter_package), 1, "Duplicate package file selection");
		Launch(L"--no-packages --package " + Quote(dcl_meter_package), 1, "cannot be combined");
		Launch(L"--no-packages", 0, Stock);
		std::puts("PASS stock package startup explicit profiles/refusal/recovery/hidden form open/orderly exit");
		return 0;
	}

	void UnknownPackageSavedStartup(const std::filesystem::path& Settings, const std::filesystem::path& Saved)
	{
		const auto Quote = [](const std::filesystem::path& P)
		{
			return L"\"" + P.native() + L"\"";
		};
		const auto Exe = PackageFixturePaths::dcl_meter_package.parent_path() / L"dcl_designer.exe";
		std::ifstream BeforeFile(Saved, std::ios::binary);
		Require(BeforeFile.good(), "open mixed saved workflow file");
		const std::string Before{ std::istreambuf_iterator<char>(BeforeFile), std::istreambuf_iterator<char>() };
		BeforeFile.close();
		for (const bool Enabled : { false, true })
		{
			Dcl::WriteComponentPackageConfiguration(Settings, { { { "dcl.example.meter", PackageFixturePaths::dcl_meter_package, Enabled } } });
			Process Host(Exe, L"--hidden --package-config " + Quote(Settings) + L" --form " + Quote(Saved), false, true, false);
			Host.Finished();
			std::ifstream Log(Host.StderrPath, std::ios::binary);
			const std::string Receipt{ std::istreambuf_iterator<char>(Log), std::istreambuf_iterator<char>() };
			const auto Expected = Enabled ? "packages=1 visible=0 document=1" : "packages=0 visible=0 document=1";
			Require(Receipt.find(Expected) != Receipt.npos, "stock saved mixed profile receipt");
			Require(Receipt.find("DCL designer:") == Receipt.npos, "stock saved mixed startup has no error");
			std::ifstream AfterFile(Saved, std::ios::binary);
			const std::string After{ std::istreambuf_iterator<char>(AfterFile), std::istreambuf_iterator<char>() };
			Require(After == Before, "stock one-shot startup leaves saved Meter bytes unchanged");
			std::printf("7V_STOCK_SAVED_STARTUP pid=%lu enabled=%d output=%s\n", Host.Info.dwProcessId, Enabled, Receipt.c_str());
		}
	}
} // namespace DclTests::GeneratedProcess
