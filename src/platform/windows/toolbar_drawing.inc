namespace Detail
{
	// The face and frame of a flat toolbar button: under the pointer, held down,
	// checked, and checked under the pointer. A button at rest or disabled shows
	// the bar.
	struct TFlatButtonFace
	{
		COLORREF Background;
		COLORREF Border;
	};

	std::optional<TFlatButtonFace> FlatButtonFace(UINT ItemState)
	{
		const auto& Colors = DockPalette().CommandBar;
		if (ItemState & CDIS_DISABLED)
			return {};
		const bool Hot = ItemState & CDIS_HOT;
		if (ItemState & CDIS_CHECKED)
		{
			if (Hot)
				return TFlatButtonFace{ Colors.MenuPopupHovered.CheckmarkBackground, Colors.ToolbarButtonCheckedHovered.Border };
			return TFlatButtonFace{ Colors.ToolbarButtonChecked.Background, Colors.ToolbarButtonChecked.Border };
		}
		if (ItemState & CDIS_SELECTED)
			return TFlatButtonFace{ Colors.ToolbarButtonPressed.Background, Colors.ToolbarButtonPressed.Border };
		if (Hot)
			return TFlatButtonFace{ Colors.MenuTopLevelHeaderHovered.Background, Colors.ToolbarButtonChecked.Border };
		return {};
	}

	void FillFramed(HDC Dc, const RECT& Area, COLORREF Fill, COLORREF Border)
	{
		DockFill(Dc, Area, Fill);
		SetDCBrushColor(Dc, Border);
		FrameRect(Dc, &Area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	}

	// A down arrow five pixels wide and three high, its center at Middle.
	void DrawFlatArrow(HDC Dc, POINT Middle, COLORREF Color, TDpi Dpi)
	{
		const LONG One = DockPixels(1, Dpi);
		const LONG Two = DockPixels(2, Dpi);
		const std::array<POINT, 3> Points{ POINT{ Middle.x - Two, Middle.y - One }, POINT{ Middle.x + Two + One, Middle.y - One },
			POINT{ Middle.x, Middle.y + Two } };
		FillDockPolygon(Dc, Points, Color);
	}

	POINT FlatArrowMiddle(const RECT& Area)
	{
		return POINT{ Area.left + (Area.right - Area.left) / 2 + (Area.right - Area.left) % 2, (Area.top + Area.bottom) / 2 };
	}

	std::wstring FlatButtonText(HWND Window, int Command)
	{
		const auto Length = SendMessageW(Window, TB_GETBUTTONTEXTW, Command, 0);
		if (Length <= 0)
			return {};
		std::wstring Text(static_cast<std::size_t>(Length) + 1, L'\0');
		SendMessageW(Window, TB_GETBUTTONTEXTW, Command, reinterpret_cast<LPARAM>(Text.data()));
		Text.resize(static_cast<std::size_t>(Length));
		return Text;
	}

	// One button: the face and frame of its state, the split line and arrow of a
	// drop-down button, the glyph (grayed when disabled) and the caption. The
	// toolbar keeps its own layout, so the parts are placed in the rectangles it
	// reports.
	void DrawToolbarButton(HWND Window, const NMTBCUSTOMDRAW& Draw, TDpi Dpi)
	{
		const auto& Colors = DockPalette().CommandBar;
		const auto Dc = Draw.nmcd.hdc;
		const auto Command = static_cast<int>(Draw.nmcd.dwItemSpec);
		const auto State = Draw.nmcd.uItemState;
		const bool Hot = State & CDIS_HOT;
		const bool Disabled = State & CDIS_DISABLED;
		TBBUTTONINFOW Info{};
		Info.cbSize = sizeof(Info);
		Info.dwMask = TBIF_IMAGE | TBIF_STYLE;
		const auto Index = SendMessageW(Window, TB_GETBUTTONINFOW, Command, reinterpret_cast<LPARAM>(&Info));
		RECT Button = Draw.nmcd.rc;
		if (const auto Face = FlatButtonFace(State))
			FillFramed(Dc, Button, Face->Background, Face->Border);
		if (Info.fsStyle & BTNS_DROPDOWN)
		{
			RECT Arrow{};
			SendMessageW(Window, TB_GETITEMDROPDOWNRECT, Index, reinterpret_cast<LPARAM>(&Arrow));
			if (Hot && !(State & CDIS_SELECTED))
			{
				const RECT Split{ Arrow.left, Button.top, Arrow.left + DockPixels(1, Dpi), Button.bottom };
				DockFill(Dc, Split, Colors.ToolbarButtonChecked.Border);
			}
			const auto ArrowColor = Hot ? Colors.MenuPopupHovered.Arrow : Colors.MenuPopupDefault.Arrow;
			const auto Ink = Disabled && DarkModeEnabled() ? SystemColor(COLOR_GRAYTEXT) : ArrowColor;
			DrawFlatArrow(Dc, FlatArrowMiddle(Arrow), Ink, Dpi);
			Button.right = Arrow.left;
		}
		const auto Text = FlatButtonText(Window, Command);
		const bool Caption = (Info.fsStyle & BTNS_SHOWTEXT) && !Text.empty();
		const LONG Inset = LOWORD(SendMessageW(Window, TB_GETPADDING, 0, 0)) / 2;
		LONG TextLeft = Button.left + Inset;
		const auto Images = reinterpret_cast<HIMAGELIST>(SendMessageW(Window, TB_GETIMAGELIST, 0, 0));
		if (Images && Info.iImage >= 0)
		{
			int Width = 0;
			int Height = 0;
			ImageList_GetIconSize(Images, &Width, &Height);
			const LONG Left = Caption ? Button.left + Inset : (Button.left + Button.right - Width) / 2;
			const LONG Top = (Button.top + Button.bottom - Height) / 2;
			if (Disabled)
				DrawDisabledImage(Dc, Images, Info.iImage, Left, Top);
			else
				ImageList_Draw(Images, Info.iImage, Dc, Left, Top, ILD_TRANSPARENT);
			TextLeft = Left + Width + Draw.iListGap;
		}
		if (!Caption)
			return;
		SetBkMode(Dc, TRANSPARENT);
		const auto DisabledText = DarkModeEnabled() ? SystemColor(COLOR_GRAYTEXT) : Colors.MenuPopupDisabled.Text;
		SetTextColor(Dc, Disabled ? DisabledText : Colors.MenuDefault.Text);
		const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
		const auto Previous = SelectObject(Dc, Font);
		RECT Area{ TextLeft, Button.top, Button.right - Inset, Button.bottom };
		// Mnemonic underlines follow the keyboard cues of the toolbar window.
		const bool HideUnderlines = SendMessageW(Window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL;
		DrawTextW(Dc, Text.c_str(), static_cast<int>(Text.size()), &Area,
			DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | (HideUnderlines ? DT_HIDEPREFIX : 0));
		SelectObject(Dc, Previous);
	}

	// comctl32 paints separators without an item notification. Replace its etched edge
	// after the native pass, within the visible part of the toolbar.
	void DrawToolbarSeparators(TToolBar& Bar, HDC Dc, TDpi Dpi, LONG VisibleRight)
	{
		const auto& Colors = DockPalette().CommandBar.ToolbarDefault;
		const bool DarkMode = DarkModeEnabled();
		const auto Window = Bar.GetHandle();
		const auto Count = SendMessageW(Window, TB_BUTTONCOUNT, 0, 0);
		const LONG Line = DockPixels(1, Dpi);
		const LONG Top = DockPixels(2, Dpi);
		for (LRESULT Index = 0; Index < Count; ++Index)
		{
			TBBUTTON Button{};
			SendMessageW(Window, TB_GETBUTTON, Index, reinterpret_cast<LPARAM>(&Button));
			if (!(Button.fsStyle & BTNS_SEP) || (Button.fsState & TBSTATE_HIDDEN))
				continue;
			RECT Area{};
			SendMessageW(Window, TB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Area));
			if (Area.right > VisibleRight)
				continue;
			if (Bar.GetDrawingStyle() == TBarDrawingStyle::Flat)
				TNativeContentAccess::PaintParentBackground(Bar, Dc, Area);
			else
				DockFill(Dc, Area, SystemColor(COLOR_BTNFACE));
			const bool Vertical = VerticalToolbar(Bar.GetAlign());
			const LONG Center = Vertical ? (Area.top + Area.bottom) / 2 : (Area.left + Area.right) / 2;
			const RECT Dark = Vertical ? RECT{ Area.left + Top, Center - Line, Area.right - Line, Center }
									   : RECT{ Center - Line, Area.top + Top, Center, Area.bottom - Line };
			auto Accent = Dark;
			OffsetRect(&Accent, Vertical ? 0 : Line, Vertical ? Line : 0);
			DockFill(Dc, Dark, DarkMode ? SystemColor(COLOR_3DSHADOW) : Colors.Separator);
			if (!DarkMode)
				DockFill(Dc, Accent, Colors.SeparatorAccent);
		}
	}

	// The overflow button: a strip twelve pixels wide at the end of the bar in
	// the color of its state, with a down arrow under a short bar, each black
	// over a white highlight one pixel to the lower right.
	void DrawOverflowButton(HDC Dc, const RECT& Button, std::optional<COLORREF> Background, TDpi Dpi)
	{
		const LONG One = DockPixels(1, Dpi);
		const LONG Two = DockPixels(2, Dpi);
		const LONG Strip = DockPixels(12, Dpi);
		if (Background)
			DockFill(Dc, RECT{ Button.right - Strip + One, Button.top, Button.right, Button.bottom }, *Background);
		const RECT Arrow{ Button.right - Strip, Button.bottom - DockPixels(8, Dpi), Button.right - Strip + DockPixels(9, Dpi),
			Button.bottom - DockPixels(3, Dpi) };
		const auto Highlight = ::Dcl::SystemColor(COLOR_BTNHIGHLIGHT);
		const auto Ink = ::Dcl::SystemColor(COLOR_BTNTEXT);
		const auto Middle = FlatArrowMiddle(Arrow);
		DrawFlatArrow(Dc, POINT{ Middle.x + One, Middle.y + One }, Highlight, Dpi);
		DrawFlatArrow(Dc, Middle, Ink, Dpi);
		const LONG Bar = Arrow.top - Two;
		DockFill(Dc, RECT{ Middle.x - Two, Bar, Middle.x + Two + One, Bar + One }, Ink);
		DockFill(Dc, RECT{ Middle.x - Two + One, Bar + One, Middle.x + Two + Two, Bar + Two }, Highlight);
	}

	// Custom draw of a toolbar with the flat drawing style: the background and
	// its parent surface on erase and paint, every button, then the separators and, when
	// the parent clipped the toolbar, its overflow button.
	LRESULT DrawFlatToolbar(TToolBar& Bar, const NMTBCUSTOMDRAW& Draw)
	{
		const auto Window = Draw.nmcd.hdr.hwndFrom;
		const auto Dc = Draw.nmcd.hdc;
		const TDpi Dpi(GetDpiForWindow(Window));
		RECT Client{};
		GetClientRect(Window, &Client);
		switch (Draw.nmcd.dwDrawStage)
		{
			case CDDS_PREERASE:
			case CDDS_PREPAINT:
				TNativeContentAccess::PaintParentBackground(Bar, Dc, Client);
				if (Draw.nmcd.dwDrawStage == CDDS_PREERASE)
					return CDRF_SKIPDEFAULT;
				return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
			case CDDS_ITEMPREPAINT:
			{
				const auto Overflow = TBarAccess::Overflow(Bar);
				if (!Overflow || Draw.nmcd.rc.right <= Overflow->Button.left)
					DrawToolbarButton(Window, Draw, Dpi);
				return CDRF_SKIPDEFAULT;
			}
			case CDDS_POSTPAINT:
			{
				const auto Overflow = TBarAccess::Overflow(Bar);
				DrawToolbarSeparators(Bar, Dc, Dpi, Overflow ? Overflow->Button.left : Client.right);
				if (Overflow)
					DrawOverflowButton(Dc, Overflow->Button, TBarAccess::OverflowBackground(Bar), Dpi);
				return CDRF_DODEFAULT;
			}
			default:
				return CDRF_DODEFAULT;
		}
	}

	// Custom draw of a toolbar with the normal drawing style. The system draws
	// every part, and a themed bar then frames a button under the pointer, held
	// down or checked with a one-pixel highlight square, so that a checked button
	// stands out from the bar. High contrast keeps the system drawing alone. The
	// image of a held-down or checked button stays in place instead of moving one
	// pixel right and down.
	LRESULT DrawThemedToolbar(TToolBar& Bar, NMTBCUSTOMDRAW& Draw)
	{
		const bool Hosted = Bar.GetParent() && Bar.GetParent()->GetClassIdentity().IsA(TStatusBar::StaticIdentity());
		if (Hosted && !DarkModeEnabled() && (Draw.nmcd.dwDrawStage == CDDS_PREERASE || Draw.nmcd.dwDrawStage == CDDS_PREPAINT))
		{
			RECT Client{};
			GetClientRect(Draw.nmcd.hdr.hwndFrom, &Client);
			TNativeContentAccess::PaintParentBackground(Bar, Draw.nmcd.hdc, Client);
			return Draw.nmcd.dwDrawStage == CDDS_PREERASE ? CDRF_SKIPDEFAULT : CDRF_NOTIFYITEMDRAW;
		}
		if (DarkModeEnabled())
		{
			const auto Stage = Draw.nmcd.dwDrawStage;
			if (Stage == CDDS_PREERASE || Stage == CDDS_PREPAINT)
			{
				RECT Client{};
				GetClientRect(Draw.nmcd.hdr.hwndFrom, &Client);
				FillRect(Draw.nmcd.hdc, &Client, SystemColorBrush(COLOR_BTNFACE));
				return Stage == CDDS_PREERASE ? CDRF_SKIPDEFAULT : CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
			}
			if (Stage == CDDS_POSTPAINT)
			{
				const auto Window = Draw.nmcd.hdr.hwndFrom;
				RECT Client{};
				GetClientRect(Window, &Client);
				DrawToolbarSeparators(Bar, Draw.nmcd.hdc, TDpi(GetDpiForWindow(Window)), Client.right);
				return CDRF_DODEFAULT;
			}
			if (Stage == CDDS_ITEMPREPAINT)
			{
				const auto State = Draw.nmcd.uItemState;
				if (State & CDIS_DISABLED)
				{
					const auto Window = Draw.nmcd.hdr.hwndFrom;
					DrawToolbarButton(Window, Draw, TDpi(GetDpiForWindow(Window)));
					return CDRF_SKIPDEFAULT;
				}
				Draw.clrText = SystemColor(COLOR_BTNTEXT);
				Draw.clrBtnFace = SystemColor(State & (CDIS_HOT | CDIS_SELECTED | CDIS_CHECKED) ? COLOR_3DLIGHT : COLOR_BTNFACE);
				Draw.clrHighlightHotTrack = Draw.clrBtnFace;
				FillRect(Draw.nmcd.hdc, &Draw.nmcd.rc,
					SystemColorBrush(State & (CDIS_HOT | CDIS_SELECTED | CDIS_CHECKED) ? COLOR_3DLIGHT : COLOR_BTNFACE));
				return TBCDRF_USECDCOLORS | TBCDRF_NOBACKGROUND | TBCDRF_NOEDGES | TBCDRF_NOOFFSET;
			}
		}
		switch (Draw.nmcd.dwDrawStage)
		{
			case CDDS_PREPAINT:
				return CDRF_NOTIFYITEMDRAW;
			case CDDS_ITEMPREPAINT:
				return CDRF_NOTIFYPOSTPAINT | TBCDRF_NOOFFSET;
			case CDDS_ITEMPOSTPAINT:
			{
				if (!(Draw.nmcd.uItemState & (CDIS_HOT | CDIS_SELECTED | CDIS_CHECKED)))
					return CDRF_DODEFAULT;
				if (Draw.nmcd.uItemState & CDIS_DISABLED)
					return CDRF_DODEFAULT;
				if (!IsThemeActive() || !IsAppThemed())
					return CDRF_DODEFAULT;
				HIGHCONTRASTW Contrast{ sizeof(Contrast) };
				if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0) && (Contrast.dwFlags & HCF_HIGHCONTRASTON))
					return CDRF_DODEFAULT;
				RECT Frame = Draw.nmcd.rc;
				Frame.bottom -= 1;
				FrameRect(Draw.nmcd.hdc, &Frame, ::Dcl::SystemColorBrush(COLOR_HIGHLIGHT));
				return CDRF_DODEFAULT;
			}
			default:
				return CDRF_DODEFAULT;
		}
	}

	// The buttons a parent clipped: every button that reaches into the overflow
	// button at the right end of the client area.
	std::optional<TBarAccess::TOverflow> TBarAccess::Overflow(TToolBar& Bar, std::optional<RECT> Chevron)
	{
		if (!Chevron && TBandAccess::OverflowBand(Bar))
			return {};
		const auto Window = Bar.GetHandle();
		RECT Client{};
		GetClientRect(Window, &Client);
		const TDpi Dpi(GetDpiForWindow(Window));
		const RECT Button{ Client.right - DockPixels(13, Dpi), Client.top, Client.right, Client.bottom };
		TOverflow Overflow{ Chevron.value_or(Button), Client.right, {} };
		bool Clipped = false;
		const auto Count = SendMessageW(Window, TB_BUTTONCOUNT, 0, 0);
		for (LRESULT Index = 0; Index < Count; ++Index)
		{
			RECT Item{};
			if (!SendMessageW(Window, TB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Item)))
				continue;
			if (Item.right > Client.right)
				Clipped = true;
			if (Item.right > (Chevron ? Client.right : Button.left))
			{
				Overflow.HiddenLeft = std::min(Overflow.HiddenLeft, Item.left);
				Overflow.Hidden.push_back(static_cast<int>(Index));
			}
		}
		if (!Clipped)
			return {};
		return Overflow;
	}

	std::optional<COLORREF> TBarAccess::OverflowBackground(const TToolBar& Bar)
	{
		const auto& Colors = DockPalette().CommandBar;
		const auto State = TBarAccess::State(Bar);
		if (State->OverflowPressed)
			return Colors.ToolbarButtonPressed.Background;
		if (State->OverflowHot)
			return Colors.MenuTopLevelHeaderHovered.Background;
		return {};
	}

	void TBarAccess::SetOverflowHot(TToolBar& Bar, HWND Window, bool Hot)
	{
		const auto State = TBarAccess::State(Bar);
		if (State->OverflowHot == Hot)
			return;
		State->OverflowHot = Hot;
		InvalidateRect(Window, nullptr, FALSE);
	}

	// Both toolbar styles use the original command IDs. Prepare a drop-down only when the user enters its submenu.
	struct TOverflowMenu
	{
		struct TBranch
		{
			HMENU Handle;
			TComponentRef<TContextMenu> Popup;
			std::unique_ptr<TPopupInvocation> Invocation;
			std::shared_ptr<TNativeMenu> Native;
		};

		std::vector<std::shared_ptr<const TMenuImage>> Images;
		TNativeMenuStorage Root{ false, nullptr };
		std::vector<TBranch> Branches;
		TComponentRef<TToolBar> Bar;
		TComponentRef<TForm> Target;
		const std::shared_ptr<TBarState> State;
		const std::uint64_t Meaning;
		const HWND Window;
		POINT Anchor;

		TOverflowMenu(TToolBar& Source, TForm& Form, POINT Position)
			: Bar(Source)
			, Target(Form)
			, State(TBarAccess::State(Source))
			, Meaning(State->CommandMeaning)
			, Window(Source.GetHandle())
			, Anchor(Position)
		{
		}

		~TOverflowMenu()
		{
			// Only the overflow root owns these temporary menus. Nested handles belong to the source menu.
			for (auto& Branch : Branches)
				while (GetMenuItemCount(Branch.Handle) > 0)
					if (!RemoveMenu(Branch.Handle, 0, MF_BYPOSITION))
						FatalNativeCleanup();
		}

		bool Current() const
		{
			return Bar && Target && State->Window == Window && State->CommandMeaning == Meaning && ParentForm(*Bar.Get()) == Target.Get();
		}

		void Add(const TBarEntry& Entry, const TBBUTTON& Button)
		{
			const bool Checked = Button.fsState & TBSTATE_CHECKED;
			const bool Disabled = !(Button.fsState & TBSTATE_ENABLED);
			auto Text = Entry.AccessibleCaption;
			if (Text.empty())
				Text = Entry.Tip;
			else if (!Entry.Shortcut.empty())
				Text += L'\t' + Entry.Shortcut;
			MENUITEMINFOW Info{ sizeof(Info) };
			Info.fMask = MIIM_STRING | MIIM_STATE | MIIM_ID;
			Info.dwTypeData = Text.data();
			Info.wID = Entry.Id;
			Info.fState = (Disabled ? MFS_DISABLED : 0) | (Checked ? MFS_CHECKED : 0);
			if (Entry.Image >= 0)
			{
				const TMenuImageRequest Request{ Entry.Action, Bar.Get()->GetImages(), Entry.Image, Disabled,
					Checked ? SystemColor(COLOR_HIGHLIGHT) : CLR_NONE };
				Images.push_back(PrepareMenuImage(Request, *Bar.Get()->GetWindowDpi()));
				if (Images.back())
				{
					Info.fMask |= MIIM_BITMAP | MIIM_CHECKMARKS;
					Info.hbmpChecked = Info.hbmpItem = Images.back()->Bitmap;
				}
			}
			std::unique_ptr<TNativeMenuStorage> Child;
			if (Entry.Kind == TToolBarButtonStyle::DropDown && Entry.Popup)
			{
				Root.ReserveChildren(1);
				Child = std::make_unique<TNativeMenuStorage>(false, nullptr);
				Info.fMask |= MIIM_SUBMENU;
				Info.hSubMenu = Child->Handle();
				Branches.push_back({ Info.hSubMenu, Entry.Popup });
			}
			if (!InsertMenuItemW(Root.Handle(), UINT_MAX, TRUE, &Info))
				NativeError("Toolbar overflow item");
			if (Child)
				Root.Attach(std::move(Child));
		}

		void Open(HMENU Handle)
		{
			const auto At = std::ranges::find(Branches, Handle, &TBranch::Handle);
			if (At == Branches.end() || At->Native || At->Invocation || !At->Popup || !Current())
				return;
			auto& Branch = *At;
			const auto Prepared = std::ranges::find_if(Branches,
				[&](const TBranch& Other)
				{
					return Other.Native && Other.Popup.Get() == Branch.Popup.Get();
				});
			if (Prepared != Branches.end())
				Branch.Native = Prepared->Native;
			else
			{
				auto& Popup = *Branch.Popup.Get();
				auto& Form = *Target.Get();
				TPopupAccess::Validate(Popup, Form);
				const TComponentRef<TForm> CommandRoot(*TFormAccess::CommandRoot(Form));
				const auto Commands = TCommandAccess::State(*CommandRoot.Get());
				Branch.Invocation = std::make_unique<TPopupInvocation>(Popup, *Bar.Get(), Form, Anchor);
				if (!Branch.Invocation->Prepare(CommandRoot, Commands,
						[&]
						{
							return Current() && CommandRoot && Branch.Invocation->OwnerAlive() && Branch.Popup;
						}))
				{
					Branch.Invocation.reset();
					EndMenu();
					return;
				}
				Branch.Native = TCommandAccess::MenuState(Popup)->Native;
			}
			const auto Source = Branch.Native->Handle();
			const auto Count = GetMenuItemCount(Source);
			for (int I = 0; I < Count; ++I)
			{
				MENUITEMINFOW Info{ sizeof(Info) };
				Info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_STRING | MIIM_SUBMENU | MIIM_BITMAP | MIIM_CHECKMARKS;
				if (!GetMenuItemInfoW(Source, I, TRUE, &Info))
					NativeError("Read overflow submenu");
				std::wstring Text(++Info.cch, L'\0');
				Info.dwTypeData = Text.data();
				if (!GetMenuItemInfoW(Source, I, TRUE, &Info) || !InsertMenuItemW(Handle, I, TRUE, &Info))
					NativeError("Copy overflow submenu item");
			}
		}

		void Complete(UINT Id)
		{
			const auto Selected =
				Id && Current() ? TCommandAccess::CaptureMenu(*Target.Get(), static_cast<std::uint16_t>(Id)) : TMenuCommandRequest{};
			bool Dispatch = false;
			for (auto& Branch : Branches)
			{
				if (!Branch.Invocation)
					continue;
				const auto Menu = Branch.Popup ? TCommandAccess::MenuState(*Branch.Popup.Get()) : nullptr;
				const bool Chosen = Selected.Issued && Menu && Menu->Native == Branch.Native &&
					std::ranges::any_of(Menu->Entries,
						[&](const auto& Entry)
						{
							return Entry.Id == Id;
						});
				if (Branch.Invocation->Close(Chosen))
					Dispatch = true;
			}
			if (!Id || !Current())
				return;
			if (Dispatch)
				TCommandAccess::ExecuteMenu(Selected);
			else if (!Selected.Issued)
				TBarAccess::Request(*Bar.Get(), static_cast<std::uint16_t>(Id), false);
		}
	};

	bool TBarAccess::OverflowMessage(TToolBar& Bar, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (Message == WM_INITMENUPOPUP)
			if (auto* Menu = State(Bar)->OverflowMenu)
				Menu->Open(reinterpret_cast<HMENU>(W));
		if (((Message == WM_SYSKEYDOWN && W == VK_DOWN) || (Message == WM_KEYDOWN && W == VK_F4)) && Bar.GetMode() == TCreationMode::Runtime)
			if (const auto I = TBandAccess::OverflowBand(Bar))
			{
				Result = 0;
				CallbackSendMessage(Bar.GetParent()->GetHandle(), RB_PUSHCHEVRON, *I, 0);
				return true;
			}
		const bool Pointer = Message == WM_MOUSEMOVE || Message == WM_LBUTTONDOWN || Message == WM_LBUTTONDBLCLK;
		if (Message == WM_MOUSELEAVE)
			SetOverflowHot(Bar, Window, false);
		if (!Pointer || !IsFlat(Bar) || Bar.GetMode() != TCreationMode::Runtime)
			return false;
		const auto Overflow = TBarAccess::Overflow(Bar);
		const POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		const bool OverButton = Overflow && PtInRect(&Overflow->Button, Point);
		SetOverflowHot(Bar, Window, OverButton);
		if (!Overflow || Point.x < Overflow->HiddenLeft)
			return false;
		if (Message == WM_MOUSEMOVE)
		{
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, Window, 0 };
			TrackMouseEvent(&Track);
			SendMessageW(Window, TB_SETHOTITEM, static_cast<WPARAM>(-1), 0);
		}
		else if (OverButton)
		{
			ShowOverflow(Bar, Window, *Overflow);
		}
		Result = 0;
		return true;
	}

	// The hidden buttons as a native popup below the overflow button: captions
	// with their shortcuts, the checked and disabled states, and separators
	// between buttons. The chosen button runs as if it was clicked.
	void TBarAccess::ShowOverflow(TToolBar& Bar, HWND Window, const TOverflow& Overflow)
	{
		auto* Root = ParentForm(Bar);
		const auto Commands = Root ? TCommandAccess::State(*Root) : nullptr;
		if (MenuPopupActive(Commands))
			return;
		std::optional<TNativePopupScope> Activity;
		if (Commands)
			Activity.emplace(Commands);
		const auto State = TBarAccess::State(Bar);
		const auto Entries = State->Entries;

		if (!Root || !Entries)
			return;
		POINT Anchor{ Overflow.Button.right, Overflow.Button.bottom };
		ClientToScreen(Window, &Anchor);
		TOverflowMenu Menu(Bar, *Root, Anchor);
		bool PendingSeparator = false;
		for (const auto Index : Overflow.Hidden)
		{
			TBBUTTON Button{};
			SendMessageW(Window, TB_GETBUTTON, Index, reinterpret_cast<LPARAM>(&Button));
			if (Button.fsStyle & BTNS_SEP)
			{
				PendingSeparator = GetMenuItemCount(Menu.Root.Handle()) > 0;
				continue;
			}
			const auto Entry = std::ranges::find(*Entries, static_cast<std::uint16_t>(Button.idCommand), &TBarEntry::Id);
			if (Entry == Entries->end())
				continue;
			if (PendingSeparator && !AppendMenuW(Menu.Root.Handle(), MF_SEPARATOR, 0, nullptr))
				NativeError("Toolbar overflow separator");
			PendingSeparator = false;
			Menu.Add(*Entry, Button);
		}
		if (!GetMenuItemCount(Menu.Root.Handle()))
			return;
		State->OverflowMenu = &Menu;
		State->OverflowPressed = true;
		InvalidateRect(Window, nullptr, FALSE);
		const TComponentRef<TToolBar> Self(Bar);
		const auto Chosen = [&]
		{
			TCallbackLoopBarrier Barrier;
			TNativeCommandDrain::TNativeLoop Drain(NativeCommandDrain);
			return TrackPopupMenuEx(Menu.Root.Handle(), TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_TOPALIGN, Anchor.x, Anchor.y, Window, nullptr);
		}();
		State->OverflowMenu = nullptr;
		State->OverflowPressed = false;
		State->OverflowHot = false;
		if (Self && State->Window == Window)
			InvalidateRect(Window, nullptr, FALSE);
		Activity.reset();
		Menu.Complete(Chosen);
	}
} // namespace Detail

bool TToolBar::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && reinterpret_cast<NMHDR*>(LParam)->code == NM_CUSTOMDRAW)
	{
		auto& Draw = *reinterpret_cast<NMTBCUSTOMDRAW*>(LParam);
		Result = GetDrawingStyle() == TBarDrawingStyle::Flat ? Detail::DrawFlatToolbar(*this, Draw) : Detail::DrawThemedToolbar(*this, Draw);
		return true;
	}
	return TWinControl::ReflectedQuery(Message, WParam, LParam, Result);
}
