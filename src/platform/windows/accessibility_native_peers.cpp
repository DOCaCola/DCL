#include "action_band_access.hpp"
#include <dcl/windows_ribbon.hpp>
#include "control_access.hpp"
#include <dcl/windows_button_groups.hpp>
#include "text_controls_access.hpp"
#include "data_grid_access.hpp"
#include <map>
#include <unordered_map>
#include <wrl/client.h>
#include <oleacc.h>
#include <dcl/windows_color_lists.hpp>
#include "color_editor_values.hpp"
#include "accessibility_native_peers.hpp"
#include "accessibility_grid_parts.hpp"
#include "scrolling_access.hpp"
#include "pager_access.hpp"
#include <dcl/windows_graphics.hpp>
#include "check_access.hpp"
#include <dcl/windows_edits.hpp>
#include <dcl/windows_modern.hpp>
#include <dcl/windows_tabs.hpp>
#include <dcl/windows_pickers.hpp>
#include "edit_access.hpp"
#include "graphic_access.hpp"
#include "range_access.hpp"
#include "date_picker_access.hpp"
#include "month_calendar_access.hpp"
#include <chrono>
#include "utf_conversion.hpp"
#include <dcl/windows_accessibility.hpp>
#include "accessibility_native.hpp"
#include "accessibility_native_list.hpp"
#include "accessibility_native_status.hpp"
#include "accessibility_native_toolbar.hpp"
#include "accessibility_native_list_view.hpp"
#include "accessibility_native_combo.hpp"
#include "accessibility_native_tree.hpp"
#include "accessibility_native_pages.hpp"
#include "accessibility_native_property_grid.hpp"
#include "tree_scroll.hpp"
#include "native_font_access.hpp"
#include "caption_text.hpp"
#include "hint_text.hpp"
#include "form_mnemonics.hpp"
#include "../../core/accessibility_access.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_layout.hpp>
#include <dcl/windows_actions.hpp>
#include <algorithm>
#include <cmath>
#include <system_error>

namespace Dcl::Detail
{
#include "accessibility_text_controls.inc"
	std::wstring MenuShortcutText(const TShortcut&);

	int AccessibleRowIndex(std::wstring_view Text)
	{
		if (Text.empty() || (Text.size() > 1 && Text.front() == L'0'))
			return -1;
		int Index = 0;
		for (const wchar_t Ch : Text)
		{
			if (Ch < L'0' || Ch > L'9' || Index > (INT_MAX - (Ch - L'0')) / 10)
				return -1;
			Index = Index * 10 + Ch - L'0';
		}
		return Index;
	}

	std::wstring DefaultHeaderName(HWND Window)
	{
		// A painted heading has no header window. Query an empty message-only
		// header once for the same localized class name as a native list.
		if (!Window)
		{
			struct THeader
			{
				HWND Handle = CreateWindowExW(0, WC_HEADERW, L"", WS_CHILD, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);

				~THeader()
				{
					if (Handle)
						DestroyWindow(Handle);
				}
			} Header;

			if (!Header.Handle)
				throw std::system_error(GetLastError(), std::system_category(), "Create accessible header");
			return DefaultHeaderName(Header.Handle);
		}
		// Ask the header class directly so WM_GETOBJECT does not re-enter this provider.
		const auto Procedure = reinterpret_cast<WNDPROC>(GetClassLongPtrW(Window, GCLP_WNDPROC));
		const auto Object = CallWindowProcW(Procedure, Window, WM_GETOBJECT, 0, OBJID_CLIENT);
		Microsoft::WRL::ComPtr<IAccessible> Native;
		if (Object && SUCCEEDED(ObjectFromLresult(Object, IID_IAccessible, 0, reinterpret_cast<void**>(Native.GetAddressOf()))))
		{
			VARIANT Self{};
			Self.vt = VT_I4;
			Self.lVal = CHILDID_SELF;
			BSTR Text{};
			Native->get_accName(Self, &Text);
			if (Text)
			{
				struct TFreeName
				{
					BSTR Value;

					~TFreeName()
					{
						SysFreeString(Value);
					}
				} Hold{ Text };

				return std::wstring(Text, SysStringLen(Text));
			}
		}
		wchar_t Role[256]{};
		GetRoleTextW(ROLE_SYSTEM_COLUMNHEADER, Role, static_cast<UINT>(std::size(Role)));
		return Role;
	}

	std::wstring AccessibleHint(const TControl& Control)
	{
		return std::wstring(SplitHint(TNativeAccessibilityAccess::PresentedHint(Control)).Short);
	}

	std::wstring AccessibleCaption(std::wstring_view Caption, bool MenuCaption)
	{
		return ParseCaption(Caption, MenuCaption).Text;
	}

	namespace
	{
		void RequireGeometry(BOOL Result, const char* Operation)
		{
			if (!Result)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), Operation);
		}

		const TWinControl& DialogRoot(const TWinControl& C)
		{
			auto* Root = &C;
			while (Root->GetParent())
				Root = Root->GetParent();
			return *Root;
		}

		void PublishDialogKeys(TWinControl& C)
		{
			if (TAccessibilityAccess::Binding(C) && C.HandleAllocated() && (GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & WS_TABSTOP))
				TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			for (std::size_t I = 0; I < C.GetControlCount(); ++I)
				if (auto* Child = TControlAccess::Window(C.GetControl(I)))
					PublishDialogKeys(*Child);
		}
	}

	void NativeAccessibleDialogChanged(TControl& Source)
	{
		if (!TAccessibilityAccess::HasBindingsOnThread())
			return;
		auto* Native = TControlAccess::Window(Source);
		if (Source.GetMode() != TCreationMode::Runtime || !Native || !Native->HandleAllocated())
			return;
		auto& Root = const_cast<TWinControl&>(DialogRoot(*Native));
		TAccessiblePublicationBatch Publication(Source.GetContext());
		PublishDialogKeys(Root);
	}

	void NativeAccessibleSubtreeChanged(TWinControl& Source)
	{
		if (!TAccessibilityAccess::HasBindingsOnThread())
			return;
		if (Source.GetMode() != TCreationMode::Runtime)
			return;
		TAccessiblePublicationBatch Publication(Source.GetContext());
		const TComponentRef<TWinControl> Self(Source);
		TNativeAccessibilityAccess::PhysicalChanged(Source, TAccessibleChangeKind::State);
		for (std::size_t I = 0; Self && I < Source.GetControlCount(); ++I)
			if (auto* Child = TControlAccess::Window(Source.GetControl(I)))
				NativeAccessibleSubtreeChanged(*Child);
	}

	namespace
	{
		TAccessibleSnapshot ReadNativeAccessibleWindow(HWND Window, TAccessibleSnapshot S)
		{
			S.Visible = IsWindowVisible(Window) != FALSE;
			S.Focused = GetFocus() == Window;
			RECT Bounds{};
			RequireGeometry(GetWindowRect(Window, &Bounds), "GetWindowRect accessibility");
			for (auto Current = Window;;)
			{
				if (!IsWindowEnabled(Current))
					S.Enabled = false;
				if (!(GetWindowLongPtrW(Current, GWL_STYLE) & WS_CHILD))
					break;
				Current = ::GetParent(Current);
				RECT Client{};
				RequireGeometry(GetClientRect(Current, &Client), "GetClientRect accessibility");
				POINT Origin{};
				RequireGeometry(ClientToScreen(Current, &Origin), "ClientToScreen accessibility");
				OffsetRect(&Client, Origin.x, Origin.y);
				RECT Clipped{};
				IntersectRect(&Clipped, &Bounds, &Client);
				Bounds = Clipped;
			}
			S.Offscreen = !S.Visible || IsIconic(GetAncestor(Window, GA_ROOT)) || IsRectEmpty(&Bounds);
			S.Bounds = { static_cast<double>(Bounds.left), static_cast<double>(Bounds.top), static_cast<double>(Bounds.right) - Bounds.left,
				static_cast<double>(Bounds.bottom) - Bounds.top };
			return S;
		}
	}

	TAccessibleSnapshot ReadNativeAccessibleControl(const TWinControl& C, TAccessibleRole Role, bool Caption, bool Focusable, bool MnemonicRoute)
	{
		TAccessibleSnapshot S;
		S.Role = Role;
		S.Patterns = { TAccessiblePattern::Legacy };
		S.HelpText = AccessibleHint(C);
		if (Caption)
		{
			auto Parsed = ParseCaption(C.GetCaption());
			S.Name = std::move(Parsed.Text);
			if (const auto Key = MnemonicRoute ? TFormMnemonicAccess::CaptionKey(C) : 0)
			{
				S.AccessKey = L"Alt+";
				S.AccessKey.push_back(static_cast<wchar_t>(Key));
			}
		}
		S.Enabled = C.GetEnabled();
		for (auto* Parent = C.GetParent(); Parent; Parent = Parent->GetParent())
			if (!Parent->GetEnabled())
				S.Enabled = false;
		const auto Window = C.GetHandle();
		if (!Window)
			return S;
		S.Focusable = Focusable && (GetWindowLongPtrW(Window, GWL_STYLE) & WS_TABSTOP) != 0 && TNativeAccessibilityAccess::CanFocus(C);
		return ReadNativeAccessibleWindow(Window, std::move(S));
	}

	std::vector<TAccessibleReference> NativeAccessibleChildren(const TWinControl& C)
	{
		std::vector<TAccessibleReference> Result;
		if (C.HandleAllocated())
			for (std::size_t I = 0; I < C.GetControlCount(); ++I)
			{
				auto& Child = C.GetControl(I);
				if (Child.GetClassIdentity().IsA(TGraphicControl::StaticIdentity()))
					Result.push_back({ TComponentRef<TComponent>(Child), 0 });
			}
		for (std::size_t I = 0; I < C.GetControlCount(); ++I)
		{
			auto& Child = C.GetControl(I);
			if (const auto* Native = TControlAccess::Window(Child); Native && Native->HandleAllocated())
			{
				TComponentRef<TComponent> Reference(Child);
				if (Reference)
					Result.push_back({ std::move(Reference), 0 });
			}
		}
		return Result;
	}

	namespace
	{
		class TNativePassivePeer : public TWinControlAccessiblePeer
		{
		public:
			TNativePassivePeer(TWinControl& C, TAccessibleRole Role, bool Focusable = false, bool Caption = true, bool MnemonicRoute = false)
				: TWinControlAccessiblePeer(C, Role, Focusable, Caption, MnemonicRoute)
			{
			}
		};

		class TNativeLabelPeer final : public TNativePassivePeer
		{
		public:
			explicit TNativeLabelPeer(TLabel& Label)
				: TNativePassivePeer(Label, TAccessibleRole::Text, false, true, true)
			{
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
			{
				auto State = TNativePassivePeer::ReadState(Id);
				const auto& Label = static_cast<const TLabel&>(GetControl(Id));
				if (!Label.GetShowAccelChar())
					State.Name = Label.GetCaption();
				return State;
			}
		};

		class TPickerPeer : public TNativePassivePeer
		{
		public:
			TPickerPeer(TWinControl& C, TAccessibleRole Role)
				: TNativePassivePeer(C, Role, true, false)
			{
			}

			TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
			{
				auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
				if (GetControl(Id).GetMode() == TCreationMode::Runtime)
				{
					Patterns.Add(TAccessiblePattern::Value);
				}
				return Patterns;
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
			{
				auto State = TNativePassivePeer::ReadState(Part);
				State.ReadOnly = true;
				return State;
			}
		};

		class TColorListPeer final : public TPickerPeer
		{
		public:
			TColorListPeer(TCustomColorList& Colors, TAccessibleRole Role)
				: TPickerPeer(Colors, Role)
			{
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
			{
				auto State = TPickerPeer::ReadState(Part);
				const auto Selected = static_cast<TCustomColorList&>(GetControl(Part)).GetSelected();
				if (auto* R = std::get_if<TRgbColor>(&Selected))
					State.Value = ColorRgbText(*R);
				else if (auto* S = std::get_if<TSystemColor>(&Selected))
					State.Value = ColorRoleChoices[static_cast<std::size_t>(*S)].Label;
				else
					State.Value = L"Parent";
				return State;
			}
		};

		class TComboExPeer final : public TPickerPeer
		{
		public:
			explicit TComboExPeer(TComboBoxEx& Combo)
				: TPickerPeer(Combo, TAccessibleRole::ComboBox)
			{
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
			{
				auto State = TPickerPeer::ReadState(Part);
				State.Value = static_cast<TComboBoxEx&>(GetControl(Part)).GetEditText();
				return State;
			}
		};

#include "accessibility_edit_family.inc"
#include "accessibility_graphic_peer.inc"
#include "accessibility_scrolling_peer.inc"

		class TNativePagerPeer final : public TNativePassivePeer
		{
		public:
			explicit TNativePagerPeer(TPageScroller& C)
				: TNativePassivePeer(C, TAccessibleRole::Pane)
				, Pager_(C)
			{
			}

			TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
			{
				auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
				if (GetControl(Id).GetMode() == TCreationMode::Runtime)
				{
					Patterns.Add(TAccessiblePattern::Scroll);
				}
				return Patterns;
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
			{
				auto Result = TNativePassivePeer::ReadState(Part);
				auto& C = *Pager_.Get();
				if (C.GetMode() == TCreationMode::Runtime)
				{
					Result.Scroll = TPagerAccess::AccessibleScroll(C);
				}
				return Result;
			}

			void Execute(const TAccessibleRequest& Request) override
			{
				(void)GetControl(Request.Part);
				TPagerAccess::ExecuteAccessible(*Pager_.Get(), Request);
			}

		private:
			TComponentRef<TPageScroller> Pager_;
		};

#include "accessibility_native_status_peers.inc"
#include "accessibility_native_toolbar_peers.inc"

		class TNativeSplitterPeer final : public TNativePassivePeer
		{
		public:
			explicit TNativeSplitterPeer(TSplitter& C)
				: TNativePassivePeer(C, TAccessibleRole::Pane, true, false)
			{
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
			{
				auto State = TNativePassivePeer::ReadState(Part);
				State.Description = L"Resize adjacent panes.";
				return State;
			}
		};

		class TNativeButtonPeer final : public TNativePassivePeer
		{
		public:
			explicit TNativeButtonPeer(TButton& C)
				: TNativePassivePeer(C, TAccessibleRole::Button, true, true, true)
				, Button_(C)
			{
			}

			TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
			{
				if (GetControl(Id).GetMode() == TCreationMode::Runtime)
					return { TAccessiblePattern::Legacy, TAccessiblePattern::Invoke };
				return TWinControlAccessiblePeer::GetPatterns(Id);
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
			{
				auto* C = Button_.Get();
				if (!C || Part)
					throw std::out_of_range("The accessible Button is unavailable.");
				auto S = ReadNativeAccessibleControl(*C, TAccessibleRole::Button, false, true);
				if (C->HandleAllocated())
				{
					const auto View = NativeAccessibleButtonRead(*C);
					auto Parsed = ParseCaption(View.Caption);
					S.Name = std::move(Parsed.Text);
					S.KeyboardShortcut = View.Shortcut;
					if (C->GetMode() == TCreationMode::Runtime && C->GetParent())
						if (const auto Key = TFormMnemonicAccess::CaptionKey(*C))
						{
							S.AccessKey = L"Alt+";
							S.AccessKey.push_back(Key);
						}
					if (S.AccessKey.empty() && C->GetMode() == TCreationMode::Runtime &&
						(GetWindowLongPtrW(C->GetHandle(), GWL_STYLE) & WS_TABSTOP) != 0)
						if (const auto Key = TFormMnemonicAccess::AccessKey(*C))
						{
							S.AccessKey = L"Alt+";
							S.AccessKey.push_back(Key);
						}
				}
				else
					S = TNativePassivePeer::ReadState(Part);
				if (C->GetStyle() == TButtonStyle::CommandLink)
				{
					S.Description = C->GetCommandLinkHint();
					if (S.HelpText.empty())
						S.HelpText = S.Description;
				}
				return S;
			}

			void Execute(const TAccessibleRequest& R) override
			{
				auto* C = Button_.Get();
				if (!C || R.Part)
					throw std::out_of_range("The accessible Button is unavailable.");
				if (R.Operation != TAccessibleOperation::Invoke || !std::holds_alternative<std::monostate>(R.Argument))
					throw std::invalid_argument("The accessible Button operation is unsupported.");
				if (C->GetMode() != TCreationMode::Runtime || !C->HandleAllocated() || !Read(0).Enabled)
					throw std::logic_error("The accessible Button cannot be invoked.");
				SendMessageW(C->GetHandle(), BM_CLICK, 0, 0);
			}

		private:
			TComponentRef<TButton> Button_;
		};

		struct TNativeEditScroll
		{
			int First = 0, Last = 0, Page = 1, Lines = 1;
		};

		TNativeEditScroll ReadNativeEditScroll(TComponentRef<TTextEdit> Owner)
		{
			const auto& C = *Owner.Get();
			const auto Window = C.GetHandle();
			const auto Native = TNativeAccessibilityAccess::Generation(C), Meaning = TNativeAccessibilityAccess::Meaning(C);
			const auto Send = [&](UINT Message, WPARAM W = 0, LPARAM L = 0)
			{
				const auto Result = SendMessageW(Window, Message, W, L);
				const auto* Live = Owner.Get();
				if (!Live || Live->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*Live) != Native ||
					TNativeAccessibilityAccess::Meaning(*Live) != Meaning)
					throw std::logic_error("Accessible Edit metrics were superseded.");
				return Result;
			};
			const auto Lines = static_cast<int>(Send(EM_GETLINECOUNT));
			const auto First = static_cast<int>(Send(EM_GETFIRSTVISIBLELINE));
			RECT Format{};
			Send(EM_GETRECT, 0, reinterpret_cast<LPARAM>(&Format));
			const auto Dc = GetDC(Window);
			RequireGeometry(Dc != nullptr, "GetDC accessible edit");

			struct TDc
			{
				HWND Window;
				HDC Dc;

				~TDc()
				{
					if (!ReleaseDC(Window, Dc))
						std::terminate();
				}
			} Release{ Window, Dc };

			TNativeDcState Saved(Dc);
			auto Font = TNativeFontAccess::Select(C, Dc);
			TEXTMETRICW Metrics{};
			RequireGeometry(GetTextMetricsW(Dc, &Metrics), "GetTextMetrics accessible edit");
			if (Lines < 1 || First < 0 || Metrics.tmHeight < 1)
				throw std::runtime_error("Invalid native edit scroll metrics.");
			const int Page = (std::max)(1, static_cast<int>((Format.bottom - Format.top) / Metrics.tmHeight));
			return { First, (std::max)(0, Lines - Page), Page, Lines };
		}

		class TNativeEditPeer final : public TNativePassivePeer
		{
		public:
			explicit TNativeEditPeer(TTextEdit& C)
				: TNativePassivePeer(C, TAccessibleRole::Edit, true, false)
				, Edit_(C)
			{
			}

			TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
			{
				auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
				const auto& C = *Edit_.Get();
				if (C.GetMode() == TCreationMode::Runtime && (C.GetMultiline() || !C.GetPasswordChar()))
					Patterns.Add(C.GetMultiline() ? TAccessiblePattern::Scroll : TAccessiblePattern::Value);
				return Patterns;
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
			{
				auto S = TNativePassivePeer::ReadState(Part);
				const auto& C = *Edit_.Get();
				S.ReadOnly = C.GetReadOnly() || (C.HandleAllocated() && (GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & ES_READONLY) != 0);
				if (!C.GetMultiline() && C.GetPasswordChar())
				{
					S.Password = true;
					return S;
				}
				S.Value = C.GetEditText();
				if (C.GetMode() == TCreationMode::Runtime && C.GetMultiline())
				{
					S.Scroll = TAccessibleScroll{};
					if (C.HandleAllocated())
					{
						const auto Info = ReadNativeEditScroll(Edit_);
						if (Info.Last > 0)
						{
							S.Scroll->VerticalScrollable = true;
							S.Scroll->VerticalPercent = 100.0 * std::clamp(Info.First, 0, Info.Last) / Info.Last;
							S.Scroll->VerticalViewSize = (std::min)(100.0, 100.0 * Info.Page / Info.Lines);
						}
					}
				}
				return S;
			}

			void Execute(const TAccessibleRequest& R) override
			{
				auto* C = Edit_.Get();
				if (!C || R.Part)
					throw std::out_of_range("The accessible Edit is unavailable.");
				if (C->GetMode() != TCreationMode::Runtime || !C->HandleAllocated())
					throw std::logic_error("The accessible Edit cannot accept input.");
				const auto State = Read(0);
				if (!State.Enabled)
					throw std::logic_error("The accessible Edit is disabled.");
				if (R.Operation == TAccessibleOperation::SetValue)
				{
					const auto* Text = std::get_if<std::wstring>(&R.Argument);
					if (!Text)
						throw std::invalid_argument("Edit SetValue requires text.");
					if (!State.Patterns.Contains(TAccessiblePattern::Value) || State.ReadOnly)
						throw std::logic_error("The accessible Edit value is not writable.");
					C->SetText(*Text);
					return;
				}
				if (!State.Patterns.Contains(TAccessiblePattern::Scroll))
					throw std::logic_error("The Edit has no Scroll pattern.");
				const auto Info = ReadNativeEditScroll(Edit_);
				std::int64_t Target = Info.First;
				if (R.Operation == TAccessibleOperation::Scroll)
				{
					const auto* Amount = std::get_if<TAccessibleScrollRequest>(&R.Argument);
					if (!Amount)
						throw std::invalid_argument("Edit Scroll requires scroll amounts.");
					if (Amount->Horizontal != TAccessibleScrollAmount::None ||
						(Amount->Vertical != TAccessibleScrollAmount::None && !State.Scroll->VerticalScrollable))
						throw std::logic_error("The Edit axis cannot scroll.");
					switch (Amount->Vertical)
					{
						case TAccessibleScrollAmount::LargeDecrement:
							Target -= Info.Page;
							break;
						case TAccessibleScrollAmount::SmallDecrement:
							--Target;
							break;
						case TAccessibleScrollAmount::None:
							break;
						case TAccessibleScrollAmount::LargeIncrement:
							Target += Info.Page;
							break;
						case TAccessibleScrollAmount::SmallIncrement:
							++Target;
							break;
						default:
							throw std::invalid_argument("Invalid Edit scroll amount.");
					}
				}
				else if (R.Operation == TAccessibleOperation::SetScrollPercent)
				{
					const auto* Percent = std::get_if<TAccessibleScrollPercent>(&R.Argument);
					if (!Percent || !std::isfinite(Percent->Horizontal) || !std::isfinite(Percent->Vertical) ||
						(Percent->Horizontal != -1 && (Percent->Horizontal < 0 || Percent->Horizontal > 100)) ||
						(Percent->Vertical != -1 && (Percent->Vertical < 0 || Percent->Vertical > 100)))
						throw std::invalid_argument("Invalid Edit scroll percentage.");
					if (Percent->Horizontal != -1 || (Percent->Vertical != -1 && !State.Scroll->VerticalScrollable))
						throw std::logic_error("The Edit axis cannot scroll.");
					if (Percent->Vertical != -1)
						Target = std::llround(Percent->Vertical * Info.Last / 100.0);
				}
				else
					throw std::invalid_argument("The accessible Edit operation is unsupported.");
				Target = std::clamp(Target, std::int64_t{ 0 }, static_cast<std::int64_t>(Info.Last));
				if (Target != Info.First && !SendMessageW(C->GetHandle(), EM_LINESCROLL, 0, static_cast<LPARAM>(Target) - Info.First))
					throw std::runtime_error("Native accessible Edit scrolling failed.");
			}

		private:
			TComponentRef<TTextEdit> Edit_;
		};

#include "accessibility_native_list_peers.inc"
#include "accessibility_native_list_view_peers.inc"
#include "accessibility_native_combo_peers.inc"
#include "accessibility_native_tree_peers.inc"
#include "accessibility_native_pages_peers.inc"
#include "accessibility_native_check_peers.inc"
#include "accessibility_native_range_peers.inc"
#include "accessibility_date_picker_peer.inc"
#include "accessibility_calendar_peer.inc"
#include "accessibility_data_grid.inc"
#include "accessibility_calendar_view.inc"
#include "accessibility_native_property_grid_peers.inc"
	}

#include "accessibility_tab_control.inc"
#include "accessibility_button_list.inc"
#include "accessibility_action_band.inc"
}

namespace Dcl
{
	TWinControlAccessiblePeer::TWinControlAccessiblePeer(TWinControl& C, TAccessibleRole Role, bool Focusable, bool Caption, bool MnemonicRoute)
		: TAccessiblePeer(C)
		, Owner_(C)
		, Role_(Role)
		, Focusable_(Focusable)
		, Caption_(Caption)
		, MnemonicRoute_(MnemonicRoute)
	{
	}

	TWinControlAccessiblePeer::~TWinControlAccessiblePeer() = default;

	TWinControl& TWinControlAccessiblePeer::GetControl(TAccessiblePartId Part) const
	{
		if (!Owner_ || Part)
			throw std::out_of_range("The accessible control part is unavailable.");
		auto& C = *Owner_.Get();
		C.GetContext().CheckThread();
		return C;
	}

	TAccessiblePatternSet TWinControlAccessiblePeer::GetPatterns(TAccessiblePartId Part) const
	{
		const auto& C = GetControl(Part);
		if (C.GetMode() == TCreationMode::Runtime && Detail::TCheckAccess::HasRadios(C))
			return { TAccessiblePattern::Legacy, TAccessiblePattern::Selection };
		return { TAccessiblePattern::Legacy };
	}

	TAccessibleSnapshot TWinControlAccessiblePeer::ReadState(TAccessiblePartId Part) const
	{
		const auto& C = GetControl(Part);
		auto S = Detail::ReadNativeAccessibleControl(C, Role_, Caption_, Focusable_, MnemonicRoute_);
		if (S.AccessKey.empty() && Focusable_ && C.GetMode() == TCreationMode::Runtime && C.HandleAllocated() &&
			(GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & WS_TABSTOP) != 0)
		{
			if (auto Key = Detail::TFormMnemonicAccess::AccessKey(C))
			{
				CharUpperBuffW(&Key, 1);
				S.AccessKey = L"Alt+";
				S.AccessKey.push_back(Key);
			}
		}
		return S;
	}

	std::vector<TAccessibleReference> TWinControlAccessiblePeer::Children(TAccessiblePartId Part) const
	{
		return Detail::NativeAccessibleChildren(GetControl(Part));
	}

	std::optional<TAccessibleReference> TWinControlAccessiblePeer::Parent(TAccessiblePartId Part) const
	{
		if (auto* P = GetControl(Part).GetParent())
			return TAccessibleReference{ TComponentRef<TComponent>(*P), 0 };
		return {};
	}

	std::vector<TAccessibleReference> TWinControlAccessiblePeer::Selection(TAccessiblePartId Part) const
	{
		return Detail::TCheckAccess::RadioSelection(GetControl(Part));
	}

	void TWinControlAccessiblePeer::Execute(const TAccessibleRequest& Request)
	{
		auto& C = GetControl(Request.Part);
		if (Request.Operation != TAccessibleOperation::FocusInternal)
			throw std::logic_error("A passive accessible control has no class operation.");
		if (!std::holds_alternative<std::monostate>(Request.Argument))
			throw std::invalid_argument("Window focus requires no argument.");
		if (!Focusable_ || !Detail::TNativeAccessibilityAccess::CanFocus(C))
			throw std::logic_error("The accessible window cannot take focus.");
		const TComponentRef<TWinControl> Target(C);
		Detail::TNativeAccessibilityAccess::FocusNative(C, C.GetHandle());
		if (auto* Current = Target.Get())
			Detail::TScrollingAccess::RevealAncestors(*Current);
	}

	std::unique_ptr<TAccessiblePeer> TGraphicControl::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TGraphicAccessiblePeer>(*this, GraphicRole_);
	}

	std::unique_ptr<TAccessiblePeer> TCustomControl::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativePassivePeer>(*this, TAccessibleRole::Pane, true);
	}

	std::unique_ptr<TAccessiblePeer> TToolBar::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeToolbarPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TToolBarButton::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeToolbarItemPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TStatusBar::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeStatusPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TSplitter::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeSplitterPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TPropertyGrid::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativePropertyGridPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TButton::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeButtonPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TCheckBox::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeCheckPeer>(*this, false);
	}

	std::unique_ptr<TAccessiblePeer> TRadioButton::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeCheckPeer>(*this, true);
	}

	std::unique_ptr<TAccessiblePeer> TGroupBox::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativePassivePeer>(*this, TAccessibleRole::Group, false, true, true);
	}

	std::unique_ptr<TAccessiblePeer> TRadioGroup::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeChoiceGroupPeer<TRadioGroup>>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TCheckGroup::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeChoiceGroupPeer<TCheckGroup>>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TTrackBar::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeRangePeer>(*this, TAccessibleRole::Slider, true);
	}

	std::unique_ptr<TAccessiblePeer> TProgressBar::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeRangePeer>(*this, TAccessibleRole::ProgressBar, false);
	}

	std::unique_ptr<TAccessiblePeer> TUpDown::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeRangePeer>(*this, TAccessibleRole::Spinner, false);
	}

	std::unique_ptr<TAccessiblePeer> TRibbonGroup::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TRibbonGroupPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TCustomActionBar::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TActionBarPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TCustomButtonList::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TButtonListPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TDrawGrid::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TDrawGridPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TCalendarView::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TCalendarViewPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TMonthCalendar::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TCalendarPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TDateTimePicker::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TDatePickerPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TScrollBar::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeRangePeer>(*this, TAccessibleRole::ScrollBar, true);
	}

	std::unique_ptr<TAccessiblePeer> TCustomEditBox::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TEditFamilyPeer<TCustomEditBox>>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TSearchBox::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TEditButtonPeer<TSearchBox>>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TPathEdit::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TEditButtonPeer<TPathEdit>>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TLinkLabel::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TLinkPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TRichEdit::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TRichEditPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TCustomColorList::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TColorListPeer>(
			*this, IsList() ? TAccessibleRole::List : TAccessibleRole::ComboBox);
	}

	std::unique_ptr<TAccessiblePeer> TComboBoxEx::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TComboExPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TIPAddress::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TEditFamilyPeer<TIPAddress>>(*this);
	}

	std::unique_ptr<TAccessiblePeer> THotKey::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TEditFamilyPeer<THotKey>>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TTextEdit::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeEditPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TListBox::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeListPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TListView::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeListViewPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TComboBox::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeComboPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TTreeView::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeTreePeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TTreeNode::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeTreeNodePeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TNotebook::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativePassivePeer>(*this, TAccessibleRole::Pane);
	}

	std::unique_ptr<TAccessiblePeer> TPage::CreateAccessibilityPeer()
	{
		if (const auto Book = GetPageControl(); Book && Book.Get()->HasPageTabs())
			return TTabSheet::CreateAccessibilityPeer();
		return TCustomControl::CreateAccessibilityPeer();
	}

	std::unique_ptr<TAccessiblePeer> TTabControl::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeTabControlPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TPageControl::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativePagePeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TTabSheet::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeTabSheetPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TForm::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeScrollingPeer>(*this, TAccessibleRole::Window, true);
	}

	std::unique_ptr<TAccessiblePeer> TScrollBox::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeScrollingPeer>(*this, TAccessibleRole::Pane);
	}

	std::unique_ptr<TAccessiblePeer> TPageScroller::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativePagerPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TPanel::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativePassivePeer>(*this, TAccessibleRole::Pane);
	}

	std::unique_ptr<TAccessiblePeer> TLabel::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TNativeLabelPeer>(*this);
	}
}
