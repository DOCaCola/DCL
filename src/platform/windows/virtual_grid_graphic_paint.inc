// A paint pass acquires each requested resource once, irrespective of the number of rows.
struct TPart
{
	std::optional<Detail::TNativeThemeLease> Lease;

	HTHEME Get(TDataGrid& Grid, UINT Dpi, const wchar_t* Name)
	{
		if (!Lease)
			Lease = Detail::TNativeThemeAccess::Pool(Grid).Prepare(TDpi(Dpi), Name, Detail::TNativeThemeLookup::OptionalExact);
		return *Lease ? (*Lease)->GetHandle() : nullptr;
	}
};

TPart Button, Progress, Track;
std::optional<TNativeImageView> Images;
using TFaceFont = std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)>;
TFaceFont Stars{ nullptr, &DeleteObject }, Link{ nullptr, &DeleteObject };

TDataGridValue ImageIndex;

void Image(TDataGrid& Grid, RECT Area, const TDataGridValue& Index, bool Center, bool Selected, bool Active)
{
	if (Index.IsEmpty() || Index.GetInteger() < 0 || IsRectEmpty(&Area))
		return;
	auto H = Grid.Data_->NativeImages;
	auto Size = Grid.Data_->NativeImageSize;
	if (!H)
	{
		if (!Images)
		{
			auto Source = Grid.GetImages();
			if (!Source)
				return;
			Images.emplace(Source.Get()->AcquireNativeView(TDpi(Dpi)));
		}
		H = Images->GetHandle();
		Size = Images->GetPixelSize();
	}
	if (Index.GetInteger() >= ImageList_GetImageCount(H))
		return;
	const auto Box = CenterGraphic(Area, Size.Width, Size.Height);
	const bool Clip = Size.Width > Area.right - Area.left || Size.Height > Area.bottom - Area.top;
	const auto Saved = Clip ? SaveDC(Dc) : 0;
	if (Clip)
		IntersectClipRect(Dc, Area.left, Area.top, Area.right, Area.bottom);
	IMAGELISTDRAWPARAMS Item{ sizeof(Item) };
	Item.himl = H;
	Item.i = static_cast<int>(Index.GetInteger());
	Item.hdcDst = Dc;
	Item.x = Center ? Box.left : Area.left;
	Item.y = Box.top;
	Item.rgbBk = CLR_NONE;
	Item.rgbFg = SystemColor(COLOR_HIGHLIGHT);
	Item.fStyle = ILD_TRANSPARENT;
	if (!Active)
		Item.fState = ILS_SATURATE;
	else if (Selected && !Items)
		Item.fStyle |= ILD_SELECTED;
	ImageList_DrawIndirect(&Item);
	if (Clip)
		RestoreDC(Dc, Saved);
}

void Graphic(TDataGrid& Grid, TFace Face, RECT Area, std::wstring_view Label, bool Hot, bool Down, bool Active, UINT Align)
{
	auto R = GraphicBounds(Face, Area, Dpi);
	if (IsRectEmpty(&R))
		return;
	const int SpanX = R.right - R.left, Height = R.bottom - R.top;
	const auto Muted = SystemColor(COLOR_GRAYTEXT), Accent = Active ? SystemColor(COLOR_HOTLIGHT) : Muted;
	const auto Ink = Active ? Text : Muted;
	switch (Face)
	{
		case TFace::CheckBox:
		{
			const bool On = GraphicValue(Face, Value) != 0;
			const int State = (On ? CBS_CHECKEDNORMAL : CBS_UNCHECKEDNORMAL) + (!Active ? 3 : Down ? 2 : Hot ? 1 : 0);
			const auto Theme = Button.Get(Grid, Dpi, Dark ? L"DarkMode_Explorer::Button" : L"Button");
			SIZE Size{};
			if (Theme && SUCCEEDED(GetThemePartSize(Theme, Dc, BP_CHECKBOX, State, nullptr, TS_DRAW, &Size)))
			{
				R = CenterGraphic(Area, std::min(Size.cx, Area.right - Area.left), std::min(Size.cy, Area.bottom - Area.top));
				if (SUCCEEDED(DrawThemeBackground(Theme, Dc, BP_CHECKBOX, State, &R, &Damage)))
					break;
			}
			DrawFrameControl(Dc, &R, DFC_BUTTON, DFCS_BUTTONCHECK | (On ? DFCS_CHECKED : 0) | (!Active ? DFCS_INACTIVE : 0));
			break;
		}
		case TFace::Button:
		{
			const int State = !Active ? PBS_DISABLED : Down ? PBS_PRESSED : Hot ? PBS_HOT : PBS_NORMAL;
			const auto Theme = Button.Get(Grid, Dpi, Dark ? L"DarkMode_Explorer::Button" : L"Button");
			if (!Theme || FAILED(DrawThemeBackground(Theme, Dc, BP_PUSHBUTTON, State, &R, &Damage)))
			{
				Fill(R, SystemColor(Down ? COLOR_3DSHADOW : COLOR_BTNFACE));
				SetDCBrushColor(Dc, Hot ? Accent : Muted);
				FrameRect(Dc, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
			}
			::SetTextColor(Dc, Ink);
			InflateRect(&R, -2, 0);
			DrawTextW(Dc, Label.data(), static_cast<int>(Label.size()), &R, DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
			break;
		}
		case TFace::Progress:
		{
			const int Position = GraphicValue(Face, Value);
			if (Dark)
			{
				Detail::PaintDarkProgress(Dc, R, Position, 100, false, PBST_NORMAL);
				break;
			}
			const auto Theme = Progress.Get(Grid, Dpi, L"Progress");
			if (!Theme || FAILED(DrawThemeBackground(Theme, Dc, PP_TRANSPARENTBAR, PBBS_NORMAL, &R, &Damage)))
				Fill(R, SystemColor(COLOR_3DSHADOW));
			InflateRect(&R, -1, -1);
			R.right = R.left + MulDiv(R.right - R.left, Position, 100);
			if (!IsRectEmpty(&R))
			{
				if (!Theme || FAILED(DrawThemeBackground(Theme, Dc, PP_FILL, PBFS_NORMAL, &R, &Damage)))
					Fill(R, Accent);
			}
			break;
		}
		case TFace::Rating:
		{
			if (!Stars)
			{
				LOGFONTW FaceInfo{};
				FaceInfo.lfHeight = -MulDiv(15, Dpi, 96);
				wcscpy_s(FaceInfo.lfFaceName, L"Segoe UI Symbol");
				Stars.reset(CreateFontIndirectW(&FaceInfo));
			}
			const auto Old = SelectObject(Dc, Stars.get());
			const int N = GraphicValue(Face, Value);
			const int Step = SpanX / 5;
			for (int I = 0; I < 5; ++I)
			{
				R.right = R.left + Step;
				::SetTextColor(Dc, I < N ? Accent : Ink);
				DrawTextW(Dc, I < N ? L"\x2605" : L"\x2606", 1, &R, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
				R.left = R.right;
			}
			SelectObject(Dc, Old);
			break;
		}
		case TFace::Slider:
		{
			const auto Theme = Track.Get(Grid, Dpi, Dark ? L"DarkMode_Explorer::Trackbar" : L"Trackbar");
			const int Thumb = ThumbWidth(R, Dpi), Span = SpanX - Thumb;
			const int At = MulDiv(Span, GraphicValue(Face, Value), 100);
			RECT Line = CenterGraphic(R, Span, std::min(Height, MulDiv(4, Dpi, 96)));
			RECT Knob = CenterGraphic(R, Thumb, std::min(Height, MulDiv(15, Dpi, 96)));
			Knob.left = R.left + At;
			Knob.right = Knob.left + Thumb;
			const int State = !Active ? TUS_DISABLED : Down ? TUS_PRESSED : Hot ? TUS_HOT : TUS_NORMAL;
			if (!Theme || FAILED(DrawThemeBackground(Theme, Dc, TKP_TRACK, TRS_NORMAL, &Line, &Damage)) ||
				FAILED(DrawThemeBackground(Theme, Dc, TKP_THUMB, State, &Knob, &Damage)))
			{
				Fill(Line, Muted);
				Line.right = Line.left + At;
				Fill(Line, Accent);
				Fill(Knob, Hot ? Ink : Accent);
			}
			break;
		}
		case TFace::Image:
			Image(Grid, R, Value, true, false, Active);
			break;
		case TFace::Color:
			if (!Value.IsEmpty())
			{
				Fill(R, Muted);
				InflateRect(&R, -1, -1);
				Fill(R, static_cast<COLORREF>(Value.GetInteger()) & 0xffffff);
			}
			break;
		case TFace::Hyperlink:
		{
			if (!Link)
			{
				LOGFONTW Style{};
				GetObjectW(GetCurrentObject(Dc, OBJ_FONT), sizeof(Style), &Style);
				Style.lfUnderline = TRUE;
				Link.reset(CreateFontIndirectW(&Style));
			}
			const auto Old = SelectObject(Dc, Link.get());
			::SetTextColor(Dc, Down ? Ink : Accent);
			DrawTextW(Dc, Label.data(), static_cast<int>(Label.size()), &R, Align | DT_END_ELLIPSIS | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER);
			SelectObject(Dc, Old);
			break;
		}
		case TFace::Text:
			break;
	}
}
