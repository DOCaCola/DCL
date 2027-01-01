#include "behavior.hpp"
#include <cstdio>
#include <system_error>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int ShowCommand)
{
	try
	{
		Dcl::TUiContext Context;
		Dcl::TApplication Application(Context);
		const auto Adapter = DclForm_GeneratedExample::MakeAdapter<GeneratedExample::TMainForm>();
		Dcl::TCompiledFormLoadOptions Options;
		Options.RuntimeAdapter = &Adapter;
		auto Loaded = DclForm_GeneratedExample::Load(Context, Options);
		Loaded.GetRoot().Show(ShowCommand);
		const auto Result = Application.Run(Loaded.GetRoot());
		if (const auto Error = Application.GetLastException())
			std::rethrow_exception(Error);
		return Result;
	}
	catch (const Dcl::TFormLoadError& Error)
	{
		const auto& D = Error.GetDiagnostic();
		std::fprintf(stderr, "Generated example load phase=%d path=%s id=%s\n", static_cast<int>(D.Phase), D.Path.c_str(), D.ComponentId.c_str());
	}
	catch (const Dcl::TFormError& Error)
	{
		const auto& D = Error.GetDiagnostic();
		std::fprintf(stderr, "Generated example form path=%s expected=%s\n", D.Path.c_str(), D.Expected.c_str());
	}
	catch (const std::system_error& Error)
	{
		std::fprintf(stderr, "Generated example native/system=%d\n", Error.code().value());
	}
	catch (const std::exception& Error)
	{
		std::fprintf(stderr, "Generated example: %s\n", Error.what());
	}
	return 1;
}
