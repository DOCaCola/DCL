#include "desktop_policy.hpp"
#include "test_support.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>
#include "Sample.hpp"
static_assert(std::same_as<decltype(DclForm_Sample::Fields{}.Field_Check), Dcl::TComponentRef<Dcl::TCheckBox>>);
static_assert(std::same_as<decltype(DclForm_Sample::Fields{}.Field_Frame), Dcl::TComponentRef<Dcl::TGroupBox>>);
static_assert(std::same_as<decltype(DclForm_Sample::Fields{}.Field_Radio), Dcl::TComponentRef<Dcl::TRadioButton>>);
static_assert(std::same_as<decltype(DclForm_Sample::Fields{}.Field_Choices), Dcl::TComponentRef<Dcl::TRadioGroup>>);

#include <dcl/windows_widgets.hpp>
#include "Large.hpp"
#include "Upper.hpp"
#include <iostream>
#include <bit>

#include "typed_event_behavior.hpp"
#include "native_range_generated_behavior.hpp"

bool VerifyStaticData();

namespace DclTests::BindingsConsumer
{
	using namespace Dcl;
	using namespace DclTests;

	namespace
	{
		constexpr char ButtonId[] = "00000000000000000000000000000003";
		constexpr char StatusId[] = "00000000000000000000000000000004";

		std::string Raw(const std::filesystem::path& Path)
		{
			std::ifstream File(Path, std::ios::binary);
			if (!File)
				throw std::runtime_error("Generated consumer fixture read failed");
			return { std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
		}
	} // namespace

	class TBehavior : public TForm
	{
	public:
		explicit TBehavior(TConstructionKey K)
			: TForm(K)
		{
			++Constructed;
		}

		DclForm_Sample::Fields FormFields;
		static inline unsigned Constructed = 0;
		unsigned Calls = 0;

		void Handle_OnApply(TComponent& Sender)
		{
			CHECK(&Sender == Dcl::GetFormComponent<Dcl::TButton>(*FormFields.Field_ToolsPanel.Get(), "ApplyButton").Get());
			++Calls;
			FormFields.Field_Status.Get()->Caption = L"Handled";
		}
	};

	int Entry(int Argc, wchar_t** Argv)
	{
		if (Argc != 2)
			return 2;
		Run("Typed positive generated consumer", VerifyTypedGeneratedConsumer);
		Run("Production range generated signatures", VerifyNativeRangeGeneratedConsumer);
		Run("compiled data in a static library and a package",
			[]
			{
				CHECK(VerifyStaticData());
				const auto Module = LoadLibraryW(DCL_DATA_PACKAGE);
				CHECK(Module);
				if (Module)
				{
					const auto Verify = std::bit_cast<bool (*)()>(GetProcAddress(Module, "VerifyPackageData"));
					CHECK(Verify && Verify());
					CHECK(FreeLibrary(Module));
				}
			});
		Run("emitted payload byte equality and sizes",
			[&]
			{
				const std::filesystem::path Root(Argv[1]);
				CHECK(DclForm_Sample::GetSource().Bytes == Raw(Root / L"表单.dclForm"));
				const auto Large = DclForm_Large::GetSource().Bytes, Upper = DclForm_Upper::GetSource().Bytes;
				CHECK(Large.size() == 96 * 1024 && Large == Raw(Root / "Large.dclForm"));
				CHECK(Upper.size() == TFormLimits{}.InputBytes && Upper == Raw(Root / "Upper.dclForm"));
			});
		Run("generated runtime and Design adapter",
			[]
			{
				TUiContext Context;
				const auto Adapter = DclForm_Sample::MakeAdapter<TBehavior>();
				TCompiledFormLoadOptions Options;
				Options.RuntimeAdapter = &Adapter;
				const auto Document = Dcl::ReadForm(DclForm_Sample::GetSource(), DclForm_Sample::MakeComponentSet()->GetCatalog());

				TFormLoadOptions Limited;
				Limited.Components = DclForm_Sample::MakeComponentSet();
				Limited.Limits.Components = 1;
				CHECK(Throws<TFormError>(
					[&]
					{
						LoadForm(Context, Document, Limited);
					}));
				auto Loaded = DclForm_Sample::Load(Context, Options);
				CHECK(CaptureForm(Loaded).GetDocument() == Document);
				auto& Root = dynamic_cast<TBehavior&>(Loaded.GetRoot());
				CHECK(TBehavior::Constructed == 1 && Root.Calls == 0);
				CHECK(Dcl::GetFormComponent<Dcl::TButton>(*Root.FormFields.Field_ToolsPanel.Get(), "ApplyButton").Get() ==
					Loaded.GetReference<TButton>(ButtonId).Get());
				CHECK(Root.FormFields.Field_Status.Get() == Loaded.GetReference<TLabel>(StatusId).Get());
				CHECK(Dcl::GetFormComponent<Dcl::TButton>(*Root.FormFields.Field_ToolsPanel.Get(), "ApplyButton")
						  .Get()
						  ->GetOnClick()
						  .GetReceiver()
						  .Get() == &Root);
				const auto List = Loaded.GetReference<TListBox>("00000000000000000000000000000005");
				CHECK(List);
				CHECK((List.Get()->GetSelectionMode() == TSelectionMode::MultiExtended && List.Get()->GetSelectedIndices() == TIndexSet{ 0, 2 }));
				CHECK(Root.FormFields.Field_Check.Get()->GetState() == TCheckBoxState::Grayed);
				CHECK(Root.FormFields.Field_Radio.Get()->GetChecked() &&
					Root.FormFields.Field_Radio.Get()->GetParent() == Root.FormFields.Field_Frame.Get());
				CHECK(Root.FormFields.Field_Choices.Get()->GetItemIndex() == 1 && Root.FormFields.Field_Choices.Get()->GetItems().GetCount() == 2);
				ShowHost(Root);
				CHECK(SendMessageW(List.Get()->GetHandle(), LB_GETSELCOUNT, 0, 0) == 2);
				CHECK(SendMessageW(Root.FormFields.Field_Check.Get()->GetHandle(), BM_GETCHECK, 0, 0) == BST_INDETERMINATE);
				CHECK(SendMessageW(GetDlgItem(Root.FormFields.Field_Choices.Get()->GetHandle(), 2), BM_GETCHECK, 0, 0) == BST_CHECKED);
				unsigned Choices = 0;
				List.Get()->GetOnSelectionChange().BindRuntime(Root,
					[&](TComponent&)
					{
						++Choices;
					});
				SendMessageW(List.Get()->GetHandle(), LB_SETSEL, FALSE, 0);
				SendMessageW(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(List.Get()->GetControlId(), LBN_SELCHANGE),
					reinterpret_cast<LPARAM>(List.Get()->GetHandle()));
				CHECK(List.Get()->GetCurrentIndices() == TIndexSet{ 2 } && Choices == 1 && List.Get()->GetSelectedCount() == 2);
				SendMessageW(
					Dcl::GetFormComponent<Dcl::TButton>(*Root.FormFields.Field_ToolsPanel.Get(), "ApplyButton").Get()->GetHandle(), BM_CLICK, 0, 0);
				CHECK(Root.Calls == 1 && Root.FormFields.Field_Status.Get()->Caption == L"Handled");
				Root.RecreateHandle();
				SendMessageW(
					Dcl::GetFormComponent<Dcl::TButton>(*Root.FormFields.Field_ToolsPanel.Get(), "ApplyButton").Get()->GetHandle(), BM_CLICK, 0, 0);
				CHECK(Root.Calls == 2);
				Options.Mode = TConstructionMode::Design();
				auto Design = DclForm_Sample::Load(Context, Options);
				CHECK(TBehavior::Constructed == 1 && dynamic_cast<TBehavior*>(&Design.GetRoot()) == nullptr);
				const auto DesignList = Design.GetReference<TListBox>("00000000000000000000000000000005");
				CHECK((DesignList.Get()->GetSelectedIndices() == TIndexSet{ 0, 2 } && DesignList.Get()->GetCurrentIndices() == TIndexSet{ 0, 2 }));
				auto DesignCheck = Design.GetReference<TCheckBox>("00000000000000000000000000000006");
				auto DesignRadio = Design.GetReference<TRadioButton>("00000000000000000000000000000008");
				auto DesignGroup = Design.GetReference<TRadioGroup>("00000000000000000000000000000009");
				CHECK(DesignCheck.Get()->GetState() == TCheckBoxState::Grayed && DesignRadio.Get()->GetChecked() &&
					DesignGroup.Get()->GetItemIndex() == 1);
				Design.GetRoot().Visible = false;
				RealizeHost(Design.GetRoot(), TDesktopPolicy::Hidden);
				SendMessageW(DesignCheck.Get()->GetHandle(), BM_CLICK, 0, 0);
				SendMessageW(DesignRadio.Get()->GetHandle(), BM_CLICK, 0, 0);
				SendMessageW(GetDlgItem(DesignGroup.Get()->GetHandle(), 1), BM_CLICK, 0, 0);
				CHECK(DesignCheck.Get()->GetState() == TCheckBoxState::Grayed && DesignRadio.Get()->GetChecked() &&
					DesignGroup.Get()->GetItemIndex() == 1);
				const auto& Event = Design.GetReference<TButton>(ButtonId).Get()->GetOnClick();
				CHECK(Event.GetSymbol().empty() && Event.GetBindingKind() == TEventBindingKind::Empty);
				CHECK(Document.GetData().Nodes[2].Events[0].Symbol == "OnApply");
				CHECK(!Event.GetReceiver().Get());
				const auto Weak = Dcl::GetFormComponent<Dcl::TButton>(*Root.FormFields.Field_ToolsPanel.Get(), "ApplyButton");
				Loaded = {};
				CHECK(!Weak.Get());
			});
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::BindingsConsumer
