#include <dcl/windows_bars.hpp>
#include "scoped_keyboard_state.hpp"
#include <dcl/windows_design.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include "desktop_policy.hpp"
#include "native_fixture.hpp"
#include "native_menu_input.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include <windowsx.h>
#include "test_support.hpp"
#include "behavior.hpp"
#include <dcl/form_files.hpp>
#include <array>
#include "image_list_document.hpp"
#include <functional>

namespace DclTests::GeneratedRuntime
{
	using namespace Dcl;
	using namespace DclTests;

	struct TStartupRun
	{
		std::function<void()> Call;
		bool Entered = false;

		static LRESULT CALLBACK Procedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Actor = *reinterpret_cast<TStartupRun*>(Data);
			if (M == WM_APP + 0xDCF)
			{
				Actor.Entered = true;
				Actor.Call();
				return 0;
			}
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(Window, Procedure, Id);
			return DefSubclassProc(Window, M, W, L);
		}
	};

#include "design_layout_generated_tests.inc"

	TFormClassCatalog GeneratedCatalog()
	{
		const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
			&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(), &TCheckBox::StaticClass(),
			&TGroupBox::StaticClass(), &TRadioButton::StaticClass(), &TRadioGroup::StaticClass(), &TActionList::StaticClass(),
			&TAction::StaticClass(), &TMainMenu::StaticClass(), &TContextMenu::StaticClass(), &TMenuItem::StaticClass(), &TImageList::StaticClass(),
			&TToolBar::StaticClass(), &TToolBarButton::StaticClass(), &TStatusBar::StaticClass() };
		return TFormClassCatalog(Types);
	}

	struct TGeneratedRuntimeFixture
	{
		TFormClassCatalog Catalog = GeneratedCatalog();
		TFormDocument Saved;
		TFormDocument Document = Dcl::ReadForm(DclForm_GeneratedExample::GetSource(), DclForm_GeneratedExample::MakeComponentSet()->GetCatalog());
		TUiContext Context;
		TApplication Application{ Context };
		TTypedFormRuntimeAdapter<GeneratedExample::TMainForm> Adapter = DclForm_GeneratedExample::MakeAdapter<GeneratedExample::TMainForm>();
		TCompiledFormLoadOptions Options;
		TLoadedForm Loaded;

		explicit TGeneratedRuntimeFixture(const std::filesystem::path& Path)
			: Saved(ReadFormFile(Path, Catalog))
		{
			CHECK(Document == Saved);

			Options.RuntimeAdapter = &Adapter;
			Loaded = DclForm_GeneratedExample::Load(Context, Options);
			CHECK(CaptureForm(Loaded).GetDocument() == Saved);
		}
	};

	void GeneratedVisibilityRuntime(TLoadedForm& Loaded)
	{
		auto& Root = dynamic_cast<GeneratedExample::TMainForm&>(Loaded.GetRoot());
		const auto Menu = Root.FormFields.Field_MainMenu;
		const auto ApplyMenu = Dcl::GetFormComponent<Dcl::TMenuItem>(*Root.FormFields.Field_MainMenu.Get(), "FileMenu.ApplyMenu");
		const auto HiddenMenu = Loaded.GetReference<TMenuItem>("0000000000000000000000000000000e");
		CHECK(HiddenMenu && !HiddenMenu.Get()->GetVisible() && ApplyMenu.Get()->GetVisible());
		CHECK(GetMenuItemCount(Menu.Get()->GetHandle()) == 1 && Menu.Get()->GetItemCount() == 2);
		const auto HiddenIdentity = HiddenMenu.GetIdentity();
		const auto NativeMenu = Menu.Get()->GetHandle();
		HiddenMenu.Get()->Visible = true;
		CHECK(GetMenuItemCount(NativeMenu) == 2 && Menu.Get()->GetHandle() == NativeMenu && HiddenMenu.GetIdentity() == HiddenIdentity);
		HiddenMenu.Get()->Visible = false;
		CHECK(GetMenuItemCount(NativeMenu) == 1 && Menu.Get()->GetHandle() == NativeMenu && HiddenMenu.GetIdentity() == HiddenIdentity);
		const auto VisibilityCapture = CaptureForm(Loaded);
		const auto& VisibilityNodes = VisibilityCapture.GetDocument().GetData().Nodes;
		const auto HiddenNode = std::find_if(VisibilityNodes.begin(), VisibilityNodes.end(),
			[](const auto& N)
			{
				return N.Id == "0000000000000000000000000000000e";
			});
		CHECK(HiddenNode != VisibilityNodes.end());
		CHECK(std::any_of(HiddenNode->Properties.begin(), HiddenNode->Properties.end(),
			[](const auto& P)
			{
				return P.Name == "Visible" && !std::get<bool>(P.Value);
			}));
	}

	void GeneratedVisibilityDesign(TLoadedForm& Design)
	{
		const auto DesignItem = Design.GetReference<TMenuItem>("0000000000000000000000000000000a");
		const auto HiddenDesign = Design.GetReference<TMenuItem>("0000000000000000000000000000000e");
		CHECK(HiddenDesign && !HiddenDesign.Get()->GetVisible() && DesignItem.Get()->GetVisible() && !HiddenDesign.Get()->GetNativeCommandId());
		std::puts(
			"MENU_GENERATED_VISIBLE explicit_false=1 default_true=1 canonical_retained=1 native_omission=1 same_handle_identity=1 capture=1 design_inert=1");
	}

	int MenuVisibility(const std::filesystem::path& Path)
	{
		Run("generated menu visibility without native tracking",
			[&]
			{
				const auto Catalog = GeneratedCatalog();
				const auto Saved = ReadFormFile(Path, Catalog);
				const auto Document =
					Dcl::ReadForm(DclForm_GeneratedExample::GetSource(), DclForm_GeneratedExample::MakeComponentSet()->GetCatalog());
				CHECK(Document == Saved);
				TUiContext Context;
				TApplication Application(Context);
				const auto Adapter = DclForm_GeneratedExample::MakeAdapter<GeneratedExample::TMainForm>();
				TCompiledFormLoadOptions Options;
				Options.RuntimeAdapter = &Adapter;
				auto Loaded = DclForm_GeneratedExample::Load(Context, Options);
				auto& Root = dynamic_cast<GeneratedExample::TMainForm&>(Loaded.GetRoot());
				Root.Visible = false;
				RealizeHost(Root, TDesktopPolicy::Hidden);
				GeneratedVisibilityRuntime(Loaded);
				CHECK(Root.MenuOpenings == 0 && Root.BoundMenuClicks == 0 && Root.LocalMenuClicks == 0 && Root.ActionExecutions == 0 &&
					!Root.GetNativePopupActive());
				Options.Mode = TConstructionMode::Design();
				auto Design = DclForm_GeneratedExample::Load(Context, Options);
				GeneratedVisibilityDesign(Design);
				CHECK(!Design.GetRoot().HandleAllocated() && !Design.GetRoot().GetMainMenu().Get()->GetHandle() && !Application.GetLastException());
			});
		return Failures ? 1 : 0;
	}

	bool LayoutOnly = false;

	void SetDesignLayoutGate()
	{
		LayoutOnly = true;
	}

	int Entry(int Argc, wchar_t** Argv)
	{
		if (Argc != 2)
			return 2;
		if (LayoutOnly)
		{
			Run("generated Design layout oracle", LayoutOracle);
			return Failures ? 1 : 0;
		}
		Run("actual generated user behavior and Design isolation",
			[&]
			{
				TGeneratedRuntimeFixture Fixture(Argv[1]);
				const auto& Catalog = Fixture.Catalog;
				const auto& Saved = Fixture.Saved;
				auto& Context = Fixture.Context;
				auto& Application = Fixture.Application;
				auto& Options = Fixture.Options;
				auto& Loaded = Fixture.Loaded;
				auto& Root = dynamic_cast<GeneratedExample::TMainForm&>(Loaded.GetRoot());
				auto Button = Root.FormFields.Field_ApplyButton;
				auto Text = Root.FormFields.Field_InputText;
				CHECK(Text && Text.Get()->GetAutoHideVerticalScroll() && !Text.Get()->GetVerticalScroll());
				auto Combo = Root.FormFields.Field_Choice;
				auto List = Root.FormFields.Field_ListChoice;
				CHECK(Button.Get() == Loaded.GetReference<TButton>(Saved.GetData().Nodes[1].Id).Get());
				CHECK(Button.Get()->Owner == &Root && Button.Get()->Parent == &Root);
				std::printf("GENERATED_ROOT_CONTROLS expected=10 observed=%zu", Root.GetControlCount());
				std::fputc(10, stdout);
				CHECK(Root.GetControlCount() == 10);
				const auto& Order = Saved.GetData().ZOrder;
				const auto RootOrder = std::find_if(Order.begin(), Order.end(),
					[&](const auto& V)
					{
						return V.Container == Saved.GetData().Root;
					});
				CHECK(RootOrder != Order.end() && RootOrder->Children.size() == 10);
				for (std::size_t I = 0; I < RootOrder->Children.size(); ++I)
					CHECK(Root.GetControl(I).GetIdentity() == Loaded.GetReference(RootOrder->Children[I]).GetIdentity());
				CHECK(Button.Get()->GetOnClick().GetReceiver().Get() == &Root &&
					Button.Get()->GetOnClick().GetSymbol() == Saved.GetData().Nodes[1].Events[0].Symbol);
				auto Actions = Root.FormFields.Field_ApplicationActions;
				auto ApplyAction = Dcl::GetFormComponent<Dcl::TAction>(*Root.FormFields.Field_ApplicationActions.Get(), "ApplyAction");
				auto Images = Root.FormFields.Field_ApplicationImages;
				CHECK(Images.Get() == Loaded.GetReference<TImageList>("0000000000000000000000000000000f").Get() && Images.Get()->GetCount() == 3 &&
					Images.Get()->GetSourceSize() == (TPixelSize{ 16, 16 }) && Actions.Get()->GetImages().GetIdentity() == Images.GetIdentity() &&
					ApplyAction.Get()->GetImageIndex() == 2);
				CHECK(Images.Get()->GetImages() == ImageFixture::Collection());
				CHECK(Actions.Get() == Root.GetActionList().Get() && ApplyAction.Get()->Owner == Actions.Get() &&
					ApplyAction.Get()->GetActionId() == 0x1000);
				CHECK(ApplyAction.Get()->GetOnExecute().GetReceiver().Get() == &Root &&
					ApplyAction.Get()->GetOnExecute().GetSymbol() == "OnActionExecute" &&
					ApplyAction.Get()->GetOnUpdate().GetSymbol() == "OnActionUpdate");
				CHECK(Root.FormFields.Field_SharedPopup &&
					Root.FormFields.Field_InputText.Get()->GetContextMenu().GetIdentity() == Root.FormFields.Field_SharedPopup.GetIdentity() &&
					Dcl::GetFormComponent<Dcl::TToolBarButton>(*Root.FormFields.Field_CommandsBar.Get(), "LocalTool")
							.Get()
							->GetDropDownMenu()
							.GetIdentity() == Root.FormFields.Field_SharedPopup.GetIdentity());
				CHECK(Dcl::GetFormComponent<Dcl::TToolBarButton>(*Root.FormFields.Field_CommandsBar.Get(), "LocalTool").Get()->GetStyle() ==
						TToolBarButtonStyle::DropDown &&
					!Root.FormFields.Field_SharedPopup.Get()->GetHandle() && Root.PopupOpenings == 0 && Root.PopupLocalClicks == 0 &&
					Root.PopupBoundClicks == 0);
				CHECK(Root.Clicks == 0 && !Root.LastSender.Get() && Root.ActionExecutions == 0 && Root.ActionUpdates == 0 &&
					!Root.GetActionList().Get()->GetAcceleratorHandle());
				{
					auto Data = Saved.GetData();
					const auto Set = [](TFormNode& Node, std::string Name, TFormValue Value)
					{
						for (auto& P : Node.Properties)
							if (P.Name == Name)
							{
								P.Value = std::move(Value);
								return;
							}
						Node.Properties.push_back({ std::move(Name), std::move(Value) });
					};
					for (auto& Node : Data.Nodes)
					{
						if (Node.Id == Data.Root)
						{
							Set(Node, "BorderStyle", std::int64_t{ 1 });
							Set(Node, "Placement", std::int64_t{ 1 });
							Set(Node, "DefaultButton", TDocumentReference{ Saved.GetData().Nodes[1].Id });
							Set(Node, "CancelButton", TDocumentReference{ Saved.GetData().Nodes[1].Id });
						}
						if (Node.Class == "TTextEdit")
						{
							Set(Node, "MaxLength", std::int64_t{ 50000 });
							Set(Node, "BackgroundColor", TColorValue{ TSystemColor::ControlFace });
						}
					}
					TFormDocument Candidate;
					Candidate.GetData() = std::move(Data);
					const auto Authored = NormalizeForm(Candidate, Catalog);
					auto Configured =
						LoadForm(Context, Authored, { .RuntimeAdapter = Options.RuntimeAdapter, .Components = GetBuiltinFormComponents() });
					auto& Typed = dynamic_cast<GeneratedExample::TMainForm&>(Configured.GetRoot());
					CHECK(Typed.GetBorderStyle() == TFormBorderStyle::Dialog && Typed.GetPlacement() == TFormPlacement::CenterOwner);
					CHECK(Typed.GetDefaultButton().GetIdentity() == Typed.FormFields.Field_ApplyButton.GetIdentity() &&
						Typed.GetCancelButton().GetIdentity() == Typed.FormFields.Field_ApplyButton.GetIdentity());
					CHECK(Typed.FormFields.Field_InputText.Get()->GetMaxLength() == 50000 &&
						Typed.FormFields.Field_InputText.Get()->GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace });
					CHECK(!Typed.HandleAllocated() && Typed.Clicks == 0 && Typed.TextChanges == 0);
					CHECK(CaptureForm(Configured).GetDocument() == Authored);
				}
				ShowHost(Root);
				TStartupRun Startup;
				Startup.Call = [&]
				{
					CHECK(Root.ActionExecutions == 0);
					const auto Updates = Root.ActionUpdates;
					Actions.Get()->Update();
					CHECK(Root.ActionUpdates == Updates + 1 && Root.LastActionSender.Get() == ApplyAction.Get());
					CHECK(Root.ComboSelections == 0 && Root.ComboEdits == 0 && Root.ListSelections == 0 &&
						Root.GetCaption() == L"DCL generated example");
					CHECK(Text && Text.Get() == Loaded.GetReference<TTextEdit>("00000000000000000000000000000003").Get());
					CHECK(Text.Get()->GetOnEditChange().GetSymbol() == "OnTextChange" && Text.Get()->GetOnAccept().GetSymbol() == "OnTextAccept" &&
						Text.Get()->GetOnCancel().GetSymbol() == "OnTextCancel");
					CHECK(Root.TextChanges == 0 && Root.TextAccepts == 0 && Root.TextCancels == 0);
					Text.Get()->SelectAll();
					NativeSendMessage(Text.Get()->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"pending draft"));
					CHECK(Root.TextChanges == 1 && Root.LastDraft == L"pending draft" && Text.Get()->GetText() == L"Type here" &&
						Root.LastTextSender.Get() == Text.Get());
					CHECK(Combo && Combo.Get() == Loaded.GetReference<TComboBox>("00000000000000000000000000000004").Get() &&
						Combo.Get()->GetOnSelectionChange().GetReceiver().Get() == &Root &&
						Combo.Get()->GetOnEditChange().GetReceiver().Get() == &Root &&
						Combo.Get()->GetOnSelectionChange().GetSymbol() == "OnComboSelection" &&
						Combo.Get()->GetOnEditChange().GetSymbol() == "OnComboEdit");
					COMBOBOXINFO Info{ sizeof(Info) };
					CHECK(GetComboBoxInfo(Combo.Get()->GetHandle(), &Info));
					Combo.Get()->SetEditSelection({ 0, 6 });
					NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"provisional"));
					CHECK(Root.ComboEdits == 1 && Root.LastComboSender.Get() == Combo.Get() && Root.LastComboDraft == L"provisional" &&
						Combo.Get()->GetCaption() == L"Second" && Combo.Get()->GetSelectedIndex() == 1 && !Combo.Get()->GetCurrentIndex());
					CHECK(List && List.Get() == Loaded.GetReference<TListBox>("00000000000000000000000000000005").Get() &&
						List.Get()->GetOnSelectionChange().GetReceiver().Get() == &Root &&
						List.Get()->GetOnSelectionChange().GetSymbol() == "OnListSelection");
					NativeSendMessage(List.Get()->GetHandle(), LB_SETCURSEL, 0, 0);
					CHECK(Root.ListSelections == 0);
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(List.Get()->GetControlId(), LBN_SELCHANGE),
						reinterpret_cast<LPARAM>(List.Get()->GetHandle()));
					CHECK(Root.ListSelections == 1 && Root.LastListSender.Get() == List.Get() && List.Get()->GetCurrentIndex() == 0 &&
						List.Get()->GetSelectedIndex() == 2 && List.Get()->GetCaption() == L"Independent list title" &&
						Root.GetCaption() == L"Applied list: 2 | Current list: 0");
					const auto Captured = CaptureForm(Loaded);
					unsigned CapturedEdits = 0;
					for (const auto& Item : Captured.GetDocument().GetData().Nodes)
						if (Item.Class == "TTextEdit")
						{
							++CapturedEdits;
							for (const auto& Property : Item.Properties)
								if (Property.Name == "Caption")
									CHECK(std::get<std::string>(Property.Value) == "Type here");
							CHECK(Item.Events.size() == 3);
						}
					for (const auto& Item : Captured.GetDocument().GetData().Nodes)
						if (Item.Class == "TComboBox")
						{
							for (const auto& Property : Item.Properties)
							{
								if (Property.Name == "Caption")
									CHECK(std::get<std::string>(Property.Value) == "Second");
								if (Property.Name == "SelectedIndex")
									CHECK(std::get<std::int64_t>(Property.Value) == 1);
							}
							CHECK(Item.Events.size() == 2);
						}
					for (const auto& Item : Captured.GetDocument().GetData().Nodes)
						if (Item.Class == "TListBox")
						{
							for (const auto& Property : Item.Properties)
							{
								if (Property.Name == "Caption")
									CHECK(std::get<std::string>(Property.Value) == "Independent list title");
								if (Property.Name == "SelectedIndices")
									CHECK(std::get<TIndexSet>(Property.Value) == TIndexSet{ 2 });
								if (Property.Name == "Items")
									CHECK(std::get<TFormStringList>(Property.Value).GetCount() == 4);
							}
							CHECK(Item.Events.size() == 1);
						}
					NativeSendMessage(Combo.Get()->GetHandle(), CB_SETCURSEL, 0, 0);
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(Combo.Get()->GetControlId(), CBN_SELCHANGE),
						reinterpret_cast<LPARAM>(Combo.Get()->GetHandle()));
					CHECK(Root.ComboSelections == 1 && Root.LastComboSender.Get() == Combo.Get() && Combo.Get()->GetCurrentIndex() == 0 &&
						Combo.Get()->GetSelectedIndex() == 1);
					CHECK(CapturedEdits == 1);
					CHECK(ReadForm(DclForm_GeneratedExample::GetSource(), Catalog) == Saved && Text.Get()->GetEditText() == L"pending draft");
					Text.Get()->RequestAccept();
					CHECK(Root.TextAccepts == 1 && Text.Get()->GetText() == L"pending draft" && Root.TextChanges == 1);
					Text.Get()->SelectAll();
					NativeSendMessage(Text.Get()->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"cancel this"));
					CHECK(Root.TextChanges == 2);
					const auto BeforeCancel = Root.TextChanges;
					Text.Get()->CancelEdit();
					CHECK(Root.TextCancels == 1 && Root.LastCancelled == L"pending draft" && Text.Get()->GetEditText() == Text.Get()->GetText() &&
						Root.TextChanges == BeforeCancel + 1);
					const auto Identity = Button.Get()->GetIdentity();
					SendMessageW(Button.Get()->GetHandle(), BM_CLICK, 0, 0);
					CHECK(Root.ActionExecutions == 1 && Root.LastActionSender.Get() == ApplyAction.Get());
					CHECK(Root.Clicks == 1 && Root.LastSender.Get() == Button.Get() &&
						Root.Caption == L"Apply clicks: 1 | Choice: First | List: First" && Combo.Get()->GetSelectedIndex() == 0 &&
						Combo.Get()->GetCaption() == L"First" && List.Get()->GetSelectedIndex() == 0 && Root.ListSelections == 1);
					CHECK(GetComboBoxInfo(Combo.Get()->GetHandle(), &Info));
					Combo.Get()->SetEditSelection({ 0, 5 });
					NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"Accepted combo"));
					CHECK(Combo.Get()->GetCaption() == L"First" && Root.GetCaption() == L"Applied choice: First");
					Root.RecreateHandle();
					CHECK(Button.Get()->GetIdentity() == Identity);
					SendMessageW(Button.Get()->GetHandle(), BM_CLICK, 0, 0);
					CHECK(Root.ActionExecutions == 2 && Root.LastActionSender.Get() == ApplyAction.Get());
					CHECK(Root.Clicks == 2 && Root.LastSender.Get() == Button.Get() && Combo.Get()->GetCaption() == L"Accepted combo" &&
						!Combo.Get()->GetSelectedIndex());
					const auto Committed = CaptureForm(Loaded);
					for (const auto& Item : Committed.GetDocument().GetData().Nodes)
						if (Item.Class == "TComboBox")
							for (const auto& Property : Item.Properties)
								if (Property.Name == "Caption")
									CHECK(std::get<std::string>(Property.Value) == "Accepted combo");
					for (const auto& Item : Committed.GetDocument().GetData().Nodes)
						if (Item.Class == "TListBox")
							for (const auto& Property : Item.Properties)
								if (Property.Name == "SelectedIndices")
									CHECK(std::get<TIndexSet>(Property.Value) == TIndexSet{ 0 });
					const auto Menu = Root.FormFields.Field_MainMenu;
					const auto ApplyMenu = Dcl::GetFormComponent<Dcl::TMenuItem>(*Root.FormFields.Field_MainMenu.Get(), "FileMenu.ApplyMenu"),
							   LocalMenu =
								   Dcl::GetFormComponent<Dcl::TMenuItem>(*Root.FormFields.Field_MainMenu.Get(), "FileMenu.ToolsMenu.LocalMenu");
					CHECK(Menu.Get() == Root.GetMainMenu().Get() && Menu.Get()->GetForm().Get() == &Root &&
						GetMenu(Root.GetHandle()) == Menu.Get()->GetHandle());
					CHECK(Menu.Get()->GetItemCount() == 2 && Menu.Get()->GetItem(0).GetItemCount() == 3 &&
						Menu.Get()->GetItem(0).GetItem(1).GetKind() == TMenuItemKind::Separator && Menu.Get()->GetItem(1).GetItemCount() == 0);
					GeneratedVisibilityRuntime(Loaded);
					CHECK(ApplyMenu.Get()->GetAction().Get() == ApplyAction.Get() && ApplyMenu.Get()->GetCaption() == L"Apply" &&
						ApplyMenu.Get()->GetLocalCaption() == L"Stored local Apply" && Root.BoundMenuClicks == 0);
					wchar_t NativeCaption[128]{};
					CHECK(GetMenuStringW(GetSubMenu(Menu.Get()->GetHandle(), 0), 0, NativeCaption, 128, MF_BYPOSITION) > 0 &&
						std::wstring_view(NativeCaption) == L"Apply\tCtrl+Shift+A");
					const auto NativeId = ApplyMenu.Get()->GetNativeCommandId();
					CHECK(NativeId >= 0x8000 && NativeId != ApplyAction.Get()->GetActionId());
					const auto Openings = Root.MenuOpenings;
					NativeSendMessage(Root.GetHandle(), WM_ENTERMENULOOP, FALSE, 0);
					NativeSendMessage(Root.GetHandle(), WM_EXITMENULOOP, FALSE, 0);
					CHECK(Root.MenuOpenings == Openings + 1 && Root.LastMenuSender.Get() == Menu.Get());
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(NativeId, 0), 0);
					CHECK(Root.Clicks == 3 && Root.ActionExecutions == 3 && Root.LastActionSender.Get() == ApplyAction.Get() &&
						Root.BoundMenuClicks == 0);
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(LocalMenu.Get()->GetNativeCommandId(), 0), 0);
					CHECK(Root.LocalMenuClicks == 1 && Root.LastMenuSender.Get() == LocalMenu.Get() && Root.GetCaption() == L"Local menu: 1" &&
						Root.ActionExecutions == 3);
					const auto Toolbar = Root.FormFields.Field_CommandsBar;
					const auto LocalTool = Dcl::GetFormComponent<Dcl::TToolBarButton>(*Root.FormFields.Field_CommandsBar.Get(), "LocalTool"),
							   BoundTool = Dcl::GetFormComponent<Dcl::TToolBarButton>(*Root.FormFields.Field_CommandsBar.Get(), "BoundTool");
					const auto BoundButton = Root.FormFields.Field_BoundButton;
					CHECK(Toolbar.Get()->GetImages().GetIdentity() == Images.GetIdentity() && Toolbar.Get()->GetItemCount() == 4 &&
						Toolbar.Get()->GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 440, 34 }));
					CHECK(BoundTool.Get()->GetLocalCaption() == L"Stored tool" && BoundTool.Get()->GetCaption() == ApplyAction.Get()->GetCaption() &&
						!BoundTool.Get()->GetLocalEnabled() && BoundTool.Get()->GetEnabled());
					CHECK(BoundButton.Get()->GetLocalCaption() == L"Stored button" &&
						BoundButton.Get()->GetCaption() == ApplyAction.Get()->GetCaption() && !BoundButton.Get()->GetLocalEnabled() &&
						BoundButton.Get()->GetEnabled());
					CHECK(BoundTool.Get()->GetOnClick().GetSymbol() == "OnBoundToolbarClick" &&
						BoundButton.Get()->GetOnClick().GetSymbol() == "OnBoundButtonClick");
					const auto Executions = Root.ActionExecutions;
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(LocalTool.Get()->GetNativeCommandId(), 0),
						reinterpret_cast<LPARAM>(Toolbar.Get()->GetHandle()));
					CHECK(Root.LocalToolbarClicks == 1 && Root.LastToolbarSender.Get() == LocalTool.Get() && Root.ActionExecutions == Executions);
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(BoundTool.Get()->GetNativeCommandId(), 0),
						reinterpret_cast<LPARAM>(Toolbar.Get()->GetHandle()));
					NativeSendMessage(BoundButton.Get()->GetHandle(), BM_CLICK, 0, 0);
					CHECK(Root.ActionExecutions == Executions + 2 && Root.BoundToolbarClicks == 0 && Root.BoundButtonClicks == 0 &&
						Root.LastActionSender.Get() == ApplyAction.Get());
					MSG Shortcut{ Root.GetHandle(), WM_KEYDOWN, 'A', 0 };
					TScopedKeyboardState Keyboard;
					auto Keys = ReadKeyboardTable();
					Keys[VK_CONTROL] = Keys[VK_SHIFT] = 0x80;
					Keyboard.Set(Keys);
					const auto Translated = TranslateAcceleratorW(Root.GetHandle(), Actions.Get()->GetAcceleratorHandle(), &Shortcut);
					Keyboard.Restore();
					CHECK(Translated && Root.ActionExecutions == Executions + 3);
					const auto LinkedCapture = CaptureForm(Loaded);
					for (const auto& N : LinkedCapture.GetDocument().GetData().Nodes)
						if (N.Class == "TToolBarButton" && N.Name == "BoundTool")
							for (const auto& P : N.Properties)
								if (P.Name == "Caption")
									CHECK(std::get<std::string>(P.Value) == "Stored tool");
					for (const auto& N : LinkedCapture.GetDocument().GetData().Nodes)
						if (N.Class == "TButton" && N.Name == "BoundButton")
							for (const auto& P : N.Properties)
								if (P.Name == "Caption")
									CHECK(std::get<std::string>(P.Value) == "Stored button");
					const auto Status = Root.FormFields.Field_ApplicationStatus;
					CHECK(Status && Status.Get() == Loaded.GetReference<TStatusBar>("0000000000000000000000000000001b").Get());
					CHECK(Status.Get()->GetOnPanelDoubleClick().GetSymbol() == "OnStatusBarPanel" &&
						Status.Get()->GetOnPanelDoubleClick().GetReceiver().Get() == &Root);
					CHECK(!Root.StatusDoubleClicks && !Root.LastStatusBarPanel && !Status.Get()->GetClickedPanel());
					const auto Panel = Dcl::Detail::PixelBoundsToRect(Status.Get()->GetPanelRect(1).value());
					NativeSendMessage(Status.Get()->GetHandle(), WM_LBUTTONDBLCLK, MK_LBUTTON,
						MAKELPARAM((Panel.left + Panel.right) / 2, (Panel.top + Panel.bottom) / 2));
					CHECK(Root.StatusDoubleClicks == 1 && Root.LastStatusBarPanel == 1 && Root.LastStatusSender.Get() == Status.Get());
					CHECK(Status.Get()->GetPanel(0).Text == L"Activated panel 1" && !Status.Get()->GetClickedPanel());
					std::array<wchar_t, 64> StatusText{};
					CHECK(NativeSendMessage(Status.Get()->GetHandle(), SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(StatusText.data())) == 17);
					CHECK(std::wstring_view(StatusText.data()) == L"Activated panel 1");
					const auto StatusCapture = CaptureForm(Loaded);
					const auto& StatusNode = [&]() -> const TFormNode&
					{
						for (const auto& N : StatusCapture.GetDocument().GetData().Nodes)
							if (N.Id == "0000000000000000000000000000001b")
								return N;
						throw std::runtime_error("Captured StatusBar fixture node is missing.");
					}();
					CHECK(StatusNode.Class == "TStatusBar");
					const auto StatusBarPanels = std::find_if(StatusNode.Properties.begin(), StatusNode.Properties.end(),
						[](const auto& P)
						{
							return P.Name == "Panels";
						});
					CHECK(StatusBarPanels != StatusNode.Properties.end() &&
						std::get<TFormStatusBarPanelCollection>(StatusBarPanels->Value).GetPanel(0).Text == "Activated panel 1");
					CHECK(ReadForm(DclForm_GeneratedExample::GetSource(), Catalog) == Saved);
					std::printf("7J_GENERATED_STATUS named_handler=1 clicked_before_handler=1 native_text=1 latest_capture=1 source_unchanged=1\n");
					Options.Mode = TConstructionMode::Design();
					auto Design = DclForm_GeneratedExample::Load(Context, Options);
					CHECK(dynamic_cast<GeneratedExample::TMainForm*>(&Design.GetRoot()) == nullptr);
					CHECK(ReadForm(DclForm_GeneratedExample::GetSource(), Catalog) == Saved);
					const auto DesignStatus = Design.GetReference<TStatusBar>("0000000000000000000000000000001b");
					CHECK(DesignStatus && DesignStatus.Get()->GetOnPanelDoubleClick().GetBindingKind() == TEventBindingKind::Empty);
					CHECK(DesignStatus.Get()->GetPanel(0).Text == L"Ready");
					const auto DesignMenu = Design.GetReference<TMainMenu>("00000000000000000000000000000008");
					const auto DesignItem = Design.GetReference<TMenuItem>("0000000000000000000000000000000a");
					CHECK(DesignMenu.Get() == Design.GetRoot().GetMainMenu().Get() && !DesignMenu.Get()->GetHandle() &&
						!DesignItem.Get()->GetNativeCommandId() && DesignMenu.Get()->GetOnOpening().GetBindingKind() == TEventBindingKind::Empty &&
						DesignItem.Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
					GeneratedVisibilityDesign(Design);
					const auto DesignActions = Design.GetReference<TActionList>("00000000000000000000000000000006");
					const auto DesignAction = Design.GetReference<TAction>("00000000000000000000000000000007");
					CHECK(Design.GetRoot().GetActionList().Get() == DesignActions.Get() && !DesignAction.Get()->GetActionId() &&
						!DesignActions.Get()->GetAcceleratorHandle() && !DesignActions.Get()->Execute(0));
					CHECK(DesignAction.Get()->GetOnExecute().GetBindingKind() == TEventBindingKind::Empty &&
						DesignAction.Get()->GetOnUpdate().GetBindingKind() == TEventBindingKind::Empty);
					const auto& Event = Design.GetReference<TButton>(Saved.GetData().Nodes[1].Id).Get()->GetOnClick();
					CHECK(Event.GetBindingKind() == TEventBindingKind::Empty && !Event.GetReceiver().Get() && Event.GetSymbol().empty());
					auto DesignText = Design.GetReference<TTextEdit>("00000000000000000000000000000003");
					for (const auto* Slot :
						{ &DesignText.Get()->GetOnEditChange(), &DesignText.Get()->GetOnAccept(), &DesignText.Get()->GetOnCancel() })
						CHECK(Slot->GetBindingKind() == TEventBindingKind::Empty && Slot->GetSymbol().empty());
					auto DesignCombo = Design.GetReference<TComboBox>("00000000000000000000000000000004");
					for (const auto* Slot : { &DesignCombo.Get()->GetOnEditChange(), &DesignCombo.Get()->GetOnSelectionChange() })
						CHECK(Slot->GetBindingKind() == TEventBindingKind::Empty && Slot->GetSymbol().empty());
					Design.GetRoot().Visible = false;
					Design.GetRoot().Realize();
					COMBOBOXINFO DesignInfo{ sizeof(DesignInfo) };
					CHECK(GetComboBoxInfo(DesignCombo.Get()->GetHandle(), &DesignInfo));
					NativeSendMessage(DesignInfo.hwndItem, WM_CHAR, L'x', 0);
					NativeSendMessage(DesignInfo.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"forbidden"));
					NativeSendMessage(DesignInfo.hwndItem, WM_IME_STARTCOMPOSITION, 0, 0);
					NativeSendMessage(DesignInfo.hwndItem, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(DesignInfo.hwndItem), MAKELPARAM(-1, -1));
					NativeSendMessage(DesignCombo.Get()->GetHandle(), CB_SHOWDROPDOWN, TRUE, 0);
					CHECK(DesignCombo.Get()->GetEditText() == L"Second" && DesignCombo.Get()->GetEditStatus() == TTextEditStatus::Ready &&
						!DesignCombo.Get()->GetDroppedDown());
					auto DesignList = Design.GetReference<TListBox>("00000000000000000000000000000005");
					CHECK(DesignList.Get()->GetOnSelectionChange().GetBindingKind() == TEventBindingKind::Empty &&
						!(GetWindowLongPtrW(DesignList.Get()->GetHandle(), GWL_STYLE) & WS_TABSTOP));
					unsigned ForbiddenCalls = 0;
					DesignList.Get()->GetOnSelectionChange().BindRuntime(Design.GetRoot(),
						[&](TComponent&)
						{
							++ForbiddenCalls;
						});
					const auto ListWindow = DesignList.Get()->GetHandle();
					for (const UINT M : { LB_SETCURSEL, LB_SETSEL, LB_SELITEMRANGE, LB_SELITEMRANGEEX, LB_SETCARETINDEX, LB_SETANCHORINDEX })
						NativeSendMessage(ListWindow, M, 0, 0);
					NativeSendMessage(ListWindow, LB_SELECTSTRING, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(L"First"));
					for (const UINT M : { WM_KEYDOWN, WM_CHAR, WM_IME_STARTCOMPOSITION, WM_IME_ENDCOMPOSITION })
						NativeSendMessage(ListWindow, M, VK_DOWN, 0);
					NativeSendMessage(ListWindow, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(ListWindow), MAKELPARAM(-1, -1));
					for (const UINT Code : { LBN_SELCHANGE, LBN_SELCANCEL, LBN_ERRSPACE })
						NativeSendMessage(Design.GetRoot().GetHandle(), WM_COMMAND, MAKEWPARAM(DesignList.Get()->GetControlId(), Code),
							reinterpret_cast<LPARAM>(ListWindow));
					CHECK(DesignList.Get()->GetSelectedIndex() == 2 && DesignList.Get()->GetCurrentIndex() == 2 &&
						NativeSendMessage(ListWindow, LB_GETCURSEL, 0, 0) == 2 && ForbiddenCalls == 0);
					DesignList.Get()->SetSelectedIndex(0);
					CHECK(DesignList.Get()->GetCurrentIndex() == 0 && NativeSendMessage(ListWindow, LB_GETCURSEL, 0, 0) == 0 && ForbiddenCalls == 0);
					Root.Close();
				};
				CHECK(SetWindowSubclass(Root.GetHandle(), TStartupRun::Procedure, 0xDCF, reinterpret_cast<DWORD_PTR>(&Startup)));
				CHECK(PostMessageW(Root.GetHandle(), WM_APP + 0xDCF, 0, 0));
				CHECK(Application.Run(Root) == 0 && Startup.Entered && !Root.HandleAllocated() && !Application.GetLastException());
				const auto Sender = Root.LastSender;
				Loaded = {};
				CHECK(!Button.Get() && !Text.Get() && !Combo.Get() && !List.Get() && !Sender.Get());
			});
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::GeneratedRuntime
