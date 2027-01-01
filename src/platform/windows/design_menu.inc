// Design-only menu layout and drawing; included before the attachment definition.
namespace Detail
{
	thread_local TDesignMenuCounts DesignMenuCounts{};

	namespace
	{
		void MenuRequire(bool Value, const char* Operation)
		{
			if (!Value)
				NativeError(Operation);
		}

		void MenuThemeResult(HRESULT Value, const char* Operation)
		{
			if (FAILED(Value))
				throw std::system_error(Value, std::system_category(), Operation);
		}

		constexpr std::size_t MenuNoParent = static_cast<std::size_t>(-1);

		struct TDesignMenuItem
		{
			TComponentRef<TMenuItem> Item;
			std::size_t Parent = MenuNoParent;
			TMenuItemKind Kind;
			std::wstring Caption, Shortcut;
			bool Enabled, Checked, Radio;
			int TextWidth = 0, ShortcutWidth = 0, ImageWidth = 0, ImageHeight = 0;
			std::shared_ptr<const TMenuImage> Image;
		};

		struct TDesignMenuCell
		{
			std::size_t Item;
			RECT Bounds;
		};

		struct TDesignMenuPanel
		{
			std::size_t Owner;
			RECT Bounds, Content;
			int Scroll = 0, RowsHeight = 0;
			std::vector<TDesignMenuCell> Cells;
		};
	}

	struct TDesignMenu
	{
		TComponentRef<TComponent> Source;
		bool PopupRoot = false;
		HWND Canvas = nullptr;
		HFONT Font = nullptr;
		HTHEME Theme = nullptr;
		int RowHeight = 0, BarRowHeight = 0, Padding = 0, Gutter = 0, StripHeight = 0;
		MARGINS Border{};
		RECT Strip{};
		std::vector<TDesignMenuItem> Items;
		std::vector<TDesignMenuCell> Bar;
		std::vector<TDesignMenuPanel> Panels;
		std::size_t Selected = MenuNoParent;
		TDesignMenuPreviewState Request;

		~TDesignMenu() noexcept
		{
			if (Theme)
			{
				if (FAILED(CloseThemeData(Theme)))
					FatalNativeCleanup();
				++DesignMenuCounts.ThemesClosed;
			}
			if (Font)
			{
				if (!DeleteObject(Font))
					FatalNativeCleanup();
				++DesignMenuCounts.FontsDestroyed;
			}
		}

		static std::shared_ptr<TDesignMenu> Prepare(TMainMenu& Menu, HWND Surface, TDpi Dpi)
		{
			return Prepare(Menu, Surface, Dpi, Menu.GetImages(), false);
		}

		static std::shared_ptr<TDesignMenu> Prepare(TContextMenu& Menu, HWND Surface, TDpi Dpi)
		{
			return Prepare(Menu, Surface, Dpi, Menu.GetImages(), true);
		}

		static std::shared_ptr<TDesignMenu> Prepare(TComponent& SourceMenu, HWND Surface, TDpi Dpi, TComponentRef<TImageList> Images, bool PopupRoot)
		{
			auto Result = std::make_shared<TDesignMenu>();
			Result->Source = TComponentRef<TComponent>(SourceMenu);
			Result->Canvas = Surface;
			Result->PopupRoot = PopupRoot;
			NONCLIENTMETRICSW Metrics{ sizeof(Metrics) };
			MenuRequire(
				SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi.Value) != FALSE, "Design menu system font");
			Result->Font = CreateFontIndirectW(&Metrics.lfMenuFont);
			MenuRequire(Result->Font != nullptr, "Design menu CreateFontIndirectW");
			++DesignMenuCounts.FontsCreated;
			HIGHCONTRASTW Contrast{ sizeof(Contrast) };
			MenuRequire(SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0) != FALSE, "Design menu high contrast state");
			if (IsThemeActive() && IsAppThemed() && !(Contrast.dwFlags & HCF_HIGHCONTRASTON))
				Result->Theme = ::Dcl::Detail::OpenColorThemeForDpi(Surface, L"MENU", Dpi.Value);
			if (Result->Theme)
				++DesignMenuCounts.ThemesOpened;
			TWindowDc Dc(Surface);
			TNativeDcState Saved(Dc.Value);
			MenuRequire(SelectObject(Dc.Value, Result->Font) != nullptr, "Design menu SelectObject");
			TEXTMETRICW Text{};
			MenuRequire(GetTextMetricsW(Dc.Value, &Text) != FALSE, "Design menu text metrics");
			const auto Metric = [&](int Index)
			{
				return GetSystemMetricsForDpi(Index, Dpi.Value);
			};
			Result->Padding = Metric(SM_CXEDGE) * 2;
			Result->Gutter = Metric(SM_CXMENUCHECK);
			Result->Border = { Metric(SM_CXEDGE), Metric(SM_CXEDGE), Metric(SM_CYEDGE), Metric(SM_CYEDGE) };
			if (Result->Theme)
				MenuThemeResult(GetThemeMargins(Result->Theme, Dc.Value, MENU_POPUPBORDERS, 0, TMT_SIZINGMARGINS, nullptr, &Result->Border),
					"Design menu popup border metrics");
			Result->RowHeight = std::max(Metric(SM_CYMENU), static_cast<int>(Text.tmHeight) + Result->Padding);
			if (Result->Theme)
			{
				SIZE Part{};
				MenuThemeResult(
					GetThemePartSize(Result->Theme, Dc.Value, MENU_BARITEM, MBI_NORMAL, nullptr, TS_TRUE, &Part), "Design menu bar metrics");
				Result->RowHeight = std::max(Result->RowHeight, static_cast<int>(Part.cy));
			}
			const auto Width = [&](const std::wstring& Value)
			{
				if (Value.empty())
					return 0;
				RECT R{};
				MenuRequire(DrawTextW(Dc.Value, Value.data(), static_cast<int>(Value.size()), &R, DT_CALCRECT | DT_SINGLELINE) != 0,
					"Design menu text extent");
				return static_cast<int>(R.right);
			};
			const auto Add = [&](auto&& Self, TComponent& Owner, std::size_t Parent) -> void
			{
				for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
				{
					auto& Component = Owner.GetComponent(I);
					if (!Component.GetClassIdentity().IsA(TMenuItem::StaticIdentity()))
						throw std::invalid_argument("Design menu requires menu item children.");
					auto& Item = static_cast<TMenuItem&>(Component);
					if (!Item.GetVisible())
						continue;
					auto View = DesignMenuPresentation(Item);
					TDesignMenuItem Prepared{ TComponentRef<TMenuItem>(Item), Parent, Item.GetKind(), std::wstring(View.Caption),
						std::move(View.Shortcut), View.Enabled, View.Checked, Item.GetRadioItem() };
					Prepared.Image = PrepareMenuImage(MenuImageRequest(Images, Item, View), Dpi);
					if (Prepared.Image)
					{
						BITMAP Image{};
						MenuRequire(GetObjectW(Prepared.Image->Bitmap, sizeof(Image), &Image) == sizeof(Image), "Design menu image dimensions");
						Prepared.ImageWidth = Image.bmWidth;
						Prepared.ImageHeight = Image.bmHeight;
					}
					Prepared.TextWidth = Width(Prepared.Caption);
					Prepared.ShortcutWidth = Width(Prepared.Shortcut);
					const auto Index = Result->Items.size();
					Result->Items.push_back(std::move(Prepared));
					if (Item.GetKind() == TMenuItemKind::Submenu)
						Self(Self, Item, Index);
				}
			};
			Add(Add, SourceMenu, MenuNoParent);
			Result->BarRowHeight = Result->RowHeight;
			for (const auto& Item : Result->Items)
			{
				if (Item.Image && !Item.Image->Current())
					throw TImageError(TImageErrorCode::Superseded, "Design menu image preparation was superseded.");
				if (Item.Parent == MenuNoParent && Item.Image)
					Result->BarRowHeight = std::max(Result->BarRowHeight, Item.ImageHeight + Result->Padding);
			}
			return Result;
		}

		int ImageColumn(const TDesignMenuItem& Item, bool Popup) const
		{
			int Width = Item.ImageWidth;
			if (Popup)
				for (const auto& Sibling : Items)
					if (Sibling.Parent == Item.Parent)
						Width = std::max(Width, Sibling.ImageWidth);
			return Width ? Width + Padding : 0;
		}

		int ItemHeight(const TDesignMenuItem& Item) const
		{
			return Item.Kind == TMenuItemKind::Separator ? std::max(Padding * 2, RowHeight / 2) : std::max(RowHeight, Item.ImageHeight + Padding);
		}

		int ItemWidth(const TDesignMenuItem& Item, bool Popup) const
		{
			const auto Width = static_cast<std::int64_t>(Item.TextWidth) + Padding * 2 + Gutter + ImageColumn(Item, Popup) + (Popup ? Gutter : 0) +
				(Item.Shortcut.empty() ? 0 : RowHeight + Item.ShortcutWidth);
			if (Width > INT_MAX)
				throw std::overflow_error("Design menu item width overflow.");
			return std::max(RowHeight, static_cast<int>(Width));
		}

		void Calculate(RECT& Client, const RECT& Outer)
		{
			Bar.clear();
			StripHeight = 0;
			Strip = {};
			if (Items.empty())
				return;
			const int Width = Client.right - Client.left;
			if (Width <= 0)
				throw std::invalid_argument("Design menu has no interior width.");
			int X = 0, Y = 0;
			for (std::size_t I = 0; I < Items.size(); ++I)
				if (Items[I].Parent == MenuNoParent)
				{
					const int Extent = std::min(ItemWidth(Items[I], false), Width);
					if (X && Extent > Width - X)
					{
						X = 0;
						if (Y > INT_MAX - BarRowHeight)
							throw std::overflow_error("Design menu row extent overflow.");
						Y += BarRowHeight;
					}
					Bar.push_back({ I,
						{ Client.left - Outer.left + X, Client.top - Outer.top + Y, Client.left - Outer.left + X + Extent,
							Client.top - Outer.top + Y + BarRowHeight } });
					X += Extent;
				}
			StripHeight = Bar.empty() ? 0 : Y + BarRowHeight;
			if (StripHeight >= Client.bottom - Client.top)
				throw std::invalid_argument("Design menu strip leaves no client height.");
			Strip = { Client.left - Outer.left, Client.top - Outer.top, Client.right - Outer.left, Client.top - Outer.top + StripHeight };
			Client.top += StripHeight;
		}

		RECT SurfaceBar(HWND Root, HWND Surface, const RECT& Cell) const
		{
			RECT Window{};
			MenuRequire(GetWindowRect(Root, &Window) != FALSE, "Design menu root rectangle");
			RECT R{ Window.left + Cell.left, Window.top + Cell.top, Window.left + Cell.right, Window.top + Cell.bottom };
			SetLastError(0);
			if (!MapWindowPoints(nullptr, Surface, reinterpret_cast<POINT*>(&R), 2) && GetLastError())
				NativeError("Design menu strip mapping");
			return R;
		}

		void ArrangePanel(TDesignMenuPanel& Panel, std::int64_t RequestedScroll)
		{
			const auto Height = static_cast<int>(Panel.Content.bottom - Panel.Content.top);
			const auto MaxScroll = std::max(0, Panel.RowsHeight - Height);
			Panel.Scroll = static_cast<int>(std::clamp(RequestedScroll, std::int64_t{ 0 }, static_cast<std::int64_t>(MaxScroll)));
			Panel.Cells.clear();
			int Top = Panel.Content.top - Panel.Scroll;
			for (std::size_t I = 0; I < Items.size(); ++I)
				if (Items[I].Parent == Panel.Owner)
				{
					const auto Extent = ItemHeight(Items[I]);
					Panel.Cells.push_back({ I, { Panel.Content.left, Top, Panel.Content.right, Top + Extent } });
					Top += Extent;
				}
		}

		struct TNavigation
		{
			std::size_t Item;
			bool Expand = true;
			std::optional<std::size_t> OpenParent;
		};

		std::optional<TNavigation> Navigate(UINT Key) const
		{
			if (Selected == MenuNoParent)
				return {};
			const auto Parent = Items[Selected].Parent;
			if (Key == VK_RETURN)
				return TNavigation{ Selected, true, {} };
			if ((Key == VK_RIGHT || ((Key == VK_DOWN || Key == VK_UP) && Parent == MenuNoParent && !PopupRoot)) &&
				Items[Selected].Kind == TMenuItemKind::Submenu)
			{
				std::optional<std::size_t> Child;
				for (std::size_t I = 0; I < Items.size(); ++I)
					if (Items[I].Parent == Selected)
					{
						Child = I;
						if (Key != VK_UP)
							break;
					}
				if (Child)
					return TNavigation{ *Child, true, Selected };
				if (Key == VK_RIGHT)
					return TNavigation{ Selected, true, {} };
			}
			if (Key == VK_LEFT && Parent != MenuNoParent)
				return TNavigation{ Parent, false, {} };
			std::optional<std::size_t> First, Last, Before, After;
			for (std::size_t I = 0; I < Items.size(); ++I)
				if (Items[I].Parent == Parent)
				{
					if (!First)
						First = I;
					Last = I;
					if (I < Selected)
						Before = I;
					else if (I > Selected && !After)
						After = I;
				}
			if (Key == VK_LEFT || Key == VK_UP)
				return TNavigation{ Before ? *Before : *Last, true, {} };
			if (Key == VK_RIGHT || Key == VK_DOWN)
				return TNavigation{ After ? *After : *First, true, {} };
			return {};
		}

		void RevealPath(std::vector<TDesignMenuPanel>& PathPanels, std::size_t Index)
		{
			for (auto& Panel : PathPanels)
				for (const auto& Cell : Panel.Cells)
					if (Cell.Item == Index)
					{
						std::int64_t Scroll = Panel.Scroll;
						if (Cell.Bounds.top < Panel.Content.top)
							Scroll += Cell.Bounds.top - Panel.Content.top;
						else if (Cell.Bounds.bottom > Panel.Content.bottom)
							Scroll += Cell.Bounds.bottom - Panel.Content.bottom;
						ArrangePanel(Panel, Scroll);
						return;
					}
		}

		void Reveal(std::size_t Index)
		{
			RevealPath(Panels, Index);
		}

		void OpenPath(std::vector<TDesignMenuPanel>& PathPanels, std::size_t& PathSelected, std::size_t Index, HWND Root, HWND Surface,
			bool Expand = true, std::optional<POINT> RootPoint = {})
		{
			RECT Anchor{};
			std::size_t Keep = 0;
			bool Found = false;
			if (RootPoint && Index == MenuNoParent)
			{
				Anchor = { RootPoint->x, RootPoint->y, RootPoint->x, RootPoint->y };
				Found = true;
			}
			for (const auto& Cell : Bar)
				if (Cell.Item == Index)
				{
					Anchor = SurfaceBar(Root, Surface, Cell.Bounds);
					Found = true;
					break;
				}
			if (!Found)
				for (std::size_t P = 0; P < PathPanels.size(); ++P)
					for (const auto& Cell : PathPanels[P].Cells)
						if (Cell.Item == Index)
						{
							Anchor = Cell.Bounds;
							Keep = P + 1;
							Found = true;
							break;
						}
			if (!Found)
				throw std::logic_error("Design menu selection is outside visible levels.");
			auto Candidate = PathPanels;
			Candidate.resize(Keep);
			if (!Expand || (Index != MenuNoParent && Items[Index].Kind != TMenuItemKind::Submenu))
			{
				PathPanels.swap(Candidate);
				PathSelected = Index;
				return;
			}
			RECT View{};
			MenuRequire(GetClientRect(Surface, &View) != FALSE, "Design menu viewport");
			int Width = RowHeight, Height = 0;
			for (const auto& Item : Items)
				if (Item.Parent == Index)
				{
					Width = std::max(Width, ItemWidth(Item, true));
					const auto Extent = ItemHeight(Item);
					if (Height > INT_MAX - Extent)
						throw std::overflow_error("Design menu panel height overflow.");
					Height += Extent;
				}
			if (!Height)
			{
				PathPanels.swap(Candidate);
				PathSelected = Index;
				return;
			}
			const auto OuterWidth = static_cast<std::int64_t>(Width) + Border.cxLeftWidth + Border.cxRightWidth;
			const auto OuterHeight = static_cast<std::int64_t>(Height) + Border.cyTopHeight + Border.cyBottomHeight;
			if (OuterWidth > INT_MAX || OuterHeight > INT_MAX)
				throw std::overflow_error("Design menu frame extent overflow.");
			Width = std::min(static_cast<int>(OuterWidth), static_cast<int>(View.right));
			const int PanelHeight = std::min(static_cast<int>(OuterHeight), static_cast<int>(View.bottom));
			if (Width <= Border.cxLeftWidth + Border.cxRightWidth || PanelHeight <= Border.cyTopHeight + Border.cyBottomHeight)
				throw std::invalid_argument("Design menu has no framed content viewport.");
			int Left = Keep ? Anchor.right : Anchor.left;
			int Top = Keep ? Anchor.top : Anchor.bottom;
			if (Left + Width > View.right)
				Left = Keep ? Anchor.left - Width : View.right - Width;
			Left = std::max(0, Left);
			Top = std::clamp(Top, 0, static_cast<int>(View.bottom) - PanelHeight);
			TDesignMenuPanel Panel{ Index, { Left, Top, Left + Width, Top + PanelHeight },
				{ Left + Border.cxLeftWidth, Top + Border.cyTopHeight, Left + Width - Border.cxRightWidth,
					Top + PanelHeight - Border.cyBottomHeight },
				0, Height, {} };
			ArrangePanel(Panel, 0);
			Candidate.push_back(std::move(Panel));
			PathPanels.swap(Candidate);
			PathSelected = Index;
		}

		void Open(std::size_t Index, HWND Root, HWND Surface, bool Expand = true, std::optional<POINT> RootPoint = {})
		{
			OpenPath(Panels, Selected, Index, Root, Surface, Expand, RootPoint);
		}

		void RememberPreview()
		{
			TDesignMenuPreviewState Next;
			Next.Source = Source;
			Next.PopupPosition = Request.PopupPosition;
			if (Selected != MenuNoParent)
			{
				for (auto Index = Selected; Index != MenuNoParent; Index = Items[Index].Parent)
					Next.Path.push_back(Items[Index].Item);
				std::reverse(Next.Path.begin(), Next.Path.end());
				Next.Selected = Items[Selected].Item;
				Next.ExpandSelected = std::any_of(Panels.begin(), Panels.end(),
					[&](const auto& Panel)
					{
						return Panel.Owner == Selected;
					});
			}
			Request = std::move(Next);
		}

		struct TPreview
		{
			std::vector<TDesignMenuPanel> Panels;
			std::size_t Selected = MenuNoParent;
			TDesignMenuPreviewState Request;
		};

		TPreview PreparePreview(const TDesignMenuPreviewState& Intent, HWND Root, HWND Surface, std::optional<POINT> Point = {})
		{
			TPreview Result;
			if (!Intent.Source || Items.empty() || (!PopupRoot && Intent.Path.empty()))
				return Result;
			Result.Request = Intent;
			if (PopupRoot)
				OpenPath(Result.Panels, Result.Selected, MenuNoParent, Root, Surface, true, Point);
			for (std::size_t Level = 0; Level < Intent.Path.size(); ++Level)
			{
				const auto Found = std::find_if(Items.begin(), Items.end(),
					[&](const auto& Item)
					{
						return Item.Item.GetIdentity() == Intent.Path[Level].GetIdentity();
					});
				if (Found == Items.end())
					break;
				const auto Index = static_cast<std::size_t>(Found - Items.begin());
				RevealPath(Result.Panels, Index);
				OpenPath(Result.Panels, Result.Selected, Index, Root, Surface, Level + 1 < Intent.Path.size() || Intent.ExpandSelected);
			}
			return Result;
		}

		void InstallPreview(TPreview&& Prepared)
		{
			Panels = std::move(Prepared.Panels);
			Selected = Prepared.Selected;
			Request = std::move(Prepared.Request);
		}

		std::optional<std::size_t> Hit(POINT Point, HWND Root, HWND Surface) const
		{
			for (auto P = Panels.rbegin(); P != Panels.rend(); ++P)
				if (PtInRect(&P->Bounds, Point))
				{
					for (const auto& Cell : P->Cells)
					{
						RECT Hit{};
						if (IntersectRect(&Hit, &P->Content, &Cell.Bounds) && PtInRect(&Hit, Point))
							return Cell.Item;
					}
					return {};
				}
			for (const auto& Cell : Bar)
			{
				const auto R = SurfaceBar(Root, Surface, Cell.Bounds);
				if (PtInRect(&R, Point))
					return Cell.Item;
			}
			return {};
		}

		void Background(HDC Dc, int Part, int State, const RECT& R, bool Hot = false) const
		{
			if (Theme)
			{
				MenuThemeResult(DrawThemeBackground(Theme, Dc, Part, State, &R, nullptr), "Design menu themed background");
				DesignMenuCounts.ThemeParts |= std::uint64_t{ 1 } << Part;
				++DesignMenuCounts.ThemedPaints;
			}
			else
			{
				MenuRequire(FillRect(Dc, &R, ::Dcl::SystemColorBrush(Hot ? COLOR_HIGHLIGHT : COLOR_MENU)) != 0, "Design menu classic background");
				++DesignMenuCounts.ClassicPaints;
			}
		}

		void Text(HDC Dc, const std::wstring& Value, RECT R, int Part, int State, bool Enabled, bool Hot, bool Shortcut = false) const
		{
			if (Value.empty() || R.right <= R.left)
				return;
			const auto Flags = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | (Shortcut ? DT_RIGHT | DT_NOPREFIX : 0);
			if (Theme)
				MenuThemeResult(
					DrawThemeText(Theme, Dc, Part, State, Value.data(), static_cast<int>(Value.size()), Flags, 0, &R), "Design menu themed text");
			else
			{
				SetTextColor(Dc, ::Dcl::SystemColor(!Enabled ? COLOR_GRAYTEXT : Hot ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT));
				MenuRequire(DrawTextW(Dc, Value.data(), static_cast<int>(Value.size()), &R, Flags) != 0, "Design menu classic text");
			}
		}

		void PaintCell(HDC Dc, const TDesignMenuCell& Cell, bool Popup) const
		{
			const auto& Item = Items[Cell.Item];
			const bool Hot = Selected == Cell.Item;
			auto R = Cell.Bounds;
			const int Part = Popup ? MENU_POPUPITEM : MENU_BARITEM;
			const int State = Popup ? (Item.Enabled ? (Hot ? MPI_HOT : MPI_NORMAL) : (Hot ? MPI_DISABLEDHOT : MPI_DISABLED))
									: (Item.Enabled ? (Hot ? MBI_HOT : MBI_NORMAL) : (Hot ? MBI_DISABLEDHOT : MBI_DISABLED));
			Background(Dc, Part, State, R, Hot);
			if (Popup && Theme)
			{
				const RECT GutterRect{ R.left, R.top, R.left + Padding + Gutter, R.bottom };
				Background(Dc, MENU_POPUPGUTTER, 0, GutterRect);
			}
			if (Item.Kind == TMenuItemKind::Separator)
			{
				if (Theme)
					Background(Dc, MENU_POPUPSEPARATOR, 0, R);
				else
				{
					R.top = (R.top + R.bottom) / 2;
					MenuRequire(DrawEdge(Dc, &R, EDGE_ETCHED, BF_TOP) != FALSE, "Design menu classic separator");
				}
				return;
			}
			RECT Glyph{ R.left + Padding, R.top, R.left + Padding + Gutter, R.bottom };
			if (Item.Checked && !Item.Image)
			{
				if (Theme)
				{
					const int Mark = Item.Radio ? (Item.Enabled ? MC_BULLETNORMAL : MC_BULLETDISABLED)
												: (Item.Enabled ? MC_CHECKMARKNORMAL : MC_CHECKMARKDISABLED);
					Background(Dc, MENU_POPUPCHECK, Mark, Glyph);
				}
				else
				{
					const UINT Mark = Item.Radio ? DFCS_MENUBULLET : DFCS_MENUCHECK;
					MenuRequire(DrawFrameControl(Dc, &Glyph, DFC_MENU, Mark | (Item.Enabled ? 0 : DFCS_INACTIVE)) != FALSE, "Design menu mark");
				}
			}
			if (Item.Image)
			{
				RECT Image{ R.left + Padding + Gutter, R.top + (R.bottom - R.top - Item.ImageHeight) / 2, R.left + Padding + Gutter + Item.ImageWidth,
					R.top + (R.bottom - R.top + Item.ImageHeight) / 2 };
				MenuRequire(DrawMenuBitmap(Dc, Item.Image->Bitmap, Image.left, Image.top, Item.ImageWidth, Item.ImageHeight), "Draw menu image");
			}
			RECT Caption{ R.left + Padding + Gutter + ImageColumn(Item, Popup), R.top, R.right - Padding - (Popup ? Gutter : 0), R.bottom };
			if (!Item.Shortcut.empty())
			{
				RECT Shortcut = Caption;
				Shortcut.left = std::max(Shortcut.left, Shortcut.right - Item.ShortcutWidth);
				Text(Dc, Item.Shortcut, Shortcut, Part, State, Item.Enabled, Hot, true);
				Caption.right = Shortcut.left - Padding;
			}
			Text(Dc, Item.Caption, Caption, Part, State, Item.Enabled, Hot);
			if (Popup && Item.Kind == TMenuItemKind::Submenu)
			{
				RECT Arrow{ R.right - Padding - Gutter, R.top, R.right - Padding, R.bottom };
				if (Theme)
					Background(Dc, MENU_POPUPSUBMENU, Item.Enabled ? MSM_NORMAL : MSM_DISABLED, Arrow);
				else
					MenuRequire(DrawFrameControl(Dc, &Arrow, DFC_MENU, DFCS_MENUARROW | (Item.Enabled ? 0 : DFCS_INACTIVE)) != FALSE,
						"Design menu classic arrow");
			}
		}

		void Paint(HDC Dc, bool Popup, TNativePaintLease Paint = {}) const
		{
			TNativeDcState Saved(Dc, Paint);
			MenuRequire(SelectObject(Dc, Font) != nullptr, "Design menu paint font");
			MenuRequire(SetBkMode(Dc, TRANSPARENT) != 0, "Design menu text background");
			if (!Popup)
			{
				if (StripHeight)
				{
					Background(Dc, MENU_BARBACKGROUND, MB_ACTIVE, Strip);
					for (const auto& Cell : Bar)
						PaintCell(Dc, Cell, false);
				}
				return;
			}
			for (const auto& Panel : Panels)
			{
				Background(Dc, MENU_POPUPBACKGROUND, 0, Panel.Bounds);
				{
					TNativeDcState Clip(Dc, Paint);
					MenuRequire(IntersectClipRect(Dc, Panel.Content.left, Panel.Content.top, Panel.Content.right, Panel.Content.bottom) != ERROR,
						"Design menu content clip");
					for (const auto& Cell : Panel.Cells)
						PaintCell(Dc, Cell, true);
				}
				if (Theme)
				{
					// The themed border includes a fill; preserve the painted rows inside it.
					TNativeDcState BorderClip(Dc, Paint);
					MenuRequire(ExcludeClipRect(Dc, Panel.Content.left, Panel.Content.top, Panel.Content.right, Panel.Content.bottom) != ERROR,
						"Design menu border clip");
					Background(Dc, MENU_POPUPBORDERS, 0, Panel.Bounds);
				}
				else
				{
					auto Frame = Panel.Bounds;
					MenuRequire(DrawEdge(Dc, &Frame, EDGE_RAISED, BF_RECT) != FALSE, "Design menu classic popup frame");
					++DesignMenuCounts.ClassicFrames;
				}
			}
		}
	};

	TDesignMenuPreviewState ReconcileMenuPreview(const TDesignMenuPreviewState& Intent, TForm& Root, bool Strict)
	{
		auto Result = Intent;
		if (!Intent.Source.GetIdentity())
		{
			if (Strict && (!Intent.Path.empty() || Intent.Selected.GetIdentity() || Intent.ExpandSelected))
				throw std::invalid_argument("Closed menu preview cannot contain a path or selection.");
			return {};
		}
		auto* Source = Intent.Source.Get();
		if (!Source)
			return {};
		const auto RefuseSource = [&]() -> TDesignMenuPreviewState
		{
			if (Strict)
				throw std::invalid_argument("Menu preview source is outside the attached Design graph.");
			return {};
		};
		if (Source->GetMode() != TCreationMode::Design || &Source->GetContext() != &Root.GetContext())
			return RefuseSource();
		if (Source->GetClassIdentity().IsA(TMainMenu::StaticIdentity()))
		{
			if (Root.GetMainMenu().Get() != Source)
				return RefuseSource();
		}
		else if (Source->GetClassIdentity().IsA(TContextMenu::StaticIdentity()))
		{
			auto* Owner = Source;
			while (Owner && Owner != &Root)
				Owner = Owner->GetOwner();
			if (Owner != &Root)
				return RefuseSource();
		}
		else
			return RefuseSource();
		if (Intent.Selected.GetIdentity() && (Intent.Path.empty() || Intent.Path.back().GetIdentity() != Intent.Selected.GetIdentity()))
		{
			if (Strict)
				throw std::invalid_argument("Menu preview selection must terminate its requested path.");
			return {};
		}
		if (Strict)
			for (const auto& Ref : Intent.Path)
				if (auto* Item = Ref.Get())
				{
					auto* Ancestor = static_cast<TComponent*>(Item);
					while (Ancestor && Ancestor != Source)
						Ancestor = Ancestor->GetOwner();
					if (Ancestor != Source || Item->GetMode() != TCreationMode::Design || &Item->GetContext() != &Root.GetContext())
						throw std::invalid_argument("Menu preview path contains an item outside its source.");
				}
		auto* Parent = Source;
		std::size_t Count = 0;
		for (const auto& Ref : Intent.Path)
		{
			auto* Item = Ref.Get();
			if (!Item)
				break;
			if (Item->GetOwner() != Parent || Item->GetMode() != TCreationMode::Design || &Item->GetContext() != &Root.GetContext())
			{
				if (Strict)
					throw std::invalid_argument("Menu preview path requires direct children in the attached source.");
				break;
			}
			if (Count + 1 < Intent.Path.size() && Item->GetKind() != TMenuItemKind::Submenu)
			{
				if (Strict)
					throw std::invalid_argument("Menu preview ancestors must be submenus.");
				break;
			}
			Parent = Item;
			++Count;
		}
		if (Count < Intent.Path.size())
		{
			Result.Path.resize(Count);
			Result.Selected = {};
			Result.ExpandSelected = !Result.Path.empty();
		}
		if (!Result.Path.empty() && Result.Path.back().Get()->GetKind() != TMenuItemKind::Submenu)
			Result.ExpandSelected = false;
		return Result;
	}

}
