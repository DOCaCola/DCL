#include "../src/platform/windows/grid_pick_edit.hpp"
#include <dcl/windows_pickers.hpp>
#include <format>
#include <dcl/windows_band_controls.hpp>
#include <dcl/windows_action_bands.hpp>
#include <dcl/windows_categories.hpp>
#include <dcl/windows_checked_items.hpp>
#include <dcl/designer_fragments.hpp>
#include <dcl/windows_edits.hpp>
#include "../src/platform/windows/modal_publication.hpp"
#include <dcl/windows_date_time_picker.hpp>
#include <dcl/windows_month_calendar.hpp>
#include "civil_modal_guard.hpp"
#include <dcl/windows_async_process.hpp>
#include "scoped_keyboard_state.hpp"
#include "../src/platform/windows/html_help_test_access.hpp"
#include <dcl/windows_graphics.hpp>
#include "shape_image_document.hpp"
#include <dcl/windows_scrolling.hpp>
#include <dcl/windows_timer.hpp>
#include <dcl/windows_application_events.hpp>
#include <dcl/windows_application_properties.hpp>
#include <dcl/windows_popup_notifier.hpp>
#include <dcl/windows_tray_icon.hpp>
#include <dcl/windows_balloon_hint.hpp>
#include <dcl/windows_idle_timer.hpp>
#include "../src/platform/windows/tray_icon_test_access.hpp"
#include <dcl/windows_ranges.hpp>
#include "accessibility_native_menu_client.hpp"
#include "accessibility_toolbar_tests.hpp"
#include "accessibility_statusbar_tests.hpp"
#include "command_glyph_oracle.hpp"
#include "accessibility_system_form.hpp"
#include "image_file_fixtures.hpp"
#include "nested_modal_fixture.hpp"
#include "../src/platform/windows/native_font.hpp"
#ifdef _DEBUG
#include <crtdbg.h>
#endif
#include "list_report_projection.hpp"
#include <dcl/windows_bars.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_widgets.hpp>
#include "designer_fixture.hpp"
#include "check_controls_layout.hpp"
#include "modal_completion.hpp"
#include "font_modal_guard.hpp"
#include "color_designer_edit.hpp"
#include "../src/platform/windows/paint_style_dialog_test_access.hpp"
#include "accessibility_text_modal_guard.hpp"
#include "status_bar_panels_input.hpp"
#include "file_filters_input.hpp"
#include "status_bar_document.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "../src/platform/windows/owned_forms_access.hpp"
#include "../src/platform/windows/accessibility_native.hpp"
#include "../src/platform/windows/editor_layout.hpp"
#include "../src/platform/windows/callback_failure.hpp"
#include "../src/platform/windows/layout_test_access.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include "../src/persistence/value_conversion.hpp"
#include <dcl_example/provider.hpp>
#include <dcl/component_packages.hpp>
#include <dcl/component_graph.hpp>
#include <dcl/component_package_config.hpp>
#include "../src/platform/windows/package_options.hpp"
#include "unknown_package_document.hpp"
#include "package_fixture_paths.hpp"
#include "package_manager_test_access.hpp"
#include "window_image_diagnostics.hpp"
#include "custom_graph_components.hpp"
#include <ole2.h>
#include <uxtheme.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <cstring>
#include "combo_box_document.hpp"
#include "list_box_document.hpp"
#include "image_list_document.hpp"
#include "tree_png_fixtures.hpp"
#include "toolbar_action_png_fixture.hpp"
#include "toolbar_document.hpp"
#include "popup_document.hpp"
#include "../src/platform/windows/image_dialog_test_access.hpp"
#include "../src/platform/windows/image_test_access.hpp"
#include "../designer/core/editing_state.hpp"
#include "../src/persistence/component_closure.hpp"
#include "window_capture.hpp"
#include "designer_command_input.hpp"
#include "designer_toolbox_input.hpp"
#include "designer_context_input.hpp"
#include "native_menu_input.hpp"
#include "clipboard_scope.hpp"
#include "editing_graph_document.hpp"
#include "../src/platform/windows/clipboard.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include <dcl/designer_fragments.hpp>
#include "context_key_receipt.hpp"
#include "toolbar_hot_receipt.hpp"
#include "status_publication_observer.hpp"
#include "designer_test_access.hpp"
#include "../src/platform/windows/widget_test_access.hpp"
#include "../src/platform/windows/question_test_access.hpp"
#include "../designer/app/shell.hpp"
#include "../designer/app/preview_projection.hpp"
#include "../designer/app/text_conversion.hpp"
#include <dcl/windows_custom.hpp>
#include "test_support.hpp"
#include "native_geometry_units.hpp"
#include "../src/platform/windows/string_list_dialog_test_access.hpp"
#include "../designer/core/editing_state.hpp"
#include <commctrl.h>
#include <dwmapi.h>
#include <fstream>
#include <map>
#include <set>
#include "../third_party/nlohmann_json/json.hpp"
#include <cstdlib>

#include "typed_event_document.hpp"

namespace DclTests::GeneratedProcess
{
	void UnknownPackageSavedStartup(const std::filesystem::path&, const std::filesystem::path&);
}

namespace DclTests::DesignerShell
{
	void TreePresentation(DclDesigner::TDesignerShell&);
	void ListPresentation(DclDesigner::TDesignerShell&);
	void FileDialogPresentation(DclDesigner::TDesignerShell&);
	void PropertyGridPresentation(DclDesigner::TDesignerShell&);
	void CustomControlPresentation(DclDesigner::TDesignerShell&);
	void UnknownClassPresentation(DclDesigner::TDesignerShell&);
	HTREEITEM MenuNativeNode(Dcl::TTreeView&, Dcl::TComponentRef<Dcl::TTreeNode>);

	namespace
	{
		using namespace Dcl;
		using namespace DclDesigner;
		using namespace DclTests;

		struct TForbidTrayShell
		{
			static BOOL WINAPI Notify(DWORD, PNOTIFYICONDATAW)
			{
				CHECK(false);
				return FALSE;
			}

			static HRESULT WINAPI Bounds(const NOTIFYICONIDENTIFIER*, RECT*)
			{
				CHECK(false);
				return E_FAIL;
			}

			TForbidTrayShell()
			{
				Detail::TTrayIconTestAccess::SetShellCalls(Notify, Bounds);
			}

			~TForbidTrayShell()
			{
				Detail::TTrayIconTestAccess::SetShellCalls(nullptr, nullptr);
			}
		};
		namespace Fs = std::filesystem;
		using K = TDesignerCommandKey;
		using Access = TDesignerTestAccess;
		Fs::path Directory;

		struct TStockFixtureTag
		{
		};

		template<class TFixtureTag>
		struct TDesignerFixture
		{
			TDesignerFixtureLease<TFixtureTag> Lease;
			TUiContext& Ui = Lease.Ui();
			TApplication& App = Lease.App();
			TComponentPtr<TDesignerShell>& Shell = Lease.Shell();
			const std::uint64_t DeferredOnEntry = Access::DeferredTotal(*Shell);

			template<class T>
			T& Control(std::string_view Name)
			{
				return RequireComponent<T>(*Shell, Name);
			}

			Fs::path DocumentFile;
			inline static std::function<void(TStringListDialog&)> ItemsActor;
			inline static std::function<void(TParentPicker&)> ParentActor;

			void ParentPicker(const std::function<void(TParentPicker&)>& Actor)
			{
				unsigned Opened = 0;
				ParentActor = [&](TParentPicker& D)
				{
					++Opened;
					Actor(D);
				};
				Access::ParentPickerOpened(
					*Shell,
					+[](TParentPicker& D)
					{
						TModalCompletion Completion(D);
						ParentActor(D);
					});
				Click(K::MoveToParent);
				ParentActor = {};
				CHECK(Opened == 1);
				Access::Settle(*Shell);
			}

			void Items(const std::function<void(TStringListDialog&)>& Actor, std::string_view Field = "Items")
			{
				ItemsActor = [&, Field](TStringListDialog& Dialog)
				{
					auto& Owner = dynamic_cast<TDesignerShell&>(*Dialog.GetWindowOwnerReference().Get());
					const auto& Session = Access::Session(Owner);
					const auto Count = Session.GetSelection().size();
					if (Count == 1)
					{
						const auto& Nodes = Session.GetSnapshot().GetDocument().GetData().Nodes;
						const auto Target = std::ranges::find(Nodes, Session.GetSelection().front(), &TFormNode::Id);
						CHECK(Dialog.GetCaption() == L"String List Editor - " + Wide(Target->Name) + L"." + Wide(Field));
					}
					if (Count == 2)
						CHECK(Dialog.GetCaption() == L"String List Editor - " + Wide(Field) + L" (2 components)");
					Actor(Dialog);
				};
				Detail::TStringListDialogAccess::Opened(+[](TStringListDialog& Dialog)
					{
						TModalCompletion Completion(Dialog);
						ItemsActor(Dialog);
					});
				auto& G = Grid(Field);
				CHECK(G.SelectRow("property:" + std::string(Field)) && G.BeginEdit());
				ItemsActor = {};
				Access::Settle(*Shell);
			}

			void Items(const TStringList& Value, std::string_view Field = "Items")
			{
				Items(
					[&](TStringListDialog& D)
					{
						auto& Text = Detail::TStringListDialogAccess::Text(D);
						NativeSendMessage(Text.GetHandle(), EM_SETSEL, 0, -1);
						NativeSendMessage(Text.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(SerializeStringListLines(Value).c_str()));
						NativeSendMessage(Detail::TStringListDialogAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
					},
					Field);
			}

			TQuestionResult Reply = TQuestionResult::Cancel;
			unsigned Questions = 0;

			explicit TDesignerFixture(bool Visible = false)
				: Lease(Visible)
			{
				Access::TreeEditorVisibility(*Shell, Visible ? SW_SHOWNOACTIVATE : SW_HIDE);
				Access::ParentPickerVisibility(*Shell, Visible ? SW_SHOWNOACTIVATE : SW_HIDE);
				Access::ListEditorVisibility(*Shell, Visible ? SW_SHOWNOACTIVATE : SW_HIDE);
				Access::MenuEditorVisibility(*Shell, Visible ? SW_SHOWNOACTIVATE : SW_HIDE);
				Access::ToolbarEditorVisibility(*Shell, Visible ? SW_SHOWNOACTIVATE : SW_HIDE);
				Access::QuestionDecision(*Shell,
					[this](const TQuestionOptions&)
					{
						++Questions;
						return std::exchange(Reply, TQuestionResult::Cancel);
					});
				Access::SavePathDecision(*Shell,
					[this]() -> std::optional<Fs::path>
					{
						return DocumentFile.empty() ? std::nullopt : std::optional<Fs::path>(DocumentFile);
					});
			}

			~TDesignerFixture()
			{
				if (Shell)
				{
					Access::CloseMenuEditors(*Shell);
					Access::CloseToolbarEditors(*Shell);
					Access::CancelQuestion(*Shell);
					Access::QuestionDecision(*Shell, {});
					Access::SavePathDecision(*Shell, {});
				}
			}

			void Decide(TQuestionResult Answer)
			{
				Reply = Answer;
			}

			void Click(K Key)
			{
				TNativeActorBoundary Actor("designer command");
				if (Key == K::Open)
					Access::OpenDocument(*Shell, DocumentFile);
				else if (Key == K::SaveAs || (Key == K::Save && Access::Path(*Shell).empty()))
					Access::SaveDocument(*Shell, DocumentFile);
				else
					DesignerCommandInput(*Shell, Key);
				if (Shell && Shell->HandleAllocated())
					Access::Settle(*Shell);
			}

			TPropertyGrid& Grid(std::string_view Name)
			{
				auto& Properties = Control<TPropertyGrid>("PropertiesGrid");
				return Properties.FindRow("property:" + std::string(Name)) ? Properties : Control<TPropertyGrid>("EventsGrid");
			}

			std::string RowKey(std::string_view Name)
			{
				return (Grid(Name).GetName() == "EventsGrid" ? "event:" : "property:") + std::string(Name);
			}

			const TPropertyGridRow& Row(std::string_view Name)
			{
				const auto* R = Grid(Name).FindRow(RowKey(Name));
				if (!R)
					throw std::logic_error("Missing inspector row: " + std::string(Name));
				return *R;
			}

			std::vector<TMetadataChoice> Choices(std::string_view Name)
			{
				return Grid(Name).ResolveChoices(RowKey(Name));
			}

			std::wstring Draft(std::string_view Name)
			{
				auto& G = Grid(Name);
				if (G.HasPendingEdit() && G.GetSelectedKey() == RowKey(Name))
					if (auto* E = dynamic_cast<TTextEdit*>(G.GetEditControl()))
						return E->GetEditText();
				return Row(Name).Mixed ? L"" : Row(Name).Value;
			}

			TTextEdit& Edit(std::string_view Name)
			{
				auto& G = Grid(Name);
				Access::InspectorPage(*Shell, G.GetName() == "EventsGrid");
				const auto Key = RowKey(Name);
				const bool Selected = G.SelectRow(Key);
				const bool Began = Selected && G.BeginEdit();
				if (!Selected || !Began)
				{
					const auto* R = G.FindRow(Key);
					const auto Current = G.GetSelectedKey();
					const auto Error = G.GetError();
					std::printf(
						"INSPECTOR_EDIT_FAILURE name=%.*s key=%s selected=%.*s select_result=%d begin_attempted=%d begin_result=%d readonly=%d editor=%d pending=%d error=%.*ls\n",
						static_cast<int>(Name.size()), Name.data(), Key.c_str(), static_cast<int>(Current.size()), Current.data(), Selected, Selected,
						Began, R ? static_cast<int>(R->ReadOnly) : -1, R ? static_cast<int>(R->Editor) : -1, G.HasPendingEdit(),
						static_cast<int>(Error.size()), Error.data());
				}
				CHECK(Selected && Began);
				if (!Selected || !Began)
					throw std::logic_error("Inspector edit could not begin: " + std::string(Name));
				return dynamic_cast<TTextEdit&>(*G.GetEditControl());
			}

			void Type(std::string_view Name, std::wstring_view Text)
			{
				TNativeActorBoundary Actor("inspector text entry");
				auto& Field = Edit(Name);
				Field.SelectAll();
				const std::wstring Owned(Text);
				NativeSendMessage(Field.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Owned.c_str()));
			}

			void Commit()
			{
				for (auto Name : { "PropertiesGrid", "EventsGrid" })
				{
					auto& G = Control<TPropertyGrid>(Name);
					if (G.HasPendingEdit())
					{
						NativeSendMessage(G.GetEditControl()->GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
						return;
					}
				}
			}

			void Cancel()
			{
				TNativeActorBoundary Actor("inspector revert");
				for (auto Name : { "PropertiesGrid", "EventsGrid" })
				{
					auto& G = Control<TPropertyGrid>(Name);
					if (G.HasPendingEdit())
					{
						NativeSendMessage(G.GetEditControl()->GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
						return;
					}
				}
			}

			void Path(const Fs::path& Path)
			{
				DocumentFile = Fs::absolute(Path);
			}

			TEditingSession& Session()
			{
				return Access::Session(*Shell);
			}

			TDocumentSnapshot Snapshot()
			{
				return Session().GetSnapshot();
			}

			std::wstring Status()
			{
				auto& Bar = Control<TStatusBar>("StatusBar");
				const auto Length = LOWORD(NativeSendMessage(Bar.GetHandle(), SB_GETTEXTLENGTHW, 3, 0));
				std::wstring Text(Length + 1, wchar_t{});
				NativeSendMessage(Bar.GetHandle(), SB_GETTEXTW, 3, reinterpret_cast<LPARAM>(Text.data()));
				Text.resize(Length);
				return Text;
			}

			void Select(std::string_view Id)
			{
				TNativeActorBoundary Actor("browser selection");
				const auto& Ids = Access::Ids(*Shell);
				const auto Index = static_cast<std::size_t>(std::find(Ids.begin(), Ids.end(), Id) - Ids.begin());
				CHECK(Index < Ids.size());
				if (Index >= Ids.size())
					throw TScenarioFailure{};
				auto& Tree = Control<TTreeView>("Components");
				const auto Node = Access::BrowserNode(*Shell, Id);
				CHECK(Node);
				if (!Node)
					throw TScenarioFailure{};
				for (auto Parent = Node.Get()->GetParentNode(); Parent; Parent = Parent.Get()->GetParentNode())
					Parent.Get()->SetExpanded(true);
				const auto Find = [&](auto&& Self, HTREEITEM Item) -> HTREEITEM
				{
					for (; Item; Item = reinterpret_cast<HTREEITEM>(
									 NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_NEXT, reinterpret_cast<LPARAM>(Item))))
					{
						TVITEMW Native{};
						Native.mask = TVIF_PARAM;
						Native.hItem = Item;
						CHECK(NativeSendMessage(Tree.GetHandle(), TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Native)));
						if (static_cast<TComponentId>(Native.lParam) == Node.GetIdentity())
							return Item;
						const auto Child = reinterpret_cast<HTREEITEM>(
							NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_CHILD, reinterpret_cast<LPARAM>(Item)));
						if (const auto Found = Self(Self, Child))
							return Found;
					}
					return nullptr;
				};
				const auto Native = Find(Find, reinterpret_cast<HTREEITEM>(NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0)));
				CHECK(Native);
				NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(Native));
			}

			void Pointer(std::string_view Id, int X, int Y)
			{
				auto* Object = Access::Preview(*Shell).GetReference<TControl>(Id).Get();
				if (!Object)
					throw std::logic_error("Missing test preview component: " + std::string(Id));
				auto* Native = dynamic_cast<TWinControl*>(Object);
				if (!Native)
				{
					const auto Bounds = Object->GetNativeBounds();
					Native = Object->GetParent();
					if (!Bounds || !Native)
						throw std::logic_error("Missing test graphic projection: " + std::string(Id));
					X += Bounds->Left;
					Y += Bounds->Top;
				}
				NativeSendMessage(Native->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(X, Y));
			}

			std::string Root()
			{
				return Snapshot().GetDocument().GetData().Root;
			}

			void Place(int X = 25, int Y = 35)
			{
				DesignerToolboxInput(*Shell, "TButton");
				const auto P = NativePoint(Access::Preview(*Shell).GetRoot(), { X, Y });
				Pointer(Root(), P.x, P.y);
			}
		};

		using TFixture = TDesignerFixture<TStockFixtureTag>;

		const TFormNode& Node(const TFormDocument& Document, std::string_view Id)
		{
			for (const auto& Item : Document.GetData().Nodes)
			{
				if (Item.Id == Id)
				{
					return Item;
				}
			}
			throw std::logic_error("Missing test node.");
		}

		std::string ReopenedId(const TFormDocument& Before, const TFormDocument& After, std::string_view Id)
		{
			const auto Find = [&](auto&& Self, const TFormNode& Source, const TFormNode& Target) -> std::string
			{
				if (Source.Id == Id)
					return Target.Id;
				for (const auto& ChildId : Source.Components)
				{
					const auto& Child = Node(Before, ChildId);
					for (const auto& CandidateId : Target.Components)
					{
						const auto& Candidate = Node(After, CandidateId);
						if (Candidate.Name != Child.Name)
							continue;
						auto Found = Self(Self, Child, Candidate);
						if (!Found.empty())
							return Found;
						break;
					}
				}
				return {};
			};
			auto Result = Find(Find, Node(Before, Before.GetData().Root), Node(After, After.GetData().Root));
			if (Result.empty())
				throw std::logic_error("Reopened component ownership path missing.");
			return Result;
		}

		bool SameFile(const TFormDocument& A, const TFormDocument& B, const TFormClassCatalog& Catalog)
		{
			return WriteForm(A, Catalog) == WriteForm(B, Catalog);
		}

		struct TDetailsObserver
		{
			inline static TDetailsObserver* Current = nullptr;
			HWND Shell, Dialog = nullptr;
			const Dcl::TTaskDialog* Message = nullptr;
			std::wstring Expected;
			std::wstring Operation, Deferred;
			unsigned Opened = 0;
			bool Visible = true, NoActivate = true, TextMatches = true, Closed = true;

			static LRESULT CALLBACK Creating(int Code, WPARAM W, LPARAM L)
			{
				if (Code == HCBT_CREATEWND)
				{
					wchar_t Class[64]{};
					GetClassNameW(reinterpret_cast<HWND>(W), Class, 64);
					const auto Style = reinterpret_cast<CBT_CREATEWNDW*>(L)->lpcs->style;
					if (std::wstring_view(Class) == L"#32770" && !(Style & WS_CHILD))
					{
						Current->Dialog = reinterpret_cast<HWND>(W);
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}

			static LRESULT CALLBACK Showing(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0)
				{
					const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
					if (M.hwnd == Current->Dialog && M.message == WM_WINDOWPOSCHANGED &&
						(reinterpret_cast<WINDOWPOS*>(M.lParam)->flags & SWP_SHOWWINDOW))
						PostMessageW(Current->Shell, WM_APP + 498, 0, 0);
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}

			static LRESULT CALLBACK Observe(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
			{
				auto& O = *reinterpret_cast<TDetailsObserver*>(Data);
				if (Message == WM_APP + 498)
				{
					++O.Opened;
					O.Visible &= IsWindowVisible(O.Dialog) && GetWindow(O.Dialog, GW_OWNER) == Window;
					O.NoActivate &= (GetWindowLongPtrW(O.Dialog, GWL_EXSTYLE) & WS_EX_NOACTIVATE) != 0;
					const auto Text = O.Message->GetText();
					O.TextMatches &= Text.starts_with(O.Expected) && Text.find(O.Operation) != Text.npos &&
						(O.Deferred.empty() || Text.find(O.Deferred) != Text.npos);
					O.Closed &= PostMessageW(O.Dialog, TDM_CLICK_BUTTON, IDOK, 0) != FALSE;
					return 0;
				}
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void Details(TFixture& F)
		{
			const auto Snapshot = F.Snapshot();
			const auto Undo = F.Session().GetUndoCount(), Redo = F.Session().GetRedoCount();
			const auto Selection = Access::Selected(*F.Shell);
			const auto Path = Access::Path(*F.Shell);
			const auto Draft = std::wstring(F.Draft("Geometry.clientWidth"));
			TDetailsObserver Observer{ F.Shell->GetHandle(), nullptr, &Access::MessageDialog(*F.Shell), F.Status() };
			Observer.Operation = ErrorText(Access::OperationError(*F.Shell));
			CHECK(Observer.Operation == L"Client width: enter a whole decimal integer without spaces.");
			Observer.Deferred = Access::DeferredDetails(*F.Shell);
			TDetailsObserver::Current = &Observer;
			const auto Hook = SetWindowsHookExW(WH_CBT, TDetailsObserver::Creating, nullptr, GetCurrentThreadId());
			CHECK(Hook);
			const auto ShowHook = SetWindowsHookExW(WH_CALLWNDPROC, TDetailsObserver::Showing, nullptr, GetCurrentThreadId());
			CHECK(ShowHook);
			CHECK(SetWindowSubclass(Observer.Shell, TDetailsObserver::Observe, 498, reinterpret_cast<DWORD_PTR>(&Observer)));

			struct TScope
			{
				HHOOK Hook, ShowHook;
				HWND Shell;

				~TScope()
				{
					UnhookWindowsHookEx(Hook);
					UnhookWindowsHookEx(ShowHook);
					RemoveWindowSubclass(Shell, TDetailsObserver::Observe, 498);
					TDetailsObserver::Current = nullptr;
				}
			} Scope{ Hook, ShowHook, Observer.Shell };

			F.Click(K::StatusDetails);
			CHECK(Observer.Opened == 1);
			auto& Bar = F.Control<TStatusBar>("StatusBar");
			const auto R = Dcl::Detail::PixelBoundsToRect(Bar.GetPanelRect(3).value());
			NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2));
			CHECK(Observer.Opened == 2);
			CHECK(Observer.Visible && Observer.NoActivate && Observer.TextMatches && Observer.Closed);
			CHECK(F.Snapshot().GetDocument() == Snapshot.GetDocument() && F.Session().GetUndoCount() == Undo && F.Session().GetRedoCount() == Redo);
			CHECK(Access::Selected(*F.Shell) == Selection && Access::Path(*F.Shell) == Path && F.Draft("Geometry.clientWidth") == Draft &&
				F.Status() == Observer.Expected);
		}

		TFormValue Value(const TFormNode& Node, std::string_view Name)
		{
			for (const auto& Property : Node.Properties)
			{
				if (Property.Name == Name)
				{
					return Property.Value;
				}
			}
			throw std::logic_error("Missing test property.");
		}

		TFormClassCatalog Catalog()
		{
			const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
				&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(), &TActionList::StaticClass(),
				&TAction::StaticClass(), &TMainMenu::StaticClass(), &TContextMenu::StaticClass(), &TMenuItem::StaticClass(),
				&TImageList::StaticClass(), &TToolBar::StaticClass(), &TToolBarButton::StaticClass() };
			return TFormClassCatalog(Types);
		}

		void Write(const Fs::path& Path, const TFormDocument& Document)
		{
			Fs::remove(Path);
			SaveFormFile(Path, Document, Catalog());
		}

		void Open(TFixture& F, const Fs::path& Path)
		{
			F.Path(Path);
			F.Decide(TQuestionResult::DontSave);
			F.Click(K::Open);
			CHECK(!Access::QuestionPending(*F.Shell));
		}

		class TCatalogButton final : public TButton
		{
		public:
			explicit TCatalogButton(TConstructionKey Key)
				: TButton(Key)
			{
			}

			using TIdentityClass = TCatalogButton;

			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TCatalogButton", &TButton::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					return TClassDescriptor(StaticIdentity(), &TButton::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
				}();
				return Type;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}
		};

		void ComponentCatalog()
		{
			TClassRegistry Registry;
			RegisterWindowsClasses(Registry);
			TDesignerComponentCatalog Catalog(Registry, GetModuleHandleW(nullptr), TDesignerComponentCatalog::Builtins());
			CHECK(Catalog.GetRoot().Type == &TForm::StaticClass());
			CHECK(Catalog.Find("TDataModule").Type == &TDataModule::StaticClass() && !Catalog.Find("TDataModule").IsPlaceable());
			CHECK(!Catalog.GetRoot().IsPlaceable() && Catalog.Find("TComponent").IsPlaceable() && !Catalog.Find("TComponent").IsVisual());
			CHECK(Catalog.Find("TLabel").DisplayName == L"Label");
			CHECK(Catalog.Find("TContextMenu").IsPlaceable() && Catalog.Find("TContextMenu").TrayItem &&
				Catalog.Find("TContextMenu").DisplayName == L"Context Menu");
			CHECK(Catalog.Find("TMainMenu").IsPlaceable() && Catalog.Find("TMainMenu").TrayItem && !Catalog.Find("TMenuItem").IsPlaceable() &&
				!Catalog.Find("TMenuItem").TrayItem);
			CHECK(Catalog.Find("TActionList").IsPlaceable() && Catalog.Find("TActionList").TrayItem && !Catalog.Find("TAction").IsPlaceable() &&
				!Catalog.Find("TAction").TrayItem);
			for (std::size_t I = 0; I < Catalog.GetCount(); ++I)
			{
				const auto& E = Catalog.GetEntry(I);
				CHECK(E.Type->CanConstruct() && E.ImageIndex == I && Catalog.GetFormCatalog().Find(E.Type->GetName()) == E.Type);
				CHECK(FindResourceW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(E.IconResource), RT_GROUP_ICON));
			}
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Registry.GetClass(Registry.GetClassCount());
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Catalog.Find("UnknownCatalogClass");
				}));
			auto P = std::vector<TComponentPresentation>(TDesignerComponentCatalog::Builtins().begin(), TDesignerComponentCatalog::Builtins().end());
			P[0].ClassName = "Unregistered";
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TDesignerComponentCatalog Bad(Registry, GetModuleHandleW(nullptr), P);
				}));
			P[0] = TDesignerComponentCatalog::Builtins()[0];
			P[0].IconResource = 65535;
			CHECK(Throws<std::system_error>(
				[&]
				{
					TDesignerComponentCatalog Bad(Registry, GetModuleHandleW(nullptr), P);
				}));
			Registry.Register(TCatalogButton::StaticClass(), Dcl::MakeComponentFactory<TCatalogButton>());
			P.assign(TDesignerComponentCatalog::Builtins().begin(), TDesignerComponentCatalog::Builtins().end());
			P.push_back({ "TCatalogButton", L"Catalog button", L"Standard", 1, "CatalogButton", 110, L"Catalog button" });
			TDesignerComponentCatalog Extended(Registry, GetModuleHandleW(nullptr), P);
			const auto& Extra = Extended.Find("TCatalogButton");
			CHECK(Extended.GetCount() == Catalog.GetCount() + 1 && Extra.Type == &TCatalogButton::StaticClass() && Extra.IsVisual() &&
				Extra.IsPlaceable());
			CHECK(Extra.DisplayName == L"Catalog button" && Extra.NameSeed == "CatalogButton" &&
				Extended.GetFormCatalog().Find("TCatalogButton") == Extra.Type);
			CHECK(std::get<TChildGeometry>(std::get<TControlGeometry>(*Extra.Type->FindDefault("Geometry"))).Width == 80);
			TUiContext Ui;
			auto Object = Registry.Create("TCatalogButton", TConstructionContext(Ui));
			CHECK(Object && &Object->GetClassIdentity() == &Extra.Type->GetIdentity());
		}

#include "native_ranges_designer_tests.inc"
#include "reference_deletion_designer_tests.inc"

		struct TTrayDeliveryProbe
		{
			TFixture& Fixture;
			bool Called = false;

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& Probe = *reinterpret_cast<TTrayDeliveryProbe*>(Data);
				if (Message == LVM_SETITEMW && !Probe.Called)
				{
					Probe.Called = true;
					const auto Before = Probe.Fixture.Snapshot();
					const auto History = Probe.Fixture.Session().GetUndoCount();
					Probe.Fixture.Click(K::Delete);
					CHECK(Probe.Fixture.Snapshot().GetDocument() == Before.GetDocument() && Probe.Fixture.Session().GetUndoCount() == History);
				}
				if (Message == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Procedure, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void ToolboxDoubleClick()
		{
			TFixture F;
			auto& List = F.Control<TListView>("Toolbox");
			const auto Position = [&](std::string_view Id)
			{
				return std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Id), "Geometry")))
					.Position;
			};
			// The first press of a double-click selects the row; the second activates it.
			const auto DoubleClick = [&](std::string_view Class)
			{
				DesignerToolboxInput(*F.Shell, Class);
				const auto Window = List.GetHandle();
				int Index = 0;
				while (List.GetItems().Get(static_cast<std::size_t>(Index)).Key != Class)
					++Index;
				NativeSendMessage(Window, LVM_ENSUREVISIBLE, static_cast<WPARAM>(Index), FALSE);
				RECT Bounds{};
				Bounds.left = LVIR_LABEL;
				CHECK(NativeSendMessage(Window, LVM_GETITEMRECT, static_cast<WPARAM>(Index), reinterpret_cast<LPARAM>(&Bounds)));
				const auto Center = MAKELPARAM((Bounds.left + Bounds.right) / 2, (Bounds.top + Bounds.bottom) / 2);
				CHECK(PostMessageW(Window, WM_LBUTTONUP, 0, Center));
				NativeSendMessage(Window, WM_LBUTTONDBLCLK, MK_LBUTTON, Center);
				MSG Up{};
				if (PeekMessageW(&Up, Window, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE))
					DispatchMessageW(&Up);
				Access::Settle(*F.Shell);
			};
			const auto History = F.Session().GetUndoCount();
			List.SetGroupCollapsed("#all", false);
			DoubleClick("#all:TPanel");
			const auto Panel = Access::Selected(*F.Shell);
			CHECK(Node(F.Snapshot().GetDocument(), Panel).Class == "TPanel" && Node(F.Snapshot().GetDocument(), Panel).Parent.Id == F.Root());
			DoubleClick("TButton");
			const auto Button = Access::Selected(*F.Shell);
			CHECK(Node(F.Snapshot().GetDocument(), Button).Parent.Id == Panel && (Position(Button) == Dcl::TLogicalPoint{ 12, 12 }));
			CHECK(F.Session().GetUndoCount() == History + 2 && List.GetSelectedKey() == "#pointer");
		}

		void Toolbox()
		{
			TFixture F;
			auto& List = F.Control<TListView>("Toolbox");
			auto& Tray = F.Control<TListView>("ComponentTray");
			CHECK(List.GetSelectedKey() == "#pointer");
			const auto& Catalog = Access::Catalog(*F.Shell);
			std::size_t Expected = 1;
			for (std::size_t Index = 0; Index < Catalog.GetCount(); ++Index)
			{
				const auto& Entry = Catalog.GetEntry(Index);
				if (Entry.IsPlaceable())
				{
					CHECK(!Entry.Tags.empty() && !Entry.Keywords.empty());
					CHECK(List.FindItem(Entry.Type->GetName()) != nullptr);
					CHECK(List.FindItem("#all:" + std::string(Entry.Type->GetName())) != nullptr);
					Expected += 2;
				}
			}
			CHECK(List.GetItems().GetCount() == Expected && List.GetItems().Get(0).Key == "#pointer");
			const std::array<std::wstring_view, 12> Pages{ L"All Components", L"Common Controls", L"Containers", L"Menus & Toolbars", L"Data & Grids",
				L"Components", L"Printing", L"Dialogs", L"Windows 10", L"Ribbon", L"Gestures", L"Legacy" };
			CHECK(std::ranges::equal(List.GetGroups().GetValues(), Pages, {}, &TListViewGroup::Text));
			for (const auto& Page : List.GetGroups().GetValues())
				CHECK(Page.Collapsible && List.GetGroupCollapsed(Page.Key) == (Page.Key == "#all"));
			auto& Filter = F.Control<TSearchBox>("ToolboxFilter");
			List.SetGroupCollapsed("page:Printing", true);
			Filter.SetText(L" SLIDER  #NuM ");
			const auto* Slider = List.FindItem("TTrackBar");
			CHECK(Slider && Slider->Annotation == L"· slider" && Slider->ToolTip.find(L"#Numbers") != std::wstring::npos);
			CHECK(!List.FindItem("TNumberBox"));
			DesignerToolboxInput(*F.Shell, "TTrackBar");
			auto& Tags = F.Control<TLinkLabel>("ToolboxTags");
			NMLINK Click{};
			Click.hdr = { Tags.GetHandle(), Tags.GetControlId(), NM_CLICK };
			Click.item.iLink = 1;
			NativeSendMessage(Tags.GetParent()->GetHandle(), WM_NOTIFY, Click.hdr.idFrom, reinterpret_cast<LPARAM>(&Click));
			CHECK(Filter.GetText() == L"#Numbers" && List.FindItem("TNumberBox"));
			Filter.SetText(L"#cont");
			CHECK(List.FindItem("TPanel") && !List.FindItem("TTrackBar"));
			Filter.SetText(L"#non NOTIFY icon");
			CHECK(List.FindItem("TTrayIcon") && !List.FindItem("TImageList"));
			CHECK(!F.Control<TPanel>("ToolboxDetails").GetVisible());
			Filter.SetText(L"dialog");
			CHECK(List.FindItem("#all:TPrintDialog") && List.FindItem("TPrintDialog") && List.FindItem("TFileOpenDialog"));
			CHECK(!List.FindItem("TButton") && !List.GetGroupCollapsed(List.FindItem("#all:TPrintDialog")->GroupKey));
			Filter.SetText(L"");
			CHECK(List.GetGroupCollapsed("#all") && List.GetGroupCollapsed("page:Printing") && List.FindItem("TButton"));
			for (auto Name : { "PlaceButton", "CancelPlacement", "PlacementState", "RetryPreview", "Identity" })
				CHECK(!F.Shell->FindComponent(Name));
			const auto Initial = F.Snapshot();
			const auto History = F.Session().GetUndoCount();
			const auto Activate = [&](std::string_view Class)
			{
				DesignerToolboxInput(*F.Shell, Class);
				NativeSendMessage(List.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
				NativeSendMessage(List.GetHandle(), WM_KEYUP, VK_RETURN, 0);
				Access::Settle(*F.Shell);
			};
			Activate("TPanel");
			const auto Panel = Access::Selected(*F.Shell);
			auto P = Node(F.Snapshot().GetDocument(), Panel);
			CHECK(P.Class == "TPanel" && P.Parent.Id == F.Root() && P.Name == "Panel1");
			CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(P, "Geometry"))).Position.X == 12 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(P, "Geometry"))).Position.Y == 12);
			CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(P, "Geometry"))).Width.value() == 200 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(P, "Geometry"))).Height.value() == 100);
			CHECK(List.GetSelectedKey() == "#pointer" && F.Session().GetUndoCount() == History + 1);
			CHECK(List.GetFocusedKey() == "#pointer");
			const std::string FirstComponentKey(List.GetItems().Get(1).Key);
			const auto ResetDocument = F.Snapshot();
			const auto ResetHistory = F.Session().GetUndoCount();
			NativeSendMessage(List.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
			NativeSendMessage(List.GetHandle(), WM_KEYUP, VK_DOWN, 0);
			CHECK(List.GetSelectedKey() == FirstComponentKey && Access::Armed(*F.Shell) == FirstComponentKey);
			CHECK(F.Snapshot().GetDocument() == ResetDocument.GetDocument() && F.Session().GetUndoCount() == ResetHistory);
			F.Click(K::Pointer);
			Activate("TButton");
			const auto Button = Access::Selected(*F.Shell);
			auto B = Node(F.Snapshot().GetDocument(), Button);
			CHECK(B.Parent.Id == Panel && std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(B, "Geometry"))).Position.X == 12 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(B, "Geometry"))).Width.value() == 80 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(B, "Geometry"))).Height.value() == 24);
			Activate("TLabel");
			const auto Label = Access::Selected(*F.Shell);
			auto L = Node(F.Snapshot().GetDocument(), Label);
			CHECK(L.Parent.Id == Panel && L.Class == "TLabel" &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(L, "Geometry"))).Position.X == 24 &&
				std::get<std::string>(Value(L, "Caption")) == "Label");
			CHECK(F.Session().GetUndoCount() == History + 3 && List.GetSelectedKey() == "#pointer");
			const auto Placed = F.Snapshot();
			F.Click(K::Undo);
			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 3);
			F.Click(K::Redo);
			CHECK(F.Snapshot().GetDocument() == Placed.GetDocument());
			Activate("TComponent");
			const auto Data = Access::Selected(*F.Shell);
			auto N = Node(F.Snapshot().GetDocument(), Data);
			CHECK(N.Class == "TComponent" && !N.HasParent && N.Properties.empty());
			CHECK(Tray.GetItems().GetCount() == 1 && Tray.GetItems().Get(0).Key == Data && Tray.GetSelectedKey() == Data);
			F.Select(Button);
			CHECK(Tray.GetSelectedKey().empty());
			SetFocus(Tray.GetHandle());

			NativeSendMessage(Tray.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
			NativeSendMessage(Tray.GetHandle(), WM_KEYUP, VK_HOME, 0);
			CHECK(Access::Selected(*F.Shell) == Data && Tray.GetSelectedKey() == Data);
			TTrayDeliveryProbe Delivery{ F };
			CHECK(SetWindowSubclass(Tray.GetHandle(), TTrayDeliveryProbe::Procedure, 0xDC9, reinterpret_cast<DWORD_PTR>(&Delivery)));
			auto Rename = F.Session().BeginEdit("Tray rename");
			Rename.Rename(Data, "DataRenamed");
			CHECK(F.Session().Commit(std::move(Rename)));
			CHECK(Tray.GetItems().Get(0).Key == Data && Tray.GetItems().Get(0).Text == L"DataRenamed" && Tray.GetSelectedKey() == Data);
			CHECK(RemoveWindowSubclass(Tray.GetHandle(), TTrayDeliveryProbe::Procedure, 0xDC9) && Delivery.Called);
			auto& DeleteAction = RequireComponent<TAction>(RequireComponent<TActionList>(*F.Shell, "Commands"), "Delete");
			const auto DeleteId = NativeSendMessage(F.Shell->GetHandle(), QueryToolbarCommandId, static_cast<WPARAM>(K::Delete), 0);
			CHECK(DeleteAction.GetEnabled() &&
				(NativeSendMessage(F.Control<TToolBar>("Toolbar").GetHandle(), TB_GETSTATE, DeleteId, 0) & TBSTATE_ENABLED));
			const auto BeforeDelete = F.Snapshot();
			const auto DeleteHistory = F.Session().GetUndoCount();
			F.Click(K::Delete);
			CHECK(Tray.GetItems().GetCount() == 0 && F.Session().GetUndoCount() == DeleteHistory + 1);
			CHECK(std::none_of(F.Snapshot().GetDocument().GetData().Nodes.begin(), F.Snapshot().GetDocument().GetData().Nodes.end(),
				[&](const auto& Item)
				{
					return Item.Id == Data;
				}));
			F.Click(K::Undo);
			CHECK(Tray.GetItems().GetCount() == 1 && Tray.GetItems().Get(0).Key == Data && F.Snapshot().GetDocument() == BeforeDelete.GetDocument());
			DesignerToolboxInput(*F.Shell, "TButton");
			CHECK(List.GetSelectedKey() == "TButton");
			F.Click(K::Pointer);
			CHECK(List.GetSelectedKey() == "#pointer");
			F.Select(Button);
			F.Type("Geometry.width", L"bad");
			const auto Before = F.Snapshot();
			DesignerToolboxInput(*F.Shell, "#pointer");
			const auto Window = List.GetHandle();
			NativeSendMessage(Window, WM_KEYDOWN, VK_DOWN, 0);
			NativeSendMessage(Window, WM_KEYUP, VK_DOWN, 0);
			CHECK(List.GetSelectedKey() == FirstComponentKey && Access::Armed(*F.Shell) == FirstComponentKey &&
				F.Snapshot().GetDocument() == Before.GetDocument() && F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit());
			const auto RejectedHistory = F.Session().GetUndoCount();
			F.Pointer(F.Root(), 45, 55);
			CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == RejectedHistory &&
				Access::Armed(*F.Shell) == FirstComponentKey);
			F.Click(K::Pointer);
			CHECK(Access::Armed(*F.Shell).empty() && F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit());
			F.Cancel();
			const auto ProjectionHistory = F.Session().GetUndoCount();
			const auto ProjectionDocument = F.Snapshot().GetDocument();
			F.Session().Select(std::array<std::string_view, 2>{ Button, Data });
			Access::Settle(*F.Shell);
			CHECK(F.Session().GetSelection().size() == 2 && F.Session().GetSelection().back() == Data && Tray.GetSelectedKey() == Data &&
				!Access::Scene(*F.Shell).Eligible);
			CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Name"));
			F.Session().Select(std::array<std::string_view, 2>{ Data, Button });
			Access::Settle(*F.Shell);
			CHECK(F.Session().GetSelection().size() == 2 && F.Session().GetSelection().back() == Button && Tray.GetSelectedKey().empty());
			F.Click(K::ToggleTray);
			CHECK(!Access::Tool(*F.Shell, 3).GetVisible());
			F.Session().Select(std::array<std::string_view, 1>{ Data });
			CHECK(Tray.GetSelectedKey() == Data && !Access::Tool(*F.Shell, 3).GetVisible());
			F.Click(K::ToggleTray);
			Access::Settle(*F.Shell);
			CHECK(Access::Tool(*F.Shell, 3).GetVisible() && Tray.GetSelectedKey() == Data);
			CHECK(F.Snapshot().GetDocument() == ProjectionDocument && F.Session().GetUndoCount() == ProjectionHistory);
			auto OwnerEdit = F.Session().BeginEdit("Nested tray owner");
			OwnerEdit.MoveOwner(Data, Panel);
			CHECK(F.Session().Commit(std::move(OwnerEdit)));
			Access::Settle(*F.Shell);
			CHECK(Tray.GetItems().GetCount() == 1 && Tray.GetItems().Get(0).Key == Data && Tray.GetSelectedKey() == Data);
			CHECK(std::find(Node(F.Snapshot().GetDocument(), Panel).Components.begin(), Node(F.Snapshot().GetDocument(), Panel).Components.end(),
					  Data) != Node(F.Snapshot().GetDocument(), Panel).Components.end());
			F.Click(K::Undo);
			CHECK(F.Snapshot().GetDocument() == ProjectionDocument && Tray.GetSelectedKey() == Data);
			F.Select(Button);
			Access::Settle(*F.Shell);
			const bool Ready = NativeSendMessage(F.Shell->GetHandle(), QueryCommandReady, 0, 0) != 0;
			const bool Enabled = List.GetEnabled() && IsWindowEnabled(List.GetHandle());
			if (!Ready || !Enabled)
				Access::PrintListGateState(*F.Shell);
			CHECK(Ready && Enabled);
			if (!Ready || !Enabled)
				throw TScenarioFailure{};
			try
			{
				DesignerToolboxInput(*F.Shell, "TButton");
			}
			catch (...)
			{
				Access::PrintListGateState(*F.Shell);
				throw;
			}
			F.Type("Geometry.width", L"invalid tray draft");
			const auto TrayRejected = F.Snapshot();
			const auto TrayHistory = F.Session().GetUndoCount();
			SetFocus(Tray.GetHandle());

			NativeSendMessage(Tray.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
			NativeSendMessage(Tray.GetHandle(), WM_KEYUP, VK_HOME, 0);
			CHECK(F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit() && Tray.GetSelectedKey().empty() &&
				F.Session().GetSelection().back() == Button);
			CHECK(F.Snapshot().GetDocument() == TrayRejected.GetDocument() && F.Session().GetUndoCount() == TrayHistory);
			F.Cancel();
			DesignerToolboxInput(*F.Shell, "TButton");
			F.Type("Geometry.width", L"121");
			const auto AcceptedHistory = F.Session().GetUndoCount();
			DesignerToolboxInput(*F.Shell, "TLabel");
			CHECK(F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit() &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Button), "Geometry")))
						.Width.value() != 121);
			CHECK(F.Session().GetUndoCount() == AcceptedHistory && List.GetSelectedKey() == "TLabel" && Access::Armed(*F.Shell) == "TLabel");
			F.Click(K::Pointer);
			CHECK(F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit());
			SetFocus(Tray.GetHandle());

			NativeSendMessage(Tray.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
			NativeSendMessage(Tray.GetHandle(), WM_KEYUP, VK_HOME, 0);
			CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit() &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Button), "Geometry")))
						.Width.value() == 121);
			CHECK(F.Session().GetUndoCount() == AcceptedHistory + 1 && Tray.GetSelectedKey() == Data && F.Session().GetSelection().back() == Data);
			F.Select(Button);
			DesignerToolboxInput(*F.Shell, "TComponent");
			auto& RootVisual = *Access::Preview(*F.Shell).GetReference<TForm>(F.Root()).Get();
			CHECK(NativeSendMessage(RootVisual.GetHandle(), WM_SETCURSOR, reinterpret_cast<WPARAM>(RootVisual.GetHandle()),
					  MAKELPARAM(HTCLIENT, WM_MOUSEMOVE)) == TRUE &&
				GetCursor() == LoadCursorW(nullptr, IDC_CROSS));
			const auto CanvasHistory = F.Session().GetUndoCount();
			F.Pointer(F.Root(), 250, 150);
			Access::Settle(*F.Shell);
			const auto CanvasData = Access::Selected(*F.Shell);
			const auto CanvasPlaced = F.Snapshot();
			CHECK(Node(CanvasPlaced.GetDocument(), CanvasData).Class == "TComponent" && !Node(CanvasPlaced.GetDocument(), CanvasData).HasParent &&
				Node(CanvasPlaced.GetDocument(), CanvasData).Properties.empty());
			CHECK(F.Session().GetUndoCount() == CanvasHistory + 1 && List.GetSelectedKey() == "#pointer" && Tray.GetSelectedKey() == CanvasData);
			CHECK(NativeSendMessage(Access::Preview(*F.Shell).GetReference<TForm>(F.Root()).Get()->GetHandle(), WM_SETCURSOR,
					  reinterpret_cast<WPARAM>(Access::Preview(*F.Shell).GetReference<TForm>(F.Root()).Get()->GetHandle()),
					  MAKELPARAM(HTCLIENT, WM_MOUSEMOVE)) == TRUE &&
				GetCursor() == LoadCursorW(nullptr, IDC_ARROW));
			F.Click(K::Undo);
			CHECK(!Tray.FindItem(CanvasData));
			F.Click(K::Redo);
			CHECK(F.Snapshot().GetDocument() == CanvasPlaced.GetDocument() && Tray.GetSelectedKey() == CanvasData);
			const auto BlankDocument = F.Snapshot();
			const auto BlankHistory = F.Session().GetUndoCount();
			DesignerTrayBackgroundInput(*F.Shell);
			CHECK(F.Snapshot().GetDocument() == BlankDocument.GetDocument() && F.Session().GetUndoCount() == BlankHistory &&
				Tray.GetCurrentSelection().Keys.empty() && F.Session().GetSelection().empty());
			DesignerToolboxInput(*F.Shell, "TComponent");
			const auto TrayInsertHistory = F.Session().GetUndoCount();
			DesignerTrayBackgroundInput(*F.Shell);
			const auto TrayData = Access::Selected(*F.Shell);
			CHECK(TrayData != CanvasData && Tray.FindItem(TrayData) && F.Session().GetUndoCount() == TrayInsertHistory + 1 &&
				List.GetSelectedKey() == "#pointer");
			const auto TrayPlaced = F.Snapshot();
			F.Click(K::Undo);
			CHECK(!Tray.FindItem(TrayData));
			F.Click(K::Redo);
			CHECK(F.Snapshot().GetDocument() == TrayPlaced.GetDocument());
			Access::FailPreview(*F.Shell);
			F.Click(K::RetryPreview);
			CHECK(!Access::Preview(*F.Shell));
			DesignerToolboxInput(*F.Shell, "TButton");
			const auto Waiting = F.Snapshot();
			const auto WaitingHistory = F.Session().GetUndoCount();
			CHECK(Access::Armed(*F.Shell) == "TButton" && F.Status().find(L"Retry Preview") != std::wstring::npos);
			auto& ErrorText = F.Control<TTextEdit>("PreviewState");
			NativeSendMessage(ErrorText.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8));
			NativeSendMessage(ErrorText.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(8, 8));
			CHECK(Access::Armed(*F.Shell) == "TButton" && F.Snapshot().GetDocument() == Waiting.GetDocument() &&
				F.Session().GetUndoCount() == WaitingHistory);
			DesignerTrayBackgroundInput(*F.Shell);
			CHECK(Access::Armed(*F.Shell) == "TButton" && List.GetSelectedKey() == "TButton" &&
				F.Control<TStatusBar>("StatusBar").GetPanel(3).Kind == TStatusBarPanelKind::Error);
			CHECK(F.Snapshot().GetDocument() == Waiting.GetDocument() && F.Session().GetUndoCount() == WaitingHistory);
			F.Click(K::RetryPreview);
			CHECK(Access::Canvas(*F.Shell).IsViewActive() && Access::Armed(*F.Shell) == "TButton" && List.GetSelectedKey() == "TButton");
			F.Pointer(F.Root(), 25, 200);
			Access::Settle(*F.Shell);
			CHECK(F.Session().GetUndoCount() == WaitingHistory + 1 &&
				Node(F.Snapshot().GetDocument(), Access::Selected(*F.Shell)).Class == "TButton" && List.GetSelectedKey() == "#pointer");
			Access::FailPreview(*F.Shell);
			F.Click(K::RetryPreview);
			CHECK(!Access::Preview(*F.Shell));
			DesignerToolboxInput(*F.Shell, "TComponent");
			const auto UnavailableHistory = F.Session().GetUndoCount();
			DesignerTrayBackgroundInput(*F.Shell);
			const auto UnavailableData = Access::Selected(*F.Shell);
			CHECK(Tray.FindItem(UnavailableData) && F.Session().GetUndoCount() == UnavailableHistory + 1 &&
				!Node(F.Snapshot().GetDocument(), UnavailableData).HasParent);
			CHECK(List.GetSelectedKey() == "#pointer");
			F.Click(K::Copy);
			CHECK(TTestClipboardScope::Current->Present);
			Access::FailPreview(*F.Shell);
			F.Click(K::RetryPreview);
			CHECK(!Access::Preview(*F.Shell));
			const auto PasteWithoutPreview = F.Session().GetUndoCount();
			F.Click(K::Paste);
			CHECK(F.Session().GetUndoCount() == PasteWithoutPreview + 1 && !Node(F.Snapshot().GetDocument(), Access::Selected(*F.Shell)).HasParent);
			TTestClipboardScope::Current->Clear();
			F.Click(K::RetryPreview);
			CHECK(Access::Canvas(*F.Shell).IsViewActive());
			CHECK(!F.App.GetLastException());
		}

#include "designer_context_tests.inc"
#include "designer_clipboard_tests.inc"

		void Workflow()
		{
			TFixture F;
			const auto LayoutOperands = [&](const char* Stage)
			{
				const auto Geometry = std::get<TFormGeometry>(F.Shell->GetGeometry());
				RECT Client{}, Outer{};
				const auto Window = F.Shell->GetHandle();
				const auto ClientOk = GetClientRect(Window, &Client), OuterOk = GetWindowRect(Window, &Outer);
				const auto Stamp = Dcl::Detail::TCommandTestAccess::ObservePending(*F.Shell);
				const auto Native = Dcl::Detail::TLayoutTestAccess::FailureState(*F.Shell);
				const auto Menu = F.Shell->GetMainMenu();
				std::printf(
					"WORKFLOW_LAYOUT_OPERANDS stage=%s window=%p restorations=%u restore_pending=%d native_layout_pending=%d state_pending=%d state_queued=%d state_active=%d generation=%llu canonical_position=%d,%d canonical_client=%d,%d client_ok=%d client=%ld,%ld,%ld,%ld outer_ok=%d outer=%ld,%ld,%ld,%ld menu=%p attached=%p command_revision=%llu command_epoch=%llu command_pending=%d command_failed=%d\n",
					Stage, Window, Access::LayoutRestorations(*F.Shell), Access::RestorationPending(*F.Shell), F.Shell->GetLayoutPending(),
					Native.Pending, Native.Queued, Native.Active, static_cast<unsigned long long>(Native.NativeGeneration),
					Geometry.DesktopPosition.X, Geometry.DesktopPosition.Y, Geometry.ClientSize.Width, Geometry.ClientSize.Height, ClientOk,
					Client.left, Client.top, Client.right, Client.bottom, OuterOk, Outer.left, Outer.top, Outer.right, Outer.bottom,
					Menu ? Menu.Get()->GetHandle() : nullptr, GetMenu(Window), static_cast<unsigned long long>(Stamp.Revision),
					static_cast<unsigned long long>(Stamp.Epoch), Stamp.Pending, Stamp.Failed);
				std::fflush(stdout);
			};

			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1 && F.Session().IsContentModified());
			CHECK(Access::Canvas(*F.Shell).IsViewActive() &&
				NativeSendMessage(F.Control<TTreeView>("Components").GetHandle(), TVM_GETCOUNT, 0, 0) == 1);
			F.Place();
			const auto ButtonId = Access::Selected(*F.Shell);
			const auto Placed = F.Snapshot();
			const auto& Button = Node(Placed.GetDocument(), ButtonId);
			CHECK(Button.Class == "TButton" && Button.Parent.Id == F.Root());
			CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Button, "Geometry"))).Position.X == 25 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Button, "Geometry"))).Position.Y == 35);
			CHECK(Placed.GetDocument().GetData().Nodes[0].Components.back() == ButtonId);
			LayoutOperands("before-Name");
			F.Type("Name", L"AcceptButton");
			LayoutOperands("after-Name");
			LayoutOperands("before-Caption");
			F.Type("Caption", L"Accept ✓ 😀");
			LayoutOperands("after-Caption");
			LayoutOperands("before-Geometry.width");
			F.Type("Geometry.width", L"135");
			LayoutOperands("after-Geometry.width");
			LayoutOperands("before-Geometry.height");
			F.Type("Geometry.height", L"32");
			LayoutOperands("after-Geometry.height");
			LayoutOperands("before-OnClick");
			F.Type("OnClick", L"OnAccept");
			LayoutOperands("after-OnClick");
			const auto Before = F.Session().GetUndoCount();
			const auto LayoutBefore = Access::LayoutRestorations(*F.Shell);
			LayoutOperands("before-commit");
			F.Commit();
			LayoutOperands("after-commit");
			CHECK(Access::LayoutRestorations(*F.Shell) == LayoutBefore);
			CHECK(!Access::RestorationPending(*F.Shell));
			CHECK(!F.Shell->GetLayoutPending());
			CHECK(Access::LayoutRestorations(*F.Shell) == LayoutBefore && !Access::RestorationPending(*F.Shell) && !F.Shell->GetLayoutPending());
			CHECK(F.Session().GetUndoCount() == Before + 1);
			const auto Edited = F.Snapshot();
			CHECK(Node(Edited.GetDocument(), ButtonId).Name == "AcceptButton");
			CHECK(Node(Edited.GetDocument(), ButtonId).Events == std::vector<TFormEvent>{ TFormEvent("OnClick", "OnAccept") });
			auto& PreviewButton = *Access::Preview(*F.Shell).GetReference<TButton>(ButtonId).Get();
			CHECK(PreviewButton.GetMode() == TCreationMode::Design);
			CHECK(PreviewButton.GetOnClick().GetBindingKind() == TEventBindingKind::Empty && !PreviewButton.GetOnClick().GetReceiver());
			CHECK(Node(Access::Preview(*F.Shell).GetSource(), ButtonId).Events == std::vector<TFormEvent>{ TFormEvent("OnClick", "OnAccept") });
			NativeSendMessage(PreviewButton.GetHandle(), BM_CLICK, 0, 0);
			CHECK(F.Snapshot().GetDocument() == Edited.GetDocument() && !F.App.GetLastException());
			F.Select(F.Root());
			CHECK(Access::Selected(*F.Shell) == F.Root());
			F.Pointer(ButtonId, 10, 10);
			CHECK(Access::Selected(*F.Shell) == ButtonId);
			F.Click(K::Undo);
			CHECK(Node(F.Snapshot().GetDocument(), ButtonId).Name == "AcceptButton" && Node(F.Snapshot().GetDocument(), ButtonId).Events.empty());
			F.Click(K::Redo);
			CHECK(F.Snapshot().GetDocument() == Edited.GetDocument());
			const auto Path = Directory / L"workflow-✓.dclForm";
			Fs::remove(Path);
			F.Path(Path);
			F.Click(K::Save);
			CHECK(!F.Session().IsContentModified() && Access::Path(*F.Shell) == Fs::absolute(Path));
			CHECK(ReadFormFile(Path, Catalog()) == Edited.GetDocument());
			F.Click(K::Delete);
			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1);
			CHECK(Access::Selected(*F.Shell) == F.Root());
			F.Click(K::Undo);
			CHECK(F.Snapshot().GetDocument() == Edited.GetDocument() && !F.Session().IsContentModified());
			F.Click(K::New);
			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1 && Access::Path(*F.Shell).empty());
			Open(F, Path);
			CHECK(F.Snapshot().GetDocument() == Edited.GetDocument() && !F.Session().IsContentModified());
			F.Select(ButtonId);
			CHECK(F.Draft("OnClick") == L"OnAccept");
			DesignerToolboxInput(*F.Shell, "TButton");
			F.Click(K::Pointer);
			F.Pointer(F.Root(), 80, 80);
			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 2);
			CHECK(!F.App.GetLastException());
			CHECK(!IsWindowVisible(F.Shell->GetHandle()));
			F.Select(F.Root());
			auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
			const auto Choose = [&](std::string_view Name, std::wstring_view Token)
			{
				Access::InspectorPage(*F.Shell, false);
				const auto Key = "property:" + std::string(Name);
				CHECK(Grid.SelectRow(Key) && Grid.BeginEdit());
				const auto Choices = Grid.ResolveChoices(Key);
				const auto At = std::find_if(Choices.begin(), Choices.end(),
					[&](const auto& C)
					{
						return C.Token == Token;
					});
				CHECK(At != Choices.end());
				if (At == Choices.end())
					throw TScenarioFailure{};
				auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
				Combo.SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
				NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
				CHECK(!Grid.HasPendingEdit());
				Access::Settle(*F.Shell);
			};
			const auto AuthoredBefore = F.Snapshot();
			const auto AuthoredHistory = F.Session().GetUndoCount();
			Choose("BorderStyle", L"1");
			Choose("Placement", L"1");
			const std::wstring ButtonToken(ButtonId.begin(), ButtonId.end());
			Choose("DefaultButton", ButtonToken);
			Choose("CancelButton", ButtonToken);
			Choose("ActiveControl", ButtonToken);
			CHECK(F.Session().GetUndoCount() == AuthoredHistory + 5);
			auto& RootPreview = Access::Preview(*F.Shell).GetRoot();
			CHECK(RootPreview.GetBorderStyle() == TFormBorderStyle::Dialog && RootPreview.GetPlacement() == TFormPlacement::CenterOwner);
			CHECK(RootPreview.GetActiveControl().Get() == Access::Preview(*F.Shell).GetReference<TButton>(ButtonId).Get());
			CHECK(RootPreview.GetDefaultButton().Get() == Access::Preview(*F.Shell).GetReference<TButton>(ButtonId).Get() &&
				RootPreview.GetCancelButton().GetIdentity() == RootPreview.GetDefaultButton().GetIdentity());
			const auto Authored = F.Snapshot();
			F.Click(K::Undo);
			F.Click(K::Redo);
			CHECK(F.Snapshot().GetDocument() == Authored.GetDocument());
			F.Click(K::Save);
			CHECK(ReadFormFile(Path, Catalog()) == Authored.GetDocument());
			F.Click(K::New);
			Open(F, Path);
			CHECK(F.Snapshot().GetDocument() == Authored.GetDocument() && !F.Session().IsContentModified());
			CHECK(Node(F.Snapshot().GetDocument(), ButtonId).Events == Node(AuthoredBefore.GetDocument(), ButtonId).Events);
			F.Select(ButtonId);
			F.Click(K::Delete);
			CHECK(F.Snapshot().GetDocument() == Authored.GetDocument());
			F.Select(F.Root());
			Choose("DefaultButton", L"");
			Choose("CancelButton", L"");
			Choose("ActiveControl", L"");
			F.Select(ButtonId);
			F.Click(K::Delete);
			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1);
			F.Click(K::Undo);
			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 2);
			F.Click(K::Undo);
			F.Click(K::Undo);
			F.Click(K::Undo);
			CHECK(F.Snapshot().GetDocument() == Authored.GetDocument() && !F.Session().IsContentModified());
			ClipboardWorkflow(F);
			ContextWorkflow(F);
		}

		void Inspector()
		{
			TFixture F;
			F.Place();
			const auto Id = Access::Selected(*F.Shell);
			const auto Before = F.Snapshot();
			const auto History = F.Session().GetUndoCount();
			F.Type("Geometry.width", L"12oops");
			F.Commit();
			CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
			CHECK(F.Draft("Geometry.width") == L"12oops" && F.Status().find(L"Width") != std::wstring::npos);
			F.Select(F.Root());
			CHECK(Access::Selected(*F.Shell) == Id &&
				F.Control<TTreeView>("Components").GetSelectedNode().GetIdentity() == Access::BrowserNode(*F.Shell, Id).GetIdentity());
			F.Click(K::New);
			CHECK(!Access::QuestionPending(*F.Shell) && F.Snapshot().GetDocument() == Before.GetDocument());
			F.Click(K::Undo);
			CHECK(F.Session().GetUndoCount() == History);
			F.Pointer(F.Root(), 3, 3);
			CHECK(Access::Selected(*F.Shell) == Id);
			F.Cancel();
			CHECK(F.Draft("Caption") == L"Button");
			for (const auto& [Field, Text] :
				std::array<std::pair<std::string_view, std::wstring>, 5>{ std::pair<std::string_view, std::wstring>{ "Geometry.width", L"-1" },
					{ "Geometry.x", L"2147483648" }, { "Geometry.width", L" 12" }, { "Name", L"bad name" }, { "OnClick", std::wstring(257, L'x') } })
			{
				F.Type(Field, Text);
				F.Commit();
				CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
				F.Cancel();
			}
			Access::InspectorPage(*F.Shell, false);
			F.Edit("Caption").SelectAll();
			NativeSendMessage(F.Edit("Caption").GetHandle(), WM_CHAR, 0xd800, 0);
			F.Commit();
			CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
			CHECK(F.Status().find(L"Caption") != std::wstring::npos);
			F.Cancel();
			F.Type("Caption", L"applied before selection");
			F.Select(F.Root());
			CHECK(Access::Selected(*F.Shell) == F.Root());
			CHECK(std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Id), "Caption")) == "applied before selection");
			F.Type("Name", L"RenamedRoot");
			F.Type("Geometry.clientWidth", L"420");
			F.Commit();
			CHECK(Node(F.Snapshot().GetDocument(), F.Root()).Name == "RenamedRoot");
			const auto& Root = Access::Preview(*F.Shell).GetRoot();
			const auto RootGeometry = std::get<TFormGeometry>(Root.GetGeometry());
			RECT RootClient{};
			CHECK(GetClientRect(Root.GetHandle(), &RootClient) && RootGeometry.ClientSize.Width == 420 &&
				RootClient.right == LogicalToPixels(RootGeometry.ClientSize, Root.GetWindowDpi().value()).Width);
			const auto Toolbar = F.Control<TToolBar>("Toolbar").GetHandle();
			const auto ToolbarDeleteId = NativeSendMessage(F.Shell->GetHandle(), QueryToolbarCommandId, static_cast<WPARAM>(K::Delete), 0);
			auto& DeleteItem = Access::MenuItem(*F.Shell, K::Delete);
			auto& Commands = F.Control<TActionList>("Commands");
			auto& DeleteAction = RequireComponent<TAction>(Commands, "Delete");
			const auto RootStateBefore = F.Snapshot();
			const auto RootHistoryBefore = F.Session().GetUndoCount();
			const auto RootSelectionBefore = std::string(Access::Selected(*F.Shell));
			const auto RootStatusBefore = F.Status();
			const auto MenuState = [&]
			{
				return DeleteItem.CanExecute();
			};
			const auto ToolbarState = NativeSendMessage(Toolbar, TB_GETSTATE, ToolbarDeleteId, 0);
			const auto InstalledMenuState = MenuState();
			const auto ObserveRootCommand = [&](const char* Phase)
			{
				std::printf(
					"INSPECTOR_ROOT_COMMAND_BOUNDARY phase=%s action_id=%u action_enabled=%d toolbar_state=%lld menu_enabled=%d status=[%ls] fatal=%d document_same=%d history=%zu/%zu selected=[%s]/[%s]%c",
					Phase, unsigned(DeleteAction.GetActionId()), DeleteAction.GetEnabled(),
					static_cast<long long>(NativeSendMessage(Toolbar, TB_GETSTATE, ToolbarDeleteId, 0)), MenuState(), F.Status().c_str(),
					F.App.GetLastException() != nullptr, F.Snapshot().GetDocument() == RootStateBefore.GetDocument(), F.Session().GetUndoCount(),
					RootHistoryBefore, std::string(Access::Selected(*F.Shell)).c_str(), RootSelectionBefore.c_str(), 10);
			};
			ObserveRootCommand("before-raw");
			CHECK(!DeleteAction.GetEnabled() && !(ToolbarState & TBSTATE_ENABLED) && !InstalledMenuState);
			CHECK(!DeleteItem.Execute());
			ObserveRootCommand("after-raw");
			CHECK(F.Status() == RootStatusBefore && F.Snapshot().GetDocument() == RootStateBefore.GetDocument());
			CHECK(F.Session().GetUndoCount() == RootHistoryBefore && Access::Selected(*F.Shell) == RootSelectionBefore && !F.App.GetLastException());
			CHECK(NativeSendMessage(Toolbar, TB_GETSTATE, ToolbarDeleteId, 0) == ToolbarState && MenuState() == InstalledMenuState &&
				!DeleteAction.GetEnabled());
			const auto Executed = Commands.Execute(DeleteAction.GetActionId());
			ObserveRootCommand("after-public-action");
			CHECK(!Executed && F.Status().find(L"root") != std::wstring::npos && !F.App.GetLastException());
			CHECK(F.Snapshot().GetDocument() == RootStateBefore.GetDocument() && F.Snapshot().GetDocument().GetData().Nodes.size() == 2);
			CHECK(F.Session().GetUndoCount() == RootHistoryBefore && Access::Selected(*F.Shell) == RootSelectionBefore);
			if (!Failures)
				std::puts("INSPECTOR_ROOT_COMMAND disabled_native_quiet=1 public_action_refusal=1 model_history_selection_unchanged=1 fatal=0");
			const auto Path = Directory / L"pending-open-same-path.dclForm";
			Fs::remove(Path);
			F.Path(Path);
			F.Click(K::Save);
			F.Type("Caption", L"Saved before same-path Open");
			F.Commit();
			const auto BeforeOpen = F.Snapshot();
			F.Decide(TQuestionResult::Save);
			F.Click(K::Open);
			CHECK(F.Snapshot().GetDocument() == BeforeOpen.GetDocument() && !F.Session().IsContentModified());
			CHECK(ReadFormFile(Path, Catalog()) == BeforeOpen.GetDocument());
			auto& Description = F.Control<TTextEdit>("DescriptionText");
			auto& DescriptionPane = F.Control<TPanel>("DescriptionBody");
			MINMAXINFO BeforeHelp{}, AfterHelp{};
			NativeSendMessage(F.Shell->GetHandle(), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&BeforeHelp));
			const auto CheckHelpWidth = [&]
			{
				RECT Pane{}, Client{}, Window{};
				CHECK(GetClientRect(DescriptionPane.GetHandle(), &Pane) && GetClientRect(Description.GetHandle(), &Client) &&
					GetWindowRect(Description.GetHandle(), &Window));
				const auto ScrollWidth = (GetWindowLongPtrW(Description.GetHandle(), GWL_STYLE) & WS_VSCROLL)
					? GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(Description.GetHandle()))
					: 0;
				const auto PanePadding = DescriptionPane.GetPadding();
				const auto PaneDpi = static_cast<int>(GetDpiForWindow(DescriptionPane.GetHandle()));
				const auto ContentWidth = Pane.right - MulDiv(PanePadding.Left, PaneDpi, 96) - MulDiv(PanePadding.Right, PaneDpi, 96);
				CHECK(Description.GetNativeBounds().value().Width == ContentWidth);
				CHECK(Window.right - Window.left == ContentWidth);
				CHECK(Client.right == ContentWidth - ScrollWidth);
			};
			std::wstring Help;
			for (unsigned I = 0; I < 30; ++I)
				Help += L"A longer description wraps across the full pane and remains available by scrolling.\r\n";
			Description.SetText(Help);
			CheckHelpWidth();
			SCROLLINFO HelpScroll{ sizeof(HelpScroll), SIF_ALL };
			CHECK(GetScrollInfo(Description.GetHandle(), SB_VERT, &HelpScroll));
			CHECK(HelpScroll.nMax - HelpScroll.nMin + 1 > static_cast<int>(HelpScroll.nPage));
			NativeSendMessage(F.Shell->GetHandle(), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&AfterHelp));
			CHECK(BeforeHelp.ptMinTrackSize.x == AfterHelp.ptMinTrackSize.x && BeforeHelp.ptMinTrackSize.y == AfterHelp.ptMinTrackSize.y);
			Description.SetText(L"Short");
			CheckHelpWidth();
			F.Select(Id);
			auto& Properties = F.Control<TPropertyGrid>("PropertiesGrid");
			auto& Events = F.Control<TPropertyGrid>("EventsGrid");
			CHECK(Properties.FindRow("property:Name") && Properties.FindRow("property:Owner")->ReadOnly &&
				Properties.FindRow("property:Parent")->ReadOnly && !Properties.FindRow("property:ControlId"));
			const TPropertyGridRow* PreviousRoot = nullptr;
			std::vector<std::string> GeometryFields;
			for (std::size_t I = 0; I < Properties.GetRowCount(); ++I)
			{
				const auto& Row = Properties.GetRow(I);
				if (Row.Parent.empty())
				{
					if (PreviousRoot)
						CHECK(CompareStringOrdinal(PreviousRoot->Name.data(), static_cast<int>(PreviousRoot->Name.size()), Row.Name.data(),
								  static_cast<int>(Row.Name.size()), TRUE) != CSTR_GREATER_THAN);
					PreviousRoot = &Row;
				}
				else if (Row.Parent == "property:Geometry")
				{
					GeometryFields.push_back(Row.Key);
				}
			}
			CHECK((GeometryFields ==
				std::vector<std::string>{ "property:Geometry.height", "property:Geometry.width", "property:Geometry.x", "property:Geometry.y" }));
			const auto CheckButtonEvents = [&]
			{
				std::size_t Expected = 0;
				for (auto* Type = &TButton::StaticClass(); Type; Type = Type->GetBase())
				{
					for (const auto& Event : Type->GetDeclaredEvents())
					{
						CHECK(Events.FindRow("event:" + std::string(Event.GetName())));
						++Expected;
					}
				}
				std::size_t EventRows = 0;
				for (std::size_t I = 0; I < Events.GetRowCount(); ++I)
				{
					if (Events.GetRow(I).Key.starts_with("event:"))
					{
						++EventRows;
					}
				}
				CHECK(EventRows == Expected);
			};
			CheckButtonEvents();
			CHECK(Properties.FindRow("property:Owner")->Value.find(L"[") == std::wstring::npos &&
				Properties.FindRow("property:Parent")->Value.find(L"[") == std::wstring::npos);
			auto Duplicate = F.Session().BeginEdit("Reject duplicate form name");
			CHECK(Throws<TFormError>(
				[&]
				{
					Duplicate.Insert("TComponent", F.Root(), {}, Node(F.Snapshot().GetDocument(), F.Root()).Name, false);
					(void)Duplicate.Validate();
				}));
			Access::InspectorPage(*F.Shell, false);
			const auto InvalidBefore = F.Snapshot();
			const auto InvalidHistory = F.Session().GetUndoCount();
			F.Type("Geometry.width", L"bad width");
			Access::InspectorPage(*F.Shell, true);
			CHECK(F.Control<TLabel>("DescriptionLabel").GetCaption() == L"Width" && !Description.GetText().starts_with(L"Width: ") &&
				Description.GetText().find(L"\nWidth: ") == std::wstring_view::npos);
			CHECK(!Access::InspectorEvents(*F.Shell) && Properties.HasPendingEdit() && F.Draft("Geometry.width") == L"bad width" &&
				F.Snapshot().GetDocument() == InvalidBefore.GetDocument());
			auto& Selector = F.Control<TComboBox>("ComponentSelector");
			const auto SelectorOld = Selector.GetSelectedIndex();
			NativeSendMessage(Selector.GetHandle(), CB_SETCURSEL, 0, 0);
			NativeSendMessage(GetParent(Selector.GetHandle()), WM_COMMAND, MAKEWPARAM(Selector.GetControlId(), CBN_SELCHANGE),
				reinterpret_cast<LPARAM>(Selector.GetHandle()));
			CHECK(Selector.GetSelectedIndex() == SelectorOld && Access::Selected(*F.Shell) == Id && F.Session().GetUndoCount() == InvalidHistory);
			auto* InvalidEdit = Properties.GetEditControl();
			SetFocus(InvalidEdit->GetHandle());
			CHECK(GetFocus() == InvalidEdit->GetHandle());
			SetFocus(F.Control<TTreeView>("Components").GetHandle());
			MSG FocusMessage{};
			while (PeekMessageW(&FocusMessage, Properties.GetHandle(), WM_APP + 0x4E0, WM_APP + 0x4E0, PM_REMOVE))
				DispatchMessageW(&FocusMessage);
			CHECK(!IsWindowVisible(F.Shell->GetHandle()) && Properties.HasPendingEdit() &&
				GetFocus() == F.Control<TTreeView>("Components").GetHandle() && F.Draft("Geometry.width") == L"bad width");
			F.Cancel();
			const auto FocusHistory = F.Session().GetUndoCount();
			F.Type("Geometry.width", L"141");
			SetFocus(Properties.GetEditControl()->GetHandle());
			CHECK(GetFocus() == Properties.GetEditControl()->GetHandle());
			SetFocus(F.Control<TTreeView>("Components").GetHandle());
			while (PeekMessageW(&FocusMessage, Properties.GetHandle(), WM_APP + 0x4E0, WM_APP + 0x4E0, PM_REMOVE))
				DispatchMessageW(&FocusMessage);
			CHECK(!Properties.HasPendingEdit() && F.Session().GetUndoCount() == FocusHistory + 1 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Id), "Geometry")))
						.Width.value() == 141);
			F.Type("Caption", L"property before page switch");
			Access::InspectorPage(*F.Shell, true);
			CHECK(Access::InspectorEvents(*F.Shell) && !Properties.HasPendingEdit() &&
				std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Id), "Caption")) == "property before page switch");
			Access::InspectorPage(*F.Shell, false);
			CHECK(Properties.SelectRow("property:Geometry.width"));
			Properties.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 250, 90 });
			CHECK(Properties.SetScrollOffset(50));
			const auto Offset = Properties.GetScrollOffset();
			const auto RowHeight = Properties.GetRowHeightPixels().value();
			const auto SelectedRow = std::string(Properties.GetSelectedKey());
			const auto RetentionReceipt = [&](const char* Phase)
			{
				SCROLLINFO Native{ sizeof(Native), SIF_ALL };
				RECT Client{};
				CHECK(GetScrollInfo(Properties.GetHandle(), SB_VERT, &Native) && GetClientRect(Properties.GetHandle(), &Client));
				std::fprintf(stderr,
					"INSPECTOR_RETENTION phase=%s selected=[%s] expected_selected=[%s] offset=%d expected_offset=%d native_scroll=%d native_range=%d,%d native_page=%u row_height=%d expected_height=%d client=%ld,%ld rows=%zu geometry_expanded=%d caption=[%ls]\n",
					Phase, std::string(Properties.GetSelectedKey()).c_str(), SelectedRow.c_str(), Properties.GetScrollOffset(), Offset, Native.nPos,
					Native.nMin, Native.nMax, Native.nPage, Properties.GetRowHeightPixels().value(), RowHeight, Client.right, Client.bottom,
					Properties.GetRowCount(), Properties.FindRow("property:Geometry")->Expanded,
					Properties.FindRow("property:Caption")->Value.c_str());
				for (std::size_t I = 0; I < Properties.GetRowCount(); ++I)
				{
					const auto& Row = Properties.GetRow(I);
					std::fprintf(stderr, "INSPECTOR_RETENTION_ROW phase=%s index=%zu key=[%s] parent=[%s] expanded=%d\n", Phase, I, Row.Key.c_str(),
						Row.Parent.c_str(), Row.Expanded);
				}
			};
			RetentionReceipt("before");
			auto External = F.Session().BeginEdit("External caption");
			External.SetProperties(Id, std::array{ TFormProperty{ "Caption", std::string("external") } });
			CHECK(F.Session().Commit(std::move(External)));
			RetentionReceipt("external");
			CHECK(Properties.GetSelectedKey() == SelectedRow && Properties.GetScrollOffset() == Offset &&
				Properties.GetRowHeightPixels().value() == RowHeight && Properties.FindRow("property:Caption")->Value == L"external");
			const bool Undone = F.Session().Undo();
			RetentionReceipt("undo");
			CHECK(Undone && Properties.GetSelectedKey() == SelectedRow && Properties.GetScrollOffset() == Offset &&
				Properties.FindRow("property:Caption")->Value == L"property before page switch");
			CHECK(F.Session().Redo());
			F.Type("Caption", L"retained external draft");
			auto& DraftEditor = dynamic_cast<TTextEdit&>(*Properties.GetEditControl());
			DraftEditor.SetSelection({ 2, 6 });
			auto Other = F.Session().BeginEdit("External height");
			Other.SetProperties(Id,
				std::array{ TFormProperty("Geometry",
					[&]
					{
						auto Geometry =
							std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Id), "Geometry")));
						Geometry.Height = 42;
						return Dcl::TControlGeometry{ Geometry };
					}()) });
			CHECK(F.Session().Commit(std::move(Other)));
			CHECK(Properties.HasPendingEdit() && F.Draft("Caption") == L"retained external draft" &&
				(DraftEditor.GetSelection() == TTextSelection{ 2, 6 }));
			auto Changed = F.Session().BeginEdit("External edited value");
			Changed.SetProperties(Id, std::array{ TFormProperty{ "Caption", std::string("changed externally") } });
			CHECK(F.Session().Commit(std::move(Changed)));
			CHECK(!Properties.HasPendingEdit() && F.Draft("Caption") == L"changed externally" &&
				F.Status().find(L"discarded") != std::wstring::npos &&
				F.Control<TTextEdit>("DescriptionText").GetCaption().find(L"discarded") != std::wstring::npos);
			auto Add = F.Session().BeginEdit("Second selection target");
			const auto Second = Add.Insert("TButton", F.Root(), F.Root(), "SecondButton", false,
				std::array{ TFormProperty("Geometry",
					[&]
					{
						auto Geometry =
							std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
						Geometry.Width = 170;
						return Dcl::TControlGeometry{ Geometry };
					}()) });
			CHECK(F.Session().Commit(std::move(Add)));
			const std::array<std::string_view, 2> Multiple{ Id, Second };
			F.Session().Select(Multiple);
			CHECK(F.Session().GetSelection().size() == 2 && Properties.FindRow("property:Geometry.width")->Mixed &&
				!Properties.FindRow("property:Name"));
			CheckButtonEvents();
			const auto MultiHistory = F.Session().GetUndoCount();
			F.Type("Geometry.width", L"155");
			auto* WidthEditor = Properties.GetEditControl();
			SetFocus(WidthEditor->GetHandle());
			CHECK(Properties.SetPropertyNameFilter(L"width") && Properties.GetRowRect("property:Geometry.width") &&
				!Properties.GetRowRect("property:Caption"));
			CHECK(Properties.GetEditControl() == WidthEditor && F.Draft("Geometry.width") == L"155" && F.Session().GetUndoCount() == MultiHistory);
			CHECK(Properties.SetPropertyNameFilter(L"") && Properties.GetEditControl() == WidthEditor && GetFocus() == WidthEditor->GetHandle());
			CHECK(Properties.GetSelectedKey() == "property:Geometry.width" && F.Draft("Geometry.width") == L"155");
			F.Commit();
			CHECK(F.Session().GetUndoCount() == MultiHistory + 1 && !Properties.FindRow("property:Geometry.width")->Mixed &&
				Properties.FindRow("property:Geometry.width")->Value == L"155");
			CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Id), "Geometry")))
						.Width.value() == 155 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Second), "Geometry")))
						.Width.value() == 155);
			F.Type("OnClick", L"SharedClick");
			F.Commit();
			CHECK(Node(F.Snapshot().GetDocument(), Id).Events == Node(F.Snapshot().GetDocument(), Second).Events);
			CHECK(F.Session().Undo() && Events.FindRow("event:OnClick")->Value.empty());
			CHECK(F.Session().Redo());
			const auto MultiBefore = F.Snapshot();
			const auto MultiBeforeHistory = F.Session().GetUndoCount();
			F.Type("Geometry.width", L"-1");
			F.Commit();
			CHECK(F.Snapshot().GetDocument() == MultiBefore.GetDocument() && F.Session().GetUndoCount() == MultiBeforeHistory &&
				Properties.HasPendingEdit());
			F.Cancel();
			F.Session().Select({});
			CHECK(Properties.GetRowCount() == 0 && Events.GetRowCount() == 0 && !Properties.Enabled && !Events.Enabled &&
				Access::Selected(*F.Shell).empty());
			auto DataEdit = F.Session().BeginEdit("Nonvisual events class");
			const auto Data = DataEdit.Insert("TComponent", F.Root(), {}, "DataEvents", false);
			CHECK(F.Session().Commit(std::move(DataEdit)));
			CHECK(Events.GetRowCount() == 0 && Events.GetCaption().find(L"No events") != std::wstring_view::npos);
			F.Select(Id);
			F.Type("Caption", L"deleted target draft");
			auto Delete = F.Session().BeginEdit("Remove edited target");
			Delete.Delete(std::array<std::string_view, 1>{ Id });
			CHECK(F.Session().Commit(std::move(Delete)));
			CHECK(!Properties.HasPendingEdit() && F.Status().find(L"discarded") != std::wstring::npos && Access::Selected(*F.Shell) != Id &&
				!F.App.GetLastException());
			static_cast<void>(Data);
		}

		template<class T>
		struct TQuestionCom
		{
			T* Value = nullptr;

			~TQuestionCom()
			{
				if (Value)
					Value->Release();
			}

			T* operator->() const
			{
				return Value;
			}
		};

		struct TQuestionString
		{
			BSTR Value = nullptr;

			~TQuestionString()
			{
				SysFreeString(Value);
			}
		};

		void QuestionHr(HRESULT Result, const char* Operation)
		{
			std::printf("QUESTION_UIA_HRESULT operation=%s hr=%08lx\n", Operation, static_cast<unsigned long>(Result));
			if (FAILED(Result))
				throw std::system_error(Result, std::system_category(), Operation);
		}

		struct TNativeQuestionProof
		{
			HWND Owner = nullptr, Window = nullptr, ActualOwner = nullptr;
			unsigned Created = 0, Interactions = 0;
			bool Queued = false, Visible = false, Disabled = false;
			std::array<unsigned, 3> Buttons{};
			std::array<BOOL, 3> Enabled{}, Focused{};
			std::exception_ptr Error;
			inline static TNativeQuestionProof* Active = nullptr;

			static void CreatedActor(HWND Window, const TQuestionOptions& Options)
			{
				auto& P = *Active;
				P.Window = Window;
				++P.Created;
				CHECK(Options.Default == TQuestionResult::Save);
				CHECK(GetWindow(Window, GW_OWNER) == P.Owner);
				if (!SetWindowSubclass(Window, Procedure, 0x7F01, reinterpret_cast<DWORD_PTR>(&P)))
					throw std::runtime_error("Question proof observer setup failed.");
			}

			void ReadButtons(HWND Dialog)
			{
				TQuestionCom<IUIAutomation> Uia;
				QuestionHr(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Uia.Value)), "create");
				TQuestionCom<IUIAutomationElement> Root;
				QuestionHr(Uia->ElementFromHandle(Dialog, &Root.Value), "root");
				VARIANT Type{};
				Type.vt = VT_I4;
				Type.lVal = UIA_ButtonControlTypeId;
				TQuestionCom<IUIAutomationCondition> Condition;
				QuestionHr(Uia->CreatePropertyCondition(UIA_ControlTypePropertyId, Type, &Condition.Value), "button condition");
				TQuestionCom<IUIAutomationElementArray> Elements;
				QuestionHr(Root->FindAll(TreeScope_Descendants, Condition.Value, &Elements.Value), "button subtree");
				int Count = 0;
				QuestionHr(Elements->get_Length(&Count), "count");
				const std::array<std::wstring_view, 3> Expected{ L"Save", L"Don't Save", L"Cancel" };
				for (int I = 0; I < Count; ++I)
				{
					TQuestionCom<IUIAutomationElement> Element;
					QuestionHr(Elements->GetElement(I, &Element.Value), "element");
					TQuestionString Name;
					QuestionHr(Element->get_CurrentName(&Name.Value), "name");
					std::wstring Text;
					if (Name.Value)
						Text.assign(Name.Value, SysStringLen(Name.Value));
					BOOL IsEnabled = FALSE, HasFocus = FALSE;
					QuestionHr(Element->get_CurrentIsEnabled(&IsEnabled), "enabled");
					QuestionHr(Element->get_CurrentHasKeyboardFocus(&HasFocus), "focus");
					std::printf("QUESTION_UIA_BUTTON index=%d name=[%ls] enabled=%d keyboard_focus=%d\n", I, Text.c_str(), IsEnabled, HasFocus);
					for (std::size_t J = 0; J < Expected.size(); ++J)
						if (Text == Expected[J])
						{
							++Buttons[J];
							Enabled[J] = IsEnabled;
							Focused[J] = HasFocus;
						}
				}
				for (std::size_t J = 0; J < Expected.size(); ++J)
				{
					CHECK(Buttons[J] == 1);
					CHECK(Enabled[J]);
				}
				CHECK(Focused[0]);
				CHECK(!Focused[1]);
				CHECK(!Focused[2]);
			}

			static LRESULT CALLBACK Procedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
			{
				auto& P = *reinterpret_cast<TNativeQuestionProof*>(Data);
				if (M == WM_APP + 0x7F01)
				{
					try
					{
						++P.Interactions;
						P.Visible = IsWindowVisible(Window) != FALSE;
						P.Disabled = !IsWindowEnabled(P.Owner);
						P.ActualOwner = GetWindow(Window, GW_OWNER);
						std::printf("QUESTION_NATIVE visible=%d owner_disabled=%d owner=%p expected_owner=%p\n", P.Visible, P.Disabled, P.ActualOwner,
							P.Owner);
						CHECK(P.Visible);
						CHECK(P.Disabled);
						CHECK(P.ActualOwner == P.Owner);
						P.ReadButtons(Window);
						SendMessageW(Window, TDM_CLICK_BUTTON, IDCANCEL, 0);
						PostQuitMessage(0x7F);
					}
					catch (...)
					{
						P.Error = std::current_exception();
						SendMessageW(Window, TDM_CLICK_BUTTON, IDCANCEL, 0);
					}
					return 0;
				}
				if (M == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Procedure, Id);
				const auto Result = DefSubclassProc(Window, M, W, L);
				const bool Show =
					(M == WM_SHOWWINDOW && W) || (M == WM_WINDOWPOSCHANGED && (reinterpret_cast<const WINDOWPOS*>(L)->flags & SWP_SHOWWINDOW));
				if (Show && !P.Queued && IsWindowVisible(Window))
				{
					P.Queued = true;
					if (!PostMessageW(Window, WM_APP + 0x7F01, 0, 0))
					{
						P.Error = std::make_exception_ptr(std::runtime_error("Question proof completion publication failed."));
						SendMessageW(Window, TDM_CLICK_BUTTON, IDCANCEL, 0);
					}
				}
				return Result;
			}
		};

		void NativeQuestionProof()
		{
			TFixture F;
			const auto Before = F.Snapshot();
			const auto History = F.Session().GetUndoCount();
			const auto Owner = F.Shell->GetHandle();
			CHECK(!IsWindowVisible(Owner));
			ShowWindow(Owner, SW_SHOWNOACTIVATE);
			TNativeQuestionProof Proof;
			Proof.Owner = Owner;
			TNativeQuestionProof::Active = &Proof;
			Detail::TQuestionTestAccess::Created(TNativeQuestionProof::CreatedActor);
			TQuestionOptions Options;
			Options.Content = L"Native Save / Don't Save / Cancel plumbing proof";
			TQuestionResult Result = TQuestionResult::Aborted;
			try
			{
				Result = AskSaveChanges(*F.Shell, Options);
			}
			catch (...)
			{
				ShowWindow(Owner, SW_HIDE);
				TNativeQuestionProof::Active = nullptr;
				throw;
			}
			TNativeQuestionProof::Active = nullptr;
			ShowWindow(Owner, SW_HIDE);
			if (Proof.Error)
				std::rethrow_exception(Proof.Error);
			MSG Quit{};
			CHECK(PeekMessageW(&Quit, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE) && Quit.wParam == 0x7F);
			CHECK(Result == TQuestionResult::Aborted);
			CHECK(Proof.Created == 1);
			CHECK(Proof.Interactions == 1);
			CHECK(Proof.Visible);
			CHECK(Proof.Disabled);
			CHECK(!IsWindow(Proof.Window));
			CHECK(IsWindowEnabled(Owner));
			CHECK(!F.Shell->GetDialogActive());
			CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History && !F.App.GetLastException());
			std::printf(
				"NATIVE_QUESTION created=%u interactions=%u native_visible=%d owner_disabled=%d owner_restored=%d result=%u outer_quit=%llu\n",
				Proof.Created, Proof.Interactions, Proof.Visible, Proof.Disabled, IsWindowEnabled(Owner), static_cast<unsigned>(Result),
				static_cast<unsigned long long>(Quit.wParam));
		}

		void AccessibilitySystemCloseRefusal()
		{
			TFixture F;
			F.Place();
			const auto InitialFailures = Failures;
			const auto Window = F.Shell->GetHandle();
			const auto Before = F.Snapshot();
			auto* Session = &F.Session();
			const auto History = F.Session().GetUndoCount();
			CHECK(F.Questions == 0 && F.Session().IsContentModified() && !IsWindowVisible(Window));
			DclTests::Windows::AccessibleSystemClose(
				*F.Shell,
				[&]
				{
					Access::Settle(*F.Shell);
				},
				false);
			CHECK(F.Questions == 1 && F.Shell->GetHandle() == Window && &F.Session() == Session);
			CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History);
			CHECK(F.Session().IsContentModified() && !Access::QuestionPending(*F.Shell) && !F.App.GetLastException());
			if (Failures == InitialFailures)
				std::puts("ACCESSIBILITY_SYSTEM_CLOSE_REFUSAL normal_dirty_document_cancel=1 same_root_session_document=1 refusal_once=1 hidden=1");
		}

		void Transitions()
		{
			TFixture F;
			F.Place();
			const auto Before = F.Snapshot();
			auto* Session = &F.Session();
			const auto Selection = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
			const auto History = F.Session().GetUndoCount();
			F.Click(K::New);
			CHECK(F.Questions == 1 && &F.Session() == Session && F.Snapshot().GetDocument() == Before.GetDocument());
			CHECK(std::ranges::equal(F.Session().GetSelection(), Selection) && F.Session().GetUndoCount() == History &&
				F.Session().IsContentModified());
			const auto Missing = Directory / L"missing-open.dclForm";
			Fs::remove(Missing);
			F.Path(Missing);
			F.Click(K::Open);
			CHECK(&F.Session() == Session && F.Snapshot().GetDocument() == Before.GetDocument() &&
				F.Status().find(L"CreateFileW") != std::wstring::npos);
			const auto Bad = Directory / L"malformed.dclForm";
			{
				std::ofstream File(Bad);
				File << "{malformed";
			}
			F.Path(Bad);
			F.Click(K::Open);
			CHECK(&F.Session() == Session && F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
			F.Click(K::New);
			CHECK(&F.Session() == Session);
			NativeSendMessage(F.Shell->GetHandle(), WM_CLOSE, 0, 0);
			Access::Settle(*F.Shell);
			CHECK(F.Shell->HandleAllocated() && &F.Session() == Session && F.Session().IsContentModified());
			const auto Retained = F.Snapshot();
			const auto SavedSlot = Detail::TEditingAccess::Get(F.Session()).Saved;
			const auto RetainedSelection = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
			const auto RetainedUndo = F.Session().GetUndoCount(), RetainedRedo = F.Session().GetRedoCount();
			const auto Keep = [&]
			{
				CHECK(&F.Snapshot().GetDocument() == &Retained.GetDocument() && F.Session().GetUndoCount() == RetainedUndo &&
					F.Session().GetRedoCount() == RetainedRedo && Detail::TEditingAccess::Get(F.Session()).Saved == SavedSlot &&
					std::ranges::equal(F.Session().GetSelection(), RetainedSelection) && !Access::QuestionPending(*F.Shell));
			};
			Access::SavePathDecision(*F.Shell,
				[]() -> std::optional<Fs::path>
				{
					return {};
				});
			F.Decide(TQuestionResult::Save);
			const auto CancelQuestions = F.Questions;
			F.Click(K::New);
			Keep();
			CHECK(F.Questions == CancelQuestions + 1);
			Access::SavePathDecision(*F.Shell,
				[]() -> std::optional<Fs::path>
				{
					throw std::system_error(ERROR_ACCESS_DENIED, std::system_category(), "test chooser failure");
				});
			F.Decide(TQuestionResult::Save);
			F.Click(K::New);
			Keep();
			CHECK(F.Status().find(L"system error 5") != std::wstring::npos);
			try
			{
				std::rethrow_exception(Access::OperationError(*F.Shell));
			}
			catch (const std::system_error& Error)
			{
				CHECK(Error.code() == std::error_code(ERROR_ACCESS_DENIED, std::system_category()) &&
					std::string_view(Error.what()).find("test chooser failure") != std::string_view::npos);
			}
			Access::SavePathDecision(*F.Shell,
				[&]() -> std::optional<Fs::path>
				{
					return F.DocumentFile;
				});
			const auto Blocked = Directory / L"blocked-transition-write.dclForm";
			Write(Blocked, Retained.GetDocument());
			F.Path(Blocked);
			const auto Held = CreateFileW(Blocked.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
			CHECK(Held != INVALID_HANDLE_VALUE);
			F.Decide(TQuestionResult::Save);
			F.Click(K::New);
			Keep();
			CHECK(F.Status().find(L"CreateFileW") != std::wstring::npos);
			CHECK(CloseHandle(Held) && ReadFormFile(Blocked, Catalog()) == Retained.GetDocument());
			Access::QuestionDecision(*F.Shell,
				[&](const TQuestionOptions&)
				{
					CHECK(!Access::Ready(*F.Shell));
					F.Type("Geometry.width", L"bad");
					return TQuestionResult::DontSave;
				});
			F.Click(K::New);
			Keep();
			CHECK(F.Grid("Geometry.width").HasPendingEdit());
			F.Cancel();
			Access::QuestionDecision(*F.Shell,
				[&](const TQuestionOptions&)
				{
					auto Edit = F.Session().BeginEdit("Change while question is open");
					Edit.SetProperties(Access::Selected(*F.Shell),
						std::array{ TFormProperty("Geometry",
							[&]
							{
								auto Geometry = std::get<Dcl::TChildGeometry>(
									std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Access::Selected(*F.Shell)), "Geometry")));
								Geometry.Position.X = 91;
								return Dcl::TControlGeometry{ Geometry };
							}()) });
					CHECK(F.Session().Commit(std::move(Edit)));
					return TQuestionResult::DontSave;
				});
			F.Click(K::New);
			CHECK(&F.Session() == Session && F.Session().GetUndoCount() == RetainedUndo + 1 && !Access::QuestionPending(*F.Shell));
			const auto Newer = F.Snapshot();
			unsigned Superseded = 0;
			Access::QuestionDecision(*F.Shell,
				[&](const TQuestionOptions&)
				{
					++Superseded;
					Access::CancelQuestion(*F.Shell);
					Access::QuestionDecision(*F.Shell,
						[&](const TQuestionOptions&)
						{
							++Superseded;
							return TQuestionResult::Cancel;
						});
					Access::ExecuteNew(*F.Shell);
					return TQuestionResult::DontSave;
				});
			F.Click(K::New);
			CHECK(Superseded == 2 && &F.Snapshot().GetDocument() == &Newer.GetDocument() && !Access::QuestionPending(*F.Shell));
			const auto ObsoletePath = Directory / L"obsolete-chooser-result.dclForm";
			Fs::remove(ObsoletePath);
			unsigned ChooserRequests = 0;
			Access::QuestionDecision(*F.Shell,
				[&](const TQuestionOptions&)
				{
					return ++ChooserRequests == 1 ? TQuestionResult::Save : TQuestionResult::Cancel;
				});
			Access::SavePathDecision(*F.Shell,
				[&]() -> std::optional<Fs::path>
				{
					Access::SupersedeNew(*F.Shell);
					return ObsoletePath;
				});
			F.Click(K::New);
			CHECK(ChooserRequests == 2 && !Fs::exists(ObsoletePath) && &F.Snapshot().GetDocument() == &Newer.GetDocument());
			Access::SavePathDecision(*F.Shell,
				[&]() -> std::optional<Fs::path>
				{
					return F.DocumentFile;
				});
			Access::QuestionDecision(*F.Shell,
				[&](const TQuestionOptions&)
				{
					++F.Questions;
					return std::exchange(F.Reply, TQuestionResult::Cancel);
				});
			const auto Saved = Directory / L"save-before-new.dclForm";
			Fs::remove(Saved);
			F.Path(Saved);
			F.Decide(TQuestionResult::Save);
			F.Click(K::New);
			CHECK(&F.Session() != Session && F.Snapshot().GetDocument().GetData().Nodes.size() == 1 &&
				ReadFormFile(Saved, Catalog()) == Newer.GetDocument());
			F.Decide(TQuestionResult::DontSave);
			F.Click(K::New);
			CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1 && F.Session().IsContentModified());
			NativeSendMessage(F.Shell->GetHandle(), WM_CLOSE, 0, 0);
			Access::Settle(*F.Shell);
			CHECK(F.Shell->HandleAllocated());
			F.Decide(TQuestionResult::DontSave);
			NativeSendMessage(F.Shell->GetHandle(), WM_CLOSE, 0, 0);
			Access::Settle(*F.Shell);
			CHECK(!F.Shell->HandleAllocated() && !Access::Canvas(*F.Shell).GetAttachedForm());
		}

		void Files()
		{
			TFixture F;
			F.Place();
			const auto Path = Directory / L"baseline.dclForm";
			Fs::remove(Path);
			F.Path(Path);
			F.Click(K::Save);
			const auto Saved = F.Snapshot();
			CHECK(!F.Session().IsContentModified());
			F.Type("Caption", L"new draft");
			F.Commit();
			const auto Held = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
			CHECK(Held != INVALID_HANDLE_VALUE);
			F.Click(K::Save);
			CHECK(F.Session().IsContentModified() && Access::Path(*F.Shell) == Fs::absolute(Path));
			CHECK(F.Status().find(L"CreateFileW") != std::wstring::npos && F.Status().find(L"baseline.dclForm") != std::wstring::npos);
			CHECK(CloseHandle(Held));
			CHECK(ReadFormFile(Path, Catalog()) == Saved.GetDocument());
			F.Click(K::Save);
			CHECK(!F.Session().IsContentModified());
			CHECK(ReadFormFile(Path, Catalog()) == F.Snapshot().GetDocument());
			F.Click(K::Undo);
			CHECK(F.Session().IsContentModified());
			F.Click(K::Redo);
			CHECK(!F.Session().IsContentModified() && !F.App.GetLastException());
			const auto Original = ReadFormFile(Path, Catalog());
			const auto As = Directory / L"save-as.dclForm";
			Fs::remove(As);
			F.Type("Caption", L"Committed by Save As");
			F.Path(As);
			F.Click(K::SaveAs);
			CHECK(Access::Path(*F.Shell) == Fs::absolute(As) && !F.Session().IsContentModified());
			CHECK(ReadFormFile(As, Catalog()) == F.Snapshot().GetDocument() && ReadFormFile(Path, Catalog()) == Original);
			CHECK(std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Access::Selected(*F.Shell)), "Caption")) == "Committed by Save As");
		}

		struct TResetCounter
		{
			unsigned Resets = 0;
		};

		LRESULT CALLBACK CountResets(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			if (M == CB_RESETCONTENT)
				++reinterpret_cast<TResetCounter*>(Data)->Resets;
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(Window, CountResets, Id);
			return DefSubclassProc(Window, M, W, L);
		}

		void Browser()
		{
			TFixture F;
			const auto Root = F.Root();
			auto Edit = F.Session().BeginEdit("Browser fixture");
			const auto Panel = Edit.Insert("TPanel", Root, Root, "Panel1", false);
			const auto Button = Edit.Insert("TButton", Root, Panel, "Button1", false);
			const auto Nonvisual = Edit.Insert("TComponent", Panel, {}, "Data1", false);
			CHECK(F.Session().Commit(std::move(Edit)));
			Access::Refresh(*F.Shell);
			Access::Settle(*F.Shell);
			const auto Node = Access::BrowserNode(*F.Shell, Button);
			const auto PanelNode = Access::BrowserNode(*F.Shell, Panel);
			CHECK(Node && PanelNode && Node.Get()->GetParentNode().GetIdentity() == Access::BrowserNode(*F.Shell, Root).GetIdentity());
			auto& Projection = F.Control<TComboBox>("BrowserProjection");
			const auto ChangeProjection = [&](std::size_t Index)
			{
				NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, Index, 0);
				NativeSendMessage(GetParent(Projection.GetHandle()), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE),
					reinterpret_cast<LPARAM>(Projection.GetHandle()));
			};
			const auto Before = F.Snapshot();
			const auto History = F.Session().GetUndoCount();
			ChangeProjection(1);
			CHECK(Access::BrowserNode(*F.Shell, Button).GetIdentity() == Node.GetIdentity());
			CHECK(Node.Get()->GetParentNode().GetIdentity() == PanelNode.GetIdentity());
			const auto Group = Access::BrowserNode(*F.Shell, Nonvisual).Get()->GetParentNode();
			CHECK(Group && Group.Get()->GetText() == L"Nonvisual");
			CHECK(F.Session().GetUndoCount() == History && &F.Snapshot().GetDocument() == &Before.GetDocument());
			F.Select(Nonvisual);
			CHECK(Access::Selected(*F.Shell) == Nonvisual && !Access::Scene(*F.Shell).Eligible);
			auto& Selector = F.Control<TComboBox>("ComponentSelector");
			const auto& Ids = Access::Ids(*F.Shell);
			const auto Index = static_cast<std::size_t>(std::find(Ids.begin(), Ids.end(), Button) - Ids.begin());
			NativeSendMessage(Selector.GetHandle(), CB_SETCURSEL, Index, 0);
			NativeSendMessage(GetParent(Selector.GetHandle()), WM_COMMAND, MAKEWPARAM(Selector.GetControlId(), CBN_SELCHANGE),
				reinterpret_cast<LPARAM>(Selector.GetHandle()));
			CHECK(Access::Selected(*F.Shell) == Button && F.Control<TTreeView>("Components").GetSelectedNode().GetIdentity() == Node.GetIdentity());
			F.Type("Geometry.width", L"invalid");
			F.Select(Root);
			CHECK(Access::Selected(*F.Shell) == Button && Selector.GetSelectedIndex() == Index);
			F.Cancel();
			TResetCounter Resets;
			CHECK(SetWindowSubclass(Selector.GetHandle(), CountResets, 0xDC8, reinterpret_cast<DWORD_PTR>(&Resets)));
			F.Select(Root);
			CHECK(Selector.GetSelectedIndex() == 0 && Selector.GetText() == Selector.GetItem(0));
			CHECK(NativeSendMessage(Selector.GetHandle(), CB_GETCURSEL, 0, 0) == 0);
			std::array<wchar_t, 512> SelectedText{};
			NativeSendMessage(Selector.GetHandle(), WM_GETTEXT, SelectedText.size(), reinterpret_cast<LPARAM>(SelectedText.data()));
			CHECK(std::wstring_view(SelectedText.data()) == Selector.GetItem(0) && Resets.Resets == 0);
			F.Select(Button);
			CHECK(Selector.GetSelectedIndex() == Index && Resets.Resets == 0);
			CHECK(RemoveWindowSubclass(Selector.GetHandle(), CountResets, 0xDC8));
			{
				auto& Browser = F.Control<TTreeView>("Components");
				TScopedKeyboardState Keyboard;
				const auto Keys = [&](bool Control = false, bool Shift = false)
				{
					std::array<BYTE, 256> State{};
					if (Control)
						State[VK_CONTROL] = State[VK_LCONTROL] = 0x80;
					if (Shift)
						State[VK_SHIFT] = State[VK_LSHIFT] = 0x80;
					Keyboard.Set(State);
				};
				const auto Item = [&](std::string_view Id)
				{
					const auto Ref = Access::BrowserNode(*F.Shell, Id);
					for (auto H = reinterpret_cast<HTREEITEM>(NativeSendMessage(Browser.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0)); H;
						H = reinterpret_cast<HTREEITEM>(
							NativeSendMessage(Browser.GetHandle(), TVM_GETNEXTITEM, TVGN_NEXTVISIBLE, reinterpret_cast<LPARAM>(H))))
					{
						TVITEMW Info{};
						Info.mask = TVIF_PARAM;
						Info.hItem = H;
						CHECK(NativeSendMessage(Browser.GetHandle(), TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Info)));
						if (static_cast<TComponentId>(Info.lParam) == Ref.GetIdentity())
							return H;
					}
					throw std::logic_error("Browser test item is outside the visible outline.");
				};
				const auto ClickNode = [&](std::string_view Id, WPARAM Modifiers = 0)
				{
					RECT Row{};
					*reinterpret_cast<HTREEITEM*>(&Row) = Item(Id);
					CHECK(NativeSendMessage(Browser.GetHandle(), TVM_GETITEMRECT, TRUE, reinterpret_cast<LPARAM>(&Row)));
					const auto Active = GetActiveWindow(), Focus = GetFocus();
					CHECK(!IsWindowVisible(F.Shell->GetHandle()));
					Keys();
					NativeSendMessage(
						Browser.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON | Modifiers, MAKELPARAM(Row.left + 2, (Row.top + Row.bottom) / 2));
					Access::Settle(*F.Shell);
					CHECK(GetActiveWindow() == Active && GetFocus() == Focus);
				};
				const auto Selected = [&]
				{
					return std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
				};
				const auto ViewBefore = F.Snapshot();
				const auto ViewHistory = F.Session().GetUndoCount();
				ClickNode(Button);
				ClickNode(Nonvisual, MK_CONTROL);
				CHECK(Selected() == std::vector<std::string>({ Button, Nonvisual }));
				CHECK(Browser.GetViewMarks().size() == 2);
				auto Whole = Access::PreparedScene(*F.Shell);
				CHECK(Whole.Marks.size() == 2 && Whole.Marks[0].Shape.Count > 0 && Whole.Marks[0].Shape.GripCount == 0 && Whole.Marks[1].Primary &&
					!Whole.Marks[1].Control && Whole.Cells.size() == Whole.Marks[0].Shape.Count);
				ClickNode(Button, MK_CONTROL);
				CHECK(Selected() == std::vector<std::string>({ Nonvisual }) && Browser.GetSelectedNode().GetIdentity() == Node.GetIdentity());
				const auto SetBefore = Selected();
				Keys(true);
				NativeSendMessage(Browser.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
				Access::Settle(*F.Shell);
				CHECK(Selected() == SetBefore && Browser.GetSelectedNode().GetIdentity() != Node.GetIdentity());
				const auto IndependentCaret = Browser.GetSelectedNode().GetIdentity();
				ChangeProjection(0);
				CHECK(Browser.GetSelectedNode().GetIdentity() == IndependentCaret && Selected() == SetBefore);
				ChangeProjection(1);
				CHECK(Browser.GetSelectedNode().GetIdentity() == IndependentCaret && Selected() == SetBefore);
				Keys(true);
				NativeSendMessage(Browser.GetHandle(), WM_KEYDOWN, VK_SPACE, 0);
				Access::Settle(*F.Shell);
				CHECK(Selected() != SetBefore);
				const auto BeforeCollapse = Selected();
				Keys(true);
				NativeSendMessage(Browser.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
				Keys();
				NativeSendMessage(Browser.GetHandle(), WM_KEYDOWN, VK_LEFT, 0);
				Access::Settle(*F.Shell);
				CHECK(Selected() == BeforeCollapse);
				CHECK(!Access::BrowserNode(*F.Shell, Root).Get()->GetExpanded());
				Access::RebuildBrowser(*F.Shell);
				CHECK(!Access::BrowserNode(*F.Shell, Root).Get()->GetExpanded());
				Access::BrowserNode(*F.Shell, Root).Get()->SetExpanded(true);
				ClickNode(Button);
				ClickNode(Nonvisual, MK_SHIFT);
				CHECK(Selected().size() >= 2 && Selected().back() == Nonvisual);
				const auto RangeSelection = Selected();
				CHECK(std::find(RangeSelection.begin(), RangeSelection.end(), Button) != RangeSelection.end());
				CHECK(&F.Snapshot().GetDocument() == &ViewBefore.GetDocument() && F.Session().GetUndoCount() == ViewHistory);
				F.Select(Button);
				Keys();
				std::puts(
					"7T_BROWSER_SELECTION native_click_ctrl_shift=1 keyboard_caret_toggle=1 durable_marks=1 nonvisual_primary_visual_outline=1 primary_legend=1 history_unchanged=1");
			}
			F.Type("Caption", L"draft across pages");
			F.Type("OnClick", L"ClickSymbol");
			CHECK(F.Draft("Caption") == L"draft across pages" && F.Session().GetUndoCount() == History + 1);
			Access::InspectorPage(*F.Shell, false);
			NativeSendMessage(F.Edit("Caption").GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
			Access::InspectorPage(*F.Shell, true);
			F.Select(Root);
			CHECK(Access::Selected(*F.Shell) == Button && F.Edit("Caption").GetEditStatus() == TTextEditStatus::Composing);
			Access::InspectorPage(*F.Shell, false);
			NativeSendMessage(F.Edit("Caption").GetHandle(), WM_IME_ENDCOMPOSITION, 0, 0);
			F.Cancel();
			auto Relationship = F.Session().BeginEdit("Relationships");
			Relationship.MoveOwner(Button, Panel);
			Relationship.SetParent(Button, Root);
			CHECK(F.Session().Commit(std::move(Relationship)));
			Access::Refresh(*F.Shell);
			Access::Settle(*F.Shell);
			CHECK(Access::BrowserNode(*F.Shell, Button).GetIdentity() == Node.GetIdentity() && !Node.Get()->GetParentNode().Get()->GetParentNode());
			ChangeProjection(0);
			CHECK(Node.Get()->GetParentNode().GetIdentity() == PanelNode.GetIdentity());
			F.Click(K::Undo);
			CHECK(Node.Get()->GetParentNode().GetIdentity() == Access::BrowserNode(*F.Shell, Root).GetIdentity());
			F.Click(K::Redo);
			CHECK(Node.Get()->GetParentNode().GetIdentity() == PanelNode.GetIdentity());
			const auto Current = F.Snapshot();
			const auto Selected = Access::Selected(*F.Shell);
			const auto CurrentHistory = F.Session().GetUndoCount();
			{
				Access::RebuildBrowser(*F.Shell);
			}

			CHECK(&F.Snapshot().GetDocument() == &Current.GetDocument() && F.Session().GetUndoCount() == CurrentHistory &&
				Access::Selected(*F.Shell) == Selected);
			Access::RebuildBrowser(*F.Shell);
			CHECK(!Access::BrowserStale(*F.Shell) && !Access::SelectorStale(*F.Shell) && Access::BrowserNode(*F.Shell, Button));
			TStatusPublicationObserver Publications(F.Control<TStatusBar>("StatusBar"));
			const auto RenameBefore = F.Snapshot();
			const auto RenameHistory = F.Session().GetUndoCount();
			const auto RenameErrors = Publications.Errors;
			const auto RenameReceipts = Access::DeferredReceipts(*F.Shell, TDeferredFailureSource::EditorPreview);
			auto Rename = F.Session().BeginEdit("Selector item replacement");
			Rename.Rename(Panel, "PanelRenamed");
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
			CHECK(F.Session().Commit(std::move(Rename)));
			auto RenamedExpected = RenameBefore.GetDocument();
			for (auto& N : RenamedExpected.GetData().Nodes)
				if (N.Id == Panel)
					N.Name = "PanelRenamed";
			CHECK(F.Snapshot().GetDocument() == RenamedExpected && &F.Snapshot().GetDocument() != &RenameBefore.GetDocument() &&
				F.Session().GetUndoCount() == RenameHistory + 1);
			CHECK(Access::Selected(*F.Shell) == Selected && F.Session().GetSelection().back() == Selected);
			CHECK(!Access::BrowserStale(*F.Shell) && Access::BrowserMapCount(*F.Shell) == F.Snapshot().GetDocument().GetData().Nodes.size());
			CHECK(!Access::SelectorStale(*F.Shell) && Selector.GetItemCount() == F.Snapshot().GetDocument().GetData().Nodes.size());
			Detail::TFormTestAccess::DeliverDeferred(*F.Shell);
			CHECK(Access::DeferredReceipts(*F.Shell, TDeferredFailureSource::EditorPreview) == RenameReceipts + 1 && F.App.GetLastDeferredFailure() &&
				F.App.GetLastDeferredFailure()->Source == TDeferredFailureSource::EditorPreview);
			CHECK(Access::PreviewMatchesSource(*F.Shell) && Access::Canvas(*F.Shell).IsViewActive());
			CHECK(Publications.Errors == RenameErrors + 1 && !Access::ModelErrorPending(*F.Shell) && !F.App.GetLastException());
			auto Recover = F.Session().BeginEdit("Ordinary notification recovers selector");
			Recover.Rename(Panel, "PanelRecovered");
			CHECK(F.Session().Commit(std::move(Recover)));
			CHECK(!Access::SelectorStale(*F.Shell) && Selector.GetItemCount() == F.Snapshot().GetDocument().GetData().Nodes.size() &&
				Publications.Errors == RenameErrors + 1);
			CHECK(F.Control<TStatusBar>("StatusBar").GetPanel(3).Kind == TStatusBarPanelKind::Information &&
				F.Status() == Wide(DclTests::DesignerShell::Node(F.Snapshot().GetDocument(), Selected).Name) + L" selected.");
			CHECK(NativeSendMessage(F.Control<TStatusBar>("StatusBar").GetHandle(), SB_GETICON, 3, 0) != 0);
			const auto InsertBefore = F.Snapshot();
			const auto InsertHistory = F.Session().GetUndoCount();
			const auto InsertErrors = Publications.Errors;
			const auto InsertReceipts = Access::DeferredReceipts(*F.Shell, TDeferredFailureSource::EditorPreview);
			auto Insert = F.Session().BeginEdit("Partial browser reconciliation");
			const auto Added = Insert.Insert("TComponent", Root, {}, "PendingView", false);
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
			CHECK(F.Session().Commit(std::move(Insert)));
			const auto Target = F.Snapshot();
			CHECK(&Target.GetDocument() != &InsertBefore.GetDocument() && F.Session().GetUndoCount() == InsertHistory + 1 &&
				Target.GetDocument().GetData().Nodes.size() == InsertBefore.GetDocument().GetData().Nodes.size() + 1);
			CHECK(DclTests::DesignerShell::Node(Target.GetDocument(), Added).Name == "PendingView" &&
				DclTests::DesignerShell::Node(Target.GetDocument(), Root).Components.back() == Added);
			CHECK(!Access::BrowserStale(*F.Shell) && F.Control<TTreeView>("Components").GetRootCount() != 0 &&
				Access::BrowserMapCount(*F.Shell) == Target.GetDocument().GetData().Nodes.size() && Access::BrowserNode(*F.Shell, Added));
			CHECK(!Access::BrowserFailure(*F.Shell));
			Detail::TFormTestAccess::DeliverDeferred(*F.Shell);
			CHECK(Access::DeferredReceipts(*F.Shell, TDeferredFailureSource::EditorPreview) == InsertReceipts + 1 && F.App.GetLastDeferredFailure() &&
				F.App.GetLastDeferredFailure()->Source == TDeferredFailureSource::EditorPreview);
			CHECK(Access::PreviewMatchesSource(*F.Shell) && Access::Canvas(*F.Shell).IsViewActive());
			CHECK(!Access::SelectorStale(*F.Shell) && Selector.GetItemCount() == Target.GetDocument().GetData().Nodes.size());
			CHECK(&F.Snapshot().GetDocument() == &Target.GetDocument() && Access::Selected(*F.Shell) == Added &&
				F.Session().GetSelection().back() == Added);
			CHECK(Publications.Errors == InsertErrors + 1 && !Access::ModelErrorPending(*F.Shell) && !F.App.GetLastException());
			F.Click(K::Pointer);
			const auto LaterStatus = F.Status();
			const auto LaterKind = F.Control<TStatusBar>("StatusBar").GetPanel(3).Kind;
			const auto LaterIcon = NativeSendMessage(F.Control<TStatusBar>("StatusBar").GetHandle(), SB_GETICON, 3, 0);
			CHECK(LaterKind == TStatusBarPanelKind::Information && LaterIcon != 0 && LaterStatus == L"Pointer selected.");
			auto Next = F.Session().BeginEdit("Ordinary notification recovers tree");
			Next.Rename(Added, "PublishedView");
			CHECK(F.Session().Commit(std::move(Next)));
			CHECK(!Access::BrowserStale(*F.Shell) && Access::BrowserNode(*F.Shell, Added) &&
				Access::BrowserMapCount(*F.Shell) == F.Snapshot().GetDocument().GetData().Nodes.size());
			CHECK(!Access::BrowserFailure(*F.Shell));
			CHECK(NativeSendMessage(F.Control<TTreeView>("Components").GetHandle(), TVM_GETCOUNT, 0, 0) ==
				static_cast<LRESULT>(F.Snapshot().GetDocument().GetData().Nodes.size()));
			CHECK(Access::Selected(*F.Shell) == Added && Publications.Errors == InsertErrors + 1);
			CHECK(F.Status() == L"PublishedView selected." &&
				F.Control<TStatusBar>("StatusBar").GetPanel(3).Kind == TStatusBarPanelKind::Information &&
				NativeSendMessage(F.Control<TStatusBar>("StatusBar").GetHandle(), SB_GETICON, 3, 0) != 0);
			CHECK(!F.App.GetLastException());
		}

		struct TPopulationProbe
		{
			TFixture& Fixture;
			bool Called = false;
		};

		LRESULT CALLBACK DuringPopulation(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Probe = *reinterpret_cast<TPopulationProbe*>(Data);
			if (Message == WM_SETREDRAW && !WParam && !Probe.Called)
			{
				Probe.Called = true;
				Probe.Fixture.Click(K::New);
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, DuringPopulation, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void Preview()
		{
			TFixture F;
			F.Place();
			const auto Id = Access::Selected(*F.Shell);
			const auto Old = Access::Preview(*F.Shell).GetReference(Id);
			const auto ErrorLayout = Access::LayoutRestorations(*F.Shell);
			Access::FailPreview(*F.Shell);
			F.Type("Caption", L"model still commits");
			F.Commit();
			CHECK(std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Id), "Caption")) == "model still commits");
			CHECK(!Old && !Access::Canvas(*F.Shell).IsViewActive() && !Access::Preview(*F.Shell));
			Access::Settle(*F.Shell);
			CHECK(Access::LayoutRestorations(*F.Shell) == ErrorLayout + 1);
			CHECK(F.Control<TTextEdit>("PreviewState").GetVisible() && !Access::Canvas(*F.Shell).GetVisible());
			CHECK(F.Status().find(L"Preview unavailable") != std::wstring::npos);
			const auto PreviewError = Access::PreviewFailure(*F.Shell);
			CHECK(PreviewError);
			if (PreviewError)
				try
				{
					std::rethrow_exception(PreviewError);
				}
				catch (const std::runtime_error& Error)
				{
					CHECK(std::string_view(Error.what()) == "Injected preview preparation failure.");
				}
			F.Select(F.Root());
			CHECK(Access::Selected(*F.Shell) == F.Root() && F.Status().find(L"Preview unavailable") != std::wstring::npos);
			F.Click(K::RetryPreview);
			CHECK(Access::Canvas(*F.Shell).IsViewActive());
			CHECK(!Access::PreviewFailure(*F.Shell));
			CHECK(Access::LayoutRestorations(*F.Shell) == ErrorLayout + 2 && !F.Control<TTextEdit>("PreviewState").GetVisible() &&
				Access::Canvas(*F.Shell).GetVisible());
			CHECK(Access::Preview(*F.Shell).GetReference<TButton>(Id).Get()->GetCaption() == L"model still commits");
			F.Select(Id);
			TPopulationProbe Probe{ F };
			CHECK(SetWindowSubclass(F.Control<TTreeView>("Components").GetHandle(), DuringPopulation, 902, reinterpret_cast<DWORD_PTR>(&Probe)));
			F.Type("Name", L"SerializedName");
			F.Commit();
			CHECK(Probe.Called && !Access::QuestionPending(*F.Shell));
			CHECK(Node(F.Snapshot().GetDocument(), Id).Name == "SerializedName" &&
				std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Id), "Caption")) == "model still commits");
			Probe.Called = false;
			const auto ExternalBefore = F.Snapshot();
			const auto ExternalHistory = F.Session().GetUndoCount();
			const auto SelectionBefore = Access::Selected(*F.Shell);
			auto External = F.Session().BeginEdit("External serialized refresh");
			External.Rename(Id, "ExternalSerializedName");
			CHECK(F.Session().Commit(std::move(External)));
			auto ExternalExpected = ExternalBefore.GetDocument();
			for (auto& N : ExternalExpected.GetData().Nodes)
				if (N.Id == Id)
					N.Name = "ExternalSerializedName";
			CHECK(Probe.Called && !Access::QuestionPending(*F.Shell) && F.Snapshot().GetDocument() == ExternalExpected &&
				F.Session().GetUndoCount() == ExternalHistory + 1 && Access::Selected(*F.Shell) == SelectionBefore);
			CHECK(!Access::ModelErrorPending(*F.Shell) && !F.App.GetLastException() && Access::RestorationPending(*F.Shell));
			CHECK(RemoveWindowSubclass(F.Control<TTreeView>("Components").GetHandle(), DuringPopulation, 902));
			const auto VisibleBefore = RequireComponent<TPanel>(*F.Shell, "DescriptionPane").GetVisible();
			const auto SerialBefore = Access::CommandSerial(*F.Shell);
			const auto MenuChecked = [&]
			{
				return Access::MenuItem(*F.Shell, K::ToggleDescription).GetAction().Get()->GetChecked();
			};
			const auto CheckedBefore = MenuChecked();
			CHECK(CheckedBefore == VisibleBefore);
			F.Click(K::ToggleDescription);
			CHECK(RequireComponent<TPanel>(*F.Shell, "DescriptionPane").GetVisible() == !VisibleBefore && MenuChecked() == !CheckedBefore &&
				Access::CommandSerial(*F.Shell) == SerialBefore + 1);
			CHECK(!Access::RestorationPending(*F.Shell) && F.Snapshot().GetDocument() == ExternalExpected &&
				F.Session().GetUndoCount() == ExternalHistory + 1);
			F.Click(K::ToggleDescription);
			CHECK(RequireComponent<TPanel>(*F.Shell, "DescriptionPane").GetVisible() == VisibleBefore && MenuChecked() == CheckedBefore);
			auto Document = F.Snapshot().GetDocument();
			auto& Root = Document.GetData().Nodes[0];
			Root.Components.emplace_back("00000000000000000000000000000009");
			const auto SourcePanelId = Root.Components.back();
			auto& Panel = Document.GetData().Nodes.emplace_back();
			Panel.Id = SourcePanelId;
			Panel.Class = "TPanel";
			Panel.Name = "Panel1";
			Panel.HasParent = true;
			Panel.Parent = TDocumentReference(Document.GetData().Root);
			Panel.Properties = { { "Geometry", TControlGeometry{ TChildGeometry{ { 70, 60 }, 200, 140 } } } };
			Document.GetData().ZOrder[0].Children.push_back(Panel.Id);
			Document.GetData().ZOrder.emplace_back(Panel.Id);
			const auto Path = Directory / L"panel.dclForm";
			Write(Path, Document);
			Access::LoadFixture(*F.Shell, Path);
			const auto PanelId = ReopenedId(Document, F.Snapshot().GetDocument(), SourcePanelId);
			DesignerToolboxInput(*F.Shell, "TButton");
			const auto PanelPoint = NativePoint(Access::Preview(*F.Shell).GetRoot(), { 17, 23 });
			F.Pointer(PanelId, PanelPoint.x, PanelPoint.y);
			const auto Inserted = Access::Selected(*F.Shell);
			const auto Snapshot = F.Snapshot();
			const auto& Child = Node(Snapshot.GetDocument(), Inserted);
			CHECK(Child.Parent.Id == PanelId);
			CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Child, "Geometry"))).Position.X == 17 &&
				std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Child, "Geometry"))).Position.Y == 23);
			CHECK(Snapshot.GetDocument().GetData().Nodes[0].Components.back() == Inserted);
			DesignerToolboxInput(*F.Shell, "TButton");
			const auto ButtonPoint = NativePoint(Access::Preview(*F.Shell).GetRoot(), { 4, 5 });
			F.Pointer(Inserted, ButtonPoint.x, ButtonPoint.y);
			const auto LeafPlaced = Access::Selected(*F.Shell);
			CHECK(Node(F.Snapshot().GetDocument(), LeafPlaced).Parent.Id == PanelId);
			CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), LeafPlaced), "Geometry")))
					  .Position.X == 21);
			CHECK(!F.App.GetLastException());
		}

		struct TStartupProbe
		{
			HANDLE Event;
			TDesignerShell* Shell;
			bool Dispatched = false;
			unsigned Step = 0, CancelMessages = 0;
			TDesignerContextInput* ContextMenu = nullptr;
			TScopedKeyboardState Keyboard;
			std::unique_ptr<TContextKeyReceipt> KeysReceipt;
			TDocumentSnapshot Snapshot;
			std::size_t History = 0;
			std::uint64_t Serial = 0;

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& Probe = *reinterpret_cast<TStartupProbe*>(Data);
				if (Message == WM_COMMAND && LOWORD(W) == IDCANCEL)
					++Probe.CancelMessages;
				if (Message == WM_APP + 83)
				{
					CHECK(Probe.ContextMenu->Opened == 1 && !Probe.Shell->GetNativePopupActive());
					Probe.Keyboard.Restore();
					Probe.KeysReceipt.reset();
					++Probe.Step;
					Probe.Shell->TForm::Close();
					return 0;
				}
				if (Message == WM_APP + 82)
				{
					if (!Probe.ContextMenu->Entered)
					{
						const auto& Canvas = Access::Canvas(*Probe.Shell);
						MSG Pending{};
						std::fprintf(stderr, "CONTEXT_RECEIPT_FAILURE focus=%p canvas=%p epoch=%llu active=%d pending=%d\n", GetFocus(),
							Canvas.GetHandle(), static_cast<unsigned long long>(Canvas.GetViewGeneration()), Canvas.IsViewActive(),
							PeekMessageW(&Pending, Canvas.GetHandle(), WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE) != FALSE);
						Probe.KeysReceipt->Print();
						Access::ContextGateFailure(*Probe.Shell);
						CHECK(Probe.ContextMenu->Entered != 0);
						Probe.Keyboard.Restore();
						Probe.KeysReceipt.reset();
						Probe.Shell->TForm::Close();
					}
					return 0;
				}
				if (Message == WM_APP + 80)
				{
					auto& List = RequireComponent<TListView>(*Probe.Shell, "Toolbox");
					if (Probe.Step == 0)
					{
						CHECK(WaitForSingleObject(Probe.Event, 0) == WAIT_OBJECT_0);
						Probe.Dispatched = true;
						DesignerToolboxInput(*Probe.Shell, "TButton");
						Probe.Snapshot = Access::Session(*Probe.Shell).GetSnapshot();
						Probe.History = Access::Session(*Probe.Shell).GetUndoCount();
						Probe.Serial = Access::CommandSerial(*Probe.Shell);
						CHECK(PostMessageW(List.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0));
						CHECK(PostMessageW(List.GetHandle(), WM_KEYUP, VK_ESCAPE, 0));
						++Probe.Step;
						CHECK(PostMessageW(Window, WM_APP + 80, 0, 0));
					}
					else
					{
						CHECK(List.GetSelectedKey() == "#pointer" &&
							Access::Session(*Probe.Shell).GetSnapshot().GetDocument() == Probe.Snapshot.GetDocument());
						CHECK(
							Access::Session(*Probe.Shell).GetUndoCount() == Probe.History && Access::CommandSerial(*Probe.Shell) == Probe.Serial + 1);
						if (Probe.Step == 1)
						{
							CHECK(Probe.CancelMessages == 0);
							CHECK(PostMessageW(List.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0));
							CHECK(PostMessageW(List.GetHandle(), WM_KEYUP, VK_ESCAPE, 0));
							++Probe.Step;
							CHECK(PostMessageW(Window, WM_APP + 80, 0, 0));
						}
						else
						{
							auto& Canvas = Access::Canvas(*Probe.Shell);
							Access::Settle(*Probe.Shell);
							CHECK(Canvas.IsViewActive());
							SetFocus(Canvas.GetHandle());
							CHECK(GetFocus() == Canvas.GetHandle());
							Probe.KeysReceipt = std::make_unique<TContextKeyReceipt>(Canvas.GetHandle(), Canvas.GetViewGeneration());
							auto Keys = ReadKeyboardTable();
							Keys[VK_SHIFT] = Keys[VK_LSHIFT] = 0x80;
							Probe.Keyboard.Set(Keys);
							const auto Flags = static_cast<LPARAM>(1 | (MapVirtualKeyW(VK_F10, MAPVK_VK_TO_VSC) << 16));
							++Probe.Step;
							CHECK(PostMessageW(Canvas.GetHandle(), WM_SYSKEYDOWN, VK_F10, Flags));
							CHECK(PostMessageW(
								Canvas.GetHandle(), WM_SYSKEYUP, VK_F10, Flags | (static_cast<LPARAM>(1) << 30) | (static_cast<LPARAM>(1) << 31)));
							CHECK(PostMessageW(Window, WM_APP + 82, 0, 0));
						}
					}
					return 0;
				}
				if (Message == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Procedure, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void StartupReadiness()
		{
			TUiContext Ui;
			TApplication App(Ui);
			TNativeCallbackScope Callbacks;
			Callbacks.Enter(App);
			auto Shell = MakeComponent<TDesignerShell>(TConstructionContext(Ui));
			Shell->InstallDeferredFailureHandler(App);
			const auto Event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
			CHECK(Event != nullptr);

			struct TEvent
			{
				HANDLE Value;

				~TEvent()
				{
					CHECK(CloseHandle(Value));
				}
			} EventOwner{ Event };

			Shell->Start(SW_SHOWNORMAL, false, Event);
			CHECK(WaitForSingleObject(Event, 0) == WAIT_TIMEOUT);
			NativeSendMessage(Shell->GetHandle(), QueryCommandReady, 0, 0);
			CHECK(WaitForSingleObject(Event, 0) == WAIT_TIMEOUT);
			TStartupProbe Probe{ Event, Shell.get() };
			TDesignerContextInput ContextMenu(*Shell);
			Probe.ContextMenu = &ContextMenu;
			ContextMenu.Exited = [&]
			{
				if (Probe.Step == 3)
					CHECK(PostMessageW(Shell->GetHandle(), WM_APP + 83, 0, 0));
			};
			CHECK(SetWindowSubclass(Shell->GetHandle(), TStartupProbe::Procedure, 80, reinterpret_cast<DWORD_PTR>(&Probe)));
			CHECK(PostMessageW(Shell->GetHandle(), WM_APP + 80, 0, 0));
			CHECK(App.Run(*Shell) == 0 && Probe.Dispatched && Probe.Step == 4 && ContextMenu.Opened == 1 && !App.GetLastException());
			ContextMenu.Check();
		}

		LRESULT CALLBACK LayoutExtent(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR)
		{
			const auto Result = DefSubclassProc(Window, Message, W, L);
			if (Message == WM_GETMINMAXINFO)
			{
				auto& Limits = *reinterpret_cast<MINMAXINFO*>(L);
				Limits.ptMaxTrackSize.x = 2000;
				Limits.ptMaxTrackSize.y = 1400;
			}
			if (Message == WM_NCDESTROY)
				RemoveWindowSubclass(Window, LayoutExtent, Id);
			return Result;
		}

#include "designer_presentation.inc"

		void Presentation()
		{
			TFixture F;
			// The retained fixture may finish the preceding browser case on Events.
			Access::InspectorPage(*F.Shell, false);
			CHECK(GetNextDlgTabItem(F.Shell->GetHandle(), F.Control<TToolBar>("Toolbar").GetHandle(), FALSE) ==
				F.Control<TListView>("Toolbox").GetHandle());
			auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
			std::string Next;
			const auto CaptionBounds = Grid.GetRowRect("property:Caption").value();
			int NextTop = INT_MAX;
			for (std::size_t I = 0; I < Grid.GetRowCount(); ++I)
			{
				const auto& Row = Grid.GetRow(I);
				const auto Bounds = Grid.GetRowRect(Row.Key);
				if (Bounds && !Row.ReadOnly && Row.Editor != TPropertyEditorKind::Parent && Bounds->Top > CaptionBounds.Top && Bounds->Top < NextTop)
				{
					Next = Row.Key;
					NextTop = Bounds->Top;
				}
			}
			CHECK(!Next.empty());
			auto& Navigation = F.Edit("Caption");
			NativeSendMessage(Navigation.GetHandle(), WM_KEYDOWN, VK_TAB, 0);
			if (Grid.GetSelectedKey() != Next)
				std::fprintf(stderr, "PRESENTATION_TAB expected=[%s] actual=[%s] caption_top=%d next_top=%d\n", Next.c_str(),
					std::string(Grid.GetSelectedKey()).c_str(), CaptionBounds.Top, NextTop);
			CHECK(Grid.GetSelectedKey() == Next);
			F.Cancel();
			RECT Client{};
			CHECK(GetClientRect(F.Shell->GetHandle(), &Client));
			for (std::size_t I = 0; I < F.Shell->GetControlCount(); ++I)
			{
				const auto& Control = F.Shell->GetControl(I);
				if (!Control.Visible)
				{
					continue;
				}
				const auto B = Control.GetNativeBounds().value();
				CHECK(B.Left >= 0 && B.Top >= 0 && B.Left + B.Width <= Client.right && B.Top + B.Height <= Client.bottom);
			}
			const auto Before = F.Snapshot();
			const auto Undo = F.Session().GetUndoCount();
			auto& Toolbar = F.Control<TToolBar>("Toolbar");
			auto& StatusBar = F.Control<TStatusBar>("StatusBar");
			CHECK(Toolbar.GetItemCount() == 9 && StatusBar.GetPanelCount() == 4);
			CHECK(Toolbar.GetItem(2).GetStyle() == TToolBarButtonStyle::DropDown);
			CHECK(Toolbar.GetItem(3).GetStyle() == TToolBarButtonStyle::Separator && Toolbar.GetItem(6).GetStyle() == TToolBarButtonStyle::Separator);
			// Permit the hidden fixture to exercise a client larger than this desktop.
			CHECK(SetWindowSubclass(F.Shell->GetHandle(), LayoutExtent, 492, 0));

			struct TExtent
			{
				HWND Window;

				~TExtent()
				{
					RemoveWindowSubclass(Window, LayoutExtent, 492);
				}
			} Extent{ F.Shell->GetHandle() };

			for (const auto Size : std::array<POINT, 4>{ { { 960, 600 }, { 1120, 700 }, { 1280, 800 }, { 1600, 1000 } } })
			{
				RECT Outer{};
				CHECK(GetWindowRect(F.Shell->GetHandle(), &Outer) && GetClientRect(F.Shell->GetHandle(), &Client));
				F.Shell->SetGeometry(TFormGeometry{
					{ 30, 30 }, PixelsToLogical(TPixelSize{ static_cast<int>(Size.x), static_cast<int>(Size.y) }, *F.Shell->GetWindowDpi()) });
				Access::Settle(*F.Shell);
				CHECK(NativeSendMessage(F.Shell->GetHandle(), QueryCommandReady, 0, 0));
				CHECK(GetClientRect(F.Shell->GetHandle(), &Client) && Client.right == Size.x && Client.bottom == Size.y);
				RECT Tool{}, Status{};
				CHECK(GetWindowRect(Toolbar.GetHandle(), &Tool) && GetWindowRect(StatusBar.GetHandle(), &Status));
				SetLastError(0);
				MapWindowPoints(nullptr, F.Shell->GetHandle(), reinterpret_cast<POINT*>(&Tool), 2);
				SetLastError(0);
				MapWindowPoints(nullptr, F.Shell->GetHandle(), reinterpret_cast<POINT*>(&Status), 2);
				std::printf("CHROME_SIZE wanted=%ldx%ld client=%ldx%ld toolbar=[%ld,%ld,%ld,%ld] status=[%ld,%ld,%ld,%ld] dpi=%u screen=%dx%d\n",
					Size.x, Size.y, Client.right, Client.bottom, Tool.left, Tool.top, Tool.right, Tool.bottom, Status.left, Status.top, Status.right,
					Status.bottom, GetDpiForWindow(F.Shell->GetHandle()), GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
				CHECK(Tool.top == 0 && Tool.right == Size.x && Status.bottom == Size.y && Status.right == Size.x);
				NativeChromeInvariant(*F.Shell);
				for (std::size_t I = 0; I < F.Shell->GetControlCount(); ++I)
				{
					const auto& Control = F.Shell->GetControl(I);
					if (!Control.GetVisible())
						continue;
					const auto B = Control.GetNativeBounds().value();
					CHECK(B.Left >= 0 && B.Top >= 0 && B.Left + B.Width <= Size.x && B.Top + B.Height <= Size.y);
					if (&Control != &Toolbar && &Control != &StatusBar)
						CHECK(B.Top >= Tool.bottom && B.Top + B.Height <= Status.top);
				}
				CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == Undo);
				CHECK(Access::Canvas(*F.Shell).IsViewActive() && !Access::Scene(*F.Shell).Eligible);
			}
			Access::ExpectedError(*F.Shell, std::make_exception_ptr(std::invalid_argument("Status details retains operation diagnostic")));
			CHECK(Access::Selected(*F.Shell) == F.Root());
			F.Type("Geometry.clientWidth", L"invalid");
			F.Commit();
			const auto Error = F.Status();
			const auto HotRect = Dcl::Detail::PixelBoundsToRect(Toolbar.GetItemRect(0).value());
			NativeSendMessage(Toolbar.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(HotRect.left + 5, HotRect.top + 5));
			CHECK(F.Status() == Error && Error.find(L"Client width") != std::wstring::npos);
			NativeSendMessage(Toolbar.GetHandle(), TB_SETHOTITEM, static_cast<WPARAM>(-1), 0);
			CHECK(!Toolbar.GetHotItem() && NativeSendMessage(Toolbar.GetHandle(), TB_GETHOTITEM, 0, 0) == -1 && F.Status() == Error);
			Details(F);
			F.Cancel();
			CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit());
			F.Place();
			const auto Id = Access::Selected(*F.Shell);
			auto Document = F.Snapshot().GetDocument();
			for (auto& Property : Document.GetData().Nodes[1].Properties)
			{
				if (Property.Name == "Caption")
				{
					Property.Value = std::string("Line one\nLine two");
				}
			}
			Document.GetData().Nodes[1].Events = { { "OnClick", "LineOne\nLineTwo" } };
			const auto Multi = Directory / L"multiline.dclForm";
			Write(Multi, Document);
			Access::LoadFixture(*F.Shell, Multi);
			F.Select(Id);
			CHECK(!F.Row("Caption").ReadOnly && F.Row("Caption").Editor == TPropertyEditorKind::Dialog);
			CHECK(F.Row("Caption").Value == L"Line one ⏎ Line two");
			CHECK(F.Row("OnClick").ReadOnly && F.Row("OnClick").Value == L"LineOne ⏎ LineTwo");
			F.Type("Geometry.width", L"140");
			F.Commit();
			F.Click(K::Save);
			CHECK(std::get<std::string>(Value(Node(ReadFormFile(Multi, Catalog()), Id), "Caption")) == "Line one\nLine two");
			CHECK(Node(ReadFormFile(Multi, Catalog()), Id).Events == std::vector<TFormEvent>{ TFormEvent("OnClick", "LineOne\nLineTwo") });
			Document = F.Snapshot().GetDocument();
			for (auto& Property : Document.GetData().Nodes[1].Properties)
			{
				if (Property.Name == "Caption")
				{
					Property.Value = std::string(32768, 'x');
				}
				if (Property.Name == "Visible" || Property.Name == "Enabled")
				{
					Property.Value = false;
				}
			}
			auto& Nonvisual = Document.GetData().Nodes.emplace_back();
			Nonvisual.Id = "00000000000000000000000000000008";
			Nonvisual.Class = "TComponent";
			Nonvisual.Name = "Data1";
			Document.GetData().Nodes[0].Components.push_back(Nonvisual.Id);
			const auto Oversized = Directory / L"oversized.dclForm";
			Write(Oversized, Document);
			Access::LoadFixture(*F.Shell, Oversized);
			F.Select(Id);
			CHECK(!F.Row("Caption").ReadOnly && F.Row("Caption").Value == std::wstring(32768, L'x'));
			F.Type("Caption", std::wstring(32769, L'y'));
			F.Commit();
			F.Type("Geometry.height", L"40");
			F.Commit();
			F.Click(K::Save);
			CHECK(std::get<std::string>(Value(Node(ReadFormFile(Oversized, Catalog()), Id), "Caption")) == std::string(32769, 'y'));
			CHECK(!std::get<bool>(Value(Node(F.Snapshot().GetDocument(), Id), "Visible")));
			F.Select("00000000000000000000000000000008");
			CHECK(Access::Selected(*F.Shell) == "00000000000000000000000000000008" &&
				!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Geometry.width"));
			F.Type("Name", L"DataRenamed");
			F.Commit();
			CHECK(Node(F.Snapshot().GetDocument(), "00000000000000000000000000000008").Name == "DataRenamed");
			CHECK(!F.App.GetLastException());
		}

#include "text_edit_designer_tests.inc"
#include "reparent_designer_tests.inc"
#include "selection_modes_designer_tests.inc"
#include "checkbox_radio_designer_tests.inc"
#include "splitter_designer_tests.inc"
#include "splitter_visible_proof.inc"
#include "designer_layout_tests.inc"
	}

	void DeferredDesignerPump(DclDesigner::TDesignerShell&, const std::function<bool()>&, bool);
#include "action_list_designer_tests.inc"
#include "main_menu_designer_tests.inc"
#include "menu_editor_tests.inc"
#include "toolbar_editor_tests.inc"
#include "popup_designer_tests.inc"
	void StatusHistoryCommands(TFixture&, bool);
#include "image_list_designer_tests.inc"
#include "toolbar_remap_tests.inc"
#include "image_list_capture_tests.inc"
#include "toolbar_capture_tests.inc"
#include "editor_resize_receipts.inc"
#include "modal_recovery_loop.inc"
#include "status_bar_panels_designer_tests.inc"
#include "popup_capture_tests.inc"
#include "status_bar_capture_tests.inc"
#include "pages_designer_tests.inc"
#include "pages_designer_options_tests.inc"
#include "splitter_designer_documents_tests.inc"
#include "tree_designer_tests.inc"
#include "list_designer_tests.inc"
#include "file_dialog_designer_tests.inc"
#include "property_grid_designer_tests.inc"
#include "font_designer_tests.inc"
#include "color_designer_tests.inc"
#include "accessibility_designer_tests.inc"
#include "custom_designer_tests.inc"
#include "control_input_designer_tests.inc"
#include "control_input_keyboard_designer_tests.inc"
#include "scrolling_designer_tests.inc"
#include "page_scroller_designer_tests.inc"
#include "tray_icon_designer_tests.inc"
#include "balloon_hint_designer_tests.inc"
#include "application_events_designer_tests.inc"
#include "application_properties_designer_tests.inc"
#include "popup_notifier_designer_tests.inc"
#include "html_help_designer_tests.inc"
#include "async_process_designer_tests.inc"
#include "timer_designer_tests.inc"
#include "idle_timer_designer_tests.inc"
#include "painted_controls_designer_tests.inc"
#include "shape_image_designer_tests.inc"
#include "event_description_tests.inc"
#include "typed_event_designer_tests.inc"
#include "unknown_preview_tests.inc"
#include "package_designer_tests.inc"
#include "unknown_package_workflow.inc"
#include "designer_deferred_tests.inc"
#include "deferred_output_reentrancy_tests.inc"
#include "designer_observer_tests.inc"
#include "command_completion_tests.inc"
#include "shell_polish_tests.inc"
#include "status_presentation_tests.inc"
#include "tree_presentation.inc"
#include "list_presentation.inc"
#include "file_dialog_presentation.inc"
#include "property_grid_presentation.inc"
#include "package_presentation.inc"
#include "custom_control_presentation.inc"
#include "unknown_class_presentation.inc"
#include "designer_native_menu_tests.inc"
#include "civil_editor_tests.inc"
#include "month_calendar_designer_tests.inc"
#include "checked_items_editor_actor.inc"
#include "checked_items_designer_tests.inc"
#include "edit_family_designer_tests.inc"
#include "text_controls_designer_tests.inc"
#include "layout_spacing_designer_tests.inc"
#include "layout_panel_designer_tests.inc"
#include "notebook_designer_tests.inc"
#include "picker_designer_tests.inc"
#include "frame_designer_tests.inc"
#include "category_designer_tests.inc"
#include "band_designer_tests.inc"
#include "button_collection_designer_tests.inc"
#include "picker_family_designer_tests.inc"
#include "button_variants_designer_tests.inc"
#include "catalog_sweep_designer_tests.inc"

	int Entry(int Count, wchar_t** Arguments)
	{
		if (Count != 3)
		{
			return 2;
		}
		Directory = Fs::absolute(Arguments[2]);
		Fs::create_directories(Directory);
		const std::wstring Scenario = Arguments[1];
		TToolbarHotReceipt HotReceipt;
		if (Scenario == L"catalog_capture")
		{
			CatalogCapture = Directory;
			Run("Capture stock toolbox catalog", DesignerCatalogSweep);
			CatalogCapture.clear();
		}
		else if (Scenario == L"catalog_sweep")
			Run("Toolbox catalog sweep", DesignerCatalogSweep);
		else if (Scenario == L"month_calendar")
			Run("Month calendar designer", DesignerMonthCalendar);
		else if (Scenario == L"edit_family")
			Run("Edit controls in the designer", DesignerEditFamily);
		else if (Scenario == L"frame")
		{
			Run("Frame design, placement and inherited values", DesignerFrame);
			Run("Design a data module and use its images", DesignerDataModule);
			Run("Save an unresolved data module reference", DesignerKeepsModuleReference);
		}
		else if (Scenario == L"customize_actions")
		{
			Run("Customize dialog", DesignerCustomize);
		}
		else if (Scenario == L"ribbon")
			Run("Ribbon structure editor", DesignerRibbon);
		else if (Scenario == L"action_bands")
		{
			Run("Action bands editor", DesignerActionBands);
		}
		else if (Scenario == L"button_collections")
		{
			Run("Button collection editors", DesignerButtonCollections);
		}
		else if (Scenario == L"bands")
		{
			Run("Band designer", DesignerBands);
		}
		else if (Scenario == L"categories")
		{
			Run("Category panel design", DesignerCategories);
		}
		else if (Scenario == L"calendar-pickers")
			Run("Calendar picker placement", DesignerCalendarPickers);
		else if (Scenario == L"cards")
			Run("Card designer", DesignerCards);
		else if (Scenario == L"classic-book")
			Run("Tabbed notebook placement", DesignerClassicBook);
		else if (Scenario == L"notebook")
			Run("Notebook page editing", DesignerNotebook);
		else if (Scenario == L"relative_panel")
			Run("Relative panel placement", DesignerRelativePlacement);
		else if (Scenario == L"layout_panels")
			Run("Layout panels in the designer", DesignerLayoutPanels);
		else if (Scenario == L"layout_spacing")
			Run("Layout spacing in the designer", DesignerLayoutSpacing);
		else if (Scenario == L"text_controls")
			Run("Link label and rich edit in the designer", DesignerTextControls);
		else if (Scenario == L"picker_family")
			Run("Color and image selectors in the designer", DesignerPickerFamily);
		else if (Scenario == L"checked_items")
			Run("Checked items designer", DesignerCheckedItems);
		else if (Scenario == L"button_variants")
			Run("Button variants designer", DesignerButtonVariants);
		else if (Scenario == L"date_time_picker")
			Run("Date picker designer", DesignerDateTimePicker);
		else if (Scenario == L"balloon_hint")
			Run("Balloon hint designer", BalloonHintDesigner);
		else if (Scenario == L"tray_icon")
			Run("Tray icon designer", TrayIconDesigner);
		else if (Scenario == L"async_process_pipes")
			Run("Async process capture designer", AsyncProcessPipeDesigner);
		else if (Scenario == L"async_process")
			Run("Async process designer", AsyncProcessDesigner);
		else if (Scenario == L"html_help")
			Run("HTML help designer", HtmlHelpDesigner);
		else if (Scenario == L"popup_notifier")
			Run("Popup Notifier designer", PopupNotifierDesigner);
		else if (Scenario == L"application_properties")
			Run("Application Properties designer", ApplicationPropertiesDesigner);
		else if (Scenario == L"application_events")
			Run("Application Events designer", ApplicationEventsDesigner);
		else if (Scenario == L"idle-timer")
			Run("Idle timer designer", IdleTimerDesigner);
		else if (Scenario == L"timer")
			Run("Timer designer", TimerDesigner);
		else if (Scenario == L"scrolling_controls")
		{
			Run("Scrolling designer", ScrollingDesigner);
			if (!Failures)
				Run("Scrolling member rows designer", ScrollingMemberRowsDesigner);
			if (!Failures)
				Run("Page scroller designer", PageScrollerDesigner);
		}
		else if (Scenario == L"input_keyboard_focus")
		{
			Run("Keyboard/focus designer rows and persistence", ControlInputKeyboardDesigner);
		}
		else if (Scenario == L"control_input")
		{
			Run("Control input designer rows and persistence", ControlInputDesigner);
		}
		else if (Scenario == L"native_menus")
		{
			Run("Three native designer menu routes", DesignerNativeMenuRoutes);
		}
		else if (Scenario == L"custom_foundation")
		{
			Run("Custom provider placement and inspector", CustomDesignerFoundation);
		}
		else if (Scenario == L"custom_documents")
		{
			Run("Custom provider graph and documents", CustomDesignerDocuments);
		}
		else if (Scenario == L"custom_geometry")
		{
			Run("Custom provider prepared geometry", CustomDesignerGeometry);
		}
		else if (Scenario == L"custom_metadata")
		{
			Run("Custom inherited metadata and container closure", CustomDesignerMetadata);
			if (!Failures)
				Run("Typed inspector descriptions and history", TypedEventInspector);
		}

		else if (Scenario == L"package_foundation")
		{
			Run("Package placement and inspector", PackageDesignerFoundation);
		}
		else if (Scenario == L"unknown_package")
		{
			Run("Settings-composed unknown package save and restoration", UnknownPackageWorkflow);
		}
		else if (Scenario == L"package_documents")
		{
			Run("Package documents and clipboard", PackageDesignerDocuments);
		}
		else if (Scenario == L"package_geometry")
		{
			Run("Package prepared geometry", PackageDesignerGeometry);
		}
		else if (Scenario == L"package_references")
		{
			Run("Package internal references", PackageDesignerReferences);
		}
		else if (Scenario == L"package_resources")
		{
			Run("Package per-module icons", PackageDesignerResources);
		}
		else if (Scenario == L"painted_controls")
		{
			Run("Painted designer workflow", PaintedDesigner);
			if (!Failures)
				Run("Shape and Picture designer workflow", ShapeImageDesigner);
			if (!Failures)
				Run("Painted package designer and placeholder workflow", PaintedPackageDesigner);
		}
		else if (Scenario == L"catalog")
		{
			Run("catalog", ComponentCatalog);
			if (!Failures)
				Run("Range designer references and clipboard", NativeRangeDesigner);
			if (!Failures)
				Run("Generic reference deletion policy", ReferenceDeletionDesigner);
		}
		else if (Scenario == L"property_grid")
		{
			Run("Property Grid placement and inspector", PropertyGridDesignerFoundation);

			if (!Failures)
				Run("Property Grid hidden gestures and page reveal", PropertyGridDesignerGeometry);
			if (!Failures)
				Run("Font editor single and multiple selection", FontDesignerEditor);
			if (!Failures)
				Run("Color editor single and multiple selection", ColorDesignerEditor);
			if (!Failures)
				Run("Accessible text editor single and multiple selection", AccessibleTextDesignerEditor);
		}
		else if (Scenario == L"observer_restoration")
		{
			Run("Model observer restoration ownership", DesignerObserverRestoration);
		}
		else if (Scenario == L"toolbox")
		{
			Run("splitter designer foundation", SplitterDesignerFoundation);
			if (!Failures)
				Run("splitter references", SplitterDesignerReferences);

			if (!Failures)
				Run("pages designer foundation", PagesDesignerFoundation);

			if (!Failures)
				Run("pages designer options", PagesDesignerOptions);

			if (!Failures)
				Run("toolbox", Toolbox);
			if (!Failures)
				Run("toolbox double-click placement", ToolboxDoubleClick);
			if (!Failures)
				Run("complete tray selection", TrayMultiSelection);
		}
		else if (Scenario == L"workflow")
		{
			Run("workflow", Workflow);
			Run("text edit workflow", TextEditWorkflow);
			Run("action list/reference/clipboard workflow", ActionWorkflow);
			Run("main menu typed selection, hierarchy and clipboard workflow", MenuWorkflow);
		}
		else if (Scenario == L"inspector")
		{
			Run("inspector", Inspector);
			if (!Failures)
				Run("shell traversal and Description", ShellOrderDescription);
			if (!Failures)
				Run("designer dock layout", ShellDockLayout);
			if (!Failures)
				Run("Four-panel native geometry footer", ShellFooterGeometry);
			if (!Failures)
				Run("Current status contexts and source recovery", ShellStatusContexts);
		}
		else if (Scenario == L"deferred-output")
		{
			Run("deferred output reentrant receipt", DesignerDeferredOutputReentry);
			if (!Failures)
				Run("outer command completion ownership", CommandCompletionFoundation);
			if (!Failures)
				Run("command completion expected refusal", CommandCompletionExpectedError);
			if (!Failures)
				Run("command completion action publication failure", CommandCompletionActionFailure);
			if (!Failures)
				Run("command completion disposal", CommandCompletionDisposal);
			if (!Failures)
				Run("command completion model reentry", CommandCompletionModelReentry);
		}
		else if (Scenario == L"deferred")
		{
			if (!Failures)
				Run("deferred owned editor views", DesignerDeferredEditorViews);
			if (!Failures)
				Run("inert dialog construction", DesignerInertDialogConstruction);
		}
		else if (Scenario == L"checkbox_radio")
		{
			Run("Checked family inspector, history, Items window and inert preview", CheckBoxRadioDesigner);
		}
		else if (Scenario == L"selection_modes")
		{
			Run("Selection modes inspector history, clipboard and inert preview", SelectionModesDesigner);
		}
		else if (Scenario == L"list_editor")
		{
			Run("List editor", ListDesignerWorkflow);
			Run("List image remapping", ListImageRemapWorkflow);
			Run("List editor invalidation", ListNestedInvalidation);
		}
		else if (Scenario == L"tree_editor")
		{
			Run("tree logical clipboard", TreeFragmentsWorkflow);
			Run("tree images explicit two-slot remap", TreeImageRemapWorkflow);
			Run("modal Tree Items Editor workflow", TreeDesignerWorkflow);
			Run("tree modal invalidation and lifetime", TreeEditorInvalidation);
		}
		else if (Scenario == L"file_dialogs")
		{
			Run("File dialogs toolbox, typed inspector, modal filters, clipboard and save", FileDialogDesignerWorkflow);
		}
		else if (Scenario == L"transitions")
		{
			Run("system accessible close refusal", AccessibilitySystemCloseRefusal);
			Run("transitions", Transitions);
		}
		else if (Scenario == L"status_bar_panels")
		{
			Run("Measured bar Attach/Refresh preparation", StatusDesignPreparationBoundary);
			Run("Failed preview error categories and recovery", StatusFailedPreviewBoundary);
			Run("Modal command availability", StatusModalCommandPaths);
			Run("Status Bar inspector, Panels Editor and clipboard", StatusBarPanelsDesignerWorkflow);
		}
		else if (Scenario == L"menu_editor")
		{
			Run("Menu editor", MenuEditorWorkflow);
			Run("Toolbar editor", ToolbarEditorWorkflow);
			Run("Image editor", ImageEditorWorkflow);
			Run("Large image list profile", LargeImageProfile);
			Run("Icon frame selection", ImageIconFrameSelection);
		}
		else if (Scenario == L"native_question")
		{
			Run("native question", NativeQuestionProof);
		}
		else if (Scenario == L"files")
		{
			Run("files", Files);
		}
		else if (Scenario == L"browser")
		{
			Run("browser", Browser);
		}
		else if (Scenario == L"preview")
		{
			Run("unknown preview plan", UnknownPreviewFoundation);

			if (!Failures)
				Run("unknown shell workflow", UnknownShellWorkflow);

			if (!Failures)
				Run("unknown image dependency workflow", UnknownImageDependencyWorkflow);
			if (!Failures)
				Run("preview", Preview);
		}
		else if (Scenario == L"presentation")
		{
			Run("presentation",
				[]
				{
					Presentation();
					RelayoutPaint();
					StartupReadiness();
				});
		}
		else if (Scenario == L"layout")
		{
			Run("layout",
				[]
				{
					Layout(TLayoutProof::Shell);
				});
		}
		else if (Scenario == L"layout_toolbar_visible")
		{
			Run("visible layout toolbar",
				[]
				{
					Layout(TLayoutProof::VisibleToolbar);
				});
		}
		else
		{
			return 2;
		}
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

	void SelectorInvariant(TDesignerShell& Shell)
	{
		auto& Combo = RequireComponent<TComboBox>(Shell, "ComponentSelector");
		const auto& Ids = Access::Ids(Shell);
		const auto Id = Access::Selected(Shell);
		const auto Index = static_cast<std::size_t>(std::find(Ids.begin(), Ids.end(), Id) - Ids.begin());
		CHECK(Index < Ids.size() && Combo.GetSelectedIndex() == Index && Combo.GetText() == Combo.GetItem(Index));
		CHECK(NativeSendMessage(Combo.GetHandle(), CB_GETCURSEL, 0, 0) == static_cast<LRESULT>(Index));
		std::array<wchar_t, 512> Text{};
		NativeSendMessage(Combo.GetHandle(), WM_GETTEXT, Text.size(), reinterpret_cast<LPARAM>(Text.data()));
		CHECK(std::wstring_view(Text.data()) == Combo.GetItem(Index));
	}

	void SelectorPixels(TDesignerShell& Shell)
	{
		auto& Combo = RequireComponent<TComboBox>(Shell, "ComponentSelector");
		COMBOBOXINFO Info{ sizeof(Info) };
		RECT Client{};
		POINT Origin{};
		CHECK(GetComboBoxInfo(Combo.GetHandle(), &Info) && GetClientRect(Combo.GetHandle(), &Client) && ClientToScreen(Combo.GetHandle(), &Origin));
		const TWindowImage Image(Shell.GetHandle(), Combo.GetHandle());
		const auto Bounds = Image.GetBounds();
		TPaintBitmap Expected(Image.GetDc(), Client.right, Client.bottom);
		CHECK(FillRect(Expected.Dc, &Client, GetSysColorBrush(COLOR_BTNFACE)));
		NativeSendMessage(Combo.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Expected.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		CHECK(GdiFlush());
		unsigned Different = 0;
		for (int Y = Info.rcItem.top; Y < Info.rcItem.bottom; ++Y)
			for (int X = Info.rcItem.left; X < Info.rcItem.right; ++X)
			{
				const auto Pixel = Expected.Pixels[Y * Client.right + X];
				if (RGB((Pixel >> 16) & 255, (Pixel >> 8) & 255, Pixel & 255) !=
					GetPixel(Image.GetDc(), Origin.x - Bounds.left + X, Origin.y - Bounds.top + Y))
					++Different;
			}
		if (Different)
			Image.Report(Combo.GetHandle(), "component-selector-field");
		CHECK(Different == 0);
	}

	namespace
	{
		void CaptureCanvasContext(TFixture& F, const std::filesystem::path& Folder, const std::string& Button)
		{
			auto& S = *F.Shell;
			const ::DclTests::TDesktopBoundaryState DesktopBefore;
			TDesignerContextInput Context(S);
			Context.Inspect = [&](Dcl::TActionClients& Items)
			{
				CHECK(&Items == Access::ContextMenu(S).ActionBar.Get());
				CaptureWindowScene(S, Context.PopupWindow, Folder / L"canvas-context-menu.bmp");
			};
			auto& NativeButton = *Access::Preview(S).GetReference<TWinControl>(Button).Get();
			NativeSendMessage(NativeButton.GetHandle(), WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(10, 10));
			NativeSendMessage(NativeButton.GetHandle(), WM_RBUTTONUP, 0, MAKELPARAM(10, 10));
			Context.Check();
			CHECK(Context.Opened == 1 && !Context.PopupWindow && !S.GetNativePopupActive());
		}
	}

	int ContextCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& S = *F.Shell;
		F.Place(70, 60);
		const auto Button = Access::Selected(S);
		auto Edit = F.Session().BeginEdit("Context capture fixture");
		const auto Panel = Edit.Insert("TPanel", F.Root(), F.Root(), "Panel", true,
			std::array{ TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPanel::StaticClass().FindDefault("Geometry")));
					Geometry.Position.X = 60;
					Geometry.Position.Y = 40;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
		Edit.SetParent(Button, Panel);
		CHECK(F.Session().Commit(std::move(Edit)));
		F.Select(Button);
		Access::Settle(S);
		CaptureCanvasContext(F, Folder, Button);
		CHECK(!F.App.GetLastException());
		return Failures ? 1 : 0;
	}

	namespace
	{
		// The visible action popup owned by Root besides First: the submenu the
		// keyboard opened from First.
		HWND OwnedSubmenu(HWND Root, HWND First)
		{
			struct TSearch
			{
				HWND Root;
				HWND First;
				HWND Found;
			} Search{ Root, First, nullptr };

			EnumThreadWindows(
				GetCurrentThreadId(),
				[](HWND Window, LPARAM Data) -> BOOL
				{
					auto& Search = *reinterpret_cast<TSearch*>(Data);
					const bool Popup = GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_NOACTIVATE;
					if (Window != Search.First && Popup && IsWindowVisible(Window) && GetWindow(Window, GW_OWNER) == Search.Root)
						Search.Found = Window;
					return TRUE;
				},
				reinterpret_cast<LPARAM>(&Search));
			CHECK(Search.Found);
			return Search.Found;
		}

		void SelectedControlScene(TFixture& F, const std::string& Id)
		{
			auto& S = *F.Shell;
			const auto& Scene = Access::Scene(S);
			CHECK(!Access::RestorationPending(S) && Scene.Id == Id && Scene.Eligible &&
				Scene.Selected.Get() == Access::Preview(S).GetReference<TWinControl>(Id).Get() &&
				&Scene.Snapshot.GetDocument() == &F.Snapshot().GetDocument() && Scene.NativeGeneration == Access::Canvas(S).GetViewGeneration() &&
				Scene.Shape.Count > 0 && Scene.Shape.GripCount == 8);
			const std::array Grips{ TGrip::NW, TGrip::N, TGrip::NE, TGrip::E, TGrip::SE, TGrip::S, TGrip::SW, TGrip::W };
			for (const auto Grip : Grips)
				CHECK(std::count_if(Scene.Shape.Grips.begin(), Scene.Shape.Grips.begin() + Scene.Shape.GripCount,
						  [&](const auto& Item)
						  {
							  return Item.second == Grip;
						  }) == 1);
		}

		void SelectedControlStep(TFixture& F, const std::string& Id)
		{
			const auto& State = Detail::TEditingAccess::Get(F.Session());
			const auto Current = State.Current;
			const auto Selection = State.Selection;
			const auto SavedSlot = State.Saved;
			const auto Saved = SavedSlot->Document;
			const auto History = State.History;
			const auto Cursor = State.Cursor;
			const auto Generation = State.Generation, SelectionRevision = State.SelectionRevision;
			Access::Select(*F.Shell, Id);
			Access::Settle(*F.Shell);
			CHECK(State.Current == Current && State.Selection == Selection && State.Selection->Ids == Selection->Ids && State.Saved == SavedSlot &&
				State.Saved->Document == Saved && State.Cursor == Cursor && State.Generation == Generation &&
				State.SelectionRevision == SelectionRevision && State.History.size() == History.size());
			for (std::size_t I = 0; I < History.size(); ++I)
			{
				const auto& Before = History[I];
				const auto& After = State.History[I];
				CHECK(After.Before == Before.Before && After.After == Before.After && After.BeforeSelection == Before.BeforeSelection &&
					After.AfterSelection == Before.AfterSelection && After.Label == Before.Label);
			}
			SelectedControlScene(F, Id);
		}

		void TextEditStates(TFixture& F, bool Proof, const std::function<void(const wchar_t*)>& Observe)
		{
			auto& S = *F.Shell;
			auto Edit = F.Session().BeginEdit("Text edit capture fixture");
			const auto Id = Edit.Insert("TTextEdit", F.Root(), F.Root(), "TextEdit", true,
				std::array{ TFormProperty{ "Caption", std::string("Committed caption") },
					TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TChildGeometry>(
								std::get<Dcl::TControlGeometry>(*Dcl::TTextEdit::StaticClass().FindDefault("Geometry")));
							Geometry.Position.X = 70;
							Geometry.Position.Y = 60;
							Geometry.Width = 260;
							return Dcl::TControlGeometry{ Geometry };
						}()) });
			CHECK(F.Session().Commit(std::move(Edit)));
			F.Select(Id);
			Access::Settle(S);
			CHECK(!F.Row("Caption").ReadOnly && F.Row("Multiline").Value == L"false");
			SelectedControlScene(F, Id);
			Observe(L"text-edit-single-line.bmp");
			if (Proof)
				F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
			auto Multi = F.Session().BeginEdit("Multiline capture fixture");
			Multi.SetProperties(Id,
				std::array{ TFormProperty{ "Caption", std::string("First line\r\nSecond line") }, TFormProperty{ "Multiline", true },
					TFormProperty{ "VerticalScroll", true },
					TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TChildGeometry>(
								std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Id), "Geometry")));
							Geometry.Height = 100;
							return Dcl::TControlGeometry{ Geometry };
						}()) });
			Multi.SetEventSymbol(Id, "OnEditChange", "HandleDraftChange");
			Multi.SetEventSymbol(Id, "OnAccept", "HandleAccept");
			Multi.SetEventSymbol(Id, "OnCancel", "HandleCancel");
			CHECK(F.Session().Commit(std::move(Multi)));
			if (Proof)
			{
				CHECK(Access::RestorationPending(S) && Access::Scene(S).Shape.Count == 0);
				Access::Settle(S);
				CHECK(Access::RestorationPending(S) && Access::Scene(S).Shape.Count == 0);
				Access::InspectorPage(S, true);
				Access::Settle(S);
				CHECK(Access::RestorationPending(S) && Access::Scene(S).Shape.Count == 0);
				Access::InspectorPage(S, false);
				std::puts("TEXT_EDIT_STATE raw_commit_pending=1 settle_preserves=1 page_preserves=1");
			}
			SelectedControlStep(F, Id);
			CHECK(F.Row("Caption").Editor == TPropertyEditorKind::Dialog && F.Row("Multiline").Value == L"true" &&
				F.Row("VerticalScroll").Value == L"true");
			auto& Preview = *Access::Preview(S).GetReference<TTextEdit>(Id).Get();
			CHECK(Preview.GetEditText() == L"First line\r\nSecond line" && Preview.GetText() == Preview.GetEditText() &&
				Preview.GetOnEditChange().GetBindingKind() == TEventBindingKind::Empty);
			Observe(L"text-edit-multiline.bmp");
			Access::InspectorPage(S, true);
			Access::Settle(S);
			CHECK(F.Row("OnEditChange").Value == L"HandleDraftChange" && F.Row("OnAccept").Value == L"HandleAccept" &&
				F.Row("OnCancel").Value == L"HandleCancel");
			SelectedControlScene(F, Id);
			Observe(L"text-edit-events.bmp");
			if (Proof)
			{
				const auto Before = F.Snapshot();
				const auto Undo = F.Session().GetUndoCount();
				const auto& State = Detail::TEditingAccess::Get(F.Session());
				const auto Saved = State.Saved->Document;
				const auto Selection = State.Selection;
				CHECK(Saved && ChooseTextFlag(F, "Border", false));
				Access::Settle(S);
				CHECK(F.Session().GetUndoCount() == Undo + 1 && State.Selection == Selection && State.Saved->Document == Saved &&
					&F.Snapshot().GetDocument() != &Before.GetDocument() && !std::get<bool>(Value(Node(F.Snapshot().GetDocument(), Id), "Border")));
				SelectedControlScene(F, Id);
				std::puts("TEXT_EDIT_STATE controller_restored=1 authoritative_identity_preserved=1 inspector_accept_restored=1 images_saved=0");
			}
			CHECK(!F.App.GetLastException());
		}
	}

	int TextEditCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		TextEditStates(F, false,
			[&](const wchar_t* Name)
			{
				CaptureWindowScene(*F.Shell, F.Shell->GetHandle(), Folder / Name);
			});
		return Failures ? 1 : 0;
	}

	int EditorCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& S = *F.Shell;
		auto Seed = F.Session().BeginEdit("Editor capture");
		const auto Root = F.Root();
		const auto List = Seed.Insert("TListBox", Root, Root, "Choices", false,
			std::array{ TFormProperty("Items", ListFixture::Strings({ "first", "", "duplicate", "duplicate", "" })),
				TFormProperty("Geometry",
					[&]
					{
						auto Geometry =
							std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TListBox::StaticClass().FindDefault("Geometry")));
						Geometry.Position.X = 55;
						Geometry.Position.Y = 70;
						Geometry.Width = 170;
						Geometry.Height = 140;
						return Dcl::TControlGeometry{ Geometry };
					}()) });
		const auto Menu = Seed.Insert("TMainMenu", Root, {}, "MainMenu");
		const auto File = Seed.Insert("TMenuItem", Menu, {}, "File", false,
			std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("&File")) });
		Seed.Insert("TMenuItem", File, {}, "OpenDocument", false, std::array{ TFormProperty("Caption", std::string("Open document")) });
		Seed.Insert("TMenuItem", File, {}, "Separator", false, std::array{ TFormProperty("Kind", std::int64_t{ 1 }) });
		Seed.Insert("TMenuItem", File, {}, "EmptyCaption");
		Seed.SetProperties(Root, std::array{ TFormProperty("MainMenu", TDocumentReference(Menu)) });
		Seed.SetResultSelection(std::array<std::string_view, 1>{ List });
		CHECK(F.Session().Commit(std::move(Seed)));
		Access::Settle(S);
		const auto Snapshot = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		Detail::TStringListDialogAccess::Visibility(SW_SHOWNOACTIVATE);
		F.Items(
			[&](TStringListDialog& D)
			{
				ApplyDesktop(D.GetHandle(), TDesktopPolicy::Visible);
				CHECK(IsWindowVisible(D.GetHandle()) && !IsWindowEnabled(S.GetHandle()));
				CHECK(Detail::TStringListDialogAccess::Text(D).GetEditText() ==
					SerializeStringListLines(std::get<TStringList>(F.Row("Items").DialogValue)));
				CaptureWindowScene(S, D.GetHandle(), Folder / L"string-list-editor.bmp");
				NativeSendMessage(Detail::TStringListDialogAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
			});
		CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument() && F.Session().GetUndoCount() == History);
		F.Select(File);
		F.Click(K::MenuEditor);
		const auto Editor = Access::MenuEditor(S, Menu);
		CHECK(Editor);
		if (!Editor)
			throw TScenarioFailure{};
		ApplyDesktop(Editor.Get()->GetHandle(), TDesktopPolicy::Visible);
		CHECK(Access::MenuReady(*Editor.Get()));
		CaptureWindowScene(S, Editor.Get()->GetHandle(), Folder / L"menu-editor.bmp");
		CHECK(F.Session().GetUndoCount() == History && F.Snapshot().GetDocument() == Snapshot.GetDocument() && !F.App.GetLastException());
		NativeSendMessage(Editor.Get()->GetHandle(), WM_CLOSE, 0, 0);
		TTreeDesignerSeed Nodes(F);
		auto TreeStyle = F.Session().BeginEdit("Tree capture");
		TreeStyle.SetProperties(Nodes.Tree, std::array{ TFormProperty("CheckBoxes", true) });
		TreeStyle.SetProperties(
			Nodes.Child, std::array{ TFormProperty("Checked", true), TFormProperty("TextColor", TColorValue{ TRgbColor{ 25, 95, 140 } }) });
		CHECK(F.Session().Commit(std::move(TreeStyle)));
		F.Select(Nodes.Child);
		TreeEdit(F,
			[&](TTreeItemsEditor& TreeEditor)
			{
				CaptureWindowScene(S, TreeEditor.GetHandle(), Folder / L"tree-editor.bmp", false, nullptr, true, nullptr, true);
				TreeButton(TreeEditor, "TreeCancel");
			});
		std::puts("EDITOR_CAPTURE images=3 root_hosts=1 owned_editors=3 question_displays=0 draft_cancel_preserved=1 shared_model=1");
		return Failures ? 1 : 0;
	}

	int MenuCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& S = *F.Shell;
		auto& Canvas = Access::Canvas(S);
		auto Edit = F.Session().BeginEdit("Menu capture fixture");
		const auto Root = F.Root();
		const auto Button = Edit.Insert("TButton", Root, Root, "PreviewButton", false,
			std::array{ TFormProperty("Caption", std::string("Preview only")),
				TFormProperty("Geometry",
					[&]
					{
						auto Geometry =
							std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
						Geometry.Position.X = 200;
						Geometry.Position.Y = 170;
						Geometry.Width = 150;
						Geometry.Height = 40;
						return Dcl::TControlGeometry{ Geometry };
					}()) });
		const auto List = Edit.Insert("TActionList", Root, {}, "Actions");
		const auto Action = Edit.Insert("TAction", List, {}, "ApplyAction", false,
			std::array{ TFormProperty("Caption", std::string("Apply document")), TFormProperty("Shortcut", std::string("Ctrl+Shift+A")) });
		const auto Menu = Edit.Insert("TMainMenu", Root, {}, "MainMenu");
		const auto File = Edit.Insert("TMenuItem", Menu, {}, "File", false,
			std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("&File")) });
		const auto Bound = Edit.Insert("TMenuItem", File, {}, "ApplyItem", false,
			std::array{ TFormProperty("Caption", std::string("Stored local Apply")), TFormProperty("Action", TDocumentReference(Action)) });
		Edit.Insert("TMenuItem", File, {}, "Separator", false, std::array{ TFormProperty("Kind", std::int64_t{ 1 }) });
		const auto Tools = Edit.Insert("TMenuItem", File, {}, "Tools", false,
			std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("&Tools")) });
		const auto Local = Edit.Insert("TMenuItem", Tools, {}, "LocalItem", false,
			std::array{
				TFormProperty("Caption", std::string("Checked disabled item")), TFormProperty("Enabled", false), TFormProperty("Checked", true) });
		Edit.Insert("TMenuItem", Menu, {}, "Empty", false,
			std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("&Empty")) });
		Edit.SetEventSymbol(Menu, "OnOpening", "HandleOpening");
		Edit.SetEventSymbol(Local, "OnClick", "HandleLocalClick");
		Edit.SetEventSymbol(Bound, "OnClick", "LatentLocalClick");
		Edit.SetProperties(
			Root, std::array{ TFormProperty("ActionList", TDocumentReference(List)), TFormProperty("MainMenu", TDocumentReference(Menu)) });
		CHECK(F.Session().Commit(std::move(Edit)));
		Access::Settle(S);
		const auto Saved = F.Snapshot();
		F.Session().PrepareSavedMarker(Saved).Publish();
		const auto History = F.Session().GetUndoCount();
		const auto Same = [&]
		{
			CHECK(&F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == History && !F.Session().IsContentModified() &&
				!GetMenu(Access::Preview(S).GetRoot().GetHandle()));
		};
		const auto Click = [&](const std::string& Id)
		{
			auto Item = Access::Preview(S).GetReference<TMenuItem>(Id);
			auto R = Detail::TDesignTestAccess::MenuCell(Canvas, *Item.Get());
			POINT P{ R.left + 1, R.top + 1 };
			CHECK(R.right > R.left && R.bottom > R.top);
			SetLastError(0);
			const auto Map = MapWindowPoints(Canvas.GetHandle(), Access::Preview(S).GetRoot().GetHandle(), &P, 1);
			CHECK(Map || !GetLastError());
			NativeSendMessage(Access::Preview(S).GetRoot().GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.x, P.y));
			Access::Settle(S);
		};
		Click(File);
		Click(Tools);
		Click(Local);
		Access::InspectorPage(S, true);
		Access::Settle(S);
		Same();
		CHECK(Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels == 2 && F.Row("OnClick").Value == L"HandleLocalClick");
		CaptureWindowScene(S, S.GetHandle(), Folder / L"menu-preview.bmp");
		NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
		Access::InspectorPage(S, false);
		Access::Select(S, Bound);
		Access::Settle(S);
		auto& Grid = F.Grid("Action");
		CHECK(Grid.SelectRow("property:Action") && Grid.BeginEdit());
		CHECK(F.Row("Caption").Value == L"Stored local Apply");
		Same();
		CaptureWindowScene(S, S.GetHandle(), Folder / L"menu-local-properties.bmp");
		Grid.CancelEdit();
		Access::Select(S, Button);
		Access::Settle(S);
		SelectedControlScene(F, Button);
		Same();
		CaptureWindowScene(S, S.GetHandle(), Folder / L"menu-visual-grips.bmp");

		// Format menu of the designer, opened over the inspector with two controls selected.
		auto FormatEdit = F.Session().BeginEdit("Format capture fixture");
		const auto Second = FormatEdit.Insert("TButton", Root, Root, "SecondButton", false,
			std::array{ TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
					Geometry.Position.X = 60;
					Geometry.Position.Y = 230;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
		CHECK(F.Session().Commit(std::move(FormatEdit)));
		F.Session().Select(std::array<std::string_view, 2>{ Second, Button });
		Access::Settle(S);
		// The designer's menus opened with the mouse: the menu bar with File open,
		// File with New under the pointer, Edit, View, the Align submenu of Format
		// and the context menu of the design surface. geometry.txt lists the menu
		// bar, the dropdown windows and their rows relative to the menu bar's
		// top-left corner on the screen.
		auto& Bar = Access::MainMenuBar(S);
		auto& Headings = *Bar.ActionBar.Get();
		std::ofstream Geometry(Folder / L"geometry.txt");
		const auto Rect = [](const RECT& R)
		{
			return std::format("{},{},{}x{}", R.left, R.top, R.right - R.left, R.bottom - R.top);
		};
		const auto Narrow = [](std::wstring_view Text)
		{
			std::string Result;
			for (const auto C : Text)
				Result.push_back(static_cast<char>(C));
			return Result;
		};
		const auto ScreenRect = [](HWND Window, RECT R)
		{
			MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&R), 2);
			return R;
		};
		POINT Origin{};
		CHECK(ClientToScreen(Bar.GetHandle(), &Origin));
		const auto FromOrigin = [&](RECT R)
		{
			OffsetRect(&R, -Origin.x, -Origin.y);
			return R;
		};
		{
			LOGFONTW Font{};
			CHECK(GetObjectW(reinterpret_cast<HFONT>(SendMessageW(Bar.GetHandle(), WM_GETFONT, 0, 0)), sizeof(Font), &Font));
			RECT Client{};
			CHECK(GetClientRect(Bar.GetHandle(), &Client));
			Geometry << "font menubar " << Narrow(Font.lfFaceName) << " height " << Font.lfHeight << "\n";
			Geometry << "menubar bounds " << Rect(Client) << "\n";
			for (std::size_t I = 0; I < Headings.GetComponentCount(); ++I)
			{
				auto& Heading = Headings.GetItem(I);
				Geometry << "  heading \"" << Narrow(Heading.GetCaption()) << "\" bounds " << Rect(Bar.GetItemRect(Heading)) << "\n";
			}
		}
		// The action bar inside a dropdown window.
		const auto PopupBar = [](HWND Popup) -> TCustomActionBar&
		{
			auto* Control = reinterpret_cast<TWinControl*>(GetWindowLongPtrW(GetWindow(Popup, GW_CHILD), GWLP_USERDATA));
			auto* Result = dynamic_cast<TCustomActionBar*>(Control);
			CHECK(Result);
			if (!Result)
				throw TScenarioFailure{};
			return *Result;
		};
		const auto ItemCenter = [](TCustomActionBar& Owner, Dcl::TActionClientItem& Item)
		{
			const auto R = Owner.GetItemRect(Item);
			return MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
		};
		const auto Scene = [&](const wchar_t* Name, std::initializer_list<HWND> Popups)
		{
			RECT Bounds{};
			CHECK(GetWindowRect(S.GetHandle(), &Bounds));
			for (const auto Popup : Popups)
			{
				RECT R{};
				CHECK(GetWindowRect(Popup, &R));
				UnionRect(&Bounds, &Bounds, &R);
			}
			TImageBitmap Output(Bounds.right - Bounds.left, Bounds.bottom - Bounds.top);
			const RECT Background{ 0, 0, Output.Width, Output.Height };
			CHECK(FillRect(Output.Dc, &Background, GetSysColorBrush(COLOR_APPWORKSPACE)));
			std::vector<HWND> Windows{ S.GetHandle() };
			Windows.insert(Windows.end(), Popups);
			for (const auto Window : Windows)
			{
				PaintPendingScene(Window);
				RECT R{};
				CHECK(GetWindowRect(Window, &R));
				TImageBitmap Source(R.right - R.left, R.bottom - R.top);
				RenderOwnedWindow(Window, Source, 0);
				CHECK(BitBlt(Output.Dc, R.left - Bounds.left, R.top - Bounds.top, Source.Width, Source.Height, Source.Dc, 0, 0, SRCCOPY));
			}
			CHECK(GdiFlush());
			Output.Save(Folder / (std::wstring(Name) + L".bmp"));
			Geometry << "scene " << Narrow(Name) << " image " << Output.Width << "x" << Output.Height << " origin " << Origin.x - Bounds.left << ","
					 << Origin.y - Bounds.top << "\n";
		};
		// A dropdown window, its position relative to the item it opened from,
		// and its rows.
		const auto DumpDropdown = [&](const char* Name, HWND Popup, Dcl::TActionClients& Items, HWND OwnerWindow, RECT OwnerItem)
		{
			RECT Window{}, Client{};
			CHECK(GetWindowRect(Popup, &Window) && GetClientRect(Popup, &Client));
			Geometry << "dropdown " << Name << " window " << Rect(FromOrigin(Window)) << " client " << Rect(Client) << "\n";
			if (OwnerWindow)
			{
				const auto Item = ScreenRect(OwnerWindow, OwnerItem);
				Geometry << "  relative-to-owner-item dx " << Window.left - Item.left << " dy " << Window.top - Item.top << " owner-item-screen "
						 << Rect(FromOrigin(Item)) << " owner-right-gap " << Window.left - Item.right << " owner-bottom-gap "
						 << Window.top - Item.bottom << "\n";
			}
			auto& Owner = PopupBar(Popup);
			for (std::size_t I = 0; I < Items.GetComponentCount(); ++I)
			{
				auto& Item = Items.GetItem(I);
				if (Item.GetSeparator())
				{
					Geometry << "  separator bounds " << Rect(Owner.GetItemRect(Item)) << "\n";
					continue;
				}
				Geometry << "  item \"" << Narrow(Item.EffectiveCaption()) << "\" bounds " << Rect(Owner.GetItemRect(Item)) << " enabled "
						 << Item.CanExecute() << "\n";
			}
		};
		const auto Heading = [&](std::wstring_view Caption) -> Dcl::TActionClientItem&
		{
			std::size_t Index = 0;
			while (Index < Headings.GetComponentCount() && Headings.GetItem(Index).GetCaption() != Caption)
				++Index;
			CHECK(Index < Headings.GetComponentCount());
			return Headings.GetItem(Index);
		};
		const auto Child = [](Dcl::TActionClients& Items, std::wstring_view Caption) -> Dcl::TActionClientItem&
		{
			std::size_t Index = 0;
			while (Index < Items.GetComponentCount() && Items.GetItem(Index).EffectiveCaption() != Caption)
				++Index;
			CHECK(Index < Items.GetComponentCount());
			return Items.GetItem(Index);
		};
		// Clicks a heading; Inspect runs while its dropdown is open and closes it.
		const auto OpenHeading = [&](std::wstring_view Caption, const std::function<void(HWND, Dcl::TActionClients&)>& Inspect)
		{
			auto& Item = Heading(Caption);
			TActionPopupInput Input(S.GetHandle(),
				[&]() -> Dcl::TActionClients&
				{
					return Item;
				});
			Input.CloseFromInspection = true;
			Input.Inspect = [&](Dcl::TActionClients& Items)
			{
				Inspect(Input.PopupWindow, Items);
				CHECK(PostMessageW(S.GetHandle(), WM_CANCELMODE, 0, 0));
			};
			const auto Point = ItemCenter(Bar, Item);
			NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
			NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, Point);
			Input.Check();
			CHECK(Input.Opened == 1 && Input.Destroyed == 1);
		};
		OpenHeading(L"&File",
			[&](HWND Popup, Dcl::TActionClients& Items)
			{
				Scene(L"menubar-file", { Popup });
				auto& Owner = PopupBar(Popup);
				NativeSendMessage(Owner.GetHandle(), WM_MOUSEMOVE, 0, ItemCenter(Owner, Child(Items, L"&New")));
				Scene(L"file-menu", { Popup });
				DumpDropdown("file", Popup, Items, Bar.GetHandle(), Bar.GetItemRect(Heading(L"&File")));
			});
		OpenHeading(L"&Edit",
			[&](HWND Popup, Dcl::TActionClients& Items)
			{
				Scene(L"edit-menu", { Popup });
				DumpDropdown("edit", Popup, Items, Bar.GetHandle(), Bar.GetItemRect(Heading(L"&Edit")));
			});
		OpenHeading(L"&View",
			[&](HWND Popup, Dcl::TActionClients& Items)
			{
				Scene(L"view-menu", { Popup });
				DumpDropdown("view", Popup, Items, Bar.GetHandle(), Bar.GetItemRect(Heading(L"&View")));
			});
		OpenHeading(L"F&ormat",
			[&](HWND Popup, Dcl::TActionClients& Items)
			{
				auto& Owner = PopupBar(Popup);
				auto& Align = Child(Items, L"&Align");
				NativeSendMessage(Owner.GetHandle(), WM_MOUSEMOVE, 0, ItemCenter(Owner, Align));
				const auto Submenu = OwnedSubmenu(S.GetHandle(), Popup);
				Scene(L"align-submenu", { Popup, Submenu });
				DumpDropdown("format", Popup, Items, Bar.GetHandle(), Bar.GetItemRect(Heading(L"F&ormat")));
				DumpDropdown("align", Submenu, Align, Owner.GetHandle(), Owner.GetItemRect(Align));
			});
		{
			TDesignerContextInput Context(S);
			Context.CloseFromInspection = true;
			Context.Inspect = [&](Dcl::TActionClients& Items)
			{
				Scene(L"context-menu", { Context.PopupWindow });
				DumpDropdown("context", Context.PopupWindow, Items, nullptr, {});
				CHECK(PostMessageW(S.GetHandle(), WM_CANCELMODE, 0, 0));
			};
			auto& NativeButton = *Access::Preview(S).GetReference<TWinControl>(Button).Get();
			NativeSendMessage(NativeButton.GetHandle(), WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(10, 10));
			NativeSendMessage(NativeButton.GetHandle(), WM_RBUTTONUP, 0, MAKELPARAM(10, 10));
			Context.Check();
			CHECK(Context.Opened == 1 && !Context.PopupWindow);
		}
		CHECK(!F.App.GetLastException());
		return Failures ? 1 : 0;
	}

	int ActionCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& S = *F.Shell;
		auto Edit = F.Session().BeginEdit("Action capture fixture");
		const auto L = Edit.Insert("TActionList", F.Root(), {}, "Actions");
		const auto A = Edit.Insert("TAction", L, {}, "ApplyAction", false,
			std::array{ TFormProperty{ "Caption", std::string("Apply") }, TFormProperty{ "Shortcut", std::string("Ctrl+Shift+A") } });
		Edit.Insert("TAction", L, {}, "OtherAction", false,
			std::array{ TFormProperty{ "Caption", std::string("Apply") }, TFormProperty{ "Shortcut", std::string("Ctrl+Num +") } });
		Edit.SetEventSymbol(A, "OnExecute", "HandleApplyAction");
		Edit.SetEventSymbol(A, "OnUpdate", "HandleUpdateAction");
		Edit.SetProperties(F.Root(), std::array{ TFormProperty{ "ActionList", TDocumentReference(L) } });
		CHECK(F.Session().Commit(std::move(Edit)));
		Access::Select(S, A);
		Access::Settle(S);
		CHECK(F.Row("Caption").Value == L"Apply" && F.Row("Shortcut").Value == L"Ctrl+Shift+A" && F.Control<TListView>("ComponentTray").FindItem(L) &&
			!F.Control<TListView>("ComponentTray").FindItem(A));
		CaptureWindowScene(S, S.GetHandle(), Folder / L"action-properties.bmp");
		Access::InspectorPage(S, true);
		Access::Settle(S);
		CHECK(F.Row("OnExecute").Value == L"HandleApplyAction" && F.Row("OnUpdate").Value == L"HandleUpdateAction");
		CaptureWindowScene(S, S.GetHandle(), Folder / L"action-events.bmp");
		Access::InspectorPage(S, false);
		Access::Select(S, F.Root());
		Access::Settle(S);
		auto& Grid = F.Grid("ActionList");
		CHECK(Grid.SelectRow("property:ActionList") && Grid.BeginEdit());
		auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
		CHECK(Combo.GetCurrentIndex() == 1 && !Combo.GetDroppedDown());
		CaptureWindowScene(S, S.GetHandle(), Folder / L"form-action-reference.bmp");
		Grid.CancelEdit();
		CHECK(!F.App.GetLastException());
		return Failures ? 1 : 0;
	}

	int ListCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& S = *F.Shell;
		auto Edit = F.Session().BeginEdit("List capture fixture");
		const auto Id = Edit.Insert("TListBox", F.Root(), F.Root(), "ListBox", true,
			std::array{ TFormProperty{ "Items", ListFixture::Strings({ "Red", "", "Red", "" }) }, TFormProperty{ "SelectedIndices", TIndexSet{ 1 } },
				TFormProperty{ "Caption", std::string("Independent title") },
				TFormProperty("Geometry",
					[&]
					{
						auto Geometry =
							std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TListBox::StaticClass().FindDefault("Geometry")));
						Geometry.Position.X = 70;
						Geometry.Position.Y = 60;
						return Dcl::TControlGeometry{ Geometry };
					}()) });
		Edit.SetEventSymbol(Id, "OnSelectionChange", "HandleListChoice");
		CHECK(F.Session().Commit(std::move(Edit)));
		Access::Select(S, Id);
		Access::Settle(S);
		SelectedControlScene(F, Id);
		const auto Save = [&](const wchar_t* Name)
		{
			SelectedControlScene(F, Id);
			CaptureWindowScene(S, S.GetHandle(), Folder / Name);
		};
		CHECK(F.Row("Geometry.width").Value == L"120" && F.Row("Geometry.height").Value == L"96" && F.Row("Caption").Value == L"Independent title");
		Save(L"list-properties.bmp");

		Access::InspectorPage(S, true);
		Access::Settle(S);
		CHECK(F.Row("OnSelectionChange").Value == L"HandleListChoice");
		Save(L"list-events.bmp");
		CHECK(!F.App.GetLastException());
		return Failures ? 1 : 0;
	}

	int ComboCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& S = *F.Shell;
		auto Edit = F.Session().BeginEdit("Combo capture fixture");
		const auto Id = Edit.Insert("TComboBox", F.Root(), F.Root(), "ComboBox", true,
			std::array{ TFormProperty{ "Items", ComboFixture::Strings({ "Red", "", "Red", "" }) },
				TFormProperty{ "SelectedIndex", std::int64_t{ 2 } }, TFormProperty{ "Caption", std::string("Red") },
				TFormProperty("Geometry",
					[&]
					{
						auto Geometry =
							std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TComboBox::StaticClass().FindDefault("Geometry")));
						Geometry.Position.X = 70;
						Geometry.Position.Y = 60;
						Geometry.Width = 260;
						return Dcl::TControlGeometry{ Geometry };
					}()) });
		CHECK(F.Session().Commit(std::move(Edit)));
		Access::Select(S, Id);
		Access::Settle(S);
		SelectedControlScene(F, Id);
		const auto Save = [&](const wchar_t* Name)
		{
			SelectedControlScene(F, Id);
			CaptureWindowScene(S, S.GetHandle(), Folder / Name);
		};
		Save(L"combo-list-properties.bmp");

		auto Editable = F.Session().BeginEdit("Editable combo capture");
		Editable.SetProperties(
			Id, std::array{ TFormProperty{ "Style", std::int64_t{ 1 } }, TFormProperty{ "Caption", std::string("Editable text") } });
		Editable.SetEventSymbol(Id, "OnEditChange", "HandleComboInput");
		Editable.SetEventSymbol(Id, "OnSelectionChange", "HandleComboChoice");
		CHECK(F.Session().Commit(std::move(Editable)));
		SelectedControlStep(F, Id);
		CHECK(F.Row("Style").Value == L"DropDown" && F.Row("SelectedIndex").Value == L"-1");
		Save(L"combo-editable-properties.bmp");
		Access::InspectorPage(S, true);
		Access::Settle(S);
		CHECK(F.Row("OnEditChange").Value == L"HandleComboInput");
		Save(L"combo-events.bmp");
		CHECK(!F.App.GetLastException());
		return Failures ? 1 : 0;
	}

	int TextEditStateCheck()
	{
		TFixture F(true);
		TextEditStates(F, true, [](const wchar_t*) {});
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

	int ToolboxCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& Shell = *F.Shell;
		auto& List = F.Control<TListView>("Toolbox");
		const auto Capture = [&](const wchar_t* File)
		{
			Access::Settle(Shell);
			CaptureWindowScene(Shell, Shell.GetHandle(), Folder / File);
		};
		Capture(L"toolbox-default.bmp");
		const auto Pages = List.GetGroups();
		for (const auto& Page : Pages.GetValues())
			List.SetGroupCollapsed(Page.Key, true);
		Capture(L"toolbox-pages.bmp");
		F.Control<TSearchBox>("ToolboxFilter").SetText(L"numeric");
		DesignerToolboxInput(Shell, "TNumericUpDown");
		Capture(L"toolbox-search.bmp");
		return Failures ? 1 : 0;
	}

	// The inspector of a selected button: unfocused with Caption selected, then
	// focused, then in alphabetical order. inspector.txt gives the inspector
	// tool's rectangle in each window capture and the grid's row metrics.
	int InspectorCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F(true);
		auto& S = *F.Shell;
		Access::Settle(S);
		F.Place(70, 60);
		Access::Settle(S);
		S.SetGeometry(TFormGeometry{ { 30, 30 }, PixelsToLogical(TPixelSize{ 1280, 800 }, *S.GetWindowDpi()) });
		Access::Settle(S);
		Access::InspectorPage(S, false);
		auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
		CHECK(Grid.SelectRow("property:Caption"));
		SetFocus(F.Control<TComboBox>("ComponentSelector").GetHandle());
		Access::Settle(S);
		std::ofstream Text(Folder / L"inspector.txt");
		const auto Scene = [&](const wchar_t* Name)
		{
			Access::Settle(S);
			CaptureWindowScene(S, S.GetHandle(), Folder / (std::wstring(Name) + L".bmp"));
			RECT Window{}, Tool{};
			CHECK(GetWindowRect(S.GetHandle(), &Window) && GetWindowRect(Access::Tool(S, 2).GetHandle(), &Tool));
			Text << "scene " << std::filesystem::path(Name).string() << " tool " << Tool.left - Window.left << "," << Tool.top - Window.top << ","
				 << Tool.right - Tool.left << "x" << Tool.bottom - Tool.top << " row-height " << Grid.GetRowHeightPixels().value_or(0) << "\n";
		};
		// The view switch toolbar relative to the inspector tool: its window,
		// native padding and button size, and every item rectangle.
		{
			Access::Settle(S);
			const auto Bar = Access::InspectorToolbar(S).GetHandle();
			RECT Tool{}, Window{}, Selector{}, Frame{};
			CHECK(GetWindowRect(Access::Tool(S, 2).GetHandle(), &Tool) && GetWindowRect(Bar, &Window));
			CHECK(GetWindowRect(F.Control<TComboBox>("ComponentSelector").GetHandle(), &Selector));
			CHECK(GetWindowRect(F.Control<TPanel>("InspectorFrame").GetHandle(), &Frame));
			const auto Padding = NativeSendMessage(Bar, TB_GETPADDING, 0, 0);
			const auto Size = NativeSendMessage(Bar, TB_GETBUTTONSIZE, 0, 0);
			Text << "toolbar " << Window.left - Tool.left << "," << Window.top - Tool.top << "," << Window.right - Window.left << "x"
				 << Window.bottom - Window.top << " selector-bottom " << Selector.bottom - Tool.top << " frame-top " << Frame.top - Tool.top
				 << " padding " << LOWORD(Padding) << "," << HIWORD(Padding) << " button " << LOWORD(Size) << "x" << HIWORD(Size) << "\n";
			const auto Count = NativeSendMessage(Bar, TB_BUTTONCOUNT, 0, 0);
			for (LRESULT Index = 0; Index < Count; ++Index)
			{
				RECT Item{};
				NativeSendMessage(Bar, TB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Item));
				Text << "  item " << Index << " " << Item.left << "," << Item.top << "," << Item.right - Item.left << "x" << Item.bottom - Item.top
					 << "\n";
			}
		}
		Scene(L"inspector-categorized");
		SetFocus(Grid.GetHandle());
		Scene(L"inspector-focused");
		Access::InspectorSort(S, TPropertySort::Alphabetical);
		CHECK(Grid.SelectRow("property:Caption"));
		SetFocus(F.Control<TComboBox>("ComponentSelector").GetHandle());
		Scene(L"inspector-alphabetical");
		Access::InspectorSort(S, TPropertySort::Categorized);
		CHECK(!F.App.GetLastException());
		return Failures ? 1 : 0;
	}

	int LayoutCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);

		TFixture F(true);
		auto& S = *F.Shell;
		Access::Settle(S);
		F.Place(70, 60);
		Access::Settle(S);
		const auto RowHeight = F.Control<TPropertyGrid>("PropertiesGrid").GetRowHeightPixels().value();
		for (const auto Size : std::array<POINT, 2>{ { { 960, 600 }, { 1280, 800 } } })
		{
			RECT Outer{}, Client{};
			CHECK(GetWindowRect(S.GetHandle(), &Outer) && GetClientRect(S.GetHandle(), &Client));
			S.SetGeometry(
				TFormGeometry{ { 30, 30 }, PixelsToLogical(TPixelSize{ static_cast<int>(Size.x), static_cast<int>(Size.y) }, *S.GetWindowDpi()) });
			Access::Settle(S);
			CHECK(NativeSendMessage(S.GetHandle(), QueryCommandReady, 0, 0));
			CHECK(GetClientRect(S.GetHandle(), &Client) && Client.right == Size.x && Client.bottom == Size.y);
			NativeChromeInvariant(S);
			CHECK(F.Control<TPropertyGrid>("PropertiesGrid").GetRowHeightPixels().value() == RowHeight);
			const auto Name = L"shell-" + std::to_wstring(Size.x) + L"x" + std::to_wstring(Size.y) + L".bmp";
			CaptureWindowScene(S, S.GetHandle(), Folder / Name);
			RECT Extended{};
			CHECK(DwmGetWindowAttribute(S.GetHandle(), DWMWA_EXTENDED_FRAME_BOUNDS, &Extended, sizeof(Extended)) == S_OK);
			const auto Frame = Access::Scene(S);
			std::ofstream Metadata(Folder / (Name + L".json"));
			Metadata << "{\"client\":[" << Size.x << "," << Size.y << "],\"dpi\":" << GetDpiForWindow(S.GetHandle()) << ",\"documentRoot\":\""
					 << F.Root() << "\",\"selected\":\"" << Access::Selected(S) << "\",\"nativeGeneration\":" << Frame.NativeGeneration
					 << ",\"extendedFrame\":[" << Extended.left << "," << Extended.top << "," << Extended.right << "," << Extended.bottom << "]"
					 << ",\"method\":\"DWMWA_EXTENDED_FRAME_BOUNDS; pending-only RedrawWindow; one DwmFlush; visible screen pixels\"}\n";
		}
		// The toolbar band moved towards the end of the tray, as a grip drag leaves it:
		// the tray clips the toolbar, which shows its overflow chevron.
		{
			auto& Tray = F.Control<TControlBar>("ToolbarTray");
			auto& Toolbar = F.Control<TToolBar>("Toolbar");
			const auto Home = Tray.GetBandPosition(Toolbar);
			Tray.SetBandPosition(Toolbar, TLogicalPoint{ 900, Home.Y });
			Access::Settle(S);
			CaptureWindowScene(S, S.GetHandle(), Folder / L"toolbar-overflow.bmp");
			Tray.SetBandPosition(Toolbar, Home);
			Access::Settle(S);
		}
		// A rearranged tool layout: the components above the inspector, the tray as a tab beside the inspector.
		CHECK(Access::Tool(S, 1).ManualDock(Access::Body(S), TAlign::Top, &Access::Tool(S, 2)));
		CHECK(Access::Tool(S, 3).ManualDock(Access::Body(S), TAlign::Client, &Access::Tool(S, 2)));
		Access::Settle(S);
		CaptureWindowScene(S, S.GetHandle(), Folder / L"designer-rearranged.bmp");
		F.Click(K::ResetLayout);
		Access::Settle(S);
		const auto Button = Access::Selected(S);
		auto Edit = F.Session().BeginEdit("Capture hierarchy");
		const auto Panel = Edit.Insert("TPanel", F.Root(), F.Root(), "Panel1", false,
			std::array{ TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPanel::StaticClass().FindDefault("Geometry")));
					Geometry.Position.X = 45;
					Geometry.Position.Y = 35;
					Geometry.Width = 250;
					Geometry.Height = 180;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
		Edit.SetParent(Button, Panel);
		const auto Data = Edit.Insert("TComponent", Panel, {}, "Data1", false);
		CHECK(F.Session().Commit(std::move(Edit)));
		Access::Refresh(S);
		F.Select(Button);
		Access::Settle(S);
		auto& Projection = F.Control<TComboBox>("BrowserProjection");
		const auto Project = [&](WPARAM Index)
		{
			NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, Index, 0);
			NativeSendMessage(GetParent(Projection.GetHandle()), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE),
				reinterpret_cast<LPARAM>(Projection.GetHandle()));
			Access::Settle(S);
		};
		// Panel1 with the reparented Button1 inside it, before any copy overlaps it.
		Project(1);
		CaptureWindowScene(S, S.GetHandle(), Folder / L"parents-properties.bmp");
		Access::InspectorPage(S, true);
		Access::Settle(S);
		CaptureWindowScene(S, S.GetHandle(), Folder / L"parents-events.bmp");
		Access::InspectorPage(S, false);
		Project(0);
		F.Select(Panel);
		Access::Settle(S);
		F.Click(K::Copy);
		F.Select(F.Root());
		F.Click(K::Paste);
		CHECK(F.Session().GetSelection().size() == 1);
		const auto PastedPanel = Access::Selected(S);
		CHECK(PastedPanel != Panel && Node(F.Snapshot().GetDocument(), PastedPanel).Name == "Panel2");
		const auto PastedData = Node(F.Snapshot().GetDocument(), PastedPanel).Components.front();
		CHECK(Node(F.Snapshot().GetDocument(), PastedData).Class == "TComponent" && Node(F.Snapshot().GetDocument(), PastedData).Name == "Data1" &&
			!Node(F.Snapshot().GetDocument(), PastedData).HasParent);
		Access::Settle(S);
		CaptureWindowScene(S, S.GetHandle(), Folder / L"ownership-properties.bmp");
		// The pasted copy lies over Panel1; behind it, Button1 stays visible for the scenes below.
		F.Click(K::SendBack);
		Access::Settle(S);
		Project(1);
		Access::InspectorPage(S, true);
		F.Select(Data);
		Access::Settle(S);
		CaptureWindowScene(S, S.GetHandle(), Folder / L"nonvisual-events.bmp");
		Access::InspectorPage(S, false);
		F.Select(Button);
		Access::Settle(S);
		SelectorInvariant(S);
		SelectorPixels(S);
		auto& Split = Access::DescriptionSplitter(S);
		NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 2));
		NativeSendMessage(Split.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(20, -58));
		SelectorInvariant(S);
		CHECK(Split.GetIsResizing() && Split.GetProposedExtent() == 156);
		CaptureWindowScene(S, S.GetHandle(), Folder / L"splitter-ghost.bmp");
		{
			RECT Extended{};
			CHECK(DwmGetWindowAttribute(S.GetHandle(), DWMWA_EXTENDED_FRAME_BOUNDS, &Extended, sizeof(Extended)) == S_OK);
			std::ofstream Metadata(Folder / L"splitter-ghost.bmp.json");
			Metadata << "{\"client\":[1280,800],\"dpi\":" << GetDpiForWindow(S.GetHandle()) << ",\"documentRoot\":\"" << F.Root()
					 << "\",\"selected\":\"" << Access::Selected(S) << "\",\"proposedExtent\":" << *Split.GetProposedExtent()
					 << ",\"unchangedPaneExtent\":" << RequireComponent<TPanel>(S, "DescriptionPane").GetNativeBounds().value().Height
					 << ",\"extendedFrame\":[" << Extended.left << "," << Extended.top << "," << Extended.right << "," << Extended.bottom
					 << "],\"method\":\"DWMWA_EXTENDED_FRAME_BOUNDS; pending-only RedrawWindow; one DwmFlush; visible screen pixels\"}\n";
		}
		NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
		CHECK(!Split.GetIsResizing());
		Access::Settle(S);
		F.Type("Geometry.width", L"invalid width");
		F.Commit();
		CHECK(F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit());
		CaptureWindowScene(S, S.GetHandle(), Folder / L"property-error.bmp");
		F.Cancel();
		auto Multiline = F.Session().BeginEdit("Multi-line caption capture");
		Multiline.SetProperties(Button,
			std::array{ TFormProperty{ "Caption", std::string("Line one\nLine two") }, TFormProperty{ "WordWrap", true },
				TFormProperty("Geometry",
					[&]
					{
						auto Geometry = std::get<Dcl::TChildGeometry>(
							std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Button), "Geometry")));
						Geometry.Height = 40;
						return Dcl::TControlGeometry{ Geometry };
					}()) });
		CHECK(F.Session().Commit(std::move(Multiline)));
		F.Click(K::ToggleDescription);
		F.Click(K::ToggleDescription);
		CHECK(F.Control<TPropertyGrid>("PropertiesGrid").SelectRow("property:Caption"));
		Access::Settle(S);
		CHECK(F.Row("Caption").Editor == TPropertyEditorKind::Dialog && Access::Canvas(S).IsViewActive());
		CaptureWindowScene(S, S.GetHandle(), Folder / L"property-multiline.bmp");
		DesignerToolboxInput(S, "TPanel");
		Access::Settle(S);
		CHECK(Access::Armed(S) == "TPanel" && F.Control<TListView>("Toolbox").GetSelectedKey() == "TPanel");
		CaptureWindowScene(S, S.GetHandle(), Folder / L"toolbox-armed.bmp");
		F.Click(K::Pointer);
		Access::Settle(S);
		auto TrayEdit = F.Session().BeginEdit("Tray capture");
		const auto Duplicate = TrayEdit.Insert("TComponent", F.Root(), {}, "Data1", false);
		TrayEdit.Insert("TComponent", F.Root(), {}, "BackgroundWorkerWithAnExtendedName", false);
		CHECK(F.Session().Commit(std::move(TrayEdit)));
		F.Select(Duplicate);
		Access::Settle(S);
		CHECK(F.Control<TListView>("ComponentTray").GetItems().GetCount() == 4 && F.Control<TListView>("ComponentTray").FindItem(PastedData) &&
			F.Control<TListView>("ComponentTray").GetSelectedKey() == Duplicate);
		CHECK(F.Control<TListView>("ComponentTray").FindItem(Data)->Text == L"Data1" &&
			F.Control<TListView>("ComponentTray").FindItem(Data)->ToolTip == L"Form1/Panel1/Data1");
		CHECK(F.Control<TListView>("ComponentTray").FindItem(Duplicate)->Text == L"Data1" &&
			F.Control<TListView>("ComponentTray").FindItem(Duplicate)->ToolTip == L"Form1/Data1");
		CaptureWindowScene(S, S.GetHandle(), Folder / L"component-tray.bmp");
		F.Click(K::Undo);
		Access::Settle(S);
		Access::FailPreview(S);
		F.Click(K::RetryPreview);
		Access::Settle(S);
		CHECK(F.Control<TTextEdit>("PreviewState").GetVisible() && !Access::Canvas(S).GetVisible());
		CaptureWindowScene(S, S.GetHandle(), Folder / L"preview-unavailable.bmp");
		F.Click(K::RetryPreview);
		Access::Settle(S);
		CHECK(Access::Canvas(S).IsViewActive() && !F.Control<TTextEdit>("PreviewState").GetVisible());
		Access::InspectorPage(S, true);
		F.Select(Data);
		Access::Settle(S);
		auto& Selector = F.Control<TComboBox>("ComponentSelector");
		const ::DclTests::TDesktopBoundaryState DesktopBefore;
		Selector.SetDroppedDown(true);
		COMBOBOXINFO Info{ sizeof(Info) };
		CHECK(GetComboBoxInfo(Selector.GetHandle(), &Info));
		CaptureWindowScene(S, Info.hwndList, Folder / L"component-selector-popup.bmp", false, Selector.GetHandle());
		Selector.SetDroppedDown(false);
		CHECK(!Selector.GetDroppedDown() && !GetCapture() && !IsWindowVisible(Info.hwndList));
		F.Select(Button);
		Access::InspectorPage(S, false);
		F.Click(K::Copy);
		Access::Settle(S);
		CaptureCanvasContext(F, Folder, Button);
		CHECK(!S.GetNativePopupActive());
		CHECK(!F.App.GetLastException());
		return Failures ? 1 : 0;
	}
} // namespace DclTests::DesignerShell
