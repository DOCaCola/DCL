#include "glyph_raster.hpp"
#include "native_paint.hpp"
#include "color_mode.hpp"
#include <commctrl.h>
#include <richedit.h>
#include <vssym32.h>
#include <windowsx.h>
#include <algorithm>
#include <string>

namespace Dcl::Detail
{
	namespace
	{
		// Rich Edit chooses the ink for automatic links while drawing, even in plain-text mode.
		// Limit the palette change to native messages for a dark editor.
		thread_local unsigned RichEditDepth{};

		struct TRichEditColors
		{
			TRichEditColors()
			{
				++RichEditDepth;
			}

			~TRichEditColors()
			{
				--RichEditDepth;
			}
		};

		int Px(HWND Window, int Value)
		{
			return MulDiv(Value, GetDpiForWindow(Window), 96);
		}

		void Fill(HDC Dc, const RECT& Bounds, COLORREF Color)
		{
			SetDCBrushColor(Dc, Color);
			FillRect(Dc, &Bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		}

		void Frame(HDC Dc, const RECT& Bounds, COLORREF Color)
		{
			SetDCBrushColor(Dc, Color);
			FrameRect(Dc, &Bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		}

		bool NativeClass(HWND Window, const wchar_t* Name)
		{
			wchar_t Class[64]{};
			return GetClassNameW(Window, Class, 64) && !_wcsicmp(Class, Name);
		}

		struct TDcScope
		{
			HDC Dc;
			int State;

			explicit TDcScope(HDC Value)
				: Dc(Value)
				, State(SaveDC(Value))
			{
			}

			~TDcScope()
			{
				RestoreDC(Dc, State);
			}
		};

		void Arrow(HDC Dc, POINT Center, int Size, bool Up, COLORREF Ink)
		{
			const int Direction = Up ? 1 : -1;
			const POINT Points[]{ { Center.x - Size, Center.y + Direction * Size / 2 }, { Center.x + Size, Center.y + Direction * Size / 2 },
				{ Center.x, Center.y - Direction * Size / 2 } };
			DrawTriangleGlyph(Dc, Points[0], Points[1], Points[2], Ink);
		}

		struct TMenuPaint
		{
			HMENU Menu;
			HDC Dc;
			DWORD Flags;
		};

		struct TMenuItemPaint
		{
			DRAWITEMSTRUCT Draw;
			TMenuPaint Bar;
			int Position;
		};

		constexpr UINT PaintMenu = 0x0091, PaintMenuItem = 0x0092;
	} // namespace

	bool DrawMenuBitmap(HDC Dc, HBITMAP Bitmap, int X, int Y, int Width, int Height)
	{
		const auto Memory = CreateCompatibleDC(Dc);
		if (!Memory)
			return false;
		const auto Old = SelectObject(Memory, Bitmap);
		const bool Drawn = Old && GdiAlphaBlend(Dc, X, Y, Width, Height, Memory, 0, 0, Width, Height, { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA });
		if (Old)
			SelectObject(Memory, Old);
		DeleteDC(Memory);
		return Drawn;
	}

	void DrawDocumentMenuButton(HDC Dc, RECT Bounds, HWND Document, UINT Command, UINT Dpi, COLORREF Ink)
	{
		if (Command == SC_MOUSEMENU)
		{
			auto Icon = reinterpret_cast<HICON>(SendMessageW(Document, WM_GETICON, ICON_SMALL2, Dpi));
			if (!Icon)
				Icon = reinterpret_cast<HICON>(GetClassLongPtrW(Document, GCLP_HICONSM));
			if (!Icon)
				Icon = LoadIconW(nullptr, IDI_APPLICATION);
			const int Size = GetSystemMetricsForDpi(SM_CXSMICON, Dpi);
			DrawIconEx(Dc, (Bounds.left + Bounds.right - Size) / 2, (Bounds.top + Bounds.bottom - Size) / 2, Icon, Size, Size, 0, nullptr, DI_NORMAL);
		}
		else
			DrawSymbolGlyph(Dc, Bounds, Command == SC_CLOSE ? L'\xE8BB' : Command == SC_RESTORE ? L'\xE923' : L'\xE921', MulDiv(10, Dpi, 96), Ink);
	}

	void PaintDarkHeaderItem(HDC Dc, const RECT& Cell, bool Hot)
	{
		Fill(Dc, Cell, SystemColor(Hot ? COLOR_3DLIGHT : COLOR_BTNFACE));
		Fill(Dc, { Cell.right - 1, Cell.top + 1, Cell.right, Cell.bottom - 1 }, SystemColor(COLOR_3DSHADOW));
	}

	bool DrawDarkMenu(HWND Window, UINT Message, LPARAM L, HWND Document)
	{
		if (Message == PaintMenu)
		{
			MENUBARINFO Info{ sizeof(Info) };
			RECT Bounds{};
			if (!GetMenuBarInfo(Window, OBJID_MENU, 0, &Info) || !GetWindowRect(Window, &Bounds))
				return false;
			OffsetRect(&Info.rcBar, -Bounds.left, -Bounds.top);
			Fill(reinterpret_cast<const TMenuPaint*>(L)->Dc, Info.rcBar, SystemColor(COLOR_BTNFACE));
			return true;
		}
		if (Message != PaintMenuItem)
			return false;
		const auto& Item = *reinterpret_cast<const TMenuItemPaint*>(L);
		MENUITEMINFOW Info{ sizeof(Info) };
		Info.fMask = MIIM_STRING | MIIM_FTYPE | MIIM_BITMAP | MIIM_SUBMENU;
		if (!GetMenuItemInfoW(Item.Bar.Menu, Item.Position, TRUE, &Info))
			return false;
		const auto State = Item.Draw.itemState;
		const auto Face = SystemColor(State & (ODS_HOTLIGHT | ODS_SELECTED) ? COLOR_MENUHILIGHT : COLOR_BTNFACE);
		const auto Ink = SystemColor(State & (ODS_GRAYED | ODS_DISABLED) ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT);
		if (Document && IsZoomed(Document))
		{
			UINT Command = 0;
			if (Item.Position == 0 && Info.hSubMenu == GetSystemMenu(Document, FALSE))
				Command = SC_MOUSEMENU;
			else if (Info.hbmpItem == HBMMENU_MBAR_RESTORE)
				Command = SC_RESTORE;
			else if (Info.hbmpItem == HBMMENU_MBAR_MINIMIZE || Info.hbmpItem == HBMMENU_MBAR_MINIMIZE_D)
				Command = SC_MINIMIZE;
			else if (Info.hbmpItem == HBMMENU_MBAR_CLOSE || Info.hbmpItem == HBMMENU_MBAR_CLOSE_D)
				Command = SC_CLOSE;
			if (Command)
			{
				TDcScope Scope(Item.Bar.Dc);
				Fill(Item.Bar.Dc, Item.Draw.rcItem, Face);
				DrawDocumentMenuButton(Item.Bar.Dc, Item.Draw.rcItem, Document, Command, GetDpiForWindow(Window), Ink);
				return true;
			}
		}
		if (Info.fType & MFT_OWNERDRAW)
			return false;
		BITMAP Bitmap{};
		if (Info.hbmpItem && GetObjectW(Info.hbmpItem, sizeof(Bitmap), &Bitmap) != sizeof(Bitmap))
			return false;
		std::wstring Label(Info.cch + 1, L' ');
		Info.dwTypeData = Label.data();
		++Info.cch;
		if (!GetMenuItemInfoW(Item.Bar.Menu, Item.Position, TRUE, &Info))
			return false;
		const auto Dc = Item.Bar.Dc;
		TDcScope Scope(Dc);
		auto Bounds = Item.Draw.rcItem;
		Fill(Dc, Bounds, Face);
		if (Info.hbmpItem)
		{
			const auto Pad = MulDiv(3, GetDpiForWindow(Window), 96);
			if (!DrawMenuBitmap(
					Dc, Info.hbmpItem, Bounds.left + Pad, (Bounds.top + Bounds.bottom - Bitmap.bmHeight) / 2, Bitmap.bmWidth, Bitmap.bmHeight))
				return false;
			Bounds.left += Bitmap.bmWidth + Pad;
		}
		SetBkMode(Dc, TRANSPARENT);
		SetTextColor(Dc, Ink);
		UINT Flags = DT_SINGLELINE | DT_VCENTER | DT_CENTER;
		if (State & ODS_NOACCEL)
			Flags |= DT_HIDEPREFIX;
		DrawTextW(Dc, Label.data(), static_cast<int>(Info.cch), &Bounds, Flags);
		return true;
	}

	void PaintDarkMenuEdge(HWND Window)
	{
		MENUBARINFO Info{ sizeof(Info) };
		RECT FrameBounds{};
		if (!GetMenuBarInfo(Window, OBJID_MENU, 0, &Info) || !GetWindowRect(Window, &FrameBounds))
			return;
		RECT Line = Info.rcBar;
		Line.top = Line.bottom;
		++Line.bottom;
		OffsetRect(&Line, -FrameBounds.left, -FrameBounds.top);
		if (auto Dc = GetWindowDC(Window))
		{
			Fill(Dc, Line, SystemColor(COLOR_BTNFACE));
			ReleaseDC(Window, Dc);
		}
	}

	// Embedded form frames, including MDI documents, are painted outside the desktop compositor.
	// Keep the window manager's caption and button rectangles for the preview.
	void PaintChildFrame(HWND Window, HDC Dc)
	{
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		if ((Style & WS_CAPTION) != WS_CAPTION)
			return;
		RECT Screen{}, Client{};
		GetWindowRect(Window, &Screen);
		GetClientRect(Window, &Client);
		MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&Client), 2);
		OffsetRect(&Client, -Screen.left, -Screen.top);
		RECT Bounds{ 0, 0, Screen.right - Screen.left, Screen.bottom - Screen.top };
		const auto Dpi = GetDpiForWindow(Window);
		NONCLIENTMETRICSW Metrics{ sizeof(Metrics) };
		SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi);
		const std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> Font(CreateFontIndirectW(&Metrics.lfCaptionFont), DeleteObject);
		TDcScope Save(Dc);
		ExcludeClipRect(Dc, Client.left, Client.top, Client.right, Client.bottom);
		Fill(Dc, Bounds, SystemColor(COLOR_BTNFACE));
		Frame(Dc, Bounds, SystemColor(COLOR_WINDOWFRAME));
		TITLEBARINFOEX Bar{ sizeof(Bar) };
		SendMessageW(Window, WM_GETTITLEBARINFOEX, 0, reinterpret_cast<LPARAM>(&Bar));
		RECT Title = Bar.rcTitleBar;
		OffsetRect(&Title, -Screen.left, -Screen.top);
		SetTextColor(Dc, SystemColor(COLOR_WINDOWTEXT));
		SetBkMode(Dc, TRANSPARENT);
		SelectObject(Dc, Font.get());
		const auto Icon = reinterpret_cast<HICON>(SendMessageW(Window, WM_GETICON, ICON_SMALL, Dpi));
		Title.left += Px(Window, 4);
		if (Icon)
		{
			const auto Size = GetSystemMetricsForDpi(SM_CXSMICON, Dpi);
			DrawIconEx(Dc, Title.left, (Title.top + Title.bottom - Size) / 2, Icon, Size, Size, 0, nullptr, DI_NORMAL);
			Title.left += Size + Px(Window, 4);
		}
		for (int I : { 2, 3, 4, 5 })
		{
			if (Bar.rgstate[I] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN))
				continue;
			auto R = Bar.rgrect[I];
			if (IsRectEmpty(&R))
				continue;
			OffsetRect(&R, -Screen.left, -Screen.top);
			Title.right = std::min(Title.right, R.left);
			const wchar_t Symbol = I == 2 ? L'\xE921' : I == 3 ? (IsZoomed(Window) ? L'\xE923' : L'\xE922') : L'\xE8BB';
			DrawSymbolGlyph(
				Dc, R, Symbol, Px(Window, 10), SystemColor(Bar.rgstate[I] & STATE_SYSTEM_UNAVAILABLE ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
		}
		std::wstring Text(GetWindowTextLengthW(Window) + 1, L' ');
		const auto Length = GetWindowTextW(Window, Text.data(), static_cast<int>(Text.size()));
		DrawTextW(Dc, Text.data(), Length, &Title, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
	}

	bool DarkControlColor(UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (Message < WM_CTLCOLORMSGBOX || Message > WM_CTLCOLORSTATIC || Message == WM_CTLCOLORSCROLLBAR)
			return false;
		const auto Dc = reinterpret_cast<HDC>(W);
		const auto Child = reinterpret_cast<HWND>(L);
		const bool Entry = Message == WM_CTLCOLOREDIT || Message == WM_CTLCOLORLISTBOX;
		const int Background = Entry ? COLOR_WINDOW : COLOR_BTNFACE;
		SetTextColor(Dc, SystemColor(!IsWindowEnabled(Child) ? COLOR_GRAYTEXT : NativeClass(Child, WC_LINK) ? COLOR_HOTLIGHT : COLOR_WINDOWTEXT));
		SetBkColor(Dc, SystemColor(Background));
		Result = reinterpret_cast<LRESULT>(SystemColorBrush(Background));
		return true;
	}

	namespace
	{
		constexpr auto HotPartKey = L"Dcl.DarkHotPart";
		enum class TParts
		{
			Header,
			MonthCalendar,
			Spin,
			Tabs,
			Status,
			Dialog,
			MessageBoxSurface,
			Progress,
			DatePicker,
			Combo,
			RichEdit,
			Label
		};

		int HotPart(HWND Window)
		{
			return static_cast<int>(reinterpret_cast<INT_PTR>(GetPropW(Window, HotPartKey))) - 1;
		}

		RECT CalendarButton(HWND Window, int Index)
		{
			MCGRIDINFO Part{ sizeof(Part) };
			Part.dwPart = Index ? MCGIP_NEXT : MCGIP_PREV;
			Part.dwFlags = MCGIF_RECT;
			MonthCal_GetCalendarGridInfo(Window, &Part);
			return Part.rc;
		}

		void UpdateHotPart(HWND Window, TParts Parts, POINT Point)
		{
			int Next = -1;
			if (Point.x >= 0 && Point.y >= 0)
			{
				if (Parts == TParts::Header)
				{
					HDHITTESTINFO Hit{};
					Hit.pt = Point;
					Next = static_cast<int>(SendMessageW(Window, HDM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)));
				}
				else if (Parts == TParts::Tabs)
				{
					TCHITTESTINFO Hit{};
					Hit.pt = Point;
					Next = TabCtrl_HitTest(Window, &Hit);
				}
				else if (Parts == TParts::MonthCalendar)
				{
					for (int I = 0; I < 2; ++I)
					{
						const auto Button = CalendarButton(Window, I);
						if (PtInRect(&Button, Point))
							Next = I;
					}
				}
				else if (Parts == TParts::Spin)
				{
					RECT R{};
					GetClientRect(Window, &R);
					Next = GetWindowLongPtrW(Window, GWL_STYLE) & UDS_HORZ ? Point.x >= R.right / 2 : Point.y >= R.bottom / 2;
				}
				else if (Parts == TParts::DatePicker)
				{
					DATETIMEPICKERINFO Info{ sizeof(Info) };
					SendMessageW(Window, DTM_GETDATETIMEPICKERINFO, 0, reinterpret_cast<LPARAM>(&Info));
					if (PtInRect(&Info.rcButton, Point))
						Next = 0;
				}
			}
			if (Next == HotPart(Window))
				return;
			if (Next < 0)
				RemovePropW(Window, HotPartKey);
			else
				SetPropW(Window, HotPartKey, reinterpret_cast<HANDLE>(static_cast<INT_PTR>(Next + 1)));
			InvalidateRect(Window, nullptr, FALSE);
		}

		void DrawHeader(HWND Window, HDC Dc, const RECT& Bounds)
		{
			Fill(Dc, Bounds, SystemColor(COLOR_BTNFACE));
			const auto Count = Header_GetItemCount(Window);
			const int HotItem = HotPart(Window);
			const auto Font = SendMessageW(Window, WM_GETFONT, 0, 0);
			if (Font)
				SelectObject(Dc, reinterpret_cast<HFONT>(Font));
			SetBkMode(Dc, TRANSPARENT);
			SetTextColor(Dc, IsWindowEnabled(Window) ? SystemColor(COLOR_INACTIVECAPTIONTEXT) : SystemColor(COLOR_GRAYTEXT));
			for (int I = 0; I < Count; ++I)
			{
				RECT Cell{};
				Header_GetItemRect(Window, I, &Cell);
				if (!RectVisible(Dc, &Cell))
					continue;
				TDcScope Clip(Dc);
				IntersectClipRect(Dc, Cell.left, Cell.top, Cell.right, Cell.bottom);
				PaintDarkHeaderItem(Dc, Cell, I == HotItem);
				HDITEMW Item{};
				Item.mask = HDI_FORMAT | HDI_TEXT | HDI_IMAGE | HDI_BITMAP;
				std::wstring Label(128, L' ');
				do
				{
					Item.pszText = Label.data();
					Item.cchTextMax = static_cast<int>(Label.size());
					if (!Header_GetItem(Window, I, &Item))
					{
						Item.pszText = nullptr;
						break;
					}
					if (!Item.pszText || wcsnlen(Item.pszText, Label.size()) + 1 < Label.size())
						break;
					Label.resize(Label.size() * 2);
				}
				while (true);
				RECT Content = Cell;
				InflateRect(&Content, -Px(Window, 5), 0);
				if (Item.fmt & (HDF_SORTUP | HDF_SORTDOWN))
				{
					Arrow(Dc, { (Cell.left + Cell.right) / 2, Cell.top + Px(Window, 3) }, Px(Window, 4), (Item.fmt & HDF_SORTUP) != 0,
						SystemColor(COLOR_INACTIVECAPTIONTEXT));
				}
				if ((Item.fmt & HDF_IMAGE) && Header_GetImageList(Window))
				{
					int W, H;
					auto Images = Header_GetImageList(Window);
					ImageList_GetIconSize(Images, &W, &H);
					const bool Right = Item.fmt & HDF_BITMAP_ON_RIGHT;
					ImageList_Draw(
						Images, Item.iImage, Dc, Right ? Content.right - W : Content.left, (Content.top + Content.bottom - H) / 2, ILD_TRANSPARENT);
					if (Right)
						Content.right -= W + Px(Window, 3);
					else
						Content.left += W + Px(Window, 3);
				}
				if ((Item.fmt & HDF_BITMAP) && Item.hbm)
				{
					BITMAP B{};
					GetObjectW(Item.hbm, sizeof(B), &B);
					const bool Right = Item.fmt & HDF_BITMAP_ON_RIGHT;
					DrawStateW(Dc, nullptr, nullptr, reinterpret_cast<LPARAM>(Item.hbm), 0, Right ? Content.right - B.bmWidth : Content.left,
						(Content.top + Content.bottom - B.bmHeight) / 2, B.bmWidth, B.bmHeight, DST_BITMAP);
					if (Right)
						Content.right -= B.bmWidth + Px(Window, 3);
					else
						Content.left += B.bmWidth + Px(Window, 3);
				}
				if (Item.fmt & HDF_SPLITBUTTON)
				{
					RECT Drop{};
					if (Header_GetItemDropDownRect(Window, I, &Drop))
					{
						Arrow(Dc, { (Drop.left + Drop.right) / 2, (Drop.top + Drop.bottom) / 2 }, Px(Window, 3), false,
							SystemColor(COLOR_INACTIVECAPTIONTEXT));
						Content.right = Drop.left;
					}
				}
				const UINT Align = (Item.fmt & HDF_RIGHT) ? DT_RIGHT : (Item.fmt & HDF_CENTER) ? DT_CENTER : DT_LEFT;
				if (Item.pszText)
					DrawTextW(Dc, Item.pszText, -1, &Content, Align | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
				if (GetFocus() == Window && Header_GetFocusedItem(Window) == I)
				{
					InflateRect(&Cell, -1, -1);
					DrawFocusRect(Dc, &Cell);
				}
			}
		}

		void DrawStatus(HWND Window, HDC Dc, RECT Bounds)
		{
			Fill(Dc, Bounds, SystemColor(COLOR_BTNFACE));
			SetBkMode(Dc, TRANSPARENT);
			SetTextColor(Dc, SystemColor(COLOR_WINDOWTEXT));
			auto Font = SendMessageW(Window, WM_GETFONT, 0, 0);
			if (Font)
				SelectObject(Dc, reinterpret_cast<HFONT>(Font));
			const bool Simple = SendMessageW(Window, SB_ISSIMPLE, 0, 0) != 0;
			const int Count = Simple ? 1 : static_cast<int>(SendMessageW(Window, SB_GETPARTS, 0, 0));
			const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
			const bool Grip = (Style & SBARS_SIZEGRIP) && !IsZoomed(GetAncestor(Window, GA_ROOT));
			for (int I = 0; I < Count; ++I)
			{
				RECT Cell = Bounds;
				if (!Simple && !SendMessageW(Window, SB_GETRECT, I, reinterpret_cast<LPARAM>(&Cell)))
					continue;
				if (!RectVisible(Dc, &Cell))
					continue;
				const int Part = Simple ? SB_SIMPLEID : I;
				// The native status bar reads simple text through part zero. SB_SIMPLEID is its write index.
				const auto Length = SendMessageW(Window, SB_GETTEXTLENGTHW, I, 0);
				const auto Flags = HIWORD(Length);
				if (!(Flags & SBT_NOBORDERS))
					Fill(Dc, { Cell.right - 1, Cell.top + 2, Cell.right, Cell.bottom - 2 }, SystemColor(COLOR_3DSHADOW));
				if (Flags & SBT_OWNERDRAW)
				{
					DRAWITEMSTRUCT Draw{ 0, static_cast<UINT>(GetDlgCtrlID(Window)), static_cast<UINT>(Part), ODA_DRAWENTIRE, 0, Window, Dc, Cell,
						static_cast<ULONG_PTR>(SendMessageW(Window, SB_GETTEXTW, I, 0)) };
					SendMessageW(GetParent(Window), WM_DRAWITEM, Draw.CtlID, reinterpret_cast<LPARAM>(&Draw));
					continue;
				}
				InflateRect(&Cell, -Px(Window, 3), 0);
				auto Icon = reinterpret_cast<HICON>(SendMessageW(Window, SB_GETICON, Part, 0));
				if (Icon && Icon != reinterpret_cast<HICON>(-1))
				{
					const int Size = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(Window));
					DrawIconEx(Dc, Cell.left, (Cell.top + Cell.bottom - Size) / 2, Icon, Size, Size, 0, nullptr, DI_NORMAL);
					Cell.left += Size + Px(Window, 3);
				}
				std::wstring Label(LOWORD(Length) + 1, L' ');
				SendMessageW(Window, SB_GETTEXTW, I, reinterpret_cast<LPARAM>(Label.data()));
				UINT Align = DT_LEFT;
				std::wstring_view Value(Label.data());
				if (!(Flags & SBT_NOTABPARSING) && Value.starts_with(L'\t'))
				{
					Value.remove_prefix(1);
					Align = DT_CENTER;
					if (Value.starts_with(L'\t'))
					{
						Value.remove_prefix(1);
						Align = DT_RIGHT;
					}
				}
				if (I + 1 == Count && Grip)
					Cell.right = std::min(Cell.right, Bounds.right - Px(Window, 16));
				DrawTextW(
					Dc, Value.data(), static_cast<int>(Value.size()), &Cell, Align | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
			}
			if (Grip)
			{
				const int Step = Px(Window, 4);
				for (int Y = 1; Y <= 3; ++Y)
					for (int X = 1; X <= 4 - Y; ++X)
					{
						const auto Right = Bounds.right - X * Step, Bottom = Bounds.bottom - Y * Step;
						Fill(Dc, { Right - 1, Bottom - 1, Right + 1, Bottom + 1 }, SystemColor(COLOR_INACTIVECAPTIONTEXT));
					}
			}
		}

		void DrawSpinButton(HWND Window, HDC Dc, RECT Half, bool Horizontal, int I)
		{
			const bool Hover = I == HotPart(Window) && IsWindowEnabled(Window);
			Fill(Dc, Half, Hover ? RGB(69, 69, 69) : SystemColor(COLOR_WINDOW));
			Frame(Dc, Half, SystemColor(COLOR_3DSHADOW));
			const POINT Center{ (Half.left + Half.right) / 2, (Half.top + Half.bottom) / 2 };
			const auto Ink = IsWindowEnabled(Window) ? SystemColor(COLOR_WINDOWTEXT) : SystemColor(COLOR_GRAYTEXT);
			const int Size = std::min<int>(Px(Window, 3), std::min(Half.right - Half.left, Half.bottom - Half.top) / 3);
			if (!Horizontal)
				Arrow(Dc, Center, Size, I == 0, Ink);
			else
			{
				const int Sign = I ? 1 : -1;
				const POINT Points[]{ { Center.x + Sign * Size / 2, Center.y }, { Center.x - Sign * Size / 2, Center.y - Size },
					{ Center.x - Sign * Size / 2, Center.y + Size } };
				DrawTriangleGlyph(Dc, Points[0], Points[1], Points[2], Ink);
			}
		}

		// The native calendar honors the month colors except for its two classic scroll buttons.
		void DrawMonthCalendar(HWND Window, HDC Dc, RECT Bounds)
		{
			Fill(Dc, Bounds, static_cast<COLORREF>(MonthCal_GetColor(Window, MCSC_BACKGROUND)));
			const RECT Buttons[]{ CalendarButton(Window, 0), CalendarButton(Window, 1) };
			{
				TDcScope Scope(Dc);
				for (auto R : Buttons)
					ExcludeClipRect(Dc, R.left, R.top, R.right, R.bottom);
				DefSubclassProc(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc), PRF_CLIENT);
			}
			for (int I = 0; I < 2; ++I)
				if (!IsRectEmpty(&Buttons[I]))
					DrawSpinButton(Window, Dc, Buttons[I], true, I);
		}

		void DrawSpin(HWND Window, HDC Dc, RECT Bounds)
		{
			const bool Horizontal = GetWindowLongPtrW(Window, GWL_STYLE) & UDS_HORZ;
			for (int I = 0; I < 2; ++I)
			{
				RECT Half = Bounds;
				if (Horizontal)
				{
					(I ? Half.left : Half.right) = (Bounds.left + Bounds.right) / 2;
				}
				else
				{
					(I ? Half.top : Half.bottom) = (Bounds.top + Bounds.bottom) / 2;
				}
				DrawSpinButton(Window, Dc, Half, Horizontal, I);
			}
		}

		// Measure tab outlines along the strip and towards the page, regardless of the strip's side.
		struct TTabAxes
		{
			bool Vertical, Reverse;
			LONG Breadth;

			RECT Transpose(RECT R) const
			{
				return Vertical ? RECT{ R.top, R.left, R.bottom, R.right } : R;
			}

			RECT Flip(RECT R) const
			{
				return Reverse ? RECT{ R.left, Breadth - R.bottom, R.right, Breadth - R.top } : R;
			}

			RECT Strip(RECT R) const
			{
				return Flip(Transpose(R));
			}

			RECT Client(RECT R) const
			{
				return Transpose(Flip(R));
			}
		};

		void DrawTabs(HWND Window, HDC Dc, RECT Bounds)
		{
			const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
			const bool Buttons = Style & TCS_BUTTONS, Vertical = Style & TCS_VERTICAL, Rounded = Windows11Appearance();
			const TTabAxes Axes{ Vertical, (Style & TCS_BOTTOM) != 0, Vertical ? Bounds.right : Bounds.bottom };
			const auto Surface = SystemColor(COLOR_BTNFACE), Edge = SystemColor(COLOR_WINDOWFRAME);
			const auto Padding = Px(Window, 2);
			Fill(Dc, Bounds, Surface);
			const int Selected = TabCtrl_GetCurSel(Window), Count = TabCtrl_GetItemCount(Window);
			RECT Adjacent{};
			RECT Pane = Axes.Strip(Bounds);
			if (Count && TabCtrl_GetItemRect(Window, Buttons || Selected < 0 ? Count - 1 : Selected, &Adjacent))
				Pane.top = Axes.Strip(Adjacent).bottom - 1;
			if (!HasTabPaneBorder(Window))
			{
				Fill(Dc, Axes.Client({ Pane.left, Pane.top, Pane.right, Pane.top + 1 }), Edge);
				Fill(Dc, Axes.Client({ Pane.left, Pane.top + 1, Pane.left + 1, Pane.top + 2 }), Edge);
				Fill(Dc, Axes.Client({ Pane.right - 1, Pane.top + 1, Pane.right, Pane.top + 2 }), Edge);
			}
			else if (Rounded)
			{
				TDcScope PaneDc(Dc);
				const auto R = Axes.Client(Pane);
				SelectObject(Dc, GetStockObject(NULL_BRUSH));
				SelectObject(Dc, GetStockObject(DC_PEN));
				SetDCPenColor(Dc, Edge);
				RoundRect(Dc, R.left, R.top, R.right, R.bottom, 4, 4);
			}
			else
				Frame(Dc, Axes.Client(Pane), Edge);
			auto Font = SendMessageW(Window, WM_GETFONT, 0, 0);
			if (Font)
				SelectObject(Dc, reinterpret_cast<HFONT>(Font));
			SetBkMode(Dc, TRANSPARENT);
			const bool Enabled = IsWindowEnabled(Window), OneRow = TabCtrl_GetRowCount(Window) == 1;
			const bool Focus = GetFocus() == Window && !(SendMessageW(Window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
			const int HotTab = HotPart(Window);
			for (int Pass = 0; Pass < Count; ++Pass)
			{
				// The selected outline overlaps its neighbours. Paint it last.
				const int I = Selected < 0 || Pass < Selected ? Pass : Pass == Count - 1 ? Selected : Pass + 1;
				const bool Active = I == Selected, Hot = I == HotTab && Enabled;
				RECT ItemRect{};
				if (!TabCtrl_GetItemRect(Window, I, &ItemRect))
					continue;
				auto Outline = Axes.Strip(ItemRect);
				if (!Buttons)
				{
					if (Active)
					{
						Outline.left -= 2;
						++Outline.bottom;
					}
					else
					{
						Outline.top += Padding;
						if (Selected < 0 || I != Selected + 1)
							--Outline.left;
					}
					if (OneRow && I + 1 < Count)
						++Outline.right;
				}
				RECT R = Axes.Client(Outline);
				if (!RectVisible(Dc, &R))
					continue;
				Fill(Dc, R, Active ? Surface : SystemColor(Hot ? COLOR_MENUHILIGHT : COLOR_WINDOW));
				Frame(Dc, R, Edge);
				if (Active && !Buttons)
					Fill(Dc, Axes.Client({ Outline.left + 1, Outline.bottom - 1, Outline.right - 1, Outline.bottom }), Surface);
				if (Active && Rounded)
					Fill(Dc, Axes.Client({ Outline.left + 1, Outline.top + 1, Outline.right - 1, Outline.top + 1 + Padding }),
						SystemColor(COLOR_HIGHLIGHT));
				const int Ink = !Enabled ? COLOR_GRAYTEXT : !Buttons && (Hot || Active) ? COLOR_WINDOWTEXT : COLOR_INACTIVECAPTIONTEXT;
				TDcScope ItemDc(Dc);
				SetTextColor(Dc, SystemColor(Ink));
				if (Style & TCS_OWNERDRAWFIXED)
				{
					DRAWITEMSTRUCT Draw{ ODT_TAB, static_cast<UINT>(GetDlgCtrlID(Window)), static_cast<UINT>(I), ODA_DRAWENTIRE,
						static_cast<UINT>(
							(I == Selected ? ODS_SELECTED : 0) | (GetFocus() == Window && TabCtrl_GetCurFocus(Window) == I ? ODS_FOCUS : 0)),
						Window, Dc, ItemRect, 0 };
					SendMessageW(GetParent(Window), WM_DRAWITEM, Draw.CtlID, reinterpret_cast<LPARAM>(&Draw));
					continue;
				}
				wchar_t Label[4096]{};
				TCITEMW Item{};
				Item.mask = TCIF_TEXT | TCIF_IMAGE | TCIF_STATE;
				Item.dwStateMask = TCIS_HIGHLIGHTED;
				Item.pszText = Label;
				Item.cchTextMax = static_cast<int>(std::size(Label));
				if (!TabCtrl_GetItem(Window, I, &Item))
					continue;
				if (Enabled && Buttons && (Item.dwState & TCIS_HIGHLIGHTED))
					SetTextColor(Dc, SystemColor(COLOR_HOTLIGHT));
				auto Content = Axes.Strip(ItemRect);
				if (!Buttons && !Active)
					Content.top += Padding;
				R = Axes.Client(Content);
				RECT Body = R;
				if (Style & TCS_VERTICAL)
				{
					const bool Left = !(Style & TCS_RIGHT);
					SetGraphicsMode(Dc, GM_ADVANCED);
					const XFORM Transform{ 0, Left ? -1.0f : 1.0f, Left ? 1.0f : -1.0f, 0, static_cast<float>(Left ? R.left : R.right),
						static_cast<float>(Left ? R.bottom : R.top) };
					SetWorldTransform(Dc, &Transform);
					Body = R = { 0, 0, R.bottom - R.top, R.right - R.left };
				}
				InflateRect(&Body, -Px(Window, 3), 0);
				auto Images = TabCtrl_GetImageList(Window);
				if (Images && Item.iImage >= 0)
				{
					int W, H;
					ImageList_GetIconSize(Images, &W, &H);
					ImageList_Draw(Images, Item.iImage, Dc, Body.left, (Body.top + Body.bottom - H) / 2, ILD_TRANSPARENT);
					Body.left += W + Px(Window, 2);
				}
				DrawTextW(Dc, Label, -1, &Body, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
				if (Focus && TabCtrl_GetCurFocus(Window) == I)
				{
					InflateRect(&R, -2, -2);
					DrawFocusRect(Dc, &R);
				}
			}
		}

		void DrawProgress(HWND Window, HDC Dc, RECT Bounds)
		{
			PBRANGE Range{};
			SendMessageW(Window, PBM_GETRANGE, FALSE, reinterpret_cast<LPARAM>(&Range));
			const auto Span = static_cast<long long>(Range.iHigh) - Range.iLow;
			const auto Position = SendMessageW(Window, PBM_GETPOS, 0, 0) - Range.iLow;
			const auto State = static_cast<int>(SendMessageW(Window, PBM_GETSTATE, 0, 0));
			PaintDarkProgress(Dc, Bounds, Position, Span, (GetWindowLongPtrW(Window, GWL_STYLE) & PBS_VERTICAL) != 0, State);
		}

		COLORREF ClientEdgeColor(HWND Window);

		void DrawDatePicker(HWND Window, HDC Dc)
		{
			// The control retains its localized layout, selection, checkbox and edit fields.
			DefSubclassProc(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc), PRF_CLIENT);
			RECT Field{};
			GetClientRect(Window, &Field);
			for (int I = 0; I < GetSystemMetricsForDpi(SM_CXEDGE, GetDpiForWindow(Window)); ++I)
			{
				Frame(Dc, Field, ClientEdgeColor(Window));
				InflateRect(&Field, -1, -1);
			}
			DATETIMEPICKERINFO Info{ sizeof(Info) };
			SendMessageW(Window, DTM_GETDATETIMEPICKERINFO, 0, reinterpret_cast<LPARAM>(&Info));
			if (IsRectEmpty(&Info.rcButton) || (GetWindowLongPtrW(Window, GWL_STYLE) & DTS_UPDOWN))
				return;
			const auto& R = Info.rcButton;
			Fill(Dc, R, HotPart(Window) == 0 ? RGB(69, 69, 69) : SystemColor(COLOR_WINDOW));
			Frame(Dc, R, SystemColor(COLOR_3DSHADOW));
			Arrow(Dc, { (R.left + R.right) / 2, (R.top + R.bottom) / 2 }, Px(Window, 4), false,
				IsWindowEnabled(Window) ? SystemColor(COLOR_WINDOWTEXT) : SystemColor(COLOR_GRAYTEXT));
		}

		void ApplyRichTextColor(HWND Window, bool Enabled)
		{
			CHARFORMAT2W Format{ sizeof(Format) };
			Format.dwMask = CFM_COLOR;
			Format.crTextColor = SystemColor(COLOR_WINDOWTEXT);
			Format.dwEffects = Enabled ? 0 : CFE_AUTOCOLOR;
			SendMessageW(Window, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&Format));
			if (SendMessageW(Window, EM_GETTEXTMODE, 0, 0) & TM_PLAINTEXT)
				SendMessageW(Window, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&Format));
		}

		// Ask the parent for the same surface the native label uses. A single text pass
		// avoids the highlight and shadow that STATIC adds when it sees WS_DISABLED.
		void DrawDisabledText(HWND Window, HDC Dc, RECT Bounds)
		{
			const auto Brush = reinterpret_cast<HBRUSH>(
				SendMessageW(GetParent(Window), WM_CTLCOLORSTATIC, reinterpret_cast<WPARAM>(Dc), reinterpret_cast<LPARAM>(Window)));
			FillRect(Dc, &Bounds, Brush);
			const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
			if (Font)
				SelectObject(Dc, Font);
			SetTextColor(Dc, SystemColor(COLOR_GRAYTEXT));
			SetBkMode(Dc, TRANSPARENT);
			const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
			const auto Type = Style & SS_TYPEMASK;
			UINT Flags = DT_EXPANDTABS | (Type == SS_RIGHT ? DT_RIGHT : Type == SS_CENTER ? DT_CENTER : DT_LEFT);
			if (Style & SS_CENTERIMAGE)
				Flags |= DT_SINGLELINE | DT_VCENTER;
			else if (Type != SS_LEFTNOWORDWRAP && Type != SS_SIMPLE)
				Flags |= DT_WORDBREAK;
			if (Style & SS_NOPREFIX)
				Flags |= DT_NOPREFIX;
			else if (SendMessageW(Window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL)
				Flags |= DT_HIDEPREFIX;
			if (Style & SS_EDITCONTROL)
				Flags |= DT_EDITCONTROL;
			switch (Style & SS_ELLIPSISMASK)
			{
				case SS_ENDELLIPSIS:
					Flags |= DT_END_ELLIPSIS;
					break;
				case SS_PATHELLIPSIS:
					Flags |= DT_PATH_ELLIPSIS;
					break;
				case SS_WORDELLIPSIS:
					Flags |= DT_WORD_ELLIPSIS;
					break;
			}
			std::wstring Text(GetWindowTextLengthW(Window) + 1, L' ');
			const int Length = GetWindowTextW(Window, Text.data(), static_cast<int>(Text.size()));
			DrawTextW(Dc, Text.data(), Length, &Bounds, Flags);
		}

		void DrawComboSelection(HWND Window, HDC Dc)
		{
			COMBOBOXINFO Info{ sizeof(Info) };
			GetComboBoxInfo(Window, &Info);
			auto Field = Info.rcItem;
			{
				// Keep the native themed frame and drop button. Only the selection field needs a highlight.
				TDcScope Chrome(Dc);
				ExcludeClipRect(Dc, Field.left, Field.top, Field.right, Field.bottom);
				DefSubclassProc(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc), PRF_CLIENT);
			}
			IntersectClipRect(Dc, Field.left, Field.top, Field.right, Field.bottom);
			SelectObject(Dc, reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0)));
			SetTextColor(Dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
			SetBkColor(Dc, GetSysColor(COLOR_HIGHLIGHT));
			FillRect(Dc, &Field, GetSysColorBrush(COLOR_HIGHLIGHT));
			if (GetWindowLongPtrW(Window, GWL_STYLE) & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE))
			{
				const auto Index = static_cast<UINT>(SendMessageW(Window, CB_GETCURSEL, 0, 0));
				DRAWITEMSTRUCT Item{ ODT_COMBOBOX, static_cast<UINT>(GetDlgCtrlID(Window)), Index, ODA_DRAWENTIRE,
					ODS_COMBOBOXEDIT | ODS_SELECTED | ODS_FOCUS, Window, Dc, Field,
					static_cast<ULONG_PTR>(SendMessageW(Window, CB_GETITEMDATA, Index, 0)) };
				SendMessageW(GetParent(Window), WM_DRAWITEM, Item.CtlID, reinterpret_cast<LPARAM>(&Item));
				return;
			}
			std::wstring Text(GetWindowTextLengthW(Window) + 1, L' ');
			const auto Length = GetWindowTextW(Window, Text.data(), static_cast<int>(Text.size()));
			Field.left += Px(Window, 1);
			DrawTextW(Dc, Text.data(), Length, &Field, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
		}

		bool PaintPart(TParts Parts, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result);

		void UpdatePartInteraction(TParts Parts, HWND Window, UINT Message, LPARAM L)
		{
			if (Message == WM_MOUSEMOVE)
			{
				TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, Window };
				if (TrackMouseEvent(&Track))
					UpdateHotPart(Window, Parts, { GET_X_LPARAM(L), GET_Y_LPARAM(L) });
			}
			if (Message == WM_MOUSELEAVE)
				UpdateHotPart(Window, Parts, { -1, -1 });
			if (Message == WM_SETFOCUS || Message == WM_KILLFOCUS)
				InvalidateRect(Window, nullptr, FALSE);
		}

		LRESULT CALLBACK DarkWindowProc(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			const auto Parts = static_cast<TParts>(Data);
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, DarkWindowProc, Id);
				return DefSubclassProc(Window, Message, W, L);
			}
			if (!DarkModeEnabled())
				return DefSubclassProc(Window, Message, W, L);
			if (Parts == TParts::Label && (IsWindowEnabled(Window) || (Message != WM_PAINT && Message != WM_PRINTCLIENT)))
				return DefSubclassProc(Window, Message, W, L);
			if (Parts == TParts::RichEdit)
			{
				TRichEditColors Colors;
				const auto Result = DefSubclassProc(Window, Message, W, L);
				// The native edit resets its default character format when its font or text mode changes.
				if (Message == WM_SETFONT || (Message == EM_SETTEXTMODE && Result == 0))
					ApplyRichTextColor(Window, true);
				return Result;
			}
			if (Parts == TParts::Combo)
			{
				LRESULT Result{};
				if ((Message == WM_CTLCOLOREDIT || Message == WM_CTLCOLORLISTBOX || Message == WM_CTLCOLORSTATIC) &&
					NativeClass(GetAncestor(Window, GA_ROOT), L"#32770") && DarkControlColor(Message, W, L, Result))
					return Result;
				if (Message == WM_SETFOCUS || Message == WM_KILLFOCUS)
					InvalidateRect(Window, nullptr, FALSE);
				if ((Message == WM_PAINT || Message == WM_PRINTCLIENT || Message == WM_PRINT) && GetFocus() == Window &&
					(GetWindowLongPtrW(Window, GWL_STYLE) & CBS_DROPDOWNLIST) == CBS_DROPDOWNLIST &&
					SendMessageW(Window, CB_GETCURSEL, 0, 0) != CB_ERR && PaintPart(Parts, Window, Message, W, L, Result))
				{
					return Result;
				}
				return DefSubclassProc(Window, Message, W, L);
			}
			if (Parts == TParts::Dialog || Parts == TParts::MessageBoxSurface)
			{
				// The system message box paints a light button strip over WM_ERASEBKGND.
				// Its text, icon and buttons are children, so only the background needs painting here.
				if (Parts == TParts::MessageBoxSurface && (Message == WM_PAINT || Message == WM_PRINTCLIENT))
					return DefWindowProcW(Window, Message, W, L);
				LRESULT Result{};
				// Task dialog radios sit on the themed primary panel, which has its own fill color.
				if ((Message == WM_CTLCOLORBTN || Message == WM_CTLCOLORSTATIC) && NativeClass(reinterpret_cast<HWND>(L), WC_BUTTONW))
				{
					const auto Child = reinterpret_cast<HWND>(L);
					const auto Type = GetWindowLongPtrW(Child, GWL_STYLE) & BS_TYPEMASK;
					if (Type == BS_RADIOBUTTON || Type == BS_AUTORADIOBUTTON)
					{
						const auto Color = TaskDialogBodyColor(Child);
						if (Color != CLR_INVALID)
						{
							const auto Dc = reinterpret_cast<HDC>(W);
							SetTextColor(Dc, SystemColor(IsWindowEnabled(Child) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
							SetBkColor(Dc, Color);
							SetDCBrushColor(Dc, Color);
							return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
						}
					}
				}
				if (DarkControlColor(Message, W, L, Result))
					return Result;
				if (Message == WM_ERASEBKGND && !NativeClass(Window, L"CtrlNotifySink"))
				{
					RECT R{};
					GetClientRect(Window, &R);
					Fill(reinterpret_cast<HDC>(W), R, SystemColor(COLOR_BTNFACE));
					return TRUE;
				}
				if (Message == WM_NOTIFY && L && reinterpret_cast<NMHDR*>(L)->code == NM_CUSTOMDRAW && DarkNativeCustomDraw(L, Result, nullptr))
					return Result;
				return DefSubclassProc(Window, Message, W, L);
			}

			UpdatePartInteraction(Parts, Window, Message, L);
			LRESULT Result{};
			return PaintPart(Parts, Window, Message, W, L, Result) ? Result : DefSubclassProc(Window, Message, W, L);
		}

		template<class TDraw>
		bool PaintControlPart(HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result, TDraw&& Draw)
		{
			if (Message == WM_ERASEBKGND)
			{
				Result = TRUE;
				return true;
			}
			if (Message != WM_PAINT && Message != WM_PRINTCLIENT && Message != WM_PRINT)
				return false;
			if (Message == WM_PRINT && !(L & PRF_CLIENT))
				return false;
			RECT Bounds{};
			GetClientRect(Window, &Bounds);
			const auto Render = [&](HDC Dc)
			{
				TDcScope Scope(Dc);
				Draw(Dc, Bounds);
			};
			if (Message == WM_PAINT && !W)
			{
				const TNativePaintScope Paint(Window);
				Render(Paint.GetDc());
			}
			else
			{
				Render(reinterpret_cast<HDC>(W));
				if (Message == WM_PRINT && (L & PRF_CHILDREN))
					DefSubclassProc(Window, Message, W, PRF_CHILDREN);
			}
			Result = 0;
			return true;
		}

		bool PaintPart(TParts Parts, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
		{
			return PaintControlPart(Window, Message, W, L, Result,
				[&](HDC Dc, RECT Bounds)
				{
					switch (Parts)
					{
						case TParts::Combo:
							DrawComboSelection(Window, Dc);
							break;
						case TParts::Label:
							DrawDisabledText(Window, Dc, Bounds);
							break;
						case TParts::Header:
							DrawHeader(Window, Dc, Bounds);
							break;
						case TParts::MonthCalendar:
							DrawMonthCalendar(Window, Dc, Bounds);
							break;
						case TParts::Spin:
							DrawSpin(Window, Dc, Bounds);
							break;
						case TParts::Progress:
							DrawProgress(Window, Dc, Bounds);
							break;
						case TParts::Tabs:
							DrawTabs(Window, Dc, Bounds);
							break;
						case TParts::Status:
							DrawStatus(Window, Dc, Bounds);
							break;
						default:
							break;
					}
				});
		}

	} // namespace

	bool PaintReadOnlyShortcut(HWND Window, const std::wstring& Text, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		// The hotkey control paints an opaque window-colored rectangle under its text even after background erase.
		return PaintControlPart(Window, Message, W, L, Result,
			[&](HDC Dc, RECT Bounds)
			{
				Fill(Dc, Bounds, SystemColor(COLOR_BTNFACE));
				SelectObject(Dc, reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0)));
				SetBkMode(Dc, TRANSPARENT);
				SetTextColor(Dc, SystemColor(IsWindowEnabled(Window) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
				Bounds.left += Px(Window, 1);
				DrawTextW(Dc, Text.c_str(), -1, &Bounds, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
			});
	}

	bool AddressFieldMessage(HWND Window, bool ReadOnly, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if ((Message != WM_PAINT && Message != WM_ERASEBKGND && Message != WM_PRINTCLIENT && Message != WM_CTLCOLOREDIT &&
				Message != WM_CTLCOLORSTATIC) ||
			(!ReadOnly && !DarkModeEnabled()))
			return false;
		const bool Enabled = IsWindowEnabled(Window) != FALSE;
		const int Background = Enabled && !ReadOnly ? COLOR_WINDOW : COLOR_BTNFACE;
		const auto Ink = SystemColor(Enabled ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT);
		if (Message == WM_CTLCOLOREDIT || Message == WM_CTLCOLORSTATIC)
		{
			const auto Dc = reinterpret_cast<HDC>(W);
			SetBkColor(Dc, SystemColor(Background));
			SetTextColor(Dc, Ink);
			Result = reinterpret_cast<LRESULT>(SystemColorBrush(Background));
			return true;
		}
		return PaintControlPart(Window, Message, W, L, Result,
			[&](HDC Dc, RECT Bounds)
			{
				Fill(Dc, Bounds, SystemColor(Background));
				SelectObject(Dc, reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0)));
				SetBkMode(Dc, TRANSPARENT);
				SetTextColor(Dc, Ink);
				// The native fields occupy four equal sections separated by dots centered on the divisions.
				for (int I = 1; I < 4; ++I)
				{
					const LONG Center = Bounds.left + 1 + I * ((Bounds.right - Bounds.left - 2) / 4);
					RECT R{ Center - Px(Window, 4), Bounds.top - 1, Center + Px(Window, 4), Bounds.bottom - 1 };
					DrawTextW(Dc, L".", 1, &R, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
				}
			});
	}

	bool DarkDatePickerMessage(HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (!DarkModeEnabled())
			return false;
		UpdatePartInteraction(TParts::DatePicker, Window, Message, L);
		return PaintControlPart(Window, Message, W, L, Result,
			[&](HDC Dc, RECT)
			{
				DrawDatePicker(Window, Dc);
			});
	}

	bool DarkTabMessage(HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (!DarkModeEnabled())
			return false;
		UpdatePartInteraction(TParts::Tabs, Window, Message, L);
		return PaintPart(TParts::Tabs, Window, Message, W, L, Result);
	}

	void PaintDarkTabStrip(HWND Window, HDC Dc, const RECT& Strip)
	{
		TDcScope Saved(Dc);
		IntersectClipRect(Dc, Strip.left, Strip.top, Strip.right, Strip.bottom);
		DrawTabs(Window, Dc, Strip);
	}

	bool PaintDarkStatusBar(HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		return PaintPart(TParts::Status, Window, Message, W, L, Result);
	}

	void DrawSplitButtonArrow(HWND Window, HDC Dc, RECT& Body, bool Enabled)
	{
		TDcScope Scope(Dc);
		BUTTON_SPLITINFO Info{};
		Info.mask = BCSIF_SIZE | BCSIF_STYLE;
		SendMessageW(Window, BCM_GETSPLITINFO, 0, reinterpret_cast<LPARAM>(&Info));
		const int Width = Info.size.cx > 0 ? Info.size.cx + Px(Window, 4) : GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(Window));
		RECT Drop = Body;
		if (Info.uSplitStyle & BCSS_ALIGNLEFT)
		{
			Drop.right = Body.left + Width;
			Body.left = Drop.right;
		}
		else
		{
			Drop.left = Body.right - Width;
			Body.right = Drop.left;
		}
		const LONG Divider = Info.uSplitStyle & BCSS_ALIGNLEFT ? Drop.right - 1 : Drop.left;
		Fill(Dc, { Divider, Drop.top + Px(Window, 3), Divider + 1, Drop.bottom - Px(Window, 3) }, SystemColor(COLOR_3DSHADOW));
		Arrow(Dc, { (Drop.left + Drop.right) / 2, (Drop.top + Drop.bottom) / 2 }, Px(Window, 3), false,
			SystemColor(Enabled ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
	}

	namespace
	{
		void DrawCommandLink(NMCUSTOMDRAW& Draw, const wchar_t* Caption, bool Default, bool Enabled, LRESULT Cues)
		{
			const auto Window = Draw.hdr.hwndFrom;
			const auto Dc = Draw.hdc;
			const auto Dpi = GetDpiForWindow(Window);
			const bool Pressed = Draw.uItemState & CDIS_SELECTED, Hot = Draw.uItemState & CDIS_HOT;
			const int State = !Enabled ? CMDLGS_DISABLED : Pressed ? CMDLGS_PRESSED : Hot ? CMDLGS_HOT : Default ? CMDLGS_DEFAULTED : CMDLGS_NORMAL;
			if (Enabled && (Pressed || Hot))
				Fill(Dc, Draw.rc, SystemColor(Pressed ? COLOR_WINDOW : COLOR_MENUHILIGHT));
			else
				DrawThemeParentBackground(Window, Dc, &Draw.rc);
			if (Enabled && (Default || Hot || Pressed))
				Frame(Dc, Draw.rc, SystemColor(Default ? COLOR_HIGHLIGHT : COLOR_3DSHADOW));

			// The button supplies both the elevation shield and an application image through its image list.
			BUTTON_IMAGELIST Images{};
			int Width = Px(Window, 16), Height = Width;
			const bool HasImage = Button_GetImageList(Window, &Images) && Images.himl && Images.himl != BCCL_NOGLYPH &&
				ImageList_GetIconSize(Images.himl, &Width, &Height);
			RECT Text = Draw.rc;
			Text.left += std::max(Px(Window, 40), Width + Px(Window, 16));
			Text.right -= Px(Window, 6);
			Text.top += Px(Window, 8);
			const int Left = Draw.rc.left + (Text.left - Draw.rc.left - Width) / 2;
			const int Top = Text.top + std::max(0, (Px(Window, 20) - Height) / 2);
			if (HasImage)
			{
				const int Index = ImageList_GetImageCount(Images.himl) >= State ? State - 1 : 0;
				ImageList_Draw(Images.himl, Index, Dc, Left, Top, ILD_TRANSPARENT);
			}
			else if (auto Theme = OpenThemeDataForDpi(nullptr, L"Button", Dpi))
			{
				RECT Glyph{ Left, Top, Left + Width, Top + Height };
				DrawThemeBackground(Theme, Dc, BP_COMMANDLINKGLYPH, State, &Glyph, nullptr);
				CloseThemeData(Theme);
			}

			LOGFONTW Face{};
			GetObjectW(GetCurrentObject(Dc, OBJ_FONT), sizeof(Face), &Face);
			Face.lfWeight = FW_NORMAL;
			Face.lfItalic = FALSE;
			const auto Line = [&](const wchar_t* Value, int Points, UINT Flags)
			{
				Face.lfHeight = -MulDiv(Points, Dpi, 72);
				const HFONT Font = CreateFontIndirectW(&Face);
				const auto Previous = SelectObject(Dc, Font);
				const int LineHeight = DrawTextW(Dc, Value, -1, &Text, DT_LEFT | DT_WORDBREAK | Flags);
				SelectObject(Dc, Previous);
				DeleteObject(Font);
				return LineHeight;
			};
			Text.top += Line(Caption, 12, (Cues & UISF_HIDEACCEL) ? DT_HIDEPREFIX : 0) + Px(Window, 2);
			DWORD Capacity = static_cast<DWORD>(Button_GetNoteLength(Window)) + 1;
			if (Capacity > 1)
			{
				std::wstring Note(Capacity, L' ');
				if (Button_GetNote(Window, Note.data(), &Capacity))
					Line(Note.c_str(), 8, DT_NOPREFIX);
			}
		}

		LRESULT DrawButton(NMCUSTOMDRAW& Draw, LONG_PTR Style, TDarkPartTheme* Buttons)
		{
			const HWND Window = Draw.hdr.hwndFrom;
			const auto Type = Style & BS_TYPEMASK;
			const bool Check = Type == BS_CHECKBOX || Type == BS_AUTOCHECKBOX || Type == BS_3STATE || Type == BS_AUTO3STATE;
			const bool Radio = Type == BS_RADIOBUTTON || Type == BS_AUTORADIOBUTTON;
			const bool Push = (!Check && !Radio) || (Style & BS_PUSHLIKE);
			TDcScope Scope(Draw.hdc);
			RECT Body = Draw.rc;
			const bool Enabled = IsWindowEnabled(Window) != FALSE;
			const auto Value = SendMessageW(Window, BM_GETCHECK, 0, 0);
			const bool Checked = Value != BST_UNCHECKED;
			const bool Pressed = Draw.uItemState & CDIS_SELECTED, Hover = Draw.uItemState & CDIS_HOT;
			const bool Command = Type == BS_COMMANDLINK || Type == BS_DEFCOMMANDLINK;
			if (Push && !Command)
			{
				Fill(Draw.hdc, Body,
					!Enabled                 ? SystemColor(COLOR_BTNFACE)
						: Pressed || Checked ? SystemColor(COLOR_3DLIGHT)
						: Hover              ? SystemColor(COLOR_3DLIGHT)
											 : SystemColor(COLOR_WINDOW));
				Frame(Draw.hdc, Body,
					(Type == BS_DEFPUSHBUTTON || Type == BS_DEFSPLITBUTTON) ? SystemColor(COLOR_HIGHLIGHT) : SystemColor(COLOR_3DSHADOW));
				if (Type == BS_SPLITBUTTON || Type == BS_DEFSPLITBUTTON)
					DrawSplitButtonArrow(Window, Draw.hdc, Body, Enabled);
			}
			else if (!Command)
			{
				HBRUSH Background = reinterpret_cast<HBRUSH>(
					SendMessageW(GetParent(Window), WM_CTLCOLORBTN, reinterpret_cast<WPARAM>(Draw.hdc), reinterpret_cast<LPARAM>(Window)));
				FillRect(Draw.hdc, &Body, Background);
				// System dialogs own the theme on their button windows. DCL windows share the session lease.
				const auto Lease = Buttons ? Buttons->Prepare(GetDpiForWindow(Window)) : TNativeThemeLease{};
				const auto Theme = Buttons ? (Lease ? Lease->GetHandle() : nullptr) : GetWindowTheme(Window);
				const int Part = Radio ? BP_RADIOBUTTON : BP_CHECKBOX;
				const int CheckBase = Value == BST_INDETERMINATE ? CBS_MIXEDNORMAL : Checked ? CBS_CHECKEDNORMAL : CBS_UNCHECKEDNORMAL;
				const int Base = Radio ? (Checked ? RBS_CHECKEDNORMAL : RBS_UNCHECKEDNORMAL) : CheckBase;
				// Both parts order the interaction states normal, hot, pressed, disabled.
				const int State = Base + (!Enabled ? 3 : Pressed ? 2 : Hover ? 1 : 0);
				const int Size = Px(Window, 13);
				SIZE Box{};
				const bool Themed = Theme && SUCCEEDED(GetThemePartSize(Theme, Draw.hdc, Part, State, nullptr, TS_DRAW, &Box));
				if (!Themed)
					Box = { Size, Size };
				const int Y = (Style & BS_VCENTER) == BS_TOP ? Body.top
					: (Style & BS_VCENTER) == BS_BOTTOM      ? Body.bottom - Box.cy
															 : (Body.top + Body.bottom - Box.cy) / 2;
				const int X = (Style & BS_LEFTTEXT) ? Body.right - Box.cx : Body.left;
				RECT Glyph{ X, Y, X + Box.cx, Y + Box.cy };
				if (Themed)
					DrawThemeBackground(Theme, Draw.hdc, Part, State, &Glyph, nullptr);
				else
				{
					// Older Windows 10 styles need one shared fallback when the dark button part is unavailable.
					auto Ink = Enabled ? SystemColor(COLOR_HIGHLIGHT) : SystemColor(COLOR_GRAYTEXT);
					if (Enabled && Checked && (Hover || Pressed))
					{
						const int Weight = Pressed ? 80 : 90;
						const int BackgroundInk = GetRValue(SystemColor(COLOR_BTNFACE));
						auto Mix = [&](int Channel)
						{
							return (Channel * Weight + BackgroundInk * (100 - Weight) + 50) / 100;
						};
						Ink = RGB(Mix(GetRValue(Ink)), Mix(GetGValue(Ink)), Mix(GetBValue(Ink)));
					}
					const auto Edge = Checked ? Ink : Hover ? SystemColor(COLOR_WINDOWTEXT) : SystemColor(COLOR_INACTIVECAPTIONTEXT);
					const auto Face = Checked && !Radio ? Ink : SystemColor(COLOR_BTNFACE);
					DrawRoundedGlyph(Draw.hdc, Glyph, Radio ? Size / 2.0 : Px(Window, 2), Face, Edge, Px(Window, 1));
					if (Radio && Checked)
					{
						InflateRect(&Glyph, -Px(Window, 3), -Px(Window, 3));
						DrawRoundedGlyph(Draw.hdc, Glyph, (Glyph.right - Glyph.left) / 2.0, Ink, Ink, 0);
					}
					else if (Checked)
					{
						if (Value == BST_INDETERMINATE)
						{
							const int Mid = Y + Size / 2;
							Fill(Draw.hdc, { X + Size / 4, Mid - Px(Window, 1), X + 3 * Size / 4, Mid + Px(Window, 1) }, RGB(0, 0, 0));
						}
						else
							DrawSymbolGlyph(Draw.hdc, Glyph, L'\xE73E', Px(Window, 11), RGB(0, 0, 0));
					}
				}
				if (Style & BS_LEFTTEXT)
					Body.right = X - Px(Window, 4);
				else
					Body.left = X + Box.cx + Px(Window, 4);
			}
			const auto Font = SendMessageW(Window, WM_GETFONT, 0, 0);
			if (Font)
				SelectObject(Draw.hdc, reinterpret_cast<HFONT>(Font));
			SetTextColor(Draw.hdc, Enabled ? SystemColor(COLOR_WINDOWTEXT) : SystemColor(COLOR_GRAYTEXT));
			SetBkMode(Draw.hdc, TRANSPARENT);
			const auto Cues = SendMessageW(Window, WM_QUERYUISTATE, 0, 0);
			std::wstring Label(GetWindowTextLengthW(Window) + 1, L' ');
			const auto Length = GetWindowTextW(Window, Label.data(), static_cast<int>(Label.size()));
			const bool Focused = GetFocus() == Window && !(Cues & UISF_HIDEFOCUS);
			if (Command)
				DrawCommandLink(Draw, Label.c_str(), Type == BS_DEFCOMMANDLINK, Enabled, Cues);
			else
			{
				UINT Flags = (Style & BS_MULTILINE) ? DT_WORDBREAK : DT_SINGLELINE;
				const auto Align = Style & BS_CENTER;
				Flags |= Align == BS_RIGHT ? DT_RIGHT : Align == BS_CENTER || (!Align && Push) ? DT_CENTER : DT_LEFT;
				if (Cues & UISF_HIDEACCEL)
					Flags |= DT_HIDEPREFIX;
				RECT Required = Body;
				DrawTextW(Draw.hdc, Label.data(), Length, &Required, Flags | DT_CALCRECT);
				if ((Style & BS_VCENTER) == BS_BOTTOM)
					Body.top = Body.bottom - (Required.bottom - Required.top);
				else if ((Style & BS_VCENTER) != BS_TOP)
					Body.top += (Body.bottom - Body.top - (Required.bottom - Required.top)) / 2;
				DrawTextW(Draw.hdc, Label.data(), Length, &Body, Flags);
				if (Focused && !Push && !IsRectEmpty(&Required))
				{
					const auto Space = Body.right - Body.left - (Required.right - Required.left);
					const auto Offset = Align == BS_RIGHT ? Space : Align == BS_CENTER ? Space / 2 : 0;
					OffsetRect(&Required, Body.left + Offset - Required.left, Body.top - Required.top);
					InflateRect(&Required, 2, 1);
					if (IntersectRect(&Required, &Required, &Draw.rc))
						DrawFocusRect(Draw.hdc, &Required);
				}
			}
			if (Focused && Push)
			{
				auto R = Draw.rc;
				InflateRect(&R, -2, -2);
				DrawFocusRect(Draw.hdc, &R);
			}
			return CDRF_SKIPDEFAULT;
		}
	} // namespace

	TNativeThemeLease TDarkPartTheme::Prepare(UINT Resolution)
	{
		if (Dpi != Resolution || Epoch != Themes.GetEpoch())
		{
			Lease = Themes.Prepare(TDpi(Resolution), Class, TNativeThemeLookup::OptionalExact);
			Epoch = Themes.GetEpoch();
			Dpi = Resolution;
		}
		return Lease;
	}

	void PaintDarkProgress(HDC Dc, RECT Bounds, long long Position, long long Span, bool Vertical, int State)
	{
		Fill(Dc, Bounds, SystemColor(COLOR_WINDOW));
		Frame(Dc, Bounds, SystemColor(COLOR_3DSHADOW));
		InflateRect(&Bounds, -1, -1);
		if (Span <= 0)
			return;
		if (Vertical)
			Bounds.top = Bounds.bottom - static_cast<LONG>((Bounds.bottom - Bounds.top) * Position / Span);
		else
			Bounds.right = Bounds.left + static_cast<LONG>((Bounds.right - Bounds.left) * Position / Span);
		Fill(Dc, Bounds, State == PBST_ERROR ? RGB(255, 110, 110) : State == PBST_PAUSED ? RGB(255, 205, 72) : SystemColor(COLOR_HIGHLIGHT));
	}

	bool DarkNativeCustomDraw(LPARAM L, LRESULT& Result, TDarkPartTheme* Buttons)
	{
		auto& Draw = *reinterpret_cast<NMCUSTOMDRAW*>(L);
		const auto Window = Draw.hdr.hwndFrom;
		if (NativeClass(Window, TRACKBAR_CLASSW))
		{
			if (Draw.dwDrawStage == CDDS_PREPAINT)
			{
				Result = CDRF_NOTIFYITEMDRAW;
				return true;
			}
			if (Draw.dwDrawStage != CDDS_ITEMPREPAINT)
				return false;
			if (Draw.dwItemSpec == TBCD_CHANNEL || Draw.dwItemSpec == TBCD_THUMB)
			{
				Fill(Draw.hdc, Draw.rc,
					Draw.dwItemSpec == TBCD_CHANNEL ? SystemColor(COLOR_3DSHADOW)
						: IsWindowEnabled(Window)   ? SystemColor(COLOR_HIGHLIGHT)
													: SystemColor(COLOR_GRAYTEXT));
				Result = CDRF_SKIPDEFAULT;
				return true;
			}
		}
		else if (NativeClass(Window, WC_BUTTONW) && Draw.dwDrawStage == CDDS_PREPAINT)
		{
			const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
			const auto Type = Style & BS_TYPEMASK;
			// Split, bitmap and owner-drawn buttons retain their own content renderer.
			if (Type <= BS_AUTO3STATE && !(Style & (BS_BITMAP | BS_ICON)) && (Type >= BS_CHECKBOX || !ModernDarkClasses()))
			{
				Result = DrawButton(Draw, Style, Buttons);
				return true;
			}
			if (Type == BS_AUTORADIOBUTTON || Type == BS_COMMANDLINK || Type == BS_DEFCOMMANDLINK)
			{
				Result = DrawButton(Draw, Style, Buttons);
				return true;
			}
		}
		return false;
	}

	namespace
	{
		constexpr wchar_t EdgeHot[] = L"Dcl.ClientEdge.Hot";

		COLORREF ClientEdgeColor(HWND Window)
		{
			return SystemColor(!IsWindowEnabled(Window) ? COLOR_3DDKSHADOW : GetPropW(Window, EdgeHot) ? COLOR_3DHIGHLIGHT : COLOR_3DSHADOW);
		}

		void PaintClientEdge(HWND Window, HDC Dc)
		{
			if (HasDockedSearchFrame(Window))
				return;
			const auto ExStyle = GetWindowLongPtrW(Window, GWL_EXSTYLE);
			const bool Edge = (ExStyle & WS_EX_CLIENTEDGE) != 0;
			if (!Edge && !(GetWindowLongPtrW(Window, GWL_STYLE) & WS_BORDER))
				return;
			RECT R{};
			GetWindowRect(Window, &R);
			OffsetRect(&R, -R.left, -R.top);
			const int Width = GetSystemMetricsForDpi(Edge ? SM_CXEDGE : SM_CXBORDER, GetDpiForWindow(Window));
			TDcScope Save(Dc);
			for (int I = 0; I < Width; ++I)
			{
				Frame(Dc, R, ClientEdgeColor(Window));
				InflateRect(&R, -1, -1);
			}
		}

		LRESULT CALLBACK ClientEdgeProc(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Scrolling)
		{
			if (M == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, ClientEdgeProc, Id);
				return DefSubclassProc(Window, M, W, L);
			}
			if (!Scrolling && (M == WM_MOUSEMOVE || M == WM_NCMOUSEMOVE))
			{
				TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE | (M == WM_NCMOUSEMOVE ? TME_NONCLIENT : 0u), Window };
				TrackMouseEvent(&Track);
				if (!GetPropW(Window, EdgeHot))
				{
					SetPropW(Window, EdgeHot, reinterpret_cast<HANDLE>(1));
					SendMessageW(Window, WM_NCPAINT, 1, 0);
				}
			}
			else if (M == WM_MOUSELEAVE || M == WM_NCMOUSELEAVE)
			{
				if (!Scrolling && PointerOutside(Window) && RemovePropW(Window, EdgeHot))
					SendMessageW(Window, WM_NCPAINT, 1, 0);
			}
			const bool Paint = M == WM_NCPAINT || (M == WM_PRINT && (L & PRF_NONCLIENT));
			LRESULT Result{};
			if (Paint && !HasDockedSearchFrame(Window))
			{
				TClientEdgeClip Clip(Window, M, W);
				Result = DefSubclassProc(Window, M, W, L);
			}
			else
				Result = DefSubclassProc(Window, M, W, L);
			if (Paint || M == WM_ENABLE)
			{
				const auto Dc = M == WM_PRINT ? reinterpret_cast<HDC>(W) : GetWindowDC(Window);
				PaintClientEdge(Window, Dc);
				if (M != WM_PRINT)
					ReleaseDC(Window, Dc);
			}
			return Result;
		}
	}

	void SetLinkAppearance(HWND Window, bool Enabled)
	{
		constexpr auto VisualStyle = L"Dcl.Link.VisualStyle";
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		if (Enabled && (Style & LWS_USEVISUALSTYLE))
		{
			SetPropW(Window, VisualStyle, reinterpret_cast<HANDLE>(1));
			SetWindowLongPtrW(Window, GWL_STYLE, Style & ~LWS_USEVISUALSTYLE);
		}
		else if (!Enabled && RemovePropW(Window, VisualStyle))
		{
			SetWindowLongPtrW(Window, GWL_STYLE, Style | LWS_USEVISUALSTYLE);
		}
		LITEM Item{};
		Item.mask = LIF_ITEMINDEX | LIF_STATE;
		Item.stateMask = LIS_DEFAULTCOLORS;
		Item.state = Enabled ? LIS_DEFAULTCOLORS : 0;
		while (SendMessageW(Window, LM_SETITEM, 0, reinterpret_cast<LPARAM>(&Item)))
			++Item.iLink;
	}

	DWORD WINAPI RichEditSystemColor(int Index)
	{
		return RichEditDepth && Index == COLOR_HOTLIGHT ? SystemColor(Index) : GetSysColor(Index);
	}

	constexpr UINT_PTR DarkControlId = 0x44434c42;

	void ApplyDarkMessageBox(HWND Window)
	{
		SetWindowSubclass(Window, DarkWindowProc, DarkControlId, static_cast<DWORD_PTR>(TParts::MessageBoxSurface));
	}

	void ConfigureDarkNativeControl(HWND Window, bool Enabled)
	{
		constexpr auto Id = DarkControlId;
		if (!Enabled)
		{
			RemovePropW(Window, HotPartKey);
			RemoveWindowSubclass(Window, DarkWindowProc, Id);
		}
		if (!Enabled)
		{
			RemovePropW(Window, EdgeHot);
			RemoveWindowSubclass(Window, ClientEdgeProc, Id);
		}
		else if ((GetWindowLongPtrW(Window, GWL_STYLE) & WS_CHILD) &&
			((GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) || (GetWindowLongPtrW(Window, GWL_STYLE) & WS_BORDER)))
		{
			SetWindowSubclass(Window, ClientEdgeProc, Id, HasScrollingFrame(Window));
		}
		const auto Attach = [&](TParts Part)
		{
			if (Enabled)
				SetWindowSubclass(Window, DarkWindowProc, Id, static_cast<DWORD_PTR>(Part));
		};
		if (NativeClass(Window, WC_COMBOBOXW) &&
			((GetWindowLongPtrW(Window, GWL_STYLE) & CBS_DROPDOWNLIST) == CBS_DROPDOWNLIST || NativeClass(GetAncestor(Window, GA_ROOT), L"#32770")))
		{
			Attach(TParts::Combo);
		}
		else if (NativeClass(Window, WC_STATICW) && !HasControlWindowHandler(Window))
		{
			const auto Type = GetWindowLongPtrW(Window, GWL_STYLE) & SS_TYPEMASK;
			if (Type == SS_LEFT || Type == SS_RIGHT || Type == SS_CENTER || Type == SS_SIMPLE || Type == SS_LEFTNOWORDWRAP)
				Attach(TParts::Label);
		}
		else if (NativeClass(Window, WC_HEADERW))
			Attach(TParts::Header);
		else if (NativeClass(Window, UPDOWN_CLASSW))
			Attach(TParts::Spin);
		else if (NativeClass(Window, WC_TABCONTROLW) && !HasControlWindowHandler(Window))
			Attach(TParts::Tabs);
		else if (NativeClass(Window, WC_LINK))
			SetLinkAppearance(Window, Enabled);
		else if (NativeClass(Window, DATETIMEPICK_CLASSW))
		{
			// The themed picker hard-codes a white field. Its classic renderer takes
			// system field and text colors and retains native editing and locale layout.
			if (Enabled)
				SetWindowTheme(Window, L"", L"");
		}
		else if (NativeClass(Window, PROGRESS_CLASSW) && !(GetWindowLongPtrW(Window, GWL_STYLE) & PBS_MARQUEE))
			Attach(TParts::Progress);
		else if (NativeClass(Window, STATUSCLASSNAMEW) && !HasControlWindowHandler(Window))
			Attach(TParts::Status);
		else if (NativeClass(Window, L"#32770") || NativeClass(Window, L"DirectUIHWND") || NativeClass(Window, L"CtrlNotifySink"))
			Attach(TParts::Dialog);
		else if (NativeClass(Window, MONTHCAL_CLASSW))
		{
			Attach(TParts::MonthCalendar);
			if (Enabled)
				SetWindowTheme(Window, L"", L"");
			// The title fill also supplies the weekday ink on the dark month surface.
			constexpr int Parts[]{ MCSC_BACKGROUND, MCSC_MONTHBK, MCSC_TEXT, MCSC_TITLEBK, MCSC_TITLETEXT, MCSC_TRAILINGTEXT };
			constexpr int Roles[]{ COLOR_BTNFACE, COLOR_WINDOW, COLOR_WINDOWTEXT, COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT, COLOR_GRAYTEXT };
			for (size_t I = 0; I < std::size(Parts); ++I)
				MonthCal_SetColor(Window, Parts[I], SystemColor(Roles[I]));
		}
		else if (NativeClass(Window, MSFTEDIT_CLASS))
		{
			if (Enabled)
				UseRichEditColors(Window);
			SendMessageW(Window, EM_SETBKGNDCOLOR, !Enabled, Enabled ? SystemColor(COLOR_WINDOW) : 0);
			Attach(TParts::RichEdit);
			ApplyRichTextColor(Window, Enabled);
		}
		else if (NativeClass(Window, TOOLTIPS_CLASSW))
		{
			if (Enabled)
				SetWindowTheme(Window, ExplorerWindowTheme(), nullptr);
			SendMessageW(Window, TTM_SETTIPBKCOLOR, SystemColor(COLOR_INFOBK), 0);
			SendMessageW(Window, TTM_SETTIPTEXTCOLOR, SystemColor(COLOR_INFOTEXT), 0);
		}
		else if (NativeClass(Window, TRACKBAR_CLASSW))
		{
			if (auto Tip = reinterpret_cast<HWND>(SendMessageW(Window, TBM_GETTOOLTIPS, 0, 0)))
				ApplyWindowColorMode(Tip);
		}
		else if (NativeClass(Window, TOOLBARCLASSNAMEW))
		{
			if (Enabled)
				SetWindowTheme(Window, L"", L"");
			if (auto Tip = reinterpret_cast<HWND>(SendMessageW(Window, TB_GETTOOLTIPS, 0, 0)))
				ApplyWindowColorMode(Tip);
		}
		else if (NativeClass(Window, REBARCLASSNAMEW))
		{
			if (Enabled)
				SetWindowTheme(Window, L"", L"");
			SendMessageW(Window, RB_SETBKCOLOR, 0, Enabled ? SystemColor(COLOR_BTNFACE) : CLR_DEFAULT);
			SendMessageW(Window, RB_SETTEXTCOLOR, 0, Enabled ? SystemColor(COLOR_WINDOWTEXT) : CLR_DEFAULT);
		}
	}
} // namespace Dcl::Detail
