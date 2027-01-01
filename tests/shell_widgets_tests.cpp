#include "native_geometry_units.hpp"
#include "native_fixture.hpp"
#include "scoped_keyboard_state.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_actions.hpp>
#include "../src/platform/windows/check_test_access.hpp"
#include "../src/platform/windows/form_mnemonics.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include <dcl/forms.hpp>
#include <dcl/form_fragments.hpp>
#include "../src/platform/windows/widget_test_access.hpp"
#include "../src/platform/windows/accessibility_native_list.hpp"
#include "../src/platform/windows/native_color.hpp"
#include "test_support.hpp"
#include "check_controls_layout.hpp"
#include <commctrl.h>
#include <array>
#include <functional>
#include <thread>
#include <system_error>

namespace DclTests::Writer
{
	int CheckedControlsGolden();
}

namespace DclTests::Widgets
{

	using namespace Dcl;
	using namespace DclTests;

	namespace
	{
		struct TFixture
		{
			struct TFixtureTag
			{
			};

			TNativeFixtureLease<TFixtureTag> Lease;
			TUiContext& Ui = Lease.Ui();
			TApplication& App = Lease.App();
			TComponentPtr<TForm>& Shell = Lease.Host();
			TTextEdit* Edit = &Shell->Create<TTextEdit>();
			TListBox* List = &Shell->Create<TListBox>();
			TButton* Finish = &Shell->Create<TButton>();
			unsigned Changes = 0, Accepts = 0, Cancels = 0, Selections = 0;

			explicit TFixture(std::string_view ExpectedCallbackFailure = {})
				: Lease(ExpectedCallbackFailure)
			{
				Edit->Parent = Shell.get();
				Edit->SetGeometry(Dcl::TChildGeometry{ { 20, 20 }, 250, 30 });
				List->Parent = Shell.get();
				List->SetGeometry(Dcl::TChildGeometry{ { 20, 65 }, 250, 160 });
				Finish->Parent = Shell.get();
				Finish->SetGeometry(Dcl::TChildGeometry{ { 300, 20 }, 100, 30 });
				Edit->GetOnEditChange().BindRuntime(*Shell,
					[&](TComponent&)
					{
						++Changes;
					});
				Edit->GetOnAccept().BindRuntime(*Shell,
					[&](TComponent&)
					{
						++Accepts;
					});
				Edit->GetOnCancel().BindRuntime(*Shell,
					[&](TComponent&)
					{
						++Cancels;
					});
				List->GetOnSelectionChange().BindRuntime(*Shell,
					[&](TComponent&)
					{
						++Selections;
					});
			}

			void Show()
			{
				ShowHost(*Shell);
			}

			void CloseLater()
			{
				Finish->GetOnClick().BindRuntime(*Shell,
					[&](TComponent&)
					{
						Shell->Close();
					});
				CHECK(PostMessageW(Finish->GetHandle(), BM_CLICK, 0, 0));
			}
		};

		std::wstring NativeText(HWND Window)
		{
			std::wstring Result(static_cast<std::size_t>(GetWindowTextLengthW(Window)) + 1, L'\0');
			const int Read = GetWindowTextW(Window, Result.data(), static_cast<int>(Result.size()));
			Result.resize(static_cast<std::size_t>(Read));
			return Result;
		}

		void Replace(TTextEdit& Edit, const wchar_t* Text)
		{
			TNativeActorBoundary Actor("widget text entry");
			Edit.SelectAll();
			NativeSendMessage(Edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Text));
		}

		void Notify(TFixture& F, HWND Window, UINT Code)
		{
			TNativeActorBoundary Actor("widget notification");
			const auto Encoded = MAKEWPARAM(GetDlgCtrlID(Window), Code);
			if (HIWORD(Encoded) >= 0xfffe)
				std::printf("WIDGET_ERROR_RECEIPT word=%u hwnd=%p\n", HIWORD(Encoded), Window);
			NativeSendMessage(F.Shell->GetHandle(), WM_COMMAND, Encoded, reinterpret_cast<LPARAM>(Window));
		}

		void ErrorMessage(const std::exception_ptr& Error, std::string_view Expected)
		{
			CHECK(Error != nullptr);
			if (Error)
				try
				{
					std::rethrow_exception(Error);
				}
				catch (const std::exception& E)
				{
					CHECK(std::string_view(E.what()) == Expected);
				}
		}

#include "text_edit_widget_tests.inc"
#include "text_edit_scroll_tests.inc"

		void Text()
		{
			TFixture F;
			CHECK(!F.Edit->HandleAllocated() && F.Edit->GetText().empty() && F.Edit->GetEditText().empty());
			F.Edit->SetText(L"Initial ✓ 😀");
			CHECK(F.Edit->GetCaption() == F.Edit->GetText() && F.Edit->GetEditText() == F.Edit->GetText());
			CHECK(!F.Edit->IsEditModified() && F.Edit->GetEditStatus() == TTextEditStatus::Ready && F.Changes == 1);
			TControl* Base = F.Edit;
			Base->SetCaption(L"Base");
			TTextEdit::StaticClass().FindProperty("Caption")->Set(*F.Edit, std::wstring(L"Metadata"));
			CHECK(F.Edit->GetText() == L"Metadata" && F.Edit->GetEditText() == L"Metadata");
			for (const auto& Bad : std::array<std::wstring, 2>{ std::wstring(L"a\0b", 3), std::wstring(1, wchar_t{ 0xd800 }) })
			{
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Base->SetCaption(Bad);
					}));
				CHECK(F.Edit->GetText() == L"Metadata" && F.Edit->GetEditText() == L"Metadata");
			}
			CHECK(!TTextEdit::StaticClass().FindProperty("Text"));
			CHECK(TTextEdit::StaticClass().FindEvent("OnAccept") && TListBox::StaticClass().FindEvent("OnSelectionChange"));
			auto& Help = F.Shell->Create<TTextEdit>();
			Help.Parent = F.Shell.get();
			Help.SetGeometry(Dcl::TChildGeometry{ { 300, 65 }, 250, 90 });
			Help.Multiline = true;
			Help.ReadOnly = true;
			Help.VerticalScroll = true;
			Help.Border = false;
			Help.SetBackgroundColor(TSystemColor::ControlFace);
			Help.SetText(L"First\r\nSecond");
			CHECK(Help.GetEditStatus() == TTextEditStatus::Ready && Help.GetEditText() == Help.GetText());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Help.Multiline = false;
				}));
			F.Show();
			const auto HelpStyle = GetWindowLongPtrW(Help.GetHandle(), GWL_STYLE);
			CHECK((HelpStyle & (ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_WANTRETURN | ES_AUTOVSCROLL)) ==
				(ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_WANTRETURN | ES_AUTOVSCROLL));
			CHECK(!(HelpStyle & ES_AUTOHSCROLL) && !(GetWindowLongPtrW(Help.GetHandle(), GWL_EXSTYLE) & WS_EX_CLIENTEDGE));
			CHECK(NativeText(Help.GetHandle()) == Help.GetText());
			Help.SetSelection({ 0, 5 });
			CHECK((Help.GetSelection() == TTextSelection{ 0, 5 }));
			NativeSendMessage(Help.GetHandle(), WM_CHAR, L'z', 0);
			CHECK(Help.GetEditText() == L"First\r\nSecond");
			const auto Dc = GetDC(Help.GetHandle());
			CHECK(Dc);
			const auto Brush =
				NativeSendMessage(F.Shell->GetHandle(), WM_CTLCOLORSTATIC, reinterpret_cast<WPARAM>(Dc), reinterpret_cast<LPARAM>(Help.GetHandle()));
			const auto Expected =
				Detail::ProjectNativeColor(Help.GetBackgroundColor(), TSystemColor::Window, Detail::ReadNativeColorEnvironment()).Color;
			LOGBRUSH NativeBrush{};
			CHECK(Brush && GetObjectW(reinterpret_cast<HBRUSH>(Brush), sizeof(NativeBrush), &NativeBrush) == sizeof(NativeBrush));
			CHECK(NativeBrush.lbColor == Expected && GetBkColor(Dc) == Expected);
			ReleaseDC(Help.GetHandle(), Dc);
			Help.ReadOnly = false;
			Help.SelectAll();
			NativeSendMessage(Help.GetHandle(), WM_CHAR, VK_RETURN, 0);
			CHECK(Help.GetEditStatus() == TTextEditStatus::Ready && Help.GetEditText() == L"\r\n");
			Help.RecreateHandle();
			CHECK(NativeText(Help.GetHandle()) == L"\r\n");
			wchar_t Class[16]{};
			GetClassNameW(F.Edit->GetHandle(), Class, 16);
			CHECK(std::wstring_view(Class) == L"Edit" || std::wstring_view(Class) == L"EDIT");
			CHECK(GetWindowLongPtrW(F.Edit->GetHandle(), GWL_STYLE) & ES_AUTOHSCROLL);
			CHECK(!(GetWindowLongPtrW(F.Edit->GetHandle(), GWL_STYLE) & ES_MULTILINE));
			CHECK(NativeText(F.Edit->GetHandle()) == L"Metadata");
			Replace(*F.Edit, L"Pending");
			CHECK(F.Edit->GetText() == L"Metadata" && F.Edit->GetEditText() == L"Pending" && F.Edit->IsEditModified());
			CHECK(F.Changes > 0);
			F.Edit->RequestAccept();
			CHECK(F.Accepts == 1 && F.Edit->GetText() == L"Metadata" && F.Edit->GetEditText() == L"Pending");
			F.Edit->CancelEdit();
			CHECK(F.Cancels == 1 && F.Edit->GetEditText() == L"Metadata" && !F.Edit->IsEditModified());
			Replace(*F.Edit, L"Dirty");
			const auto Changes = F.Changes;
			F.Edit->SetText(L"Metadata");
			CHECK(F.Edit->GetEditText() == L"Metadata" && F.Changes == Changes + 1 && (F.Edit->GetSelection() == TTextSelection{ 0, 0 }));
			F.Edit->GetOnAccept().BindRuntime(*F.Shell,
				[&](TComponent&)
				{
					++F.Accepts;
					F.Edit->SetText(F.Edit->GetEditText());
				});
			Replace(*F.Edit, L"Committed");
			F.Edit->RequestAccept();
			CHECK(F.Accepts == 2 && F.Edit->GetText() == L"Committed" && !F.Edit->IsEditModified());
			F.Edit->SetSelection({ 1, 5 });
			CHECK((F.Edit->GetSelection() == TTextSelection{ 1, 5 }));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Edit->SetSelection({ 5, 1 });
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Edit->SetSelection({ 0, 99 });
				}));
			NativeSendMessage(F.Edit->GetHandle(), EM_SETSEL, 2, 7);
			F.Edit->RecreateHandle();
			CHECK((F.Edit->GetSelection() == TTextSelection{ 2, 7 }) && F.Edit->GetText() == L"Committed");
			Replace(*F.Edit, L"Recreate pending");
			F.Edit->SetSelection({ 3, 8 });
			F.Edit->ReleaseHandle();
			CHECK((F.Edit->GetSelection() == TTextSelection{ 3, 8 }) && F.Edit->GetEditText() == L"Recreate pending");
			F.Edit->Realize();
			CHECK(NativeText(F.Edit->GetHandle()) == L"Recreate pending" && (F.Edit->GetSelection() == TTextSelection{ 3, 8 }) &&
				F.Edit->GetText() == L"Committed");
			F.Edit->SetText(L"");
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, 0xd83d, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Invalid && F.Edit->GetText().empty());
			F.Edit->RecreateHandle();
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Invalid && F.Edit->GetEditText() == std::wstring(1, wchar_t{ 0xd83d }));
			const auto Accepts = F.Accepts;
			F.Edit->RequestAccept();
			CHECK(F.Accepts == Accepts);
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, 0xde00, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Ready && F.Edit->GetEditText() == L"😀");
			CHECK(!F.App.GetLastException());
			auto DesignEdit = MakeComponent<TTextEdit>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			CHECK(DesignEdit->GetMode() == TCreationMode::Design);
			auto DesignList = MakeComponent<TListBox>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			CHECK(DesignList->GetMode() == TCreationMode::Design &&
				DesignList->GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 120, 96 }) && !DesignList->GetNativeBounds());
			TClassRegistry Registry;
			RegisterWindowsClasses(Registry);
			CHECK(Registry.Find("TTextEdit") == &TTextEdit::StaticClass() && Registry.Find("TListBox") == &TListBox::StaticClass());
			TLoadCoordinator Pending(F.Ui);
			auto Owner = MakeComponent<TForm>(Pending.GetConstructionContext());
			Owner->Visible = false;
			auto& PendingEdit = Owner->Create<TTextEdit>();
			PendingEdit.Parent = Owner.get();
			PendingEdit.Text = L"loading";
			CHECK(PendingEdit.GetText() == L"loading" && !PendingEdit.HandleAllocated());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					PendingEdit.Realize();
				}));
			Pending.Commit();
			PendingEdit.Realize();
			CHECK(NativeText(PendingEdit.GetHandle()) == L"loading");
			TLoadCoordinator Aborted(F.Ui);
			auto AbortedEdit = MakeComponent<TTextEdit>(Aborted.GetConstructionContext());
			AbortedEdit->SetText(L"aborted");
			Aborted.Abort();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					AbortedEdit->Realize();
				}));
			CHECK(!AbortedEdit->HandleAllocated());
			bool ThreadRejected = false;
			std::thread Worker(
				[&]
				{
					ThreadRejected = Throws<std::logic_error>(
						[&]
						{
							F.Edit->SetText(L"wrong thread");
						});
				});
			Worker.join();
			CHECK(ThreadRejected);
			TextStyle(F);
			UnattachedDesignEdit(F);
			OrdinaryEditResize(F);
			OverflowScroll(F);
		}

#include "list_box_widget_tests.inc"
#include "selection_modes_native_tests.inc"
#include "checkbox_radio_widget_tests.inc"

		void List()
		{
			TFixture F;
			const std::array<std::wstring_view, 4> Labels{ L"A", L"Same", L"Same", L"✓ 😀" };
			F.List->SetItems(Labels);
			CHECK(F.List->GetItemCount() == 4 && F.List->GetItem(2) == L"Same" && !F.List->GetSelectedIndex());
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.List->SetSelectedIndex(4);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.List->SetItems(Labels, 4);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					(void)F.List->GetItem(4);
				}));
			const std::array<std::wstring_view, 1> Invalid{ L"broken\nlabel" };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.List->SetItems(Invalid);
				}));
			F.Show();
			CHECK(NativeSendMessage(F.List->GetHandle(), LB_GETCOUNT, 0, 0) == 4);
			CHECK(NativeSendMessage(F.List->GetHandle(), LB_GETCURSEL, 0, 0) == LB_ERR);
			CHECK(!(GetWindowLongPtrW(F.List->GetHandle(), GWL_STYLE) & LBS_SORT));
			F.List->SetSelectedIndex(2);
			CHECK(F.List->GetSelectedIndex() == 2 && F.Selections == 0);
			F.List->SetSelectedIndex(std::nullopt);
			CHECK(!F.List->GetSelectedIndex() && F.Selections == 0);
			F.List->SetSelectedIndex(0);
			SetFocus(F.List->GetHandle());
			NativeSendMessage(F.List->GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
			CHECK(F.List->GetCurrentIndex() == 1 && F.List->GetSelectedIndex() == 0 && F.Selections == 1);
			Notify(F, F.List->GetHandle(), LBN_SELCHANGE);
			CHECK(F.Selections == 1);
			ListConfiguration(F);
			const auto Selections = F.Selections;
			F.List->SetItems(Labels, 3);
			F.List->RecreateHandle();
			CHECK(F.List->GetSelectedIndex() == 3 && NativeSendMessage(F.List->GetHandle(), LB_GETCURSEL, 0, 0) == 3 && F.Selections == Selections);
			F.List->SetItems({});
			CHECK(F.List->GetItemCount() == 0 && !F.List->GetSelectedIndex() && NativeSendMessage(F.List->GetHandle(), LB_GETCOUNT, 0, 0) == 0);
			CHECK(!F.App.GetLastException());
		}

		struct TDefaultCounts
		{
			unsigned Accept = 0, Cancel = 0;
		};

		struct TTabProbe
		{
			TFixture& Fixture;
			HWND Expected;
		};

		constexpr UINT TabComplete = WM_APP + 93;

		LRESULT CALLBACK TabProbe(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			if (Message == TabComplete)
			{
				auto& Probe = *reinterpret_cast<TTabProbe*>(Data);
				CHECK(GetFocus() == Probe.Expected && GetFocus() != Probe.Fixture.Edit->GetHandle());
				Probe.Fixture.Shell->Close();
				return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, TabProbe, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		LRESULT CALLBACK Defaults(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Counts = *reinterpret_cast<TDefaultCounts*>(Data);
			if (Message == DM_GETDEFID)
			{
				return MAKELONG(IDOK, DC_HASDEFID);
			}
			if (Message == WM_COMMAND && LOWORD(WParam) == IDOK)
			{
				++Counts.Accept;
				return 0;
			}
			if (Message == WM_COMMAND && LOWORD(WParam) == IDCANCEL)
			{
				++Counts.Cancel;
				return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, Defaults, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void KeyboardAndLimits()
		{
			TScopedKeyboardState Keyboard;
			auto Keys = ReadKeyboardTable();
			for (const auto Key : { VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_MENU, VK_LMENU, VK_RMENU })
				Keys[Key] = 0;
			Keyboard.Set(Keys);
			TFixture F;
			F.Show();
			TDefaultCounts Counts;
			CHECK(SetWindowSubclass(F.Shell->GetHandle(), Defaults, 71, reinterpret_cast<DWORD_PTR>(&Counts)));
			MSG Enter{ F.Finish->GetHandle(), WM_KEYDOWN, VK_RETURN, 0, 0, { 0, 0 } };
			MSG Escape{ F.Finish->GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0, 0, { 0, 0 } };
			CHECK(IsDialogMessageW(F.Shell->GetHandle(), &Enter) && Counts.Accept == 1);
			CHECK(IsDialogMessageW(F.Shell->GetHandle(), &Escape) && Counts.Cancel == 1);
			F.Edit->SetText(L"baseline");
			Replace(*F.Edit, L"candidate");
			SetFocus(F.Edit->GetHandle());
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_KEYDOWN, VK_RETURN, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_CHAR, VK_RETURN, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_KEYUP, VK_RETURN, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_CHAR, VK_ESCAPE, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_KEYUP, VK_ESCAPE, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_KEYDOWN, VK_TAB, 0));
			F.Finish->GetOnClick().BindRuntime(*F.Shell,
				[&](TComponent&)
				{
					CHECK(F.Accepts == 1 && F.Cancels == 1 && Counts.Accept == 1 && Counts.Cancel == 1);
					CHECK(F.Edit->GetEditText() == L"baseline" && GetFocus() != F.Edit->GetHandle());
					F.Shell->Close();
				});
			CHECK(PostMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0));
			CHECK(F.App.Run(*F.Shell) == 0);
			F.Show();
			F.Edit->SetText(L"");
			NativeSendMessage(F.Edit->GetHandle(), EM_LIMITTEXT, 3, 0);
			NativeSendMessage(F.Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"abcdef"));
			CHECK(F.Edit->GetEditText() == L"abc" && F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			const auto FirstTruncation = F.Changes;
			F.Edit->SelectAll();
			NativeSendMessage(F.Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"uvwxyz"));
			CHECK(F.Edit->GetEditText() == L"uvw" && F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			CHECK(F.Changes > FirstTruncation);
			F.Edit->SelectAll();
			NativeSendMessage(F.Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"abcdef"));
			Notify(F, F.Edit->GetHandle(), EN_CHANGE);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, 1, 0); // Native select-all, no clipboard mutation.
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			F.Edit->SetSelection({ 0, 0 });
			const auto LimitedChanges = F.Changes;
			NativeSendMessage(F.Edit->GetHandle(), WM_KEYDOWN, VK_BACK, 0);
			CHECK(F.Edit->GetEditText() == L"abc" && F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			CHECK(F.Changes == LimitedChanges);
			const auto Accepted = F.Accepts;
			F.Edit->RequestAccept();
			CHECK(F.Accepts == Accepted);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Composing);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_ENDCOMPOSITION, 0, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			F.Edit->RequestAccept();
			CHECK(F.Accepts == Accepted);
			NativeSendMessage(F.Edit->GetHandle(), EM_LIMITTEXT, 32767, 0);
			F.Edit->SelectAll();
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, 0xd83d, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			F.Edit->RequestAccept();
			CHECK(F.Accepts == Accepted);
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, 0xde00, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Ready);
			CHECK(F.Edit->GetEditText() == L"\U0001f600");
			F.Edit->SetText(L"");
			NativeSendMessage(F.Edit->GetHandle(), EM_LIMITTEXT, 3, 0);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
			NativeSendMessage(F.Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"abcdef"));
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Composing);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_ENDCOMPOSITION, 0, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::InputLimited);
			F.Edit->RequestAccept();
			CHECK(F.Accepts == Accepted);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
			F.Edit->SetSelection({ 0, 3 });
			NativeSendMessage(F.Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"ok"));
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Composing);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_ENDCOMPOSITION, 0, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Ready && F.Edit->GetEditText() == L"ok");
			CHECK(F.Changes > LimitedChanges);
			F.Edit->SetText(L"");
			NativeSendMessage(F.Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"abcdef"));
			const auto BeforeSuccessfulEdit = F.Changes;
			F.Edit->SetSelection({ 0, 3 });
			NativeSendMessage(F.Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"ok"));
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Ready && F.Changes > BeforeSuccessfulEdit);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Composing);
			F.Edit->RequestAccept();
			CHECK(F.Accepts == Accepted);
			NativeSendMessage(F.Edit->GetHandle(), WM_IME_ENDCOMPOSITION, 0, 0);
			CHECK(F.Edit->GetEditStatus() == TTextEditStatus::Ready && !F.App.GetLastException());
			F.Edit->SetText(L"");
			SetFocus(F.Edit->GetHandle());
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, L'a', 0);
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, L'b', 0);
			NativeSendMessage(F.Edit->GetHandle(), WM_CHAR, L'c', 0);
			const auto BeforeArrow = F.Edit->GetSelection();
			NativeSendMessage(F.Edit->GetHandle(), WM_KEYDOWN, VK_LEFT, 0);
			if (F.Edit->GetSelection() != TTextSelection{ 2, 2 })
			{
				DWORD Start = 0, End = 0;
				NativeSendMessage(F.Edit->GetHandle(), EM_GETSEL, reinterpret_cast<WPARAM>(&Start), reinterpret_cast<LPARAM>(&End));
				std::printf(
					"EDIT_KEY_NAV_FAILURE root=%p edit=%p focus=%p active=%p selection=%zu,%zu native=%lu,%lu length=%d limit=%lld configured_limit=%zu composing=%d enabled=%d visible=%d\n",
					F.Shell->GetHandle(), F.Edit->GetHandle(), GetFocus(), GetActiveWindow(), F.Edit->GetSelection().Start,
					F.Edit->GetSelection().End, Start, End, GetWindowTextLengthW(F.Edit->GetHandle()),
					static_cast<long long>(NativeSendMessage(F.Edit->GetHandle(), EM_GETLIMITTEXT, 0, 0)), F.Edit->GetMaxLength(),
					static_cast<int>(F.Edit->GetEditStatus()), IsWindowEnabled(F.Edit->GetHandle()), IsWindowVisible(F.Edit->GetHandle()));
				std::printf("EDIT_KEY_NAV_KEYS before=%zu,%zu control=%04x shift=%04x alt=%04x left_control=%04x right_control=%04x\n",
					BeforeArrow.Start, BeforeArrow.End, static_cast<unsigned short>(GetKeyState(VK_CONTROL)),
					static_cast<unsigned short>(GetKeyState(VK_SHIFT)), static_cast<unsigned short>(GetKeyState(VK_MENU)),
					static_cast<unsigned short>(GetKeyState(VK_LCONTROL)), static_cast<unsigned short>(GetKeyState(VK_RCONTROL)));
			}
			CHECK((F.Edit->GetSelection() == TTextSelection{ 2, 2 }));
			NativeSendMessage(F.Edit->GetHandle(), WM_KEYDOWN, VK_DELETE, 0);
			CHECK(F.Edit->GetEditText() == L"ab");
			CHECK(NativeSendMessage(F.Edit->GetHandle(), EM_CANUNDO, 0, 0));
			NativeSendMessage(F.Edit->GetHandle(), WM_UNDO, 0, 0);
			CHECK(F.Edit->GetEditText() == L"abc");
			F.Edit->SetSelection({ 0, 2 });
			NativeSendMessage(F.Edit->GetHandle(), WM_CLEAR, 0, 0);
			CHECK(F.Edit->GetEditText() == L"c" && F.Edit->GetText().empty());
			{
				TFixture Navigation;
				Navigation.Show();
				SetFocus(Navigation.Edit->GetHandle());
				TTabProbe Probe{ Navigation, Navigation.List->GetHandle() };
				CHECK(Probe.Expected && Probe.Expected != Navigation.Edit->GetHandle());
				CHECK(SetWindowSubclass(Navigation.Shell->GetHandle(), TabProbe, 77, reinterpret_cast<DWORD_PTR>(&Probe)));
				CHECK(PostMessageW(Navigation.Edit->GetHandle(), WM_KEYDOWN, VK_TAB, 0));
				CHECK(PostMessageW(Navigation.Shell->GetHandle(), TabComplete, 0, 0));
				CHECK(Navigation.App.Run(*Navigation.Shell) == 0);
			}
		}

		TFixture* ActiveFixture = nullptr;

		void RetrievedPopulate()
		{
			ActiveFixture->Edit->SetText(L"new baseline");
		}

		void RetrievedListPopulate()
		{
			const std::array<std::wstring_view, 2> Rows{ L"Replacement", L"Next" };
			ActiveFixture->List->SetItems(Rows, 0);
		}

		bool DialogPopulated = false;
		WPARAM DialogInput = VK_RETURN;

		LRESULT CALLBACK DialogPopulate(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			if (Message == WM_GETDLGCODE && WParam == DialogInput && !DialogPopulated)
			{
				DialogPopulated = true;
				reinterpret_cast<TTextEdit*>(Data)->SetText(L"dialog replacement");
				NativeSendMessage(Window, WM_CHAR, L'Z', 0);
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, DialogPopulate, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void Retirement()
		{
			TFixture F;
			F.Show();
			ActiveFixture = &F;
			F.Edit->SetText(L"old");
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_CHAR, L'X', 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_CLEAR, 0, 0));
			F.Edit->SetText(L"new");
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_CHAR, L'Y', 0));
			F.Finish->GetOnClick().BindRuntime(*F.Shell,
				[&](TComponent&)
				{
					CHECK(F.Edit->GetText() == L"new" && F.Edit->GetEditText() == L"Ynew" && F.Edit->GetEditStatus() == TTextEditStatus::Ready);
					F.Shell->Close();
				});
			CHECK(PostMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0));
			CHECK(F.App.Run(*F.Shell) == 0 && !F.App.GetLastException());
			F.Show();
			SetFocus(F.Edit->GetHandle());
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), WM_UNDO, 0, 0));
			Detail::TWidgetTestAccess::AfterRetrieve(RetrievedPopulate);
			F.Finish->GetOnClick().BindRuntime(*F.Shell,
				[&](TComponent&)
				{
					CHECK(F.Edit->GetEditText() == L"new baseline" && F.Edit->GetEditStatus() == TTextEditStatus::Ready);
					F.Shell->Close();
				});
			CHECK(PostMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0));
			CHECK(F.App.Run(*F.Shell) == 0);
			F.Show();
			PostQuitMessage(79);
			F.Edit->SetText(L"after quit");
			CHECK(F.App.Run(*F.Shell) == 79);
			F.Show();
			const std::array<std::wstring_view, 2> Rows{ L"Old", L"Old2" };
			F.List->SetItems(Rows, 1);
			CHECK(F.List->GetSelectedIndex() == 1 && F.List->GetCurrentIndex() == 1);
			CHECK(PostMessageW(F.List->GetHandle(), LB_SETCURSEL, 1, 0));
			CHECK(PostMessageW(F.Edit->GetHandle(), LB_SETCURSEL, 1, 0));
			F.List->SetSelectedIndex(0);
			MSG ListInput{};
			CHECK(!PeekMessageW(&ListInput, F.List->GetHandle(), LB_SETCURSEL, LB_SETCURSEL, PM_REMOVE));
			CHECK(PeekMessageW(&ListInput, F.Edit->GetHandle(), LB_SETCURSEL, LB_SETCURSEL, PM_REMOVE));
			CHECK(ListInput.hwnd == F.Edit->GetHandle() && ListInput.wParam == 1);
			for (const UINT Message : { WM_KEYDOWN, LB_SETCURSEL })
			{
				if (Message == LB_SETCURSEL)
				{
					F.Show();
					F.List->SetItems(Rows, 0);
				}
				SetFocus(F.List->GetHandle());
				CHECK(PostMessageW(F.List->GetHandle(), Message, Message == LB_SETCURSEL ? 1 : VK_DOWN, 0));
				Detail::TWidgetTestAccess::AfterRetrieve(RetrievedListPopulate);
				F.Finish->GetOnClick().BindRuntime(*F.Shell,
					[&](TComponent&)
					{
						CHECK(F.List->GetItem(0) == L"Replacement" && F.List->GetSelectedIndex() == 0 && F.List->GetCurrentIndex() == 0 &&
							F.Selections == 0 && NativeSendMessage(F.List->GetHandle(), LB_GETCURSEL, 0, 0) == 0);
						F.Shell->Close();
					});
				CHECK(PostMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0));
				CHECK(F.App.Run(*F.Shell) == 0);
			}
			for (const auto Input :
				std::array<MSG, 2>{ MSG{ nullptr, WM_KEYDOWN, VK_RETURN, 0, 0, { 0, 0 } }, MSG{ nullptr, WM_CHAR, L'X', 0, 0, { 0, 0 } } })
			{
				F.Show();
				F.Accepts = 0;
				DialogPopulated = false;
				DialogInput = Input.wParam;
				CHECK(SetWindowSubclass(F.Edit->GetHandle(), DialogPopulate, 76, reinterpret_cast<DWORD_PTR>(F.Edit)));
				const auto BeforeNestedInput = F.Changes;
				SetFocus(F.Edit->GetHandle());
				CHECK(PostMessageW(F.Edit->GetHandle(), Input.message, Input.wParam, Input.lParam));
				F.Finish->GetOnClick().BindRuntime(*F.Shell,
					[&](TComponent&)
					{
						CHECK(DialogPopulated && F.Accepts == 0 && F.Edit->GetText() == L"dialog replacement");
						CHECK(F.Edit->GetEditText() == L"Zdialog replacement" && F.Changes == BeforeNestedInput + 2);
						F.Shell->Close();
					});
				CHECK(PostMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0));
				CHECK(F.App.Run(*F.Shell) == 0);
			}
			F.Show();
			F.List->SetSelectedIndex(1);
			CHECK(F.List->GetSelectedIndex() == 1 && F.List->GetCurrentIndex() == 1);
			CHECK(PostMessageW(F.List->GetHandle(), WM_KEYDOWN, VK_DOWN, 0));
			F.List->SetSelectedIndex(0);
			CHECK(PostMessageW(F.List->GetHandle(), WM_KEYDOWN, VK_DOWN, 0));
			F.Finish->GetOnClick().BindRuntime(*F.Shell,
				[&](TComponent&)
				{
					CHECK(F.List->GetCurrentIndex() == 1 && F.List->GetSelectedIndex() == 0 && F.Selections == 1);
					F.Shell->Close();
				});
			CHECK(PostMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0));
			CHECK(F.App.Run(*F.Shell) == 0);
			ActiveFixture = nullptr;
		}

		bool Superseded = false;
		bool ListSuperseded = false;

		LRESULT CALLBACK Supersede(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Edit = *reinterpret_cast<TTextEdit*>(Data);
			if (Message == WM_SETTEXT && !Superseded)
			{
				Superseded = true;
				Edit.SetText(L"newer");
				return TRUE;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, Supersede, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		LRESULT CALLBACK SupersedeList(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& List = *reinterpret_cast<TListBox*>(Data);
			if (Message == LB_ADDSTRING && !ListSuperseded)
			{
				ListSuperseded = true;
				const std::array<std::wstring_view, 1> New{ L"Newest" };
				List.SetItems(New, 0);
				return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, SupersedeList, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void Reentrant()
		{
			{
				TFixture F;
				F.Show();
				unsigned ChangeCalls = 0;
				F.Edit->GetOnEditChange().BindRuntime(*F.Shell,
					[&](TComponent&)
					{
						++ChangeCalls;
						F.Edit->SetText(L"populated");
					});
				Replace(*F.Edit, L"user");
				CHECK(F.Edit->GetText() == L"populated" && F.Edit->GetEditText() == L"populated");
				CHECK(ChangeCalls == 2);
				F.Edit->GetOnEditChange().Clear();
				Superseded = false;
				CHECK(SetWindowSubclass(F.Edit->GetHandle(), Supersede, 72, reinterpret_cast<DWORD_PTR>(F.Edit)));
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Edit->SetText(L"obsolete");
					}));
				CHECK(F.Edit->GetText() == L"newer" && F.Edit->GetEditText() == L"newer" && NativeText(F.Edit->GetHandle()) == L"newer" &&
					!F.App.GetLastException());
				auto Prepared =
					TTextEdit::StaticClass().PrepareEdit(*F.Edit, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"obsolete prepared") } });
				Superseded = false;
				CHECK(Throws<std::logic_error>(
						  [&]
						  {
							  Prepared.Apply();
						  }) &&
					Prepared.WasPublished() && Superseded && F.Edit->HandleAllocated() && F.Edit->GetText() == L"newer" &&
					F.Edit->GetEditText() == L"newer" && NativeText(F.Edit->GetHandle()) == L"newer" && !F.App.GetLastException());
				std::printf("PREPARED_TEXT_REENTRY published=1 newer_preserved=1 hwnd_preserved=1 no_repeat=1\n");
			}
			for (int Which = 0; Which < 4; ++Which)
			{
				TFixture F;
				F.Show();
				TComponentRef<TTextEdit> Ref(*F.Edit);
				auto Dispose = [&](TComponent&)
				{
					F.Shell->Erase(*F.Edit);
				};
				if (Which == 0)
				{
					F.Edit->GetOnEditChange().BindRuntime(*F.Shell, Dispose);
					Replace(*F.Edit, L"x");
				}
				if (Which == 1)
				{
					F.Edit->GetOnAccept().BindRuntime(*F.Shell, Dispose);
					F.Edit->RequestAccept();
				}
				if (Which == 2)
				{
					F.Edit->GetOnCancel().BindRuntime(*F.Shell, Dispose);
					F.Edit->CancelEdit();
				}
				if (Which == 3)
				{
					F.Edit->GetOnAccept().BindRuntime(*F.Shell,
						[&](TComponent&)
						{
							F.Shell.reset();
						});
					F.Edit->RequestAccept();
				}
				CHECK(!Ref);
			}
			{
				TFixture F;
				const std::array<std::wstring_view, 2> Rows{ L"A", L"B" };
				F.List->SetItems(Rows);
				F.Show();
				TComponentRef<TListBox> Ref(*F.List);
				F.List->GetOnSelectionChange().BindRuntime(*F.Shell,
					[&](TComponent&)
					{
						F.Shell->Erase(*F.List);
					});
				NativeSendMessage(F.List->GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
				CHECK(!Ref && !F.App.GetLastException());
			}
			{
				TFixture F;
				const std::array<std::wstring_view, 2> Rows{ L"A", L"B" };
				F.List->SetItems(Rows, 0);
				F.Show();
				ListSuperseded = false;
				CHECK(SetWindowSubclass(F.List->GetHandle(), SupersedeList, 73, reinterpret_cast<DWORD_PTR>(F.List)));
				const std::array<std::wstring_view, 2> Replacement{ L"Changed A", L"Changed B" };
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.List->SetItems(Replacement, 1);
					}));
				CHECK(F.List->GetItemCount() == 1 && F.List->GetItem(0) == L"Newest" && F.List->GetSelectedIndex() == 0 &&
					F.List->GetCurrentIndex() == 0 && F.List->HandleAllocated() && NativeSendMessage(F.List->GetHandle(), LB_GETCOUNT, 0, 0) == 1 &&
					NativeSendMessage(F.List->GetHandle(), LB_GETCURSEL, 0, 0) == 0 && !F.App.GetLastException());
				RemoveWindowSubclass(F.List->GetHandle(), SupersedeList, 73);
				auto& Panel = F.Shell->Create<TPanel>();
				Panel.Parent = F.Shell.get();
				Panel.Realize();
				F.List->GetOnSelectionChange().BindRuntime(*F.Shell,
					[&](TComponent&)
					{
						F.List->Parent = &Panel;
						F.List->RecreateHandle();
					});
				F.List->SetItems(Rows, 0);
				NativeSendMessage(F.List->GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
				CHECK(F.List->Parent == &Panel && F.List->GetCurrentIndex() == 1 && F.List->GetSelectedIndex() == 0 &&
					GetParent(F.List->GetHandle()) == Panel.GetHandle());
			}
			{
				TFixture F("widget event");
				F.Show();
				F.Edit->GetOnEditChange().BindRuntime(*F.Shell,
					[](TComponent&)
					{
						throw std::runtime_error("widget event");
					});
				CHECK(PostMessageW(F.Edit->GetHandle(), WM_CHAR, L'x', 0));
				CHECK(F.App.Run(*F.Shell) == 1 && F.App.GetLastException());
			}
		}

		void Failure()
		{
			TFixture F;
			F.Edit->SetText(L"baseline");
			F.Show();
			Replace(*F.Edit, L"pending");
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ApplyText);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.Edit->SetText(L"failed");
				}));
			CHECK(F.Edit->GetText() == L"baseline" && F.Edit->GetEditText() == L"pending" && !F.Edit->HandleAllocated() && !F.App.GetLastException());
			F.Edit->Realize();
			CHECK(NativeText(F.Edit->GetHandle()) == L"pending");
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ReadText);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.Edit->SetText(L"failed readback");
				}));
			CHECK(F.Edit->GetText() == L"baseline" && F.Edit->GetEditText() == L"pending" && !F.Edit->HandleAllocated());
			F.Edit->Realize();
			const std::array<std::wstring_view, 3> Rows{ L"One", L"Two", L"Three" };
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow, 1);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.List->SetItems(Rows, 2);
				}));
			CHECK(F.List->GetItemCount() == 3 && F.List->GetSelectedIndex() == 2 && !F.List->HandleAllocated());
			F.List->Realize();
			CHECK(NativeSendMessage(F.List->GetHandle(), LB_GETCOUNT, 0, 0) == 3);
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::SelectRow);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.List->SetSelectedIndex(1);
				}));
			CHECK(F.List->GetSelectedIndex() == 1 && !F.List->HandleAllocated() && !F.App.GetLastException());
			F.List->Realize();
			CHECK(NativeSendMessage(F.List->GetHandle(), LB_GETCURSEL, 0, 0) == 1);
			{
				TFixture CallbackFailure("Native edit ran out of buffer space.");
				CallbackFailure.Show();
				Notify(CallbackFailure, CallbackFailure.Edit->GetHandle(), EN_ERRSPACE);
				CHECK(CallbackFailure.App.GetLastException() != nullptr);
			}
			{
				TFixture CallbackFailure("Native list ran out of buffer space.");
				CallbackFailure.Show();
				constexpr WORD Code = static_cast<WORD>(LBN_ERRSPACE);
				CHECK(Code == 0xfffe);
				Notify(CallbackFailure, CallbackFailure.List->GetHandle(), Code);
				ErrorMessage(CallbackFailure.App.GetLastException(), "Native list ran out of buffer space.");
			}
			{
				TFixture CallbackFailure("Native combo ran out of buffer space.");
				auto& Combo = CallbackFailure.Shell->Create<TComboBox>();
				Combo.Parent = CallbackFailure.Shell.get();
				Combo.SetItems(std::array<std::wstring_view, 1>{ L"row" }, 0);
				CallbackFailure.Show();
				constexpr WORD Code = static_cast<WORD>(CBN_ERRSPACE);
				CHECK(Code == 0xffff);
				Notify(CallbackFailure, Combo.GetHandle(), Code);
				ErrorMessage(CallbackFailure.App.GetLastException(), "Native combo ran out of buffer space.");
			}
		}

		LRESULT CALLBACK RowFailure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR)
		{
			if (Message == LB_ADDSTRING)
			{
				return LB_ERRSPACE;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, RowFailure, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void NativeFailure()
		{
			TFixture F;
			F.Show();
			const std::array<std::wstring_view, 2> Rows{ L"First", L"Second" };
			CHECK(SetWindowSubclass(F.List->GetHandle(), RowFailure, 75, 0));
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					F.List->SetItems(Rows, 1);
				}));
			CHECK(F.List->GetItemCount() == 2 && F.List->GetSelectedIndex() == 1 && !F.List->HandleAllocated());
			F.List->Realize();
			CHECK(NativeSendMessage(F.List->GetHandle(), LB_GETCOUNT, 0, 0) == 2);
			CHECK(!F.App.GetLastException());
		}

	}

	int Entry(int Argc, char** Argv)
	{
		if (Argc != 2)
		{
			return 2;
		}
		const std::string_view Name = Argv[1];

		Run(Argv[1],
			[&]
			{
				if (Name == "checkbox_radio_model")
				{
					CheckBoxRadioModel();
					if (!Failures)
						DclTests::Writer::CheckedControlsGolden();
				}
				else if (Name == "checkbox_radio_native")
				{
					CheckBoxRadioNative();
				}
				else if (Name == "checkbox_radio_keyboard")
				{
					CheckBoxRadioKeyboard();
				}
				else if (Name == "checkbox_radio_actions")
				{
					CheckBoxRadioActions();
				}
				else if (Name == "selection_modes")
				{
					List();
					if (!Failures)
						SelectionModesNative();
				}
				else if (Name == "text")
				{
					Text();
				}
				else if (Name == "list")
				{
					List();
				}
				else if (Name == "keyboard")
				{
					KeyboardAndLimits();
				}
				else if (Name == "retirement")
				{
					Retirement();
				}
				else if (Name == "reentrant")
				{
					Reentrant();
				}
				else if (Name == "failure")
				{
					Failure();
				}
				else if (Name == "native_failure")
				{
					NativeFailure();
				}

				else
				{
					throw std::runtime_error("unknown scenario");
				}
			});
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Widgets
