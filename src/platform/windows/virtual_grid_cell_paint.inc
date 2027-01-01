std::map<std::pair<int, int>, RECT> Merged;
std::map<int, TFaceFont> Fonts;

struct TSelectedFont
{
	HDC Dc;
	HGDIOBJ Old = nullptr;

	~TSelectedFont()
	{
		if (Old)
			SelectObject(Dc, Old);
	}
};

HFONT CellFont(int Style)
{
	auto [It, Created] = Fonts.try_emplace(Style, nullptr, &DeleteObject);
	if (Created)
	{
		LOGFONTW Face{};
		GetObjectW(GetCurrentObject(Dc, OBJ_FONT), sizeof(Face), &Face);
		if (Style & 1)
			Face.lfWeight = FW_BOLD;
		if (Style & 2)
			Face.lfItalic = TRUE;
		if (Style & 4)
			Face.lfUnderline = TRUE;
		if (Style & 8)
			Face.lfStrikeOut = TRUE;
		if (Style & 16)
			Face.lfEscapement = Face.lfOrientation = 900;
		It->second.reset(CreateFontIndirectW(&Face));
		if (!It->second)
			throw std::system_error(GetLastError(), std::system_category(), "Grid cell font");
	}
	return It->second.get();
}

void VerticalCaption(RECT R, std::wstring_view Caption)
{
	TSelectedFont Selected{ Dc, SelectObject(Dc, CellFont(16)) };
	SIZE Extent{};
	GetTextExtentPoint32W(Dc, Caption.data(), static_cast<int>(Caption.size()), &Extent);
	const int X = R.left + (R.right - R.left - Extent.cy) / 2;
	const int Y = R.bottom - Padding;
	ExtTextOutW(Dc, X, Y, ETO_CLIPPED, &R, Caption.data(), static_cast<UINT>(Caption.size()), nullptr);
}

bool CustomDraw(TEvent<TDataGridDrawCell&>& Draw, const TDataGridCellStyle& Style, const RECT& Bounds, TDataGridDrawPhase Phase)
{
	struct TRestore
	{
		HDC Dc;
		int Saved;

		~TRestore()
		{
			RestoreDC(Dc, Saved);
		}
	} Guard{ Dc, SaveDC(Dc) };

	IntersectClipRect(Dc, Bounds.left, Bounds.top, Bounds.right, Bounds.bottom);
	TDataGridDrawCell Args{ Style, Dc, Bounds, Style, Phase };
	Draw.Invoke(Args);
	return Args.Handled;
}
