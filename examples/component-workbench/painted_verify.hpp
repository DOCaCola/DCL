void VerifyPaintedControls(TWorkbenchForm& Root, TLoadedForm& Loaded)
{
	auto& View = RangeNamed<TScrollBox>(Loaded, "Viewport");
	auto& Paint = *GetFormComponent<TPaintBox>(Loaded.GetRoot(), "PaintCanvas").Get();
	auto& Bevel = *GetFormComponent<TBevel>(Loaded.GetRoot(), "PaintEdge").Get();
	Require(Paint.GetParent() == &View && Bevel.GetParent() == &View, "Painted parent differs");
	Require(Bevel.GetShape() == TBevelShape::Frame && Bevel.GetStyle() == TBevelStyle::Raised, "Authored bevel style differs");
	const auto Geometry = Paint.GetGeometry();
	View.ScrollInView(Paint);
	Require(Paint.GetNativeBounds().has_value() && Bevel.GetNativeBounds().has_value(), "Graphic native projection missing");
	const auto PaintBefore = Root.Calls("PaintCanvas_OnPaint");
	TVerificationPaintTarget Target(View.GetHandle());
	SendMessageW(View.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Target.Get()), PRF_CLIENT);
	Require(Root.Calls("PaintCanvas_OnPaint") == PaintBefore + 1, "Generated native paint was not delivered once");
	const auto B = *Paint.GetNativeBounds();
	const auto Focus = GetFocus();
	RECT Client{};
	Require(GetClientRect(View.GetHandle(), &Client) != FALSE, "Viewport client missing");
	Require(
		B.Left >= 0 && B.Top >= 0 && B.Left + B.Width <= Client.right && B.Top + B.Height <= Client.bottom, "ScrollInView did not expose PaintBox");
	const auto Clicks = Root.Calls("PaintCanvas_OnClick"), ParentClicks = Root.Calls("Root_OnClick"), ViewClicks = Root.Calls("Viewport_OnClick");
	const auto Point = MAKELPARAM(B.Left + B.Width / 2, B.Top + B.Height / 2);
	SendMessageW(View.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	Require(GetCapture() == View.GetHandle(), "Graphic capture transport differs");
	SendMessageW(View.GetHandle(), WM_LBUTTONUP, 0, Point);
	Require(Root.Calls("PaintCanvas_OnClick") == Clicks + 1 && Root.Calls("Root_OnClick") == ParentClicks &&
			Root.Calls("Viewport_OnClick") == ViewClicks && !GetCapture() && GetFocus() == Focus,
		"Graphic native mouse route differs");
	Require(Paint.GetGeometry() == Geometry, "ScrollInView changed authored PaintBox geometry");
	std::puts(
		"WORKBENCH_PAINTED classes=2 fields=2 logical_sender=exact native_paint=once native_mouse=parent_transport focus=unchanged memory_only=1 scroll_in_view=real geometry=authored");
}
