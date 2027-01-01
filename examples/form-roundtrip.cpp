#include <dcl/windows_widgets.hpp>
#include <dcl/forms.hpp>
#include <dcl/form_files.hpp>

#include <array>
#include <filesystem>
#include <iostream>

namespace
{
	using namespace Dcl;
	// The initial capture visits the root, then its two children in owning order.
	constexpr std::string_view RootId = "00000000000000000000000000000001";
	constexpr std::string_view ButtonId = "00000000000000000000000000000002";
	constexpr std::string_view StatusId = "00000000000000000000000000000003";
	constexpr std::string_view NoteId = "00000000000000000000000000000004";

	void Require(bool Condition, const char* Description)
	{
		if (!Condition)
		{
			throw std::runtime_error(Description);
		}
	}

	TFormClassCatalog Catalog()
	{
		const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
			&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass() };
		return TFormClassCatalog(Types);
	}

	TFormNode& Node(TFormDocument& Document, std::string_view Id)
	{
		for (auto& Entry : Document.GetData().Nodes)
		{
			if (Entry.Id == Id)
			{
				return Entry;
			}
		}
		throw std::logic_error("Expected document ID missing.");
	}

	void SetCaption(TFormDocument& Document, std::string_view Id, std::string_view Caption)
	{
		for (auto& Property : Node(Document, Id).Properties)
		{
			if (Property.Name == "Caption")
			{
				Property.Value = std::string(Caption);
				return;
			}
		}
		throw std::logic_error("Expected caption property missing.");
	}

	class TExampleForm final : public TForm
	{
	public:
		explicit TExampleForm(TConstructionKey Key)
			: TForm(Key)
		{
		}

		TComponentRef<TButton> Button;
		TComponentRef<TLabel> Status;
		unsigned Clicks = 0;

		void Apply(TComponent& Sender)
		{
			Require(&Sender == Button.Get(), "Unexpected event sender.");
			Status.Get()->Caption = L"Button clicks: " + std::to_wstring(++Clicks);
		}
	};

	void Register(TExampleForm&, THandlerTable<TExampleForm>& Handlers)
	{
		Handlers.Register<&TExampleForm::Apply>("OnApply");
	}

	void BindFields(TExampleForm& Form, const TFormLookup&)
	{
		Form.Button = GetFormComponent<TButton>(Form, "RenamedApplyButton");
		Form.Status = GetFormComponent<TLabel>(Form, "Status");
	}

	TComponentPtr<TExampleForm> CreateForm(TUiContext& Context)
	{
		auto Form = MakeComponent<TExampleForm>(TConstructionContext(Context));
		Form->Name = "RoundTripForm";
		Form->Caption = L"DCL capture, save and reload";
		Form->SetGeometry(TFormGeometry{ { 120, 80 }, { 560, 220 } });
		auto& Button = Form->Create<TButton>();
		Button.Name = "ApplyButton";
		Button.Caption = L"Apply";
		Button.SetGeometry(TChildGeometry{ { 24, 24 }, 160, 32 });
		Button.Parent = Form.get();
		auto& Status = Form->Create<TLabel>();
		Status.Name = "Status";
		Status.Caption = L"Ready";
		Status.SetGeometry(TChildGeometry{ { 24, 80 }, 460, 24 });
		Status.Parent = Form.get();
		Form->Button = TComponentRef<TButton>(Button);
		Form->Status = TComponentRef<TLabel>(Status);
		THandlerTable<TExampleForm> Handlers(*Form);
		Register(*Form, Handlers);
		Button.GetOnClick().BindNamed(Handlers, "OnApply");
		return Form;
	}

	bool RoundTrip(const std::filesystem::path& Directory)
	{
		const auto RuntimePath = Directory / L"runtime.dclForm";
		const auto DesignPath = Directory / L"design.dclForm";
		const auto Classes = Catalog();
		TUiContext Context;
		TApplication Application(Context);
		auto Original = CreateForm(Context);
		TCapturedForm Saved;
		auto Candidate = CaptureForm<TExampleForm>(*Original);
		Require(Candidate.GetReference<TForm>(RootId).Get() == Original.get() &&
				Candidate.GetReference<TButton>(ButtonId).Get() == Original->Button.Get() &&
				Candidate.GetReference<TLabel>(StatusId).Get() == Original->Status.Get(),
			"Initial owning order must match the field IDs.");
		SaveFormFile(RuntimePath, Candidate.GetDocument(), Classes);
		Saved = std::move(Candidate);
		Require(ReadFormFile(RuntimePath, Classes) == Saved.GetDocument(), "Initial disk snapshot differs.");
		std::cout << "PASS: typed Runtime capture -> save -> read\n";

		Original->Caption = L"DCL saved edit";
		Original->Button.Get()->Name = "RenamedApplyButton";
		Original->Button.Get()->Caption = L"Apply saved edit";
		Original->Button.Get()->SetGeometry(TChildGeometry{ { 36, 28 }, 180, 36 });
		Original->Status.Get()->Caption = L"Edited before saving";
		auto& Note = Original->Create<TComponent>();
		Note.Name = "AddedNote";
		Candidate = CaptureForm(Saved);
		Require(Candidate.GetReference<TButton>(ButtonId).Get() == Original->Button.Get() &&
				Candidate.GetReference<TLabel>(StatusId).Get() == Original->Status.Get() && Candidate.GetReference<TComponent>(NoteId).Get() == &Note,
			"Edit changed stable identities.");

		SaveFormFile(RuntimePath, Candidate.GetDocument(), Classes);
		Saved = std::move(Candidate);
		Require(CaptureForm(Saved).GetDocument() == Saved.GetDocument(), "Recapture must retain added IDs.");
		const auto ReopenedDocument = ReadFormFile(RuntimePath, Classes);
		Require(ReopenedDocument == Saved.GetDocument(), "Edited disk snapshot differs.");
		Require(WriteForm(ReopenedDocument, Classes) == WriteForm(Saved.GetDocument(), Classes), "Canonical bytes differ after file round-trip.");
		const TTypedFormRuntimeAdapter<TExampleForm> Behavior(&Register, &BindFields);
		TFormLoadOptions RuntimeOptions;
		RuntimeOptions.Components = Dcl::GetBuiltinFormComponents();
		RuntimeOptions.RuntimeAdapter = &Behavior;
		auto Reloaded = LoadForm(Context, ReopenedDocument, RuntimeOptions);
		auto& Runtime = dynamic_cast<TExampleForm&>(Reloaded.GetRoot());
		Require(!Runtime.HandleAllocated() && Runtime.Clicks == 0, "Load must publish fresh logical behavior.");
		Require(Runtime.Caption == L"DCL saved edit" && Runtime.Button.Get()->Name == "RenamedApplyButton" &&
				Runtime.Button.Get()->Caption == L"Apply saved edit" &&
				Runtime.Button.Get()->GetGeometry() == TControlGeometry(TChildGeometry{ { 36, 28 }, 180, 36 }) &&
				Runtime.Status.Get()->Caption == L"Edited before saving" && Reloaded.GetReference(NoteId).Get()->Name == "AddedNote",
			"Reload lost edited state or IDs.");
		Require(Runtime.Button.Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Named &&
				Runtime.Button.Get()->GetOnClick().GetSymbol() == "OnApply",
			"Reload lost named behavior.");
		std::cout << "PASS: explicit replacement -> read -> typed LoadForm; edited and added IDs retained\n";

		// Design saves use edited document data. Preview event slots are intentionally empty.
		auto DesignDocument = ReopenedDocument;
		SetCaption(DesignDocument, ButtonId, "Design document edit");
		Node(DesignDocument, ButtonId).Events[0].Symbol = "UncompiledPreviewClick";
		TFormLoadOptions DesignOptions;
		DesignOptions.Components = Dcl::GetBuiltinFormComponents();
		DesignOptions.Mode = TConstructionMode::Design();
		DesignOptions.RuntimeAdapter = &Behavior;
		auto Preview = LoadForm(Context, DesignDocument, DesignOptions);
		auto& PreviewButton = *Preview.GetReference<TButton>(ButtonId).Get();
		Require(PreviewButton.GetOnClick().GetBindingKind() == TEventBindingKind::Empty, "Design preview must have an empty event slot.");
		PreviewButton.Caption = L"Preview-only mutation";
		SaveFormFile(DesignPath, DesignDocument, Classes);
		const auto DesignRead = ReadFormFile(DesignPath, Classes);
		Require(DesignRead == DesignDocument, "Design file must preserve the edited document, including symbols.");
		auto ReopenedPreview = LoadForm(Context, DesignRead, DesignOptions);
		Require(ReopenedPreview.GetReference<TButton>(ButtonId).Get()->Caption == L"Design document edit" &&
				ReopenedPreview.GetReference<TButton>(ButtonId).Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty &&
				ReopenedPreview.GetSource() == DesignDocument,
			"Design reload lost authoritative data.");
		std::cout << "PASS: document-authoritative Design save/read/load retains uncompiled event symbol\n";

		STARTUPINFOW Startup{ sizeof(Startup) };
		GetStartupInfoW(&Startup);
		Runtime.Show((Startup.dwFlags & STARTF_USESHOWWINDOW) ? Startup.wShowWindow : SW_SHOWNORMAL);
		const int Result = Application.Run(Runtime);
		if (const auto Error = Application.GetLastException())
		{
			std::rethrow_exception(Error);
		}
		Require(Result == 0 && !Runtime.HandleAllocated(), "Runtime must close and tear down its native graph.");
		std::cout << "Runtime closed normally." << std::endl;
		return true;
	}
}

int wmain(int Argc, wchar_t** Argv)
{
	if (Argc != 2)
	{
		std::cerr << "Usage: dcl_form_roundtrip_example <new output directory>" << std::endl;
		return 2;
	}
	try
	{
		std::filesystem::path Directory(Argv[1]);
		Require(std::filesystem::create_directory(Directory), "Choose a new output directory.");
		// On failure leave the owned directory intact, for inspection.
		if (!RoundTrip(Directory))
		{
			return 1;
		}
		std::wcout << L"Saved runtime.dclForm and design.dclForm under " << Directory.native() << std::endl;
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
