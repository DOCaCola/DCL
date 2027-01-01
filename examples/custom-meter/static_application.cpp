#include "PackageMeter.hpp"
#include <dcl_example/meter.hpp>
#include <array>
#include <cstdio>

namespace
{
	using namespace Dcl;

	class TMeterForm final : public TForm
	{
	public:
		explicit TMeterForm(TConstructionKey Key)
			: TForm(Key)
		{
		}

		DclForm_PackageMeter::Fields FormFields;
		unsigned Changes = 0;

		void Handle_LevelChanged(TComponent& Sender)
		{
			const auto& Meter = dynamic_cast<DclExample::TMeter&>(Sender);
			++Changes;
			SetCaption(L"Static application meter: " + std::to_wstring(Meter.GetLevel()));
		}
	};

	void Require(bool Value, const char* Why)
	{
		if (!Value)
			throw std::runtime_error(Why);
	}

	void Verify(TUiContext& Context, TLoadedForm& Loaded, const std::shared_ptr<const TFormComponentSet>& Components)
	{
		auto& Root = dynamic_cast<TMeterForm&>(Loaded.GetRoot());
		auto* Meter = Root.FormFields.Field_Meter.Get();
		Require(Meter != nullptr, "Generated Meter field is empty.");
		Require(typeid(*Meter) == typeid(DclExample::TMeter), "Generated field has the wrong exact type.");
		Require(Meter->GetLevel() == 65 && Meter->GetEmphasized(), "Package form values were not loaded.");
		Require(!Root.GetVisible() && !Root.HandleAllocated(), "Consumer must start hidden and unrealized.");
		Root.Realize();
		Require(!IsWindowVisible(Root.GetHandle()), "Hidden consumer root became visible.");
		Require(Meter->HandleAllocated(), "Static Meter native realization failed.");
		Meter->SetLevel(70);
		Require(Root.Changes == 1, "Generated event handler was not invoked exactly once.");
		Require(Root.GetCaption() == L"Static application meter: 70", "Generated event sender was incorrect.");
		const auto Captured = CaptureForm(Loaded, { {}, Components });
		Require(Captured.GetDocument().GetData().Nodes.at(1).Class == "TExampleMeter", "Static capture lost the package class.");
		const auto Bytes = WriteForm(Captured.GetDocument(), Components->GetCatalog());
		TFormLoadOptions DesignOptions;
		DesignOptions.Components = Components;
		DesignOptions.Mode = TConstructionMode::Design();
		auto Design = LoadForm(Context, Bytes, DesignOptions);
		auto* DesignMeter = Dcl::GetFormComponent<DclExample::TMeter>(Design.GetRoot(), "Meter").Get();
		Require(DesignMeter && DesignMeter->GetLevel() == 70, "Static Design reload lost the typed package values.");
		Require(!Design.GetRoot().HandleAllocated() && !DesignMeter->HandleAllocated(), "Design reload allocated native windows.");
		Require(DesignMeter->GetOnLevelChange().GetBindingKind() == TEventBindingKind::Empty, "Design reload bound runtime handlers.");
		for (const auto* Module : { L"dcl_runtime.dll", L"dcl_runtime_test.dll", L"dcl_meter_package.dll" })
			Require(GetModuleHandleW(Module) == nullptr, "Static application loaded a DCL or component DLL.");
		std::puts("STATIC_PACKAGE_CONSUMER fields=typed level=70 events=1 capture=preserved design=inert visible=0");
	}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR CommandLine, int ShowCommand)
{
	try
	{
		const bool VerifyOnly = std::wstring_view(CommandLine) == L"--verify";
		if (!VerifyOnly && *CommandLine)
			throw std::invalid_argument("Supported option: --verify.");
		TUiContext Context;
		TApplication Application(Context);
		Application.StopOnException = VerifyOnly;
		const auto Adapter = DclForm_PackageMeter::MakeAdapter<TMeterForm>();
		TCompiledFormLoadOptions Options;
		Options.RuntimeAdapter = &Adapter;
		auto Loaded = DclForm_PackageMeter::Load(Context, Options);
		if (VerifyOnly)
		{
			Verify(Context, Loaded, DclForm_PackageMeter::MakeComponentSet());
			return 0;
		}
		Loaded.GetRoot().Show(ShowCommand);
		const auto Result = Application.Run(Loaded.GetRoot());
		if (auto Error = Application.GetLastException())
			std::rethrow_exception(Error);
		return Result;
	}
	catch (const std::exception& E)
	{
		std::fprintf(stderr, "Static package application: %s\n", E.what());
		return 1;
	}
}
