#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_date_time_picker.hpp>
#include <dcl/windows_month_calendar.hpp>
#include <optional>
#include <dcl/windows_async_process.hpp>
#include <dcl/windows_tray_icon.hpp>
#include <dcl/windows_balloon_hint.hpp>
#include <dcl/windows_idle_timer.hpp>
#include <dcl/windows_application_properties.hpp>
#include <dcl/windows_popup_notifier.hpp>
#include <dcl/windows_scrolling.hpp>
#include <dcl/windows_timer.hpp>
#include <dcl/windows_ranges.hpp>
#include <dcl/windows_graphics.hpp>
#include "ComponentWorkbench.hpp"
#include "Catalog.hpp"
#include "event_sources.hpp"
#include "legacy_event_symbols.hpp"
#include <dcl/package_abi.h>
#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <vector>
#include <stdexcept>
#include <system_error>
#include <commctrl.h>
#include "verification_host.hpp"
#include "client_fit.hpp"

namespace
{
	using namespace Dcl;
	static_assert(DCL_PACKAGE_ABI_REVISION == 188u);
	unsigned Checks = 0;

	void Require(bool Value, const char* Why)
	{
		++Checks;
		if (!Value)
			throw std::runtime_error(Why);
	}

	void PrintException(std::exception_ptr Error)
	{
		if (!Error)
			return;
		try
		{
			std::rethrow_exception(Error);
		}
		catch (const TFormCaptureError& E)
		{
			const auto& D = E.GetDiagnostic();
			std::fprintf(stderr, "WORKBENCH_EXCEPTION capture_code=%d phase=%d path=%s id=%s\n", static_cast<int>(D.Code), static_cast<int>(D.Phase),
				D.Path.c_str(), D.ComponentId.c_str());
		}
		catch (const std::exception& E)
		{
			std::fprintf(stderr, "WORKBENCH_EXCEPTION type=%s what=[%s]\n", typeid(E).name(), E.what());
		}
		catch (...)
		{
			std::fputs("WORKBENCH_EXCEPTION nonstandard=1\n", stderr);
		}
	}

	class TWorkbenchForm final : public TForm
	{
	public:
		explicit TWorkbenchForm(TConstructionKey Key)
			: TForm(Key)
		{
		}

		DclForm_ComponentWorkbench::Fields FormFields;

		struct TReceipt
		{
			unsigned Count = 0;
			TComponentId Sender = 0;
		};

		std::map<std::string, TReceipt> Receipts;

		struct TEventReceipt
		{
			std::string Symbol;
			TComponentId Sender;
			TCheckBoxState CheckState;
			bool First, Second;
			LRESULT FirstNative, SecondNative;
			std::optional<std::size_t> GroupIndex;
		};

		std::vector<TEventReceipt> Trace;

		struct TInputReceipt
		{
			std::string Symbol;
			TComponentId Sender;
			std::optional<TMouseButton> Button;
			TShiftState Shift = TShiftState::None;
			TPixelPoint Position{};
		};

		std::vector<TInputReceipt> InputTrace;
		TMouseButton LastMouse = TMouseButton::Left;
		TPixelPoint LastMousePoint{};
		std::uint16_t LastKey = 0;
		wchar_t LastCharacter = 0;
		int LastItemIndex = -1;
		bool Interactive = false;
		bool VetoSpin = false;
		std::vector<std::string> RangeTrace;
		TUpDownDirection LastDirection = TUpDownDirection::None;
		TScrollCode LastScroll = TScrollCode::EndScroll;
		TPageScrollDirection LastPageScroll = TPageScrollDirection::Backward;

		void Record(std::string_view Symbol, TComponent& Sender)
		{
			if (Symbol == "SpinBuddy_OnEditChange")
				RangeTrace.emplace_back("buddy");
			auto& R = Receipts[std::string(Symbol)];
			++R.Count;
			R.Sender = Sender.GetIdentity();
			auto& First = *FormFields.Field_PrimaryRadio.Get();
			auto& Second = *FormFields.Field_SecondaryRadio.Get();
			if (std::ranges::find(WorkbenchLegacySymbols, Symbol) != WorkbenchLegacySymbols.end())
				Trace.push_back({ std::string(Symbol), Sender.GetIdentity(), FormFields.Field_TriState.Get()->GetState(), First.GetChecked(),
					Second.GetChecked(), SendMessageW(First.GetHandle(), BM_GETCHECK, 0, 0), SendMessageW(Second.GetHandle(), BM_GETCHECK, 0, 0),
					FormFields.Field_RadioModes.Get()->GetItemIndex() });
			else
				InputTrace.push_back({ std::string(Symbol), Sender.GetIdentity() });
			if (Interactive && Symbol == "Run_OnExecute")
			{
				auto& Meter = *FormFields.Field_Meter.Get();
				Meter.SetLevel(std::min<std::int64_t>(100, Meter.GetLevel() + 5));
				FormFields.Field_BoundInspector.Get()->RefreshView();
			}
		}

		const void* ExpectedApplicationArgument = nullptr;

		unsigned Calls(std::string_view Symbol) const
		{
			const auto I = Receipts.find(std::string(Symbol));
			return I == Receipts.end() ? 0 : I->second.Count;
		}

#define WORKBENCH_HANDLER(Symbol, Role, Event)                                                                                                       \
	void Handle_##Symbol(TComponent& Sender)                                                                                                         \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated callback sender differs");                                                  \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_CHANGING_HANDLER(Symbol, Role, Event)                                                                                              \
	void Handle_##Symbol(TComponent& Sender, TUpDownChangingArgs& Args)                                                                              \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated changing sender differs");                                                  \
		Record(#Symbol, Sender);                                                                                                                     \
		RangeTrace.emplace_back("changing");                                                                                                         \
		LastDirection = Args.Direction;                                                                                                              \
		Args.Allow = !VetoSpin;                                                                                                                      \
	}
#define WORKBENCH_DIRECTION_HANDLER(Symbol, Role, Event)                                                                                             \
	void Handle_##Symbol(TComponent& Sender, TUpDownDirection Direction)                                                                             \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated direction sender differs");                                                 \
		Record(#Symbol, Sender);                                                                                                                     \
		RangeTrace.emplace_back("click");                                                                                                            \
		LastDirection = Direction;                                                                                                                   \
	}
#define WORKBENCH_MOUSE_HANDLER(Symbol, Role, Event)                                                                                                 \
	void Handle_##Symbol(TComponent& Sender, const TMouseEventArgs& Args)                                                                            \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated mouse sender differs");                                                     \
		Record(#Symbol, Sender);                                                                                                                     \
		LastMouse = Args.Button;                                                                                                                     \
		LastMousePoint = Args.ClientPosition;                                                                                                        \
		InputTrace.back().Button = Args.Button;                                                                                                      \
		InputTrace.back().Shift = Args.Shift;                                                                                                        \
		InputTrace.back().Position = Args.ClientPosition;                                                                                            \
	}
#define WORKBENCH_MOVE_HANDLER(Symbol, Role, Event)                                                                                                  \
	void Handle_##Symbol(TComponent& Sender, const TMouseMoveArgs& Args)                                                                             \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated move sender differs");                                                      \
		Record(#Symbol, Sender);                                                                                                                     \
		LastMousePoint = Args.ClientPosition;                                                                                                        \
		InputTrace.back().Shift = Args.Shift;                                                                                                        \
		InputTrace.back().Position = Args.ClientPosition;                                                                                            \
	}
#define WORKBENCH_KEY_HANDLER(Symbol, Role, Event)                                                                                                   \
	void Handle_##Symbol(TComponent& Sender, TKeyEventArgs& Args)                                                                                    \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated key sender differs");                                                       \
		Record(#Symbol, Sender);                                                                                                                     \
		LastKey = Args.Key;                                                                                                                          \
		InputTrace.back().Shift = Args.Shift;                                                                                                        \
	}
#define WORKBENCH_PAINT_HANDLER(Symbol, Role, Event)                                                                                                 \
	void Handle_##Symbol(TComponent& Sender, TPaintEventArgs& Args)                                                                                  \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated paint sender differs");                                                     \
		Record(#Symbol, Sender);                                                                                                                     \
		Args.Canvas.Rectangle(Args.Canvas.GetBounds(), TPenValue{}, TBrushValue{ TParentColor{}, TBrushStyle::Solid });                              \
	}
#define WORKBENCH_CHARACTER_HANDLER(Symbol, Role, Event)                                                                                             \
	void Handle_##Symbol(TComponent& Sender, TKeyPressArgs& Args)                                                                                    \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated character sender differs");                                                 \
		Record(#Symbol, Sender);                                                                                                                     \
		LastCharacter = Args.Character;                                                                                                              \
	}
#define WORKBENCH_SCROLL_HANDLER(Symbol, Role, Event)                                                                                                \
	void Handle_##Symbol(TComponent& Sender, TScrollBarScrollArgs& Args)                                                                             \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated scroll sender differs");                                                    \
		Record(#Symbol, Sender);                                                                                                                     \
		LastScroll = Args.Code;                                                                                                                      \
	}
#define WORKBENCH_MESSAGE_HANDLER(Symbol, Role, Event)                                                                                               \
	void Handle_##Symbol(TComponent& Sender, const MSG& Value, bool&)                                                                                \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)) && (!ExpectedApplicationArgument || ExpectedApplicationArgument == &Value),             \
			"Application hook payload differs");                                                                                                     \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_INDEX_HANDLER(Symbol, Role, Event)                                                                                                 \
	void Handle_##Symbol(TComponent& Sender, int Index)                                                                                              \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Indexed event sender differs");                                                       \
		LastItemIndex = Index;                                                                                                                       \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_MONTH_BOLD_HANDLER(Symbol, Role, Event)                                                                                            \
	void Handle_##Symbol(TComponent& Sender, unsigned Year, unsigned Month, std::uint32_t& Days)                                                     \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)) && Year >= 1753 && Year <= 9998 && Month >= 1 && Month <= 12,                           \
			"Calendar callback payload differs");                                                                                                    \
		Days = 1;                                                                                                                                    \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_HELP_HANDLER(Symbol, Role, Event)                                                                                                  \
	void Handle_##Symbol(TComponent& Sender, const std::wstring& Value, bool&)                                                                       \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)) && (!ExpectedApplicationArgument || ExpectedApplicationArgument == &Value),             \
			"Application hook payload differs");                                                                                                     \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_SHORTCUT_HANDLER(Symbol, Role, Event)                                                                                              \
	void Handle_##Symbol(TComponent& Sender, const TShortcut& Value, bool&)                                                                          \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)) && (!ExpectedApplicationArgument || ExpectedApplicationArgument == &Value),             \
			"Application hook payload differs");                                                                                                     \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_ACTIONHOOK_HANDLER(Symbol, Role, Event)                                                                                            \
	void Handle_##Symbol(TComponent& Sender, TAction& Value, bool&)                                                                                  \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)) && (!ExpectedApplicationArgument || ExpectedApplicationArgument == &Value),             \
			"Application hook payload differs");                                                                                                     \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_EXCEPTION_HANDLER(Symbol, Role, Event)                                                                                             \
	void Handle_##Symbol(TComponent& Sender, const std::exception_ptr& Value)                                                                        \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)) && (!ExpectedApplicationArgument || ExpectedApplicationArgument == &Value),             \
			"Application hook payload differs");                                                                                                     \
		Record(#Symbol, Sender);                                                                                                                     \
	}
#define WORKBENCH_IDLE_HANDLER(Symbol, Role, Event)                                                                                                  \
	void Handle_##Symbol(TComponent& Sender, bool& Done)                                                                                             \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated idle sender differs");                                                      \
		Record(#Symbol, Sender);                                                                                                                     \
		Done = true;                                                                                                                                 \
	}
#define WORKBENCH_PAGE_SCROLL_HANDLER(Symbol, Role, Event)                                                                                           \
	void Handle_##Symbol(TComponent& Sender, TPageScrollArgs& Args)                                                                                  \
	{                                                                                                                                                \
		Require(&Sender == &WORKBENCH_SOURCE_##Role((*this)), "Generated page scroll sender differs");                                               \
		Record(#Symbol, Sender);                                                                                                                     \
		LastPageScroll = Args.Direction;                                                                                                             \
	}
#include "ComponentWorkbench.handlers.inc"
#undef WORKBENCH_HANDLER
#undef WORKBENCH_CHANGING_HANDLER
#undef WORKBENCH_DIRECTION_HANDLER
#undef WORKBENCH_MOUSE_HANDLER
#undef WORKBENCH_MOVE_HANDLER
#undef WORKBENCH_KEY_HANDLER
#undef WORKBENCH_SCROLL_HANDLER
#undef WORKBENCH_MESSAGE_HANDLER
#undef WORKBENCH_INDEX_HANDLER
#undef WORKBENCH_MONTH_BOLD_HANDLER
#undef WORKBENCH_HELP_HANDLER
#undef WORKBENCH_SHORTCUT_HANDLER
#undef WORKBENCH_ACTIONHOOK_HANDLER
#undef WORKBENCH_EXCEPTION_HANDLER
#undef WORKBENCH_IDLE_HANDLER
#undef WORKBENCH_PAGE_SCROLL_HANDLER
#undef WORKBENCH_CHARACTER_HANDLER
#undef WORKBENCH_PAINT_HANDLER
	};

	std::wstring NativeText(HWND Window)
	{
		std::wstring Text(static_cast<std::size_t>(GetWindowTextLengthW(Window)) + 1, L'\0');
		const auto Count = GetWindowTextW(Window, Text.data(), static_cast<int>(Text.size()));
		Text.resize(Count);
		return Text;
	}

	HTREEITEM NativeNode(TTreeView& Tree, TComponentId Id)
	{
		const auto Find = [&](auto&& Visit, HTREEITEM Item) -> HTREEITEM
		{
			for (; Item; Item = TreeView_GetNextSibling(Tree.GetHandle(), Item))
			{
				TVITEMW Value{};
				Value.mask = TVIF_PARAM;
				Value.hItem = Item;
				Require(TreeView_GetItem(Tree.GetHandle(), &Value) != FALSE, "Tree native identity read failed");
				if (static_cast<TComponentId>(Value.lParam) == Id)
					return Item;
				if (auto Child = Visit(Visit, TreeView_GetChild(Tree.GetHandle(), Item)))
					return Child;
			}
			return nullptr;
		};
		const auto Item = Find(Find, TreeView_GetRoot(Tree.GetHandle()));
		Require(Item != nullptr, "Tree native identity missing");
		return Item;
	}

	void ApplicationRows(TWorkbenchForm& Root)
	{
		TPropertyGridRow Row;
		Row.Key = "workbench:note";
		Row.Name = L"Application note";
		Row.Description = L"A note for this work session.";
		Row.Value = L"Ready";
		Root.FormFields.Field_ApplicationRows.Get()->SetRows(std::array{ Row });
	}

	void VerifyMouseInput(TWorkbenchForm& Root)
	{
		auto& P = *Root.FormFields.Field_Content.Get();
		Root.InputTrace.clear();
		const auto RootClicks = Root.Calls("Root_OnClick");
		const auto Send = [&](UINT M, WPARAM W = 0)
		{
			SendMessageW(P.GetHandle(), M, W, MAKELPARAM(8, 9));
		};
		Send(WM_LBUTTONDOWN, MK_LBUTTON);
		Send(WM_LBUTTONUP);
		Send(WM_LBUTTONDBLCLK, MK_LBUTTON);
		Send(WM_LBUTTONUP);
		const std::array<std::string_view, 6> Expected{ "Content_OnMouseDown", "Content_OnClick", "Content_OnMouseUp", "Content_OnDblClick",
			"Content_OnMouseDown", "Content_OnMouseUp" };
		Require(Root.InputTrace.size() == Expected.size(), "Generated native mouse trace length differs");
		for (std::size_t I = 0; I < Expected.size(); ++I)
			Require(Root.InputTrace[I].Symbol == Expected[I] && Root.InputTrace[I].Sender == P.GetIdentity(),
				"Generated native mouse trace/order differs");
		Require(Root.InputTrace[0].Button == TMouseButton::Left && Root.InputTrace[0].Position == TPixelPoint{ 8, 9 } &&
				HasShiftState(Root.InputTrace[4].Shift, TShiftState::Double),
			"Generated native mouse payload differs");
		Require(!GetCapture() && Root.Calls("Root_OnClick") == RootClicks, "Native mouse capture leaked or parent click bubbled");
		std::puts("WORKBENCH_INPUT native_trace=down_click_up_double_down_up double_flag=1 sender=exact root_bubble=0 capture=0 ABI=17");
	}

	void VerifyKeyboardInput(TWorkbenchForm& Root)
	{
		auto& Target = *Root.FormFields.Field_Apply.Get();
		Require(Root.GetKeyPreview(), "Authored KeyPreview differs");
		Root.InputTrace.clear();
		SendMessageW(Target.GetHandle(), WM_KEYDOWN, VK_F23, 0);
		SendMessageW(Target.GetHandle(), WM_CHAR, L'Z', 0);
		SendMessageW(Target.GetHandle(), WM_KEYUP, VK_F23, 0);
		const std::array<std::string_view, 6> Expected{ "Root_OnKeyDown", "Apply_OnKeyDown", "Root_OnKeyPress", "Apply_OnKeyPress", "Root_OnKeyUp",
			"Apply_OnKeyUp" };
		Require(Root.InputTrace.size() == Expected.size(), "Generated native keyboard trace length differs");
		for (std::size_t I = 0; I < Expected.size(); ++I)
			Require(Root.InputTrace[I].Symbol == Expected[I] && Root.InputTrace[I].Sender == (I % 2 ? Target.GetIdentity() : Root.GetIdentity()),
				"Generated keyboard preview sender/order differs");
		Require(Root.LastKey == VK_F23 && Root.LastCharacter == L'Z', "Generated native keyboard payload differs");
		std::puts("WORKBENCH_KEYBOARD preview_first=1 target_once=1 character_utf16=1 direct_message=1 ABI=17");
	}

	void VerifyEvents(TWorkbenchForm& Root, TLoadedForm& Loaded, const TFormDocument& SourceDocument, const TFormComponentSet& Components)
	{
		std::set<std::pair<TComponentId, std::string>> Exercised, Authored;
		const auto Exercise = [&](std::string_view Symbol, TComponentRef<TComponent> Source, std::string_view Name)
		{
			Require(static_cast<bool>(Source), "Generated event field is empty");
			const auto& Type = Components.Describe(*Source.Get());
			const auto* Event = Type.FindEvent(Name);
			Require(Event != nullptr, "Generated event metadata missing");
			auto& Bound = Event->Get(*Source.Get());
			Require(Bound.GetBindingKind() == TEventBindingKind::Named && Bound.GetSymbol() == Symbol && Bound.GetReceiver().Get() == &Root,
				"Authored binding or typed adapter differs");
			const auto Before = Root.Calls(Symbol);
			if (Bound.GetSignature() == TEvent<>::Signature())
				Bound.As<>().Invoke();
			else if (Bound.GetSignature() == TEvent<int>::Signature())
			{
				Bound.As<int>().Invoke(1);
				Require(Root.LastItemIndex == 1, "Generated row index differs");
			}
			else if (Bound.GetSignature() == TEvent<TUpDownChangingArgs&>::Signature())
			{
				TUpDownChangingArgs Args{ 0, 1, TUpDownDirection::Up };
				Bound.As<TUpDownChangingArgs&>().Invoke(Args);
			}
			else if (Bound.GetSignature() == TEvent<const TMouseEventArgs&>::Signature())
			{
				const TMouseEventArgs Args{ TMouseButton::X2, TShiftState::Control, { -13, 17 } };
				Bound.As<const TMouseEventArgs&>().Invoke(Args);
				Require(Root.LastMouse == TMouseButton::X2 && Root.LastMousePoint == Args.ClientPosition, "Generated mouse payload differs");
			}
			else if (Bound.GetSignature() == TEvent<const TMouseMoveArgs&>::Signature())
			{
				const TMouseMoveArgs Args{ TShiftState::Shift, { -19, 23 } };
				Bound.As<const TMouseMoveArgs&>().Invoke(Args);
				Require(Root.LastMousePoint == Args.ClientPosition, "Generated move payload differs");
			}
			else if (Bound.GetSignature() == TEvent<TPaintEventArgs&>::Signature())
			{
				auto& Paint = dynamic_cast<TGraphicControl&>(*Source.Get());
				auto& View = *Root.FormFields.Field_Viewport.Get();
				Require(Paint.GetParent() == &View, "Generated paint source parent differs");
				View.ScrollInView(Paint);
				TVerificationPaintTarget Target(View.GetHandle());
				SendMessageW(View.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Target.Get()), PRF_CLIENT);
			}
			else if (Bound.GetSignature() == TEvent<TKeyEventArgs&>::Signature())
			{
				TKeyEventArgs Args{ VK_F23, TShiftState::Control };
				Bound.As<TKeyEventArgs&>().Invoke(Args);
				Require(Root.LastKey == VK_F23, "Generated key payload differs");
			}
			else if (Bound.GetSignature() == TEvent<bool&>::Signature())
			{
				bool Done = false;
				Bound.As<bool&>().Invoke(Done);
				Require(Done, "Generated idle argument differs");
			}
			else if (Bound.GetSignature() == TEvent<TKeyPressArgs&>::Signature())
			{
				TKeyPressArgs Args{ L'Z' };
				Bound.As<TKeyPressArgs&>().Invoke(Args);
				Require(Root.LastCharacter == L'Z', "Generated character payload differs");
			}
			else if (Bound.GetSignature() == TEvent<TScrollBarScrollArgs&>::Signature())
			{
				TScrollBarScrollArgs Args{ TScrollCode::PageDown, 3, 9 };
				Bound.As<TScrollBarScrollArgs&>().Invoke(Args);
				Require(Root.LastScroll == TScrollCode::PageDown && Args.Position == 9, "Generated scroll payload differs");
			}
			else if (Bound.GetSignature() == TEvent<TPageScrollArgs&>::Signature())
			{
				TPageScrollArgs Args{ TShiftState::None, TPageScrollDirection::Forward, 3, 9 };
				Bound.As<TPageScrollArgs&>().Invoke(Args);
				Require(Root.LastPageScroll == TPageScrollDirection::Forward && Args.Delta == 9, "Generated page scroll payload differs");
			}
			else if (Bound.GetSignature() == TEvent<unsigned, unsigned, std::uint32_t&>::Signature())
			{
				std::uint32_t Days = 0;
				Bound.As<unsigned, unsigned, std::uint32_t&>().Invoke(2028u, 2u, Days);
				Require(Days == 1, "Calendar handler failed to return bold days");
			}
			else if (Bound.GetSignature() == TEvent<const std::wstring&, bool&>::Signature())
			{
				const std::wstring Value = L"workbench:home";
				bool Handled = false;
				Root.ExpectedApplicationArgument = &Value;
				Bound.As<const std::wstring&, bool&>().Invoke(Value, Handled);
			}
			else if (Bound.GetSignature() == TEvent<const MSG&, bool&>::Signature())
			{
				MSG Value{};
				bool Handled = false;
				Root.ExpectedApplicationArgument = &Value;
				Bound.As<const MSG&, bool&>().Invoke(Value, Handled);
			}
			else if (Bound.GetSignature() == TEvent<const TShortcut&, bool&>::Signature())
			{
				const TShortcut Value{ VK_F23 };
				bool Handled = false;
				Root.ExpectedApplicationArgument = &Value;
				Bound.As<const TShortcut&, bool&>().Invoke(Value, Handled);
			}
			else if (Bound.GetSignature() == TEvent<TAction&, bool&>::Signature())
			{
				auto& Value = *Dcl::GetFormComponent<Dcl::TAction>(*Root.FormFields.Field_Actions.Get(), "Run").Get();
				bool Handled = false;
				Root.ExpectedApplicationArgument = &Value;
				Bound.As<TAction&, bool&>().Invoke(Value, Handled);
			}
			else if (Bound.GetSignature() == TEvent<const std::exception_ptr&>::Signature())
			{
				const auto Value = std::make_exception_ptr(std::runtime_error("Workbench"));
				Root.ExpectedApplicationArgument = &Value;
				Bound.As<const std::exception_ptr&>().Invoke(Value);
			}
			else
			{
				Require(Bound.GetSignature() == TEvent<TUpDownDirection>::Signature(), "Unexpected production signature");
				Bound.As<TUpDownDirection>().Invoke(TUpDownDirection::Down);
			}
			Root.ExpectedApplicationArgument = nullptr;
			Require(Root.Calls(Symbol) == Before + 1 && Root.Receipts.at(std::string(Symbol)).Sender == Source.GetIdentity(),
				"Typed event callback count or sender differs");
			Exercised.emplace(Source.GetIdentity(), Name);
		};
#define WORKBENCH_HANDLER(Symbol, Role, Event) Exercise(#Symbol, TComponentRef<TComponent>(WORKBENCH_SOURCE_##Role(Root)), #Event);
#define WORKBENCH_CHANGING_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_DIRECTION_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_MOUSE_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_MOVE_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_KEY_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_CHARACTER_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_PAINT_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_SCROLL_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_MESSAGE_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_INDEX_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_MONTH_BOLD_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_HELP_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_SHORTCUT_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_ACTIONHOOK_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_EXCEPTION_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_IDLE_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#define WORKBENCH_PAGE_SCROLL_HANDLER(Symbol, Role, Event) WORKBENCH_HANDLER(Symbol, Role, Event)
#include "ComponentWorkbench.handlers.inc"
#undef WORKBENCH_HANDLER
#undef WORKBENCH_CHANGING_HANDLER
#undef WORKBENCH_DIRECTION_HANDLER
#undef WORKBENCH_MOUSE_HANDLER
#undef WORKBENCH_MOVE_HANDLER
#undef WORKBENCH_KEY_HANDLER
#undef WORKBENCH_CHARACTER_HANDLER
#undef WORKBENCH_PAINT_HANDLER
#undef WORKBENCH_SCROLL_HANDLER
#undef WORKBENCH_MESSAGE_HANDLER
#undef WORKBENCH_INDEX_HANDLER
#undef WORKBENCH_MONTH_BOLD_HANDLER
#undef WORKBENCH_HELP_HANDLER
#undef WORKBENCH_SHORTCUT_HANDLER
#undef WORKBENCH_ACTIONHOOK_HANDLER
#undef WORKBENCH_EXCEPTION_HANDLER
#undef WORKBENCH_IDLE_HANDLER
#undef WORKBENCH_PAGE_SCROLL_HANDLER
		for (const auto& Node : SourceDocument.GetData().Nodes)
		{
			const auto Source = Loaded.GetReference(Node.Id).GetIdentity();
			for (const auto& Event : Node.Events)
				Authored.emplace(Source, Event.Name);
		}
		const auto* Hint = dynamic_cast<TBalloonHint*>(Root.FindComponent("BalloonHintSample"));
		Require(Hint && Hint->Delay == 125 && Hint->HideAfter == 2000 && Hint->Style == TBalloonHintStyle::Standard &&
				Hint->Images.Get() == Root.FormFields.Field_Images.Get(),
			"Authored balloon hint differs");
		const auto* Tray = dynamic_cast<TTrayIcon*>(Root.FindComponent("TraySample"));
		Require(Tray && !Tray->Visible && Tray->Hint == L"Workbench notifications" && Tray->Icon.GetCount() == 1 &&
				Tray->ContextMenu.Get() == Root.FormFields.Field_Context.Get() && Tray->BalloonFlags == TBalloonFlags::Info &&
				Tray->BalloonTitle == L"Workbench" && Tray->BalloonHint == L"Operation complete",
			"Authored tray icon differs");
		const auto* Bitmap = dynamic_cast<TBitBtn*>(Root.FindComponent("BitmapSample"));
		const auto* Speed = dynamic_cast<TSpeedButton*>(Root.FindComponent("SpeedSample"));
		const auto* Toggle = dynamic_cast<TToggleBox*>(Root.FindComponent("ToggleSample"));
		Require(Bitmap && Bitmap->GetKind() == TBitButtonKind::Yes && Bitmap->GetModalResult() == TButtonModalResult::Retry &&
				Bitmap->GetLayout() == TButtonLayout::Right && Bitmap->GetImages() && Bitmap->GetImageIndex() == 0,
			"Authored bitmap button differs");
		Require(Speed && Speed->GetGroupIndex() == 3 && Speed->GetAllowAllUp() && Speed->GetLocalDown() && Speed->GetFlat() && Speed->GetAction() &&
				Speed->GetImages().Get() == Bitmap->GetImages().Get(),
			"Authored speed button differs");
		Require(Toggle && Toggle->GetAllowGrayed() && Toggle->GetAutoCheck() && Toggle->GetLocalState() == TCheckBoxState::Grayed &&
				Toggle->GetAction().Get() == Speed->GetAction().Get(),
			"Authored toggle box differs");
		const auto* Calendar = dynamic_cast<TMonthCalendar*>(Root.FindComponent("CalendarSample"));
		Require(Calendar && Calendar->GetMultiSelect() && Calendar->GetMaxSelectRange() == 45 &&
				Calendar->GetFirstDayOfWeek() == TCalendarWeekStart::Monday && Calendar->GetWeekNumbers() && Calendar->GetShowToday() &&
				!Calendar->GetShowTodayCircle() && Calendar->GetDate() == TCivilDate(2028, 2, 29) && Calendar->GetEndDate() == TCivilDate(2028, 3, 4),
			"Authored month calendar differs");
		const auto* Picker = dynamic_cast<TDateTimePicker*>(Root.FindComponent("PickerSample"));
		Require(Picker && Picker->GetKind() == TDateTimeKind::Date && Picker->GetDateMode() == TDateMode::UpDown &&
				Picker->GetDateFormat() == TDateFormat::Long && Picker->GetFormat() == L"yyyy-MM-dd HH:mm" && Picker->GetShowCheckBox() &&
				!Picker->GetConfiguredChecked() && Picker->GetMinDate() == TCivilDate(2020, 1, 1) &&
				Picker->GetMaxDate() == TCivilDate(2035, 12, 31) && Picker->GetDateTime() == TCivilDateTime({ 2028, 2, 29 }, 13, 4, 5, 7),
			"Authored date picker differs");
		const auto* Process = dynamic_cast<TAsyncProcess*>(Root.FindComponent("ProcessSample"));
		Require(Process && !Process->Running && !Process->ExitCode && Process->Executable == LR"(C:\Workbench\Sample.exe)" &&
				Process->OutputCapture == TProcessOutputCapture::Separate && Process->WorkingDirectory == L"." &&
				Process->Arguments == TStringList(std::array<std::wstring_view, 2>{ L"sample argument", L"" }),
			"Authored process settings differ");
		const auto* Database = dynamic_cast<THTMLHelpDatabase*>(Root.FindComponent("HelpDatabaseSample"));
		const auto* Viewer = dynamic_cast<THTMLBrowserHelpViewer*>(Root.FindComponent("HelpViewerSample"));
		const auto* Options = dynamic_cast<TApplicationProperties*>(Root.FindComponent("AppPropertiesSample"));
		Require(Database && Viewer && Options && Options->GetHelpDatabase().Get() == Database && Database->GetViewer().Get() == Viewer &&
				Database->GetBaseURL() == L"https://docs.example.test/manual/" && Database->GetKeywordPrefix() == L"workbench:",
			"Authored HTML help configuration differs");
		const auto* Notifier = dynamic_cast<TPopupNotifier*>(Root.FindComponent("NotifierSample"));
		const TFontValue NotifierFont = TExplicitFont{ L"Segoe UI", 600, 400, false, false, false };
		Require(Notifier && !Notifier->Visible && Notifier->Title == L"Build complete" && Notifier->Text == L"The output is ready." &&
				Notifier->Icon.GetCount() == 1 && Notifier->Color == TColorValue{ TSystemColor::Window } && Notifier->TextFont == NotifierFont &&
				Notifier->TitleFont == NotifierFont,
			"Authored popup notifier differs");
		Require(Options && Options->ShowMainForm && Options->GetOwner() == &Root, "Authored application properties differ");
		const auto* Idle = dynamic_cast<TIdleTimer*>(Root.FindComponent("IdleTimerSample"));
		Require(Idle && !Idle->Enabled && Idle->Interval == 125 && Idle->AutoEnabled && Idle->AutoStartEvent == TIdleTimerAutoEvent::OnUserInput &&
				Idle->AutoEndEvent == TIdleTimerAutoEvent::OnIdleEnd,
			"Authored idle timer differs");
		const auto* Clock = dynamic_cast<TTimer*>(Root.FindComponent("TimerSample"));
		Require(Clock && Clock->Interval == 125 && !Clock->Enabled, "Authored timer settings differ");
		Require(Authored == Exercised, "Authored event binding coverage differs");
		auto& F = Root.FormFields;
		for (const auto Ref : std::array{ TComponentRef<TComponent>(Dcl::GetFormComponent<Dcl::TMenuItem>(*F.Field_Commands.Get(), "File")),
				 TComponentRef<TComponent>(Dcl::GetFormComponent<Dcl::TMenuItem>(*F.Field_Context.Get(), "ContextMore")),
				 TComponentRef<TComponent>(Dcl::GetFormComponent<Dcl::TMenuItem>(*F.Field_Commands.Get(), "File.MenuSeparator")),
				 TComponentRef<TComponent>(Dcl::GetFormComponent<Dcl::TMenuItem>(*F.Field_Context.Get(), "ContextSeparator")),
				 TComponentRef<TComponent>(Dcl::GetFormComponent<Dcl::TToolBarButton>(*F.Field_Tools.Get(), "ToolSeparator")) })
			Require(Components.Describe(*Ref.Get()).FindEvent("OnClick")->Get(*Ref.Get()).GetBindingKind() == TEventBindingKind::Empty,
				"Inapplicable OnClick is not empty");
		std::printf("WORKBENCH_EVENTS bindings=%zu\n", Authored.size());
	}

#include "ranges_verify.hpp"

	void PrintStatusBoundary(TWorkbenchForm& Root, TStatusBar& Status, LRESULT Count, const std::array<int, 4>& Parts)
	{
		std::fprintf(stderr, "WORKBENCH_STATUS_BOUNDARY count=%lld parts=%d,%d,%d,%d panels=%zu root=%p status=%p\n", static_cast<long long>(Count),
			Parts[0], Parts[1], Parts[2], Parts[3], Status.GetPanelCount(), Root.GetHandle(), Status.GetHandle());
		for (std::size_t I = 0; I < Status.GetPanelCount(); ++I)
			std::fprintf(stderr, "WORKBENCH_STATUS_AUTHORED panel=%zu width=%d\n", I, Status.GetPanel(I).Width);
		const auto Window = [&](const char* Name, TWinControl& Control)
		{
			const auto Handle = Control.GetHandle();
			std::fprintf(stderr, "WORKBENCH_STATUS_WINDOW role=%s dpi=%u layout=%d pending=%d style=%lx exstyle=%lx\n", Name, GetDpiForWindow(Handle),
				static_cast<int>(Control.GetLayoutStatus()), Control.GetLayoutPending(),
				static_cast<unsigned long>(GetWindowLongPtrW(Handle, GWL_STYLE)), static_cast<unsigned long>(GetWindowLongPtrW(Handle, GWL_EXSTYLE)));
			RECT Client{}, Outer{};
			if (GetClientRect(Handle, &Client))
				std::fprintf(
					stderr, "WORKBENCH_STATUS_CLIENT role=%s rect=%ld,%ld,%ld,%ld\n", Name, Client.left, Client.top, Client.right, Client.bottom);
			else
				std::fprintf(stderr, "WORKBENCH_STATUS_CLIENT role=%s absent error=%lu\n", Name, GetLastError());
			if (GetWindowRect(Handle, &Outer))
				std::fprintf(stderr, "WORKBENCH_STATUS_OUTER role=%s rect=%ld,%ld,%ld,%ld\n", Name, Outer.left, Outer.top, Outer.right, Outer.bottom);
			else
				std::fprintf(stderr, "WORKBENCH_STATUS_OUTER role=%s absent error=%lu\n", Name, GetLastError());
		};
		Window("root", Root);
		Window("status", Status);
		std::fputs("WORKBENCH_STATUS_GENERATIONS unavailable_through_public_api=1\n", stderr);
		const auto RootGeometry = std::get<TFormGeometry>(Root.GetGeometry());
		const auto StatusGeometry = std::get<TChildGeometry>(Status.GetGeometry());
		std::fprintf(stderr, "WORKBENCH_STATUS_GEOMETRY desktop=%d,%d client=%d,%d status_position=%d,%d\n", RootGeometry.DesktopPosition.X,
			RootGeometry.DesktopPosition.Y, RootGeometry.ClientSize.Width, RootGeometry.ClientSize.Height, StatusGeometry.Position.X,
			StatusGeometry.Position.Y);
		if (StatusGeometry.Width)
			std::fprintf(stderr, "WORKBENCH_STATUS_WIDTH value=%d\n", *StatusGeometry.Width);
		if (StatusGeometry.Height)
			std::fprintf(stderr, "WORKBENCH_STATUS_HEIGHT value=%d\n", *StatusGeometry.Height);
		std::fflush(stderr);
	}

	void VerifyNative(TWorkbenchForm& Root)
	{
		auto& F = Root.FormFields;
		Require((Root.GetFont() == TFontValue{ TExplicitFont{ L"Segoe UI", 600, 400, false, false, false } }), "Authored fractional font differs");
		Require(F.Field_Content.Get()->GetFont() == TFontValue{ TParentFont{} } && F.Field_Heading.Get()->GetFont() == TFontValue{ TParentFont{} },
			"Authored font inheritance differs");
		for (auto* Control : std::array<TWinControl*, 3>{ F.Field_Heading.Get(), F.Field_Notes.Get(), F.Field_Mode.Get() })
		{
			const auto Font = reinterpret_cast<HFONT>(SendMessageW(Control->GetHandle(), WM_GETFONT, 0, 0));
			LOGFONTW Description{};
			Require(Font && GetObjectW(Font, sizeof(Description), &Description) == sizeof(Description), "Inherited native font missing");
			const auto Height = -static_cast<LONG>((600LL * Control->GetWindowDpi().value().GetValue() + 2304) / 4608);
			Require(Description.lfHeight == Height && Description.lfWeight == 400 && !Description.lfItalic && !Description.lfUnderline &&
					!Description.lfStrikeOut && std::wstring_view(Description.lfFaceName) == L"Segoe UI",
				"Inherited native font realization differs");
		}
		std::puts("WORKBENCH_FONT requested_points64=600 inherited_controls=3 native_at_window_dpi=1");
		Require((std::get<TFormGeometry>(Root.GetGeometry()) == TFormGeometry{ { 0, 0 }, { 1000, 760 } }), "Authored form client geometry differs");
		Require((std::get<TChildGeometry>(F.Field_Notes.Get()->GetGeometry()) == TChildGeometry{ { 20, 102 }, 280, 100 }),
			"Authored child logical geometry differs");
		Require(F.Field_Notes.Get()->GetBackgroundColor() == TColorValue{ TSystemColor::InfoBackground }, "Authored semantic content color differs");
		Require(F.Field_Images.Get()->GetSourceSize() == TPixelSize{ 16, 16 } && F.Field_Images.Get()->GetDisplaySize() == TLogicalSize{ 16, 16 },
			"Image source/display unit profile differs");
		std::puts("WORKBENCH_7W_VALUES form_client=1 child_geometry=1 semantic_color=1 source_pixels=1 display=1");
		Require(NativeText(F.Field_Heading.Get()->GetHandle()) == F.Field_Heading.Get()->GetCaption() &&
				NativeText(Dcl::GetFormComponent<Dcl::TLabel>(*F.Field_Pages.Get(), "Overview.OverviewText").Get()->GetHandle()) ==
					Dcl::GetFormComponent<Dcl::TLabel>(*F.Field_Pages.Get(), "Overview.OverviewText").Get()->GetCaption(),
			"Native label captions differ");
		Require(NativeText(F.Field_Notes.Get()->GetHandle()) == L"Workbench notes" &&
				(GetWindowLongPtrW(F.Field_Notes.Get()->GetHandle(), GWL_STYLE) & ES_MULTILINE) &&
				SendMessageW(F.Field_Notes.Get()->GetHandle(), EM_GETLIMITTEXT, 0, 0) == 256,
			"Text native configuration differs");
		Require(SendMessageW(F.Field_Mode.Get()->GetHandle(), CB_GETCOUNT, 0, 0) == 3 &&
				SendMessageW(F.Field_Mode.Get()->GetHandle(), CB_GETCURSEL, 0, 0) == 2 &&
				(GetWindowLongPtrW(F.Field_Mode.Get()->GetHandle(), GWL_STYLE) & CBS_DROPDOWNLIST) == CBS_DROPDOWNLIST,
			"Combo native configuration differs");
		Require(SendMessageW(F.Field_Choices.Get()->GetHandle(), LB_GETCOUNT, 0, 0) == 3 &&
				SendMessageW(F.Field_Choices.Get()->GetHandle(), LB_GETCURSEL, 0, 0) == 1,
			"List Box native configuration differs");
		auto& Images = *F.Field_Images.Get();
		Require(Images.GetCount() == 3, "Image remap source count differs");
		Require(F.Field_Actions.Get()->GetImages().Get() == &Images && F.Field_Tools.Get()->GetImages().Get() == &Images &&
				F.Field_Navigation.Get()->GetImages().Get() == &Images && F.Field_Records.Get()->GetSmallImages().Get() == &Images &&
				F.Field_Records.Get()->GetLargeImages().Get() == &Images,
			"Shared image references differ");
		const auto ImageView = Images.AcquireNativeView(*Root.GetWindowDpi());
		Require(reinterpret_cast<HIMAGELIST>(SendMessageW(F.Field_Tools.Get()->GetHandle(), TB_GETIMAGELIST, 0, 0)) == ImageView.GetHandle() &&
				TreeView_GetImageList(F.Field_Navigation.Get()->GetHandle(), TVSIL_NORMAL) == ImageView.GetHandle() &&
				ListView_GetImageList(F.Field_Records.Get()->GetHandle(), LVSIL_SMALL) == ImageView.GetHandle() &&
				ListView_GetImageList(F.Field_Records.Get()->GetHandle(), LVSIL_NORMAL) == ImageView.GetHandle(),
			"Shared native image handles differ");
		auto& Tools = *F.Field_Tools.Get();
		Require(SendMessageW(Tools.GetHandle(), TB_BUTTONCOUNT, 0, 0) == 5, "Toolbar native count differs");
		for (unsigned I = 0; I < 5; ++I)
		{
			TBBUTTON Button{};
			Require(SendMessageW(Tools.GetHandle(), TB_GETBUTTON, I, reinterpret_cast<LPARAM>(&Button)) != FALSE, "Toolbar native item missing");
			Require(static_cast<unsigned>(Tools.GetItem(I).GetStyle()) == I, "Toolbar authored styles differ");
			if (I == 1)
				Require((Button.fsStyle & BTNS_SEP) != 0, "Toolbar separator style missing");
			if (I == 2 || I == 3)
				Require((Button.fsStyle & BTNS_CHECK) != 0, "Toolbar check style missing");
			if (I == 4)
				Require((Button.fsStyle & BTNS_DROPDOWN) != 0, "Toolbar dropdown style missing");
			if (I == 0 || I == 2)
				Require(Button.iBitmap == (I == 0 ? 0 : 1), "Native toolbar image remap differs");
		}
		Require(Dcl::GetFormComponent<Dcl::TAction>(*F.Field_Actions.Get(), "Run").Get()->GetImageIndex() == 0 &&
				Dcl::GetFormComponent<Dcl::TToolBarButton>(*F.Field_Tools.Get(), "ToolCheck").Get()->GetImageIndex() == 1 &&
				Dcl::GetFormComponent<Dcl::TToolBarButton>(*F.Field_Tools.Get(), "ToolMore").Get()->GetDropDownMenu().Get() == F.Field_Context.Get(),
			"Command image or dropdown resolution differs");
		const auto Main = F.Field_Commands.Get()->GetHandle(), Popup = F.Field_Context.Get()->GetHandle();
		Require(GetMenuItemCount(Main) == 1 && GetMenuItemCount(GetSubMenu(Main, 0)) == 3 && Popup == nullptr &&
				F.Field_Context.Get()->GetItemCount() == 3 &&
				Dcl::GetFormComponent<Dcl::TMenuItem>(*F.Field_Context.Get(), "ContextMore").Get()->GetItemCount() == 1,
			"Native main menu or configured popup hierarchy differs");
		Require(Root.GetDefaultButton().Get() == F.Field_Apply.Get() && Root.GetCancelButton().Get() == F.Field_Local.Get() &&
				F.Field_Content.Get()->GetContextMenu().Get() == F.Field_Context.Get(),
			"Form command references differ");
		auto& Status = *F.Field_Status.Get();
		std::array<int, 4> Parts{};
		const auto PartCount = SendMessageW(Status.GetHandle(), SB_GETPARTS, Parts.size(), reinterpret_cast<LPARAM>(Parts.data()));
		const auto PanelWidth = LogicalToPixels(TLogicalSize{ 112, 0 }, *Status.GetWindowDpi()).Width;
		const bool PartsMatch = PartCount == 4 && Parts == std::array<int, 4>{ PanelWidth, 2 * PanelWidth, 3 * PanelWidth, -1 };
		if (!PartsMatch)
			PrintStatusBoundary(Root, Status, PartCount, Parts);
		Require(PartsMatch, "Native status panels or stretch differ");
		for (unsigned I = 0; I < 4; ++I)
			Require(static_cast<unsigned>(Status.GetPanel(I).Kind) == I, "Status panel kind differs");
		auto& Pages = *F.Field_Pages.Get();
		Require(TabCtrl_GetItemCount(Pages.GetHandle()) == 2 &&
				Pages.GetActivePage().Get() == Dcl::GetFormComponent<Dcl::TTabSheet>(*F.Field_Pages.Get(), "Overview").Get(),
			"Native page configuration differs");
		auto& Tree = *F.Field_Navigation.Get();
		const auto First = NativeNode(Tree, Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "FirstNode").GetIdentity());
		const auto Child = NativeNode(Tree, Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "ChildNode").GetIdentity());
		Require(TreeView_GetSelection(Tree.GetHandle()) == Child && TreeView_GetParent(Tree.GetHandle(), Child) == First &&
				(TreeView_GetItemState(Tree.GetHandle(), First, TVIS_EXPANDED) & TVIS_EXPANDED),
			"Native tree hierarchy or expansion differs");
		TVITEMW Node{};
		Node.hItem = Child;
		Node.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE;
		Require(TreeView_GetItem(Tree.GetHandle(), &Node) && Node.iImage == 2 && Node.iSelectedImage == 1, "Native tree remap differs");
		auto& List = *F.Field_Records.Get();
		Require(List.GetStyle() == TListViewStyle::Report && List.GetMultiSelect() && ListView_GetItemCount(List.GetHandle()) == 2 &&
				Header_GetItemCount(ListView_GetHeader(List.GetHandle())) == 2 && ListView_IsGroupViewEnabled(List.GetHandle()),
			"Native list profile differs");
		std::array<wchar_t, 64> Cell{};
		ListView_GetItemText(List.GetHandle(), 0, 1, Cell.data(), static_cast<int>(Cell.size()));
		Require(
			std::wstring_view(Cell.data()) == L"Configured" && List.GetGroups().GetCount() == 2 && List.GetIconSpacing() == TLogicalSize{ 92, 80 },
			"List subitems, groups or spacing differ");
		Require(!List.GetItems().Get(0).ImageIndex && List.GetItems().Get(1).ImageIndex == 2, "List remap differs");
		for (int I = 0; I < 2; ++I)
		{
			LVITEMW Item{};
			Item.mask = LVIF_IMAGE;
			Item.iItem = I;
			Require(ListView_GetItem(List.GetHandle(), &Item) && Item.iImage == (I ? 2 : I_IMAGENONE), "Native list image remap differs");
		}
		for (const auto* Dialog : std::array<const TFileDialog*, 2>{ F.Field_Open.Get(), F.Field_Save.Get() })
			Require(Dialog->GetFilters().GetCount() == 2 && Dialog->GetFilterIndex() == 1 && Dialog->GetDefaultExtension() == L"dclForm" &&
					!Dialog->GetAddToRecent() && Dialog->GetClientGuid().has_value() &&
					Dialog->GetInitialFolder() == std::filesystem::path(L"C:\\DCL\\Workbench"),
				"File dialog configuration differs");
		Require(!F.Field_Open.Get()->GetFileMustExist() && !F.Field_Save.Get()->GetOverwritePrompt(), "File dialog option differs");
		Require(F.Field_Meter.Get()->GetLevel() == 65 && F.Field_Meter.Get()->GetEmphasized(), "Typed Meter configuration differs");
		std::puts(
			"WORKBENCH_NATIVE text_combo_selection=1 shared_images=1 toolbar_kinds=5 menus=resolved status_kinds=4 pages=2 tree=hierarchy list=report dialogs=configured");
	}

	void VerifyCurrentState(TWorkbenchForm& Root, TLoadedForm& Loaded, const std::shared_ptr<const TFormComponentSet>& Components)
	{
		auto& F = Root.FormFields;
		const auto Baseline = CaptureForm(Loaded, { {}, Components }).GetDocument();
		auto& Text = *F.Field_Notes.Get();
		SendMessageW(Text.GetHandle(), EM_SETSEL, 0, -1);
		SendMessageW(Text.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"Unaccepted runtime draft"));
		Require(
			Text.GetEditText() == L"Unaccepted runtime draft" && Text.GetCaption() == L"Workbench notes", "Text configured/current split differs");
		auto& Combo = *F.Field_Mode.Get();
		SendMessageW(Combo.GetHandle(), CB_SETCURSEL, 0, 0);
		SendMessageW(
			GetParent(Combo.GetHandle()), WM_COMMAND, MAKEWPARAM(Combo.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(Combo.GetHandle()));
		Require(Combo.GetCurrentIndex() == 0 && Combo.GetSelectedIndex() == 2, "Combo configured/current split differs");
		auto& Choices = *F.Field_Choices.Get();
		SendMessageW(Choices.GetHandle(), LB_SETCURSEL, 0, 0);
		SendMessageW(GetParent(Choices.GetHandle()), WM_COMMAND, MAKEWPARAM(Choices.GetControlId(), LBN_SELCHANGE),
			reinterpret_cast<LPARAM>(Choices.GetHandle()));
		Require(Choices.GetCurrentIndex() == 0 && Choices.GetSelectedIndex() == 1, "List Box configured/current split differs");
		auto& Tree = *F.Field_Navigation.Get();
		TreeView_SelectItem(
			Tree.GetHandle(), NativeNode(Tree, Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "SecondNode").GetIdentity()));
		TreeView_Expand(Tree.GetHandle(),
			NativeNode(Tree, Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "FirstNode").GetIdentity()), TVE_COLLAPSE);
		Require(Tree.GetSelectedNode().Get() == Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "SecondNode").Get() &&
				Tree.GetConfiguredSelectedNode().Get() == Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "ChildNode").Get() &&
				!Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "FirstNode").Get()->GetExpanded() &&
				Dcl::GetFormComponent<Dcl::TTreeNode>(*F.Field_Navigation.Get(), "FirstNode").Get()->GetConfiguredExpanded(),
			"Tree configured/current split differs");
		auto& List = *F.Field_Records.Get();
		ListView_SetItemState(List.GetHandle(), -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
		ListView_SetItemState(List.GetHandle(), 0, LVIS_SELECTED, LVIS_SELECTED);
		ListView_SetItemState(List.GetHandle(), 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		Require(List.GetCurrentSelection().Keys.size() == 2 && List.GetConfiguredSelectedKey() == "button" && List.GetConfiguredFocusedKey() == "run",
			"List configured/current split differs");
		auto& Pages = *F.Field_Pages.Get();
		const auto Active = GetActiveWindow(), Focus = GetFocus();
		Require(Active != Root.GetHandle(), "Inactive page navigation precondition differs");
		SendMessageW(Pages.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		Require(Pages.GetActivePage().Get() == Dcl::GetFormComponent<Dcl::TTabSheet>(*F.Field_Pages.Get(), "Details").Get() &&
				Pages.GetConfiguredActivePage().Get() == Dcl::GetFormComponent<Dcl::TTabSheet>(*F.Field_Pages.Get(), "Overview").Get(),
			"Page configured/current split differs");
		Require(GetActiveWindow() == Active && GetFocus() == Focus, "Inactive page navigation moved focus");
		Require(CaptureForm(Loaded, { {}, Components }).GetDocument() == Baseline, "Current navigation or edit draft leaked into capture");
		std::puts("WORKBENCH_CURRENT native_navigation=combo,selection,tree,list,page draft=unaccepted configured_capture=exact");
	}

	void VerifyCommandsAndGrid(
		TWorkbenchForm& Root, TLoadedForm& Loaded, const TFormDocument& SourceDocument, const std::shared_ptr<const TFormComponentSet>& Components)
	{
		auto& F = Root.FormFields;
		auto& Action = *Dcl::GetFormComponent<Dcl::TAction>(*F.Field_Actions.Get(), "Run").Get();
		const auto Before = Root.Calls("Run_OnExecute");
		const auto Dormant = Root.Calls("Apply_OnClick");
		SendMessageW(F.Field_Apply.Get()->GetHandle(), BM_CLICK, 0, 0);
		Require(Root.Calls("Run_OnExecute") == Before + 1 && Root.Calls("Apply_OnClick") == Dormant, "Linked button resolution differs");
		const auto Local = Root.Calls("Local_OnClick");
		SendMessageW(F.Field_Local.Get()->GetHandle(), BM_CLICK, 0, 0);
		Require(Root.Calls("Local_OnClick") == Local + 1, "Local button resolution differs");
		const auto Menu = Root.Calls("MenuLocal_OnClick");
		SendMessageW(Root.GetHandle(), WM_COMMAND,
			Dcl::GetFormComponent<Dcl::TMenuItem>(*F.Field_Commands.Get(), "File.MenuLocal").Get()->GetNativeCommandId(), 0);
		Require(Root.Calls("MenuLocal_OnClick") == Menu + 1, "Native menu command resolution differs");
		const auto Tool = Root.Calls("ToolCheck_OnClick");
		SendMessageW(Root.GetHandle(), WM_COMMAND,
			Dcl::GetFormComponent<Dcl::TToolBarButton>(*F.Field_Tools.Get(), "ToolCheck").Get()->GetNativeCommandId(),
			reinterpret_cast<LPARAM>(F.Field_Tools.Get()->GetHandle()));
		Require(Root.Calls("ToolCheck_OnClick") == Tool + 1, "Native toolbar command resolution differs");
		const std::wstring Caption(Action.GetCaption());
		Action.SetCaption(L"Updated Workbench command");
		F.Field_Actions.Get()->Update();
		Require(F.Field_Apply.Get()->GetCaption() == L"Updated Workbench command" &&
				NativeText(F.Field_Apply.Get()->GetHandle()) == L"Updated Workbench command" &&
				Dcl::GetFormComponent<Dcl::TMenuItem>(*F.Field_Commands.Get(), "File.MenuRun").Get()->GetCaption() == L"Updated Workbench command" &&
				Dcl::GetFormComponent<Dcl::TToolBarButton>(*F.Field_Tools.Get(), "ToolRun").Get()->GetCaption() == L"Updated Workbench command",
			"Action propagation differs");
		std::array<wchar_t, 256> MenuCaption{}, ToolCaption{};
		Require(GetMenuStringW(GetSubMenu(F.Field_Commands.Get()->GetHandle(), 0), 0, MenuCaption.data(), static_cast<int>(MenuCaption.size()),
					MF_BYPOSITION) > 0 &&
				std::wstring_view(MenuCaption.data()).starts_with(L"Updated Workbench command"),
			"Native menu Action propagation differs");
		Require(SendMessageW(F.Field_Tools.Get()->GetHandle(), TB_GETBUTTONTEXTW,
					Dcl::GetFormComponent<Dcl::TToolBarButton>(*F.Field_Tools.Get(), "ToolRun").Get()->GetNativeCommandId(),
					reinterpret_cast<LPARAM>(ToolCaption.data())) >= 0 &&
				std::wstring_view(ToolCaption.data()) == L"Updated Workbench command",
			"Native toolbar Action propagation differs");
		Action.SetCaption(Caption);
		F.Field_Actions.Get()->Update();
		auto& Divider = *F.Field_Divider.Get();
		auto& Edge = *F.Field_EdgePane.Get();
		const auto Extent = std::get<TChildGeometry>(Edge.GetGeometry()).Width.value();
		const auto Assigned = Edge.GetNativeBounds().value().Width;
		auto& Client = *F.Field_ClientPane.Get();
		const auto ClientBefore = Client.GetNativeBounds().value();
		const auto Moved = Root.Calls("Divider_OnMoved");
		SendMessageW(Divider.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		const auto PixelStep = LogicalToPixels(TLogicalSize{ Extent + 1, 0 }, Edge.GetWindowDpi().value()).Width -
			LogicalToPixels(TLogicalSize{ Extent, 0 }, Edge.GetWindowDpi().value()).Width;
		Require(std::get<TChildGeometry>(Edge.GetGeometry()).Width.value() == Extent + 1 &&
				Edge.GetNativeBounds().value().Width == Assigned + PixelStep && !Divider.GetIsResizing() &&
				Root.Calls("Divider_OnMoved") == Moved + 1 && F.Field_LayoutHost.Get()->GetLayoutStatus() == TLayoutStatus::Ready,
			"Native splitter commit differs");
		const auto NativeBounds = [&](TWinControl& Control)
		{
			RECT Box{};
			Require(GetWindowRect(Control.GetHandle(), &Box) != FALSE, "Splitter native rectangle failed");
			SetLastError(0);
			const auto Mapped = MapWindowPoints(nullptr, F.Field_LayoutHost.Get()->GetHandle(), reinterpret_cast<POINT*>(&Box), 2);
			Require(Mapped || !GetLastError(), "Splitter native rectangle mapping failed");
			return TPixelBounds{ Box.left, Box.top, Box.right - Box.left, Box.bottom - Box.top };
		};
		const auto ClientAfter = Client.GetNativeBounds().value(), SplitBounds = Divider.GetNativeBounds().value();
		const auto EdgeBounds = Edge.GetNativeBounds().value();
		Require(ClientAfter.Left == ClientBefore.Left + PixelStep && ClientAfter.Width == ClientBefore.Width - PixelStep &&
				EdgeBounds.Left + EdgeBounds.Width == SplitBounds.Left && SplitBounds.Left + SplitBounds.Width == ClientAfter.Left &&
				NativeBounds(Edge) == EdgeBounds && NativeBounds(Divider) == SplitBounds && NativeBounds(Client) == ClientAfter,
			"Splitter neighboring native geometry differs");
		auto& Grid = *F.Field_BoundInspector.Get();
		auto& Meter = *F.Field_Meter.Get();
		Require(Grid.GetTarget().Get() == &Meter && Grid.SelectRow("property:Level") && Grid.BeginEdit(), "Bound Target editor failed");
		dynamic_cast<TTextEdit&>(*Grid.GetEditControl()).SetText(L"70");
		const auto Changed = Root.Calls("Meter_OnLevelChange");
		Require(Grid.AcceptEdit(), "Bound Target acceptance failed");
		Require(Meter.GetLevel() == 70 && Grid.FindRow("property:Level")->Value == L"70" && Root.Calls("Meter_OnLevelChange") == Changed + 1 &&
				!Grid.HasPendingEdit(),
			"Bound Target result differs");
		auto& Rows = *F.Field_ApplicationRows.Get();
		Require(!Rows.GetTarget() && Rows.SelectRow("workbench:note") && Rows.BeginEdit(), "Application row editor failed");
		dynamic_cast<TTextEdit&>(*Rows.GetEditControl()).SetText(L"Session note");
		Require(Rows.AcceptEdit(), "Application row acceptance failed");
		Require(Rows.FindRow("workbench:note")->Value == L"Session note", "Application row value differs");
		const auto Captured = CaptureForm(Loaded, { {}, Components }).GetDocument();
		Require(Captured != SourceDocument, "Intentional runtime writes were not captured");
		std::puts("WORKBENCH_COMMANDS linked_local_native=1 action_propagation=1 splitter_commit=1 bound_acceptance=1 application_rows=separate");
	}

#include "checked_controls_verify.hpp"
#include "scrolling_verify.hpp"
#include "painted_verify.hpp"
#include "shape_image_verify.hpp"

	class TCatalogForm final : public TForm
	{
	public:
		explicit TCatalogForm(TConstructionKey Key)
			: TForm(Key)
		{
		}

		DclForm_Catalog::Fields FormFields;
	};

	// Loads the form that holds one component of every toolbox class through its
	// generated bindings. The form stays unrealized, so its browser controls start
	// no browser processes.
	void VerifyCatalog(TUiContext& Context, TApplication& App)
	{
		const auto Components = DclForm_Catalog::MakeComponentSet();
		const auto Adapter = DclForm_Catalog::MakeAdapter<TCatalogForm>();
		TCompiledFormLoadOptions Options;
		Options.RuntimeAdapter = &Adapter;
		const auto Document = ReadForm(DclForm_Catalog::GetSource(), Components->GetCatalog());
		auto Loaded = DclForm_Catalog::Load(Context, Options);
		Require(CaptureForm(Loaded, { {}, Components }).GetDocument() == Document, "Compiled catalog or linked frame differs from source");
		const auto& Data = Document.GetData();
		for (const auto& Node : Data.Nodes)
			Require(Loaded.GetReference(Node.Id).Get() != nullptr, "Catalog component missing after load");
		Require(dynamic_cast<TCatalogForm&>(Loaded.GetRoot()).GetName() == "Catalog", "Catalog root differs");
		Require(!App.GetLastException(), "Catalog load reported an application exception");
		std::printf("WORKBENCH_CATALOG components=%zu\n", Data.Nodes.size());
	}

	void Verify(TApplication& App, TLoadedForm& Loaded, const std::shared_ptr<const TFormComponentSet>& Components)
	{
		const TVerificationHostPolicy HostPolicy;
		auto& Root = dynamic_cast<TWorkbenchForm&>(Loaded.GetRoot());
		const auto SourceDocument = ReadForm(DclForm_ComponentWorkbench::GetSource(), Components->GetCatalog());
		std::set<std::string> Classes;
		for (const auto& N : SourceDocument.GetData().Nodes)
			Classes.emplace(N.Class);
		std::set<std::string> Registered;
		for (const auto& Binding : Components->GetBindings())
			Registered.emplace(Binding.Type->GetName());
		Require(Classes == Registered, "Exact component inventory differs");
		Require(SourceDocument.GetData().Version == 10, "Generated schema differs");
		Root.SetVisible(false);
		ApplicationRows(Root);
		Root.Realize();
		Require(!IsWindowVisible(Root.GetHandle()), "Hidden root became visible");
		HostPolicy.Check(Root.GetHandle());
		VerifyScrolling(Root, Loaded, Components->GetCatalog());
		VerifyScrollBar(Root, Loaded, Components->GetCatalog());
		VerifyPageScroller(Root, Loaded, Components->GetCatalog());
		VerifyScrollBarValues(Root, Loaded, Components->GetCatalog());
		VerifyEvents(Root, Loaded, SourceDocument, *Components);
		VerifyNative(Root);
		VerifyCurrentState(Root, Loaded, Components);
		VerifyCommandsAndGrid(Root, Loaded, SourceDocument, Components);
		VerifyCheckedControls(Root);
		VerifyRanges(Root, Loaded, Components);
		VerifyPaintedControls(Root, Loaded);
		VerifyShapeImage(Root, Loaded);
		VerifyMouseInput(Root);
		VerifyKeyboardInput(Root);
		auto& Combo = *Root.FormFields.Field_Mode.Get();
		Require(Combo.GetDropDownSizing() == TComboDropDownSizing::Rows && Combo.GetDropDownCount() == 8 &&
				SendMessageW(Combo.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 8,
			"Absent Combo row count did not load and realize as eight");
		const auto SelectionCalls = Root.Calls("Mode_OnSelectionChange"), EditCalls = Root.Calls("Mode_OnEditChange");
		const auto Configured = Combo.GetSelectedIndex(), Current = Combo.GetCurrentIndex();
		Combo.DropDownCount = 12;
		Require(Combo.GetDropDownCount() == 12 && SendMessageW(Combo.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 12 &&
				Combo.GetSelectedIndex() == Configured && Combo.GetCurrentIndex() == Current &&
				Root.Calls("Mode_OnSelectionChange") == SelectionCalls && Root.Calls("Mode_OnEditChange") == EditCalls,
			"Public Combo row-count edit changed selection or callbacks");
		Combo.SetDropDownHeight(187);
		Combo.DropDownSizing = TComboDropDownSizing::Height;
		Require(Combo.GetDropDownSizing() == TComboDropDownSizing::Height &&
				(GetWindowLongPtrW(Combo.GetHandle(), GWL_STYLE) & CBS_NOINTEGRALHEIGHT) && Combo.GetSelectedIndex() == Configured &&
				Combo.GetCurrentIndex() == Current && Root.Calls("Mode_OnSelectionChange") == SelectionCalls &&
				Root.Calls("Mode_OnEditChange") == EditCalls,
			"Public Combo sizing mode did not recreate quietly");
		const auto Captured = CaptureForm(Loaded, { {}, Components }).GetDocument();
		TFormLoadOptions Options;
		Options.Components = Components;
		Options.Mode = TConstructionMode::Design();
		const auto Json = WriteForm(Captured, Components->GetCatalog());
		const auto Parsed = ReadForm(Json, Components->GetCatalog());
		Require(Parsed == Captured && WriteForm(Parsed, Components->GetCatalog()) == Json, "Workbench JSON round trip differs");
		auto Design = LoadForm(Root.GetContext(), Parsed, Options);
		Require(
			Design.GetSource() == Captured && ReadForm(WriteForm(Design.GetSource(), Components->GetCatalog()), Components->GetCatalog()) == Captured,
			"Workbench Design source/JSON differs");
		for (const auto& N : Captured.GetData().Nodes)
		{
			auto& D = *Design.GetReference(N.Id).Get();
			auto& R = *Loaded.GetReference(N.Id).Get();
			Require(D.GetMode() == TCreationMode::Design && D.GetName() == N.Name && D.GetClassIdentity().GetName() == N.Class,
				"Design identity differs");
			for (const auto& P : N.Properties)
			{
				const auto* Property = Components->Describe(D).FindProperty(P.Name);
				Require(Property != nullptr, "Design property missing");
				const auto Actual = Property->Get(D), Expected = Property->Get(R);
				if (const auto* Ref = std::get_if<TComponentRef<TComponent>>(&Expected))
				{
					TComponent* Target = nullptr;
					if (Ref->Get())
					{
						const auto Found = std::find_if(Captured.GetData().Nodes.begin(), Captured.GetData().Nodes.end(),
							[&](const auto& Candidate)
							{
								return Loaded.GetReference(Candidate.Id).Get() == Ref->Get();
							});
						Require(Found != Captured.GetData().Nodes.end(), "Runtime reference outside document");
						Target = Design.GetReference(Found->Id).Get();
					}
					Require(std::get<TComponentRef<TComponent>>(Actual).Get() == Target, "Design reference mapping differs");
				}
				else
				{
					const bool Same = std::visit(
						[&](const auto& Value)
						{
							using T = std::decay_t<decltype(Value)>;
							if constexpr (std::is_same_v<T, TComponentRef<TComponent>>)
								return false;
							else
							{
								const auto* Other = std::get_if<T>(&Expected);
								return Other && Value == *Other;
							}
						},
						Actual);
					Require(Same, "Design persistent value differs");
				}
			}
			for (const auto& Child : N.Components)
				Require(Design.GetReference(Child).Get()->GetOwner() == &D, "Design ownership differs");
			if (N.HasParent)
				Require(dynamic_cast<TControl&>(D).GetParent() ==
						(N.Parent.Id ? dynamic_cast<TWinControl*>(Design.GetReference(*N.Parent.Id).Get()) : nullptr),
					"Design Parent differs");
		}
		for (const auto* Name : { "Features", "PrimaryRadio", "SecondaryRadio", "TriState", "RadioModes" })
		{
			const auto Node = std::find_if(Captured.GetData().Nodes.begin(), Captured.GetData().Nodes.end(),
				[&](const auto& N)
				{
					return N.Name == Name;
				});
			Require(Node != Captured.GetData().Nodes.end(), "Checked Design node missing");
			const auto& C = dynamic_cast<TControl&>(*Design.GetReference(Node->Id).Get());
			Require((C.GetFont() == TFontValue{ TExplicitFont{ L"Segoe UI", 600, 400, false, false, false } }),
				"Checked explicit font changed on reload");
		}
		std::puts("WORKBENCH_CHECKED_CODEC capture_json_design=exact symbols=preserved private_items=0");
		const auto ComboNode = std::find_if(Captured.GetData().Nodes.begin(), Captured.GetData().Nodes.end(),
			[](const auto& Node)
			{
				return Node.Name == "Mode";
			});
		Require(ComboNode != Captured.GetData().Nodes.end(), "Captured Combo missing");
		auto& DesignCombo = *Design.GetReference<TComboBox>(ComboNode->Id).Get();
		Require(DesignCombo.GetDropDownCount() == 12 && DesignCombo.GetDropDownSizing() == TComboDropDownSizing::Height &&
				DesignCombo.GetDropDownHeight() == 187 && !DesignCombo.HandleAllocated(),
			"Captured Combo sizing did not survive inert Design reload");
		std::puts("WORKBENCH_COMBO_ROWS absent_default=8 configured=12 native=12 quiet=1 capture_design=1 public_api=1");
		Require(Design.GetSource() == Captured && !Design.GetRoot().HandleAllocated(), "Design source/reload differs");
		Require(dynamic_cast<TForm&>(Design.GetRoot()).GetFont() == Root.GetFont(), "Captured font Design reload differs");
		auto& Grid = *GetFormComponent<TPropertyGrid>(Design.GetRoot(), "BoundInspector").Get();
		Grid.RefreshView();
		Require(Grid.FindRow("property:Level") && !Grid.BeginEdit(), "Design Target rows are not inert");
		for (const auto& N : Captured.GetData().Nodes)
			for (const auto& Event : N.Events)
				Require(Components->Describe(*Design.GetReference(N.Id).Get())
							.FindEvent(Event.Name)
							->Get(*Design.GetReference(N.Id).Get())
							.GetBindingKind() == TEventBindingKind::Empty,
					"Design reload bound a Runtime handler");
		auto& DesignRoot = dynamic_cast<TForm&>(Design.GetRoot());
		DesignRoot.SetVisible(false);
		DesignRoot.Realize();
		RECT Drop{};
		Require(SendMessageW(DesignCombo.GetHandle(), CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&Drop)) != FALSE,
			"Design Combo dropped rectangle unavailable");
		const auto DropExtent = DesignCombo.GetNativeBounds()->Height +
			LogicalToPixels(TLogicalSize{ 0, DesignCombo.GetDropDownHeight() }, *DesignCombo.GetWindowDpi()).Height;
		Require((GetWindowLongPtrW(DesignCombo.GetHandle(), GWL_STYLE) & CBS_NOINTEGRALHEIGHT) && Drop.bottom - Drop.top == DropExtent &&
				DesignCombo.GetDropDownCount() == 12,
			"Design recreation did not project the captured Combo height");
		std::puts("WORKBENCH_COMBO_HEIGHT mode=Height authored=187 native_extent=exact inactive_count=12 capture_design=1");
		DesignRoot.SetFont(TExplicitFont{ L"Segoe UI", 768, 700, false, false, false });
		std::size_t ParentFonts = 0;
		for (const auto& N : Captured.GetData().Nodes)
			for (const auto& P : N.Properties)
				if (P.Name == "Font" && std::holds_alternative<TParentFont>(std::get<TFontValue>(P.Value)))
				{
					++ParentFonts;
					Require(dynamic_cast<TControl&>(*Design.GetReference(N.Id).Get()).GetFont() == TFontValue{ TParentFont{} },
						"Saved parent font became explicit after reload");
				}
		for (const auto* Name : { "Features", "PrimaryRadio", "SecondaryRadio", "TriState", "RadioModes" })
		{
			const auto Node = std::find_if(Captured.GetData().Nodes.begin(), Captured.GetData().Nodes.end(),
				[&](const auto& N)
				{
					return N.Name == Name;
				});
			Require((dynamic_cast<TControl&>(*Design.GetReference(Node->Id).Get()).GetFont() ==
						TFontValue{ TExplicitFont{ L"Segoe UI", 600, 400, false, false, false } }),
				"Root font changed an explicit checked font");
		}
		auto* CheckedList = dynamic_cast<TCheckListBox*>(Root.FindComponent("CheckListSample"));
		auto* CheckGroup = dynamic_cast<TCheckGroup*>(Root.FindComponent("CheckGroupSample"));
		Require(CheckedList && CheckGroup, "Authored checked controls missing");
		Require(CheckedList->GetItems().GetCount() == 3 && CheckedList->GetItem(0) == CheckedList->GetItem(1) && CheckedList->GetItem(2).empty() &&
				CheckedList->GetCheckedIndices() == TIndexSet{ 1 } && CheckedList->GetGrayedIndices() == TIndexSet{ 2 } &&
				CheckedList->GetDisabledIndices() == TIndexSet{ 2 } && CheckedList->GetSelectedIndices() == TIndexSet{ 0 },
			"Authored checked list differs");
		Require(CheckGroup->GetItems() == CheckedList->GetItems() && CheckGroup->GetColumns() == 2 &&
				CheckGroup->GetCheckedIndices() == TIndexSet{ 1 } && CheckGroup->GetDisabledIndices() == TIndexSet{ 2 },
			"Authored check group differs");
		Require(ParentFonts != 0, "Saved inherited font inventory differs");
		Require(!IsWindowVisible(DesignRoot.GetHandle()), "Font reload proof showed its Design root");
		for (const auto* Name : { "Heading", "Notes", "Mode" })
		{
			const auto N = std::find_if(Captured.GetData().Nodes.begin(), Captured.GetData().Nodes.end(),
				[&](const auto& Node)
				{
					return Node.Name == Name;
				});
			Require(N != Captured.GetData().Nodes.end(), "Font reload control missing");
			auto& Control = dynamic_cast<TWinControl&>(*Design.GetReference(N->Id).Get());
			const auto Font = reinterpret_cast<HFONT>(SendMessageW(Control.GetHandle(), WM_GETFONT, 0, 0));
			LOGFONTW Description{};
			Require(Font && GetObjectW(Font, sizeof(Description), &Description) == sizeof(Description), "Reloaded native font missing");
			const auto Height = -static_cast<LONG>((768LL * Control.GetWindowDpi().value().GetValue() + 2304) / 4608);
			Require(Description.lfHeight == Height && Description.lfWeight == 700 && std::wstring_view(Description.lfFaceName) == L"Segoe UI",
				"Reloaded child did not follow the changed root font");
		}
		std::puts("WORKBENCH_FONT_RELOAD changed_root_points64=768 inheriting_native_controls=3 hidden=1");
		const auto Error = App.GetLastException();
		const auto Capture = GetCapture();
		const auto Visible = IsWindowVisible(Root.GetHandle());
		if (Error || Capture || Visible)
		{
			PrintException(Error);
			std::fprintf(stderr, "WORKBENCH_END app_error=%d capture=%p root=%p visible=%d active=%p\n", static_cast<bool>(Error), Capture,
				Root.GetHandle(), Visible, GetActiveWindow());
		}
		Require(!Error, "Hidden Runtime proof reported an application exception");
		Require(!Capture, "Hidden Runtime proof retained capture");
		Require(!Visible, "Hidden Runtime proof showed its root");
		for (const auto* Module : { L"dcl_runtime.dll", L"dcl_runtime_test.dll", L"dcl_meter_package.dll", L"dcl_meter_package_test.dll" })
			Require(!GetModuleHandleW(Module), "Static application loaded a DCL/package DLL");
		std::printf("WORKBENCH_STATIC checks=%u schema=%lld abi=%u capture=preserved design=inert visible=0\n", Checks,
			static_cast<long long>(SourceDocument.GetData().Version), DCL_PACKAGE_ABI_REVISION);
	}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR CommandLine, int ShowCommand)
{
	try
	{
		const bool VerifyOnly = std::wstring_view(CommandLine) == L"--verify";
		if (!VerifyOnly && *CommandLine)
			throw std::invalid_argument("Supported option: --verify");
		const auto Adapter = DclForm_ComponentWorkbench::MakeAdapter<TWorkbenchForm>();
		TUiContext Context;
		TApplication App(Context);
		App.StopOnException = VerifyOnly;
		TCompiledFormLoadOptions Options;
		Options.RuntimeAdapter = &Adapter;
		auto Loaded = DclForm_ComponentWorkbench::Load(Context, Options);
		if (VerifyOnly)
		{
			Verify(App, Loaded, DclForm_ComponentWorkbench::MakeComponentSet());
			VerifyCatalog(Context, App);
			return 0;
		}
		auto& Root = dynamic_cast<TWorkbenchForm&>(Loaded.GetRoot());
		ApplicationRows(Root);
		Root.Interactive = true;
		Root.Realize();
		MONITORINFO Monitor{ sizeof(Monitor) };
		if (!GetMonitorInfoW(MonitorFromWindow(Root.GetHandle(), MONITOR_DEFAULTTONEAREST), &Monitor))
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Read application work area");
		RECT Outer{}, Client{};
		if (!GetWindowRect(Root.GetHandle(), &Outer) || !GetClientRect(Root.GetHandle(), &Client))
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Read application frame");
		const auto Requested = std::get<TFormGeometry>(Root.GetGeometry());
		const auto Fit = DclWorkbench::FitClientToWorkArea(Requested.ClientSize,
			{ Monitor.rcWork.right - Monitor.rcWork.left, Monitor.rcWork.bottom - Monitor.rcWork.top },
			{ Outer.right - Outer.left - Client.right, Outer.bottom - Outer.top - Client.bottom }, *Root.GetWindowDpi());
		Root.SetGeometry(TFormGeometry{ { Monitor.rcWork.left, Monitor.rcWork.top }, Fit });
		Root.Show(ShowCommand);
		const auto Result = App.Run(Root);
		if (auto Error = App.GetLastException())
			std::rethrow_exception(Error);
		return Result;
	}
	catch (const std::exception& Error)
	{
		std::fprintf(stderr, "Component Workbench: %s\n", Error.what());
		if (const auto* Load = dynamic_cast<const TFormLoadError*>(&Error))
		{
			const auto& Diagnostic = Load->GetDiagnostic();
			std::fprintf(stderr, "Load phase %d at %s\n", static_cast<int>(Diagnostic.Phase), Diagnostic.Path.c_str());
			PrintException(Diagnostic.Cause);
		}
		return 1;
	}
}
