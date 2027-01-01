#include <dcl/windows_menus.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/persistence.hpp>
#include <dcl/windows.hpp>
#include <array>
#include <dcl/form_files.hpp>
#include <iostream>
#include <cstdio>
#include <fcntl.h>
#include <io.h>

int main(int Argc, char** Argv)
{
	if (Argc != 2)
	{
		std::cerr << "Usage: dcl_form_codec_example input.dclForm\n";
		return 2;
	}
	try
	{
		const std::array<const Dcl::TClassDescriptor*, 16> Types{ &Dcl::TComponent::StaticClass(), &Dcl::TForm::StaticClass(),
			&Dcl::TPanel::StaticClass(), &Dcl::TButton::StaticClass(), &Dcl::TLabel::StaticClass(), &Dcl::TTextEdit::StaticClass(),
			&Dcl::TComboBox::StaticClass(), &Dcl::TListBox::StaticClass(), &Dcl::TActionList::StaticClass(), &Dcl::TAction::StaticClass(),
			&Dcl::TMainMenu::StaticClass(), &Dcl::TContextMenu::StaticClass(), &Dcl::TMenuItem::StaticClass(), &Dcl::TImageList::StaticClass(),
			&Dcl::TToolBar::StaticClass(), &Dcl::TToolBarButton::StaticClass() };
		const Dcl::TFormClassCatalog Catalog(Types);
		const auto Document = Dcl::ReadFormFile(Argv[1], Catalog);
		if (_setmode(_fileno(stdout), _O_BINARY) == -1)
		{
			throw std::runtime_error("Cannot set canonical stdout byte mode.");
		}
		std::cout << Dcl::WriteForm(Document, Catalog);
		return std::cout ? 0 : 1;
	}
	catch (const Dcl::TFormError& Error)
	{
		const auto& Diagnostic = Error.GetDiagnostic();
		std::cerr << "Form error " << static_cast<int>(Diagnostic.Code) << " at " << Diagnostic.Path << ": " << Diagnostic.Expected << " ("
				  << Diagnostic.Actual << ")\n";
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
	}
	return 1;
}
