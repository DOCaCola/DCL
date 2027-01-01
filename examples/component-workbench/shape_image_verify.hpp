void VerifyShapeImage(TWorkbenchForm& Root, TLoadedForm& Loaded)
{
	auto& Shape = *GetFormComponent<TShape>(Loaded.GetRoot(), "ShapeSample").Get();
	auto& Picture = *GetFormComponent<TImage>(Loaded.GetRoot(), "PictureSample").Get();
	auto& View = RangeNamed<TScrollBox>(Loaded, "Viewport");
	Require(Shape.GetParent() == &View && Picture.GetParent() == &View, "Shape/Picture parent differs");
	Require(Shape.GetShape() == TShapeKind::RoundRect && Shape.GetPen().Width == 2 && Shape.GetPen().Style == TPenStyle::Dash &&
			Shape.GetPen().Mode == TPenMode::ExclusiveOr && Shape.GetBrush().Style == TBrushStyle::Cross,
		"Drawing style differs");
	Require(Picture.GetPicture().GetCount() == 1 && Picture.GetStretch() && Picture.GetCenter() && Picture.GetProportional() &&
			Picture.GetTransparent() && Picture.GetAutoSize(),
		"Authored Picture policy differs");
	const auto Geometry = std::get<TChildGeometry>(Picture.GetGeometry());
	Require(Geometry.Width == 150 && Geometry.Height == 110, "Picture authored geometry changed during AutoSize");
	const auto& Canonical = Picture.GetPicture().GetAsset(0).GetVariant(0);
	const auto Expected = LogicalToPixels(
		TLogicalSize{ std::max(Canonical.GetWidth(), Picture.GetMinWidth()), std::max(Canonical.GetHeight(), Picture.GetMinHeight()) },
		*Root.GetWindowDpi());
	const auto Bounds = *Picture.GetNativeBounds();
	Require(Bounds.Width == Expected.Width && Bounds.Height == Expected.Height, "Picture AutoSize projection differs");
	const auto Focus = GetFocus();
	for (const auto& Pair : std::array{ std::pair<TControl*, const char*>{ &Shape, "ShapeSample_OnClick" },
			 std::pair<TControl*, const char*>{ &Picture, "PictureSample_OnClick" } })
	{
		{
			const auto Original = Pair.first->GetGeometry();
			View.ScrollInView(*Pair.first);
			const auto Before = Root.Calls(Pair.second);
			const auto B = *Pair.first->GetNativeBounds();
			const auto Point = MAKELPARAM(B.Left + B.Width / 2, B.Top + B.Height / 2);
			SendMessageW(View.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
			SendMessageW(View.GetHandle(), WM_LBUTTONUP, 0, Point);
			Require(Root.Calls(Pair.second) == Before + 1 && !GetCapture() && GetFocus() == Focus, "Shape/Picture typed mouse route differs");
			Require(Pair.first->GetGeometry() == Original, "ScrollInView changed authored graphic geometry");
		}
	}
	std::puts(
		"WORKBENCH_SHAPE_IMAGE classes=2 fields=2 styles=exact picture=1 flags=5 autosize=projected geometry=authored mouse=typed focus=unchanged");
}
