#include <dcl/designer_host.hpp>
#include "probe_ready.hpp"
#include "appearance_settings.hpp"
#include "text_conversion.hpp"
#include "../../src/platform/windows/package_options.hpp"
#include <dcl/component_packages.hpp>
#include <shellapi.h>
#include <cstdio>

namespace
{
	void Report(std::exception_ptr Error, bool Quiet)
	{
		try
		{
			const auto Text = DclDesigner::ErrorText(Error);
			const auto Encoded = DclDesigner::Utf8(Text);
			std::fprintf(stderr, "DCL designer: %s\n", Encoded.c_str());
			if (!Quiet)
			{
				MessageBoxW(nullptr, Text.c_str(), L"Direct Component Library Designer", MB_OK | MB_ICONERROR);
			}
		}
		catch (...)
		{
			if (!Quiet)
			{
				MessageBoxW(nullptr, L"Application callback failed.", L"Direct Component Library Designer", MB_OK | MB_ICONERROR);
			}
		}
	}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR CommandLine, int ShowCommand)
{
	const bool Probe = std::wstring_view(CommandLine).find(DclDesigner::ProbeReadySwitch) != std::wstring_view::npos;
	bool Quiet = Probe;
	try
	{
		DclDesigner::TProbeReadyEvent Ready(CommandLine);
		int Argc = 0;

		struct TArguments
		{
			wchar_t** Values;

			~TArguments()
			{
				if (Values)
					LocalFree(Values);
			}
		} Args{ CommandLineToArgvW(GetCommandLineW(), &Argc) };

		if (!Args.Values)
			throw std::runtime_error("Cannot parse designer command line.");
		for (int I = 1; I < Argc; ++I)
			if (std::wstring_view(Args.Values[I]) == L"--hidden")
				Quiet = true;
		bool Hidden = false, FormSeen = false;
		std::filesystem::path Document;
		Dcl::Detail::TPackageOptions PackageOptions;
		for (int I = 1; I < Argc;)
		{
			if (PackageOptions.Consume(Argc, Args.Values, I))
				continue;
			const std::wstring_view Flag(Args.Values[I]);
			if (Flag.starts_with(DclDesigner::ProbeReadySwitch))
			{
				++I;
				continue;
			}
			if (Flag == L"--hidden")
			{
				if (Hidden)
					throw std::invalid_argument("Duplicate --hidden option.");
				Hidden = true;
				++I;
				continue;
			}
			if (Flag == L"--form")
			{
				if (FormSeen || I + 1 == Argc)
					throw std::invalid_argument("Expected one --form <path> option.");
				Document = Args.Values[I + 1];
				if (Document.empty())
					throw std::invalid_argument("Initial form path is empty.");
				FormSeen = true;
				I += 2;
				continue;
			}
			throw std::invalid_argument("Unknown designer command line option.");
		}
		const auto Selection = PackageOptions.Resolve(!Quiet);
		const auto Packages = Dcl::LoadComponentPackages(Selection.Paths, {}, {}, Selection.ExpectedIds);
		DclDesigner::TDesignerHostOptions Options;
		Options.Components = Packages.GetComponents();
		Options.AdditionalPresentation = Packages.GetPresentation();
		Options.PackageConfigurationPath = Selection.SettingsPath;
		Options.InitialDocument = std::move(Document);
		Dcl::TUiContext Context;
		Dcl::TApplication Application(Context);
		Application.StopOnException = Quiet;
		auto SavedMode = DclDesigner::LoadDesignerColorMode();
		Application.SetColorMode(SavedMode);
		auto Shell = DclDesigner::StartDesignerHost(
			Dcl::TConstructionContext(Context), Application, Options, Hidden ? SW_HIDE : ShowCommand, !Hidden, Ready.Get());
		Application.GetOnColorModeChanged().BindRuntime(*Shell,
			[&](Dcl::TComponent&)
			{
				const auto Mode = Application.GetColorMode();
				if (SavedMode != Mode)
				{
					DclDesigner::SaveDesignerColorMode(Mode);
					SavedMode = Mode;
				}
			});
		if (Hidden)
		{
			if (!Shell->HandleAllocated() || IsWindowVisible(Shell->GetHandle()))
				throw std::runtime_error("Hidden designer startup did not remain hidden.");
			if (auto Error = Application.GetLastException())
				std::rethrow_exception(Error);
			if (auto Failure = Application.GetLastDeferredFailure())
				std::rethrow_exception(Failure->Exception);
			std::size_t Factories = 0;
			for (std::size_t I = 0; I < Options.Components->GetRegistry().GetClassCount(); ++I)
				Factories += Options.Components->GetRegistry().GetFactory(Options.Components->GetRegistry().GetClass(I)) ? 1 : 0;
			std::printf("DESIGNER_HIDDEN_STARTUP registry=%zu factories=%zu bindings=%zu packages=%zu visible=0 document=%d\n",
				Options.Components->GetRegistry().GetClassCount(), Factories, Options.Components->GetBindings().size(), Packages.GetPackages().size(),
				FormSeen);
			return 0;
		}
		const int Result = Application.Run(*Shell);
		if (auto Error = Application.GetLastException())
		{
			Report(Error, Quiet);
		}
		return Result;
	}
	catch (...)
	{
		Report(std::current_exception(), Quiet);
		return 1;
	}
}
