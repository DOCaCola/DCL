#include <dcl/designer_host.hpp>
#include <dcl_example/provider.hpp>
#include <cstdio>
#include <shellapi.h>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int ShowCommand)
{
	try
	{
		int Count = 0;
		auto* Arguments = CommandLineToArgvW(GetCommandLineW(), &Count);
		if (!Arguments)
			throw std::runtime_error("Cannot read designer arguments.");

		struct TArguments
		{
			wchar_t** Value;

			~TArguments()
			{
				LocalFree(Value);
			}
		} Owned{ Arguments };

		bool Hidden = false;
		std::filesystem::path Document;
		for (int I = 1; I < Count; ++I)
		{
			const std::wstring_view Flag(Arguments[I]);
			if (Flag == L"--hidden")
				Hidden = true;
			else if (Flag == L"--form" && I + 1 < Count)
				Document = Arguments[++I];
			else
				throw std::invalid_argument("Expected --hidden or --form <path>.");
		}
		Dcl::TUiContext Context;
		Dcl::TApplication Application(Context);
		Application.StopOnException = Hidden;
		DclDesigner::TDesignerHostOptions Options;
		Options.Components = DclExample::MeterComponents();
		Options.AdditionalPresentation = DclExample::MeterPresentation();
		Options.InitialDocument = std::move(Document);
		auto Host = DclDesigner::StartDesignerHost(Dcl::TConstructionContext(Context), Application, Options, Hidden ? SW_HIDE : ShowCommand, !Hidden);
		if (Hidden)
		{
			if (!Host->HandleAllocated() || IsWindowVisible(Host->GetHandle()) || Application.GetLastException())
				return 1;
			std::printf("CUSTOM_DESIGNER_STARTUP registry=%zu bindings=%zu visible=0\n", Options.Components->GetRegistry().GetClassCount(),
				Options.Components->GetBindings().size());
			return 0;
		}
		return Application.Run(*Host);
	}
	catch (const std::exception& Error)
	{
		std::fprintf(stderr, "Custom designer: %s\n", Error.what());
		return 1;
	}
}
