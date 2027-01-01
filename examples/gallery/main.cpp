#include "shell.hpp"
#include "../../tests/quiet_dialogs.hpp"
#include <shlobj.h>
#include <shellapi.h>
#include <cstdio>
#include <fstream>
#include <dcl/windows_edge_browser.hpp>
#include <algorithm>

namespace Gallery
{
	namespace fs = std::filesystem;

	fs::path LayoutFile()
	{
		PWSTR local{};
		if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)))
			throw std::runtime_error("Local application data unavailable");
		fs::path directory(local);
		CoTaskMemFree(local);
		return directory / L"DCL" / L"Gallery" / L"layout.json";
	}

	void Pump(TApplication& app)
	{
		MSG message{};
		while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		if (auto failure = app.GetLastException())
			std::rethrow_exception(failure);
		if (auto failure = app.GetLastDeferredFailure())
			std::rethrow_exception(failure->Exception);
	}

	// A WebView2 controller requires a desktop shared with its browser process.
	// Exercise the actual Gallery page with a hidden HWND before moving the shell to its private desktop.
	void VerifyWebDocument()
	{
		TUiContext ui;
		auto host = MakeComponent<TForm>(TConstructionContext(ui));
		host->Visible = false;
		const auto pages = PageCatalog();
		const auto& web = *std::ranges::find(pages, "Web", &TPageEntry::Name);
		auto page = web.Load(ui);
		auto& frame = static_cast<TExamplePage&>(page.GetFrameRoot());
		frame.Connect(web, {}, {}, {});
		frame.Parent = host.get();
		host->Realize();
		frame.PrepareCapture();
		auto& browser = *GetFormComponent<TEdgeBrowser>(frame, "Views.Example.Demo.Browser").Get();
		if (IsWindowVisible(host->GetHandle()) || !browser.GetWebView() || browser.GetDocumentTitle() != L"Studio proof")
			throw std::runtime_error("Hidden Gallery browser did not load the local proof");
		frame.Verify();
		if (auto error = TApplication(ui).GetLastException())
			std::rethrow_exception(error);
	}

	int Run(bool verify, const fs::path& capture, int show, std::optional<std::size_t> only = {})
	{
		TUiContext ui;
		TApplication app(ui);
		app.StopOnException = verify || !capture.empty();
		const auto sharedImages = LoadSharedImages(ui);
		const auto adapter = DclForm_Gallery::MakeAdapter<TGallery>();
		TCompiledFormLoadOptions options;
		options.RuntimeAdapter = &adapter;
		auto loaded = DclForm_Gallery::Load(ui, options);
		auto& shell = static_cast<TGallery&>(loaded.GetRoot());
		shell.Initialize(!verify && capture.empty() ? LayoutFile().parent_path() / L"showcase-layout.json" : fs::path{}, only.value_or(0));
		if (verify || !capture.empty())
		{
			shell.Show(SW_SHOWNORMAL);
			SetActiveWindow(shell.GetHandle());
			Pump(app);
			if (verify)
				shell.Verify(only);
			else
			{
				fs::create_directories(capture);
				for (std::size_t i = 0; i < shell.Pages().size(); ++i)
				{
					app.ColorMode = TColorMode::Light;
					shell.ShowPage(i);
					shell.DemonstrateOption();
					for (auto mode : { TColorMode::Light, TColorMode::Dark })
					{
						app.ColorMode = mode;
						Pump(app);
						shell.PrepareCapture();
						Capture(shell.GetHandle(), capture / (shell.Pages()[i].Name + (mode == TColorMode::Dark ? "-Dark.png" : "-Light.png")));
					}
				}
				shell.ExerciseShowcases(capture);
				shell.CaptureAbout(capture);
			}
			Pump(app);
			return 0;
		}
		const auto path = LayoutFile();
		if (fs::exists(path))
		{
			const auto initial = shell.SaveDockLayout();
			try
			{
				std::ifstream input(path, std::ios::binary);
				if (!input)
					throw std::runtime_error("Cannot open Gallery layout");
				shell.RestoreLayout(std::string(std::istreambuf_iterator<char>(input), {}));
			}
			catch (const std::exception&)
			{
				shell.RestoreLayout(initial);
				shell.FormFields.Field_Status.Get()->SetPanelText(0, L"The saved layout could not be restored.");
			}
		}
		shell.Show(show);
		const auto result = app.Run(shell);
		if (auto failure = app.GetLastException())
			std::rethrow_exception(failure);
		const auto layout = shell.SaveDockLayout();
		fs::create_directories(path.parent_path());
		std::ofstream output(path, std::ios::binary | std::ios::trunc);
		output.exceptions(std::ios::failbit | std::ios::badbit);
		output << layout;
		output.close();
		return result;
	}
} // namespace Gallery

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int show)
{
	bool interactive = false;
	try
	{
		int count{};
		const auto argv = CommandLineToArgvW(GetCommandLineW(), &count);
		if (!argv)
			throw std::system_error(GetLastError(), std::system_category(), "Read Gallery arguments");
		std::vector<std::wstring> args(argv + 1, argv + count);
		LocalFree(argv);
		interactive = args.empty();
		if (interactive)
			return Gallery::Run(false, {}, show);
		Dcl::Tests::QuietDialogs();
		if (args[0] == L"--verify" && args.size() <= 2)
		{
			std::optional<std::size_t> only;
			bool web = true;
			if (args.size() == 2)
			{
				const auto pages = Gallery::PageCatalog();
				const auto page = std::ranges::find_if(pages,
					[&](const auto& entry)
					{
						return std::ranges::equal(entry.Name, args[1]) || entry.Title == args[1];
					});
				if (page == pages.end())
					throw std::invalid_argument("Unknown Gallery page. Use its form name or navigation title.");
				only = page - pages.begin();
				web = page->Name == "Web";
			}
			if (web)
				Gallery::VerifyWebDocument();
			return Gallery::OnPrivateDesktop(
				[only]
				{
					return Gallery::Run(true, {}, SW_HIDE, only);
				});
		}
		if (args.size() == 2 && args[0] == L"--capture")
			return Gallery::OnPrivateDesktop(
				[&]
				{
					return Gallery::Run(false, args[1], SW_HIDE);
				});
		throw std::invalid_argument("Usage: dcl_gallery [--verify [page] | --capture <directory>]");
	}
	catch (const Dcl::TFormLoadError& error)
	{
		const auto& d = error.GetDiagnostic();
		std::fprintf(stderr, "Gallery form %s (%s) phase %d: ", d.Path.c_str(), d.ComponentId.c_str(), int(d.Phase));
		try
		{
			std::rethrow_exception(d.Cause);
		}
		catch (const std::exception& cause)
		{
			std::fprintf(stderr, "%s\n", cause.what());
		}
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "DCL Gallery: %s\n", error.what());
		if (interactive)
			MessageBoxA(nullptr, error.what(), "DCL Gallery", MB_OK | MB_ICONERROR);
	}
	return 1;
}
