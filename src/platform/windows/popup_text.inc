namespace Detail
{
	RECT PopupWorkArea(HMONITOR Target)
	{
		MONITORINFO Info{ sizeof(Info) };
		if (!GetMonitorInfoW(Target, &Info))
			NativeError("Read popup work area");
		return Info.rcWork;
	}

	RECT MeasurePopupText(HDC Dc, std::wstring_view Text, HFONT Font, LONG Width)
	{
		RECT Bounds{};
		if (!Text.empty())
		{
			Bounds.right = std::max<LONG>(1, Width);
			const auto Previous = SelectObject(Dc, Font);
			DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Bounds, DT_CALCRECT | DT_NOPREFIX | DT_WORDBREAK);
			SelectObject(Dc, Previous);
		}
		return Bounds;
	}

	void DrawPopupText(HDC Dc, std::wstring_view Text, RECT Bounds, HFONT Font)
	{
		if (Text.empty() || IsRectEmpty(&Bounds))
			return;
		const auto Previous = SelectObject(Dc, Font);
		DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Bounds, DT_NOPREFIX | DT_WORDBREAK | DT_END_ELLIPSIS);
		SelectObject(Dc, Previous);
	}

	LONG ClampPopupCoordinate(std::int64_t Desired, LONG Start, LONG End, LONG Size)
	{
		return static_cast<LONG>(std::clamp<std::int64_t>(Desired, Start, End - Size));
	}
} // namespace Detail
