namespace Detail
{
	// Only the native parent changes. The same page or group, its editors and its
	// action clients remain part of the ribbon's control tree while it is open.
	struct TRibbonPopup
	{
		TComponentRef<TWinControl> Child;
		HWND Window = nullptr, Parent = nullptr, Focus = nullptr;
		RECT Slot{};

		static LRESULT CALLBACK Procedure(HWND Window, UINT M, WPARAM W, LPARAM L)
		{
			if (M == WM_NCCREATE)
				SetWindowLongPtrW(Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(L)->lpCreateParams));
			auto* Host = reinterpret_cast<TRibbonPopup*>(GetWindowLongPtrW(Window, GWLP_USERDATA));
			if (M == WM_MOUSEACTIVATE)
				return MA_NOACTIVATE;
			if (M == WM_CLOSE)
			{
				// Return the borrowed child to its native parent before destroying the popup.
				if (auto* Content = Host->Child.Get())
				{
					const auto Native = ExistingSession(Content->GetContext());
					try
					{
						TDispatchScope Scope(Native->Context);
						TRibbonAccess::CloseHost(*Content, true);
					}
					catch (...)
					{
						Native->Report(std::current_exception());
					}
				}
				return 0;
			}
			if (M == WM_NCDESTROY && Host)
			{
				Host->Window = nullptr;
				SetWindowLongPtrW(Window, GWLP_USERDATA, 0);
			}
			return DefWindowProcW(Window, M, W, L);
		}

		bool Contains(HWND Target) const
		{
			return Target && (Window == Target || IsChild(Window, Target));
		}

		TRibbonPopup(TRibbon& Ribbon, TWinControl& Content, RECT Anchor, int Width, int Height)
			: Child(Content)
			, Focus(GetFocus())
		{
			const auto& Class = ExistingSession(Ribbon.GetContext())->AuxiliaryWindowClass(Procedure, TWindowClassKind::RibbonPopup);
			RECT Frame{ 0, 0, Width, Height };
			constexpr auto Style = WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
			constexpr auto Extended = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
			AdjustWindowRectExForDpi(&Frame, Style, FALSE, Extended, Ribbon.GetWindowDpi()->GetValue());
			const POINT Point{ Anchor.left, Anchor.bottom };
			const SIZE Size{ Frame.right - Frame.left, Frame.bottom - Frame.top };
			RECT Bounds{};
			if (!CalculatePopupWindowPosition(&Point, &Size, TPM_VERTICAL | TPM_WORKAREA, &Anchor, &Bounds))
				NativeError("CalculatePopupWindowPosition");
			Window = CreateWindowExW(Extended, Class.Name(), L"", Style, Bounds.left, Bounds.top, Size.cx, Size.cy,
				GetAncestor(Ribbon.GetHandle(), GA_ROOT), nullptr, Class.Module(), this);
			if (!Window)
				NativeError("CreateWindowExW ribbon popup");
		}

		void Show()
		{
			auto& Control = *Child.Get();
			TControlAccess::RealizeIfShowing(Control);
			TControlAccess::RefreshVisibility(Control);
			const auto Content = Control.GetHandle();
			if (!Content)
				throw std::logic_error("A ribbon popup requires a realized control.");
			Parent = ::GetParent(Content);
			GetWindowRect(Content, &Slot);
			MapWindowPoints(nullptr, Parent, reinterpret_cast<POINT*>(&Slot), 2);
			RECT Client{};
			GetClientRect(Window, &Client);
			if (!::SetParent(Content, Window))
				NativeError("SetParent ribbon popup");
			SetWindowPos(Content, nullptr, 0, 0, Client.right, Client.bottom, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
			TLayoutAccess::Request(Control, false);
			TLayoutAccess::Flush(Control);
			ShowWindow(Window, SW_SHOWNOACTIVATE);
			InvalidateRect(Parent, &Slot, FALSE);
		}

		void Restore(bool RestoreFocus)
		{
			if (RestoreFocus && Contains(GetFocus()) && IsWindow(Focus) && IsWindowVisible(Focus))
				::SetFocus(Focus);
			const auto Content = Child ? Child.Get()->GetHandle() : nullptr;
			if (Parent && Content && ::GetParent(Content) == Window && IsWindow(Parent))
			{
				::SetParent(Content, Parent);
				SetWindowPos(Content, nullptr, Slot.left, Slot.top, Slot.right - Slot.left, Slot.bottom - Slot.top, SWP_NOACTIVATE | SWP_NOZORDER);
			}
		}

		~TRibbonPopup()
		{
			if (IsWindow(Window))
			{
				Restore(false);
				DestroyWindow(Window);
			}
		}
	};

	void TRibbonAccess::ClosePopup(TRibbon& R, bool GroupOnly, bool RestoreFocus)
	{
		if (auto Popup = std::exchange(R.GroupPopup_, {}))
		{
			Popup->Restore(RestoreFocus);
			if (auto* G = static_cast<TRibbonGroup*>(Popup->Child.Get()))
				G->PresentGroup(G->Compact_, false);
		}
		if (!GroupOnly)
		{
			if (auto Popup = std::exchange(R.PagePopup_, {}))
			{
				Popup->Restore(RestoreFocus);
				if (Popup->Child)
					TControlAccess::RefreshVisibility(*Popup->Child.Get());
			}
		}
	}

	void TRibbonAccess::ShowPage(TRibbon& R)
	{
		const auto Page = R.GetActivePage();
		if (!Page || R.PagePopup_ || !IsWindowVisible(R.GetHandle()))
			return;
		RECT Anchor{};
		GetWindowRect(R.GetHandle(), &Anchor);
		const auto Dpi = *R.GetWindowDpi();
		const auto Height = TLayoutAccess::UnscrolledGeometry(R, R.GetGeometry(), Dpi).Height;
		const auto Body = Areas(R, { 0, 0, Anchor.right - Anchor.left, Height }, Dpi).Body;
		auto Host = std::make_shared<TRibbonPopup>(R, *Page.Get(), Anchor, Body.right, Body.bottom - Body.top);
		R.PagePopup_ = Host;
		try
		{
			Host->Show();
		}
		catch (...)
		{
			ClosePopup(R);
			throw;
		}
	}

	void TRibbonAccess::ShowGroup(TRibbonGroup& G, bool Value)
	{
		if (G.Open_ == Value || !G.Compact_ || !G.GetParent())
			return;
		auto* Owner = G.GetParent()->GetParent();
		if (!Owner || !Owner->GetClassIdentity().IsA(TRibbon::StaticIdentity()) || !G.HandleAllocated())
			return;
		auto* R = static_cast<TRibbon*>(Owner);
		ClosePopup(*R, true);
		if (!Value || !IsWindowVisible(G.GetHandle()) || !IsWindowEnabled(G.GetHandle()))
			return;
		RECT Anchor{};
		GetWindowRect(G.GetHandle(), &Anchor);
		auto Host = std::make_shared<TRibbonPopup>(*R, G, Anchor, G.ExpandedWidth_, Anchor.bottom - Anchor.top);
		R->GroupPopup_ = Host;
		try
		{
			G.PresentGroup(true, true);
			if (R->GroupPopup_ == Host)
				Host->Show();
		}
		catch (...)
		{
			ClosePopup(*R, true);
			throw;
		}
	}

	bool TRibbonAccess::PopupInput(TRibbon& R, HWND Input, UINT M, WPARAM W, LPARAM L)
	{
		const auto Within = [&](HWND Target)
		{
			return (R.GroupPopup_ && R.GroupPopup_->Contains(Target)) || (R.PagePopup_ && R.PagePopup_->Contains(Target));
		};
		// A hosted editor can own a native list popup outside the ribbon window tree.
		if (const auto* Pending = ExistingSession(R.GetContext())->PendingWidgets; Pending)
		{
			if (Within(TWidgetAccess::PopupHost(*Pending, Input)) ||
				(M == WM_KEYDOWN && W == VK_ESCAPE && Within(TWidgetAccess::PopupHost(*Pending, GetCapture()))))
				return false;
		}
		if (M == WM_ACTIVATE && Within(reinterpret_cast<HWND>(L)))
			return false;
		if (M == WM_KEYDOWN && W == VK_ESCAPE)
		{
			ClosePopup(R, R.GroupPopup_ != nullptr);
			return R.Level_ == TRibbon::TLevel::Off;
		}
		if (M == WM_LBUTTONDOWN || M == WM_RBUTTONDOWN || M == WM_NCLBUTTONDOWN || M == WM_MBUTTONDOWN)
		{
			if (!R.GroupPopup_ || !R.GroupPopup_->Contains(Input))
				ClosePopup(R, R.PagePopup_ && R.PagePopup_->Contains(Input));
		}
		if (M == WM_CANCELMODE || M == WM_ACTIVATEAPP || M == WM_ACTIVATE)
		{
			ClosePopup(R, false, false);
			R.Level_ = TRibbon::TLevel::Off;
		}
		return false;
	}

	void TRibbonAccess::CloseHost(TWinControl& Content, bool Dismiss)
	{
		auto* Owner = Content.GetParent();
		if (Owner && Owner->GetClassIdentity().IsA(TRibbonPage::StaticIdentity()))
			Owner = Owner->GetParent();
		if (!Owner || !Owner->GetClassIdentity().IsA(TRibbon::StaticIdentity()))
			return;
		auto& R = static_cast<TRibbon&>(*Owner);
		const bool Group = R.GroupPopup_ && R.GroupPopup_->Child.Get() == &Content;
		if (!Group && (!R.PagePopup_ || R.PagePopup_->Child.Get() != &Content))
			return;
		if (Dismiss)
			R.Level_ = TRibbon::TLevel::Off;
		ClosePopup(R, Group, Dismiss);
	}
}

HWND TRibbonPage::NativeParentWindow() const
{
	if (auto* Container = GetParent(); Container && Container->GetClassIdentity().IsA(TRibbon::StaticIdentity()))
	{
		const auto& Host = static_cast<TRibbon*>(Container)->PagePopup_;
		if (Host && Host->Child.Get() == this)
			return Host->Window;
	}
	return TTabSheet::NativeParentWindow();
}

void TRibbonPage::ApplyNativePixelBounds(TPixelBounds Value)
{
	if (NativeParentWindow() == TTabSheet::NativeParentWindow())
		TTabSheet::ApplyNativePixelBounds(Value);
}

HWND TRibbonGroup::NativeParentWindow() const
{
	if (Open_)
	{
		if (auto* Container = GetParent() ? GetParent()->GetParent() : nullptr;
			Container && Container->GetClassIdentity().IsA(TRibbon::StaticIdentity()))
		{
			const auto& Host = static_cast<TRibbon*>(Container)->GroupPopup_;
			if (Host && Host->Child.Get() == this)
				return Host->Window;
		}
	}
	return TCustomActionBar::NativeParentWindow();
}

void TRibbonGroup::ApplyNativePixelBounds(TPixelBounds Value)
{
	if (!Open_)
		TCustomActionBar::ApplyNativePixelBounds(Value);
}

bool TRibbonPage::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	if (GetMode() == TCreationMode::Design || Layout.Work.MeasuringAnchors || Layout.Overrides)
		return false;
	std::vector<TRibbonGroup*> Groups;
	const auto Area = Layout.Work.Remaining;
	int Available = std::max(0L, Area.right - Area.left), Needed = 0;
	for (auto* Child : Layout.Children)
	{
		if (Child->GetAlign() != TAlign::Left && Child->GetAlign() != TAlign::Right)
			continue;
		const int Width = Detail::TLayoutAccess::UnscrolledGeometry(*Child, Layout.GeometryOf(*Child), Layout.Dpi).Width;
		Available -= Detail::TLayoutAccess::Margins(*Child, Layout.Dpi).Width();
		if (!Child->GetClassIdentity().IsA(TRibbonGroup::StaticIdentity()))
		{
			Available -= Width;
			continue;
		}
		auto& G = static_cast<TRibbonGroup&>(*Child);
		Groups.push_back(&G);
		G.ExpandedWidth_ = std::max(Width, G.MeasureItemsWidth());
		G.SlotWidth_ = G.ExpandedWidth_;
		Needed += G.SlotWidth_;
	}
	if (Groups.empty())
		return false;
	std::stable_sort(Groups.begin(), Groups.end(),
		[](auto* A, auto* B)
		{
			return A->GetLayoutOrder() < B->GetLayoutOrder();
		});
	// Reduce the last groups first. Always start with the authored and measured
	// widths so a growing page reverses exactly the same decisions.
	const int Compact = std::max(1, std::min(MulDiv(68, Layout.Dpi.GetValue(), 96), Available / static_cast<int>(Groups.size())));
	for (auto* Group : Groups | std::views::reverse)
	{
		if (Needed <= Available)
			break;
		Group->SlotWidth_ = std::min(Compact, Group->ExpandedWidth_);
		Needed -= Group->ExpandedWidth_ - Group->SlotWidth_;
	}
	return false;
}

std::optional<TControl::TAlignedWidths> TRibbonGroup::AlignedWidths(int, int Margin, TDpi) const
{
	if (!SlotWidth_)
		return {};
	return TAlignedWidths{ SlotWidth_ + Margin, SlotWidth_ + Margin };
}

void TRibbonPage::AlignClientArea(const RECT&)
{
	for (std::size_t Index = 0; Index < GetControlCount(); ++Index)
	{
		auto& Child = GetControl(Index);
		if (!Child.GetClassIdentity().IsA(TRibbonGroup::StaticIdentity()))
			continue;
		auto& G = static_cast<TRibbonGroup&>(Child);
		const bool Collapsed = G.SlotWidth_ < G.ExpandedWidth_;
		if (!Collapsed && G.Open_)
			G.SetDroppedDown(false);
		G.PresentGroup(Collapsed, G.Open_);
	}
}

void TRibbonGroup::PresentGroup(bool Compact, bool Open)
{
	if (Compact_ == Compact && Open_ == Open)
		return;
	Compact_ = Compact;
	Open_ = Open;
	ButtonHot_ = ButtonDown_ = false;
	if (!GetHandle())
		return;
	for (std::size_t Index = 0; Index < GetControlCount(); ++Index)
	{
		if (auto* Child = Detail::TControlAccess::Window(GetControl(Index)))
		{
			Detail::TControlAccess::RealizeIfShowing(*Child);
			Detail::TControlAccess::RefreshVisibility(*Child);
		}
	}
	Detail::TLayoutAccess::Request(*this, false);
	Detail::TLayoutAccess::Flush(*this);
	Detail::NativeAccessibleSubtreeChanged(*this);
	Invalidate();
}

void Detail::TRibbonAccess::PaintButton(TRibbonGroup& G, HDC Dc, RECT Area)
{
	TCanvasDcScope Saved(Dc);
	SetBkMode(Dc, TRANSPARENT);
	const auto Theme = ExistingSession(G.GetContext())->Themes.Prepare(*G.GetWindowDpi(), L"TOOLBAR");
	const bool Down = G.Open_ || G.ButtonDown_;
	if (Theme && !DarkModeEnabled())
		DrawThemeBackground(Theme->GetHandle(), Dc, TP_BUTTON, Down ? TS_PRESSED : G.ButtonHot_ ? TS_HOT : TS_NORMAL, &Area, nullptr);
	else
		FillRect(Dc, &Area, SystemColorBrush(Down ? COLOR_HIGHLIGHT : G.ButtonHot_ ? COLOR_BTNHIGHLIGHT : COLOR_BTNFACE));
	SetTextColor(Dc, SystemColor(!G.GetEnabled() ? COLOR_GRAYTEXT : Down && DarkModeEnabled() ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT));
	const auto Caption = G.GetCaption();
	const int Arrow = MulDiv(16, G.GetWindowDpi()->GetValue(), 96);
	Area.bottom -= Arrow;
	DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Area, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
	Area.top = Area.bottom - Arrow / 2;
	Area.bottom += Arrow;
	DrawTextW(Dc, L"\u25be", 1, &Area, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void TRibbonPage::Paint(HDC Dc, const RECT& Clip)
{
	TTabSheet::Paint(Dc, Clip);
	if (GetParent() && GetParent()->GetClassIdentity().IsA(TRibbon::StaticIdentity()))
	{
		const auto& Host = static_cast<TRibbon*>(GetParent())->GroupPopup_;
		if (Host && Host->Parent == GetHandle() && Host->Child)
			Detail::TRibbonAccess::PaintButton(static_cast<TRibbonGroup&>(*Host->Child.Get()), Dc, Host->Slot);
	}
}

bool TRibbonGroup::PresentsChild(const TWinControl&) const
{
	return !Compact_ || Open_;
}

bool TRibbonGroup::GetCollapsed() const
{
	GetContext().CheckThread();
	return Compact_;
}

bool TRibbonGroup::GetDroppedDown() const
{
	GetContext().CheckThread();
	return Open_;
}

void TRibbonGroup::SetDroppedDown(bool Value)
{
	CheckMutable();
	Detail::TRibbonAccess::ShowGroup(*this, Value);
}

std::vector<TActionClientItem*> TRibbonGroup::GetDisplayedItems() const
{
	if (Compact_ && !Open_)
		return {};
	return TCustomActionBar::GetDisplayedItems();
}

void TRibbonGroup::CommandChosen()
{
	if (auto* R = GetParent() ? GetParent()->GetParent() : nullptr; R && R->GetClassIdentity().IsA(TRibbon::StaticIdentity()))
		Detail::TRibbonAccess::ClosePopup(static_cast<TRibbon&>(*R));
}

void TRibbonGroup::NativeHandleReleasing()
{
	Detail::TRibbonAccess::CloseHost(*this, false);
	TCustomActionBar::NativeHandleReleasing();
}

void TRibbonPage::NativeHandleReleasing()
{
	Detail::TRibbonAccess::CloseHost(*this, false);
	TTabSheet::NativeHandleReleasing();
}

void TRibbon::NativeHandleReleasing()
{
	Detail::TRibbonAccess::ClosePopup(*this, false, false);
	TPageControl::NativeHandleReleasing();
}

void TRibbon::ActivePageChanged(TComponentRef<TTabSheet>, TComponentRef<TTabSheet>)
{
	Detail::TRibbonAccess::ClosePopup(*this);
}

bool TRibbon::GetMinimized() const
{
	GetContext().CheckThread();
	return Minimized_;
}

bool TRibbon::GetPagePopupVisible() const
{
	GetContext().CheckThread();
	return PagePopup_ != nullptr;
}

void TRibbon::SetMinimized(bool Value)
{
	CheckMutable();
	if (Minimized_ == Value)
		return;
	Detail::TRibbonAccess::ClosePopup(*this);
	Minimized_ = Value;
	if (!GetHandle())
		return;
	if (auto Page = GetActivePage())
	{
		Detail::TControlAccess::RealizeIfShowing(*Page.Get());
		Detail::TControlAccess::RefreshVisibility(*Page.Get());
	}
	if (auto* Container = GetParent())
	{
		Detail::TLayoutAccess::Request(*Container, false);
		Detail::TLayoutAccess::Flush(*Container);
	}
	InvalidateRect(GetHandle(), nullptr, FALSE);
}

bool TRibbon::PresentsChild(const TWinControl& C) const
{
	return !Minimized_ || !C.GetClassIdentity().IsA(TTabSheet::StaticIdentity()) || (PagePopup_ && PagePopup_->Child.Get() == &C);
}

std::optional<TPixelSize> TRibbon::MeasureAutomaticSize(int Width) const
{
	if (Minimized_ && GetHandle())
		return TPixelSize{ Width, Detail::TRibbonAccess::Areas(const_cast<TRibbon&>(*this), { 0, 0, Width, INT_MAX }, *GetWindowDpi()).Strip.bottom };
	return TPageControl::MeasureAutomaticSize(Width);
}

TPixelSize TRibbon::GetContentMinimumPixelSize() const
{
	if (Minimized_)
		return {};
	return TPageControl::GetContentMinimumPixelSize();
}
