// dcl_form_bindings format=1 unit=Sample
// schema=10 package_abi=188
#pragma once
#include <dcl/forms.hpp>
#include <dcl/form_components.hpp>
#include <dcl/package_abi.h>
#include <array>
#include <dcl/compiled_forms.hpp>
#include <concepts>
#include <string>
#include <string_view>

static_assert(DCL_PACKAGE_ABI_REVISION == 188u, "Generated form requires DCL package ABI 188.");

namespace DclForm_Sample
{
	namespace Detail
	{
		inline constexpr char Chunk_0[] =
			"\x7B\x0A\x20\x20\x22\x76\x65\x72\x73\x69\x6F\x6E\x22\x3A\x20\x31\x30\x2C\x0A\x20\x20\x22\x72\x6F\x6F\x74\x22\x3A\x20\x7B\x0A\x20"
			"\x20\x20\x20\x22\x63\x6C\x61\x73\x73\x22\x3A\x20\x22\x54\x46\x6F\x72\x6D\x22\x2C\x0A\x20\x20\x20\x20\x22\x6E\x61\x6D\x65\x22\x3A"
			"\x20\x22\x4D\x61\x69\x6E\x46\x6F\x72\x6D\x22\x2C\x0A\x20\x20\x20\x20\x22\x70\x72\x6F\x70\x65\x72\x74\x69\x65\x73\x22\x3A\x20\x7B"
			"\x0A\x20\x20\x20\x20\x20\x20\x22\x43\x61\x70\x74\x69\x6F\x6E\x22\x3A\x20\x22\x44\x43\x4C\x20\x65\x78\x61\x6D\x70\x6C\x65\x22\x2C"
			"\x0A\x20\x20\x20\x20\x20\x20\x22\x47\x65\x6F\x6D\x65\x74\x72\x79\x22\x3A\x20\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22\x63\x6C"
			"\x69\x65\x6E\x74\x57\x69\x64\x74\x68\x22\x3A\x20\x34\x38\x30\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22\x63\x6C\x69\x65\x6E\x74"
			"\x48\x65\x69\x67\x68\x74\x22\x3A\x20\x33\x30\x30\x0A\x20\x20\x20\x20\x20\x20\x7D\x0A\x20\x20\x20\x20\x7D\x2C\x0A\x20\x20\x20\x20"
			"\x22\x63\x6F\x6D\x70\x6F\x6E\x65\x6E\x74\x73\x22\x3A\x20\x5B\x0A\x20\x20\x20\x20\x20\x20\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20"
			"\x22\x63\x6C\x61\x73\x73\x22\x3A\x20\x22\x54\x50\x61\x6E\x65\x6C\x22\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22\x6E\x61\x6D\x65"
			"\x22\x3A\x20\x22\x54\x6F\x6F\x6C\x73\x50\x61\x6E\x65\x6C\x22\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22\x70\x61\x72\x65\x6E\x74"
			"\x22\x3A\x20\x22\x4D\x61\x69\x6E\x46\x6F\x72\x6D\x22\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22\x70\x72\x6F\x70\x65\x72\x74\x69"
			"\x65\x73\x22\x3A\x20\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x47\x65\x6F\x6D\x65\x74\x72\x79\x22\x3A\x20\x7B\x0A\x20"
			"\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x78\x22\x3A\x20\x31\x32\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20"
			"\x22\x79\x22\x3A\x20\x31\x32\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x77\x69\x64\x74\x68\x22\x3A\x20\x31\x38"
			"\x30\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x7D\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x7D\x2C\x0A\x20\x20\x20\x20\x20\x20\x20"
			"\x20\x22\x63\x6F\x6D\x70\x6F\x6E\x65\x6E\x74\x73\x22\x3A\x20\x5B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x7B\x0A\x20\x20\x20"
			"\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x63\x6C\x61\x73\x73\x22\x3A\x20\x22\x54\x42\x75\x74\x74\x6F\x6E\x22\x2C\x0A\x20\x20\x20"
			"\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x6E\x61\x6D\x65\x22\x3A\x20\x22\x41\x70\x70\x6C\x79\x42\x75\x74\x74\x6F\x6E\x22\x2C\x0A"
			"\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x70\x61\x72\x65\x6E\x74\x22\x3A\x20\x22\x4D\x61\x69\x6E\x46\x6F\x72\x6D\x22"
			"\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x70\x72\x6F\x70\x65\x72\x74\x69\x65\x73\x22\x3A\x20\x7B\x0A\x20\x20"
			"\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x43\x61\x70\x74\x69\x6F\x6E\x22\x3A\x20\x22\x41\x70\x70\x6C\x79\x20\xE2\x9C"
			"\x93\x20\xF0\x9F\x98\x80\x22\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x47\x65\x6F\x6D\x65\x74\x72\x79"
			"\x22\x3A\x20\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x78\x22\x3A\x20\x32\x32\x30\x2C\x0A\x20"
			"\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x79\x22\x3A\x20\x32\x30\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20"
			"\x20\x20\x20\x20\x20\x20\x20\x20\x22\x77\x69\x64\x74\x68\x22\x3A\x20\x31\x30\x30\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20"
			"\x20\x20\x20\x20\x20\x20\x22\x68\x65\x69\x67\x68\x74\x22\x3A\x20\x32\x38\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20"
			"\x20\x7D\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x7D\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x65"
			"\x76\x65\x6E\x74\x73\x22\x3A\x20\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x4F\x6E\x43\x6C\x69\x63\x6B"
			"\x22\x3A\x20\x22\x4F\x6E\x41\x70\x70\x6C\x79\x22\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x7D\x0A\x20\x20\x20\x20\x20"
			"\x20\x20\x20\x20\x20\x7D\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x5D\x0A\x20\x20\x20\x20\x20\x20\x7D\x2C\x0A\x20\x20\x20\x20\x20\x20"
			"\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22\x63\x6C\x61\x73\x73\x22\x3A\x20\x22\x54\x4C\x61\x62\x65\x6C\x22\x2C\x0A\x20\x20\x20"
			"\x20\x20\x20\x20\x20\x22\x6E\x61\x6D\x65\x22\x3A\x20\x22\x53\x74\x61\x74\x75\x73\x22\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22";
		inline constexpr char Chunk_1[] =
			"\x70\x61\x72\x65\x6E\x74\x22\x3A\x20\x22\x4D\x61\x69\x6E\x46\x6F\x72\x6D\x22\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x22\x70\x72"
			"\x6F\x70\x65\x72\x74\x69\x65\x73\x22\x3A\x20\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x43\x61\x70\x74\x69\x6F\x6E\x22"
			"\x3A\x20\x22\x52\x65\x61\x64\x79\x22\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x47\x65\x6F\x6D\x65\x74\x72\x79\x22\x3A"
			"\x20\x7B\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x78\x22\x3A\x20\x31\x32\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20"
			"\x20\x20\x20\x20\x22\x79\x22\x3A\x20\x31\x34\x30\x2C\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x22\x77\x69\x64\x74\x68"
			"\x22\x3A\x20\x33\x30\x30\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x20\x20\x7D\x0A\x20\x20\x20\x20\x20\x20\x20\x20\x7D\x0A\x20\x20\x20"
			"\x20\x20\x20\x7D\x0A\x20\x20\x20\x20\x5D\x0A\x20\x20\x7D\x2C\x0A\x20\x20\x22\x7A\x4F\x72\x64\x65\x72\x22\x3A\x20\x7B\x0A\x20\x20"
			"\x20\x20\x22\x4D\x61\x69\x6E\x46\x6F\x72\x6D\x22\x3A\x20\x5B\x0A\x20\x20\x20\x20\x20\x20\x22\x53\x74\x61\x74\x75\x73\x22\x2C\x0A"
			"\x20\x20\x20\x20\x20\x20\x22\x54\x6F\x6F\x6C\x73\x50\x61\x6E\x65\x6C\x2E\x41\x70\x70\x6C\x79\x42\x75\x74\x74\x6F\x6E\x22\x2C\x0A"
			"\x20\x20\x20\x20\x20\x20\x22\x54\x6F\x6F\x6C\x73\x50\x61\x6E\x65\x6C\x22\x0A\x20\x20\x20\x20\x5D\x0A\x20\x20\x7D\x0A\x7D\x0A";

		inline void Append_0(std::string& Bytes)
		{
			Bytes.append(Chunk_0, 1024);
			Bytes.append(Chunk_1, 319);
		}

		inline std::string DocumentBytes()
		{
			std::string Bytes;
			Bytes.reserve(1343);
			Append_0(Bytes);
			return Bytes;
		}
	}

	inline std::shared_ptr<const Dcl::TFormComponentSet> MakeComponentSet()
	{
		const std::array Entries{
			Dcl::MakeFormComponentRegistration<Dcl::TLabel>("Dcl::TLabel", "dcl/forms.hpp"),
			Dcl::MakeFormComponentRegistration<Dcl::TPanel>("Dcl::TPanel", "dcl/forms.hpp"),
			Dcl::MakeFormComponentRegistration<Dcl::TButton>("Dcl::TButton", "dcl/forms.hpp"),
			Dcl::MakeFormComponentRegistration<Dcl::TForm>("Dcl::TForm", "dcl/forms.hpp"),
		};
		return std::make_shared<const Dcl::TFormComponentSet>(Dcl::TExactFormComponents{}, Entries);
	}

	namespace Detail
	{
		inline constexpr Dcl::TCompiledFormNode Nodes[]
			{
				{"00000000000000000000000000000001", "MainForm", -1, -1, -1, -1, -1, -1, -1},
				{"00000000000000000000000000000002", "ToolsPanel", 0, 0, 2, 0, -1, -1, -1},
				{"00000000000000000000000000000003", "ApplyButton", 1, 0, 1, 1, -1, -1, -1},
				{"00000000000000000000000000000004", "Status", 0, 0, 0, 2, -1, -1, -1},
			};
		inline constexpr Dcl::TCompiledFormProperty Properties[]
			{
			{0, "Caption", Dcl::TCompiledLiteralKind::Wide, {.Wide = L"DCL example"}, 11},
			{0, "Geometry", Dcl::TCompiledLiteralKind::Constructed, {.Number = 0}, 0},
			{1, "Geometry", Dcl::TCompiledLiteralKind::Constructed, {.Number = 1}, 0},
			{2, "Caption", Dcl::TCompiledLiteralKind::Wide, {.Wide = L"Apply \x2713" L" \xD83D" L"\xDE00" L""}, 10},
			{2, "Geometry", Dcl::TCompiledLiteralKind::Constructed, {.Number = 2}, 0},
			{3, "Caption", Dcl::TCompiledLiteralKind::Wide, {.Wide = L"Ready"}, 5},
			{3, "Geometry", Dcl::TCompiledLiteralKind::Constructed, {.Number = 3}, 0},
			};
		inline constexpr std::span<const Dcl::TCompiledFormReference> References{};
		inline constexpr Dcl::TCompiledFormEvent Events[]
			{
				{2, "OnClick", "OnApply", 0},
			};
		inline constexpr std::span<const Dcl::TCompiledFormFrame> Frames{};
		inline constexpr Dcl::TCompiledFormDefinition Definition{ Nodes, Properties, References, Events, Frames, nullptr };
#ifdef NDEBUG
#pragma optimize("s", on)
#endif
		class TBuilder final : public Dcl::TCompiledFormBuilder
		{
			__declspec(noinline) static void Inspect0Part1(Dcl::TCompiledFormInspection& V, Dcl::TForm& Item)
			{
				V.Event("OnGetSiteInfo", Item.GetOnGetSiteInfo());
				V.Event("OnDockOver", Item.GetOnDockOver());
				V.Event("OnDockDrop", Item.GetOnDockDrop());
				V.Event("OnUnDock", Item.GetOnUnDock());
			}

			__declspec(noinline) static void Inspect0Part2(Dcl::TCompiledFormInspection& V, Dcl::TForm& Item)
			{
				V.Event("OnMouseWheel", Item.GetOnMouseWheel());
				V.Event("OnContextPopup", Item.GetOnContextPopup());
				V.Event("OnDpiChanged", Item.GetOnDpiChanged());
				V.Event("OnResize", Item.GetOnResize());
				V.Event("OnGesture", Item.GetOnGesture());
				V.Event("OnStartDrag", Item.GetOnStartDrag());
				V.Event("OnDragEnter", Item.GetOnDragEnter());
				V.Event("OnDragLeave", Item.GetOnDragLeave());
				V.Event("OnDragOver", Item.GetOnDragOver());
				V.Event("OnDragDrop", Item.GetOnDragDrop());
				V.Event("OnEndDrag", Item.GetOnEndDrag());
				V.Event("OnStartDock", Item.GetOnStartDock());
				V.Event("OnEndDock", Item.GetOnEndDock());
			}

			__declspec(noinline) static void Inspect0Part3(Dcl::TCompiledFormInspection& V, Dcl::TForm& Item)
			{
				V.Property("Padding", Item.GetPadding(), Dcl::TInsets{ 0, 0, 0, 0 });
				V.Property("Margins", Item.GetMargins(), Dcl::TInsets{ 3, 3, 3, 3 });
				V.Number("AllowDrop", Dcl::TCompiledFormInspection::Integer(Item.GetAllowDrop()), false);
				V.Number("AlignWithMargins", Dcl::TCompiledFormInspection::Integer(Item.GetAlignWithMargins()), false);
				V.Text("Caption", Item.GetLocalCaption(), L"");
			}

			__declspec(noinline) static void Inspect0Part4(Dcl::TCompiledFormInspection& V, Dcl::TForm& Item)
			{
				V.Number("Visible", Dcl::TCompiledFormInspection::Integer(Item.GetVisible()), true);
				V.Number("Enabled", Dcl::TCompiledFormInspection::Integer(Item.GetLocalEnabled()), true);
				V.Property("AccessibleName", Item.GetAccessibleName(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleDescription", Item.GetAccessibleDescription(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleRole", Item.GetAccessibleRole(), Dcl::TAccessibleRole{ 0 });
				V.Number("AccessibleView", Dcl::TCompiledFormInspection::Integer(Item.GetAccessibleView()), 0);
				V.Number("DragMode", Dcl::TCompiledFormInspection::Integer(Item.GetDragMode()), 0);
				V.Number("DragKind", Dcl::TCompiledFormInspection::Integer(Item.GetDragKind()), 0);
				V.Number("UndockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetUndockWidth()), 0);
				V.Number("UndockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetUndockHeight()), 0);
				V.Number("LRDockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetLRDockWidth()), 0);
				V.Number("TBDockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetTBDockHeight()), 0);
				V.Number("Anchors", Dcl::TCompiledFormInspection::Integer(Item.GetAnchors()), 3);
				V.Number("Cursor", Dcl::TCompiledFormInspection::Integer(Item.GetCursor()), 0);
				V.Number("MaxWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMaxWidth()), 0);
				V.Number("MaxHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMaxHeight()), 0);
				V.Text("Hint", Item.GetLocalHint(), L"");
				V.Number("ShowHint", Dcl::TCompiledFormInspection::Integer(Dcl::TCompiledFormReads::ShowHint(Item)), false);
				V.Number("ParentShowHint", Dcl::TCompiledFormInspection::Integer(Item.GetParentShowHint()), true);
				V.Number("InteractiveGestures", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestures()), 16);
				V.Number("InteractiveGestureOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestureOptions()), 16);
				V.Number("TabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetLocalTabletOptions()), 1);
				V.Number("ParentTabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetParentTabletOptions()), true);
			}

			__declspec(noinline) static void Inspect0Part5(Dcl::TCompiledFormInspection& V, Dcl::TForm& Item)
			{
				V.Number("TabOrder", Dcl::TCompiledFormInspection::Integer(Item.GetTabOrder()), -1);
				V.Number("TabStop", Dcl::TCompiledFormInspection::Integer(Item.GetTabStop()), false);
				V.Number("DockSite", Dcl::TCompiledFormInspection::Integer(Item.GetDockSite()), false);
				V.Number("UseDockManager", Dcl::TCompiledFormInspection::Integer(Item.GetUseDockManager()), false);
			}

			__declspec(noinline) static void Inspect0Part6(Dcl::TCompiledFormInspection& V, Dcl::TForm& Item)
			{
				V.Number("AutoScroll", Dcl::TCompiledFormInspection::Integer(Item.GetAutoScroll()), false);
				V.Property("HorzScrollBar", Item.GetHorzScrollBar(), Dcl::TControlScrollBarValue{ 8, 0, 0, true, true });
				V.Property("VertScrollBar", Item.GetVertScrollBar(), Dcl::TControlScrollBarValue{ 8, 0, 0, true, true });
			}

			static void Inspect0(Dcl::TCompiledFormInspection& V, Dcl::TForm& Item)
			{
				V.Event("OnBeforeDpiChange", Item.GetOnBeforeDpiChange());
				V.Event("OnShow", Item.GetOnShow());
				V.Event("OnShown", Item.GetOnShown());
				V.Event("OnHide", Item.GetOnHide());
				V.Event("OnActivate", Item.GetOnActivate());
				V.Event("OnDeactivate", Item.GetOnDeactivate());
				V.Event("OnClose", Item.GetOnClose());
				V.Event("OnCloseQuery", Item.GetOnCloseQuery());
				V.Event("OnMenuStart", Item.GetOnMenuStart());
				V.Event("OnMenuComplete", Item.GetOnMenuComplete());
				V.Event("OnClick", Item.GetOnClick());
				V.Event("OnDblClick", Item.GetOnDblClick());
				V.Event("OnMouseDown", Item.GetOnMouseDown());
				V.Event("OnMouseUp", Item.GetOnMouseUp());
				V.Event("OnMouseMove", Item.GetOnMouseMove());
				V.Event("OnMouseEnter", Item.GetOnMouseEnter());
				V.Event("OnMouseLeave", Item.GetOnMouseLeave());
				V.Event("OnKeyDown", Item.GetOnKeyDown());
				V.Event("OnKeyUp", Item.GetOnKeyUp());
				V.Event("OnKeyPress", Item.GetOnKeyPress());
				Inspect0Part1(V, Item);
				Inspect0Part2(V, Item);
				if (V.GetPhase() == Dcl::TCompiledFormInspection::TPhase::Bind)
					return;
				V.Reference("ContextMenu", Item.GetContextMenu().GetIdentity());
				V.Reference("GestureManager", Item.GetTouch().GetGestureManager().GetIdentity());
				V.Reference("WindowMenu", Item.GetWindowMenu().GetIdentity());
				V.Reference("ActiveControl", Item.GetConfiguredActiveControl().GetIdentity());
				V.Reference("DefaultButton", Item.GetDefaultButton().GetIdentity());
				V.Reference("CancelButton", Item.GetCancelButton().GetIdentity());
				V.Reference("ActionList", Item.GetActionList().GetIdentity());
				V.Reference("MainMenu", Item.GetMainMenu().GetIdentity());
				if (V.GetPhase() != Dcl::TCompiledFormInspection::TPhase::Verify)
					return;
				Inspect0Part3(V, Item);
				V.Property("Geometry", Item.GetGeometry(), Dcl::TControlGeometry{ Dcl::TFormGeometry{ Dcl::TPixelPoint{ 100, 100 }, Dcl::TLogicalSize{ 640, 480 } } });
				V.Property("Font", Item.GetFont(), Dcl::TFontValue{ Dcl::TSystemMessageFont{} });
				Inspect0Part4(V, Item);
				Inspect0Part5(V, Item);
				Inspect0Part6(V, Item);
				V.Property("BackgroundColor", Dcl::TCompiledFormReads::BackgroundColor(Item), Dcl::TColorValue{ Dcl::TSystemColor{ 2 } });
				V.Property("TextColor", Dcl::TCompiledFormReads::TextColor(Item), Dcl::TColorValue{ Dcl::TSystemColor{ 3 } });
				V.Number("FormStyle", Dcl::TCompiledFormInspection::Integer(Item.GetFormStyle()), 0);
				V.Number("BorderIcons", Dcl::TCompiledFormInspection::Integer(Item.GetBorderIcons()), 7);
				V.Number("WindowState", Dcl::TCompiledFormInspection::Integer(Item.GetWindowState()), 0);
				V.Number("TileMode", Dcl::TCompiledFormInspection::Integer(Item.GetTileMode()), 0);
				V.Number("ShowInTaskbar", Dcl::TCompiledFormInspection::Integer(Item.GetShowInTaskbar()), true);
				V.Number("AlphaBlend", Dcl::TCompiledFormInspection::Integer(Item.GetAlphaBlend()), false);
				V.Number("AlphaBlendValue", Dcl::TCompiledFormInspection::Integer(Item.GetAlphaBlendValue()), 255);
				V.Number("TransparentColor", Dcl::TCompiledFormInspection::Integer(Item.GetTransparentColor()), false);
				V.Property("TransparentColorValue", Item.GetTransparentColorValue(), Dcl::TColorValue{ Dcl::TSystemColor{ 2 } });
				V.Number("ShowTitleBar", Dcl::TCompiledFormInspection::Integer(Item.GetShowTitleBar()), true);
				V.Number("KeyPreview", Dcl::TCompiledFormInspection::Integer(Item.GetKeyPreview()), false);
				V.Property("Icon", Item.GetIcon(), Dcl::TImageCollection{});
				V.Number("BorderStyle", Dcl::TCompiledFormInspection::Integer(Item.GetBorderStyle()), 0);
				V.Number("Placement", Dcl::TCompiledFormInspection::Integer(Item.GetPlacement()), 0);
				V.Number("MinWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMinWidth()), 0);
				V.Number("MinHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMinHeight()), 0);
			}

			__declspec(noinline) static void Inspect1Part1(Dcl::TCompiledFormInspection& V, Dcl::TPanel& Item)
			{
				V.Event("OnGetSiteInfo", Item.GetOnGetSiteInfo());
				V.Event("OnDockOver", Item.GetOnDockOver());
				V.Event("OnDockDrop", Item.GetOnDockDrop());
				V.Event("OnUnDock", Item.GetOnUnDock());
			}

			__declspec(noinline) static void Inspect1Part2(Dcl::TCompiledFormInspection& V, Dcl::TPanel& Item)
			{
				V.Event("OnMouseWheel", Item.GetOnMouseWheel());
				V.Event("OnContextPopup", Item.GetOnContextPopup());
				V.Event("OnDpiChanged", Item.GetOnDpiChanged());
				V.Event("OnResize", Item.GetOnResize());
				V.Event("OnGesture", Item.GetOnGesture());
				V.Event("OnStartDrag", Item.GetOnStartDrag());
				V.Event("OnDragEnter", Item.GetOnDragEnter());
				V.Event("OnDragLeave", Item.GetOnDragLeave());
				V.Event("OnDragOver", Item.GetOnDragOver());
				V.Event("OnDragDrop", Item.GetOnDragDrop());
				V.Event("OnEndDrag", Item.GetOnEndDrag());
				V.Event("OnStartDock", Item.GetOnStartDock());
				V.Event("OnEndDock", Item.GetOnEndDock());
			}

			__declspec(noinline) static void Inspect1Part3(Dcl::TCompiledFormInspection& V, Dcl::TPanel& Item)
			{
				V.Property("Padding", Item.GetPadding(), Dcl::TInsets{ 0, 0, 0, 0 });
				V.Property("Margins", Item.GetMargins(), Dcl::TInsets{ 3, 3, 3, 3 });
				V.Number("AllowDrop", Dcl::TCompiledFormInspection::Integer(Item.GetAllowDrop()), false);
				V.Number("AlignWithMargins", Dcl::TCompiledFormInspection::Integer(Item.GetAlignWithMargins()), false);
				V.Text("Caption", Item.GetLocalCaption(), L"");
			}

			__declspec(noinline) static void Inspect1Part4(Dcl::TCompiledFormInspection& V, Dcl::TPanel& Item)
			{
				V.Property("Font", Item.GetFont(), Dcl::TFontValue{ Dcl::TParentFont{} });
				V.Number("Visible", Dcl::TCompiledFormInspection::Integer(Item.GetVisible()), true);
				V.Number("Enabled", Dcl::TCompiledFormInspection::Integer(Item.GetLocalEnabled()), true);
				V.Property("AccessibleName", Item.GetAccessibleName(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleDescription", Item.GetAccessibleDescription(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleRole", Item.GetAccessibleRole(), Dcl::TAccessibleRole{ 0 });
				V.Number("AccessibleView", Dcl::TCompiledFormInspection::Integer(Item.GetAccessibleView()), 0);
				V.Number("DragMode", Dcl::TCompiledFormInspection::Integer(Item.GetDragMode()), 0);
				V.Number("DragKind", Dcl::TCompiledFormInspection::Integer(Item.GetDragKind()), 0);
				V.Number("UndockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetUndockWidth()), 0);
				V.Number("UndockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetUndockHeight()), 0);
				V.Number("LRDockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetLRDockWidth()), 0);
				V.Number("TBDockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetTBDockHeight()), 0);
				V.Number("Anchors", Dcl::TCompiledFormInspection::Integer(Item.GetAnchors()), 3);
				V.Number("Cursor", Dcl::TCompiledFormInspection::Integer(Item.GetCursor()), 0);
				V.Number("MaxWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMaxWidth()), 0);
				V.Number("MaxHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMaxHeight()), 0);
				V.Text("Hint", Item.GetLocalHint(), L"");
				V.Number("ShowHint", Dcl::TCompiledFormInspection::Integer(Dcl::TCompiledFormReads::ShowHint(Item)), false);
				V.Number("ParentShowHint", Dcl::TCompiledFormInspection::Integer(Item.GetParentShowHint()), true);
				V.Number("InteractiveGestures", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestures()), 16);
				V.Number("InteractiveGestureOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestureOptions()), 16);
				V.Number("TabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetLocalTabletOptions()), 1);
				V.Number("ParentTabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetParentTabletOptions()), true);
			}

			__declspec(noinline) static void Inspect1Part5(Dcl::TCompiledFormInspection& V, Dcl::TPanel& Item)
			{
				V.Number("TabOrder", Dcl::TCompiledFormInspection::Integer(Item.GetTabOrder()), -1);
				V.Number("TabStop", Dcl::TCompiledFormInspection::Integer(Item.GetTabStop()), false);
				V.Number("DockSite", Dcl::TCompiledFormInspection::Integer(Item.GetDockSite()), false);
				V.Number("UseDockManager", Dcl::TCompiledFormInspection::Integer(Item.GetUseDockManager()), false);
			}

			static void Inspect1(Dcl::TCompiledFormInspection& V, Dcl::TPanel& Item)
			{
				V.Event("OnClick", Item.GetOnClick());
				V.Event("OnDblClick", Item.GetOnDblClick());
				V.Event("OnMouseDown", Item.GetOnMouseDown());
				V.Event("OnMouseUp", Item.GetOnMouseUp());
				V.Event("OnMouseMove", Item.GetOnMouseMove());
				V.Event("OnMouseEnter", Item.GetOnMouseEnter());
				V.Event("OnMouseLeave", Item.GetOnMouseLeave());
				V.Event("OnEnter", Item.GetOnEnter());
				V.Event("OnExit", Item.GetOnExit());
				Inspect1Part1(V, Item);
				Inspect1Part2(V, Item);
				if (V.GetPhase() == Dcl::TCompiledFormInspection::TPhase::Bind)
					return;
				V.Reference("ContextMenu", Item.GetContextMenu().GetIdentity());
				V.Reference("GestureManager", Item.GetTouch().GetGestureManager().GetIdentity());
				if (V.GetPhase() != Dcl::TCompiledFormInspection::TPhase::Verify)
					return;
				Inspect1Part3(V, Item);
				V.Property("Geometry", Item.GetGeometry(), Dcl::TControlGeometry{ Dcl::TChildGeometry{ Dcl::TLogicalPoint{ 0, 0 }, 200, 100 } });
				Inspect1Part4(V, Item);
				Inspect1Part5(V, Item);
				V.Property("BackgroundColor", Dcl::TCompiledFormReads::BackgroundColor(Item), Dcl::TColorValue{ Dcl::TParentColor{} });
				V.Property("TextColor", Dcl::TCompiledFormReads::TextColor(Item), Dcl::TColorValue{ Dcl::TSystemColor{ 3 } });
				V.Number("BevelOuter", Dcl::TCompiledFormInspection::Integer(Item.GetBevelOuter()), 0);
				V.Number("BevelInner", Dcl::TCompiledFormInspection::Integer(Item.GetBevelInner()), 0);
				V.Number("BevelWidth", Dcl::TCompiledFormInspection::Integer(Item.GetBevelWidth()), 1);
				V.Number("FullRepaint", Dcl::TCompiledFormInspection::Integer(Item.GetFullRepaint()), true);
				V.Number("Alignment", Dcl::TCompiledFormInspection::Integer(Item.GetAlignment()), 1);
				V.Number("VerticalAlignment", Dcl::TCompiledFormInspection::Integer(Item.GetVerticalAlignment()), 1);
				V.Number("ShowCaption", Dcl::TCompiledFormInspection::Integer(Item.GetShowCaption()), true);
				V.Number("Align", Dcl::TCompiledFormInspection::Integer(Item.GetAlign()), 0);
				V.Number("LayoutOrder", Dcl::TCompiledFormInspection::Integer(Item.GetLayoutOrder()), 0);
				V.Number("MinWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMinWidth()), 0);
				V.Number("MinHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMinHeight()), 0);
			}

			__declspec(noinline) static void Inspect2Part1(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Event("OnClick", Item.GetOnClick());
				V.Event("OnMouseDown", Item.GetOnMouseDown());
				V.Event("OnMouseUp", Item.GetOnMouseUp());
				V.Event("OnMouseMove", Item.GetOnMouseMove());
				V.Event("OnMouseEnter", Item.GetOnMouseEnter());
				V.Event("OnMouseLeave", Item.GetOnMouseLeave());
				V.Event("OnEnter", Item.GetOnEnter());
				V.Event("OnExit", Item.GetOnExit());
				V.Event("OnKeyDown", Item.GetOnKeyDown());
				V.Event("OnKeyUp", Item.GetOnKeyUp());
				V.Event("OnKeyPress", Item.GetOnKeyPress());
			}

			__declspec(noinline) static void Inspect2Part2(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Event("OnGetSiteInfo", Item.GetOnGetSiteInfo());
				V.Event("OnDockOver", Item.GetOnDockOver());
				V.Event("OnDockDrop", Item.GetOnDockDrop());
				V.Event("OnUnDock", Item.GetOnUnDock());
			}

			__declspec(noinline) static void Inspect2Part3(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Event("OnMouseWheel", Item.GetOnMouseWheel());
				V.Event("OnContextPopup", Item.GetOnContextPopup());
				V.Event("OnDpiChanged", Item.GetOnDpiChanged());
				V.Event("OnResize", Item.GetOnResize());
				V.Event("OnGesture", Item.GetOnGesture());
				V.Event("OnStartDrag", Item.GetOnStartDrag());
				V.Event("OnDragEnter", Item.GetOnDragEnter());
				V.Event("OnDragLeave", Item.GetOnDragLeave());
				V.Event("OnDragOver", Item.GetOnDragOver());
				V.Event("OnDragDrop", Item.GetOnDragDrop());
				V.Event("OnEndDrag", Item.GetOnEndDrag());
				V.Event("OnStartDock", Item.GetOnStartDock());
				V.Event("OnEndDock", Item.GetOnEndDock());
			}

			__declspec(noinline) static void Inspect2Part4(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Property("Padding", Item.GetPadding(), Dcl::TInsets{ 0, 0, 0, 0 });
				V.Property("Margins", Item.GetMargins(), Dcl::TInsets{ 3, 3, 3, 3 });
				V.Number("AllowDrop", Dcl::TCompiledFormInspection::Integer(Item.GetAllowDrop()), false);
				V.Number("AlignWithMargins", Dcl::TCompiledFormInspection::Integer(Item.GetAlignWithMargins()), false);
				V.Text("Caption", Item.GetLocalCaption(), L"");
				V.Property("Geometry", Item.GetGeometry(), Dcl::TControlGeometry{ Dcl::TChildGeometry{ Dcl::TLogicalPoint{ 0, 0 }, 80, 24 } });
				V.Property("Font", Item.GetFont(), Dcl::TFontValue{ Dcl::TParentFont{} });
				V.Number("Visible", Dcl::TCompiledFormInspection::Integer(Item.GetVisible()), true);
				V.Number("Enabled", Dcl::TCompiledFormInspection::Integer(Item.GetLocalEnabled()), true);
				V.Property("AccessibleName", Item.GetAccessibleName(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleDescription", Item.GetAccessibleDescription(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleRole", Item.GetAccessibleRole(), Dcl::TAccessibleRole{ 0 });
				V.Number("AccessibleView", Dcl::TCompiledFormInspection::Integer(Item.GetAccessibleView()), 0);
				V.Number("DragMode", Dcl::TCompiledFormInspection::Integer(Item.GetDragMode()), 0);
				V.Number("DragKind", Dcl::TCompiledFormInspection::Integer(Item.GetDragKind()), 0);
				V.Number("UndockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetUndockWidth()), 0);
				V.Number("UndockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetUndockHeight()), 0);
				V.Number("LRDockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetLRDockWidth()), 0);
				V.Number("TBDockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetTBDockHeight()), 0);
				V.Number("Anchors", Dcl::TCompiledFormInspection::Integer(Item.GetAnchors()), 3);
				V.Number("Cursor", Dcl::TCompiledFormInspection::Integer(Item.GetCursor()), 0);
				V.Number("MaxWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMaxWidth()), 0);
				V.Number("MaxHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMaxHeight()), 0);
				V.Text("Hint", Item.GetLocalHint(), L"");
				V.Number("ShowHint", Dcl::TCompiledFormInspection::Integer(Dcl::TCompiledFormReads::ShowHint(Item)), false);
				V.Number("ParentShowHint", Dcl::TCompiledFormInspection::Integer(Item.GetParentShowHint()), true);
				V.Number("InteractiveGestures", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestures()), 16);
				V.Number("InteractiveGestureOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestureOptions()), 16);
				V.Number("TabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetLocalTabletOptions()), 1);
				V.Number("ParentTabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetParentTabletOptions()), true);
			}

			__declspec(noinline) static void Inspect2Part5(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Number("TabOrder", Dcl::TCompiledFormInspection::Integer(Item.GetTabOrder()), -1);
			}

			__declspec(noinline) static void Inspect2Part6(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Number("TabStop", Dcl::TCompiledFormInspection::Integer(Item.GetTabStop()), true);
			}

			__declspec(noinline) static void Inspect2Part7(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Number("DockSite", Dcl::TCompiledFormInspection::Integer(Item.GetDockSite()), false);
				V.Number("UseDockManager", Dcl::TCompiledFormInspection::Integer(Item.GetUseDockManager()), false);
			}

			__declspec(noinline) static void Inspect2Part8(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Number("WordWrap", Dcl::TCompiledFormInspection::Integer(Item.GetWordWrap()), false);
				V.Number("Align", Dcl::TCompiledFormInspection::Integer(Item.GetAlign()), 0);
				V.Number("LayoutOrder", Dcl::TCompiledFormInspection::Integer(Item.GetLayoutOrder()), 0);
				V.Number("MinWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMinWidth()), 0);
				V.Number("MinHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMinHeight()), 0);
			}

			static void Inspect2(Dcl::TCompiledFormInspection& V, Dcl::TButton& Item)
			{
				V.Event("OnDropDownClick", Item.GetOnDropDownClick());
				Inspect2Part1(V, Item);
				Inspect2Part2(V, Item);
				Inspect2Part3(V, Item);
				if (V.GetPhase() == Dcl::TCompiledFormInspection::TPhase::Bind)
					return;
				V.Reference("ContextMenu", Item.GetContextMenu().GetIdentity());
				V.Reference("GestureManager", Item.GetTouch().GetGestureManager().GetIdentity());
				V.Reference("Action", Item.GetAction().GetIdentity());
				V.Reference("DropDownMenu", Item.GetDropDownMenu().GetIdentity());
				if (V.GetPhase() != Dcl::TCompiledFormInspection::TPhase::Verify)
					return;
				Inspect2Part4(V, Item);
				Inspect2Part5(V, Item);
				Inspect2Part6(V, Item);
				Inspect2Part7(V, Item);
				Inspect2Part8(V, Item);
				V.Text("ModalResult", Dcl::TCompiledFormReads::ModalResult(Item), "None");
				V.Number("Style", Dcl::TCompiledFormInspection::Integer(Item.GetStyle()), 0);
				V.Text("CommandLinkHint", Item.GetCommandLinkHint(), L"");
				V.Number("ElevationRequired", Dcl::TCompiledFormInspection::Integer(Item.GetElevationRequired()), false);
			}

			__declspec(noinline) static void Inspect3Part1(Dcl::TCompiledFormInspection& V, Dcl::TLabel& Item)
			{
				V.Event("OnGetSiteInfo", Item.GetOnGetSiteInfo());
				V.Event("OnDockOver", Item.GetOnDockOver());
				V.Event("OnDockDrop", Item.GetOnDockDrop());
				V.Event("OnUnDock", Item.GetOnUnDock());
			}

			__declspec(noinline) static void Inspect3Part2(Dcl::TCompiledFormInspection& V, Dcl::TLabel& Item)
			{
				V.Event("OnMouseWheel", Item.GetOnMouseWheel());
				V.Event("OnContextPopup", Item.GetOnContextPopup());
				V.Event("OnDpiChanged", Item.GetOnDpiChanged());
				V.Event("OnResize", Item.GetOnResize());
				V.Event("OnGesture", Item.GetOnGesture());
				V.Event("OnStartDrag", Item.GetOnStartDrag());
				V.Event("OnDragEnter", Item.GetOnDragEnter());
				V.Event("OnDragLeave", Item.GetOnDragLeave());
				V.Event("OnDragOver", Item.GetOnDragOver());
				V.Event("OnDragDrop", Item.GetOnDragDrop());
				V.Event("OnEndDrag", Item.GetOnEndDrag());
				V.Event("OnStartDock", Item.GetOnStartDock());
				V.Event("OnEndDock", Item.GetOnEndDock());
			}

			__declspec(noinline) static void Inspect3Part3(Dcl::TCompiledFormInspection& V, Dcl::TLabel& Item)
			{
				V.Property("Padding", Item.GetPadding(), Dcl::TInsets{ 0, 0, 0, 0 });
				V.Property("Margins", Item.GetMargins(), Dcl::TInsets{ 3, 3, 3, 3 });
				V.Number("AllowDrop", Dcl::TCompiledFormInspection::Integer(Item.GetAllowDrop()), false);
				V.Number("AlignWithMargins", Dcl::TCompiledFormInspection::Integer(Item.GetAlignWithMargins()), false);
				V.Text("Caption", Item.GetLocalCaption(), L"");
				V.Property("Geometry", Item.GetGeometry(), Dcl::TControlGeometry{ Dcl::TChildGeometry{ Dcl::TLogicalPoint{ 0, 0 }, 80, 24 } });
				V.Property("Font", Item.GetFont(), Dcl::TFontValue{ Dcl::TParentFont{} });
				V.Number("Visible", Dcl::TCompiledFormInspection::Integer(Item.GetVisible()), true);
				V.Number("Enabled", Dcl::TCompiledFormInspection::Integer(Item.GetLocalEnabled()), true);
				V.Property("AccessibleName", Item.GetAccessibleName(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleDescription", Item.GetAccessibleDescription(), Dcl::TAccessibleText{ Dcl::TAutomaticAccessibleText{} });
				V.Property("AccessibleRole", Item.GetAccessibleRole(), Dcl::TAccessibleRole{ 0 });
				V.Number("AccessibleView", Dcl::TCompiledFormInspection::Integer(Item.GetAccessibleView()), 0);
				V.Number("DragMode", Dcl::TCompiledFormInspection::Integer(Item.GetDragMode()), 0);
				V.Number("DragKind", Dcl::TCompiledFormInspection::Integer(Item.GetDragKind()), 0);
				V.Number("UndockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetUndockWidth()), 0);
				V.Number("UndockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetUndockHeight()), 0);
				V.Number("LRDockWidth", Dcl::TCompiledFormInspection::Integer(Item.GetLRDockWidth()), 0);
				V.Number("TBDockHeight", Dcl::TCompiledFormInspection::Integer(Item.GetTBDockHeight()), 0);
				V.Number("Anchors", Dcl::TCompiledFormInspection::Integer(Item.GetAnchors()), 3);
				V.Number("Cursor", Dcl::TCompiledFormInspection::Integer(Item.GetCursor()), 0);
				V.Number("MaxWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMaxWidth()), 0);
				V.Number("MaxHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMaxHeight()), 0);
				V.Text("Hint", Item.GetLocalHint(), L"");
				V.Number("ShowHint", Dcl::TCompiledFormInspection::Integer(Dcl::TCompiledFormReads::ShowHint(Item)), false);
				V.Number("ParentShowHint", Dcl::TCompiledFormInspection::Integer(Item.GetParentShowHint()), true);
				V.Number("InteractiveGestures", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestures()), 16);
				V.Number("InteractiveGestureOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetInteractiveGestureOptions()), 16);
				V.Number("TabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetLocalTabletOptions()), 1);
				V.Number("ParentTabletOptions", Dcl::TCompiledFormInspection::Integer(Item.GetTouch().GetParentTabletOptions()), true);
			}

			__declspec(noinline) static void Inspect3Part4(Dcl::TCompiledFormInspection& V, Dcl::TLabel& Item)
			{
				V.Number("TabOrder", Dcl::TCompiledFormInspection::Integer(Item.GetTabOrder()), -1);
				V.Number("TabStop", Dcl::TCompiledFormInspection::Integer(Item.GetTabStop()), false);
				V.Number("DockSite", Dcl::TCompiledFormInspection::Integer(Item.GetDockSite()), false);
				V.Number("UseDockManager", Dcl::TCompiledFormInspection::Integer(Item.GetUseDockManager()), false);
			}

			static void Inspect3(Dcl::TCompiledFormInspection& V, Dcl::TLabel& Item)
			{
				V.Event("OnClick", Item.GetOnClick());
				V.Event("OnDblClick", Item.GetOnDblClick());
				V.Event("OnMouseDown", Item.GetOnMouseDown());
				V.Event("OnMouseUp", Item.GetOnMouseUp());
				V.Event("OnMouseMove", Item.GetOnMouseMove());
				V.Event("OnMouseEnter", Item.GetOnMouseEnter());
				V.Event("OnMouseLeave", Item.GetOnMouseLeave());
				Inspect3Part1(V, Item);
				Inspect3Part2(V, Item);
				if (V.GetPhase() == Dcl::TCompiledFormInspection::TPhase::Bind)
					return;
				V.Reference("ContextMenu", Item.GetContextMenu().GetIdentity());
				V.Reference("GestureManager", Item.GetTouch().GetGestureManager().GetIdentity());
				V.Reference("FocusControl", Item.GetFocusControl().GetIdentity());
				if (V.GetPhase() != Dcl::TCompiledFormInspection::TPhase::Verify)
					return;
				Inspect3Part3(V, Item);
				Inspect3Part4(V, Item);
				V.Property("BackgroundColor", Dcl::TCompiledFormReads::BackgroundColor(Item), Dcl::TColorValue{ Dcl::TParentColor{} });
				V.Property("TextColor", Dcl::TCompiledFormReads::TextColor(Item), Dcl::TColorValue{ Dcl::TSystemColor{ 3 } });
				V.Number("Alignment", Dcl::TCompiledFormInspection::Integer(Item.GetAlignment()), 0);
				V.Number("Layout", Dcl::TCompiledFormInspection::Integer(Item.GetLayout()), 0);
				V.Number("EllipsisPosition", Dcl::TCompiledFormInspection::Integer(Item.GetEllipsisPosition()), 0);
				V.Number("ShowAccelChar", Dcl::TCompiledFormInspection::Integer(Item.GetShowAccelChar()), true);
				V.Number("WordWrap", Dcl::TCompiledFormInspection::Integer(Item.GetWordWrap()), false);
				V.Number("AutoSize", Dcl::TCompiledFormInspection::Integer(Item.GetAutoSize()), false);
				V.Number("BorderStyle", Dcl::TCompiledFormInspection::Integer(Item.GetBorderStyle()), 0);
				V.Number("Align", Dcl::TCompiledFormInspection::Integer(Item.GetAlign()), 0);
				V.Number("LayoutOrder", Dcl::TCompiledFormInspection::Integer(Item.GetLayoutOrder()), 0);
				V.Number("MinWidth", Dcl::TCompiledFormInspection::Integer(Item.GetMinWidth()), 0);
				V.Number("MinHeight", Dcl::TCompiledFormInspection::Integer(Item.GetMinHeight()), 0);
			}

		public:
			void Inspect(Dcl::TCompiledFormInspection& V, int Node, Dcl::TComponent& Object) const override
			{
				switch (Node)
				{
					case 0:
						return Inspect0(V, Dcl::Detail::TComponentAccess::Require<Dcl::TForm>(Object));
					case 1:
						return Inspect1(V, Dcl::Detail::TComponentAccess::Require<Dcl::TPanel>(Object));
					case 2:
						return Inspect2(V, Dcl::Detail::TComponentAccess::Require<Dcl::TButton>(Object));
					case 3:
						return Inspect3(V, Dcl::Detail::TComponentAccess::Require<Dcl::TLabel>(Object));
				}
			}

			void Build(Dcl::TCompiledFormConstruction& C) const override
			{
				const auto& Value1 = C.Keep(0, Dcl::TControlGeometry{ Dcl::TFormGeometry{ Dcl::TPixelPoint{ 100, 100 }, Dcl::TLogicalSize{ 480, 300 } } });
				const auto& Value2 = C.Keep(1, Dcl::TControlGeometry{ Dcl::TChildGeometry{ Dcl::TLogicalPoint{ 12, 12 }, 180, 100 } });
				const auto& Value4 = C.Keep(2, Dcl::TControlGeometry{ Dcl::TChildGeometry{ Dcl::TLogicalPoint{ 220, 20 }, 100, 28 } });
				const auto& Value6 = C.Keep(3, Dcl::TControlGeometry{ Dcl::TChildGeometry{ Dcl::TLogicalPoint{ 12, 140 }, 300, 24 } });
				[[maybe_unused]] auto& Node0 = C.CreateRoot<Dcl::TForm>();
				[[maybe_unused]] auto& Node1 = C.Create<Dcl::TPanel>();
				C.Adopt(1);
				[[maybe_unused]] auto& Node2 = C.Create<Dcl::TButton>();
				C.Adopt(2);
				[[maybe_unused]] auto& Node3 = C.Create<Dcl::TLabel>();
				C.Adopt(3);
				Node0.SetCaption(std::wstring(Properties[0].Wide, Properties[0].Length));
				Dcl::TCompiledFormWrites::Geometry(Node0, Value1);
				Dcl::TCompiledFormWrites::Geometry(Node1, Value2);
				Node2.SetCaption(std::wstring(Properties[3].Wide, Properties[3].Length));
				Dcl::TCompiledFormWrites::Geometry(Node2, Value4);
				Node3.SetCaption(std::wstring(Properties[5].Wide, Properties[5].Length));
				Dcl::TCompiledFormWrites::Geometry(Node3, Value6);
				C.AttachParents();
			}
		};
	}
	inline Dcl::TLoadedForm Load(Dcl::TUiContext& Ui, const Dcl::TCompiledFormLoadOptions& Options = {})
	{
		return Detail::TBuilder{}.Load(Ui, Detail::Definition, Options);
	}
#ifdef NDEBUG
#pragma optimize("", on)
#endif
	inline Dcl::TEmbeddedForm GetSource()
	{
		return { Detail::DocumentBytes(), {} };
	}

	struct Fields
	{
		Dcl::TComponentRef<Dcl::TLabel> Field_Status;
		Dcl::TComponentRef<Dcl::TPanel> Field_ToolsPanel;
	};

	template<class T>
	void Register(T&, Dcl::THandlerTable<T>& Table)
	{
		(void)Table;
		static_assert(
			requires { requires Dcl::TEventMember<T, &T::Handle_OnApply>; },
			"Handle_OnApply must be accessible, unambiguous and match the exact event member signature");
		Table.template Register<&T::Handle_OnApply>("OnApply");
	}

	template<class T>
	void BindFields(T& Root, const Dcl::TFormLookup&)
	{
		static_assert(std::same_as<decltype(Root.FormFields), Fields>, "FormFields must be the generated Fields type");
		Fields Candidate;
		Candidate.Field_Status = Dcl::GetFormComponent<Dcl::TLabel>(Root, "Status");
		Candidate.Field_ToolsPanel = Dcl::GetFormComponent<Dcl::TPanel>(Root, "ToolsPanel");
		Root.FormFields = Candidate;
	}

	template<class T>
	auto MakeAdapter()
	{
		return Dcl::TTypedFormRuntimeAdapter<T>(&Register<T>, &BindFields<T>);
	}
}
