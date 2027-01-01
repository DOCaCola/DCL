#include "Module.hpp"
#include <fstream>
#include <iterator>

#ifdef DCL_PACKAGE_FIXTURE_KIND
extern "C" __declspec(dllexport) bool VerifyPackageData()
#else
bool VerifyStaticData()
#endif
{
	const auto Read = [](const char* File)
	{
		std::ifstream Input(std::filesystem::path(DATA_DIRECTORY) / File, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(Input), {});
	};
	const auto Source = DclForm_Module::GetSource();
	Dcl::TUiContext Ui;
	auto Loaded = DclForm_Module::Load(Ui);
	const auto Caption = Dcl::GetFormComponent<Dcl::TLabel>(Loaded.GetRoot(), "Page.Text2").Get()->GetCaption();
	const std::string Name = MODULE_NAME;
	return Source.Bytes == Read("Module.dclForm") && Source.ReadFrame("Inner.dclForm") == Read("Inner.dclForm") &&
		Caption == std::wstring(Name.begin(), Name.end()) + std::wstring(23000, L'x');
}
