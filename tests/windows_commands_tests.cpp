#include "../src/platform/windows/image_test_access.hpp"
#include "accessibility_native_menu_client.hpp"
#include "scoped_keyboard_state.hpp"
#include "native_menu_input.hpp"
#include "private_desktop.hpp"
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_application_events.hpp>
#include "native_fixture.hpp"
#include "window_image_diagnostics.hpp"
#include "image_list_document.hpp"
#include "binding_fixture_document.hpp"
#include "../src/platform/windows/form_mnemonics.hpp"
#include "accessibility_toolbar_tests.hpp"
#include "toolbar_mnemonic_boundary.hpp"
#include <dcl/windows_menus.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/forms.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_image_edit.hpp>
#include <dcl/windows_design.hpp>
#include "../src/platform/windows/command_test_access.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "../src/platform/windows/owned_forms_access.hpp"
#include "test_support.hpp"
#include "image_error_expectation.hpp"
#include <commctrl.h>
#include <array>
#include <functional>
#include <system_error>
#include <tuple>

namespace DclTests::Commands
{
	using namespace Dcl;
	using namespace DclTests;

	namespace
	{
		class TList final : public TActionList
		{
		public:
			explicit TList(TConstructionKey K)
				: TActionList(K)
			{
			}

			unsigned Attempts = 0;
			std::function<bool(TActionId)> Before;

		protected:
			bool BeforeExecute(TActionId Id) override
			{
				++Attempts;
				auto Call = Before;
				return !Call || Call(Id);
			}
		};

		struct TFixture
		{
			struct TFixtureTag
			{
			};

			TNativeFixtureLease<TFixtureTag> Lease;
			TUiContext& Ui = Lease.Ui();
			TApplication& App = Lease.App();
			const std::optional<TDeferredFailure> IncomingDeferred = App.GetLastDeferredFailure();
			TComponentPtr<TForm>& Form = Lease.Host();
			TList& List = Form->Create<TList>();
			TAction& Action = List.Add();
			TMainMenu& Menu = Form->Create<TMainMenu>();
			TMenuItem& File = Menu.AddItem(TMenuItemKind::Submenu);
			TMenuItem& Item = File.AddItem(TMenuItemKind::Command);
			unsigned Calls = 0, Updates = 0, Openings = 0, SetupReceipts = 0;
			std::function<void(UINT)> Actor;
			std::function<void()> CommandHook;
			TScopedKeyboardState Keyboard;
			static constexpr UINT Setup = WM_APP + 210, Finish = WM_APP + 211;

			explicit TFixture(TDesktopPolicy Policy = TDesktopPolicy::Hidden)
			{
				Form->Caption = L"DCL command tests";
				Action.Caption = L"&Invoke";
				Action.SetShortcut(TShortcut{ 'Q', true });
				Action.GetOnExecute().BindRuntime(*Form,
					[this](TComponent& Sender)
					{
						CHECK(&Sender == &Action);
						++Calls;
					});
				Action.GetOnUpdate().BindRuntime(*Form,
					[this](TComponent& Sender)
					{
						CHECK(&Sender == &Action);
						++Updates;
					});
				File.Caption = L"&File";
				Item.SetAction(TComponentRef<TAction>(Action));
				Form->SetActionList(TComponentRef<TActionList>(List));
				Form->SetMainMenu(TComponentRef<TMainMenu>(Menu));
				RealizeHost(*Form, Policy);
				CHECK(SetWindowSubclass(Form->GetHandle(), Hook, 191, reinterpret_cast<DWORD_PTR>(this)));
				Menu.GetOnOpening().BindRuntime(*Form,
					[this](TComponent&)
					{
						++Openings;
						CHECK(PostMessageW(Form->GetHandle(), Finish, 0, 0));
					});
			}

			static LRESULT CALLBACK Hook(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& F = *reinterpret_cast<TFixture*>(Data);
				if (M == WM_COMMAND && HIWORD(W) == 1 && F.CommandHook)
				{
					auto Call = std::move(F.CommandHook);
					Call();
				}
				if (M == Setup || M == Finish)
				{
					if (M == Setup)
						++F.SetupReceipts;
					auto Call = F.Actor;
					if (Call)
					{
						Call(M);
					}
					return 0;
				}
				if (M == WM_NCDESTROY)
				{
					RemoveWindowSubclass(H, Hook, Id);
				}
				return DefSubclassProc(H, M, W, L);
			}

			void QueueKey(HWND Target, UINT Key, bool Control = false, bool Alt = false)
			{
				std::array<BYTE, 256> State{};
				State[VK_CONTROL] = Control ? 0x80 : 0;
				State[VK_MENU] = Alt ? 0x80 : 0;
				Keyboard.Set(State);
				SetFocus(Target);
				CHECK(GetFocus() == Target);
				CHECK(PostMessageW(Target, Alt ? WM_SYSKEYDOWN : WM_KEYDOWN, Key, Alt ? (LPARAM{ 1 } << 29) : 0));
			}

			bool DeferredHistoryUnchanged() const
			{
				const auto current = App.GetLastDeferredFailure();
				if (current.has_value() != IncomingDeferred.has_value())
					return false;
				return !current || (current->Source == IncomingDeferred->Source && current->Exception == IncomingDeferred->Exception);
			}

			void End()
			{
				Keyboard.Restore();
				Form->Close();
			}

			MENUITEMINFOW NativeItem()
			{
				MENUITEMINFOW I{};
				I.cbSize = sizeof(I);
				I.fMask = MIIM_ID | MIIM_STATE;
				CHECK(GetMenuItemInfoW(GetSubMenu(Menu.GetHandle(), 0), 0, TRUE, &I));
				return I;
			}

			std::wstring NativeText()
			{
				std::array<wchar_t, 128> Text{};
				CHECK(GetMenuStringW(GetSubMenu(Menu.GetHandle(), 0), 0, Text.data(), 128, MF_BYPOSITION) > 0);
				return Text.data();
			}
		};

#include "toolbar_mnemonic_tests.inc"
#include "menu_structure_tests.inc"
#include "menu_command_delivery_tests.inc"
#include "action_list_command_tests.inc"
#include "main_menu_command_tests.inc"
#include "popup_consumer_owner_tests.inc"

		void RecycleActionIds()
		{
			TFixture F;
			const auto Window = F.Form->GetHandle();
			auto& List = F.List;
			auto& Old = List.Add();
			const auto Retired = Old.GetActionId();
			CHECK(PostMessageW(Window, WM_COMMAND, MAKEWPARAM(Retired, 1), 0));
			List.Erase(Old);
			for (unsigned I = 2; I < 0x7000; ++I)
				List.Erase(List.Add());
			auto& Replacement = List.Add();
			CHECK(Replacement.GetActionId() == Retired && List.Find(Retired).Get() == &Replacement);
			int Calls = 0;
			Replacement.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Calls;
				});
			MSG Queued{};
			CHECK(PeekMessageW(&Queued, Window, WM_COMMAND, WM_COMMAND, PM_REMOVE) && Queued.wParam == MAKEWPARAM(Retired, 1));
			DispatchMessageW(&Queued);
			CHECK(Calls == 0);
			CHECK(Replacement.Execute() && Calls == 1);
		}

		void Logical()
		{
			RecycleActionIds();
			PopupConsumerOwnership();
			TFixture F;
			CHECK(F.Action.GetActionId() == 0x1000 && F.List.GetActionCount() == 1);
			CHECK(F.List.Find(F.Action.GetActionId()).Get() == &F.Action);
			CHECK(F.Action.Execute() && F.Calls == 1 && F.List.Attempts == 1 && !F.Action.GetChecked());
			F.Action.Enabled = false;
			CHECK(!F.Action.Execute() && F.Calls == 1 && F.List.Attempts == 2);
			F.Action.Enabled = true;
			F.List.Before = [](TActionId)
			{
				return false;
			};
			CHECK(!F.Action.Execute() && F.Calls == 1 && F.List.Attempts == 3);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.SetShortcut(TShortcut{ VK_RETURN });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.SetShortcut(TShortcut{ VK_LBUTTON, true });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.SetShortcut(TShortcut{ VK_CONTROL, true });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.SetShortcut(TShortcut{ VK_OEM_1, true });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.SetShortcut(TShortcut{ 0x07, true });
				}));
			CHECK((F.Action.GetShortcut() == TShortcut{ 'Q', true }));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.Caption = L"Bad\ncaption";
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Action.ImageIndex = -2;
				}));
			auto& Other = F.List.Add();
			CHECK(Other.GetActionId() == 0x1001);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Other.SetShortcut(F.Action.GetShortcut());
				}));
			CHECK(!Other.GetShortcut());
			const auto Id = Other.GetActionId();
			F.List.Erase(Other);
			CHECK(!F.List.Find(Id));
			CHECK(F.List.Add().GetActionId() == 0x1002);
			auto DesignAction = MakeComponent<TAction>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			CHECK(DesignAction->GetMode() == TCreationMode::Design && DesignAction->GetActionId() == 0);
			CHECK(TAction::StaticClass().FindProperty("Caption")->GetRole() == TPropertyRole::PersistentValue);
			CHECK(TAction::StaticClass().FindProperty("ActionId")->IsReadOnly());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TAction::StaticClass().FindProperty("Caption")->Validate(std::wstring(L"Bad\ncaption"));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					TAction::StaticClass().FindProperty("ImageIndex")->Validate(std::int64_t{ -2 });
				}));
			const auto Table = F.List.GetAcceleratorHandle();
			F.Action.SetShortcut(F.Action.GetShortcut());
			F.Action.Enabled = F.Action.GetEnabled();
			CHECK(Table == F.List.GetAcceleratorHandle());
			CHECK(!F.List.Execute(0x7777) && F.List.Attempts == 4);
			TLoadCoordinator Load(F.Ui);
			auto Pending = MakeComponent<TList>(Load.GetConstructionContext());
			auto& PendingAction = Pending->Add();
			unsigned PendingCalls = 0;
			PendingAction.GetOnExecute().BindRuntime(*Pending,
				[&](TComponent&)
				{
					++PendingCalls;
				});
			CHECK(!PendingAction.Execute() && Pending->Attempts == 0);
			Load.Commit();
			CHECK(PendingAction.Execute() && PendingCalls == 1 && Pending->Attempts == 1);
			TClassRegistry Registry;
			RegisterWindowsClasses(Registry);
			CHECK(Registry.Find("TAction") == &TAction::StaticClass() && Registry.Find("TActionList") == &TActionList::StaticClass() &&
				Registry.Find("TMainMenu") == &TMainMenu::StaticClass() && Registry.Find("TMenuItem") == &TMenuItem::StaticClass());
			ActionAdmission(F);
			MenuAdmission(F);
		}

#include "menu_image_tests.inc"

		void PreparedActions(TFixture& F)
		{
			const std::array Patches{ TPropertyAssignment{ "Caption", std::wstring(L"&Prepared") },
				TPropertyAssignment{ "Hint", std::wstring(64, L'h') }, TPropertyAssignment{ "Enabled", false },
				TPropertyAssignment{ "Checked", true }, TPropertyAssignment{ "ImageIndex", std::int64_t{ 0 } },
				TPropertyAssignment{ "Shortcut", std::wstring(L"Ctrl+W") } };
			const auto Snapshot = [&]
			{
				return std::tuple{ std::wstring(F.Action.GetCaption()), std::wstring(F.Action.GetHint()), F.Action.GetEnabled(),
					F.Action.GetChecked(), F.Action.GetImageIndex(), F.Action.GetShortcut(), F.Calls };
			};
			for (const auto& Patch : Patches)
			{
				const auto* Property = F.Action.StaticClass().FindProperty(Patch.Name);
				const auto BeforeValue = Property->Get(F.Action);
				const auto Before = Snapshot();
				const auto Table = F.List.GetAcceleratorHandle();
				const auto Menu = F.Menu.GetHandle();

				{
					auto Write = F.Action.StaticClass().PrepareEdit(F.Action, std::span(&Patch, 1));
					CHECK(Snapshot() == Before && F.List.GetAcceleratorHandle() == Table && F.Menu.GetHandle() == Menu);
					Write.Apply();
					CHECK(Write.WasPublished());
				}
				F.List.Update();
				if (Patch.Name == "Caption")
					CHECK(F.NativeText() == L"&Prepared\tCtrl+Q");
				if (Patch.Name == "Enabled")
					CHECK(F.NativeItem().fState & MFS_DISABLED);
				if (Patch.Name == "Checked")
					CHECK(F.NativeItem().fState & MFS_CHECKED);
				if (Patch.Name == "Shortcut")
				{
					ACCEL Entry{};
					CHECK(CopyAcceleratorTableW(F.List.GetAcceleratorHandle(), &Entry, 1) == 1 && Entry.key == 'W');
					CHECK(F.NativeText() == L"&Invoke\tCtrl+W");
				}
				Property->Set(F.Action, BeforeValue);
				F.List.Update();
				CHECK(Snapshot() == Before);
			}
			auto Independent =
				F.Action.StaticClass().PrepareEdit(F.Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Independent") } });
			const auto BeforeIndependent = Detail::TCommandTestAccess::ObservePending(*F.Form);
			const auto IndependentRoot = F.Menu.GetHandle();
			const auto IndependentId = F.Item.GetNativeCommandId();
			F.Action.SetEnabled(false);
			const auto AfterIndependent = Detail::TCommandTestAccess::ObservePending(*F.Form);
			std::printf(
				"PREPARED_ACTION_INDEPENDENT current=%d caption=[%ls] enabled=%d revision=%llu/%llu epoch=%llu/%llu root=%p/%p item=%llu action=%llu id=%u/%u%c",
				Independent.IsCurrent(), std::wstring(F.Action.GetCaption()).c_str(), F.Action.GetEnabled(), BeforeIndependent.Revision,
				AfterIndependent.Revision, BeforeIndependent.Epoch, AfterIndependent.Epoch, IndependentRoot, F.Menu.GetHandle(), F.Item.GetIdentity(),
				F.Item.GetAction().GetIdentity(), IndependentId, F.Item.GetNativeCommandId(), 10);
			CHECK(Independent.IsCurrent() && F.Menu.GetHandle() == IndependentRoot && F.Item.GetNativeCommandId() == IndependentId &&
				BeforeIndependent.Epoch == AfterIndependent.Epoch);
			Independent.Apply();
			CHECK(F.Action.GetCaption() == L"Independent" && !F.Action.GetEnabled());
			F.Action.SetCaption(L"&Invoke");
			F.Action.SetEnabled(true);
			F.List.Update();
			auto Stale = F.Action.StaticClass().PrepareEdit(F.Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Stale") } });
			F.Action.SetCaption(L"Newer");
			CHECK(!Stale.IsCurrent() &&
				Throws<std::logic_error>(
					[&]
					{
						Stale.Apply();
					}) &&
				F.Action.GetCaption() == L"Newer");
			F.Action.SetCaption(L"&Invoke");
			F.List.Update();
		}

		void PreparedMenus(TFixture& F)
		{
			const auto Snapshot = [&]
			{
				return std::tuple{ F.Item.GetKind(), std::wstring(F.Item.GetLocalCaption()), F.Item.GetLocalEnabled(), F.Item.GetLocalChecked(),
					F.Item.GetAction().GetIdentity(), F.Calls };
			};
			for (unsigned Family = 0; Family < 5; ++Family)
			{
				if (Family >= 2)
					F.Item.SetAction({});
				const auto Before = Snapshot();
				const auto Menu = F.Menu.GetHandle();
				const auto Kind = F.Item.GetKind();
				const auto Caption = std::wstring(F.Item.GetLocalCaption());
				const auto Enabled = F.Item.GetLocalEnabled(), Checked = F.Item.GetLocalChecked();
				const auto Action = F.Item.GetAction();
				std::vector<TPropertyAssignment> Patch;
				if (Family == 0)
					Patch.emplace_back("Caption", std::wstring(64, L'm'));
				if (Family == 1)
					Patch.emplace_back("Action", TComponentRef<TComponent>{});
				if (Family == 2)
				{
					Patch.emplace_back("Caption", std::wstring(L"&Prepared local"));
					Patch.emplace_back("Enabled", false);
					Patch.emplace_back("Checked", true);
				}
				if (Family == 3)
					Patch.emplace_back("Kind", std::int64_t{ 1 });
				if (Family == 4)
					Patch.emplace_back("Action", TComponentRef<TComponent>(F.Action));

				{
					auto Write = F.Item.StaticClass().PrepareEdit(F.Item, Patch);
					CHECK(Snapshot() == Before && F.Menu.GetHandle() == Menu);
					Write.Apply();
					CHECK(Write.WasPublished());
				}

				if (Family == 0)
					CHECK(F.Item.GetLocalCaption() == std::wstring(64, L'm') && F.Menu.GetHandle() == Menu && F.NativeText() == L"&Invoke\tCtrl+Q");
				if (Family == 1)
				{
					std::array<wchar_t, 8> Text{ L'x' };
					MENUITEMINFOW Row{};
					Row.cbSize = sizeof(Row);
					Row.fMask = MIIM_STRING;
					Row.dwTypeData = Text.data();
					Row.cch = static_cast<UINT>(Text.size());
					CHECK(!F.Item.GetAction() && GetMenuItemInfoW(GetSubMenu(F.Menu.GetHandle(), 0), 0, TRUE, &Row) && Row.cch == 0 && !Text[0]);
				}
				if (Family == 2)
					CHECK(F.NativeText() == L"&Prepared local" && (F.NativeItem().fState & MFS_DISABLED) && (F.NativeItem().fState & MFS_CHECKED));
				if (Family == 3)
				{
					MENUITEMINFOW Row{};
					Row.cbSize = sizeof(Row);
					Row.fMask = MIIM_FTYPE;
					CHECK(F.Item.GetKind() == TMenuItemKind::Separator && GetMenuItemInfoW(GetSubMenu(F.Menu.GetHandle(), 0), 0, TRUE, &Row) &&
						(Row.fType & MFT_SEPARATOR));
				}
				if (Family == 4)
					CHECK(F.Item.GetAction().Get() == &F.Action && F.NativeText() == L"&Invoke\tCtrl+Q");
				if (Family == 1 || Family == 4)
					F.Item.SetAction(Action);
				else
					F.Item.SetLocalPresentation(Kind, Caption, Enabled, Checked);
				CHECK(Snapshot() == Before);
				if (Family >= 2)
					F.Item.SetAction(TComponentRef<TAction>(F.Action));
			}
			auto Dormant =
				F.Item.StaticClass().PrepareEdit(F.Item, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Stored independent") } });
			F.Action.SetCaption(L"New effective caption");
			CHECK(Dormant.IsCurrent());
			Dormant.Apply();
			F.List.Update();
			CHECK(F.Item.GetLocalCaption() == L"Stored independent" && F.NativeText() == L"New effective caption\tCtrl+Q");
			F.Item.SetLocalCaption(L"");
			F.Action.SetCaption(L"&Invoke");
			F.List.Update();
			F.Item.SetAction({});
			auto Source =
				F.Item.StaticClass().PrepareEdit(F.Item, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(F.Action) } });
			F.Action.SetCaption(L"Changed source");
			CHECK(!Source.IsCurrent() &&
				Throws<std::logic_error>(
					[&]
					{
						Source.Apply();
					}) &&
				!F.Item.GetAction());
			F.Action.SetCaption(L"&Invoke");
			F.Item.SetAction(TComponentRef<TAction>(F.Action));
		}

		void PreparedFormBindings(TFixture& F)
		{
			const auto Apply = [&](const TPropertyAssignment& Patch)
			{
				auto W = F.Form->StaticClass().PrepareEdit(*F.Form, std::span(&Patch, 1));
				W.Apply();
				CHECK(W.WasPublished());
			};
			const auto Sweep = [&](const TPropertyAssignment& Patch)
			{
				const auto BeforeActions = F.Form->GetActionList();
				const auto BeforeMenu = F.Form->GetMainMenu();
				const auto Table = F.List.GetAcceleratorHandle();
				const auto Menu = GetMenu(F.Form->GetHandle());
				const auto Window = F.Form->GetHandle();
				const auto Calls = F.Calls;

				{
					auto W = F.Form->StaticClass().PrepareEdit(*F.Form, std::span(&Patch, 1));
					CHECK(F.Form->GetActionList().Get() == BeforeActions.Get() && F.Form->GetMainMenu().Get() == BeforeMenu.Get() &&
						F.List.GetAcceleratorHandle() == Table && GetMenu(Window) == Menu);
					W.Apply();
					CHECK(W.WasPublished());
				}

				CHECK(F.Form->GetHandle() == Window && F.Calls == Calls && !F.App.GetLastException() && !IsWindowVisible(Window));
			};
			Sweep({ "MainMenu", TComponentRef<TComponent>{} });
			CHECK(!F.Menu.GetForm() && !F.Menu.GetHandle() && !GetMenu(F.Form->GetHandle()));
			Sweep({ "ActionList", TComponentRef<TComponent>{} });
			CHECK(!F.List.GetForm() && !F.List.GetAcceleratorHandle());
			auto StaleActions =
				F.Form->StaticClass().PrepareEdit(*F.Form, std::array{ TPropertyAssignment{ "ActionList", TComponentRef<TComponent>(F.List) } });
			F.Action.SetShortcut(TShortcut{ 'W', true });
			CHECK(!StaleActions.IsCurrent() &&
				Throws<std::logic_error>(
					[&]
					{
						StaleActions.Apply();
					}) &&
				!StaleActions.WasPublished());
			F.Action.SetShortcut(TShortcut{ 'Q', true });
			Detail::TCommandTestAccess::Fail(Detail::TCommandFault::AcceleratorCreate);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.Form->StaticClass().PrepareEdit(*F.Form, std::array{ TPropertyAssignment{ "ActionList", TComponentRef<TComponent>(F.List) } });
				}));
			CHECK(!F.Form->GetActionList() && !F.List.GetForm());
			Sweep({ "ActionList", TComponentRef<TComponent>(F.List) });
			CHECK(F.List.GetForm().Get() == F.Form.get() && F.List.GetAcceleratorHandle());
			auto StaleMenu =
				F.Form->StaticClass().PrepareEdit(*F.Form, std::array{ TPropertyAssignment{ "MainMenu", TComponentRef<TComponent>(F.Menu) } });
			F.File.SetLocalCaption(L"&Changed");
			CHECK(!StaleMenu.IsCurrent() &&
				Throws<std::logic_error>(
					[&]
					{
						StaleMenu.Apply();
					}) &&
				!StaleMenu.WasPublished());
			F.File.SetLocalCaption(L"&File");
			Detail::TCommandTestAccess::Fail(Detail::TCommandFault::MenuCreate);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.Form->StaticClass().PrepareEdit(*F.Form, std::array{ TPropertyAssignment{ "MainMenu", TComponentRef<TComponent>(F.Menu) } });
				}));
			CHECK(!F.Form->GetMainMenu() && !F.Menu.GetForm() && !GetMenu(F.Form->GetHandle()));
			Sweep({ "MainMenu", TComponentRef<TComponent>(F.Menu) });
			CHECK(F.Menu.GetForm().Get() == F.Form.get() && GetMenu(F.Form->GetHandle()) == F.Menu.GetHandle());
			Apply({ "MainMenu", TComponentRef<TComponent>{} });
			Apply({ "MainMenu", TComponentRef<TComponent>(F.Menu) });
		}

		void Native()
		{
			ActionAutoCheck();
			LiveShortcutSet();
			TFixture F;
			MenuImages(F);
			PreparedActions(F);
			PreparedMenus(F);
			PreparedFormBindings(F);
			CHECK(GetMenu(F.Form->GetHandle()) == F.Menu.GetHandle());
			auto I = F.NativeItem();
			CHECK(I.wID >= 0x8000 && I.wID == F.Item.GetNativeCommandId());
			CHECK(I.wID != F.Action.GetActionId());
			CHECK(SendMessageW(F.Form->GetHandle(), WM_COMMAND, MAKEWPARAM(I.wID, 0), 0) == 0 && F.Calls == 1);
			F.Action.Checked = true;
			F.Action.Enabled = false;
			F.List.Update();
			SendMessageW(F.Form->GetHandle(), WM_INITMENU, reinterpret_cast<WPARAM>(F.Menu.GetHandle()), 0);
			I = F.NativeItem();
			CHECK((I.fState & MFS_CHECKED) && (I.fState & MFS_DISABLED));
			CHECK(CopyAcceleratorTableW(F.List.GetAcceleratorHandle(), nullptr, 0) == 1);
			CHECK(F.NativeText() == L"&Invoke\tCtrl+Q");
			const std::array<std::pair<TShortcut, std::wstring_view>, 6> Texts{ { { { VK_DELETE }, L"&Invoke\tDel" },
				{ { VK_F5, true, true }, L"&Invoke\tCtrl+Shift+F5" }, { { VK_NEXT, false, false, true }, L"&Invoke\tAlt+PgDn" },
				{ { VK_NUMPAD7, true }, L"&Invoke\tCtrl+Num 7" }, { { VK_RETURN, true }, L"&Invoke\tCtrl+Enter" },
				{ { '4', true, false, true }, L"&Invoke\tCtrl+Alt+4" } } };
			for (const auto& [Shortcut, Text] : Texts)
			{
				const auto Before = Detail::TCommandTestAccess::Counts().ShortcutValidations;
				F.Action.SetShortcut(Shortcut);
				CHECK(Detail::TCommandTestAccess::Counts().ShortcutValidations == Before + 1);
				SendMessageW(F.Form->GetHandle(), WM_INITMENU, reinterpret_cast<WPARAM>(F.Menu.GetHandle()), 0);
				CHECK(F.NativeText() == Text);
			}
			F.Action.SetShortcut(TShortcut{ 'W', true });
			ACCEL A{};
			CHECK(CopyAcceleratorTableW(F.List.GetAcceleratorHandle(), &A, 1) == 1 && A.key == 'W');
			F.Form->ReleaseHandle();
			CHECK(!F.Menu.GetHandle() && !F.List.GetAcceleratorHandle());
			F.Form->Realize();
			CHECK(F.Menu.GetHandle() && F.List.GetAcceleratorHandle());
			F.Form->SetMainMenu({});
			CHECK(!F.Menu.GetHandle() && !GetMenu(F.Form->GetHandle()));
		}

		void AltGrText()
		{
			const auto Layout = GetKeyboardLayout(0);
			// Use an installed text chord only. Do not change the user's active layout.
			const auto Chord = VkKeyScanExW(L'@', Layout);
			if (HIBYTE(Chord) != 6 || LOBYTE(Chord) < 'A' || LOBYTE(Chord) > 'Z')
			{
				std::puts("No Ctrl+Alt letter for @ on the active layout.");
				return;
			}
			TFixture F;
			auto& Edit = F.Form->Create<TTextEdit>();
			Edit.Parent = F.Form.get();
			Edit.Realize();
			auto& Hooks = F.Form->Create<TApplicationEvents>();
			const auto Key = LOBYTE(Chord);
			F.Action.SetShortcut(TShortcut{ Key, true, false, true });
			unsigned Offers = 0;
			Hooks.GetOnShortCut().BindRuntime(Hooks,
				[&](TComponent&, const TShortcut& Shortcut, bool&)
				{
					if (Shortcut.Key == Key)
						++Offers;
				});
			int Phase = 0;
			F.Actor = [&](UINT M)
			{
				auto W = Edit.GetHandle();
				if (M == TFixture::Setup)
				{
					SetFocus(W);
					std::array<BYTE, 256> State{};
					State[VK_LCONTROL] = State[VK_CONTROL] = State[VK_MENU] = State[VK_RMENU] = 0x80;
					F.Keyboard.Set(State);
					CHECK(PostMessageW(W, WM_KEYDOWN, Key, 1 | (MapVirtualKeyExW(Key, MAPVK_VK_TO_VSC, Layout) << 16)));
				}
				// TranslateMessage queues the text behind the first posted Finish.
				else if (++Phase == 2)
				{
					CHECK(Edit.GetEditText() == L"@" && Offers == 0 && F.Calls == 0);
					std::array<BYTE, 256> State{};
					State[VK_LCONTROL] = State[VK_CONTROL] = State[VK_MENU] = State[VK_LMENU] = 0x80;
					F.Keyboard.Set(State);
					CHECK(PostMessageW(W, WM_SYSKEYDOWN, Key, LPARAM{ 1 } << 29));
				}
				else if (Phase == 3)
				{
					CHECK(Offers == 1 && F.Calls == 1);
					F.End();
					return;
				}
				CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
		}

		void Keyboard(bool Editor)
		{
			TFixture F;
			auto& Edit = F.Form->Create<TTextEdit>();
			Edit.Parent = F.Form.get();
			Edit.SetGeometry(Dcl::TChildGeometry{ { 10, 80 }, 240, 30 });
			Edit.Realize();
			Edit.SetText(L"AB");
			F.Actor = [&](UINT M)
			{
				if (M == TFixture::Setup)
				{
					F.QueueKey(Editor ? Edit.GetHandle() : F.Form->GetHandle(), Editor ? VK_DELETE : 'Q', !Editor);
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else
				{
					CHECK(F.Calls == (Editor ? 0u : 1u));
					F.End();
				}
			};
			if (Editor)
			{
				F.Action.SetShortcut(TShortcut{ VK_DELETE });
				Edit.SetSelection({ 0, 1 });
			}
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
			if (Editor)
			{
				CHECK(Edit.GetEditText() == L"B");
			}
		}

		struct TProjectedMnemonicProbe
		{
			HWND Window;
			unsigned Messages = 0;

			explicit TProjectedMnemonicProbe(TWinControl& Control)
				: Window(Control.GetHandle())
			{
				CHECK(SetWindowSubclass(Window, Hook, 193, reinterpret_cast<DWORD_PTR>(this)));
			}

			~TProjectedMnemonicProbe()
			{
				RemoveWindowSubclass(Window, Hook, 193);
			}

			static LRESULT CALLBACK Hook(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
			{
				auto& Probe = *reinterpret_cast<TProjectedMnemonicProbe*>(Data);
				if (M == WM_SYSCHAR || M == WM_SYSKEYDOWN || M == BM_CLICK || M == WM_SETFOCUS || M == WM_GETDLGCODE || M == WM_COMMAND)
					++Probe.Messages;
				return DefSubclassProc(H, M, W, L);
			}
		};

		TLoadedForm MnemonicProjection(TUiContext& Ui, std::string_view Caption)
		{
			auto Document =
				ReadForm(BindingFixtures::Raw(std::filesystem::path(DCL_FIXTURES) / "ownership-parent.dclForm"), BindingFixtures::FixtureCatalog());
			for (auto& Node : Document.GetData().Nodes)
				if (Node.Id == BindingFixtures::ButtonId)
					for (auto& Property : Node.Properties)
						if (Property.Name == "Caption")
							Property.Value = std::string(Caption);
			TFormLoadOptions Options;
			Options.Mode = TConstructionMode::Design();
			Options.Components = GetBuiltinFormComponents();
			return LoadForm(Ui, Document, Options);
		}

		void MenuKeyboard(bool Alt)
		{
			TFixture F(TDesktopPolicy::Visible);
			F.File.SetAccessibleName(TExplicitAccessibleText{ L"Stored File heading" });
			F.File.SetAccessibleRole(TAccessibleRole::Button);
			auto& Annotated = F.Menu.AddItem(TMenuItemKind::Command);
			Annotated.Caption = L"Annotation";
			Annotated.SetAccessibleName(TExplicitAccessibleText{ L"Accessible main command" });
			Annotated.SetAccessibleDescription(TExplicitAccessibleText{ L"Main command description" });
			Annotated.SetAccessibleRole(TAccessibleRole::Button);
			F.Menu.Rebuild();
			const auto MainView = TNativeMenuAccessibleClient::Bar(F.Form->GetHandle());
			CHECK(MainView.Items.size() == 2);
			CheckNativeMenuAccessibleHeading(MainView, 0, L"File");
			CheckNativeMenuAccessibleCommand(MainView, 1, L"Accessible main command", L"Main command description", L"", ROLE_SYSTEM_PUSHBUTTON);
			if (!Failures)
				std::puts("ACCESSIBILITY_MENUS_MAIN_BAR authored_command=1 heading_platform=1 current_cached=1 existing_tracks=1");
			auto& Label = F.Form->Create<TLabel>();
			Label.Parent = F.Form.get();
			Label.Caption = L"&Name";
			auto& Edit = F.Form->Create<TTextEdit>();
			Edit.Parent = F.Form.get();
			auto& Button = F.Form->Create<TButton>();
			Button.Parent = F.Form.get();
			Button.Caption = L"&Run";
			auto& Canvas = F.Form->Create<TDesignSurface>();
			Canvas.Parent = F.Form.get();
			Canvas.SetGeometry(Dcl::TChildGeometry{ { 10, 100 }, 300, 200 });
			unsigned Clicks = 0, Phase = Alt ? 0 : 7, Barrier = 0;
			Button.GetOnClick().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Clicks;
				});
			Label.Realize();
			Edit.Realize();
			Button.Realize();
			Canvas.Realize();
			auto Design = MnemonicProjection(F.Ui, "&File");
			auto* Root = &Design.GetRoot();
			auto& Projected = *Design.GetReference<TButton>(BindingFixtures::ButtonId).Get();
			Canvas.Attach(*Root);
			Canvas.RefreshView();
			TProjectedMnemonicProbe Probe(Projected);
			const auto Document = Design.GetSource();
			const auto Geometry = Projected.GetGeometry();
			CHECK(!(GetWindowLongPtrW(Canvas.GetHandle(), GWL_EXSTYLE) & WS_EX_CONTROLPARENT));
			CHECK(!(GetWindowLongPtrW(Root->GetHandle(), GWL_EXSTYLE) & WS_EX_CONTROLPARENT));
			F.Form->ReorderControls(std::array{
				TComponentRef<TControl>(Canvas), TComponentRef<TControl>(Button), TComponentRef<TControl>(Edit), TComponentRef<TControl>(Label) });
			CHECK(Detail::TFormMnemonicAccess::Target(Label).Get() == &Edit);
			if (Alt)
				F.Form->SetMainMenu({});
			const auto Queue = [&]
			{
				Barrier = 0;
				if (Phase < 7)
				{
					if (Phase == 2)
					{
						F.File.Caption = L"&Run";
						F.Form->SetMainMenu(TComponentRef<TMainMenu>(F.Menu));
					}
					const auto Key = Phase == 0 || Phase == 3 || Phase == 6 ? 'N' : Phase == 4 ? 'Q' : 'R';
					const auto Target = Phase >= 5 ? Canvas.GetHandle()
						: Phase == 0               ? F.Form->GetHandle()
						: Phase == 3               ? Button.GetHandle()
												   : Edit.GetHandle();
					F.QueueKey(Target, Key, Phase == 4, Phase != 4);
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else
				{
					F.File.Caption = L"&File";
					if (Alt)
						F.Action.SetShortcut(TShortcut{ 'F', false, false, true });
					F.QueueKey(Phase == 7 ? Canvas.GetHandle() : F.Form->GetHandle(), Alt ? 'F' : VK_F10, false, Alt);
					if (!Alt)
						CHECK(PostMessageW(Canvas.GetHandle(), WM_KEYUP, VK_F10, 0));
				}
			};
			F.Actor = [&](UINT Message)
			{
				if (Message == TFixture::Setup)
				{
					Queue();
					return;
				}
				if (Phase < 7 && Barrier++ == 0)
				{
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
					return;
				}
				CHECK(Probe.Messages == 0 && GetFocus() != Projected.GetHandle());
				CHECK(Design.GetSource() == Document && Projected.GetCaption() == L"&File" && Projected.GetGeometry() == Geometry &&
					Projected.GetParent() == Root);
				if (Phase < 7)
				{
					CHECK(F.Openings == 0);
					if (F.Openings != 0)
					{
						CHECK(EndMenu());
						F.End();
						return;
					}
					if (Phase == 0 || Phase == 3 || Phase == 6)
						CHECK(GetFocus() == Edit.GetHandle());
					if (Phase == 1)
						CHECK(Clicks == 1);
					if (Phase == 2)
						CHECK(Clicks == 2);
					if (Phase == 4)
						CHECK(F.Calls == 1 && Clicks == 2);
					if (Phase == 5)
						CHECK(Clicks == 3);
					if (Phase == 6)
					{
						CHECK(F.Calls == 1 && Clicks == 3);
						auto& Panel = F.Form->Create<TPanel>();
						Panel.Parent = F.Form.get();
						auto& Duplicate = F.Form->Create<TButton>();
						Duplicate.Parent = &Panel;
						Duplicate.Caption = L"&Run";
						auto& NestedLabel = F.Form->Create<TLabel>();
						NestedLabel.Parent = &Panel;
						NestedLabel.Caption = L"&Name";
						auto& NestedEdit = F.Form->Create<TTextEdit>();
						NestedEdit.Parent = &Panel;
						unsigned DuplicateClicks = 0;
						Duplicate.GetOnClick().BindRuntime(*F.Form,
							[&](TComponent&)
							{
								++DuplicateClicks;
							});
						Panel.ReorderControls(std::array{
							TComponentRef<TControl>(Duplicate), TComponentRef<TControl>(NestedEdit), TComponentRef<TControl>(NestedLabel) });
						Panel.Realize();
						F.Form->ReorderControls(std::array{ TComponentRef<TControl>(Canvas), TComponentRef<TControl>(Panel),
							TComponentRef<TControl>(Button), TComponentRef<TControl>(Edit), TComponentRef<TControl>(Label) });
						const auto Dispatch = [&](wchar_t Key)
						{
							return Detail::TFormMnemonicAccess::Dispatch(*F.Form, Key);
						};
						CHECK(Dispatch(L'n') && GetFocus() == Edit.GetHandle());
						Label.Enabled = false;
						CHECK(Dispatch(L'n') && GetFocus() == NestedEdit.GetHandle());
						Label.Enabled = true;
						CHECK(Dispatch(L'r') && Clicks == 4 && DuplicateClicks == 0);
						Button.Enabled = false;
						CHECK(Dispatch(L'r') && Clicks == 4 && DuplicateClicks == 1);
						Panel.Enabled = false;
						CHECK(!Dispatch(L'r'));
						Panel.Enabled = true;
						Panel.Visible = false;
						CHECK(!Dispatch(L'r'));
						Panel.Visible = true;
						Button.Enabled = true;
						Button.Visible = false;
						CHECK(Dispatch(L'r') && Clicks == 4 && DuplicateClicks == 2);
						Button.Visible = true;
						Button.GetOnClick().BindRuntime(*F.Form,
							[&](TComponent&)
							{
								++Clicks;
								Button.Parent = &Panel;
							});
						CHECK(Dispatch(L'r') && Clicks == 5 && DuplicateClicks == 2 && Button.GetParent() == &Panel);
						Button.GetOnClick().BindRuntime(*F.Form,
							[&](TComponent&)
							{
								++Clicks;
							});
						Duplicate.GetOnClick().Clear();
						if (!Failures)
							std::puts("COMMAND_MNEMONIC_ORDER duplicate_first=1 nested_label=1 hidden_disabled_branches=1 reparent_callback_once=1");
					}
					++Phase;
					Queue();
				}
				else
				{
					GUITHREADINFO G{};
					G.cbSize = sizeof(G);
					CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &G));
					CHECK(F.Openings == Phase - 6 && (G.flags & GUI_INMENUMODE) && G.hwndMenuOwner == F.Form->GetHandle());
					CHECK(F.Calls == (Alt ? 1u : 0u));
					CHECK(EndMenu());
					if (Alt && Phase++ == 7)
						CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
					else
						F.End();
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
			if (Alt)
			{
				if (!Failures)
					std::puts(
						"COMMAND_DIALOG_MNEMONICS action_list_label=1 action_list_button=1 main_menu_label=1 control_beats_menu=1 accelerator=1");
				if (!Failures)
					std::puts("COMMAND_SURFACE_MNEMONICS physical_button=1 physical_label=1 control_beats_menu=1 projection_inert=1");
				if (!Failures)
					std::puts("COMMAND_MENU_MNEMONICS surface=1 form=1 opening_once_each=1 colliding_accelerator_suppressed=1");
			}
		}

		void DialogMnemonics()
		{
			TFixture F(TDesktopPolicy::Hidden);
			F.Form->SetMainMenu({});
			auto& Label = F.Form->Create<TLabel>();
			Label.Parent = F.Form.get();
			Label.Caption = L"&Name";
			auto& Edit = F.Form->Create<TTextEdit>();
			Edit.Parent = F.Form.get();
			auto& Button = F.Form->Create<TButton>();
			Button.Parent = F.Form.get();
			Button.Caption = L"&Run";
			Label.Realize();
			Edit.Realize();
			Button.Realize();
			F.Form->ReorderControls(std::array{ TComponentRef<TControl>(Button), TComponentRef<TControl>(Edit), TComponentRef<TControl>(Label) });
			CHECK(Detail::TFormMnemonicAccess::Target(Label).Get() == &Edit);
			CHECK(Detail::TFormMnemonicAccess::AccessKey(Edit) == L'N');
			unsigned Clicks = 0;
			Button.GetOnClick().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Clicks;
				});
			const auto Focus = GetFocus();
			F.Actor = [&](UINT Message)
			{
				if (Message == TFixture::Setup)
				{
					CHECK(PostMessageW(F.Form->GetHandle(), WM_SYSCHAR, 'n', LPARAM{ 1 } << 29));
					CHECK(PostMessageW(F.Form->GetHandle(), WM_SYSCHAR, 'r', LPARAM{ 1 } << 29));
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else
				{
					CHECK(GetFocus() == Focus && Clicks == 0 && F.Openings == 0);
					F.End();
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
			if (!Failures)
				std::puts("COMMAND_HIDDEN_MNEMONICS mapping=1 focus_refused=1 click_refused=1");
		}

		void ExpiredButtonMnemonics()
		{
			TFixture F(TDesktopPolicy::Visible);
			F.Form->SetMainMenu({});
			auto& Source = F.List.Add();
			Source.Caption = L"Expired &Run";
			auto& Label = F.Form->Create<TLabel>();
			Label.Parent = F.Form.get();
			Label.Caption = L"&Name";
			auto& Expired = F.Form->Create<TButton>();
			Expired.Parent = F.Form.get();
			Expired.SetAction(TComponentRef<TAction>(Source));
			auto& Live = F.Form->Create<TButton>();
			Live.Parent = F.Form.get();
			Live.Caption = L"&Run";
			unsigned ExpiredClicks = 0, LiveClicks = 0;
			Expired.GetOnClick().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++ExpiredClicks;
				});
			Live.GetOnClick().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++LiveClicks;
				});
			Label.Realize();
			Expired.Realize();
			Live.Realize();
			F.Form->ReorderControls(std::array{ TComponentRef<TControl>(Live), TComponentRef<TControl>(Expired), TComponentRef<TControl>(Label) });
			F.List.Erase(Source);
			F.List.Update();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					(void)Expired.GetCaption();
				}));
			const auto Window = Expired.GetHandle();
			F.Actor = [&](UINT Message)
			{
				if (Message != TFixture::Setup)
					return;
				CHECK(IsWindowVisible(F.Form->GetHandle()) && GetActiveWindow() == F.Form->GetHandle());
				const auto Updates = F.Updates;
				CHECK(Detail::TFormMnemonicAccess::CaptionKey(Expired) == L'R');
				CHECK(Detail::TFormMnemonicAccess::Dispatch(*F.Form, L'r'));
				CHECK(LiveClicks == 1 && ExpiredClicks == 0);
				CHECK(Detail::TFormMnemonicAccess::Dispatch(*F.Form, L'n'));
				CHECK(GetFocus() == Live.GetHandle() && LiveClicks == 1 && ExpiredClicks == 0);
				CHECK(Expired.GetHandle() == Window && !IsWindowEnabled(Window) && F.Updates == Updates && F.Calls == 0 && F.Openings == 0);
				F.End();
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
			if (!Failures)
				std::puts(
					"COMMAND_EXPIRED_BUTTON_MNEMONIC installed_own=1 strict_getter=1 alt_dispatch=1 expired_clicks=0 live_clicks=1 label_focus=1 no_update=1");
		}

		void Reentrant()
		{
			{
				TFixture F;
				auto& Sibling = F.List.Add();
				unsigned SiblingCalls = 0;
				Sibling.GetOnExecute().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++SiblingCalls;
					});
				F.Action.GetOnExecute().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						CHECK(Sibling.Execute());
						++F.Calls;
					});
				CHECK(F.Action.Execute() && F.Calls == 1 && SiblingCalls == 1 && F.List.Attempts == 2);
			}
			TFixture F;
			bool Nested = true;
			F.Action.GetOnUpdate().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					if (Nested)
					{
						Nested = false;
						CHECK(!F.Action.Execute());
					}
				});
			CHECK(!F.Action.Execute() && F.Calls == 0 && F.List.Attempts == 2);
			CHECK(F.Action.Execute() && F.Calls == 1 && F.List.Attempts == 3);
			F.Action.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					CHECK(!F.Action.Execute());
					++F.Calls;
				});
			CHECK(F.Action.Execute() && F.Calls == 2 && F.List.Attempts == 5);
			F.Action.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					F.List.Erase(F.Action);
				});
			CHECK(F.Action.Execute());
			CHECK(F.List.GetActionCount() == 0);
		}

		void Retired()
		{
			TFixture F;
			const auto Old = F.Item.GetNativeCommandId();
			auto& Other = F.List.Add();
			Other.Caption = L"Other";
			unsigned OtherCalls = 0;
			Other.GetOnExecute().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++OtherCalls;
				});
			const auto Window = F.Form->GetHandle();
			const auto Before = Detail::TCommandTestAccess::ObservePending(*F.Form);
			const auto Attempts = F.List.Attempts, Updates = F.Updates;
			CHECK(PostMessageW(Window, WM_COMMAND, MAKEWPARAM(Old, 0), 0));
			F.Item.SetAction(TComponentRef<TAction>(Other));
			const auto Fresh = F.Item.GetNativeCommandId();
			const auto After = Detail::TCommandTestAccess::ObservePending(*F.Form);
			MSG RetiredCommand{};
			const bool Queued = PeekMessageW(&RetiredCommand, Window, WM_COMMAND, WM_COMMAND, PM_NOREMOVE) != FALSE;
			std::printf(
				"MENU_ACTION_ID_RETIREMENT id=%u/%u epoch=%llu/%llu hwnd=%p/%p queued=%d calls=%u other_calls=%u attempts=%u/%u updates=%u/%u%c", Old,
				Fresh, Before.Epoch, After.Epoch, Window, F.Form->GetHandle(), Queued, F.Calls, OtherCalls, Attempts, F.List.Attempts, Updates,
				F.Updates, 10);
			CHECK(Old && Fresh == Old && After.Epoch == Before.Epoch && F.Form->GetHandle() == Window && GetMenu(Window) == F.Menu.GetHandle());
			CHECK(Queued && RetiredCommand.hwnd == Window && RetiredCommand.message == WM_COMMAND && LOWORD(RetiredCommand.wParam) == Old &&
				!F.Calls && !OtherCalls && F.List.Attempts == Attempts && F.Updates == Updates && F.NativeItem().wID == Fresh);
			bool Finished = false;
			F.Actor = [&](UINT Message)
			{
				if (Message == TFixture::Finish)
					Finished = true;
			};
			CHECK(PostMessageW(Window, TFixture::Finish, 0, 0));
			Detail::TFormTestAccess::WithPump(
				*F.Form,
				+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
				{
					auto& Done = *static_cast<bool*>(Data);
					unsigned Steps = 0;
					int Quit = 0;
					while (!Done && Steps < 128)
					{
						CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
						++Steps;
					}
					CHECK(Done && Steps < 128);
				},
				&Finished);
			CHECK(F.List.Attempts == Attempts + 1 && !F.Calls && OtherCalls == 1);
			F.List.Update();
			SendMessageW(Window, WM_COMMAND, MAKEWPARAM(Old, 0), 0);
			CHECK(F.List.Attempts == Attempts + 2 && F.Calls == 0 && OtherCalls == 2);
			SendMessageW(Window, WM_COMMAND, MAKEWPARAM(Fresh, 0), 0);
			CHECK(F.List.Attempts == Attempts + 3 && OtherCalls == 3);
			F.Menu.ReleaseHandle();
			CHECK(!F.Menu.GetHandle() && !F.Item.GetNativeCommandId());
			SendMessageW(Window, WM_COMMAND, MAKEWPARAM(Fresh, 0), 0);
			CHECK(F.List.Attempts == Attempts + 3 && OtherCalls == 3);
			F.Menu.Rebuild();
			CHECK(F.Item.GetNativeCommandId() == Fresh && F.Form->GetHandle() == Window && GetMenu(Window) == F.Menu.GetHandle() &&
				F.NativeItem().wID == Fresh);
			SendMessageW(Window, WM_COMMAND, MAKEWPARAM(Fresh, 0), 0);
			CHECK(F.List.Attempts == Attempts + 4 && !F.Calls && OtherCalls == 4);
			if (!Failures)
				std::puts("MENU_ACTION_ID stable=1 queued_current=1 fresh_each_execution=1 withdrawal_quiet=1 rebuild_same=1");
		}

		void Translation()
		{
			TFixture F;
			F.Actor = [&](UINT M)
			{
				if (M == TFixture::Setup)
				{
					F.CommandHook = [&]
					{
						F.Action.SetShortcut(TShortcut{ 'W', true });
					};
					F.QueueKey(F.Form->GetHandle(), 'Q', true);
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else
				{
					CHECK(F.List.Attempts == 1 && F.Calls == 0);
					F.CommandHook = {};
					CHECK(F.Action.Execute() && F.Calls == 1);
					F.End();
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
		}

		void UpdateChanges()
		{
			TFixture F;
			F.Action.GetOnUpdate().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					F.Action.SetShortcut(TShortcut{ 'W', true });
				});
			const auto Before = Detail::TCommandTestAccess::ObservePending(*F.Form);
			const auto Table = F.List.GetAcceleratorHandle();
			const bool First = F.Action.Execute();
			const auto After = Detail::TCommandTestAccess::ObservePending(*F.Form);
			std::printf("ACTION_UPDATE_SHORTCUT result=%d calls=%u attempts=%u epoch=%llu/%llu table=%p/%p%c", First, F.Calls, F.List.Attempts,
				Before.Epoch, After.Epoch, Table, F.List.GetAcceleratorHandle(), 10);
			CHECK(First && F.Calls == 1 && F.List.Attempts == 1 && Before.Epoch == After.Epoch && Table != F.List.GetAcceleratorHandle());
			CHECK(F.Action.Execute() && F.Calls == 2);
			F.Action.GetOnUpdate().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					const auto Native = F.Menu.GetHandle();
					const auto Table = F.List.GetAcceleratorHandle();
					const auto Id = F.Item.GetNativeCommandId();
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							F.Form->SetActionList({});
						}));
					CHECK(F.Form->GetActionList().Get() == &F.List && F.List.GetForm().Get() == F.Form.get() &&
						F.Form->GetMainMenu().Get() == &F.Menu && F.Menu.GetHandle() == Native && GetMenu(F.Form->GetHandle()) == Native &&
						F.List.GetAcceleratorHandle() == Table && F.Item.GetNativeCommandId() == Id);
					F.Form->SetMainMenu({});
					F.Form->SetActionList({});
					CHECK(F.Item.GetAction().Get() == &F.Action);
				});
			CHECK(!F.Action.Execute() && F.Calls == 2 && !F.List.GetForm());
			CHECK(!GetMenu(F.Form->GetHandle()) && !F.List.GetAcceleratorHandle());
		}

		void ObserveCommandQueueDrain(TUiContext& Ui)
		{
			using P = Detail::TFormTestAccess;
			auto Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			auto& List = Host->Create<TActionList>();
			auto& Pulse = List.Add();
			Host->SetActionList(TComponentRef<TActionList>(List));
			bool Observed = false;
			Pulse.GetOnUpdate().BindRuntime(*Host,
				[&](TComponent&)
				{
					Observed = true;
					CHECK(PostMessageW(Host->GetHandle(), WM_NULL, 0, 0));
				});
			RealizeHost(*Host, TDesktopPolicy::Hidden);
			P::WithPump(
				*Host,
				+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
				{
					auto& Done = *static_cast<bool*>(Data);
					unsigned Steps = 0;
					int Quit = 0;
					while (!Done && Steps < 256)
					{
						CHECK(P::PumpStep(Form, Pump, Quit));
						++Steps;
					}
					CHECK(Done && Steps < 256);
				},
				&Observed);
			CHECK(Observed);
			std::puts("NATIVE_ID_DRAIN observed_by_pump=1 idle_action=1 synthetic_sequence=0 hidden_host=1");
		}

		void Failure()
		{
			using Access = Detail::TCommandTestAccess;
			const auto Before = Access::Counts();
			{
				TFixture F;
				const auto Table = F.List.GetAcceleratorHandle();
				Access::Fail(Detail::TCommandFault::AcceleratorCreate);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Action.SetShortcut(TShortcut{ 'W', true });
					}));
				CHECK(F.Action.GetShortcut()->Key == 'Q' && F.List.GetAcceleratorHandle() == Table);
				Access::Fail(Detail::TCommandFault::AcceleratorCreate);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Action.StaticClass().PrepareEdit(F.Action, std::array{ TPropertyAssignment{ "Shortcut", std::wstring(L"Ctrl+W") } });
					}));
				CHECK(F.Action.GetShortcut()->Key == 'Q' && F.List.GetAcceleratorHandle() == Table);
				const auto Old = F.Menu.GetHandle();
				const auto NativeCounts = Access::Counts();
				Access::Fail(Detail::TCommandFault::MenuCreate);
				{
					auto Prepared =
						F.Item.StaticClass().PrepareEdit(F.Item, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>{} } });
					CHECK(Prepared.IsCurrent() && !Prepared.WasPublished());
				}
				Access::Fail(Detail::TCommandFault::None);
				CHECK(Access::Counts().MenusCreated == NativeCounts.MenusCreated && Access::Counts().MenusDestroyed == NativeCounts.MenusDestroyed);
				CHECK(F.Item.GetAction().Get() == &F.Action && F.Menu.GetHandle() == Old && GetMenu(F.Form->GetHandle()) == Old);
				Access::Fail(Detail::TCommandFault::MenuCreate, 1);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Menu.Rebuild();
					}));
				CHECK(F.Menu.GetHandle() == Old);
				Access::Fail(Detail::TCommandFault::MenuInsert, 1);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Menu.Rebuild();
					}));
				CHECK(F.Menu.GetHandle() == Old && GetMenu(F.Form->GetHandle()) == Old);
				Access::Fail(Detail::TCommandFault::MenuAttach);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Menu.Rebuild();
					}));
				CHECK(F.Menu.GetHandle() == Old && GetMenu(F.Form->GetHandle()) == Old);
				Access::Fail(Detail::TCommandFault::MenuDraw);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Menu.Rebuild();
					}));
				CHECK(!F.Menu.GetHandle() && !GetMenu(F.Form->GetHandle()) && !F.List.GetAcceleratorHandle());
				F.List.Update();
				CHECK(!F.Menu.GetHandle());
				F.Menu.Rebuild();
				F.List.RebuildAccelerators();
				CHECK(F.Menu.GetHandle() && F.List.GetAcceleratorHandle());
				unsigned Receipts = 0;
				std::exception_ptr Reported;
				CHECK(!F.App.GetLastDeferredFailure() && !F.App.GetLastException());
				F.App.GetOnDeferredFailure().BindRuntime(*F.Form,
					[&](std::exception_ptr Error, TDeferredFailureSource Source)
					{
						++Receipts;
						Reported = Error;
						CHECK(Source == TDeferredFailureSource::Menus && Error && !F.App.GetLastException());
						bool Typed = false;
						try
						{
							std::rethrow_exception(Error);
						}
						catch (const std::system_error& E)
						{
							Typed = true;
							CHECK(E.code() == std::error_code(ERROR_NOT_ENOUGH_MEMORY, std::system_category()));
						}
						CHECK(Typed);
						const auto Record = F.App.GetLastDeferredFailure();
						CHECK(Record && Record->Exception == Error && Record->Source == Source);
					});
				const auto Updates = F.Updates, Calls = F.Calls;
				Access::Fail(Detail::TCommandFault::MenuPresent);
				F.Action.Checked = true;
				const auto SameRecord = [&]
				{
					const auto Record = F.App.GetLastDeferredFailure();
					CHECK(Receipts == 1 && Record && Record->Exception == Reported && Record->Source == TDeferredFailureSource::Menus &&
						!F.App.GetLastException());
				};
				SameRecord();
				CHECK(F.Updates == Updates && F.Calls == Calls);
				CHECK(F.Action.GetChecked() && !F.Menu.GetHandle() && !GetMenu(F.Form->GetHandle()) && !F.List.GetAcceleratorHandle());
				F.List.Update();
				SameRecord();
				CHECK(!F.Menu.GetHandle() && !GetMenu(F.Form->GetHandle()) && !F.List.GetAcceleratorHandle() && F.Calls == Calls);
				F.Action.Checked = false;
				CHECK(!F.Action.GetChecked() && F.Menu.GetHandle() && GetMenu(F.Form->GetHandle()) == F.Menu.GetHandle() &&
					F.List.GetAcceleratorHandle());
				F.List.Update();
				SameRecord();
				CHECK(F.Calls == Calls);
				const auto Members = F.List.GetActionCount();
				auto& Unbound = F.List.Add();
				const auto UnboundId = Unbound.GetActionId();
				CHECK(F.List.GetActionCount() == Members + 1 && F.List.Find(UnboundId).Get() == &Unbound);
				const auto MembershipRoot = F.Menu.GetHandle();
				const auto MembershipTable = F.List.GetAcceleratorHandle();
				Access::Fail(Detail::TCommandFault::AcceleratorCreate);
				F.List.Update();
				CHECK(F.Menu.GetHandle() == MembershipRoot && F.List.GetAcceleratorHandle() == MembershipTable);
				bool Thrown = false;
				try
				{
					F.List.RebuildAccelerators();
				}
				catch (const std::system_error& E)
				{
					Thrown = true;
					CHECK(E.code() == std::error_code(ERROR_NOT_ENOUGH_MEMORY, std::system_category()));
				}
				CHECK(Thrown && F.List.GetActionCount() == Members + 1 && F.List.Find(UnboundId).Get() == &Unbound && !F.Action.GetChecked());
				SameRecord();
				CHECK(F.Menu.GetHandle() == MembershipRoot && GetMenu(F.Form->GetHandle()) == MembershipRoot &&
					F.List.GetAcceleratorHandle() == MembershipTable && F.Calls == Calls);
				F.List.Update();
				SameRecord();
				CHECK(F.Menu.GetHandle() == MembershipRoot && F.List.GetAcceleratorHandle() == MembershipTable);
				F.Action.Checked = true;
				CHECK(F.Action.GetChecked() && F.Menu.GetHandle() && GetMenu(F.Form->GetHandle()) == F.Menu.GetHandle() &&
					F.List.GetAcceleratorHandle());
				F.List.Update();
				SameRecord();
				CHECK(F.Calls == Calls);
				F.App.GetOnDeferredFailure().Clear();
				if (!Failures)
					std::puts(
						"COMMAND_FAILURE_TIMING setter_reporting=1 original_typed_record=1 unbound_update_quiet=1 explicit_rebuild_refusal=1 committed_membership=1 retired=1 real_change_recovers=1 no_replay=1");
				F.Form.reset();
			}
			const auto After = Access::Counts();
			CHECK(After.MenusCreated - Before.MenusCreated == After.MenusDestroyed - Before.MenusDestroyed);
			CHECK(After.TablesCreated - Before.TablesCreated == After.TablesDestroyed - Before.TablesDestroyed);
		}

		void Composition()
		{
			TFixture F;
			auto& Edit = F.Form->Create<TTextEdit>();
			Edit.Parent = F.Form.get();
			Edit.Realize();
			F.Actor = [&](UINT M)
			{
				if (M == TFixture::Setup)
				{
					SendMessageW(Edit.GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
					CHECK(Edit.GetEditStatus() == TTextEditStatus::Composing);
					F.QueueKey(Edit.GetHandle(), 'Q', true);
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else
				{
					CHECK(F.List.Attempts == 0 && F.Calls == 0);
					SendMessageW(Edit.GetHandle(), WM_IME_ENDCOMPOSITION, 0, 0);
					F.End();
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
		}

		TImageCollection PopupImageSource()
		{
			std::vector<std::byte> Bytes(16 * 16 * 3);
			for (unsigned Y = 0; Y < 16; ++Y)
				for (unsigned X = 0; X < 16; ++X)
				{
					const auto Offset = (Y * 16 + X) * 3;
					Bytes[Offset] = static_cast<std::byte>((X + Y) * 7);
					Bytes[Offset + 1] = static_cast<std::byte>(Y * 17);
					Bytes[Offset + 2] = static_cast<std::byte>(X * 17);
				}
			const TImageEntry Source(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Bytes, std::nullopt });
			return SingleVariantImages(std::span(&Source, 1));
		}

		struct TPopupImageReceipt
		{
			TNativeMenuInput& Native;
			std::optional<POINT> Glyph;

			void Paint(HMENU Menu, const char* Phase, bool Locate, bool Highlighted = false)
			{
				MENUITEMINFOW Item{ sizeof(Item) };
				Item.fMask = MIIM_BITMAP | MIIM_STATE | MIIM_FTYPE;
				CHECK(GetMenuItemInfoW(Menu, 0, TRUE, &Item) && Item.hbmpItem && !(Item.fType & MFT_OWNERDRAW));
				CHECK(!Highlighted || (Item.fState & MFS_HILITE));
				RECT Window{}, Client{}, Row{};
				CHECK(GetWindowRect(Native.PopupWindow, &Window) && GetClientRect(Native.PopupWindow, &Client) &&
					GetMenuItemRect(nullptr, Menu, 0, &Row));
				OffsetRect(&Row, -Window.left, -Window.top);
				TImageBitmap Memory(Window.right - Window.left, Window.bottom - Window.top);
				std::fill_n(Memory.Pixels, static_cast<std::size_t>(Memory.Width) * Memory.Height, 0x00e51ac7);
				NativeSendMessage(Native.PopupWindow, WM_PRINT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT | PRF_NONCLIENT | PRF_ERASEBKGND);
				CHECK(GdiFlush());
				DIBSECTION Bitmap{};
				CHECK(GetObjectW(Item.hbmpItem, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap));
				const auto Extent = MulDiv(16, GetDpiForWindow(Native.PopupWindow), 96);
				const int Width = Bitmap.dsBm.bmWidth, Height = Bitmap.dsBm.bmHeight;
				const auto Expected = [&](int X, int Y)
				{
					return static_cast<const DWORD*>(Bitmap.dsBm.bmBits)[Y * Width + X] & 0xffffffu;
				};
				std::size_t Painted = 0;
				for (int Y = Row.top; Y < Row.bottom; ++Y)
					for (int X = Row.left; X < Row.right; ++X)
						if (X >= 0 && X < Memory.Width && Y >= 0 && Y < Memory.Height &&
							(Memory.Pixels[Y * Memory.Width + X] & 0xffffffu) != 0x00e51ac7)
							++Painted;
				CHECK(Painted > 0);
				if (Locate)
				{
					CHECK(Width == Extent && Height == Extent && Expected(0, 0) != Expected(Width - 1, Height - 1));
					unsigned Matches = 0;
					for (int Top = Row.top; Top + Height <= Row.bottom; ++Top)
						for (int Left = Row.left; Left + Width <= Row.right; ++Left)
						{
							bool Exact = true;
							for (int Y = 0; Y < Height && Exact; ++Y)
								for (int X = 0; X < Width; ++X)
									if (Left < 0 || Top < 0 || Left + Width > Memory.Width || Top + Height > Memory.Height ||
										(Memory.Pixels[(Top + Y) * Memory.Width + Left + X] & 0xffffffu) != Expected(X, Y))
									{
										Exact = false;
										break;
									}
							if (Exact)
							{
								++Matches;
								Glyph = POINT{ Left - Row.left, Top - Row.top };
							}
						}
					if (Matches != 1)
						std::fprintf(stderr, "7T_NATIVE_MENU_RENDER_STOP phase=%s matches=%u painted=%zu row=%ld,%ld,%ld,%ld window=%dx%d state=%x\n",
							Phase, Matches, Painted, Row.left, Row.top, Row.right, Row.bottom, Memory.Width, Memory.Height, Item.fState);
					CHECK(Matches == 1);
				}
				CHECK(Glyph.has_value());
				if (!Glyph)
					return;
				const auto Left = Row.left + Glyph->x, Top = Row.top + Glyph->y;
				CHECK(Left >= Row.left && Top >= Row.top && Left + Width <= Row.right && Top + Height <= Row.bottom && Left >= 0 && Top >= 0 &&
					Left + Width <= Memory.Width && Top + Height <= Memory.Height);
				const auto Pixel = [&](int X, int Y)
				{
					return Memory.Pixels[(Top + Y) * Memory.Width + Left + X] & 0xffffffu;
				};
				if (!Failures)
					std::printf(
						"7T_NATIVE_MENU_RENDER phase=%s state=%x image=%dx%d glyph=%ld,%ld row=%ld,%ld,%ld,%ld client=%ld,%ld samples=%06x,%06x,%06x,%06x,%06x painted=%zu exact_enabled=%d owned_memory=WM_PRINT\n",
						Phase, Item.fState, Width, Height, Left, Top, Row.left, Row.top, Row.right, Row.bottom, Client.right, Client.bottom,
						Pixel(0, 0), Pixel(Width - 1, 0), Pixel(0, Height - 1), Pixel(Width - 1, Height - 1), Pixel(Width / 2, Height / 2), Painted,
						Locate);
			}
		};

		void CheckPopupAccessibility(TForm& Form, HMENU Menu, TNativeMenuAccessibleClient& Client, std::wstring_view NativeName, bool DisabledChecked)
		{
			const auto Projection = Detail::TCommandTestAccess::MenuAnnotationView(Form, Menu, 1);
			CHECK(Projection.Compose == S_OK && Projection.Slots.size() == 2);
			CHECK(Projection.Slots.at(0).Child == 1 && Projection.Slots.at(0).Registered && Projection.Slots.at(0).SetResult == S_OK);
			CHECK(Projection.Slots.at(1).Child == 2 && !Projection.Slots.at(1).Registered);
			const std::array<std::wstring_view, 5> Values{ L"Accessible popup command", L"Popup description", L"Popup description", L"", L"Ctrl+Q" };
			for (std::size_t Index = 0; Index < Values.size(); ++Index)
			{
				const auto& Answer = Projection.Answers[Index];
				CHECK(Answer.Code == S_OK && bool(Answer.Has) == !Values[Index].empty());
				CHECK(Answer.Type == (Answer.Has ? VT_BSTR : VT_EMPTY) && Answer.Text == Values[Index]);
			}

			const auto View = Client.Next();
			CHECK(View.Items.size() == 2);
			const auto& Row = View.Items.at(0);
			// The transient popup HWND's system proxy can return the native row without querying the HMENU annotation server.
			if (Row.Name == NativeName)
				CheckNativeMenuAccessibleCommand(View, 0, NativeName, L"", L"");
			else
				CheckNativeMenuAccessibleCommand(View, 0, Values[0], Values[1], Values[4]);
			CHECK(Row.Type == UIA_MenuItemControlTypeId && Row.Enabled == !DisabledChecked &&
				bool(Row.State & STATE_SYSTEM_CHECKED) == DisabledChecked);
			CheckNativeMenuAccessibleHeading(View, 1, L"Nested heading");
		}

		void Popup(bool Dispose)
		{
			if (!Dispose)
				PopupLifecycle();
			TFixture F;
			if (!Dispose)
			{
				auto& Popup = F.Form->Create<TContextMenu>();
				auto& Annotated = Popup.AddItem(TMenuItemKind::Command);
				Annotated.SetAction(TComponentRef<TAction>(F.Action));
				Annotated.SetAccessibleName(TExplicitAccessibleText{ L"Accessible popup command" });
				Annotated.SetAccessibleDescription(TExplicitAccessibleText{ L"Popup description" });
				auto& Heading = Popup.AddItem(TMenuItemKind::Submenu);
				Heading.Caption = L"Nested heading";
				Heading.SetAccessibleName(TExplicitAccessibleText{ L"Stored heading" });
				Heading.SetAccessibleRole(TAccessibleRole::Button);
				Heading.AddItem(TMenuItemKind::Command).Caption = L"Child";
				TNativeMenuAccessibleClient Client;
				TNativeMenuInput Native(F.Form->GetHandle(),
					[&]() -> TContextMenu&
					{
						return Popup;
					});
				Native.DismissWithEscape = true;
				auto& Images = F.Form->Create<TImageList>();
				Images.SetImages(PopupImageSource());
				F.List.SetImages(TComponentRef<TImageList>(Images));
				F.Action.SetImageIndex(0);
				TPopupImageReceipt Receipt{ Native, {} };
				Native.Inspect = [&](HMENU Menu)
				{
					CheckPopupAccessibility(*F.Form, Menu, Client, L"Invoke\tCtrl+Q", false);
					Receipt.Paint(Menu, "normal", true);
				};
				F.Form->Show(SW_SHOWNOACTIVATE);
				CHECK(!Popup.Popup(*F.Form, TPixelPoint{ 50, 80 }));
				Native.Check();
				CHECK(Native.Opened == 1 && Native.Destroyed == 1 && Native.EscapeRetrieved == 1 && !Native.PopupWindow && F.Calls == 0 &&
					F.List.Attempts == 0);
				Native.DismissWithEscape = false;
				F.Action.Caption = L"&Updated";
				F.Action.Checked = true;
				F.Action.Enabled = false;
				Native.Inspect = [&](HMENU Menu)
				{
					CheckPopupAccessibility(*F.Form, Menu, Client, L"Updated\tCtrl+Q", true);
					CHECK(TNativeMenuInput::Caption(Menu, 0) == L"&Updated\tCtrl+Q");
					CHECK(GetMenuState(Menu, 0, MF_BYPOSITION) & MF_CHECKED);
					CHECK(GetMenuState(Menu, 0, MF_BYPOSITION) & MF_DISABLED);
					Receipt.Paint(Menu, "disabled-checked", false);
				};
				CHECK(!Popup.Popup(*F.Form, TPixelPoint{ 50, 80 }));
				Native.Check();
				CHECK(Native.Opened == 2 && Native.Destroyed == 2 && Native.CancelAttempted == 1 && Native.CancelSucceeded == 1 &&
					!Native.PopupWindow && F.Calls == 0 && F.List.Attempts == 0);
				CHECK(!F.App.GetLastException());
				Client.CheckCount(2);
				if (!Failures)
					std::puts("ACCESSIBILITY_MENUS_POPUP case=cancel annotated_command=1 nested_heading_platform=1 existing_tracks=2");
				return;
			}
			auto& Popup = F.Form->Create<TContextMenu>();
			auto& Item = Popup.AddItem(TMenuItemKind::Command);
			Item.SetAction(TComponentRef<TAction>(F.Action));
			Popup.GetOnOpening().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				});
			F.Actor = [&](UINT M)
			{
				if (M == TFixture::Setup)
				{
					CHECK(!Popup.Popup(*F.Form, TPixelPoint{ 50, 80 }));
					CHECK(F.Calls == 0 && F.List.Attempts == 0);
					F.End();
				}
				else
				{
					GUITHREADINFO G{ sizeof(G) };
					CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &G));
					CHECK((G.flags & GUI_INMENUMODE) && G.hwndMenuOwner == F.Form->GetHandle());
					F.Form->Erase(Popup);
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
		}

		void CanvasKeys()
		{
			TFixture F;
			auto& Canvas = F.Form->Create<TDesignSurface>();
			Canvas.Parent = F.Form.get();
			Canvas.SetGeometry(Dcl::TChildGeometry{ { 10, 100 }, 300, 200 });
			Canvas.Realize();
			auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			Canvas.Attach(*Root);
			Canvas.RefreshView();
			const std::array<TShortcut, 11> Keys{ { { 'N', true }, { 'O', true }, { 'S', true }, { 'S', true, true }, { 'Z', true }, { 'Y', true },
				{ VK_DELETE }, { VK_F5 }, { 'X', true }, { 'C', true }, { 'V', true } } };
			std::size_t Index = 0;
			F.Actor = [&](UINT M)
			{
				if (M == TFixture::Setup)
				{
					F.Action.SetShortcut(Keys[Index]);
					std::array<BYTE, 256> State{};
					State[VK_CONTROL] = Keys[Index].Control ? 0x80 : 0;
					State[VK_SHIFT] = Keys[Index].Shift ? 0x80 : 0;
					F.Keyboard.Set(State);
					SetFocus(Canvas.GetHandle());
					CHECK(GetFocus() == Canvas.GetHandle());
					CHECK(PostMessageW(Canvas.GetHandle(), WM_KEYDOWN, Keys[Index].Key, 0));
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else
				{
					CHECK(F.Calls == Index + 1 && F.List.Attempts == Index + 1);
					if (++Index == Keys.size())
						F.End();
					else
						CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException() && Index == Keys.size());
		}

		LRESULT CALLBACK UndoFinish(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Owner)
		{
			const auto Result = DefSubclassProc(H, M, W, L);
			if (M == WM_CHAR)
				CHECK(PostMessageW(reinterpret_cast<HWND>(Owner), TFixture::Finish, 0, 0));
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(H, UndoFinish, Id);
			return Result;
		}

		struct TEditorClipboardReceipt
		{
			HWND Window;
			unsigned Delivered = 0;

			explicit TEditorClipboardReceipt(HWND H)
				: Window(H)
			{
				CHECK(SetWindowSubclass(H, Procedure, 193, reinterpret_cast<DWORD_PTR>(this)));
			}

			~TEditorClipboardReceipt()
			{
				if (IsWindow(Window))
					CHECK(RemoveWindowSubclass(Window, Procedure, 193));
			}

			static LRESULT CALLBACK Procedure(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& Receipt = *reinterpret_cast<TEditorClipboardReceipt*>(Data);
				// Prove editor delivery without allowing the native EDIT to access the interactive clipboard.
				if (M == WM_KEYDOWN && (W == 'X' || W == 'C' || W == 'V'))
				{
					++Receipt.Delivered;
					return 0;
				}
				if (M == WM_CHAR && (W == 3 || W == 22 || W == 24))
					return 0;
				if (M == WM_NCDESTROY)
					RemoveWindowSubclass(H, Procedure, Id);
				return DefSubclassProc(H, M, W, L);
			}
		};

		void EditorUndo()
		{
			TFixture F;
			auto& Edit = F.Form->Create<TTextEdit>();
			Edit.Parent = F.Form.get();
			Edit.Realize();
			Edit.SetText(L"A");
			Edit.SetSelection({ 1, 1 });
			SendMessageW(Edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"B"));
			CHECK(Edit.GetEditText() == L"AB" && SendMessageW(Edit.GetHandle(), EM_CANUNDO, 0, 0));
			CHECK(SetWindowSubclass(Edit.GetHandle(), UndoFinish, 192, reinterpret_cast<DWORD_PTR>(F.Form->GetHandle())));
			TEditorClipboardReceipt Receipt(Edit.GetHandle());
			unsigned Phase = 0;
			constexpr std::array<UINT, 3> Chords{ 'X', 'C', 'V' };
			F.Actor = [&](UINT M)
			{
				if (M == TFixture::Setup)
				{
					const auto Key = Phase < Chords.size() ? Chords[Phase] : UINT('Z');
					F.Action.SetShortcut(TShortcut{ static_cast<std::uint16_t>(Key), true });
					F.QueueKey(Edit.GetHandle(), Key, true);
					if (Phase < Chords.size())
						CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else if (Phase < Chords.size())
				{
					CHECK(Receipt.Delivered == Phase + 1 && F.Calls == 0 && F.List.Attempts == 0 && Edit.GetEditText() == L"AB");
					++Phase;
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
				}
				else
				{
					CHECK(F.Calls == 0 && F.List.Attempts == 0 && Edit.GetEditText() == L"A");
					F.End();
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
		}

		void PopupSelect()
		{
			TFixture F;
			auto& Popup = F.Form->Create<TContextMenu>();
			auto& Annotated = Popup.AddItem(TMenuItemKind::Command);
			Annotated.SetAction(TComponentRef<TAction>(F.Action));
			Annotated.SetAccessibleName(TExplicitAccessibleText{ L"Accessible popup command" });
			Annotated.SetAccessibleDescription(TExplicitAccessibleText{ L"Popup description" });
			auto& Heading = Popup.AddItem(TMenuItemKind::Submenu);
			Heading.Caption = L"Nested heading";
			Heading.SetAccessibleName(TExplicitAccessibleText{ L"Stored heading" });
			Heading.SetAccessibleRole(TAccessibleRole::Button);
			Heading.AddItem(TMenuItemKind::Command).Caption = L"Child";
			TNativeMenuAccessibleClient Client;
			TNativeMenuInput Native(F.Form->GetHandle(),
				[&]() -> TContextMenu&
				{
					return Popup;
				});
			Native.Choose = L"&Invoke\tCtrl+Q";
			auto& Images = F.Form->Create<TImageList>();
			Images.SetImages(PopupImageSource());
			F.List.SetImages(TComponentRef<TImageList>(Images));
			F.Action.SetImageIndex(0);
			TPopupImageReceipt Receipt{ Native, {} };
			Native.Inspect = [&](HMENU Menu)
			{
				CheckPopupAccessibility(*F.Form, Menu, Client, L"Invoke\tCtrl+Q", false);
				Receipt.Paint(Menu, "before-navigation", true);
			};
			Native.BeforeConfirm = [&](HMENU Menu, int Index)
			{
				CHECK(Index == 0);
				Receipt.Paint(Menu, "highlighted", false, true);
			};
			F.Form->Show(SW_SHOWNOACTIVATE);
			const bool Selected = Popup.Popup(*F.Form, TPixelPoint{ 50, 80 });
			Native.Check();
			if (!Selected || F.Calls != 1 || F.List.Attempts != 1)
				Native.Print();
			CHECK(Selected && Native.Opened == 1 && F.Calls == 1 && F.List.Attempts == 1);
			CHECK(Native.Destroyed == 1 && !F.App.GetLastException());
			Client.CheckCount(1);
			if (!Failures)
				std::puts("ACCESSIBILITY_MENUS_POPUP case=select annotated_command=1 nested_heading_platform=1 existing_tracks=1");
		}

		void FramePopupSelect()
		{
			TFixture F;
			auto Frame = MakeComponent<TFrame>(TConstructionContext(F.Ui));
			auto& Actions = Frame->Create<TActionList>();
			auto& Run = Actions.Add();
			Run.Caption = L"Frame command";
			unsigned Calls = 0;
			Run.GetOnExecute().BindRuntime(*Frame,
				[&](TComponent&)
				{
					++Calls;
				});
			auto& Popup = F.Form->Create<TContextMenu>();
			auto& Item = Popup.AddItem(TMenuItemKind::Command);
			F.Form->SetContextMenu(TComponentRef<TContextMenu>(Popup));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Item.SetAction(TComponentRef<TAction>(Run));
				}));
			Frame->SetParent(F.Form.get());
			Item.SetAction(TComponentRef<TAction>(Run));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Frame->SetParent(nullptr);
				}));
			F.Form->Show(SW_SHOWNOACTIVATE);
			for (const auto Text : { L"Frame command", L"Updated frame command" })
			{
				Run.Caption = Text;
				TNativeMenuInput Native(F.Form->GetHandle(),
					[&]() -> TContextMenu&
					{
						return Popup;
					});
				Native.Choose = Text;
				CHECK(Popup.Popup(*F.Form, { 50, 80 }));
				Native.Check();
			}
			CHECK(Calls == 2 && F.Calls == 0 && !F.App.GetLastException());
			F.Form->SetContextMenu({});
			Item.SetAction({});
		}

		void Disposal()
		{
			{
				TFixture F(TDesktopPolicy::Hidden);
				const auto ListIdentity = F.List.GetIdentity(), ActionIdentity = F.Action.GetIdentity();
				const auto MenuRef = TComponentRef<TMainMenu>(F.Menu);
				F.Action.GetOnUpdate().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						F.Form->Erase(F.List);
					});
				CHECK(!F.Action.Execute() && F.Calls == 0);
				CHECK(!F.Form->GetActionList() && F.Form->GetActionList().GetIdentity() == ListIdentity &&
					F.Item.GetAction().GetIdentity() == ActionIdentity && !F.Item.GetAction() && !GetMenu(F.Form->GetHandle()) &&
					!F.Menu.GetHandle());
				CHECK(Throws<TFormCaptureError>(
					[&]
					{
						CaptureForm(*F.Form);
					}));
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						F.Form->SetActionList({});
					}));
				F.Form->SetMainMenu({});
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						F.Form->SetMainMenu(MenuRef);
					}));
				F.Form->SetActionList({});
				CHECK(!F.Form->GetActionList().GetIdentity());
			}
			{
				TFixture F(TDesktopPolicy::Visible);
				F.Menu.GetOnOpening().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++F.Openings;
						F.Form->SetMainMenu({});
						CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
					});
				F.Actor = [&](UINT M)
				{
					if (M == TFixture::Setup)
						F.QueueKey(F.Form->GetHandle(), 'F', false, true);
					else
					{
						CHECK(F.Openings == 1 && !GetMenu(F.Form->GetHandle()) && F.Calls == 0);
						F.End();
					}
				};
				CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
				CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
			}
			{
				TFixture F(TDesktopPolicy::Visible);
				F.Action.GetOnExecute().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++F.Calls;
						F.Form.reset();
					});
				F.Actor = [&](UINT M)
				{
					if (M == TFixture::Setup)
						F.QueueKey(F.Form->GetHandle(), 'Q', true);
				};
				CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
				CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException() && !F.Form && F.Calls == 1);
			}
		}

		std::function<void()> RetrievedAction;

		void RetrievedHook()
		{
			auto Call = std::move(RetrievedAction);
			if (Call)
				Call();
		}

		LRESULT CALLBACK QueuedSourceObserver(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
		{
			if (M == WM_KEYDOWN || M == WM_SYSKEYDOWN || M == WM_CHAR || M == WM_COMMAND)
				++*reinterpret_cast<unsigned*>(Data);
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(W, QueuedSourceObserver, Id);
			return DefSubclassProc(W, M, A, B);
		}

		void MainMenuDisposal()
		{
			{
				TFixture F(TDesktopPolicy::Visible);
				const auto Identity = F.Action.GetIdentity(), ListIdentity = F.List.GetIdentity();
				const auto NativeId = F.Item.GetNativeCommandId();
				const auto Counts = Detail::TCommandTestAccess::Counts();
				auto& Surviving = F.List.Add();
				Surviving.SetCaption(L"Surviving");
				Surviving.SetShortcut(TShortcut{ 'S', true });
				unsigned SurvivorCalls = 0;
				bool Enabled = false;
				Surviving.GetOnExecute().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++SurvivorCalls;
					});
				Surviving.GetOnUpdate().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						Surviving.SetEnabled(Enabled);
					});
				auto& Toolbar = F.Form->Create<TToolBar>();
				Toolbar.SetAlign(TAlign::None);
				Toolbar.Parent = F.Form.get();
				Toolbar.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 30 });
				Toolbar.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Surviving));
				Toolbar.Realize();
				const HMENU Root = F.Menu.GetHandle();
				const auto Installed = F.NativeItem();
				const std::wstring Caption(F.Action.GetCaption());
				CHECK(Root != nullptr);
				CHECK(GetMenu(F.Form->GetHandle()) == Root);
				CHECK(Installed.wID == NativeId);
				CHECK(F.NativeText() == Caption + L"\tCtrl+Q");

				const auto CheckRetiredCommand = [&](const char* Phase)
				{
					const auto Row = F.NativeItem();
					const bool SameMenu = F.Menu.GetHandle() == Root;
					const bool Attached = GetMenu(F.Form->GetHandle()) == Root;
					const bool SameId = Row.wID == NativeId;
					const bool Disabled = (Row.fState & MFS_DISABLED) != 0;
					const bool SameCheck = ((Row.fState ^ Installed.fState) & MFS_CHECKED) == 0;
					const bool CaptionOnly = F.NativeText() == Caption;
					const auto Table = F.List.GetAcceleratorHandle();
					std::array<ACCEL, 2> Keys{};
					const int Count = CopyAcceleratorTableW(Table, Keys.data(), static_cast<int>(Keys.size()));
					const auto& Key = Keys.front();
					const bool CtrlOnly = (Key.fVirt & (FVIRTKEY | FCONTROL | FSHIFT | FALT)) == (FVIRTKEY | FCONTROL);
					std::printf(
						"DISPOSAL_RETIRED phase=%s same_menu=%d attached=%d same_id=%d disabled=%d same_check=%d caption_only=%d table=%d shortcuts=%d ctrl_only=%d key=%u command=%u survivor=%u%c",
						Phase, SameMenu, Attached, SameId, Disabled, SameCheck, CaptionOnly, Table != nullptr, Count, CtrlOnly,
						static_cast<unsigned>(Key.key), static_cast<unsigned>(Key.cmd), static_cast<unsigned>(Surviving.GetActionId()), 10);
					CHECK(SameMenu);
					CHECK(Attached);
					CHECK(SameId);
					CHECK(Disabled);
					CHECK(SameCheck);
					CHECK(CaptionOnly);
					CHECK(Table != nullptr);
					CHECK(Count == 1);
					CHECK(CtrlOnly);
					CHECK(Key.key == 'S');
					CHECK(Key.cmd == Surviving.GetActionId());
				};
				F.Action.GetOnUpdate().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						F.List.Erase(F.Action);
					});
				CHECK(!F.Action.Execute());
				CHECK(F.Calls == 0);
				CHECK(F.List.GetActionCount() == 1);
				CHECK(F.Form->GetActionList().GetIdentity() == ListIdentity);
				CHECK(F.Item.GetAction().GetIdentity() == Identity);
				CHECK(!F.Item.GetAction());
				CheckRetiredCommand("erased");
				SendMessageW(F.Form->GetHandle(), WM_COMMAND, MAKEWPARAM(NativeId, 0), 0);
				CHECK(F.Calls == 0);
				F.List.Update();
				TBBUTTON Button{};
				CHECK(SendMessageW(Toolbar.GetHandle(), TB_GETBUTTON, 0, reinterpret_cast<LPARAM>(&Button)));
				CHECK(!(Button.fsState & TBSTATE_ENABLED));
				CheckRetiredCommand("survivor-disabled");
				Enabled = true;
				F.List.Update();
				CHECK(SendMessageW(Toolbar.GetHandle(), TB_GETBUTTON, 0, reinterpret_cast<LPARAM>(&Button)));
				CHECK(Button.fsState & TBSTATE_ENABLED);
				CheckRetiredCommand("survivor-enabled");
				F.Actor = [&](UINT M)
				{
					if (M == TFixture::Setup)
					{
						F.QueueKey(F.Form->GetHandle(), 'S', true);
						CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
					}
					else
					{
						CHECK(SurvivorCalls == 1);
						CheckRetiredCommand("dispatched");
						F.End();
					}
				};
				CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
				CHECK(F.App.Run(*F.Form) == 0 && SurvivorCalls == 1 && !F.App.GetLastException());
				CHECK(Throws<TFormCaptureError>(
					[&]
					{
						CaptureForm(*F.Form);
					}));
				F.Form->SetMainMenu({});
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						F.Form->SetMainMenu(TComponentRef<TMainMenu>(F.Menu));
					}));
				const auto After = Detail::TCommandTestAccess::Counts();
				CHECK(After.MenusDestroyed > Counts.MenusDestroyed && After.TablesDestroyed > Counts.TablesDestroyed);
			}
			{
				TFixture F(TDesktopPolicy::Hidden);
				auto Removed = F.List.Extract(F.Action);
				auto& NewMenu = F.Form->Create<TMainMenu>();
				NewMenu.AddItem(TMenuItemKind::Command);
				F.Form->SetMainMenu(TComponentRef<TMainMenu>(NewMenu));
				const auto Native = NewMenu.GetHandle();
				CHECK(Native && GetMenu(F.Form->GetHandle()) == Native);
				Removed.reset();
				CHECK(NewMenu.GetHandle() == Native && GetMenu(F.Form->GetHandle()) == Native && F.Form->GetMainMenu().Get() == &NewMenu);
			}
			TFixture F(TDesktopPolicy::Hidden);
			const auto Identity = F.Menu.GetIdentity();
			const auto List = F.Form->GetActionList();
			F.Form->Erase(F.Menu);
			CHECK(!F.Form->GetMainMenu() && F.Form->GetMainMenu().GetIdentity() == Identity &&
				F.Form->GetActionList().GetIdentity() == List.GetIdentity() && !GetMenu(F.Form->GetHandle()));
			CHECK(Throws<TFormCaptureError>(
				[&]
				{
					CaptureForm(*F.Form);
				}));
			F.Form->SetMainMenu({});
			CHECK(!F.Form->GetMainMenu().GetIdentity());
		}

		void Retrieved()
		{
			TFixture F;
			auto& Canvas = F.Form->Create<TDesignSurface>();
			Canvas.Parent = F.Form.get();
			Canvas.SetGeometry(Dcl::TChildGeometry{ { 10, 100 }, 300, 200 });
			Canvas.Realize();
			auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			Canvas.Attach(*Root);
			Canvas.RefreshView();
			MSG RetrievedMessage{};
			std::uint64_t InputEpoch = 0;
			int Case = -1;
			unsigned Calls = 0, ReplacementCalls = 0, Delivered = 0, Hooks = 0;
			unsigned Attempts = 0, IdlePosts = 0;
			bool InvalidateOnUpdate = false, IdleArm = false;
			TComponentRef<TAction> ProbeAction;
			F.Actor = [&](UINT M)
			{
				if (Case >= 0)
				{
					if (M == TFixture::Setup)
					{
						Calls = ReplacementCalls = Delivered = 0;
						InvalidateOnUpdate = false;
						if (ProbeAction)
							F.List.Erase(*ProbeAction.Get());
						auto& Probe = F.List.Add();
						ProbeAction = TComponentRef<TAction>(Probe);
						Probe.SetShortcut(TShortcut{ 'S', true });
						Probe.SetCaption(L"Queued save");
						Probe.GetOnExecute().BindRuntime(*F.Form,
							[&](TComponent&)
							{
								++Calls;
							});
						Probe.GetOnUpdate().BindRuntime(*F.Form,
							[&](TComponent&)
							{
								if (IdleArm)
								{
									IdleArm = false;
									++IdlePosts;
									CHECK(PostMessageW(Canvas.GetHandle(), WM_KEYDOWN, 'S', 0));
								}
								if (InvalidateOnUpdate)
								{
									InvalidateOnUpdate = false;
									Detail::TFormTestAccess::InvalidateCommandContext(*F.Form);
								}
							});
						F.List.Update();
						Attempts = F.List.Attempts;
						CHECK(SetWindowSubclass(Canvas.GetHandle(), QueuedSourceObserver, 0xDCD1, reinterpret_cast<DWORD_PTR>(&Delivered)));
						RetrievedAction = [&]
						{
							struct TFinish
							{
								TComponentRef<TForm> Form;
								~TFinish()
								{
									if (Form)
										CHECK(PostMessageW(Form.Get()->GetHandle(), TFixture::Finish, 0, 0));
								}
							} Finish{ TComponentRef<TForm>(*F.Form) };
							++Hooks;
							CHECK(!Detail::TDesignTestAccess::StaleRetrieved(Canvas));
							Canvas.RefreshView();
							CHECK(Detail::TDesignTestAccess::StaleRetrieved(Canvas));
							switch (Case)
							{
								case 1:
									ProbeAction.Get()->SetEnabled(false);
									break;
								case 2:
									F.List.Erase(*ProbeAction.Get());
									break;
								case 3:
								{
									F.List.Erase(*ProbeAction.Get());
									auto& Replacement = F.List.Add();
									ProbeAction = TComponentRef<TAction>(Replacement);
									Replacement.SetShortcut(TShortcut{ 'S', true });
									Replacement.GetOnExecute().BindRuntime(*F.Form,
										[&](TComponent&)
										{
											++ReplacementCalls;
										});
									break;
								}
								case 4:
									ProbeAction.Get()->SetShortcut(TShortcut{ 'T', true });
									break;
								case 5:
									Detail::TFormTestAccess::InvalidateCommandContext(*F.Form);
									break;
								case 6:
									SetFocus(F.Form->GetHandle());
									break;
								case 7:
								{
									std::array<BYTE, 256> State{};
									F.Keyboard.Set(State);
									break;
								}
								case 8:
								{
									const auto Before = Detail::TDesignTestAccess::RetrievedMessage(Canvas);
									CHECK(PostMessageW(Canvas.GetHandle(), WM_NULL, 0, 0));
									int Quit = 0;
									CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(*F.Form, Quit));
									const auto After = Detail::TDesignTestAccess::RetrievedMessage(Canvas);
									CHECK(Before.first.hwnd == After.first.hwnd && Before.first.message == After.first.message &&
										Before.first.wParam == After.first.wParam && Before.second == After.second);
									break;
								}
								case 9:
									Canvas.ReleaseHandle();
									Canvas.Realize();
									Canvas.RefreshView();
									SetFocus(Canvas.GetHandle());
									break;
								case 12:
								{
									auto Modal = Detail::TFormAccess::BeginNativeDialog(*F.Form);
									Detail::TFormAccess::EndNativeDialog(Modal);
									SetFocus(Canvas.GetHandle());
									break;
								}
								case 13:
									InvalidateOnUpdate = true;
									break;
							}
						};
						if (Case == 15)
						{
							RetrievedAction = {};
							Detail::TDesignTestAccess::AfterRetrieve(nullptr);
							F.CommandHook = [&]
							{
								Detail::TFormTestAccess::InvalidateCommandContext(*F.Form);
							};
							F.QueueKey(F.Form->GetHandle(), 'S', true);
							CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
						}
						else if (Case == 14)
						{
							std::array<BYTE, 256> State{};
							State[VK_CONTROL] = 0x80;
							F.Keyboard.Set(State);
							SetFocus(Canvas.GetHandle());
							CHECK(GetFocus() == Canvas.GetHandle());
							Detail::TDesignTestAccess::AfterRetrieve(RetrievedHook);
							IdleArm = true;
						}
						else if (Case == 11)
						{
							// WM_COMMAND is outside the retrieval hook's input domain.
							// Its original native delivery must not become a form shortcut.
							RetrievedAction = {};
							Detail::TDesignTestAccess::AfterRetrieve(nullptr);
							CHECK(PostMessageW(Canvas.GetHandle(), WM_COMMAND, F.Item.GetNativeCommandId(), 0));
							Canvas.RefreshView();
							CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
						}
						else if (Case == 10)
						{
							Detail::TDesignTestAccess::AfterRetrieve(RetrievedHook);
							SetFocus(Canvas.GetHandle());
							CHECK(PostMessageW(Canvas.GetHandle(), WM_CHAR, L'x', 0));
						}
						else
						{
							Detail::TDesignTestAccess::AfterRetrieve(RetrievedHook);
							F.QueueKey(Canvas.GetHandle(), 'S', true);
						}
					}
					else
					{
						if (auto Error = Detail::TDesignTestAccess::TakeRetrievedFailure())
						{
							try
							{
								std::rethrow_exception(Error);
							}
							catch (const std::exception& E)
							{
								std::fprintf(stderr, "QUEUED_HOOK_FAILURE case=%d type=%s what=%s\n", Case, typeid(E).name(), E.what());
							}
							catch (...)
							{
								std::fprintf(stderr, "QUEUED_HOOK_FAILURE case=%d nonstandard=1\n", Case);
							}
							CHECK(false && "Queued retrieval actor failed");
							F.End();
							return;
						}
						const bool Allowed = Case == 0 || Case == 7 || Case == 8 || Case == 14;
						if (Case == 11)
							std::printf("RETRIEVED_CHILD_COMMAND target=%p form=%p id=%u delivered=%u/1 attempts=%u/0 action_calls=%u/1%c",
								Canvas.GetHandle(), F.Form->GetHandle(), F.Item.GetNativeCommandId(), Delivered, F.List.Attempts - Attempts, F.Calls,
								10);
						CHECK(!RetrievedAction && Calls == (Allowed ? 1u : 0u) && !ReplacementCalls && Delivered == (Case == 11 ? 1u : 0u));
						CHECK(F.List.Attempts == Attempts + ((Allowed || Case == 13) ? 1u : 0u));
						CHECK(F.Calls == 1);
						std::printf("7T_QUEUED_SHORTCUT case=%d executed=%u replacement_calls=%u raw_input=%u attempts=%u\n", Case, Calls,
							ReplacementCalls, Delivered, F.List.Attempts - Attempts);
						if (Case == 15)
							CHECK(!F.CommandHook);
						if (++Case < 16)
							CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
						else
						{
							CHECK(Hooks == 14 && IdlePosts == 1);
							F.End();
						}
					}
					return;
				}
				if (M == TFixture::Setup)
				{
					RetrievedAction = [&]
					{
						const auto Receipt = Detail::TDesignTestAccess::RetrievedMessage(Canvas);
						RetrievedMessage = Receipt.first;
						InputEpoch = Receipt.second;
						F.Action.SetShortcut(TShortcut{ 'W', true });
					};
					Detail::TDesignTestAccess::AfterRetrieve(RetrievedHook);
					F.QueueKey(Canvas.GetHandle(), 'Q', true);
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
				}
				else
				{
					std::printf(
						"7Q_RETRIEVED_RESULT hook_pending=%d calls=%u attempts=%u\n", static_cast<bool>(RetrievedAction), F.Calls, F.List.Attempts);
					CHECK(!RetrievedAction);
					CHECK(F.Calls == 0);
					CHECK(F.List.Attempts == 1);
					CHECK(F.Action.Execute() && F.Calls == 1);
					Case = 0;
					CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
				}
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
			CHECK(Case == 16 && Hooks == 14 && IdlePosts == 1);
			Detail::TDesignTestAccess::AfterRetrieve(nullptr);
			RetrievedAction = {};
		}

#include "menu_structure_native_tests.inc"
	}

	int Entry(int Argc, char** Argv)
	{
		const std::string_view S = Argc == 2 ? Argv[1] : "";

		Run("commands",
			[&]
			{
				if (S == "logical")
					Logical();
				else if (S == "native")
					Native();
				else if (S == "keyboard")
				{
					Keyboard(false);
					AltGrText();
					DialogMnemonics();
				}
				else if (S == "editor")
					Keyboard(true);
				else if (S == "mnemonic_expired")
					ExpiredButtonMnemonics();
				else if (S == "toolbar_mnemonics")
				{
					ToolbarMnemonics();
					ToolbarMnemonicBindings();
					ToolbarMnemonicCapacityAndDesign();
					Windows::ValidateToolbarMnemonicAccessibility();
				}
				else if (S == "alt")
					MenuKeyboard(true);
				else if (S == "f10")
					MenuKeyboard(false);
				else if (S == "reentrant")
					Reentrant();
				else if (S == "retired")
					Retired();
				else if (S == "translation")
					Translation();
				else if (S == "update_changes")
					UpdateChanges();
				else if (S == "failure")
					Failure();
				else if (S == "composition")
					Composition();
				else if (S == "popup_cancel")
					Popup(false);
				else if (S == "popup_dispose")
					Popup(true);
				else if (S == "canvas_keys")
					CanvasKeys();
				else if (S == "editor_undo")
					EditorUndo();
				else if (S == "popup_select")
				{
					PopupSelect();
					FramePopupSelect();
				}
				else if (S == "disposal")
				{
					Disposal();
					MainMenuDisposal();
				}
				else if (S == "retrieved")
					Retrieved();
				else if (S == "menu_structure")
				{
					MenuNativePayloadWork();
					MenuNativePayloadPending();
					MenuInstalledBranches();
					MenuSubtreeStorage();
					MenuAnnotationPositions();
					MenuSynchronousOwnership();
					MenuSynchronousRoots();
					MenuSynchronousReentry();
					MenuSynchronousValues();
					MenuSynchronousActionReentry();
					MenuSynchronousFailures();
					MenuSynchronousRecovery();
					MenuSynchronousBindings();
					MenuHiddenMoves();
					MenuOwnershipPaths();
					ActionMembershipIsolation();
					ActionMembershipConsumers();
					MenuActionRetirement();
					MenuCompletionDependencies();
					MenuExplicitUpdateReentry();
					MenuRevisionCapacity();
					MenuPresentationInput();
					MenuRawDelivery();
					PreparedActionMenuClaims();
					MenuCommandTargets();
					MenuDispatchDrain();
					ContextMenuModal();
					MenuInstalledMnemonics();
					MenuDesignRetiredPresentation();
					MenuPreviewBookmarks();
				}
				else if (S == "menu_structure_native")
					MenuStructureNativeTracks();

				else
					throw std::invalid_argument("Unknown scenario");
			});
		std::printf("Checks:%u Failures:%u\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Commands
