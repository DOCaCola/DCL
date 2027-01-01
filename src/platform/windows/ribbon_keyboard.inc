namespace Detail
{
	TCustomActionBar* TRibbonAccess::HeaderBar(TRibbon& R, const TClassIdentity& Type)
	{
		for (std::size_t I = 0; I < R.GetControlCount(); ++I)
		{
			auto& Child = R.GetControl(I);
			if (Child.GetClassIdentity().IsA(Type) && Child.GetVisible())
				return static_cast<TCustomActionBar*>(&Child);
		}
		return nullptr;
	}

	TCustomActionBar* TRibbonAccess::OwningBar(TRibbon& R, const TActionClientItem& Item)
	{
		const auto Shows = [&](TCustomActionBar* Bar)
		{
			if (!Bar)
				return false;
			const auto Items = TActionBandUI::DisplayedItems(*Bar);
			return std::ranges::find(Items, &Item) != Items.end();
		};
		if (Shows(R.CommandGroup_.Get()))
			return R.CommandGroup_.Get();
		for (const auto* Type : { &TRibbonApplicationMenuBar::StaticIdentity(), &TRibbonQuickAccessToolbar::StaticIdentity() })
		{
			if (auto* Bar = HeaderBar(R, *Type); Shows(Bar))
				return Bar;
		}
		return nullptr;
	}

	// An editor fills the right end of the row of the action client that hosts it;
	// an editor no displayed client hosts keeps its authored bounds.
	TPixelBounds TRibbonAccess::EditorBounds(TRibbonGroup& Group, TControl& Editor, const TControlGeometry& Geometry, TDpi Dpi)
	{
		const auto Authored = TLayoutAccess::UnscrolledGeometry(Editor, Geometry, Dpi);
		for (auto* Item : TActionBandUI::DisplayedItems(Group))
		{
			if (Item->GetControl().Get() != &Editor)
				continue;
			const auto Cell = Group.GetItemRect(*Item);
			const int Inset = MulDiv(3, Dpi.GetValue(), 96);
			const int Height = std::min<int>(Authored.Height, Cell.bottom - Cell.top);
			return { Cell.right - Authored.Width - Inset, Cell.top + (Cell.bottom - Cell.top - Height) / 2, Authored.Width, Height };
		}
		return Authored;
	}

	namespace
	{
		TRibbon* ParentRibbon(const TControl& Child)
		{
			auto* Parent = Child.GetParent();
			return Parent && Parent->GetClassIdentity().IsA(TRibbon::StaticIdentity()) ? static_cast<TRibbon*>(Parent) : nullptr;
		}

		using TRibbonTarget = std::variant<TComponentRef<TRibbonPage>, TComponentRef<TRibbonGroup>, TComponentRef<TActionClientItem>>;

		TComponentRef<TComponent> TargetRef(const TRibbonTarget& Target)
		{
			return std::visit(
				[](const auto& Ref) -> TComponentRef<TComponent>
				{
					return Ref;
				},
				Target);
		}
	}

	void TRibbonAccess::PaintHeaderTips(TCustomActionBar& Bar, HDC Dc)
	{
		auto* R = ParentRibbon(Bar);
		if (!R || R->Level_ != TRibbon::TLevel::Tabs)
			return;
		for (auto* Item : TActionBandUI::DisplayedItems(Bar))
			PaintTip(Dc, Bar.GetItemRect(*Item), Item->GetKeyTip(), R->Current_.Get() == Item);
	}

	namespace
	{
		const TScreenTipsPopup* FindScreenTipsPopup(const TComponent& Owner, const TControl& Target)
		{
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
			{
				const auto& Child = Owner.GetComponent(I);
				if (Child.GetClassIdentity().IsA(TScreenTipsPopup::StaticIdentity()))
				{
					const auto& Popup = static_cast<const TScreenTipsPopup&>(Child);
					if (Popup.GetAssociate().Get() == &Target && Popup.GetScreenTip())
						return &Popup;
				}
				if (const auto* Nested = FindScreenTipsPopup(Child, Target))
					return Nested;
			}
			return nullptr;
		}

		const TScreenTipItem* FindScreenTip(const TScreenTipsManager& Manager, const TAction& Action)
		{
			for (std::size_t I = 0; I < Manager.GetComponentCount(); ++I)
			{
				const auto& Child = Manager.GetComponent(I);
				if (Child.GetClassIdentity().IsA(TScreenTipItem::StaticIdentity()))
				{
					const auto& Tip = static_cast<const TScreenTipItem&>(Child);
					if (Tip.GetAction().Get() == &Action)
						return &Tip;
				}
			}
			return nullptr;
		}
	} // namespace

	// A ribbon command shows the screen tip its ribbon's manager holds for the
	// command's action; any other control shows the tip a screen tips popup
	// associates with it.
	std::optional<TScreenTipText> TRibbonAccess::ScreenTip(TControl& Target)
	{
		const TScreenTipItem* Tip = nullptr;
		const TScreenTipsManager* Manager = nullptr;
		std::wstring Caption;
		if (Target.GetClassIdentity().IsA(TCustomActionBar::StaticIdentity()))
		{
			auto* Item = TActionBandUI::HintItem(static_cast<TCustomActionBar&>(Target));
			auto* Host = Target.GetParent();
			while (Host && !Host->GetClassIdentity().IsA(TRibbon::StaticIdentity()))
				Host = Host->GetParent();
			if (!Item || !Host || !Item->GetAction())
				return {};
			const auto Tips = static_cast<TRibbon*>(Host)->GetScreenTipsManager();
			if (!Tips)
				return {};
			Manager = Tips.Get();
			Tip = FindScreenTip(*Manager, *Item->GetAction().Get());
			Caption = Item->EffectiveCaption();
		}
		else
		{
			const TComponent* Root = &Target;
			while (Root->GetOwner())
				Root = Root->GetOwner();
			const auto* Popup = FindScreenTipsPopup(*Root, Target);
			if (!Popup)
				return {};
			Tip = Popup->GetScreenTip().Get();
			const auto Assigned = Popup->GetScreenTipManager();
			Manager = Assigned ? Assigned.Get() : static_cast<const TScreenTipsManager*>(Tip->GetOwner());
			if (const auto Action = Tip->GetAction())
				Caption = Action.Get()->GetCaption();
		}
		if (!Tip)
			return {};
		TScreenTipText Text{ std::wstring(Tip->GetHeader().empty() ? std::wstring_view(Caption) : Tip->GetHeader()),
			std::wstring(Tip->GetDescription()) };
		if (!Manager->GetFooter().empty())
		{
			if (!Text.Body.empty())
				Text.Body += L"\r\n\r\n";
			Text.Body += Manager->GetFooter();
		}
		// A tooltip shows its title only above body text.
		if (Text.Body.empty())
			std::swap(Text.Title, Text.Body);
		return Text;
	}

	void AttachScreenTips(TUiContext& Context)
	{
		struct TProvider final : TScreenTipProvider
		{
			std::optional<TScreenTipText> ScreenTip(TControl& Target) const override
			{
				return TRibbonAccess::ScreenTip(Target);
			}
		};

		static const TProvider Provider;
		Provider.Attach(Context);
	}

	RECT TRibbonAccess::Footer(const TRibbonGroup& G)
	{
		RECT R{};
		GetClientRect(G.GetHandle(), &R);
		R.top = std::max<LONG>(0, R.bottom - MulDiv(20, G.GetWindowDpi()->GetValue(), 96));
		return R;
	}

	void TRibbonAccess::Redraw(TRibbon& R)
	{
		for (const auto& Host : { R.PagePopup_, R.GroupPopup_ })
			if (Host)
				RedrawWindow(Host->Window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
		if (R.GetHandle())
			RedrawWindow(R.GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
	}

	void TRibbonAccess::PaintTip(HDC Dc, RECT Area, std::wstring_view Text, bool Current)
	{
		if (Current)
			DrawFocusRect(Dc, &Area);
		if (Text.empty() || IsRectEmpty(&Area))
			return;
		TCanvasDcScope Saved(Dc);
		SIZE Size{};
		GetTextExtentPoint32W(Dc, Text.data(), static_cast<int>(Text.size()), &Size);
		RECT Badge{ Area.left + 2, Area.bottom - Size.cy - 2, Area.left + Size.cx + 8, Area.bottom };
		FillRect(Dc, &Badge, ::Dcl::SystemColorBrush(COLOR_INFOBK));
		FrameRect(Dc, &Badge, ::Dcl::SystemColorBrush(COLOR_INFOTEXT));
		SetBkMode(Dc, TRANSPARENT);
		::SetTextColor(Dc, ::Dcl::SystemColor(COLOR_INFOTEXT));
		DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	}

	void TRibbonAccess::PaintTabs(TRibbon& R, HDC Dc)
	{
		if (R.Level_ != TRibbon::TLevel::Tabs)
			return;
		int Header = 0;
		for (size_t I = 0; I < R.GetPageCount(); ++I)
		{
			auto& Page = static_cast<TRibbonPage&>(R.GetPage(I));
			if (!Page.GetTabVisible())
				continue;
			RECT Area{};
			if (TabCtrl_GetItemRect(R.GetHandle(), Header, &Area))
				PaintTip(Dc, Area, Page.GetKeyTip(), R.Current_.Get() == &Page);
			++Header;
		}
	}

	void TRibbonAccess::PaintGroup(TRibbonGroup& G, HDC Dc)
	{
		auto* Page = G.GetParent();
		auto* R = Page ? ParentRibbon(*Page) : nullptr;
		if (!R)
			return;
		if (R->Level_ == TRibbon::TLevel::Groups)
			PaintTip(Dc, Footer(G), G.GetKeyTip(), R->Current_.Get() == &G);
		if (R->Level_ == TRibbon::TLevel::Groups || (R->Level_ == TRibbon::TLevel::Commands && R->CommandGroup_.Get() == &G))
		{
			for (auto* I : TActionBandUI::DisplayedItems(G))
				PaintTip(Dc, G.GetItemRect(*I), I->GetKeyTip(), R->Current_.Get() == I);
		}
	}

	bool TRibbonAccess::Route(TRibbon& R, HWND Input, UINT M, WPARAM W, LPARAM L)
	{
		using Level = TRibbon::TLevel;
		using Ref = TComponentRef<TComponent>;
		const Ref Self(R);
		const auto Options = [&]
		{
			std::vector<TRibbonTarget> Targets;
			if (R.Level_ == Level::Tabs)
			{
				if (auto* Menu = HeaderBar(R, TRibbonApplicationMenuBar::StaticIdentity()))
				{
					for (auto* I : TActionBandUI::DisplayedItems(*Menu))
						if (I->CanExecute())
							Targets.emplace_back(TComponentRef<TActionClientItem>(*I));
				}
				for (size_t I = 0; I < R.GetPageCount(); ++I)
					if (R.GetPage(I).GetTabVisible())
						Targets.emplace_back(TComponentRef<TRibbonPage>(static_cast<TRibbonPage&>(R.GetPage(I))));
				if (auto* Toolbar = HeaderBar(R, TRibbonQuickAccessToolbar::StaticIdentity()))
				{
					for (auto* I : TActionBandUI::DisplayedItems(*Toolbar))
						if (I->CanExecute())
							Targets.emplace_back(TComponentRef<TActionClientItem>(*I));
				}
			}
			else if (R.Level_ == Level::Groups)
			{
				if (auto P = R.GetActivePage())
				{
					for (size_t I = 0; I < P.Get()->GetControlCount(); ++I)
					{
						auto& Child = P.Get()->GetControl(I);
						if (Child.GetClassIdentity().IsA(TRibbonGroup::StaticIdentity()) && Child.GetVisible() && Child.GetEnabled())
							Targets.emplace_back(TComponentRef<TRibbonGroup>(static_cast<TRibbonGroup&>(Child)));
					}
				}
			}
			else if (R.Level_ == Level::Commands && R.CommandGroup_)
			{
				for (auto* I : TActionBandUI::DisplayedItems(*R.CommandGroup_.Get()))
					if (I->CanExecute())
						Targets.emplace_back(TComponentRef<TActionClientItem>(*I));
			}
			return Targets;
		};
		const auto Enter = [&](Level Next)
		{
			R.Level_ = Next;
			R.Prefix_.clear();
			const auto Entries = Options();
			R.Current_ = Entries.empty() ? Ref{} : TargetRef(Entries.front());
			Redraw(R);
		};
		if (M == WM_KEYDOWN && W == VK_F1 && (GetKeyState(VK_CONTROL) & 0x8000))
		{
			Enter(Level::Off);
			R.SetMinimized(!R.GetMinimized());
			return true;
		}
		if ((R.PagePopup_ || R.GroupPopup_) && PopupInput(R, Input, M, W, L))
			return true;
		if (M == WM_SYSKEYDOWN && W == VK_MENU)
		{
			if (!(L & (1ll << 30)))
				R.AltChord_ = false;
			return true;
		}
		if (M == WM_SYSKEYUP && W == VK_MENU && std::exchange(R.AltChord_, false))
			return true;
		if ((M == WM_KEYDOWN && W == VK_F10 && !(GetKeyState(VK_SHIFT) & 0x8000)) || (M == WM_SYSKEYUP && W == VK_MENU) ||
			(M == WM_SYSCOMMAND && (W & 0xfff0) == SC_KEYMENU && !L))
		{
			Enter(R.Level_ == Level::Off ? Level::Tabs : Level::Off);
			return true;
		}
		const bool AltTip = M == WM_SYSCHAR && iswalnum(static_cast<wchar_t>(W));
		if (R.Level_ == Level::Off && AltTip)
			Enter(Level::Tabs);
		if (R.Level_ == Level::Off)
			return false;
		if (M == WM_ACTIVATEAPP || M == WM_CANCELMODE || M == WM_LBUTTONDOWN || M == WM_RBUTTONDOWN || M == WM_NCLBUTTONDOWN)
		{
			Enter(Level::Off);
			return false;
		}
		if (R.Level_ == Level::Commands && (!R.CommandGroup_ || R.CommandGroup_.Get()->GetParent() != R.GetActivePage().Get()))
			Enter(Level::Groups);
		auto Targets = Options();
		auto At = std::ranges::find_if(Targets,
			[&](const TRibbonTarget& T)
			{
				return TargetRef(T).Get() == R.Current_.Get();
			});
		if (At == Targets.end())
		{
			At = Targets.begin();
			R.Current_ = Targets.empty() ? Ref{} : TargetRef(*At);
		}
		const auto Activate = [&](const TRibbonTarget& Target, bool Tip)
		{
			if (const auto* Page = std::get_if<TComponentRef<TRibbonPage>>(&Target))
			{
				R.SetActivePage(*Page);
				if (Self && R.GetActivePage() && R.GetActivePage().Get() == Page->Get())
				{
					if (R.Minimized_)
						ShowPage(R);
					if (Self)
						Enter(Level::Groups);
				}
			}
			else if (const auto* Group = std::get_if<TComponentRef<TRibbonGroup>>(&Target))
			{
				auto* G = Group->Get();
				if (Tip && !G->GetCollapsed() && G->GetDialogAction())
				{
					auto A = G->GetDialogAction();
					Enter(Level::Off);
					ClosePopup(R);
					if (A)
						A.Get()->Execute();
				}
				else
				{
					if (G->GetCollapsed())
						G->SetDroppedDown(true);
					if (!Self || !*Group)
						return;
					R.CommandGroup_ = *Group;
					Enter(Level::Commands);
				}
			}
			else
			{
				const auto& Command = std::get<TComponentRef<TActionClientItem>>(Target);
				auto* Item = Command.Get();
				auto* Bar = OwningBar(R, *Item);
				if (!Bar)
					return;
				const TComponentRef<TCustomActionBar> Owner(*Bar);
				Enter(Level::Off);
				if (Owner && Command)
					TActionBandUI::Activate(*Owner.Get(), *Command.Get());
			}
		};
		if (M == WM_CHAR || M == WM_SYSCHAR)
		{
			R.AltChord_ = M == WM_SYSCHAR;
			if (!iswalnum(static_cast<wchar_t>(W)))
				return false;
			R.Prefix_ += static_cast<wchar_t>(towupper(static_cast<wchar_t>(W)));
			bool Prefix = false;
			const auto Match = [&](std::wstring_view Text)
			{
				std::wstring Key(Text);
				std::ranges::transform(Key, Key.begin(),
					[](wchar_t C)
					{
						return static_cast<wchar_t>(towupper(C));
					});
				Prefix |= Key.starts_with(R.Prefix_);
				return Key == R.Prefix_;
			};
			for (const auto& T : Targets)
			{
				if (std::visit(
						[&](const auto& Ref)
						{
							return Match(Ref.Get()->GetKeyTip());
						},
						T))
				{
					Activate(T, true);
					return true;
				}
				if (const auto* Group = std::get_if<TComponentRef<TRibbonGroup>>(&T))
				{
					for (auto* Item : TActionBandUI::DisplayedItems(*Group->Get()))
					{
						if (Item->CanExecute() && Match(Item->GetKeyTip()))
						{
							R.CommandGroup_ = *Group;
							Activate(TComponentRef<TActionClientItem>(*Item), true);
							return true;
						}
					}
				}
			}
			if (!Prefix)
				R.Prefix_.clear();
			return true;
		}
		if (M != WM_KEYDOWN && M != WM_SYSKEYDOWN)
			return false;
		if (W == VK_ESCAPE)
		{
			Enter(R.Level_ == Level::Commands ? Level::Groups : R.Level_ == Level::Groups ? Level::Tabs : Level::Off);
			return true;
		}
		if (W == VK_RETURN || W == VK_SPACE || (W == VK_DOWN && R.Level_ == Level::Tabs))
		{
			if (At != Targets.end())
				Activate(*At, false);
			return true;
		}
		if (W != VK_LEFT && W != VK_RIGHT && W != VK_DOWN && W != VK_UP && W != VK_TAB)
			return false;
		if (Targets.empty())
			return true;
		const bool Back = W == VK_LEFT || W == VK_UP || (W == VK_TAB && GetKeyState(VK_SHIFT) < 0);
		size_t I = static_cast<size_t>(At - Targets.begin());
		I = (I + (Back ? Targets.size() - 1 : 1)) % Targets.size();
		R.Current_ = TargetRef(Targets[I]);
		R.Prefix_.clear();
		Redraw(R);
		return true;
	}
}

void TRibbonGroup::Paint(HDC Dc, const RECT& Clip)
{
	if (Compact_ && !Open_)
	{
		RECT Client{};
		GetClientRect(GetHandle(), &Client);
		Detail::TRibbonAccess::PaintButton(*this, Dc, Client);
		Detail::TRibbonAccess::PaintGroup(*this, Dc);
		return;
	}
	TCustomActionBar::Paint(Dc, Clip);
	Detail::TCanvasDcScope Saved(Dc);
	SetBkMode(Dc, TRANSPARENT);
	auto Footer = Detail::TRibbonAccess::Footer(*this);
	RECT Bounds{};
	GetClientRect(GetHandle(), &Bounds);
	if (Detail::DarkModeEnabled())
	{
		RECT Edge{ Bounds.right - 1, Bounds.top, Bounds.right, Bounds.bottom };
		FillRect(Dc, &Edge, SystemColorBrush(COLOR_3DSHADOW));
	}
	else
		DrawEdge(Dc, &Bounds, EDGE_ETCHED, BF_RIGHT);
	if (DialogAction_)
	{
		RECT Launcher = Footer;
		Launcher.left = std::max(Footer.left, Footer.right - (Footer.bottom - Footer.top));
		Footer.right = Launcher.left;
		const auto Theme = ExistingSession(GetContext())->Themes.Prepare(*GetWindowDpi(), L"TOOLBAR");
		if (Theme)
			DrawThemeBackground(Theme->GetHandle(), Dc, TP_BUTTON, LauncherPressed_ ? TS_PRESSED : TS_NORMAL, &Launcher, nullptr);
		DrawTextW(Dc, L"↘", 1, &Launcher, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	}
	const auto Text = GetCaption();
	DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Footer, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
	Detail::TRibbonAccess::PaintGroup(*this, Dc);
}

bool TRibbonGroup::Input(const TCustomInput& V)
{
	if (Compact_ && !Open_)
	{
		RECT Client{};
		GetClientRect(GetHandle(), &Client);
		const bool Over = PtInRect(&Client, { V.ClientPosition.X, V.ClientPosition.Y });
		if (V.Kind == TCustomInputKind::PointerMove && ButtonHot_ != Over)
		{
			ButtonHot_ = Over;
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, GetHandle() };
			TrackMouseEvent(&Track);
			Invalidate();
		}
		if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
		{
			ButtonDown_ = true;
			Invalidate();
			return true;
		}
		if (V.Kind == TCustomInputKind::Cancel || V.Kind == TCustomInputKind::PointerUp)
		{
			const bool Press = std::exchange(ButtonDown_, false);
			Invalidate();
			if (Over && Press && V.Kind == TCustomInputKind::PointerUp)
				SetDroppedDown(true);
			return Press;
		}
		return false;
	}
	auto R = Detail::TRibbonAccess::Footer(*this);
	R.left = std::max(R.left, R.right - (R.bottom - R.top));
	const bool Hit = DialogAction_ && PtInRect(&R, { V.ClientPosition.X, V.ClientPosition.Y });
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left && Hit)
	{
		LauncherPressed_ = true;
		Invalidate();
		return true;
	}
	if (V.Kind == TCustomInputKind::Cancel || (V.Kind == TCustomInputKind::PointerUp && V.Button == TPointerButton::Left))
	{
		if (std::exchange(LauncherPressed_, false))
		{
			Invalidate();
			if (Hit && V.Kind == TCustomInputKind::PointerUp)
			{
				const auto Action = DialogAction_;
				CommandChosen();
				if (Action)
					Action.Get()->Execute();
			}
			return true;
		}
	}
	return TCustomActionBar::Input(V);
}
