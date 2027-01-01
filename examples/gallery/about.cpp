#include "about.hpp"
#include "AboutBox.hpp"
#include <dcl/package_abi.h>
#include <shellapi.h>
#include <format>

namespace Gallery
{
	namespace
	{
		class TAboutBox final : public TForm
		{
		public:
			using TForm::TForm;
			DclForm_AboutBox::Fields FormFields;

			void Handle_OpenDocument(TComponent&, const std::wstring& link, TSysLinkType)
			{
				const std::filesystem::path source(DCL_GALLERY_SOURCE_DIR);
				const auto document =
					(link == L"Guide" ? source / "examples/gallery/README.md" : source / "docs/designer-component-coverage.md").make_preferred();
				SHELLEXECUTEINFOW request{ sizeof(request) };
				request.fMask = SEE_MASK_NOASYNC;
				request.hwnd = GetHandle();
				request.lpFile = document.c_str();
				request.nShow = SW_SHOWNORMAL;
				if (!ShellExecuteExW(&request))
					throw std::system_error(GetLastError(), std::system_category(), "Open Gallery document");
			}
		};
	} // namespace

	TLoadedForm LoadAboutBox(TUiContext& ui)
	{
		const auto adapter = DclForm_AboutBox::MakeAdapter<TAboutBox>();
		TCompiledFormLoadOptions options;
		options.RuntimeAdapter = &adapter;
		auto loaded = DclForm_AboutBox::Load(ui, options);
		auto& box = static_cast<TAboutBox&>(loaded.GetRoot());
		box.FormFields.Field_Version.Get()->Caption =
			std::format(L"Version {} \u00b7 {} build \u00b7 x64", DCL_GALLERY_VERSION, DCL_GALLERY_CONFIGURATION);
		box.FormFields.Field_Abi.Get()->Caption = std::format(L"DCL package ABI {}", DCL_PACKAGE_ABI_REVISION);
		return loaded;
	}
} // namespace Gallery
