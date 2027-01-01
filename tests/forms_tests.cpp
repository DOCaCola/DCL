#include "CalendarDates.hpp"
#include "Directory.hpp"
#include "CommandHost.hpp"
#include "native_menu_input.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include "Unused.hpp"
#include "ManyImages.hpp"
#include "LargePicture.hpp"
#include "painted_memory_dc.hpp"
#include "PageFrame.hpp"
#include <dcl/windows_scrolling.hpp>
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "private_desktop.hpp"
#include "NestedFrames.hpp"
#include "native_range_document.hpp"
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_button_groups.hpp>
#include <dcl/windows_bars.hpp>
#include "toolbar_document.hpp"
#include "status_bar_document.hpp"
#include "../src/platform/windows/accessibility_native.hpp"
#include <wrl/client.h>
#include "popup_document.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_menus.hpp>
#include "desktop_policy.hpp"
#include "test_support.hpp"
#include "native_callback.hpp"
#include "../src/persistence/value_conversion.hpp"
#include <tuple>
#include "typed_event_document.hpp"
#include "text_edit_document.hpp"
#include "action_list_document.hpp"
#include "image_list_document.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include "../src/platform/windows/image_test_access.hpp"
#include <dcl/forms.hpp>
#include <dcl/compiled_forms.hpp>
#include "../src/forms/form_candidate.hpp"
#include <dcl/windows_design.hpp>
#include "main_menu_document.hpp"
#include <dcl/designer_fragments.hpp>

#include <array>
#include <cstdlib>
#include <fstream>
#include <sstream>

Dcl::TLoadedForm LoadShared(Dcl::TUiContext&, bool);

namespace DclTests::Forms
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;
		constexpr char RootId[] = "00000000000000000000000000000001";
		constexpr char PanelId[] = "00000000000000000000000000000002";
		constexpr char ButtonId[] = "00000000000000000000000000000003";
		constexpr char StatusId[] = "00000000000000000000000000000004";

		class TFixtureBuilder final : public TCompiledFormBuilder
		{
		public:
			static TLoadedForm Construct(TUiContext& Ui, const TCompiledFormLoadOptions& Options)
			{
				static constexpr TCompiledFormNode Nodes[]{ { RootId, "MainForm", -1, -1, -1, -1, -1, -1, -1 },
					{ PanelId, "ToolsPanel", 0, 0, 2, 0, -1, -1, -1 }, { ButtonId, "ApplyButton", 1, 0, 1, 1, -1, -1, -1 },
					{ StatusId, "Status", 0, 0, 0, 2, -1, -1, -1 } };
				static constexpr TCompiledFormProperty Values[]{ { 2, "Caption", TCompiledLiteralKind::Wide, { .Wide = L"Apply" }, 5 } };
				return TFixtureBuilder{}.Load(Ui, { Nodes, Values, {}, {} }, Options);
			}

			void Inspect(TCompiledFormInspection& Inspection, int Node, TComponent& Object) const override
			{
				if (Node == 2)
				{
					auto& Button = static_cast<TButton&>(Object);
					Inspection.Event("OnClick", Button.GetOnClick());
					if (Inspection.GetPhase() == TCompiledFormInspection::TPhase::Verify)
						Inspection.Text("Caption", Button.GetLocalCaption(), L"");
				}
			}

			void Build(TCompiledFormConstruction& Builder) const override
			{
				Builder.CreateRoot<TForm>();
				Builder.Create<TPanel>();
				Builder.Adopt(1);
				auto& Button = Builder.Create<TButton>();
				Builder.Adopt(2);
				Builder.Create<TLabel>();
				Builder.Adopt(3);
				Button.SetCaption(L"Apply");
				Builder.AttachParents();
			}
		};

		std::string Fixture(const char* Name)
		{
			std::ifstream Input(std::string(DCL_FIXTURES) + "/" + Name, std::ios::binary);
			if (!Input)
			{
				throw std::runtime_error("fixture unavailable");
			}
			std::ostringstream Text;
			Text << Input.rdbuf();
			return Text.str();
		}

		TFormDocument Source(bool Events = true)
		{
			const std::array<const TClassDescriptor*, 16> Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(),
				&TButton::StaticClass(), &TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(),
				&TActionList::StaticClass(), &TAction::StaticClass(), &TMainMenu::StaticClass(), &TContextMenu::StaticClass(),
				&TMenuItem::StaticClass(), &TImageList::StaticClass(), &TToolBar::StaticClass(), &TToolBarButton::StaticClass() };
			auto Document = ReadForm(Fixture("ownership-parent.dclForm"), TFormClassCatalog(Types));
			if (!Events)
			{
				Document.GetData().Nodes[2].Events.clear();
			}
			return Document;
		}

		struct TTrace
		{
			unsigned Constructed = 0, Destroyed = 0, Calls = 0, Suppressed = 0;
		};

		TTrace* ActiveTrace = nullptr;

		class TBehavior : public TForm
		{
		public:
			explicit TBehavior(TConstructionKey Key)
				: TForm(Key)
				, Trace_(ActiveTrace)
			{
				if (Trace_)
				{
					++Trace_->Constructed;
				}
				CHECK(IsLoading() && GetMode() == TCreationMode::Runtime && !HandleAllocated());
			}

			TComponentRef<TLabel> Status;

			void Apply(TComponent& Sender)
			{
				CHECK(&Sender == Button.Get());
				++Clicks;
				if (Trace_)
				{
					++Trace_->Calls;
				}
				Status.Get()->Caption = L"Button clicks: " + std::to_wstring(Clicks);
			}

			TComponentRef<TButton> Button;
			unsigned Clicks = 0;

		protected:
			~TBehavior() noexcept override
			{
				CHECK(!HandleAllocated());
				if (Trace_)
				{
					++Trace_->Destroyed;
					if (IsLoading())
					{
						++Trace_->Suppressed;
					}
				}
			}

		private:
			TTrace* Trace_;
		};

		void Register(TBehavior& Root, THandlerTable<TBehavior>& Table)
		{
			CHECK(Root.IsLoading() && !Root.IsApplicationReady());
			Table.Register<&TBehavior::Apply>("OnApply");
		}

		void Fields(TBehavior& Root, const TFormLookup& Lookup)
		{
			CHECK(Root.IsLoading() && !Root.HandleAllocated());
			Root.Status = Lookup.GetReference<TLabel>(StatusId);
			Root.Button = Lookup.GetReference<TButton>(ButtonId);
			Root.Button.Get()->GetOnClick().Invoke();
			CHECK(Root.Clicks == 0);
		}

		struct TNativeCreationOrder
		{
			TForm& Root;
			HHOOK Hook = nullptr;
			unsigned Count = 0;
			std::array<std::array<wchar_t, 64>, 2> Captions{};
			inline static TNativeCreationOrder* Current = nullptr;

			explicit TNativeCreationOrder(TForm& Value)
				: Root(Value)
			{
				CHECK(!Current);
				Current = this;
				Hook = SetWindowsHookExW(WH_CALLWNDPROCRET, Created, nullptr, GetCurrentThreadId());
				CHECK(Hook);
			}

			~TNativeCreationOrder()
			{
				if (Hook)
					CHECK(UnhookWindowsHookEx(Hook));
				Current = nullptr;
			}

			static LRESULT CALLBACK Created(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0 && Current)
				{
					const auto& M = *reinterpret_cast<CWPRETSTRUCT*>(L);
					wchar_t Class[32]{};
					if (M.message == WM_CREATE && GetParent(M.hwnd) == Current->Root.GetHandle() && GetClassNameW(M.hwnd, Class, 32) &&
						std::wstring_view(Class) == L"Button")
					{
						if (Current->Count < Current->Captions.size())
							GetWindowTextW(M.hwnd, Current->Captions[Current->Count].data(), 64);
						++Current->Count;
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}
		};

		void AuthoredFormConfiguration()
		{
			TUiContext Context;
			TApplication App(Context);
			const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
				&TLabel::StaticClass() };
			const TFormClassCatalog Catalog(Types);
			for (const bool Design : { false, true })
			{
				auto Document = Source(Design);
				auto& Data = Document.GetData();
				for (auto& P : Data.Nodes[0].Properties)
				{
					if (P.Name == "BorderStyle" || P.Name == "Placement")
						P.Value = std::int64_t{ 1 };
					if (P.Name == "DefaultButton" || P.Name == "CancelButton" || P.Name == "ActiveControl")
						P.Value = TDocumentReference(ButtonId);
				}
				for (auto& P : Data.Nodes[0].Properties)
				{
					if (P.Name == "FormStyle")
						P.Value = std::int64_t{ 3 };
					else if (P.Name == "BorderIcons")
						P.Value = std::int64_t{ 9 };
					else if (P.Name == "TileMode" || P.Name == "WindowState")
						P.Value = std::int64_t{ 1 };
					else if (P.Name == "AlphaBlend" || P.Name == "TransparentColor")
						P.Value = true;
					else if (P.Name == "ShowInTaskbar")
						P.Value = false;
					else if (P.Name == "AlphaBlendValue")
						P.Value = std::int64_t{ 180 };
				}
				Data.Nodes[2].Parent = TDocumentReference(PanelId);
				auto& Siblings = Data.ZOrder[0].Children;
				Siblings.erase(std::remove(Siblings.begin(), Siblings.end(), ButtonId), Siblings.end());
				Data.ZOrder[1].Children.emplace_back(ButtonId);
				const auto Bytes = WriteForm(Document, Catalog);
				TFormLoadOptions Options;
				Options.Components = Dcl::GetBuiltinFormComponents();
				Options.Mode = Design ? TConstructionMode::Design() : TConstructionMode::Runtime();
				auto Loaded = LoadForm(Context, ReadForm(Bytes, Catalog), Options);
				auto& Root = Loaded.GetRoot();
				CHECK(Root.FormStyle == TFormStyle::StayOnTop && Root.BorderIcons == (TBorderIcons::SystemMenu | TBorderIcons::Help) &&
					Root.TileMode == TTileMode::Vertical && Root.WindowState == TWindowState::Minimized && Root.AlphaBlend && Root.TransparentColor &&
					!Root.ShowInTaskbar && Root.AlphaBlendValue == 180);
				auto Button = Loaded.GetReference<TButton>(ButtonId);
				CHECK(Root.GetActiveControl().Get() == Button.Get() && Root.GetConfiguredActiveControl().Get() == Button.Get());
				CHECK(Root.GetBorderStyle() == TFormBorderStyle::Dialog && Root.GetPlacement() == TFormPlacement::CenterOwner &&
					Root.GetDefaultButton().Get() == Button.Get() && Root.GetCancelButton().Get() == Button.Get() &&
					Button.Get()->GetParent() == Loaded.GetReference<TPanel>(PanelId).Get() && !Root.HandleAllocated() &&
					!Root.GetWindowOwnerReference() && !Root.GetUseOwnerCommands());
				auto Bad = Document;
				for (auto& P : Bad.GetData().Nodes[0].Properties)
					if (P.Name == "DefaultButton")
						P.Value = TDocumentReference(PanelId);
				CHECK(Throws<TFormError>(
					[&]
					{
						NormalizeForm(Bad, Catalog);
					}));
				Bad = Document;
				for (auto& P : Bad.GetData().Nodes[0].Properties)
					if (P.Name == "ActiveControl")
						P.Value = TDocumentReference(PanelId);
				CHECK(Throws<TFormError>(
					[&]
					{
						NormalizeForm(Bad, Catalog);
					}));
				if (Design)
				{
					CHECK(Button.Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty &&
						Loaded.GetSource().GetData().Nodes[2].Events.size() == 1);
					auto Host = MakeComponent<TForm>(TConstructionContext(Context));
					Host->Visible = false;
					auto& Canvas = Host->Create<TDesignSurface>();
					Canvas.Parent = Host.get();
					Canvas.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 500, 350 });
					Host->Realize();
					Canvas.Attach(Root);
					const auto Window = Root.GetHandle();
					Root.SetBorderStyle(TFormBorderStyle::ToolWindow);
					Root.SetPlacement(TFormPlacement::Manual);
					Root.SetDefaultButton({});
					Root.SetDefaultButton(Button);
					CHECK(Root.GetHandle() == Window && !(GetWindowLongPtrW(Window, GWL_STYLE) & WS_THICKFRAME) &&
						Root.GetBorderStyle() == TFormBorderStyle::ToolWindow && Root.GetDefaultButton().Get() == Button.Get() &&
						!Button.Get()->IsApplicationReady());
					auto Again = LoadForm(Context, ReadForm(WriteForm(Loaded.GetSource(), Catalog), Catalog), Options);
					CHECK(Again.GetRoot().GetPlacement() == TFormPlacement::CenterOwner &&
						Again.GetRoot().GetDefaultButton().Get() == Again.GetReference<TButton>(ButtonId).Get());
					Canvas.Detach();
				}
				else
				{
					CHECK(CaptureForm(Loaded).GetDocument() == Loaded.GetSource());
					const std::array Patches{ TPropertyAssignment{ "BorderStyle", std::int64_t{ 2 } },
						TPropertyAssignment{ "Placement", std::int64_t{ 0 } }, TPropertyAssignment{ "ActiveControl", TComponentRef<TComponent>{} },
						TPropertyAssignment{ "DefaultButton", TComponentRef<TComponent>{} },
						TPropertyAssignment{ "CancelButton", TComponentRef<TComponent>{} } };
					for (const auto& Patch : Patches)
					{
						const auto* Property = Root.StaticClass().FindProperty(Patch.Name);
						const auto Before = Property->Get(Root);

						{
							auto Write = Root.StaticClass().PrepareEdit(Root, std::span(&Patch, 1));
							Write.Apply();
							CHECK(Write.WasPublished());
						}
						Property->Set(Root, Before);
						CHECK(CaptureForm(Loaded).GetDocument() == Loaded.GetSource());
					}
					Root.Visible = false;
					CHECK(Throws<std::logic_error>(
							  [&]
							  {
								  Root.Realize();
							  }) &&
						!Root.HandleAllocated());
					auto Owner = MakeComponent<TForm>(TConstructionContext(Context));
					Owner->Visible = false;
					Owner->Realize();
					Root.SetWindowOwner(TComponentRef<TForm>(*Owner));
					unsigned Calls = 0;
					Button.Get()->GetOnClick().BindRuntime(Root,
						[&](TComponent&)
						{
							++Calls;
						});
					auto PendingConfiguration =
						Root.StaticClass().PrepareEdit(Root, std::array{ TPropertyAssignment{ "Placement", std::int64_t{ 0 } } });
					Root.Realize();
					CHECK(!PendingConfiguration.IsCurrent() &&
						Throws<std::logic_error>(
							[&]
							{
								PendingConfiguration.Apply();
							}) &&
						!PendingConfiguration.WasPublished() && Root.GetPlacement() == TFormPlacement::CenterOwner);
					CHECK(!IsWindowVisible(Root.GetHandle()) && !IsWindowVisible(Owner->GetHandle()) &&
						GetWindow(Root.GetHandle(), GW_OWNER) == Owner->GetHandle() &&
						(GetWindowLongPtrW(Button.Get()->GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_DEFPUSHBUTTON &&
						HIWORD(NativeSendMessage(Root.GetHandle(), DM_GETDEFID, 0, 0)) == DC_HASDEFID);
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, IDOK, 0);
					NativeSendMessage(Root.GetHandle(), WM_COMMAND, IDCANCEL, 0);
					const auto Window = Root.GetHandle();
					Root.SetBorderStyle(TFormBorderStyle::Window);
					CHECK(Calls == 2 && Root.GetHandle() == Window && Root.GetBorderStyle() == TFormBorderStyle::Window);
					Root.ReleaseHandle();
					auto& Foreign = Owner->Create<TButton>();
					Foreign.Parent = Owner.get();
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							Root.SetDefaultButton(TComponentRef<TButton>(Foreign));
						}));
					Root.SetWindowOwner({});
				}
				CHECK(!App.GetLastException());
			}
		}

		void RuntimeAndDesign()
		{
			AuthoredFormConfiguration();
			TUiContext Context;
			const auto TextSource = TextEditFixture::Document({ { "Caption", std::string("one\r\ntwo") }, { "Multiline", true },
				{ "VerticalScroll", true }, { "ReadOnly", true }, { "Border", false }, { "AutoHideVerticalScroll", true },
				{ "MaxLength", std::int64_t{ 50000 } }, { "BackgroundColor", TColorValue{ TSystemColor::ControlFace } } });
			auto TextLoaded = LoadForm(Context, TextSource);
			auto Text = TextLoaded.GetReference<TTextEdit>(TextEditFixture::Edit);
			CHECK(GetFormComponent<TControl>(TextLoaded.GetRoot(), "TextEdit1").Get() == Text.Get());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					GetFormComponent<TButton>(TextLoaded.GetRoot(), "TextEdit1");
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TextLoaded.GetReference<TBehavior>(TextEditFixture::Root);
				}));
			CHECK(Text && Text.Get()->Owner == &TextLoaded.GetRoot() && Text.Get()->Parent == &TextLoaded.GetRoot() &&
				Text.Get()->GetText() == L"one\r\ntwo" && Text.Get()->GetEditText() == Text.Get()->GetText() && Text.Get()->GetMultiline() &&
				Text.Get()->GetVerticalScroll() && Text.Get()->GetReadOnly() && !Text.Get()->GetBorder() && Text.Get()->GetAutoHideVerticalScroll() &&
				!Text.Get()->HandleAllocated() && Text.Get()->GetMaxLength() == 50000 &&
				Text.Get()->GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace });
			TFormLoadOptions TextDesign;
			TextDesign.Components = Dcl::GetBuiltinFormComponents();
			TextDesign.Mode = TConstructionMode::Design();
			auto SymbolSource = TextSource;
			SymbolSource.GetData().Nodes[1].Events = { { "OnEditChange", "Change" }, { "OnAccept", "Accept" }, { "OnCancel", "Cancel" } };
			auto TextPreview = LoadForm(Context, SymbolSource, TextDesign);
			auto DesignEdit = TextPreview.GetReference<TTextEdit>(TextEditFixture::Edit);
			const std::array TextTypes{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
				&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(), &TActionList::StaticClass(),
				&TAction::StaticClass(), &TMainMenu::StaticClass(), &TContextMenu::StaticClass(), &TMenuItem::StaticClass(),
				&TImageList::StaticClass(), &TToolBar::StaticClass(), &TToolBarButton::StaticClass() };
			CHECK(TextPreview.GetSource() == NormalizeForm(SymbolSource, TFormClassCatalog(TextTypes)) && !DesignEdit.Get()->HandleAllocated() &&
				DesignEdit.Get()->GetMaxLength() == 50000 && DesignEdit.Get()->GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace });
			auto CapturedText = CaptureForm(TextLoaded.GetRoot());
			CHECK(CapturedText.GetReference<TControl>(TextEditFixture::Edit).Get() == Text.Get());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					CapturedText.GetReference<TButton>(TextEditFixture::Edit);
				}));
			auto CapturedReload = LoadForm(Context, CapturedText.GetDocument());
			auto ReloadedText = CapturedReload.GetReference<TTextEdit>(TextEditFixture::Edit);
			CHECK(ReloadedText.Get()->GetAutoHideVerticalScroll() && ReloadedText.Get()->GetMaxLength() == 50000 &&
				ReloadedText.Get()->GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace });
			for (auto* Event : { &DesignEdit.Get()->GetOnEditChange(), &DesignEdit.Get()->GetOnAccept(), &DesignEdit.Get()->GetOnCancel() })
				CHECK(Event->GetBindingKind() == TEventBindingKind::Empty);
			TextLoaded = {};
			CHECK(!Text);
			TTrace Trace;
			ActiveTrace = &Trace;
			const TTypedFormRuntimeAdapter<TBehavior> Adapter(&Register, &Fields);
			TFormLoadOptions Options;
			Options.Components = Dcl::GetBuiltinFormComponents();
			Options.RuntimeAdapter = &Adapter;
			auto Loaded = LoadForm(Context, Source(), Options);
			ActiveTrace = nullptr;
			CHECK(Loaded && !Loaded.GetRoot().IsLoading() && Loaded.GetRoot().IsApplicationReady());
			auto& Root = dynamic_cast<TBehavior&>(Loaded.GetRoot());
			CHECK(Loaded.GetReference<TBehavior>(RootId).Get() == &Root && Loaded.GetReference<TForm>(RootId).Get() == &Root);
			auto& Button = *Loaded.GetReference<TButton>(ButtonId).Get();
			auto& Panel = *Loaded.GetReference<TPanel>(PanelId).Get();
			CHECK(Button.Owner == &Panel && Button.Parent == &Root);
			CHECK(&Root.GetControl(0) == Root.Status.Get() && &Root.GetControl(1) == &Button && &Root.GetControl(2) == &Panel);
			CHECK(Panel.GetControlCount() == 0 && !Button.HandleAllocated() && !Panel.HandleAllocated());
			CHECK(Button.GetOnClick().GetSymbol() == "OnApply" && Button.GetOnClick().GetReceiver().Get() == &Root);
			CHECK(Trace.Calls == 0);
			const auto Identity = Button.GetIdentity();
			auto Moved = std::move(Loaded);
			CHECK(!Loaded && Moved.GetReference<TButton>(ButtonId).Get() == &Button);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Loaded.GetRoot();
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Moved.GetReference("Missing");
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Moved.GetReference<TLabel>(ButtonId);
				}));
			ShowHost(Root);
			SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Trace.Calls == 1 && Root.Status.Get()->Caption == L"Button clicks: 1");
			CHECK(GetWindow(Root.GetHandle(), GW_CHILD) == Panel.GetHandle());
			const auto FirstOwner = Root.GetComponent(0).GetIdentity();
			const auto SecondOwner = Root.GetComponent(1).GetIdentity();
			auto& Other = Root.Create<TButton>();
			Other.Parent = &Root;
			Other.Caption = L"Traversal second";
			Other.SetGeometry(Dcl::TChildGeometry{ { 220, 70 }, 100, 28 });
			Other.Realize();
			CHECK(GetNextDlgTabItem(Root.GetHandle(), nullptr, FALSE) == Other.GetHandle());
			const std::array<TComponentRef<TControl>, 4> Reordered{ TComponentRef<TControl>(Other), TComponentRef<TControl>(*Root.Status.Get()),
				TComponentRef<TControl>(Button), TComponentRef<TControl>(Panel) };
			Root.ReorderControls(Reordered);
			CHECK(GetNextDlgTabItem(Root.GetHandle(), nullptr, FALSE) == Button.GetHandle());
			CHECK(GetWindow(Other.GetHandle(), GW_HWNDPREV) == Root.Status.Get()->GetHandle());
			CHECK(Root.GetComponent(0).GetIdentity() == FirstOwner && Root.GetComponent(1).GetIdentity() == SecondOwner && Button.Owner == &Panel);
			{
				TNativeCreationOrder NativeOrder(Root);
				Root.RecreateHandle();
				CHECK(NativeOrder.Count == 2 && std::wstring_view(NativeOrder.Captions[0].data()) == Button.GetCaption() &&
					std::wstring_view(NativeOrder.Captions[1].data()) == Other.GetCaption());
			}
			CHECK(GetNextDlgTabItem(Root.GetHandle(), nullptr, FALSE) == Button.GetHandle() && GetTopWindow(Root.GetHandle()) == Panel.GetHandle());
			Root.Erase(Other);
			Root.RecreateHandle();
			CHECK(Moved.GetReference<TButton>(ButtonId).Get()->GetIdentity() == Identity);
			SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Trace.Calls == 2);
			const auto Snapshot = Moved.GetSource();
			unsigned Captions = 0;
			for (const auto& Property : Snapshot.GetData().Nodes[3].Properties)
				if (Property.Name == "Caption")
				{
					++Captions;
					CHECK(std::get<std::string>(Property.Value) == "Ready");
				}
			CHECK(Captions == 1);
			TApplication Application(Context);
			CHECK(PostMessageW(Root.GetHandle(), WM_CLOSE, 0, 0));
			CHECK(Application.Run(Root) == 0 && !Root.HandleAllocated());
			const auto WeakButton = Moved.GetReference<TButton>(ButtonId);
			Panel.Erase(Button);
			CHECK(!WeakButton);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Moved.GetReference(ButtonId);
				}));
			Moved = TLoadedForm{};
			CHECK(Trace.Destroyed == 1);
			auto Builtin = LoadForm(Context, Source(false));
			CHECK(typeid(Builtin.GetRoot()) == typeid(TForm));
			TFormLoadOptions Design;
			Design.Components = Dcl::GetBuiltinFormComponents();
			Design.Mode = TConstructionMode::Design();
			Design.RuntimeAdapter = &Adapter;
			auto PreviewSource = Source();
			PreviewSource.GetData().Nodes[2].Events[0].Symbol = "UncompiledSymbol";
			auto Preview = LoadForm(Context, PreviewSource, Design);
			CHECK(typeid(Preview.GetRoot()) == typeid(TForm) && !Preview.GetRoot().IsApplicationReady());
			CHECK(Preview.GetSource().GetData().Nodes[2].Events[0].Symbol == "UncompiledSymbol");
			auto& PreviewButton = *Preview.GetReference<TButton>(ButtonId).Get();
			CHECK(PreviewButton.GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
			ShowHost(Preview.GetRoot());
			PreviewButton.GetOnClick().Invoke();
			SendMessageW(PreviewButton.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Trace.Calls == 2 && Trace.Constructed == 1);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Application.Run(Preview.GetRoot());
				}));
			Preview.GetRoot().Close();
		}

		template<class F>
		void LoadFailure(F&& Operation, TFormLoadPhase Phase, std::string_view Path = {})
		{
			try
			{
				Operation();
				CHECK(false);
			}
			catch (const TFormLoadError& Error)
			{
				CHECK(Error.GetDiagnostic().Phase == Phase);
				CHECK(Error.GetDiagnostic().Cause != nullptr);
				if (!Path.empty())
				{
					CHECK(Error.GetDiagnostic().Path == Path);
				}
			}
		}

		class TManualAdapter : public TFormRuntimeAdapter
		{
		public:
			std::function<TComponentPtr<TForm>(const TConstructionContext&)> Factory;
			std::function<std::unique_ptr<TFormHandlerResolver>(TForm&)> Handlers;
			std::function<void(TForm&, const TFormLookup&)> Fields;
			mutable unsigned Factories = 0, Resolvers = 0, Binders = 0;

			TComponentPtr<TComponent> CreateRoot(const TConstructionContext& Context) const override
			{
				++Factories;
				return Factory ? Factory(Context) : MakeComponent<TForm>(Context);
			}

			std::unique_ptr<TFormHandlerResolver> CreateHandlers(TComponent& Root) const override
			{
				++Resolvers;
				auto& Form = dynamic_cast<TForm&>(Root);
				return Handlers ? Handlers(Form) : std::make_unique<TTypedFormHandlerResolver<TForm>>(Form);
			}

			void BindFields(TComponent& Root, const TFormLookup& Lookup) const override
			{
				++Binders;
				if (Fields)
				{
					Fields(dynamic_cast<TForm&>(Root), Lookup);
				}
			}
		};

		class TComposed : public TBehavior
		{
		public:
			explicit TComposed(TConstructionKey Key)
				: TBehavior(Key)
			{
				auto& Child = Create<TButton>();
				Child.Parent = this;
				Child.GetOnClick().BindRuntime(*this, [](TComponent&) {});
			}
		};

		class TWrongClass : public TBehavior
		{
		public:
			explicit TWrongClass(TConstructionKey Key)
				: TBehavior(Key)
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return TPanel::StaticIdentity();
			}
		};

		class TThrowConstructor : public TBehavior
		{
		public:
			explicit TThrowConstructor(TConstructionKey Key)
				: TBehavior(Key)
			{
				auto& Child = Create<TButton>();
				Child.Parent = this;
				Child.GetOnClick().BindRuntime(*this,
					[](TComponent&)
					{
						CHECK(false);
					});
				Child.GetOnClick().Invoke();
				throw std::runtime_error("constructor failure");
			}
		};

		class TThrowValues : public TBehavior
		{
		public:
			explicit TThrowValues(TConstructionKey Key)
				: TBehavior(Key)
			{
			}

		protected:
			void ApplyCaption(const std::wstring&) override
			{
				throw std::runtime_error("value failure");
			}
		};

		class TThrowParent : public TBehavior
		{
		public:
			explicit TThrowParent(TConstructionKey Key)
				: TBehavior(Key)
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				if (GetControlCount() && !std::exchange(Failed_, true))
				{
					throw std::runtime_error("Parent fixup failure");
				}
				return TForm::StaticIdentity();
			}

		private:
			mutable bool Failed_ = false;
		};

		class TCleanupMutation : public TComponent
		{
		public:
			TCleanupMutation(TConstructionKey Key, TForm& Root)
				: TComponent(Key)
				, Root_(Root)
			{
			}

		protected:
			~TCleanupMutation() noexcept override
			{
				Root_.SetVisible(false);
			}

		private:
			TForm& Root_;
		};

		class TDescriptorCleanup : public TForm
		{
		public:
			explicit TDescriptorCleanup(TConstructionKey Key)
				: TForm(Key)
			{
			}

			bool Armed = false;

			const TClassIdentity& GetClassIdentity() const override
			{
				if (Armed && !Queued_)
				{
					Queued_ = true;
					auto Temporary = MakeComponent<TCleanupMutation>(GetConstructionContext(), const_cast<TDescriptorCleanup&>(*this));
				}
				return TForm::StaticIdentity();
			}

		private:
			mutable bool Queued_ = false;
		};

		class TCleanupResolver : public TFormHandlerResolver
		{
		public:
			explicit TCleanupResolver(TForm& Root)
				: Root_(Root)
			{
			}

			~TCleanupResolver() noexcept override
			{
				Root_.SetVisible(false);
			}

			TComponentRef<TComponent> GetReceiver() const override
			{
				return TComponentRef<TComponent>(Root_);
			}

			void Bind(TEventBase&, std::string_view) const override
			{
			}

		private:
			TForm& Root_;
		};

		void FailuresAndMutation()
		{
			TUiContext Context, OtherContext;
			auto Existing = MakeComponent<TForm>(TConstructionContext(Context));
			auto& ExistingButton = Existing->Create<TButton>();
			ExistingButton.Parent = Existing.get();
			unsigned ExistingCalls = 0;
			ExistingButton.GetOnClick().BindRuntime(*Existing,
				[&](TComponent&)
				{
					++ExistingCalls;
				});
			ShowHost(*Existing);
			const auto OldHandle = ExistingButton.GetHandle();
			auto Document = Source(false);
			const auto Original = Document;
			TManualAdapter Adapter;
			TFormLoadOptions Options;
			Options.Components = Dcl::GetBuiltinFormComponents();
			Options.RuntimeAdapter = &Adapter;
			Adapter.Factory = [&](const TConstructionContext&)
			{
				return MakeComponent<TForm>(TConstructionContext(OtherContext));
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Construction);
			Adapter.Factory = [&](const TConstructionContext& C)
			{
				return MakeComponent<TForm>(TConstructionContext(C.GetUiContext(), TConstructionMode::Design()));
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Construction);
			Adapter.Factory = [&](const TConstructionContext& C)
			{
				TLoadCoordinator Other(C.GetUiContext());
				return MakeComponent<TForm>(Other.GetConstructionContext());
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Construction);
			Adapter.Factory = [](const TConstructionContext&)
			{
				return TComponentPtr<TForm>{};
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Construction);
			TTrace Trace;
			ActiveTrace = &Trace;
			Adapter.Factory = [](const auto& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TWrongClass>(C);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Construction);
			Adapter.Factory = [](const auto& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TComposed>(C);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Composition);
			Adapter.Factory = [](const auto& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TThrowConstructor>(C);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Construction);
			Adapter.Factory = [](const auto& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TThrowValues>(C);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Values, "/root/properties");
			Adapter.Factory = [](const auto& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TThrowParent>(C);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Parent);
			CHECK(Trace.Constructed == Trace.Destroyed && Trace.Destroyed == Trace.Suppressed);
			ActiveTrace = nullptr;
			Adapter.Factory = {};
			Adapter.Handlers = [&](TForm&)
			{
				return std::make_unique<TTypedFormHandlerResolver<TForm>>(*Existing);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Binding);
			Adapter.Handlers = [](TForm&) -> std::unique_ptr<TFormHandlerResolver>
			{
				throw std::runtime_error("registration failure");
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Binding);
			Adapter.Handlers = {};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Source(), Options);
				},
				TFormLoadPhase::Binding, "/root/components/0/components/0/events/OnClick");
			LoadFailure(
				[&]
				{
					LoadForm(Context, Source());
				},
				TFormLoadPhase::Binding);
			Adapter.Fields = [](TForm&, const TFormLookup&)
			{
				throw std::runtime_error("fields failure");
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Fields);
			Adapter.Fields = [](TForm&, const TFormLookup& Lookup)
			{
				Lookup.Get<TLabel>(ButtonId);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Fields);
			Adapter.Fields = [](TForm&, const TFormLookup& Lookup)
			{
				Lookup.Get<TButton>("Missing");
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Fields);
			const std::array<std::function<void(TForm&, const TFormLookup&)>, 7> Mutations{ [](TForm& R, const TFormLookup&)
				{
					R.Create<TComponent>();
				},
				[](TForm& R, const TFormLookup&)
				{
					R.Name = "Changed";
				},
				[](TForm&, const TFormLookup& L)
				{
					L.Get<TButton>(ButtonId).Caption = L"Changed";
				},
				[](TForm& R, const TFormLookup& L)
				{
					L.Get<TButton>(ButtonId).Parent = &L.Get<TPanel>(PanelId);
					(void)R;
				},
				[](TForm&, const TFormLookup& L)
				{
					L.Get<TPanel>(PanelId).Erase(L.Get<TButton>(ButtonId));
				},
				[](TForm& R, const TFormLookup& L)
				{
					L.Get<TButton>(ButtonId).GetOnClick().BindRuntime(R, [](TComponent&) {});
				},
				[](TForm& R, const TFormLookup& L)
				{
					const std::array<TComponentRef<TControl>, 3> Order{ L.GetReference<TPanel>(PanelId), L.GetReference<TButton>(ButtonId),
						L.GetReference<TLabel>(StatusId) };
					R.ReorderControls(Order);
				} };
			Adapter.Fields = {};
			{
				auto Candidate = TFixtureBuilder::Construct(Context, { .RuntimeAdapter = &Adapter });
				CHECK(GetFormComponent<TButton>(Candidate.GetRoot(), "ToolsPanel.ApplyButton").Get()->GetCaption() == L"Apply");
			}
			for (const auto& Mutation : Mutations)
			{
				Adapter.Fields = Mutation;
				LoadFailure(
					[&]
					{
						TFixtureBuilder::Construct(Context, { .RuntimeAdapter = &Adapter });
					},
					TFormLoadPhase::Verification);
				LoadFailure(
					[&]
					{
						LoadForm(Context, Document, Options);
					},
					TFormLoadPhase::Verification);
			}
			Adapter.Fields = [&](TForm&, const TFormLookup& L)
			{
				L.Get<TButton>(ButtonId).Parent = Existing.get();
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Fields);
			Adapter.Fields = [](TForm& Root, const TFormLookup&)
			{
				ShowHost(Root);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Fields);
			Adapter.Fields = {};
			Adapter.Handlers = [](TForm& Root)
			{
				return std::make_unique<TCleanupResolver>(Root);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Verification);
			Adapter.Handlers = {};
			Adapter.Factory = [](const auto& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TDescriptorCleanup>(C);
			};
			Adapter.Fields = [](TForm& Root, const TFormLookup&)
			{
				dynamic_cast<TDescriptorCleanup&>(Root).Armed = true;
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Document, Options);
				},
				TFormLoadPhase::Verification);
			Adapter.Factory = [](const auto& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TBehavior>(C);
			};
			Adapter.Handlers = [](TForm& Root)
			{
				auto Resolver = std::make_unique<TTypedFormHandlerResolver<TBehavior>>(dynamic_cast<TBehavior&>(Root));
				Resolver->GetTable().Register<&TBehavior::Apply>("OnApply");
				return Resolver;
			};
			Adapter.Fields = [](TForm&, const TFormLookup& L)
			{
				L.Get<TButton>(ButtonId).GetOnClick().Clear();
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Source(), Options);
				},
				TFormLoadPhase::Verification);
			Adapter.Factory = {};
			Adapter.Handlers = {};
			CHECK(Document == Original && ExistingButton.GetHandle() == OldHandle && Existing->GetControlCount() == 1);
			SendMessageW(OldHandle, BM_CLICK, 0, 0);
			CHECK(ExistingCalls == 1);
			auto Invalid = Document;
			Invalid.GetData().Nodes[2].Class = "TNumbers";
			const auto BeforeFactory = Adapter.Factories;
			CHECK(Throws<TFormError>(
				[&]
				{
					LoadForm(Context, Invalid, Options);
				}));
			CHECK(Adapter.Factories == BeforeFactory);
			Existing->Close();
		}

		unsigned WitnessDestroyed = 0;
		TComponent* ReturnedAlias = nullptr;
		const TClassDescriptor* WitnessType = nullptr;
		std::function<void(TComponent&)> LookupAction;

		class TFactoryWitness : public TComponent
		{
		public:
			explicit TFactoryWitness(TConstructionKey Key)
				: TComponent(Key)
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				if (LookupAction)
				{
					LookupAction(*const_cast<TFactoryWitness*>(this));
				}
				return WitnessType->GetIdentity();
			}

		protected:
			~TFactoryWitness() noexcept override
			{
				++WitnessDestroyed;
			}
		};

		class TAliasForm : public TBehavior
		{
		public:
			explicit TAliasForm(TConstructionKey Key)
				: TBehavior(Key)
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				if (LookupAction)
				{
					LookupAction(*const_cast<TAliasForm*>(this));
				}
				return TForm::StaticIdentity();
			}
		};
		enum class TDeferredFactoryAction
		{
			Adopt,
			AdoptAndDispose,
			Dispose
		};

		class TDeferredFactoryCleanup : public TComponent
		{
		public:
			TDeferredFactoryCleanup(TConstructionKey Key, TComponent& Target, TComponent& Receiver, TDeferredFactoryAction Action, unsigned& Cleanups)
				: TComponent(Key)
				, Target_(Target)
				, Receiver_(Receiver)
				, Action_(Action)
				, Cleanups_(Cleanups)
			{
			}

		protected:
			~TDeferredFactoryCleanup() noexcept override
			{
				++Cleanups_;
				if (auto* Target = Target_.Get())
				{
					if (Action_ == TDeferredFactoryAction::Dispose)
					{
						TComponentPtr<TComponent> RetiredAlias(Target);
						RetiredAlias.reset();
					}
					else
					{
						Receiver_.Adopt(TComponentPtr<TComponent>(Target));
						if (Action_ == TDeferredFactoryAction::AdoptAndDispose)
						{
							Receiver_.Erase(*Target);
						}
					}
				}
			}

		private:
			TComponentRef<TComponent> Target_;
			TComponent& Receiver_;
			TDeferredFactoryAction Action_;
			unsigned& Cleanups_;
		};

		void CatalogConstructionDefaults()
		{
			TUiContext Ui;
			TApplication Application(Ui);
			const auto Components = GetBuiltinFormComponents();
			for (const auto& Binding : Components->GetBindings())
			{
				const auto& Type = *Binding.Type;
				for (auto* C = &Type; C; C = C->GetBase())
				{
					const auto& Traits = C->GetIdentity().GetTraits();
					CHECK(Traits.Visual == C->GetVisualCapabilities() && Traits.Layout == C->GetLayoutCapabilities());
					CHECK(Traits.LogicalParentProperty == C->GetLogicalParentProperty());
					CHECK((Traits.Construction == TClassConstruction::Concrete) == C->CanConstruct());
					CHECK(Traits.PublishesVisible == (C->FindProperty("Visible") != nullptr));
					const auto* Geometry = C->FindDefault("Geometry");
					CHECK(Traits.Geometry == (Geometry ? std::optional(std::get<TControlGeometry>(*Geometry)) : std::nullopt));
					const auto* Tab = C->FindDefault("TabStop");
					CHECK(Traits.TabStop == (Tab && std::get<bool>(*Tab)));
				}
				if (!Components->GetRegistry().CanCreate(Type.GetName()))
					continue;
				TLoadCoordinator Load(Ui);
				auto Object = Components->GetRegistry().Create(Type.GetName(), Load.GetConstructionContext());
				for (const auto* P : Type.GetEffectiveProperties())
					if (P->GetRole() == TPropertyRole::PersistentValue &&
						!Detail::EqualPersistentValue(P->Get(*Object), *Type.FindDefault(P->GetName())))
						throw std::logic_error(
							std::string(Type.GetName()) + "." + std::string(P->GetName()) + " differs from its construction default.");
			}
		}

		void SharedFactoryValidation()
		{
			TUiContext Context;
			auto Owner = MakeComponent<TComponent>(TConstructionContext(Context));
			const Dcl::TClassIdentity Alias_Identity("AliasingFactory", &TComponent::StaticIdentity());
			const TClassDescriptor Alias(Alias_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
			TClassRegistry Registry;
			Registry.Register(TComponent::StaticClass(), Dcl::MakeComponentFactory<TComponent>());
			Registry.Register(Alias,
				[](const TConstructionContext&) -> TComponentPtr<TComponent>
				{
					return TComponentPtr<TComponent>(ReturnedAlias);
				});
			const Dcl::TClassIdentity Checked_Identity("CheckedFactory", &TComponent::StaticIdentity());
			const TClassDescriptor Checked(Checked_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
			Registry.Register(Checked,
				[](const TConstructionContext& C) -> TComponentPtr<TComponent>
				{
					return MakeComponent<TFactoryWitness>(C);
				});
			WitnessType = &Checked;
			auto Child = MakeComponent<TFactoryWitness>(TConstructionContext(Context));
			const auto Ref = TComponentRef<TFactoryWitness>(*Child);
			ReturnedAlias = Child.get();
			Owner->Adopt(std::move(Child));
			const auto Before = WitnessDestroyed;
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Registry.Create("AliasingFactory", TConstructionContext(Context));
				}));
			CHECK(Owner->GetComponentCount() == 1 && Ref.Get() == ReturnedAlias && WitnessDestroyed == Before);
			Owner->Erase(*ReturnedAlias);
			ReturnedAlias = nullptr;
			CHECK(!Ref && WitnessDestroyed == Before + 1);
			LookupAction = [&](TComponent& Object)
			{
				Owner->Adopt(TComponentPtr<TComponent>(&Object));
			};
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Registry.Create("CheckedFactory", TConstructionContext(Context));
				}));
			CHECK(Owner->GetComponentCount() == 1 && WitnessDestroyed == Before + 1);
			const TComponentRef<TComponent> Acquired(Owner->GetComponent(0));
			Owner->Erase(Owner->GetComponent(0));
			CHECK(!Acquired && WitnessDestroyed == Before + 2);
			LookupAction = [&](TComponent& Object)
			{
				Owner->Adopt(TComponentPtr<TComponent>(&Object));
				throw std::runtime_error("lookup failure after adoption");
			};
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					Registry.Create("CheckedFactory", TConstructionContext(Context));
				}));
			CHECK(Owner->GetComponentCount() == 1 && WitnessDestroyed == Before + 2);
			Owner->Erase(Owner->GetComponent(0));
			CHECK(WitnessDestroyed == Before + 3);
			LookupAction = [&](TComponent& Object)
			{
				Owner->Adopt(TComponentPtr<TComponent>(&Object));
				Owner->Erase(Object);
				CHECK(WitnessDestroyed == Before + 3);
			};
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Registry.Create("CheckedFactory", TConstructionContext(Context));
				}));
			CHECK(Owner->GetComponentCount() == 0 && WitnessDestroyed == Before + 4);
			for (const auto Action : { TDeferredFactoryAction::Adopt, TDeferredFactoryAction::AdoptAndDispose, TDeferredFactoryAction::Dispose })
			{
				for (const bool ThrowLookup : { false, true })
				{
					const auto DestroyedBefore = WitnessDestroyed;
					unsigned Cleanups = 0;
					TComponentRef<TComponent> Candidate;
					LookupAction = [&](TComponent& Object)
					{
						Candidate = TComponentRef<TComponent>(Object);
						auto Cleanup = MakeComponent<TDeferredFactoryCleanup>(Object.GetConstructionContext(), Object, *Owner, Action, Cleanups);
						CHECK(Cleanups == 0 && Candidate);
						if (ThrowLookup)
						{
							throw std::runtime_error("lookup failed before deferred cleanup");
						}
					};
					if (ThrowLookup)
					{
						CHECK(Throws<std::runtime_error>(
							[&]
							{
								Registry.Create("CheckedFactory", TConstructionContext(Context));
							}));
					}
					else
					{
						CHECK(Throws<std::logic_error>(
							[&]
							{
								Registry.Create("CheckedFactory", TConstructionContext(Context));
							}));
					}
					CHECK(Cleanups == 1);
					if (Action == TDeferredFactoryAction::Adopt)
					{
						CHECK(Candidate && Owner->GetComponentCount() == 1 && &Owner->GetComponent(0) == Candidate.Get() &&
							Candidate.Get()->GetOwner() == Owner.get());
						CHECK(WitnessDestroyed == DestroyedBefore);
						Owner->Erase(*Candidate.Get());
					}
					else
					{
						CHECK(!Candidate && Owner->GetComponentCount() == 0);
					}
					CHECK(!Candidate && WitnessDestroyed == DestroyedBefore + 1);
				}
			}
			// An enclosing caller scope still governs deferred cleanup; the validator
			// must not force-drain it. Dispose the returned candidate before leaving it.
			unsigned OuterCleanups = 0;
			const auto OuterDestroyed = WitnessDestroyed;
			LookupAction = [&](TComponent& Object)
			{
				auto Cleanup = MakeComponent<TDeferredFactoryCleanup>(
					Object.GetConstructionContext(), Object, *Owner, TDeferredFactoryAction::Adopt, OuterCleanups);
			};
			{
				TDispatchScope Outer(Context);
				auto Candidate = Registry.Create("CheckedFactory", TConstructionContext(Context));
				CHECK(OuterCleanups == 0 && Candidate->GetOwner() == nullptr);
				Candidate.reset();
				CHECK(OuterCleanups == 0 && WitnessDestroyed == OuterDestroyed);
			}
			CHECK(OuterCleanups == 1 && Owner->GetComponentCount() == 0 && WitnessDestroyed == OuterDestroyed + 1);
			LookupAction = {};
			auto OwnedForm = MakeComponent<TForm>(TConstructionContext(Context));
			auto* FormPointer = OwnedForm.get();
			const TComponentRef<TForm> FormRef(*OwnedForm);
			Owner->Adopt(std::move(OwnedForm));
			TManualAdapter Adapter;
			TFormLoadOptions Options;
			Options.Components = Dcl::GetBuiltinFormComponents();
			Options.RuntimeAdapter = &Adapter;
			Adapter.Factory = [&](const TConstructionContext&)
			{
				return TComponentPtr<TForm>(FormPointer);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Source(false), Options);
				},
				TFormLoadPhase::Construction);
			CHECK(FormRef.Get() == FormPointer && Owner->GetComponentCount() == 1);
			Owner->Erase(*FormPointer);
			CHECK(!FormRef);
			TComponentPtr<TComponent> AcquiringOwner;
			TTrace Trace;
			ActiveTrace = &Trace;
			LookupAction = [&](TComponent& Object)
			{
				AcquiringOwner = MakeComponent<TComponent>(Object.GetConstructionContext());
				AcquiringOwner->Adopt(TComponentPtr<TComponent>(&Object));
			};
			Adapter.Factory = [](const TConstructionContext& C) -> TComponentPtr<TForm>
			{
				return MakeComponent<TAliasForm>(C);
			};
			LoadFailure(
				[&]
				{
					LoadForm(Context, Source(false), Options);
				},
				TFormLoadPhase::Construction);
			LookupAction = {};
			ActiveTrace = nullptr;
			CHECK(AcquiringOwner && AcquiringOwner->GetComponentCount() == 1 && Trace.Destroyed == 0);
			const auto PendingRef = TComponentRef<TComponent>(AcquiringOwner->GetComponent(0));
			CHECK(PendingRef.Get() && PendingRef.Get()->IsLoading());
			AcquiringOwner.reset();
			CHECK(!PendingRef && Trace.Destroyed == 1 && Trace.Suppressed == 1);
			WitnessType = nullptr;
		}

		void DeferredFailure()
		{
			TUiContext Context;
			TTrace Trace;
			ActiveTrace = &Trace;
			const TTypedFormRuntimeAdapter<TThrowValues> Adapter;
			TFormLoadOptions Options;
			Options.Components = Dcl::GetBuiltinFormComponents();
			Options.RuntimeAdapter = &Adapter;
			{
				TDispatchScope Outer(Context);
				LoadFailure(
					[&]
					{
						LoadForm(Context, Source(false), Options);
					},
					TFormLoadPhase::Values);
				CHECK(Trace.Constructed == 1 && Trace.Destroyed == 0);
			}
			ActiveTrace = nullptr;
			CHECK(Trace.Destroyed == 1 && Trace.Suppressed == 1 && Trace.Calls == 0);
		}

		TLoadedForm* ResultToDispose = nullptr;

		class TDisposing : public TBehavior
		{
		public:
			explicit TDisposing(TConstructionKey Key)
				: TBehavior(Key)
				, Trace_(ActiveTrace)
			{
			}

			void Dispose(TComponent& Sender)
			{
				const TComponentRef<TComponent> Source(Sender), Self(*this);
				auto* Trace = Trace_;
				++Trace->Calls;
				*ResultToDispose = TLoadedForm{};
				CHECK(!Source && !Self && Trace->Destroyed == 0);
			}

		private:
			TTrace* Trace_;
		};

		void NativeDisposal()
		{
			TUiContext Context;
			TApplication Application(Context);
			TTrace Trace;
			ActiveTrace = &Trace;
			const TTypedFormRuntimeAdapter<TDisposing> Adapter(
				[](TDisposing&, THandlerTable<TDisposing>& Table)
				{
					Table.Register<&TDisposing::Dispose>("OnApply");
				});
			TFormLoadOptions Options;
			Options.Components = Dcl::GetBuiltinFormComponents();
			Options.RuntimeAdapter = &Adapter;
			auto Loaded = LoadForm(Context, Source(), Options);
			ActiveTrace = nullptr;
			ResultToDispose = &Loaded;
			const auto Root = Loaded.GetReference<TForm>(RootId);
			ShowHost(Loaded.GetRoot());
			CHECK(PostMessageW(Loaded.GetReference<TButton>(ButtonId).Get()->GetHandle(), BM_CLICK, 0, 0));
			CHECK(Application.Run(*Root.Get()) == 0);
			CHECK(!Loaded && !Root && Trace.Calls == 1 && Trace.Destroyed == 1);
			ResultToDispose = nullptr;
		}

		struct TConstructionTrace
		{
			unsigned BaseDestroyed = 0, DerivedComplete = 0, ChildDestroyed = 0;
			TComponentRef<TComponent> Root, Child;
		};

		class TObservedChild : public TComponent
		{
		public:
			TObservedChild(TConstructionKey Key, TConstructionTrace& Trace)
				: TComponent(Key)
				, Trace_(Trace)
			{
				Trace.Child = TComponentRef<TComponent>(*this);
			}

		protected:
			~TObservedChild() noexcept override
			{
				CHECK(!Trace_.Child);
				++Trace_.ChildDestroyed;
			}

		private:
			TConstructionTrace& Trace_;
		};

		class TIntermediate : public TComponent
		{
		public:
			TIntermediate(TConstructionKey Key, TConstructionTrace& Trace)
				: TComponent(Key)
				, Trace_(Trace)
			{
				Trace.Root = TComponentRef<TComponent>(*this);
				Create<TObservedChild>(Trace);
			}

		protected:
			~TIntermediate() noexcept override
			{
				CHECK(!Trace_.Root);
				++Trace_.BaseDestroyed;
			}

		private:
			TConstructionTrace& Trace_;
		};

		class TDerivedStorage : public TIntermediate
		{
		public:
			TDerivedStorage(TConstructionKey Key, TConstructionTrace& Trace)
				: TIntermediate(Key, Trace)
				, Text_(256, 'x')
			{
				++Trace.DerivedComplete;
			}

		private:
			std::string Text_;
		};

		class TGetterKinds : public TComponent
		{
		public:
			explicit TGetterKinds(TConstructionKey Key)
				: TComponent(Key)
			{
			}

			const char* GetPointer() const
			{
				return "Pointer";
			}

			std::string GetValue() const
			{
				return std::string(256, 'y');
			}
		};

#include "action_list_forms_tests.inc"
#include "main_menu_model_tests.inc"
#include "main_menu_forms_tests.inc"
#include "toolbar_forms_tests.inc"
#include "popup_forms_tests.inc"
#include "status_bar_forms_tests.inc"
#include "command_mutation_tests.inc"
#include "image_list_forms_tests.inc"
#include "image_list_model_tests.inc"
#include "typed_event_forms_tests.inc"
#include "native_ranges_forms_tests.inc"

		void CalendarDates()
		{
			TUiContext Ui;
			const auto Source = DclForm_CalendarDates::GetSource();
			const auto Types = GetBuiltinFormComponents();
			const auto& Catalog = Types->GetCatalog();
			const auto Expected = WriteForm(ReadForm(Source, Catalog), Catalog);
			for (bool Compiled : { false, true })
			{
				auto Form = Compiled ? DclForm_CalendarDates::Load(Ui) : LoadForm(Ui, Source);
				auto* Today = GetFormComponent<TCalendar>(Form.GetRoot(), "Today").Get();
				auto* Fixed = GetFormComponent<TCalendar>(Form.GetRoot(), "Fixed").Get();
				CHECK(Today->GetUseCurrentDate());
				CHECK(!Fixed->GetUseCurrentDate() && Fixed->GetCalendarDate() == TCivilDate(2024, 2, 29));
				CHECK(WriteForm(CaptureForm(Form).GetDocument(), Catalog) == Expected);
			}
		}

		void DeletedReference(bool External)
		{
			TUiContext Ui;
			TLoadedForm Module;
			if (External)
				Module = LoadForm(Ui,
					R"({"version":10,"root":{"class":"TDataModule","name":"Shared","components":[{"class":"TGestureManager","name":"Manager"}]}})");
			const auto Source = External
				? R"({"version":10,"modules":{"Shared":"Shared.dclForm"},"root":{"class":"TForm","name":"Main","properties":{"GestureManager":{"$ref":"Manager","module":"Shared"}}}})"
				: R"({"version":10,"root":{"class":"TForm","name":"Main","properties":{"GestureManager":{"$ref":"Manager"}},"components":[{"class":"TGestureManager","name":"Manager"}]}})";
			auto Form = LoadForm(Ui, Source);
			const auto Types = GetBuiltinFormComponents();
			const auto Save = [&]
			{
				return WriteForm(CaptureForm(Form).GetDocument(), Types->GetCatalog());
			};
			CHECK(Save().find("$ref") != std::string::npos);
			if (External)
				Module = {};
			else
				Form.GetRoot().Erase(Form.GetRoot().GetComponent(0));
			const auto Saved = Save();
			CHECK(Saved.find("$ref") == std::string::npos && Saved.find("GestureManager") == std::string::npos);
		}

#include "frame_tests.inc"
#include "data_module_tests.inc"
	} // namespace

	int Entry(int Argc, char** Argv)
	{
		if (Argc != 2)
		{
			return 2;
		}
		const std::string_view Scenario = Argv[1];
		if (Scenario == "frame")
		{
			Run("Data modules and shared images", DataModules);
			Run("Shared actions and menus", ModuleCommands);
			Run("Inline frame binding and nested overrides", InlineFrames);
			Run("Frame menu references and action links", FrameMenus);
			Run("Local actions in repeated frames", FrameActions);
			Run("Frame anchors measured from the designed size", FrameDesignAnchors);
			Run("Document anchors survive changes before layout", MovedFrameAnchors);
		}
		else if (Scenario == "status")
			Run("status loading, latest capture, fragments and history", StatusLoadingAndModel);
		else if (Scenario == "images")
		{
			Run("image loading, capture, source/index and inert Design", ImageLoading);
			Run("image model profile, closure, clones and history", ImageModel);
			Run("large image list compiled and document round trip", LargeImageForm);
			Run("form icon persistence and window icons", FormIcon);
		}
		else if (Scenario == "runtime")
		{
			Run("Automatic and fixed calendar dates", CalendarDates);
			Run("Deleted local reference",
				[]
				{
					DeletedReference(false);
				});
			Run("Deleted module reference",
				[]
				{
					DeletedReference(true);
				});
			Run("Production range form bindings and Associate graph", NativeRangeFormBindings);
			Run("Typed named load capture and atomic signature refusal", TypedFormBindings);
			Run("popup shared loading, capture, deletion and closure", PopupLoadingAndModel);
			Run("command native published failure and recovery", CommandNativePublishedFailure);
			Run("toolbar configured capture and linked graph loading", ToolbarLoading);
			Run("main menu core loading, capture and inert Design", MenuLoading);
			Run("production menu model history and pair cloning", MenuModel);
			Run("runtime and design", RuntimeAndDesign);
			Run("action list load/reference/capture", ActionLoading);
		}
		else if (Scenario == "failure")
		{
			Run("failure boundaries and mutations", FailuresAndMutation);
			Run("catalog construction defaults", CatalogConstructionDefaults);
			Run("shared factory validation", SharedFactoryValidation);
			Run("deferred failed load", DeferredFailure);
		}
		else if (Scenario == "disposal")
		{
			Run("native disposal of loaded result", NativeDisposal);
		}
		else if (Scenario == "allocation")
		{
		}
		else
		{
			return 2;
		}
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Forms
