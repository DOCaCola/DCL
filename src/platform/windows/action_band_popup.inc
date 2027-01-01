namespace Detail
{
	namespace
	{
		TActionMainMenuBar* MainMenuBar(TWinControl* Menu)
		{
			return Menu && Menu->GetClassIdentity().IsA(TActionMainMenuBar::StaticIdentity()) ? static_cast<TActionMainMenuBar*>(Menu) : nullptr;
		}
	}

	struct TActionPopupLoop;
	thread_local TActionPopupLoop* ActiveActionPopup = nullptr;

	struct TActionPopupLoop
	{
		struct TLevel
		{
			TComponentPtr<TForm> Form;
			TComponentRef<TCustomActionBar> View;
		};

		TComponentRef<TForm> Target;
		TComponentRef<TCustomActionBar> Heading;
		TComponentRef<TActionClientItem> Chosen;
		TComponentRef<TAction> ChosenAction;
		std::function<bool()> ChosenCommand;
		// A heading press may finish in a different window of the same menu.
		TComponentRef<TActionClientItem> PressedHeading;
		bool CloseOnHeadingRelease = false;
		std::vector<TLevel> Levels;
		bool Editing = false;
		bool Done = false;
		// The dropdowns show the mnemonic underlines: their menu was opened or used
		// from the keyboard.
		bool Keyboard = false;

		explicit TActionPopupLoop(TForm& Form, TCustomActionBar* Bar)
			: Target(Form)
			, Heading(Bar ? TComponentRef<TCustomActionBar>(*Bar) : TComponentRef<TCustomActionBar>{})
			, Keyboard(Bar && Bar->View_->KeyboardMenu)
		{
		}

		void Stop()
		{
			// A sent message can end tracking while GetMessage is still waiting for a queued message.
			if (!std::exchange(Done, true) && !PostThreadMessageW(GetCurrentThreadId(), WakeMessage, 0, 0))
				NativeError("Wake action menu loop");
		}

		void Drop(std::size_t Count)
		{
			while (Levels.size() > Count)
			{
				auto& Level = Levels.back();
				if (Editing && Level.View)
				{
					auto Session = ExistingSession(Level.View.Get()->GetContext());
					if (Session && Session->Drag && Session->Drag->Source.Get() == Level.View.Get())
					{
						Session->Drag->CaptureForm = std::move(Level.Form);
					}
				}
				Levels.pop_back();
			}
			RefreshHeading();
		}

		// The heading of a main menu bar shows whether its dropdown is open.
		void RefreshHeading() const
		{
			if (Heading)
				Heading.Get()->View_->Refresh();
		}

		~TActionPopupLoop()
		{
			Drop(0);
		}

		std::vector<TActionBarView::TRow> Position(TCustomActionBar& Panel, POINT Anchor)
		{
			auto& Form = static_cast<TOwnedPopupForm&>(*Panel.GetParent());
			const auto Window = Form.GetHandle();
			auto Rows = Panel.View_->Rows();
			const LONG Padding = MulDiv(PopupPadding, GetDpiForWindow(Window), 96);
			LONG W = 48;
			LONG H = 2 * Padding;
			if (Editing)
				H += MulDiv(26, GetDpiForWindow(Window), 96);
			for (const auto& Row : Rows)
			{
				W = std::max(W, Row.Rect.right + PopupFrame);
				H = std::max(H, Row.Rect.bottom + Padding);
			}
			RECT R{ 0, 0, W, H };
			if (!AdjustWindowRectExForDpi(&R, Form.Style(), FALSE, TOwnedPopupForm::ExStyle, GetDpiForWindow(Window)))
				NativeError("Measure action popup frame");
			MONITORINFO Monitor{ sizeof(Monitor) };
			if (!GetMonitorInfoW(MonitorFromPoint(Anchor, MONITOR_DEFAULTTONEAREST), &Monitor))
				NativeError("Action popup work area");
			const auto Width = std::min(R.right - R.left, Monitor.rcWork.right - Monitor.rcWork.left);
			const auto Height = std::min(R.bottom - R.top, Monitor.rcWork.bottom - Monitor.rcWork.top);
			if (!SetWindowPos(Window, nullptr, std::clamp(Anchor.x, Monitor.rcWork.left, Monitor.rcWork.right - Width),
					std::clamp(Anchor.y, Monitor.rcWork.top, Monitor.rcWork.bottom - Height), Width, Height, SWP_NOZORDER | SWP_NOACTIVATE))
				NativeError("Position action popup");
			return Rows;
		}

		void Open(TActionClients& Items, POINT Anchor, std::size_t Depth)
		{
			Drop(Depth);
			auto Form = MakeComponent<TOwnedPopupForm>(TConstructionContext(Target.Get()->GetContext()));
			Form->Framed = false;
			Form->Visible = false;
			Form->SetWindowOwner(Target);
			Form->SetGeometry(TFormGeometry{ { Anchor.x, Anchor.y }, { 1, 1 } });
			auto& Panel = Form->Create<TCustomActionBar>();
			Panel.View_->Popup = true;
			if (Heading)
			{
				const auto Source = TNativeFontAccess::ResolveSource(*Heading.Get());
				Panel.SetFont(Source.Value);
				TNativeFontAccess::SetMenuFontSource(Panel, Source.Menu);
			}
			else
			{
				TNativeFontAccess::SetMenuFontSource(Panel, true);
			}
			if (!Editing && Items.GetManager()->GetPrioritySchedule().GetCount())
			{
				Panel.View_->Expander = MakeComponent<TActionClientItem>(Form->GetConstructionContext());
				Panel.View_->Expander->Caption = L"Show all commands";
			}
			if (Heading)
				Heading.Get()->PopulatePopup(Items, *Panel.View_);
			Panel.View_->PopupItems = TComponentRef<TActionClients>(Items);
			Panel.SetParent(Form.get());
			Panel.SetAlign(TAlign::Client);
			Form->Realize();
			const auto Window = Form->GetHandle();
			Position(Panel, Anchor);
			Levels.push_back({ std::move(Form), TComponentRef<TCustomActionBar>(Panel) });
			// A dropdown used from the keyboard opens with its first item selected;
			// one opened with the pointer has no selected item until the pointer
			// or a key chooses one.
			if (Keyboard)
				Panel.View_->Step(1);
			RefreshHeading();
			if (Target && IsWindowVisible(Target.Get()->GetHandle()))
				ShowWindow(Window, SW_SHOWNOACTIVATE);
		}

		void Hover(TCustomActionBar& Bar, TActionClientItem& Item)
		{
			if (Bar.View_->IsSubmenu(Item) && Bar.View_->Enabled(Item))
			{
				Select(Bar, Item);
				return;
			}
			const auto Level = std::ranges::find_if(Levels,
				[&](const auto& Open)
				{
					return Open.View.Get() == &Bar;
				});
			if (Level != Levels.end())
				Drop(static_cast<std::size_t>(Level - Levels.begin()) + 1);
			else if (Heading.Get() == &Bar)
				Drop(0);
		}

		void Select(TCustomActionBar& Bar, TActionClientItem& I)
		{
			if (Done)
				return;
			const auto It = std::ranges::find_if(Levels,
				[&](auto& Level)
				{
					return Level.View.Get() == &Bar;
				});
			if (It == Levels.end() && Heading.Get() != &Bar)
				return;
			if (Bar.View_->Expander.get() == &I)
			{
				Bar.View_->ShowAll = true;
				Bar.View_->ScrollOffset = 0;
				RECT Bounds{};
				GetWindowRect(Bar.GetParent()->GetHandle(), &Bounds);
				Position(Bar, { Bounds.left, Bounds.top });
				Bar.View_->Choose(nullptr);
				Bar.View_->Step(1);
				return;
			}
			if (const auto* Entry = Bar.View_->PopupCommand(I))
			{
				ChosenCommand = Entry->Execute;
				Stop();
				return;
			}
			if (!I.Visible || !Bar.View_->Enabled(I))
				return;
			if (!Bar.View_->IsSubmenu(I))
			{
				Chosen = TComponentRef<TActionClientItem>(I);
				ChosenAction = I.GetAction();
				Stop();
				return;
			}
			const auto Depth = It == Levels.end() ? 0 : static_cast<std::size_t>(It - Levels.begin() + 1);
			if (Depth < Levels.size() && Levels[Depth].View.Get()->View_->Items() == &I)
			{
				if (Levels.size() > Depth + 1)
					Drop(Depth + 1);
				return;
			}
			auto R = Bar.GetItemRect(I);
			const bool Sub = Bar.View_->Popup;
			// A dropdown hangs from the bottom line of its heading, which it covers,
			// and a submenu opens beside its item.
			POINT P{ Sub ? R.right : R.left, Sub ? R.top : R.bottom - 1 };
			ClientToScreen(Bar.GetHandle(), &P);
			Open(I, P, Depth);
		}

		// Keyboard use of a menu shows the mnemonic underlines of every open dropdown.
		void UseKeyboard()
		{
			if (std::exchange(Keyboard, true))
				return;
			for (const auto& Level : Levels)
				Level.View.Get()->View_->Refresh();
		}

		bool Key(UINT M, WPARAM W)
		{
			if ((M != WM_CHAR && M != WM_SYSCHAR && M != WM_KEYDOWN && M != WM_SYSKEYDOWN) || Done || (Levels.empty() && !Heading))
				return false;
			UseKeyboard();
			auto& Bar = Levels.empty() ? *Heading.Get() : *Levels.back().View.Get();
			auto& View = *Bar.View_;
			if (M == WM_CHAR || M == WM_SYSCHAR)
			{
				View.Mnemonic(static_cast<wchar_t>(W));
				return true;
			}
			switch (W)
			{
				case VK_ESCAPE:
				case VK_LEFT:
					if (Levels.size() > 1)
					{
						Drop(Levels.size() - 1);
						Levels.back().View.Get()->View_->PublishMenuHint();
						return true;
					}
					if (W == VK_LEFT && Heading)
					{
						Heading.Get()->View_->Step(-1);
						if (auto* I = Heading.Get()->GetHotItem())
							Hover(*Heading.Get(), *I);
					}
					else
						Stop();
					return true;
				case VK_RIGHT:
					if (auto* I = Bar.GetHotItem(); I && Bar.View_->IsSubmenu(*I))
						Select(Bar, *I);
					else if (Heading)
					{
						Heading.Get()->View_->Step(1);
						if (auto* Next = Heading.Get()->GetHotItem())
							Hover(*Heading.Get(), *Next);
					}
					return true;
				case VK_DOWN:
				case VK_UP:
					View.Step(W == VK_DOWN ? 1 : -1);
					return true;
				case VK_RETURN:
				case VK_SPACE:
					if (auto* I = Bar.GetHotItem())
						Select(Bar, *I);
					return true;
				case VK_MENU:
				case VK_F10:
					Stop();
					return true;
				default:
					return false;
			}
		}

		bool Run(TActionClients& Items, POINT P, const std::function<bool()>& Current, TPopupInvocation* Invocation = nullptr)
		{
			if (ActiveActionPopup)
				return false;
			TComponentRef<TActionClients> Source(Items);
			const auto Session = ExistingSession(Target.Get()->GetContext());
			bool Opened = false;
			TPumpFrame Pump(*Session);

			struct TActive
			{
				TActive(TActionPopupLoop& L)
				{
					ActiveActionPopup = &L;
				}

				~TActive()
				{
					ActiveActionPopup = nullptr;
				}
			};

			try
			{
				TActive Active(*this);
				// The form reports popup work while the dropdowns are open, as it does for a native menu.
				const auto Commands = TCommandAccess::State(*TFormAccess::CommandRoot(*Target.Get()));
				std::optional<TNativePopupScope> Activity;
				if (Commands)
					Activity.emplace(Commands);
				BeginMenuHelp(*Target.Get());
				if (Heading)
					Heading.Get()->View_->PublishMenuHint();
				if (!Done && Target && Source)
				{
					Open(*Source.Get(), P, 0);
					Opened = true;
				}
				int Quit = 0;
				while (!Done && Target && Target.Get()->GetHandle() && Source && (!Current || Current()) && !Session->Error && !Session->Stopped &&
					(!Session->Exceptions || Session->Exceptions->Pending.empty()) && (Session->Modals.empty() || !Session->Modals.back()->Result))
				{
					if (!TFormAccess::Step(Session, Target, Quit, Pump))
					{
						PostQuitMessage(Quit);
						break;
					}
				}
				Drop(0);
			}
			catch (...)
			{
				FinishTracking();
				throw;
			}
			FinishTracking();
			if (Invocation && (!Opened || !Invocation->Close(ChosenCommand || Chosen)))
				return false;
			if (!Target || !Source || (Current && !Current()))
				return false;
			if (Heading && (ChosenCommand || Chosen))
				Heading.Get()->CommandChosen();
			if (ChosenCommand)
				return ChosenCommand();
			return Chosen && ChosenAction && Chosen.Get()->GetAction().Get() == ChosenAction.Get() && Chosen.Get()->Execute();
		}

		void FinishTracking()
		{
			if (Heading)
				Heading.Get()->View_->LeaveMenu();
			if (Target)
				EndMenuHelp(*Target.Get());
		}
	};
} // namespace Detail

DCL_BEGIN_COLD_CODE
#include "customize_dialog.inc"
DCL_END_COLD_CODE

namespace Detail
{
	bool TActionBandUI::IsMenuMode(const TCustomActionBar& Bar)
	{
		return Bar.View_->MenuMode ||
			(ActiveActionPopup && !ActiveActionPopup->Levels.empty() && ActiveActionPopup->Levels.back().View.Get() == &Bar);
	}

	bool TActionBandUI::Expanded(const TActionClientItem& Item)
	{
		return ActiveActionPopup &&
			std::ranges::any_of(ActiveActionPopup->Levels,
				[&](const auto& Level)
				{
					return Level.View.Get()->View_->Items() == &Item;
				});
	}

	void TActionBandUI::Collapse(const TActionClientItem& Item)
	{
		if (!ActiveActionPopup)
			return;
		auto& Levels = ActiveActionPopup->Levels;
		const auto Found = std::ranges::find_if(Levels,
			[&](const auto& Level)
			{
				return Level.View.Get()->View_->Items() == &Item;
			});
		if (Found == Levels.end())
			return;
		if (Found == Levels.begin())
			ActiveActionPopup->Stop();
		else
			ActiveActionPopup->Drop(static_cast<std::size_t>(Found - Levels.begin()));
	}

	void TActionBandUI::Activate(TCustomActionBar& C, TActionClientItem& Item)
	{
		Activate(C, Item, false);
	}

	void TActionBandUI::Activate(TCustomActionBar& C, TActionClientItem& Item, bool HeadingPress)
	{
		// A client hosting an editor activates by moving the keyboard focus into it.
		if (const auto Editor = Item.GetControl())
		{
			const bool Usable = Editor.Get()->GetParent() == &C && C.GetMode() == TCreationMode::Runtime && Item.CanExecute();
			if (Usable && Editor.Get()->GetHandle())
				SetFocus(Editor.Get()->GetHandle());
			return;
		}
		if (ActiveActionPopup && (IsExpander(C, Item) || C.View_->PopupCommand(Item)))
		{
			ActiveActionPopup->Select(C, Item);
			return;
		}
		if (auto S = TCustomizeState::Active(C))
		{
			S->Open(C, Item);
			return;
		}
		if (C.GetMode() != TCreationMode::Runtime || !C.GetEnabled() || !C.IsApplicationReady() || !Item.GetVisible() || !C.View_->Displays(Item) ||
			!C.View_->Enabled(Item))
			return;
		if (ActiveActionPopup)
		{
			if (HeadingPress && ActiveActionPopup->Heading.Get() == &C)
			{
				ActiveActionPopup->PressedHeading = TComponentRef<TActionClientItem>(Item);
				ActiveActionPopup->CloseOnHeadingRelease = Expanded(Item);
				if (ActiveActionPopup->CloseOnHeadingRelease)
					return;
			}
			ActiveActionPopup->Select(C, Item);
			return;
		}
		if (!C.View_->IsSubmenu(Item))
		{
			C.View_->MenuMode = false;
			C.View_->Choose(nullptr);
			const TComponentRef<TActionClientItem> Command(Item);
			const TComponentRef<TCustomActionBar> Bar(C);
			if (auto* Form = ParentForm(C))
				EndMenuHelp(*Form);
			if (Bar && Command)
				Bar.Get()->CommandChosen();
			if (Command)
				Command.Get()->Execute();
			return;
		}
		auto* Root = ParentForm(C);
		if (!Root)
			return;
		const auto Commands = TCommandAccess::State(*Root);
		if (!Commands || MenuPopupActive(Commands))
			return;
		// The dropdown covers the bottom line of its heading, as when the popup
		// loop opens it.
		auto R = C.GetItemRect(Item);
		POINT P{ R.left, R.bottom - 1 };
		ClientToScreen(C.GetHandle(), &P);
		TComponentRef<TCustomActionBar> Ref(C);
		TComponentRef<TActionClientItem> Client(Item);
		const auto Source = C.GetActionBar();
		const auto Current = [&]
		{
			return Ref && Source && Source.Get()->GetManager() && Client && Client.Get()->GetVisible() &&
				Ref.Get()->GetActionBar().Get() == Source.Get() && Ref.Get()->View_->Displays(*Client.Get()) && ParentForm(*Ref.Get()) == Root;
		};
		{
			TNativePopupScope Preparation(Commands);
			if (auto* MenuBar = MainMenuBar(&C))
			{
				ApplicationCallback(
					[&]
					{
						MenuBar->GetOnPopup().Invoke(Item);
					});
				if (!Current())
					return;
			}
			Client.Get()->GetManager()->EffectiveActions().Update();
			if (!Current() || !Ref.Get()->View_->Enabled(*Client.Get()))
				return;
		}
		TActionPopupLoop Loop(*Root, &C);
		if (HeadingPress)
			Loop.PressedHeading = Client;
		Loop.Run(Item, P, Current);
	}

	RECT TActionBandUI::JoinedHeading(const TCustomActionBar& Popup)
	{
		auto* Loop = ActiveActionPopup;
		if (!Loop || !Loop->Heading || Loop->Levels.empty() || Loop->Levels.front().View.Get() != &Popup)
			return {};
		auto* Heading = Loop->Heading.Get();
		auto* Item = Popup.View_->PopupItems.Get();
		if (!Item || !Item->GetClassIdentity().IsA(TActionClientItem::StaticIdentity()))
			return {};
		RECT Bounds = Heading->GetItemRect(static_cast<TActionClientItem&>(*Item));
		MapWindowPoints(Heading->GetHandle(), Popup.GetHandle(), reinterpret_cast<POINT*>(&Bounds), 2);
		if (Bounds.bottom != 1)
			return {};
		return Bounds;
	}

	// The menu bar takes the Alt and F10 keys before the default window procedure,
	// which would show the keyboard cues of the window. The bar shows them instead,
	// for its own mnemonic underlines and those of the other controls of the form.
	void ShowKeyboardCues(const TCustomActionBar& Bar)
	{
		SendMessageW(GetAncestor(Bar.GetHandle(), GA_ROOT), WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEACCEL), 0);
	}

	bool TActionBandUI::Route(TForm& F, HWND InputWindow, UINT M, WPARAM W, LPARAM L)
	{
		if (M == WM_ACTIVATE || M == WM_ACTIVATEAPP || M == WM_CANCELMODE)
		{
			const bool Leave = M == WM_CANCELMODE || (M == WM_ACTIVATE ? LOWORD(W) == WA_INACTIVE : !W);
			const bool Tracking = ActiveActionPopup && ActiveActionPopup->Target.Get() == &F;
			if (Leave && ActiveActionPopup && (Tracking || M == WM_ACTIVATEAPP))
				ActiveActionPopup->Stop();
			auto* Menu = FindActionMenu(F);
			auto* Bar = MainMenuBar(Menu);
			const bool KeyboardMode = Bar && Bar->View_->MenuMode;
			if (Bar)
			{
				if (M == WM_ACTIVATEAPP)
					Bar->View_->ApplicationInactive = !W;
				if (Leave)
					Bar->View_->LeaveMenu();
				else
					Bar->View_->Refresh();
			}
			else if (Menu && Leave)
			{
				if (auto* Frame = ExistingSession(F.GetContext())->FramePresentation)
					Frame->MenuKey(*Menu, InputWindow, M, W, L);
			}
			if (Leave && (Menu || Tracking))
			{
				BOOL Always = FALSE;
				if (!SystemParametersInfoW(SPI_GETKEYBOARDCUES, 0, &Always, 0))
					NativeError("Keyboard cue setting");
				if (!Always)
					SendMessageW(F.GetHandle(), WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEACCEL), 0);
				if (KeyboardMode && !Tracking)
					EndMenuHelp(F);
			}
			return false;
		}
		if (ActiveActionPopup)
		{
			auto& Loop = *ActiveActionPopup;
			if (Loop.Target.Get() == &F ||
				std::ranges::any_of(Loop.Levels,
					[&](const auto& Level)
					{
						return Level.Form.get() == &F;
					}))
			{
				if (M == WM_LBUTTONUP && Loop.PressedHeading && (!Loop.Heading || InputWindow != Loop.Heading.Get()->GetHandle()) &&
					std::ranges::none_of(Loop.Levels,
						[&](const auto& Level)
						{
							return Level.View.Get()->GetHandle() == InputWindow;
						}))
					Loop.PressedHeading = {};
				if (Loop.Key(M, W))
					return true;
				if ((M == WM_LBUTTONDOWN || M == WM_RBUTTONDOWN || M == WM_NCLBUTTONDOWN) && Loop.Target.Get() == &F &&
					(!Loop.Heading || InputWindow != Loop.Heading.Get()->GetHandle()))
					Loop.Stop();
			}
			return false;
		}
		const bool LeaveMenu = M == WM_LBUTTONDOWN || M == WM_RBUTTONDOWN || M == WM_NCLBUTTONDOWN;
		if (!LeaveMenu && M != WM_SYSKEYDOWN && M != WM_SYSKEYUP && M != WM_KEYDOWN && M != WM_SYSCHAR && M != WM_CHAR && M != WM_SYSCOMMAND)
			return false;
		auto* Menu = FindActionMenu(F);
		if (Menu && Menu->GetMode() == TCreationMode::Runtime && Menu->GetEnabled())
			if (auto* Frame = ExistingSession(F.GetContext())->FramePresentation; Frame && Frame->IsMenu(*Menu))
				return Frame->MenuKey(*Menu, InputWindow, M, W, L);
		auto* Bar = MainMenuBar(Menu);
		if (!Bar || !static_cast<TCustomActionBar&>(*Bar).IsBarShown() || !Bar->GetEnabled() || Bar->GetMode() != TCreationMode::Runtime)
			return false;
		auto V = Bar->View_;
		if (LeaveMenu)
		{
			if (V->MenuMode && InputWindow != Bar->GetHandle())
			{
				V->LeaveMenu();
				EndMenuHelp(F);
			}
			return false;
		}
		// A mnemonic typed with Alt or in menu mode opens its dropdown from the keyboard.
		const auto KeyboardMnemonic = [&](wchar_t Key)
		{
			V->KeyboardMenu = true;
			const bool Found = V->Mnemonic(Key);
			V->KeyboardMenu = V->MenuMode;
			return Found;
		};
		if (M == WM_SYSKEYUP && W == VK_MENU && std::exchange(V->AltChord, false))
			return true;
		if ((M == WM_SYSCOMMAND && (W & 0xfff0) == SC_KEYMENU) || (M == WM_SYSKEYUP && W == VK_MENU) ||
			(M == WM_KEYDOWN && W == VK_F10 && !(GetKeyState(VK_SHIFT) & 0x8000)))
		{
			if (M == WM_SYSCOMMAND && L)
				return KeyboardMnemonic(static_cast<wchar_t>(L));
			V->MenuMode = !V->MenuMode;
			V->KeyboardMenu = V->MenuMode;
			if (V->MenuMode)
			{
				BeginMenuHelp(F);
				if (!V->Owner)
					return true;
				ShowKeyboardCues(*Bar);
				V->Choose(nullptr);
				V->Step(1);
			}
			else
			{
				V->Choose(nullptr);
				EndMenuHelp(F);
			}
			return true;
		}
		if (M == WM_SYSKEYDOWN && W == VK_MENU)
		{
			if (!(L & (1LL << 30)))
			{
				V->AltChord = false;
				ShowKeyboardCues(*Bar);
			}
			return true;
		}
		if (M == WM_SYSKEYDOWN || M == WM_SYSCHAR)
			V->AltChord = true;
		if (M == WM_SYSCHAR || (V->MenuMode && M == WM_CHAR))
			return KeyboardMnemonic(static_cast<wchar_t>(W));
		if (M == WM_SYSKEYDOWN && (L & (1ll << 29)) && W >= 'A' && W <= 'Z')
			return KeyboardMnemonic(static_cast<wchar_t>(W));
		if (!V->MenuMode || (M != WM_KEYDOWN && M != WM_SYSKEYDOWN))
			return false;
		if (W == VK_ESCAPE)
		{
			V->MenuMode = false;
			V->KeyboardMenu = false;
			V->Choose(nullptr);
			EndMenuHelp(F);
			return true;
		}
		if (W == VK_LEFT || W == VK_RIGHT)
		{
			V->Step(W == VK_RIGHT ? 1 : -1);
			return true;
		}
		if (W == VK_DOWN || W == VK_UP || W == VK_RETURN || W == VK_SPACE)
		{
			if (auto* I = V->Hot.Get())
				Activate(*Bar, *I);
			return true;
		}
		return false;
	}
} // namespace Detail

bool TPopupActionBar::Track(TForm& Target, TComponent& Invoker, POINT P, const std::function<bool()>& Current)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	CheckRelationship(Target);
	if (GetMode() != TCreationMode::Runtime || Target.GetMode() != TCreationMode::Runtime || !Target.IsApplicationReady() || !Target.GetHandle())
		throw std::logic_error("Action popup requires a realized runtime form.");
	const auto Commands = Detail::TCommandAccess::State(Target);
	if (!Commands || Detail::ActiveActionPopup || Detail::MenuPopupActive(Commands))
		return false;
	auto Source = GetActionBar();
	if (!Source || !Source.Get()->GetManager())
		return false;
	if (auto* E = Detail::TActionCustomization::Bar(*Source.Get()); E && !E->Visible)
		return false;
	TComponentRef<TPopupActionBar> Self(*this);
	Detail::TPopupInvocation Invocation(*this, Invoker, Target, P);
	auto Valid = [&]
	{
		return Self && Invocation.OwnerAlive() && Source && Source.Get()->GetManager() && Self.Get()->GetActionBar().Get() == Source.Get() &&
			(!Current || Current());
	};
	if (!Valid())
		return false;
	{
		Detail::TNativePopupScope Preparation(Commands);
		if (!Invocation.Open() || !Valid())
			return false;
		Source.Get()->GetManager()->EffectiveActions().Update();
		if (!Valid())
			return false;
		if (auto S = Detail::TCustomizeState::For(*Source.Get()->GetManager()))
		{
			S->OpenPopup(Target, Detail::TActionCustomization::Display(*Source.Get()), P);
			return false;
		}
	}
	Detail::TActionPopupLoop Loop(Target, nullptr);
	return Loop.Run(*Source.Get(), P, Valid, &Invocation);
}

namespace
{
	std::array<std::pair<UINT, RECT>, 4> DocumentButtons(const RECT& R, UINT Dpi)
	{
		const LONG W = GetSystemMetricsForDpi(SM_CXMENUSIZE, Dpi);
		return { { { SC_MOUSEMENU, { 0, R.top, W, R.bottom } }, { SC_MINIMIZE, { R.right - 3 * W, R.top, R.right - 2 * W, R.bottom } },
			{ SC_RESTORE, { R.right - 2 * W, R.top, R.right - W, R.bottom } }, { SC_CLOSE, { R.right - W, R.top, R.right, R.bottom } } } };
	}

}

bool TActionMainMenuBar::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_MOUSELEAVE || Message == WM_CAPTURECHANGED || Message == WM_CANCELMODE)
	{
		const bool Moved = std::exchange(HotDocumentButton_, 0) != 0;
		if (Message != WM_MOUSELEAVE)
			PressedDocumentButton_ = 0;
		if (Moved)
			InvalidateRect(GetHandle(), nullptr, FALSE);
	}
	return TCustomActionBar::NativeMessage(Message, WParam, LParam, Result);
}

bool TActionMainMenuBar::Input(const TCustomInput& V)
{
	if (V.Kind == TCustomInputKind::PointerMove ||
		((V.Kind == TCustomInputKind::PointerDown || V.Kind == TCustomInputKind::PointerUp) && V.Button == TPointerButton::Left))
		if (const auto Doc = MaximizedDocument())
		{
			RECT Client{};
			GetClientRect(GetHandle(), &Client);
			const POINT Point{ V.ClientPosition.X, V.ClientPosition.Y };
			const auto Buttons = DocumentButtons(Client, GetDpiForWindow(GetHandle()));
			auto HitButton = std::ranges::find_if(Buttons,
				[&](const auto& B)
				{
					return PtInRect(&B.second, Point);
				});
			const WORD Hit = HitButton == Buttons.end() ? 0 : static_cast<WORD>(HitButton->first);
			if (std::exchange(HotDocumentButton_, Hit) != Hit)
			{
				if (Hit)
				{
					TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, GetHandle() };
					TrackMouseEvent(&Track);
				}
				InvalidateRect(GetHandle(), nullptr, FALSE);
			}
			if (V.Kind == TCustomInputKind::PointerDown && Hit)
			{
				PressedDocumentButton_ = Hit;
				Detail::CaptureGesture(GetHandle());
				InvalidateRect(GetHandle(), nullptr, FALSE);
				return true;
			}
			if (V.Kind == TCustomInputKind::PointerUp && PressedDocumentButton_)
			{
				const auto Pressed = std::exchange(PressedDocumentButton_, 0);
				if (GetCapture() == GetHandle())
					ReleaseCapture();
				InvalidateRect(GetHandle(), nullptr, FALSE);
				if (Hit == Pressed && Doc && Doc.Get()->GetHandle())
				{
					const auto W = Doc.Get()->GetHandle();
					UINT Command = Hit;
					if (Hit == SC_MOUSEMENU)
					{
						POINT P{ HitButton->second.left, HitButton->second.bottom };
						ClientToScreen(GetHandle(), &P);
						Command = TrackPopupMenu(GetSystemMenu(W, FALSE), TPM_RETURNCMD | TPM_LEFTALIGN, P.x, P.y, 0, W, nullptr);
					}
					if (Command && Doc && Doc.Get()->GetHandle() == W)
						SendMessageW(W, WM_SYSCOMMAND, Command, 0);
				}
				return true;
			}
		}
	return TCustomActionBar::Input(V);
}

bool TCustomActionBar::OpensMenuOnPress() const noexcept
{
	return !View_->Popup;
}

bool TCustomActionBar::Input(const TCustomInput& V)
{
	if (V.Kind == TCustomInputKind::Wheel && View_->Popup)
	{
		if (V.WheelDelta)
			View_->Step(V.WheelDelta < 0 ? 1 : -1);
		return true;
	}
	if (V.Kind == TCustomInputKind::KeyDown)
	{
		if (V.Key == VK_LEFT || V.Key == VK_RIGHT || V.Key == VK_UP || V.Key == VK_DOWN)
		{
			View_->Step(V.Key == VK_LEFT || V.Key == VK_UP ? -1 : 1);
			return true;
		}
		if (V.Key == VK_RETURN || V.Key == VK_SPACE)
		{
			if (auto* I = GetHotItem())
				Detail::TActionBandUI::Activate(*this, *I);
			return true;
		}
	}
	if (V.Kind != TCustomInputKind::PointerDown && V.Kind != TCustomInputKind::PointerUp && V.Kind != TCustomInputKind::PointerMove)
		return false;
	auto* Hit = View_->Hit({ V.ClientPosition.X, V.ClientPosition.Y });
	const auto Before = View_->Hot;
	View_->Choose(Hit, true);
	if (V.Kind == TCustomInputKind::PointerMove)
	{
		if (auto* Loop = Detail::ActiveActionPopup; Loop && Loop->Heading.Get() == this && !View_->MenuMode)
			View_->PublishMenuHint();
		if (auto* Popup = Detail::ActiveActionPopup; Popup && (View_->Popup || Popup->Heading.Get() == this) && Hit && Before.Get() != Hit)
			Popup->Hover(*this, *Hit);
		return true;
	}
	if (Hit && V.Button == TPointerButton::Right && V.Kind == TCustomInputKind::PointerUp)
	{
		if (auto S = Detail::TCustomizeState::Active(*this))
		{
			S->Context(*this, *Hit, V.ClientPosition);
			return true;
		}
	}
	if (V.Button != TPointerButton::Left)
		return false;
	auto* Loop = Detail::ActiveActionPopup;
	const bool Split = Hit && ButtonGroupLayout() && Hit->GetComponentCount() && Hit->GetAction();
	const bool Arrow = Split && V.ClientPosition.X >= GetItemRect(*Hit).right - Detail::DropButtonWidth(*Hit, GetDpiForWindow(GetHandle()));
	if (V.Kind == TCustomInputKind::PointerDown)
	{
		if (Loop)
			Loop->PressedHeading = {};
		if (Hit && View_->IsSubmenu(*Hit) && (!Split || Arrow) && OpensMenuOnPress() && !Detail::TCustomizeState::Active(*this))
		{
			View_->Pressed = {};
			Detail::TActionBandUI::Activate(*this, *Hit, true);
		}
		else
		{
			View_->Pressed = View_->Hot;
			View_->PressedArrow = Arrow;
		}
		return true;
	}
	if (Loop && Loop->PressedHeading && (Loop->Heading.Get() == this || View_->Popup))
	{
		const auto Heading = std::exchange(Loop->PressedHeading, {});
		if (Loop->Heading.Get() == this)
		{
			if (Loop->CloseOnHeadingRelease && Heading.Get() == Hit && (!Split || Arrow) && Detail::TActionBandUI::Expanded(*Hit))
				Loop->Stop();
		}
		else if (Hit)
		{
			Detail::TActionBandUI::Activate(*this, *Hit);
		}
		return true;
	}
	if (std::exchange(View_->Pressed, {}).Get() == Hit && Hit && (!Split || Arrow == View_->PressedArrow))
	{
		if (Split && !Arrow)
		{
			const TComponentRef<TActionClientItem> Command(*Hit);
			CommandChosen();
			if (Command)
				Command.Get()->Execute();
		}
		else
			Detail::TActionBandUI::Activate(*this, *Hit);
	}
	return true;
}

// A bar fills its items. A dropdown has the image column with check marks
// and images, the item under the pointer, shortcut text,
// submenu arrows, separator lines and its frame, which stays open under the
// heading it hangs from. A main menu bar marks the heading under the pointer
// and joins an open heading to its dropdown. Other bars fill the item under
// the pointer and checked items.
void TCustomActionBar::Paint(HDC Dc, const RECT& Clip)
{
	auto* Manager = View_->Manager();
	auto* Map = Manager ? Manager->GetColorMap().Get() : nullptr;
	auto Environment = Detail::ReadNativeColorEnvironment();
	auto Color = [&](auto Getter, TSystemColor Default)
	{
		auto Value = Map ? Detail::CommandPaintColor(*Map, Getter) : TColorValue{ Default };
		return Detail::ProjectNativeColor(Value, Default, Environment).Color;
	};
	auto Frame = [&](const RECT& R, COLORREF Value)
	{
		SetDCBrushColor(Dc, Value);
		FrameRect(Dc, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	};
	Detail::TCanvasDcScope Saved(Dc);
	if (const auto BarFont = reinterpret_cast<HFONT>(SendMessageW(GetHandle(), WM_GETFONT, 0, 0)))
		SelectObject(Dc, BarFont);
	const bool Popup = View_->Popup;
	RECT Client{};
	GetClientRect(GetHandle(), &Client);
	const bool MenuBar = !Popup && GetHeadingArea(Client, GetWindowDpi()->GetValue()).has_value();
	const bool Inactive =
		MenuBar && GetMode() == TCreationMode::Runtime && (View_->ApplicationInactive || GetActiveWindow() != GetAncestor(GetHandle(), GA_ROOT));
	const auto Dpi = *GetWindowDpi();
	const auto Scaled = [&](int Value)
	{
		return MulDiv(Value, Dpi.GetValue(), 96);
	};
	const auto MenuColor = Color(&TActionBarColorMap::GetMenuColor, TSystemColor::Window);
	const auto BorderColor = Color(&TActionBarColorMap::GetMenuBorderColor, TSystemColor::Shadow);
	const auto SeparatorColor = Color(&TActionBarColorMap::GetSeparatorColor, TSystemColor::Shadow);
	const auto SeparatorAccent = Color(&TActionBarColorMap::GetSeparatorAccentColor, TSystemColor::Light);
	const auto FrameColor = Color(&TActionBarColorMap::GetBtnFrameColor, TSystemColor::Shadow);
	if (Popup)
		Detail::DockFill(Dc, Clip, MenuColor);
	else
		Detail::DockFill(Dc, Clip, Color(&TActionBarColorMap::GetColor, TSystemColor::ControlFace));
	Detail::TActionBarView::TPopupColumns Columns{};
	if (Popup)
	{
		Columns = View_->PopupColumns(Dc, Dpi.GetValue());
		const LONG Inset = Scaled(Detail::PopupPadding);
		const RECT ImageColumn{ 0, Inset, Columns.Image, Client.bottom - Inset };
		Detail::DockFill(Dc, ImageColumn, Color(&TActionBarColorMap::GetGutterColor, TSystemColor::ControlFace));
	}
	SetBkMode(Dc, TRANSPARENT);
	const int Pad = Scaled(6);
	const auto Group = ButtonGroupLayout();
	const auto Theme = Group && !Detail::DarkModeEnabled() ? ExistingSession(GetContext())->Themes.Prepare(Dpi, L"TOOLBAR") : nullptr;
	// Mnemonic underlines follow the keyboard cues of the window. A dropdown also
	// shows them while its menu is used from the keyboard.
	const bool KeyboardMenu = Popup && Detail::ActiveActionPopup && Detail::ActiveActionPopup->Keyboard;
	const bool Underlines = KeyboardMenu || !(SendMessageW(GetHandle(), WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL);
	const UINT Prefix = Underlines ? 0 : DT_HIDEPREFIX;
	for (auto Row : View_->Rows())
	{
		auto& Item = *Row.Item;
		auto R = Row.Rect;
		RECT Intersection{};
		if (!IntersectRect(&Intersection, &Clip, &R))
			continue;
		if (Item.GetSeparator())
		{
			if (Popup)
			{
				// A dropdown separator is inset 2 pixels from both sides of the
				// dropdown, and its content another 2 pixels inside it. The
				// line starts after the image column and the text padding of
				// the dropdown and ends 1 pixel before the content edge, where
				// the last pixel of the line is drawn.
				const LONG ContentLeft = Client.left + Scaled(4);
				const LONG ContentRight = Client.right - Scaled(4);
				const LONG Left = ContentLeft + Columns.TextLeft;
				const LONG Right = ContentRight - Scaled(1) + 1;
				const LONG Top = R.top + Scaled(2);
				Detail::DockFill(Dc, RECT{ Left, Top, Right, Top + 1 }, SeparatorColor);
				Detail::DockFill(Dc, RECT{ Left, Top + 1, Right, Top + 2 }, SeparatorAccent);
			}
			else
			{
				const LONG Left = R.left + Scaled(2);
				const LONG Top = R.top + Scaled(2);
				const LONG Bottom = R.bottom - Scaled(1);
				Detail::DockFill(Dc, RECT{ Left, Top, Left + 1, Bottom }, SeparatorColor);
				Detail::DockFill(Dc, RECT{ Left + 1, Top, Left + 2, Bottom }, SeparatorAccent);
			}
			continue;
		}
		const bool Hot = !Inactive && GetHotItem() == &Item;
		const auto Action = Item.GetAction();
		const auto* Entry = View_->PopupCommand(Item);
		const bool Marked = Entry ? Entry->Checked() : (Action && Action.Get()->GetChecked());
		const bool Open = !Popup && !Inactive && Detail::TActionBandUI::Expanded(Item);
		const bool Expander = Detail::TActionBandUI::IsExpander(*this, Item);
		const bool Disabled = (!Expander && !View_->Enabled(Item)) || !GetEnabled();
		if (Theme)
		{
			const int State = !Item.CanExecute() ? TS_DISABLED
				: View_->Pressed.Get() == &Item  ? TS_PRESSED
				: Marked                         ? (Hot ? TS_HOTCHECKED : TS_CHECKED)
				: Hot                            ? TS_HOT
												 : TS_NORMAL;
			DrawThemeBackground(Theme->GetHandle(), Dc, TP_BUTTON, State, &R, nullptr);
		}
		else if (Open)
		{
			Detail::DockFill(Dc, R, MenuColor);
			Frame(R, BorderColor);
		}
		else if (Popup)
		{
			if (Hot && !Disabled)
			{
				const RECT Selection{ R.left + Scaled(2), R.top, R.right - Scaled(2), R.bottom - 1 };
				const auto Face = Color(&TActionBarColorMap::GetSelectedColor, TSystemColor::Highlight);
				Detail::PaintSelection(Dc, Selection, Face, FrameColor);
			}
		}
		else if (MenuBar)
		{
			if (Hot && !Disabled)
			{
				Detail::DockFill(Dc, R, Color(&TActionBarColorMap::GetHotColor, TSystemColor::Highlight));
			}
		}
		else if (Hot || Marked)
		{
			auto Face = Color(&TActionBarColorMap::GetSelectedColor, TSystemColor::Highlight);
			if (Hot)
				Face = Color(&TActionBarColorMap::GetHotColor, TSystemColor::Highlight);
			Detail::DockFill(Dc, R, Face);
			Frame(R, FrameColor);
		}
		if (Group && Item.GetComponentCount())
		{
			const LONG Width = Detail::DropButtonWidth(Item, Dpi.Value);
			const LONG Center = R.right - Width / 2, Middle = (R.top + R.bottom) / 2;
			const auto Ink = Color(&TActionBarColorMap::GetFontColor, TSystemColor::ControlText);
			const LONG Half = Scaled(3);
			const std::array<POINT, 3> Points{ { { Center - Half, Middle - Half / 2 }, { Center + Half + 1, Middle - Half / 2 },
				{ Center, Middle + Half } } };
			Detail::FillDockPolygon(Dc, Points, Ink);
			R.right -= Width;
			if (Item.GetAction() && Hot)
				Detail::DockFill(Dc, { R.right, R.top + 2, R.right + 1, R.bottom - 2 }, FrameColor);
		}
		const bool Large = Group && Group->Rows == 1 && !Item.GetControl();
		const int Index = Item.EffectiveImageIndex();
		const auto Images = View_->ImagesFor(Item);
		const bool HasImage = Item.ShowGlyph && Images && Index >= 0 && static_cast<std::size_t>(Index) < Images.Get()->GetCount();
		const auto DrawImage = [&](LONG X, LONG Y)
		{
			auto View = Images.Get()->AcquireNativeView(Large ? TDpi(Dpi.Value * 2) : View_->ImageDpi());
			if (Disabled)
				Detail::DrawDisabledImage(Dc, View.GetHandle(), Index, X, Y);
			else
				ImageList_Draw(View.GetHandle(), Index, Dc, X, Y, ILD_TRANSPARENT);
		};
		RECT ArrowColumn{};
		if (Popup)
		{
			SIZE Box{ Scaled(Detail::PopupImage), Scaled(Detail::PopupImage) };
			if (HasImage)
				Box = View_->ImageSize(Item);
			const LONG Left = R.left + 1 + (Columns.Image - 1 - Box.cx) / 2;
			const LONG Top = R.top + (R.bottom - R.top - Box.cy) / 2;
			const RECT Check{ Left, Top, Left + Box.cx, Top + Box.cy };
			if (Marked)
			{
				auto Back = Color(&TActionBarColorMap::GetCheckedColor, TSystemColor::ControlFace);
				auto Mark = Color(&TActionBarColorMap::GetCheckMarkColor, TSystemColor::WindowText);
				if (Hot)
				{
					Back = Color(&TActionBarColorMap::GetSelectedCheckedColor, TSystemColor::ControlFace);
					Mark = Color(&TActionBarColorMap::GetSelectedCheckMarkColor, TSystemColor::WindowText);
				}
				Detail::DockFill(Dc, Check, Back);
				if (!HasImage)
					Detail::PaintCenteredGlyph(Dc, Check, Detail::MenuCheckGlyph, Mark, Dpi);
				const RECT CheckFrame{ Check.left, Check.top, Check.right + 1, Check.bottom + 1 };
				Frame(CheckFrame, Color(&TActionBarColorMap::GetCheckedFrameColor, TSystemColor::Shadow));
			}
			if (HasImage)
				DrawImage(Left, Top);
			const LONG ArrowLeft = R.right - (Columns.Right - Columns.ArrowLeft);
			ArrowColumn = RECT{ ArrowLeft, R.top, ArrowLeft + Scaled(Detail::PopupArrow), R.bottom };
			R.left += Columns.TextLeft + Columns.TextMargins.Left;
			R.right -= Columns.Right - Columns.TextRight + Columns.TextMargins.Right;
		}
		else if (MenuBar)
		{
			const auto TextMargins = Detail::MenuTextMargins(Dc);
			const LONG TextPadding = Scaled(Detail::MenuHeadingText);
			R.left += TextPadding;
			R.right -= TextPadding;
			if (HasImage)
			{
				const auto Size = View_->ImageSize(Item);
				DrawImage(R.left, (R.top + R.bottom - Size.cy) / 2);
				R.left += Size.cx + TextPadding;
			}
			R.left += TextMargins.Left;
			R.right -= TextMargins.Right;
		}
		else if (Large && HasImage)
		{
			const auto Size = Images.Get()->AcquireNativeView(TDpi(Dpi.Value * 2)).GetPixelSize();
			const LONG GlyphY = R.top + std::max<LONG>(0, (R.bottom - R.top - Size.Height - Scaled(20)) / 2);
			DrawImage((R.left + R.right - Size.Width) / 2, GlyphY);
			R.top = GlyphY + Size.Height;
			R.bottom = std::min(R.bottom, R.top + Scaled(20));
		}
		else
		{
			R.left += Pad;
			R.right -= Pad;
			R.right -= Detail::HostedEditorWidth(Item, Dpi.GetValue());
			if (HasImage)
			{
				const auto Size = View_->ImageSize(Item);
				DrawImage(R.left, (R.top + R.bottom - Size.cy) / 2);
				R.left += Size.cx + Pad;
			}
		}
		auto Ink = Hot ? Color(&TActionBarColorMap::GetSelectedFontColor, TSystemColor::HighlightText)
					   : Color(&TActionBarColorMap::GetFontColor, TSystemColor::WindowText);
		if (Disabled || Inactive)
			Ink = Color(&TActionBarColorMap::GetDisabledFontColor, TSystemColor::GrayText);
		::SetTextColor(Dc, Ink);
		if (Expander)
		{
			DrawTextW(Dc, L"⌄", 1, &Row.Rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			continue;
		}
		if (Popup && Item.GetComponentCount())
		{
			auto ArrowColor = Color(&TActionBarColorMap::GetGlyphColor, TSystemColor::WindowText);
			if (Hot)
				ArrowColor = Color(&TActionBarColorMap::GetSelectedGlyphColor, TSystemColor::HighlightText);
			const LONG Width = ArrowColumn.right - ArrowColumn.left;
			const LONG X = ArrowColumn.left + Width / 2 + Width % 2;
			const LONG Y = (ArrowColumn.top + ArrowColumn.bottom) / 2;
			const LONG Half = Scaled(2);
			const LONG Height = Scaled(4);
			const std::array<POINT, 3> Arrow{ POINT{ X - Half, Y - Height }, POINT{ X - Half, Y + Height }, POINT{ X + Half, Y } };
			Detail::FillDockPolygon(Dc, Arrow, ArrowColor);
		}
		if (View_->CaptionShown(Item))
		{
			auto Label = Item.EffectiveCaption();
			DrawTextW(Dc, Label.data(), static_cast<int>(Label.size()), &R,
				(Large ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | Prefix);
		}
		if (Popup)
		{
			const auto Shortcut = Detail::MenuShortcutText(Item);
			DrawTextW(Dc, Shortcut.c_str(), static_cast<int>(Shortcut.size()), &R, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		}
	}
	if (!Popup)
		return;
	// The frame of a dropdown stays open under the heading it hangs from.
	const RECT Joined = Detail::TActionBandUI::JoinedHeading(*this);
	Detail::DockFill(Dc, RECT{ 0, 0, 1, Client.bottom }, BorderColor);
	Detail::DockFill(Dc, RECT{ Client.right - 1, 0, Client.right, Client.bottom }, BorderColor);
	Detail::DockFill(Dc, RECT{ 0, Client.bottom - 1, Client.right, Client.bottom }, BorderColor);
	if (IsRectEmpty(&Joined))
	{
		Detail::DockFill(Dc, RECT{ 0, 0, Client.right, 1 }, BorderColor);
		return;
	}
	Detail::DockFill(Dc, RECT{ 0, 0, Joined.left + 1, 1 }, BorderColor);
	Detail::DockFill(Dc, RECT{ Joined.right - 1, 0, Client.right, 1 }, BorderColor);
}

void TActionMainMenuBar::Paint(HDC Dc, const RECT& Clip)
{
	TCustomActionBar::Paint(Dc, Clip);
	const auto Doc = MaximizedDocument();
	if (!Doc)
		return;
	Detail::TCanvasDcScope Saved(Dc);
	RECT Client{};
	GetClientRect(GetHandle(), &Client);
	const auto Dpi = *GetWindowDpi();
	auto* Bar = GetActionBar().Get();
	auto* Manager = Bar ? Bar->GetManager() : nullptr;
	auto* Map = Manager ? Manager->GetColorMap().Get() : nullptr;
	const auto Environment = Detail::ReadNativeColorEnvironment();
	auto Color = [&](auto Getter, TSystemColor Default)
	{
		return Detail::ProjectNativeColor(Map ? Detail::CommandPaintColor(*Map, Getter) : TColorValue{ Default }, Default, Environment).Color;
	};
	const auto W = Doc.Get()->GetHandle();
	for (const auto& [Command, R] : DocumentButtons(Client, Dpi.GetValue()))
	{
		const bool Hot = HotDocumentButton_ == Command && (!PressedDocumentButton_ || PressedDocumentButton_ == Command);
		if (Hot)
			Detail::DockFill(Dc, R,
				Color(PressedDocumentButton_ ? &TActionBarColorMap::GetSelectedColor : &TActionBarColorMap::GetHotColor, TSystemColor::Highlight));
		const auto Ink = Hot ? Color(&TActionBarColorMap::GetSelectedFontColor, TSystemColor::HighlightText)
							 : Color(&TActionBarColorMap::GetFontColor, TSystemColor::ControlText);
		Detail::DrawDocumentMenuButton(Dc, R, W, Command, Dpi.GetValue(), Ink);
	}
}
