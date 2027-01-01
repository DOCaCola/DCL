// Render with the same font, sort indicator and theme as the stationary
// heading. The image list copies this bitmap at the native drag threshold.
void TDataGrid::TState::BeginHeadingDrag(TDataGrid& Grid, const RECT& Bounds)
{
	const int Width = Bounds.right - Bounds.left, Height = Bounds.bottom - Bounds.top;
	BITMAPINFO Info{};
	Info.bmiHeader = { sizeof(BITMAPINFOHEADER), Width, -Height, 1, 32, BI_RGB };
	void* Bits = nullptr;
	const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> Bitmap(
		CreateDIBSection(nullptr, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0), &DeleteObject);
	if (!Bitmap)
		throw std::system_error(GetLastError(), std::system_category(), "Create grid heading bitmap");
	{
		const std::unique_ptr<std::remove_pointer_t<HDC>, decltype(&DeleteDC)> Memory(CreateCompatibleDC(nullptr), &DeleteDC);
		if (!Memory)
			throw std::system_error(GetLastError(), std::system_category(), "Create grid heading DC");
		const auto Dc = Memory.get();
		SelectObject(Dc, Bitmap.get());
		SetViewportOrgEx(Dc, -Bounds.left, -Bounds.top, nullptr);
		SetBkMode(Dc, TRANSPARENT);
		auto SelectedFont = Detail::TNativeFontAccess::Select(Grid, Dc);
		TPainter View(Grid, Dc, Bounds);
		View.Fill(Bounds, View.Background);
		Grid.PaintCell(View, { Pressed, -1 }, Bounds, false);
		GdiFlush();
	}
	// GDI leaves the alpha channel unspecified. The native drag copy applies its own translucency.
	auto* Pixels = static_cast<std::uint32_t*>(Bits);
	for (size_t I = 0; I < static_cast<size_t>(Width) * Height; ++I)
		Pixels[I] |= 0xff000000u;
	const std::unique_ptr<std::remove_pointer_t<HIMAGELIST>, decltype(&ImageList_Destroy)> DragImages(
		ImageList_Create(Width, Height, ILC_COLOR32, 1, 1), &ImageList_Destroy);
	if (!DragImages || ImageList_Add(DragImages.get(), Bitmap.get(), nullptr) < 0 ||
		!Ghost.Begin(DragImages.get(), Grid.GetHandle(), StartX - Bounds.left, 0))
		throw std::runtime_error("Cannot start grid heading drag.");
}

int TDataGrid::TState::ColumnDropTarget(int Pixel, RECT& Line) const
{
	const auto& Grid = *Owner.Get();
	const auto Dpi = GridScale(Grid.GetHandle());
	const int Left = Reserved(Dpi).Width;
	if (Pixel < Left || (Pressed < X.Fixed && LockFrozenColumns))
		return -1;
	int HitColumn = X.Hit(Pixel - Left, Dpi);
	if (HitColumn < 0)
		HitColumn = X.Count - 1;
	if ((HitColumn < X.Fixed) != (Pressed < X.Fixed))
		return -1;
	const auto Bounds = Grid.CellRect({ HitColumn, -1 });
	const bool After = Pixel >= Bounds.left + (Bounds.right - Bounds.left) / 2;
	const int Boundary = HitColumn + After;
	// Insertion boundaries refer to the layout before removing the source.
	const int To = Boundary - (Boundary > Pressed);
	if (To == Pressed)
		return -1;
	const int Width = MulDiv(2, Dpi, 96);
	const auto Pane = Grid.CellArea({ HitColumn, -1 });
	const LONG Edge = After ? Bounds.right : Bounds.left;
	if (Edge < Pane.left || Edge > Pane.right)
		return -1;
	const LONG XPos = std::max(Pane.left, std::min(Edge - Width / 2, Pane.right - Width));
	Line = { XPos, Bounds.top, XPos + Width, Bounds.bottom };
	return To;
}

void TDataGrid::TState::ClearHeadingDrag(HWND W)
{
	Ghost.End();
	if (W && !IsRectEmpty(&DropLine))
		InvalidateRect(W, &DropLine, FALSE);
	DropLine = {};
}

void TDataGrid::TState::MoveHeading(TPixelPoint Point)
{
	auto& Grid = *Owner.Get();
	const auto W = Grid.GetHandle();
	if (Pressed < X.Fixed && LockFrozenColumns)
		return;
	if (!Ghost)
	{
		const auto Dpi = GridScale(W);
		if (std::abs(Point.X - StartX) < GetSystemMetricsForDpi(SM_CXDRAG, Dpi) &&
			std::abs(Point.Y - StartY) < GetSystemMetricsForDpi(SM_CYDRAG, Dpi))
			return;
		BeginHeadingDrag(Grid, Grid.CellRect({ Pressed, -1 }));
	}
	RECT Line{};
	ColumnDropTarget(Point.X, Line);
	const bool Changed = !EqualRect(&Line, &DropLine);
	if (Changed)
	{
		if (!IsRectEmpty(&DropLine))
			InvalidateRect(W, &DropLine, FALSE);
		DropLine = Line;
		if (!IsRectEmpty(&DropLine))
			InvalidateRect(W, &DropLine, FALSE);
	}
	if (Changed || !Ghost.Shown())
	{
		Detail::TDragImage::TPaint Paint(Ghost);
		UpdateWindow(W);
	}
	RECT Window{};
	GetWindowRect(W, &Window);
	POINT Origin{ Point.X, 0 };
	ClientToScreen(W, &Origin);
	Origin.x -= Window.left;
	Origin.y -= Window.top;
	Ghost.Move(Origin);
}
