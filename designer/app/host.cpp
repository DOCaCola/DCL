#include "shell.hpp"
#include <dcl/designer_host.hpp>

namespace DclDesigner
{
	Dcl::TComponentPtr<Dcl::TForm> StartDesignerHost(const Dcl::TConstructionContext& Context, Dcl::TApplication& Application,
		const TDesignerHostOptions& Options, int ShowCommand, bool ShowNative, HANDLE Ready)
	{
		if (Context.GetMode() != Dcl::TCreationMode::Runtime)
			throw std::invalid_argument("Designer host requires Runtime mode.");
		auto Shell = Dcl::MakeComponent<TDesignerShell>(Context, Options);
		Shell->InstallDeferredFailureHandler(Application);
		Shell->Start(ShowCommand, ShowNative, Ready, Options.InitialDocument);
		return Dcl::TComponentPtr<Dcl::TForm>(Shell.release());
	}
}
