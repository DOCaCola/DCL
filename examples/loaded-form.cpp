#include <dcl/forms.hpp>

#include <dcl/form_files.hpp>
#include <iostream>
#include <cstdlib>

namespace
{

	class TExampleForm final : public Dcl::TForm
	{
	public:
		explicit TExampleForm(Dcl::TConstructionKey Key)
			: TForm(Key)
		{
		}

		void ButtonClick(Dcl::TComponent&)
		{
			Status.Get()->SetCaption(L"Button clicks: " + std::to_wstring(++Clicks));
		}

		Dcl::TComponentRef<Dcl::TButton> Button;
		Dcl::TComponentRef<Dcl::TLabel> Status;
		unsigned Clicks = 0;
	};

	void Register(TExampleForm&, Dcl::THandlerTable<TExampleForm>& Handlers)
	{
		Handlers.Register<&TExampleForm::ButtonClick>("OnButtonClick");
	}

	void BindFields(TExampleForm& Form, const Dcl::TFormLookup&)
	{
		Form.Button = Dcl::GetFormComponent<Dcl::TButton>(Form, "OwnerPanel.TestButton");
		Form.Status = Dcl::GetFormComponent<Dcl::TLabel>(Form, "Status");
	}

}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int ShowCommand)
{
	const int Argc = __argc;
	wchar_t** Argv = __wargv;
	if (Argc != 2)
	{
		std::cerr << "Usage: dcl_loaded_form_example input.dclForm\n";
		return 2;
	}
	try
	{
		Dcl::TUiContext Context;
		Dcl::TApplication Application(Context);
		const Dcl::TTypedFormRuntimeAdapter<TExampleForm> Behavior(&Register, &BindFields);
		Dcl::TFormLoadOptions Options;
		Options.Components = Dcl::GetBuiltinFormComponents();
		Options.RuntimeAdapter = &Behavior;
		const auto Document = Dcl::ReadFormFile(Argv[1], Options.Components->GetCatalog());
		auto Loaded = Dcl::LoadForm(Context, Document, Options);
		// Loading publishes a logical graph. Native realization is explicit.
		Loaded.GetRoot().Show(ShowCommand);
		const int Result = Application.Run(Loaded.GetRoot());
		if (const auto Error = Application.GetLastException())
		{
			std::rethrow_exception(Error);
		}
		return Result;
	}
	catch (const Dcl::TFormLoadError& Error)
	{
		const auto& Diagnostic = Error.GetDiagnostic();
		std::cerr << Error.what() << " phase " << static_cast<int>(Diagnostic.Phase) << " at " << Diagnostic.Path << " [" << Diagnostic.ComponentId
				  << "]\n";
		try
		{
			std::rethrow_exception(Diagnostic.Cause);
		}
		catch (const std::exception& Cause)
		{
			std::cerr << Cause.what() << '\n';
		}
		catch (...)
		{
			std::cerr << "Application adapter failed.\n";
		}
	}
	catch (const Dcl::TFormError& Error)
	{
		const auto& Diagnostic = Error.GetDiagnostic();
		std::cerr << "Form error at " << Diagnostic.Path << ": " << Diagnostic.Expected << '\n';
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
	}
	return 1;
}
