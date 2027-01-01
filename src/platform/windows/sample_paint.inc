namespace Detail
{
	// Client bounds of one of the sixteen color cells, laid out in rows of the grid ordering.
	RECT ColorGridCell(const RECT& Box, TGridOrdering Ordering, int Index)
	{
		const int Rows = 1 << static_cast<int>(Ordering);
		const int Cols = 16 / Rows;
		const int X = Index % Cols;
		const int Y = Index / Cols;
		return { X * Box.right / Cols, Y * Box.bottom / Rows, (X + 1) * Box.right / Cols, (Y + 1) * Box.bottom / Rows };
	}
} // namespace Detail

TColorGrid::TColorGrid(TConstructionKey Key)
	: TCustomControl(Key)
	, OnChange_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 100, 100 });
}

void TColorGrid::Refresh()
{
	if (HandleAllocated())
		Invalidate();
	Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
}

COLORREF TColorGrid::GetPaletteColor(int Index) const
{
	GetContext().CheckThread();
	Detail::ModernInteger<0, 15>(std::int64_t{ Index });
	PALETTEENTRY Entry{};
	if (!GetPaletteEntries(static_cast<HPALETTE>(GetStockObject(DEFAULT_PALETTE)), Index < 8 ? Index : Index + 4, 1, &Entry))
		NativeError("Read system palette");
	return RGB(Entry.peRed, Entry.peGreen, Entry.peBlue);
}

void TColorGrid::Paint(HDC Dc, const RECT&)
{
	const auto Box = ModernBounds(*this);
	SetBkMode(Dc, TRANSPARENT);
	for (int I = 0; I < 16; ++I)
	{
		RECT Cell = Detail::ColorGridCell(Box, GridOrdering_, I);
		const auto RGBValue = GetPaletteColor(I);
		CalendarFill(Dc, Cell, RGBValue);
		::SetTextColor(Dc, GetRValue(RGBValue) * 3 + GetGValue(RGBValue) * 6 + GetBValue(RGBValue) > 1270 ? RGB(0, 0, 0) : RGB(255, 255, 255));
		std::wstring Mark;
		if (ForegroundEnabled_ && ForegroundIndex_ == I)
			Mark += L'F';
		if (BackgroundEnabled_ && BackgroundIndex_ == I)
			Mark += L'B';
		DrawTextW(Dc, Mark.c_str(), static_cast<int>(Mark.size()), &Cell, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		if (GetFocus() == GetHandle() && Selection_ == I)
			DrawFocusRect(Dc, &Cell);
	}
}

void TColorGrid::Choose(bool Foreground)
{
	auto& SelectorEnabled = Foreground ? ForegroundEnabled_ : BackgroundEnabled_;
	if (!SelectorEnabled && !ClickEnablesColor_)
		return;
	auto& Index = Foreground ? ForegroundIndex_ : BackgroundIndex_;
	const bool Changed = !SelectorEnabled || Index != Selection_;
	SelectorEnabled = true;
	Index = Selection_;
	Refresh();
	if (Changed && IsApplicationReady())
		OnChange_.Invoke();
}

void TColorGrid::CancelInteraction()
{
	DragButton_ = TPointerButton::None;
	if (HandleAllocated() && GetCapture() == GetHandle())
		ReleaseCapture();
}

bool TColorGrid::Input(const TCustomInput& V)
{
	const int Rows = 1 << static_cast<int>(GridOrdering_), Cols = 16 / Rows;
	if (V.Kind == TCustomInputKind::PointerUp && V.Button == DragButton_)
	{
		CancelInteraction();
		return true;
	}
	const bool Begin = V.Kind == TCustomInputKind::PointerDown && (V.Button == TPointerButton::Left || V.Button == TPointerButton::Right);
	if (Begin || (V.Kind == TCustomInputKind::PointerMove && DragButton_ != TPointerButton::None))
	{
		const auto R = ModernBounds(*this);
		const auto P = V.ClientPosition;
		if (P.X < 0 || P.Y < 0 || P.X >= R.right || P.Y >= R.bottom)
			return false;
		if (Begin)
		{
			DragButton_ = V.Button;
			Detail::CaptureGesture(GetHandle());
		}
		Selection_ = (P.Y * Rows / R.bottom) * Cols + P.X * Cols / R.right;
		Refresh();
		Choose(DragButton_ == TPointerButton::Left);
		return true;
	}
	if (V.Kind != TCustomInputKind::KeyDown)
		return false;
	switch (V.Key)
	{
		case 'F':
			Choose(true);
			return true;
		case 'B':
			Choose(false);
			return true;
		case VK_HOME:
			Selection_ = 0;
			break;
		case VK_END:
			Selection_ = 15;
			break;
		case VK_LEFT:
			Selection_ = (Selection_ + 15) % 16;
			break;
		case VK_SPACE:
		case VK_RIGHT:
			Selection_ = (Selection_ + 1) % 16;
			break;
		case VK_UP:
			Selection_ = Selection_ >= Cols ? Selection_ - Cols : Selection_ ? 16 - Cols + Selection_ - 1 : 15;
			break;
		case VK_DOWN:
			Selection_ = Selection_ + Cols < 16 ? Selection_ + Cols : Selection_ != 15 ? Selection_ % Cols + 1 : 0;
			break;
		default:
			return false;
	}
	Refresh();
	return true;
}
