#include "../src/platform/windows/grid_pick_edit.hpp"
#include "../src/platform/windows/property_grid_choices.hpp"
#include "scoped_keyboard_state.hpp"
#include "accessibility_failure_observation.hpp"
#include "list_report_projection.hpp"
#include "native_fixture.hpp"
#include "private_desktop.hpp"
#include "native_geometry_units.hpp"
#include "modal_completion.hpp"
#include "civil_modal_guard.hpp"
#include "test_support.hpp"
#include "../src/platform/windows/accessibility_native_property_grid.hpp"
#include <dcl/windows_metadata_rows.hpp>
#include "window_image.hpp"
#include "../src/platform/windows/layout_test_access.hpp"
#include "../src/platform/windows/drag_image.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "../src/platform/windows/owned_forms_access.hpp"
#include "../src/platform/windows/widget_test_access.hpp"
#include "../src/platform/windows/accessibility_native_combo.hpp"
#include "../src/platform/windows/accessibility_native.hpp"
#include "../src/platform/windows/accessibility_native_list_view.hpp"
#include "../src/core/accessibility_access.hpp"
#include "../src/platform/windows/callback_failure.hpp"
#include "../src/platform/windows/tree_access.hpp"
#include "../src/platform/windows/tree_scroll.hpp"
#include "../src/platform/windows/string_list_dialog_test_access.hpp"
#include "../src/platform/windows/image_dialog_test_access.hpp"
#include "../src/platform/windows/image_test_access.hpp"
#include "../src/platform/windows/image_revision.hpp"
#include "../src/platform/windows/status_bar_panels_dialog_test_access.hpp"
#include "../src/platform/windows/file_filters_dialog_test_access.hpp"
#include "../src/platform/windows/list_data_dialog_access.hpp"
#include <dcl/windows_tree.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_pages.hpp>
#include "../src/platform/windows/pages_access.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_property_grid.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_design.hpp>
#include <dcl/forms.hpp>
#include <dcl/component_graph.hpp>
#include "PagesOracle.hpp"
#include "TreeOracle.hpp"
#include "ListOracle.hpp"
#include "PropertyGridOracle.hpp"
#include "image_list_document.hpp"
#include <array>
#include <cmath>
#include <functional>
#include <wrl/client.h>
#include <shldisp.h>
#include <shlobj.h>
#include <dcl/windows_graphics.hpp>
#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_color_lists.hpp>
#include <dcl/windows_file_controls.hpp>
#include <dcl/windows_text_controls.hpp>
#include <dcl/windows_application_events.hpp>

namespace Dcl::Detail
{
	DCL_API IDropTarget* RegisteredDropTarget(TWinControl& Host);
}

#include "accessibility_combo_popup_tests.hpp"
#include <tuple>

namespace Dcl
{
#include "../src/platform/windows/collection_access.hpp"
}

namespace DclTests::Collections
{
	namespace
	{
		using namespace Dcl;

		struct TTag
		{
		};

		struct TFixture
		{
			TNativeFixtureLease<TTag> Lease;
			TComponentPtr<TForm>& Form = Lease.Host();
			TApplication& App = Lease.App();

			template<class T, class... A>
			T& Add(A&&... Args)
			{
				auto& C =
					Form->Adopt(MakeComponent<T>(TConstructionContext(Form->GetContext(), {}, GetBuiltinFormComponents()), std::forward<A>(Args)...));
				C.Parent = Form.get();
				auto Geometry = std::get<TChildGeometry>(C.GetGeometry());
				Geometry.Position = { 0, 0 };
				if (Geometry.Width)
					Geometry.Width = 300;
				if (Geometry.Height)
					Geometry.Height = 240;
				C.SetGeometry(Geometry);
				return C;
			}

			void Realize()
			{
				Form->Realize();
				CHECK(!App.GetLastException());
			}
		};

		struct TCompletedListDispatch
		{
			inline static TCompletedListDispatch* Creating = nullptr;
			HWND Parent, Window = nullptr;
			HHOOK Hook = nullptr;
			TListView* Control = nullptr;
			unsigned Events = 0;
			bool Dispatched = false, Transient = false;
			unsigned StateReads = 0, GroupReads = 0, EventsDuringQuery = 0;
			bool QueryMutation = false, StaleRead = false;
			std::string DuringQuery;

			explicit TCompletedListDispatch(HWND Root)
				: Parent(Root)
			{
				Creating = this;
				Hook = SetWindowsHookExW(WH_CALLWNDPROCRET, Created, nullptr, GetCurrentThreadId());
				CHECK(Hook);
			}

			~TCompletedListDispatch()
			{
				if (Hook)
					UnhookWindowsHookEx(Hook);
				if (Window && IsWindow(Window))
					RemoveWindowSubclass(Window, Procedure, 0xDCD);
				Creating = nullptr;
			}

			static LRESULT CALLBACK Created(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0 && Creating && !Creating->Window)
				{
					const auto& M = *reinterpret_cast<CWPRETSTRUCT*>(L);
					wchar_t Class[64]{};
					GetClassNameW(M.hwnd, Class, 64);
					if (M.message == WM_CREATE && GetParent(M.hwnd) == Creating->Parent && std::wstring_view(Class) == WC_LISTVIEWW)
					{
						Creating->Window = M.hwnd;
						CHECK(SetWindowSubclass(M.hwnd, Procedure, 0xDCD, reinterpret_cast<DWORD_PTR>(Creating)));
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}

			void FinishCreation()
			{
				CHECK(Window && UnhookWindowsHookEx(Hook));
				Hook = nullptr;
				Creating = nullptr;
			}

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& Probe = *reinterpret_cast<TCompletedListDispatch*>(Data);
				if (Message == LVM_GETITEMSTATE)
					++Probe.StateReads;
				if (Message == LVM_GETGROUPINFO)
					++Probe.GroupReads;
				if (Message == LVM_GETITEMSTATE && Probe.QueryMutation)
				{
					Probe.QueryMutation = false;
					LVITEMW State{};
					State.stateMask = State.state = LVIS_SELECTED | LVIS_FOCUSED;
					CHECK(NativeSendMessage(Window, LVM_SETITEMSTATE, 1, reinterpret_cast<LPARAM>(&State)));
					Probe.DuringQuery = Probe.Control->GetSelectedKey();
					Probe.EventsDuringQuery = Probe.Events;
				}
				if (Message == LVM_GETSELECTIONMARK && Probe.StaleRead)
				{
					Probe.StaleRead = false;
					std::vector<TListViewItem> Items;
					const auto Current = Probe.Control->GetItems();
					for (std::size_t I = 0; I < Current.GetCount(); ++I)
						Items.push_back(Current.Get(I));
					Items.front().Text = L"Changed during reconciliation";
					Probe.Control->SetItems(TListItemCollection(Items));
				}
				if (Message == WM_TIMER && W == 0xDC44)
				{
					Probe.Dispatched = true;
					const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
					SetWindowLongPtrW(Window, GWL_STYLE, Style & ~LVS_SINGLESEL);
					LVITEMW State{};
					State.stateMask = LVIS_SELECTED;
					State.state = LVIS_SELECTED;
					NativeSendMessage(Window, LVM_SETITEMSTATE, 1, reinterpret_cast<LPARAM>(&State));
					Probe.Transient = (NativeSendMessage(Window, LVM_GETITEMSTATE, 0, LVIS_SELECTED) & LVIS_SELECTED) &&
						(NativeSendMessage(Window, LVM_GETITEMSTATE, 1, LVIS_SELECTED) & LVIS_SELECTED);
					CHECK(Probe.Transient && Probe.Events == 0 && Probe.Control->GetSelectedKey() == "old");
					State.state = 0;
					NativeSendMessage(Window, LVM_SETITEMSTATE, 0, reinterpret_cast<LPARAM>(&State));
					State.stateMask = LVIS_FOCUSED;
					State.state = LVIS_FOCUSED;
					NativeSendMessage(Window, LVM_SETITEMSTATE, 1, reinterpret_cast<LPARAM>(&State));
					SetWindowLongPtrW(Window, GWL_STYLE, Style);
					CHECK(Probe.Events == 0);
					return 0;
				}
				if (Message == WM_NCDESTROY)
				{
					RemoveWindowSubclass(Window, Procedure, Id);
					Probe.Window = nullptr;
				}
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		class TGrid final : public TPropertyGrid
		{
		public:
			explicit TGrid(TConstructionKey Key)
				: TPropertyGrid(Key)
			{
			}

			unsigned Accepted = 0, Dialogs = 0;
			bool RefuseStrings = false;
			unsigned* Calls = nullptr;
			unsigned* FocusCalls = nullptr;

		protected:
			TPropertyDialogResult EditDialog(const TPropertyDialogRequest& Request) override
			{
				++Dialogs;
				return TPropertyGrid::EditDialog(Request);
			}

			bool NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& R) override
			{
				if (M == WM_APP + 0x4E0 && FocusCalls)
					++*FocusCalls;
				return TPropertyGrid::NativeMessage(M, W, L, R);
			}

			TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& Edit) override
			{
				if (Calls)
					++*Calls;
				if (RefuseStrings && Edit.DialogValue && std::holds_alternative<TStringList>(*Edit.DialogValue))
					return { false, L"Candidate refused by the property validator." };
				if (Edit.Key == "Width" && Edit.Text == L"bad")
					return { false, L"Width must be a number." };
				++Accepted;
				return TPropertyGrid::AcceptValue(Edit);
			}
		};

#include "property_grid_stage1_tests.inc"
		void StringListGrid(TFixture& F, TGrid& Grid);
		void StringListLifecycle(TFixture& F);

		void Grid()
		{
			TFixture F;
			auto& C = F.Add<TGrid>();
			C.SetPropertySort(TPropertySort::Unsorted);
			C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 160 });
			std::array<TPropertyGridRow, 4> Rows;
			Rows[0].Key = "Group";
			Rows[0].Name = L"Group";
			Rows[0].Editor = TPropertyEditorKind::Parent;
			Rows[1].Key = "Width";
			Rows[1].Name = L"Width";
			Rows[1].Parent = "Group";
			Rows[1].Value = L"100";
			Rows[1].Description = L"Width in pixels";
			Rows[2].Key = "Enabled";
			Rows[2].Name = L"Enabled";
			Rows[2].Value = L"true";
			Rows[2].Editor = TPropertyEditorKind::Choice;
			Rows[2].Choices.emplace_back(L"false", L"false");
			Rows[2].Choices.emplace_back(L"true", L"true");
			Rows[3].Key = "Owner";
			Rows[3].Name = L"Owner";
			Rows[3].ReadOnly = true;
			C.SetRows(Rows);
			CHECK(C.GetRowCount() == 4 && C.GetSelectedKey() == "Group");
			F.Realize();
			CHECK(C.SelectRow("Width") && C.BeginEdit());
			auto& Editor = dynamic_cast<TTextEdit&>(*C.GetEditControl());
			NativeSendMessage(Editor.GetHandle(), WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"bad"));
			NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
			CHECK(C.HasPendingEdit() && Editor.GetEditText() == L"bad" && C.GetError() == L"Width must be a number." && C.Accepted == 0);
			CHECK(!C.SelectRow("Owner") && C.GetSelectedKey() == "Width");
			NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
			CHECK(!C.HasPendingEdit() && C.FindRow("Width")->Value == L"100");
			CHECK(C.BeginEdit());
			NativeSendMessage(Editor.GetHandle(), WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"120"));
			NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
			CHECK(!C.HasPendingEdit() && C.FindRow("Width")->Value == L"120" && C.Accepted == 1);
			CHECK(C.SelectRow("Owner") && !C.BeginEdit());
			CHECK(C.SelectRow("Enabled") && C.BeginEdit());
			auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*C.GetEditControl());
			Combo.SetSelectedIndex(static_cast<std::size_t>(0));
			NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
			CHECK(!C.HasPendingEdit() && C.FindRow("Enabled")->Value == L"false" && C.Accepted == 2);
			const auto Height = C.GetRowHeightPixels().value();
			C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 500, 600 });
			CHECK(C.GetRowHeightPixels().value() == Height);
			C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 160 });
			CHECK(C.GetRowHeightPixels().value() == Height);
			CHECK(C.SetExpanded("Group", false));
			const auto Hidden = C.GetRowRect("Width");
			CHECK(!Hidden);
			CHECK(C.SetExpanded("Group", true));
			CHECK(C.SelectRow("Width"));
			NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_END, 0);
			CHECK(C.GetSelectedKey() == "Owner");
			NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
			CHECK(C.GetSelectedKey() == "Group");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					auto Bad = Rows;
					Bad[1].Key = "Group";
					C.SetRows(Bad);
				}));
			LOGFONTW Logical{};
			const auto OriginalFont = reinterpret_cast<HFONT>(NativeSendMessage(C.GetHandle(), WM_GETFONT, 0, 0));
			CHECK(GetObjectW(OriginalFont, sizeof(Logical), &Logical));
			Logical.lfHeight = -26;
			const auto LargeFont = CreateFontIndirectW(&Logical);
			CHECK(LargeFont);
			NativeSendMessage(C.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(LargeFont), TRUE);
			CHECK(C.GetRowHeightPixels().value() > Height);
			const auto LargeRow = C.GetRowHeightPixels().value();
			C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 350, 500 });
			CHECK(C.GetRowHeightPixels().value() == LargeRow);
			NativeSendMessage(C.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(OriginalFont), TRUE);
			CHECK(DeleteObject(LargeFont));
			CHECK(C.GetRowHeightPixels().value() == Height);
			CHECK(C.GetRowCount() == 4 && !F.App.GetLastException() && !GetCapture());
			std::vector<TPropertyGridRow> Many(0);
			Many.reserve(24);
			for (unsigned I = 0; I < 24; ++I)
			{
				TPropertyGridRow R;
				R.Key = "Row" + std::to_string(I);
				R.Name = L"Row " + std::to_wstring(I);
				R.Value = L"value";
				Many.push_back(R);
			}
			C.SetRows(Many);
			C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 90 });
			CHECK(C.SelectRow("Row20") && C.GetScrollOffset() > 0);
			SCROLLINFO Scroll{ sizeof(Scroll), SIF_ALL };
			CHECK(GetScrollInfo(C.GetHandle(), SB_VERT, &Scroll));
			CHECK(Scroll.nMax == static_cast<int>(Many.size()) * C.GetRowHeightPixels().value() - 1 &&
				Scroll.nPos == -C.GetRowRect("Row0").value().Top);
			NativeSendMessage(C.GetHandle(), WM_VSCROLL, SB_TOP, 0);
			CHECK(C.GetScrollOffset() == 0);
			NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_NEXT, 0);
			CHECK(C.GetSelectedKey() == "Row23");
			NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
			CHECK(C.GetSelectedKey() == "Row0");
			CHECK(C.BeginEdit());
			NativeSendMessage(C.GetEditControl()->GetHandle(), WM_CHAR, L'z', 0);
			const auto Pending = dynamic_cast<TTextEdit&>(*C.GetEditControl()).GetEditText();
			const auto AcceptedBeforeScroll = C.Accepted;
			CHECK(C.SetScrollOffset(700) && !C.HasPendingEdit() && C.Accepted == AcceptedBeforeScroll + 1 && C.FindRow("Row0")->Value == Pending);
			C.SetRows(Rows);
			C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 160 });
			const auto Divider = C.GetDivider();
			const auto GridDpi = C.GetWindowDpi().value();
			const auto DividerPixels = LogicalToPixels(TLogicalPoint{ Divider, 0 }, GridDpi).X,
					   DraggedPixels = LogicalToPixels(TLogicalPoint{ Divider + 25, 0 }, GridDpi).X;
			NativeSendMessage(C.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(DividerPixels, 15));
			CHECK(GetCapture() == C.GetHandle());
			NativeSendMessage(C.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(DraggedPixels, 15));
			CHECK(C.GetDivider() == Divider + 25);
			NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
			CHECK(!GetCapture() && C.GetDivider() == Divider);
			TPropertyGridRow Dialog;
			Dialog.Key = "Dialog";
			Dialog.Name = L"Dialog";
			Dialog.Editor = TPropertyEditorKind::Dialog;
			C.SetRows(std::array{ Dialog });
			Detail::TStringListDialogAccess::Opened(+[](TStringListDialog& D)
				{
					NativeSendMessage(Detail::TStringListDialogAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
			CHECK(C.BeginEdit() && C.Dialogs == 1 && !C.HasPendingEdit());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					RequireComponent<TTextEdit>(C, "MissingEditor");
				}));
			TPropertyGridRow Ref;
			Ref.Key = "Reference";
			Ref.Name = L"Reference";
			Ref.Editor = TPropertyEditorKind::Reference;
			Ref.Choices = { { L"(none)", L"" }, { L"Same label", L"opaque-first" }, { L"Same label", L"opaque-second" } };
			Ref.Value = L"Same label";
			Ref.ChoiceToken = L"opaque-second";
			C.SetRows(std::array{ Ref });
			CHECK(C.BeginEdit());
			auto& RefCombo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*C.GetEditControl());
			CHECK(RefCombo.GetReadOnly() && RefCombo.GetCurrentIndex() == 2);
			RefCombo.SetSelectedIndex(static_cast<std::size_t>(1));
			NativeSendMessage(RefCombo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
			CHECK(!C.HasPendingEdit() && C.FindRow("Reference")->ChoiceToken == L"opaque-first" && C.FindRow("Reference")->Value == L"Same label");
			CHECK(C.BeginEdit());
			Ref.Choices.pop_back();
			Ref.ChoiceToken = L"opaque-first";
			C.SetRows(std::array{ Ref });
			CHECK(!C.HasPendingEdit());
			CHECK(C.BeginEdit());
			NativeSendMessage(RefCombo.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
			CHECK(!C.HasPendingEdit() && C.FindRow("Reference")->ChoiceToken == L"opaque-first");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					auto Bad = Ref;
					Bad.ChoiceToken = L"missing";
					C.SetRows(std::array{ Bad });
				}));
			Ref.Mixed = true;
			C.SetRows(std::array{ Ref });
			CHECK(C.BeginEdit() && !RefCombo.GetCurrentIndex());
			const auto RefAccepted = C.Accepted;
			CHECK(C.AcceptEdit() && C.Accepted == RefAccepted && C.FindRow("Reference")->ChoiceToken == L"opaque-first");
			CHECK(C.BeginEdit() && !RefCombo.GetCurrentIndex());
			CHECK(!C.AcceptEdit(TPropertyAcceptCause::Enter) && C.Accepted == RefAccepted);
			C.CancelEdit();
			StringListGrid(F, C);
			StringListLifecycle(F);
			C.SetRows(Rows);
			CHECK(C.SelectRow("Width") && C.BeginEdit());
			C.RecreateHandle();
			CHECK(!C.HasPendingEdit() && !IsWindowVisible(Editor.GetHandle()) && C.FindRow("Width")->Value == L"100");
			CHECK(C.SelectRow("Width") && C.BeginEdit());
			unsigned DisposingCalls = 0, FocusDispatches = 0;
			C.Calls = &DisposingCalls;
			C.FocusCalls = &FocusDispatches;
			const auto GridWindow = C.GetHandle(), EditorWindow = C.GetEditControl()->GetHandle();
			SetFocus(F.Form->GetHandle());
			const auto BeforeDispatch = FocusDispatches;
			TComponentRef<TPropertyGrid> Reference(C);
			F.Form->Erase(C);
			CHECK(!Reference && !IsWindow(GridWindow) && !IsWindow(EditorWindow) && DisposingCalls == 0);
			MSG Message{};
			while (PeekMessageW(&Message, nullptr, WM_APP + 0x4E0, WM_APP + 0x4E0, PM_REMOVE))
				DispatchMessageW(&Message);
			CHECK(FocusDispatches == BeforeDispatch && DisposingCalls == 0 && !F.App.GetLastException());
		}

		struct TComboGeometryReceipt
		{
			HWND Main = nullptr, Field = nullptr, List = nullptr;
			TPixelBounds Bounds;
			LRESULT FieldHeight = 0, RowHeight = 0, Index = CB_ERR;
			std::wstring Text;
			TTextSelection Caret;
		};

		TComboGeometryReceipt ComboGeometryRead(TComboBox& C, const char* Phase)
		{
			const auto Before = Failures;
			TComboGeometryReceipt R;
			R.Main = C.GetHandle();
			COMBOBOXINFO Info{ sizeof(Info) };
			const bool Read = GetComboBoxInfo(R.Main, &Info) != FALSE;
			CHECK(Read);
			if (!Read)
				throw TScenarioFailure{};
			R.Field = Info.hwndItem;
			R.List = Info.hwndList;
			RECT Rectangle{};
			CHECK(GetWindowRect(R.Main, &Rectangle));
			SetLastError(0);
			const auto Mapped = MapWindowPoints(HWND_DESKTOP, C.GetParent()->GetHandle(), reinterpret_cast<POINT*>(&Rectangle), 2);
			CHECK(Mapped || GetLastError() == 0);
			R.Bounds = { Rectangle.left, Rectangle.top, Rectangle.right - Rectangle.left, Rectangle.bottom - Rectangle.top };
			R.FieldHeight = NativeSendMessage(R.Main, CB_GETITEMHEIGHT, static_cast<WPARAM>(-1), 0);
			R.RowHeight = NativeSendMessage(R.Main, CB_GETITEMHEIGHT, 0, 0);
			R.Index = NativeSendMessage(R.Main, CB_GETCURSEL, 0, 0);
			RECT Drop{}, ListBounds{};
			CHECK(NativeSendMessage(R.Main, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&Drop)));
			CHECK(GetWindowRect(R.List, &ListBounds));
			std::printf(
				"COMBO_GEOMETRY_DROP phase=%s style=%d requested_closed=%d requested_list=%d requested_combined=%lld drop_rect=%ld,%ld,%ld,%ld hidden_list=%ld,%ld,%ld,%ld\n",
				Phase, static_cast<int>(C.GetStyle()), C.GetNativeBounds().value().Height, C.GetDropDownHeight(),
				static_cast<long long>(static_cast<std::int64_t>(C.GetNativeBounds().value().Height) + NativeLength(C, C.GetDropDownHeight())),
				Drop.left, Drop.top, Drop.right - Drop.left, Drop.bottom - Drop.top, ListBounds.left, ListBounds.top,
				ListBounds.right - ListBounds.left, ListBounds.bottom - ListBounds.top);
			std::array<wchar_t, 128> Text{};
			NativeSendMessage(R.Main, WM_GETTEXT, Text.size(), reinterpret_cast<LPARAM>(Text.data()));
			R.Text = Text.data();
			if (C.GetStyle() == TComboBoxStyle::DropDown)
			{
				DWORD Start = MAXDWORD, End = MAXDWORD;
				NativeSendMessage(R.Field, EM_GETSEL, reinterpret_cast<WPARAM>(&Start), reinterpret_cast<LPARAM>(&End));
				R.Caret = { Start, End };
			}
			std::printf(
				"COMBO_GEOMETRY phase=%s style=%d dpi=%u hwnd=%p field=%p list=%p bounds=%d,%d,%d,%d field_height=%lld row_height=%lld index=%lld caret=%zu,%zu text=[%ls]\n",
				Phase, static_cast<int>(C.GetStyle()), C.GetWindowDpi()->Value, R.Main, R.Field, R.List, R.Bounds.Left, R.Bounds.Top, R.Bounds.Width,
				R.Bounds.Height, static_cast<long long>(R.FieldHeight), static_cast<long long>(R.RowHeight), static_cast<long long>(R.Index),
				R.Caret.Start, R.Caret.End, R.Text.c_str());
			const auto Geometry = std::get<Dcl::TChildGeometry>(C.GetGeometry());
			const auto Projected = NativeBounds(C, { Geometry.Position.X, Geometry.Position.Y, Geometry.Width.value(), 0 });
			CHECK(R.FieldHeight > 0 && R.RowHeight > 0 && R.FieldHeight >= R.RowHeight && C.GetNativeBounds().value() == R.Bounds &&
				Projected.Left == R.Bounds.Left && Projected.Top == R.Bounds.Top && Projected.Width == R.Bounds.Width && !C.GetDroppedDown() &&
				!IsWindowVisible(R.List));
			if (Failures != Before)
				throw TScenarioFailure{};
			return R;
		}

		void ComboGeometry()
		{
			struct TFont
			{
				HFONT Handle = nullptr;

				~TFont()
				{
					if (Handle)
						CHECK(DeleteObject(Handle));
				}
			} Font;

			TFixture F;
			F.Form->Realize();
			const auto Gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
			const auto User = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
			auto& List = F.Add<TComboBox>();
			List.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, std::nullopt });
			auto& Edit = F.Add<TComboBox>();
			Edit.SetStyle(TComboBoxStyle::DropDown);
			Edit.SetGeometry(Dcl::TChildGeometry{ { 100, 0 }, 80, std::nullopt });
			const std::array<std::wstring_view, 3> Items{ L"one", L"two", L"three" };
			List.SetItems(Items, 1);
			Edit.SetItems(Items, 2);
			Edit.SetEditSelection({ 1, 4 });
			unsigned Changes = 0;
			for (auto* C : { &List, &Edit })
			{
				C->GetOnSelectionChange().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++Changes;
					});
				C->GetOnEditChange().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++Changes;
					});
			}
			F.Realize();
			auto L = ComboGeometryRead(List, "width-80-intrinsic-height");
			auto E = ComboGeometryRead(Edit, "width-80-intrinsic-height");
			const auto List80 = NativeBounds(List, { 0, 0, 80, 0 }), Edit80 = NativeBounds(Edit, { 100, 0, 80, 0 });
			CHECK((L.Bounds == TPixelBounds{ List80.Left, List80.Top, List80.Width, List.GetNativeBounds().value().Height }) &&
				(E.Bounds == TPixelBounds{ Edit80.Left, Edit80.Top, Edit80.Width, Edit.GetNativeBounds().value().Height }) &&
				!std::get<Dcl::TChildGeometry>(List.GetGeometry()).Height && !std::get<Dcl::TChildGeometry>(Edit.GetGeometry()).Height &&
				L.Index == 1 && E.Index == 2 && L.Text == L"two" && E.Text == L"three" && (E.Caret == TTextSelection{ 1, 4 }) && Changes == 0);
			if (Failures)
				throw TScenarioFailure{};
			NativeSendMessage(E.Field, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"pending"));
			Edit.SetEditSelection({ 1, 5 });
			E = ComboGeometryRead(Edit, "native-draft");
			const std::wstring Draft(Edit.GetEditText());
			const auto Index = Edit.GetCurrentIndex();
			const auto Events = Changes;
			const auto Intact = [&](const TComboGeometryReceipt& A, const TComboGeometryReceipt& B)
			{
				CHECK(A.Index == L.Index && A.Text == L.Text && B.Index == E.Index && B.Text == E.Text && B.Caret == E.Caret &&
					Edit.GetEditText() == Draft && Edit.GetCurrentIndex() == Index && Edit.GetSelectedIndex() == 2 && Edit.GetText() == L"three" &&
					Changes == Events && !F.App.GetLastException());
				if (Failures)
					throw TScenarioFailure{};
			};
			List.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 160, std::nullopt });
			Edit.SetGeometry(Dcl::TChildGeometry{ { 180, 0 }, 160, std::nullopt });
			Intact(ComboGeometryRead(List, "width-160-intrinsic-height"), ComboGeometryRead(Edit, "width-160-intrinsic-height"));
			CHECK(!std::get<Dcl::TChildGeometry>(List.GetGeometry()).Height && !std::get<Dcl::TChildGeometry>(Edit.GetGeometry()).Height &&
				List.GetNativeBounds().value().Height == L.Bounds.Height && Edit.GetNativeBounds().value().Height == E.Bounds.Height);
			LOGFONTW Logical{};
			const auto Original = reinterpret_cast<HFONT>(NativeSendMessage(List.GetHandle(), WM_GETFONT, 0, 0));
			CHECK(GetObjectW(Original, sizeof(Logical), &Logical));
			Logical.lfHeight = -26;
			Font.Handle = CreateFontIndirectW(&Logical);
			CHECK(Font.Handle);
			if (!Font.Handle)
				throw TScenarioFailure{};
			NativeSendMessage(List.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Font.Handle), FALSE);
			NativeSendMessage(Edit.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Font.Handle), FALSE);
			const auto BigList = ComboGeometryRead(List, "borrowed-font-26");
			const auto BigEdit = ComboGeometryRead(Edit, "borrowed-font-26");
			Intact(BigList, BigEdit);
			CHECK(BigList.RowHeight > L.RowHeight && BigEdit.RowHeight > E.RowHeight &&
				(List.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 160, std::nullopt })) &&
				(Edit.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 180, 0 }, 160, std::nullopt })) &&
				BigList.Bounds.Height > L.Bounds.Height && BigEdit.Bounds.Height > E.Bounds.Height);
			const TComponentRef<TComboBox> ListRef(List), EditRef(Edit);
			F.Form->Erase(Edit);
			F.Form->Erase(List);
			CHECK(!ListRef && !EditRef && !IsWindow(BigList.Main) && !IsWindow(BigList.Field) && !IsWindow(BigList.List) && !IsWindow(BigEdit.Main) &&
				!IsWindow(BigEdit.Field) && !IsWindow(BigEdit.List));
			CHECK(DeleteObject(Font.Handle));
			Font.Handle = nullptr;
			const auto FinalGdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
			const auto FinalUser = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
			std::printf("COMBO_GEOMETRY_CLEANUP gdi=%lu->%lu user=%lu->%lu font_deleted=1 fields_destroyed=1 shows=0 popup=0 selector=-1\n", Gdi,
				FinalGdi, User, FinalUser);
			CHECK(Gdi == FinalGdi && User == FinalUser && !F.App.GetLastException());
		}

#include "combo_box_native_tests.inc"

		class TPages final : public TPageControl
		{
		public:
			explicit TPages(TConstructionKey Key)
				: TPageControl(Key)
			{
			}

			bool Permit = true;
			unsigned Attempts = 0;
			bool LastCandidateEmpty = false;
			std::function<void()> Before;

		protected:
			bool CanChangePage(TComponentRef<TTabSheet> Candidate) override
			{
				++Attempts;
				LastCandidateEmpty = !Candidate;
				if (Before)
					Before();
				return Permit;
			}
		};

		TComponentRef<TPageControl> RetiringPages;
		TComponentRef<TTabSheet> RetiringFirst, RetiringSecond;
		bool RetiredInput = false;

		void RetirePageInput()
		{
			RetiredInput = true;
			RetiringPages.Get()->SetActivePage(RetiringSecond);
			RetiringPages.Get()->SetActivePage(RetiringFirst);
		}

		LRESULT CALLBACK CloseAfterInput(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			if (M == WM_APP + 0xDC7)
			{
				reinterpret_cast<TForm*>(Data)->Close();
				return 0;
			}
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(Window, CloseAfterInput, Id);
			return DefSubclassProc(Window, M, W, L);
		}

		struct TFocusLoss
		{
			unsigned Native = 0;
			bool CaretCleared = false;
		};

		LRESULT CALLBACK ObserveFocusLoss(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			const auto Result = DefSubclassProc(Window, M, W, L);
			if (M == WM_KILLFOCUS)
			{
				auto& Receipt = *reinterpret_cast<TFocusLoss*>(Data);
				GUITHREADINFO Info{ sizeof(Info) };
				++Receipt.Native;
				Receipt.CaretCleared = GetGUIThreadInfo(GetCurrentThreadId(), &Info) && Info.hwndCaret != Window;
			}
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(Window, ObserveFocusLoss, Id);
			return Result;
		}

		class THooks final : public TCustomControl
		{
		public:
			explicit THooks(TConstructionKey Key)
				: TCustomControl(Key)
			{
			}

			unsigned Cancels = 0, Inputs = 0, Releases = 0;

		protected:
			UINT GetDialogCode() const override
			{
				return DLGC_WANTCHARS;
			}

			HCURSOR GetClientCursor() const override
			{
				return LoadCursorW(nullptr, IDC_CROSS);
			}

			void CancelInteraction() override
			{
				++Cancels;
			}

			void ReleaseInteraction() override
			{
				++Releases;
			}

			bool Input(const TCustomInput& Value) override
			{
				if (Value.Kind == TCustomInputKind::Cancel)
					++Inputs;
				return false;
			}
		};

#include "resize_completion_tests.inc"

		struct TVisibleOrder
		{
			inline static TVisibleOrder* Current = nullptr;
			unsigned FocusOrder = 0, KeyOrder = 0, Sequence = 0;
			SHORT Control = 0;

			static LRESULT CALLBACK Retrieved(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0 && W == PM_REMOVE && Current)
				{
					const auto& M = *reinterpret_cast<MSG*>(L);
					if (M.message == WM_KEYDOWN && M.wParam == VK_TAB)
					{
						Current->KeyOrder = ++Current->Sequence;
						Current->Control = GetKeyState(VK_CONTROL);
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}
		};

		struct TVisibleStop
		{
			TPageControl& Pages;
			TTabSheet& Expected;
			TForm& Host;
			bool Checked = false;
		};

		LRESULT CALLBACK VisibleStop(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			if (M == WM_APP + 0xDC5)
			{
				auto& S = *reinterpret_cast<TVisibleStop*>(Data);
				CHECK(S.Pages.GetActivePage().Get() == &S.Expected);
				CHECK(!GetCapture());
				S.Checked = true;
				S.Host.Close();
				return 0;
			}
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(Window, VisibleStop, Id);
			return DefSubclassProc(Window, M, W, L);
		}

		int Visible()
		{
			TFixture F;
			F.Form->SetGeometry(Dcl::TFormGeometry{ { 80, 80 }, { 700, 520 } });
			F.Form->Caption = L"DCL tree, combo and page controls";
			auto& Tree = F.Add<TTreeView>();
			Tree.SetGeometry(Dcl::TChildGeometry{ { 12, 12 }, 220, 430 });
			auto& Root = Tree.AddNode({}, L"Components");
			auto& Child = Tree.AddNode(TComponentRef<TTreeNode>(Root), L"Button");
			auto& Grid = F.Add<TPropertyGrid>();
			Grid.SetGeometry(Dcl::TChildGeometry{ { 250, 12 }, 230, 24 });
			Grid.SetPropertySort(TPropertySort::Unsorted);
			TPropertyGridRow Flag;
			Flag.Key = "Flag";
			Flag.Name = L"Flag";
			Flag.Value = L"true";
			Flag.Editor = TPropertyEditorKind::Choice;
			Flag.Choices.emplace_back(L"false", L"false");
			Flag.Choices.emplace_back(L"true", L"true");
			Grid.SetRows(std::array{ Flag });
			auto& Fixed = F.Add<TComboBox>();
			Fixed.SetStyle(TComboBoxStyle::DropDownList);
			Fixed.SetItems(std::array<std::wstring_view, 2>{ L"false", L"true" }, 1);
			Fixed.SetGeometry(Dcl::TChildGeometry{ { 500, 12 }, 150, std::nullopt });
			auto& Edit = F.Add<TComboBox>();
			Edit.SetStyle(TComboBoxStyle::DropDown);
			Edit.SetGeometry(Dcl::TChildGeometry{ { 250, 46 }, 230, std::nullopt });
			const std::array<std::wstring_view, 20> Labels{ L"First", L"Second", L"Third", L"Item03", L"Item04", L"Item05", L"Item06", L"Item07",
				L"Item08", L"Item09", L"Item10", L"Item11", L"Item12", L"Item13", L"Item14", L"Item15", L"Item16", L"Item17", L"Item18", L"Item19" };
			Edit.SetItems(Labels, 1);
			unsigned ComboChanges = 0;
			Edit.GetOnSelectionChange().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++ComboChanges;
				});
			auto& Pages = F.Add<TPageControl>();
			Pages.SetGeometry(Dcl::TChildGeometry{ { 250, 90 }, 390, 350 });
			auto& A = Pages.AddPage(L"Properties");
			auto& B = Pages.AddPage(L"Events");
			auto& First = A.Create<TTextEdit>();
			First.Parent = &A;
			First.SetGeometry(Dcl::TChildGeometry{ { 12, 12 }, 180, 24 });
			First.SetText(L"retained draft");
			auto& Second = B.Create<TTextEdit>();
			Second.Parent = &B;
			Second.SetGeometry(Dcl::TChildGeometry{ { 12, 12 }, 180, 24 });
			Second.SetText(L"event symbol");
			unsigned Changes = 0;
			Pages.GetOnPageChange().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Changes;
				});
			ShowHost(*F.Form);
			SetActiveWindow(F.Form->GetHandle());
			Tree.SetSelectedNode(TComponentRef<TTreeNode>(Root));
			NativeSendMessage(Tree.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
			CHECK(Root.GetExpanded());
			NativeSendMessage(Tree.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
			CHECK(Tree.GetSelectedNode().Get() == &Child);
			auto FinishAccessibilityActivity = Windows::ObserveAccessibleComboActivity();
			for (auto* Combo : { &Fixed, &Edit })
			{
				Windows::SelectAccessibleComboActivity(*Combo);

				Combo->SetDropDownHeight(144);
				SetFocus(Combo->GetHandle());
				Combo->SetDroppedDown(true);
				COMBOBOXINFO Info{ sizeof(Info) };
				CHECK(GetComboBoxInfo(Combo->GetHandle(), &Info) && Combo->GetDroppedDown() && IsWindowVisible(Info.hwndList));
				CHECK(F.Form->GetNativePopupActive());
				wchar_t Class[64]{};
				CHECK(GetClassNameW(Info.hwndList, Class, 64));
				CHECK(std::wstring_view(Class) == L"ComboLBox" && (GetWindowLongPtrW(Info.hwndList, GWL_STYLE) & WS_CHILD));
				CHECK(GetParent(Info.hwndList) == GetDesktopWindow() && !GetWindow(Info.hwndList, GW_OWNER));

				RECT Closed{}, Drop{};
				CHECK(GetWindowRect(Combo->GetHandle(), &Closed));
				CHECK(NativeSendMessage(Combo->GetHandle(), CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&Drop)));
				CHECK(Closed.bottom - Closed.top == Combo->GetNativeBounds().value().Height &&
					Drop.bottom - Drop.top > Combo->GetNativeBounds().value().Height);
				auto& FragmentRootOwner = *Combo;
				auto CheckClosed = Windows::ObserveAccessibleComboPopup(*Combo, Combo == &Edit, FragmentRootOwner);
				if (Combo == &Edit)
				{
					const auto Before = ComboChanges;
					unsigned Closes = 0;
					{
						TComboMessageProbe Probe(*Combo);
						Combo->SetDropDownSizing(TComboDropDownSizing::Height);
						Closes = Probe.Closes;
					}
					std::printf("COMBO_OPEN_MODE_CHANGE closes=%u selection_callbacks=%u\n", Closes, ComboChanges - Before);
					CHECK(Closes == 1 && ComboChanges == Before && Combo->GetDropDownSizing() == TComboDropDownSizing::Height &&
						!Combo->GetDroppedDown());
				}
				NativeSendMessage(Combo->GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
				Combo->SetDroppedDown(false);
				CHECK(!Combo->GetDroppedDown() && !GetCapture() && (!IsWindow(Info.hwndList) || !IsWindowVisible(Info.hwndList)));
				CHECK(!F.Form->GetNativePopupActive());
				CheckClosed();
			}
			CHECK(ComboChanges == 2);
			FinishAccessibilityActivity();
			CHECK(Grid.BeginEdit());
			auto& List = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
			List.SetDroppedDown(true);
			CHECK(List.GetPopupList() && IsWindowVisible(List.GetPopupList()->GetHandle()) && GetFocus() == List.GetHandle() &&
				GetCapture() == List.GetHandle());
			List.SetDroppedDown(false);
			CHECK(Grid.HasPendingEdit() && Grid.FindRow("Flag")->Value == L"true");
			SetFocus(First.GetHandle());
			CHECK(GetFocus() == First.GetHandle());
			TFocusLoss FocusLoss;
			CHECK(SetWindowSubclass(First.GetHandle(), ObserveFocusLoss, 0xDC8, reinterpret_cast<DWORD_PTR>(&FocusLoss)));
			Pages.SetActivePage(TComponentRef<TTabSheet>(B));
			CHECK(GetFocus() == Second.GetHandle() && Changes == 0);
			CHECK(FocusLoss.Native == 1 && FocusLoss.CaretCleared);
			CHECK(RemoveWindowSubclass(First.GetHandle(), ObserveFocusLoss, 0xDC8));
			Pages.SetActivePage(TComponentRef<TTabSheet>(A));
			CHECK(GetFocus() == First.GetHandle());
			const TWindowImage Image(F.Form->GetHandle(), A.GetHandle());
			const auto Paint = Detail::TLayoutTestAccess::Observe(A);
			CHECK(Paint.ThemePaints > 0);
			CHECK(First.GetEditText() == L"retained draft" && Second.GetEditText() == L"event symbol");
			TVisibleOrder Order;
			TVisibleOrder::Current = &Order;
			MSG FocusMessage{};
			const bool Queued = PeekMessageW(&FocusMessage, Grid.GetHandle(), WM_APP + 0x4E0, WM_APP + 0x4E0, PM_REMOVE) != FALSE;
			CHECK(Queued);
			if (!Queued)
			{
				std::fputs("FAIL queue-order candidate is wrong: no grid focus check was queued", stderr);
				throw TScenarioFailure{};
			}
			Order.FocusOrder = ++Order.Sequence;
			DispatchMessageW(&FocusMessage);
			const bool Another = PeekMessageW(&FocusMessage, Grid.GetHandle(), WM_APP + 0x4E0, WM_APP + 0x4E0, PM_NOREMOVE) != FALSE;
			CHECK(!Another);
			if (Another)
				throw TScenarioFailure{};
			CHECK(!Grid.HasPendingEdit() && Grid.FindRow("Flag")->Value == L"true" && GetFocus() == First.GetHandle());
			StringListFocus(F, Grid, true);
			Grid.SetRows(std::array{ Flag });
			SetFocus(First.GetHandle());
			const auto Hook = SetWindowsHookExW(WH_GETMESSAGE, TVisibleOrder::Retrieved, nullptr, GetCurrentThreadId());
			CHECK(Hook);

			struct TOrderScope
			{
				HHOOK Hook;

				~TOrderScope()
				{
					UnhookWindowsHookEx(Hook);
					TVisibleOrder::Current = nullptr;
				}
			} OrderScope{ Hook };

			const auto BeforeFailures = Failures;
			TScopedKeyboardState Keyboard;
			auto Keys = ReadKeyboardTable();
			Keys[VK_CONTROL] = 0x80;
			Keyboard.Set(Keys);
			TVisibleStop Stop{ Pages, B, *F.Form };
			CHECK(SetWindowSubclass(F.Form->GetHandle(), VisibleStop, 0xDC5, reinterpret_cast<DWORD_PTR>(&Stop)));
			CHECK(PostMessageW(First.GetHandle(), WM_KEYDOWN, VK_TAB, 0));
			CHECK(PostMessageW(F.Form->GetHandle(), WM_APP + 0xDC5, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && Stop.Checked && Changes == 1);
			Keyboard.Restore();
			if (Failures != BeforeFailures)
				std::fprintf(stderr, "VISIBLE_KEY_ORDER focus=%u key=%u ctrl=%x\n", Order.FocusOrder, Order.KeyOrder,
					static_cast<unsigned short>(Order.Control));
			CHECK(!F.App.GetLastException() && !GetCapture());
			return 0;
		}

#include "pages_admission_tests.inc"
#include "pages_contract_matrix_tests.inc"
#include "pages_preparation_tests.inc"
#include "pages_geometry_tests.inc"
#include "pages_certification_tests.inc"
#include "collection_batch_tests.inc"
#include "tree_foundation_tests.inc"
#include "tree_stage1_tests.inc"
#include "list_foundation_tests.inc"
#include "list_view_profile_tests.inc"
#include "drop_target_tests.inc"
#include "list_stage1_tests.inc"
#include "tree_reentrancy_tests.inc"
	}

	int Entry(const char* Name)
	{
		Run(Name,
			[&]
			{
				const std::string_view Scenario = Name;
				if (Scenario == "models")
				{
					CHECK(OnPrivateDesktop(ListLabelEditing) == 0);
					SparseStoredSelection();
					ListViewProfile();
					LiveReportList();
					TreeImageIndent();
					TreeInitialPosition();
					TreeLazyExpansion();
					TreeMembershipDeltas();
					TreeLabelEditing();
					TreeOptions();
					ComboConfiguration();
					PageGeneratedBoundaries();
				}
				else if (Scenario == "grid_foundation")
					GridFoundation();
				else if (Scenario == "grid_editors")
					GridApplicationEditors();
				else if (Scenario == "grid_reentrant")
					GridReentrantArrangement();
				else if (Scenario == "grid_intrinsic_failure")
					GridIntrinsicFailure();
				else if (Scenario == "pages_intrinsic_reentrant")
					PageIntrinsicReentrant();
				else if (Scenario == "control_bounds_publication")
					ControlBoundsPublication();
				else if (Scenario == "control_other_publication")
					ControlOtherPublication();
				else if (Scenario == "visible")
					CHECK(OnPrivateDesktop(Visible) == 0);
				else
					throw std::invalid_argument("Unknown native collection scenario.");
			});
		return Failures ? 1 : 0;
	}
}
