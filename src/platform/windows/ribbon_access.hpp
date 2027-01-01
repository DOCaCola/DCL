namespace Detail
{
	inline UINT RibbonLayoutMessage()
	{
		static const UINT Message = RegisterWindowMessageW(L"Dcl.Ribbon.Layout");
		return Message;
	}

	inline UINT RibbonFrameMessage()
	{
		static const UINT Message = RegisterWindowMessageW(L"Dcl.Ribbon.Frame");
		return Message;
	}

	void AttachScreenTips(TUiContext& Context);

	struct TRibbonAccess
	{
		static std::optional<TScreenTipText> ScreenTip(TControl& Target);

		// Client areas of a ribbon: the header band (the caption band while the ribbon
		// draws the form caption), its row for the header bars, the tab strip and the page body.
		struct TRibbonAreas
		{
			RECT Band;
			RECT Header;
			RECT Strip;
			RECT Body;
		};

		static TRibbonAreas Areas(TRibbon& R, RECT Client, TDpi Dpi);
		static std::vector<RECT> TabRects(TRibbon& R);
		static bool CustomFrame(const TRibbon& R);
		static void RequestFrame(TRibbon&);
		static void RefreshFormFrame(TForm&, bool RibbonRequest);
		static bool WantsCustomFrame(TRibbon& R);
		static std::optional<LRESULT> TabMessage(TRibbon& R, HWND Window, UINT M, WPARAM W, LPARAM L);
		static std::optional<LRESULT> FormMessage(TForm& Form, HWND Window, UINT M, WPARAM W, LPARAM L);
		static TPixelBounds EditorBounds(TRibbonGroup& Group, TControl& Editor, const TControlGeometry& Geometry, TDpi Dpi);
		static void PaintHeader(TCustomActionBar& Bar, HDC Dc, const std::function<void(HDC)>& Paint);
		static void PaintHeaderTips(TCustomActionBar& Bar, HDC Dc);
		static TCustomActionBar* HeaderBar(TRibbon& R, const TClassIdentity& Type);
		static TCustomActionBar* OwningBar(TRibbon& R, const TActionClientItem& Item);

		static bool IsHeader(const TClassIdentity& C)
		{
			return C.IsA(TRibbonApplicationMenuBar::StaticIdentity()) || C.IsA(TRibbonQuickAccessToolbar::StaticIdentity());
		}

		static bool Route(TRibbon&, HWND, UINT, WPARAM, LPARAM);
		static void ShowPage(TRibbon&);
		static void ShowGroup(TRibbonGroup&, bool);
		static void ClosePopup(TRibbon&, bool GroupOnly = false, bool RestoreFocus = true);
		static void PaintButton(TRibbonGroup&, HDC, RECT);
		static bool PopupInput(TRibbon&, HWND, UINT, WPARAM, LPARAM);
		static void CloseHost(TWinControl&, bool Dismiss);
		static void PaintClient(TRibbon&, HDC, bool Printing = false);
		static void PaintTabs(TRibbon&, HDC);
		static void PaintGroup(TRibbonGroup&, HDC);
		static RECT Footer(const TRibbonGroup&);
		static void PaintTip(HDC, RECT, std::wstring_view, bool);
		static void Redraw(TRibbon&);
	};
}
