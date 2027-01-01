TGridOrdering TColorGrid::GetGridOrdering() const
{
	GetContext().CheckThread();
	return GridOrdering_;
}

void TColorGrid::SetGridOrdering(TGridOrdering V)
{
	CheckMutable();
	Detail::ModernInteger<0, 4>(static_cast<std::int64_t>(V));
	if (GridOrdering_ == V)
		return;
	GridOrdering_ = V;
	Refresh();
}

int TColorGrid::GetForegroundIndex() const
{
	GetContext().CheckThread();
	return ForegroundIndex_;
}

void TColorGrid::SetForegroundIndex(int V)
{
	CheckMutable();
	Detail::ModernInteger<0, 15>(static_cast<std::int64_t>(V));
	if (!ForegroundEnabled_)
		return;
	if (ForegroundIndex_ == V)
		return;
	ForegroundIndex_ = V;
	Refresh();
	if (IsApplicationReady())
		OnChange_.Invoke();
}

int TColorGrid::GetBackgroundIndex() const
{
	GetContext().CheckThread();
	return BackgroundIndex_;
}

void TColorGrid::SetBackgroundIndex(int V)
{
	CheckMutable();
	Detail::ModernInteger<0, 15>(static_cast<std::int64_t>(V));
	if (!BackgroundEnabled_)
		return;
	if (BackgroundIndex_ == V)
		return;
	BackgroundIndex_ = V;
	Refresh();
	if (IsApplicationReady())
		OnChange_.Invoke();
}

bool TColorGrid::GetForegroundEnabled() const
{
	GetContext().CheckThread();
	return ForegroundEnabled_;
}

void TColorGrid::SetForegroundEnabled(bool V)
{
	CheckMutable();
	if (ForegroundEnabled_ == V)
		return;
	ForegroundEnabled_ = V;
	Refresh();
	if (IsApplicationReady())
		OnChange_.Invoke();
}

bool TColorGrid::GetBackgroundEnabled() const
{
	GetContext().CheckThread();
	return BackgroundEnabled_;
}

void TColorGrid::SetBackgroundEnabled(bool V)
{
	CheckMutable();
	if (BackgroundEnabled_ == V)
		return;
	BackgroundEnabled_ = V;
	Refresh();
	if (IsApplicationReady())
		OnChange_.Invoke();
}

bool TColorGrid::GetClickEnablesColor() const
{
	GetContext().CheckThread();
	return ClickEnablesColor_;
}

void TColorGrid::SetClickEnablesColor(bool V)
{
	CheckMutable();
	if (ClickEnablesColor_ == V)
		return;
	ClickEnablesColor_ = V;
	Refresh();
}

TImageCollection TSpinButton::GetUpGlyph() const
{
	GetContext().CheckThread();
	return UpGlyph_;
}

void TSpinButton::SetUpGlyph(const TImageCollection& V)
{
	CheckMutable();
	if (V.GetCount() > 1)
		throw std::invalid_argument("A spin glyph accepts at most one image.");
	if (UpGlyph_ == V)
		return;
	UpGlyph_ = V;
	Refresh();
}

TImageCollection TSpinButton::GetDownGlyph() const
{
	GetContext().CheckThread();
	return DownGlyph_;
}

void TSpinButton::SetDownGlyph(const TImageCollection& V)
{
	CheckMutable();
	if (V.GetCount() > 1)
		throw std::invalid_argument("A spin glyph accepts at most one image.");
	if (DownGlyph_ == V)
		return;
	DownGlyph_ = V;
	Refresh();
}

TComponentRef<TWinControl> TSpinButton::GetFocusControl() const
{
	GetContext().CheckThread();
	return FocusControl_;
}

TCalendarWeekStart TCalendar::GetStartOfWeek() const
{
	GetContext().CheckThread();
	return StartOfWeek_;
}

void TCalendar::SetStartOfWeek(TCalendarWeekStart V)
{
	CheckMutable();
	Detail::ModernInteger<1, 7>(static_cast<std::int64_t>(V));
	if (StartOfWeek_ == V)
		return;
	StartOfWeek_ = V;
	Refresh();
}

bool TCalendar::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void TCalendar::SetReadOnly(bool V)
{
	CheckMutable();
	if (ReadOnly_ == V)
		return;
	ReadOnly_ = V;
	Refresh();
}

TDirectoryTextCase TDirectoryOutline::GetTextCase() const
{
	GetContext().CheckThread();
	return TextCase_;
}

void TDirectoryOutline::SetTextCase(TDirectoryTextCase V)
{
	CheckMutable();
	Detail::ModernInteger<0, 2>(static_cast<std::int64_t>(V));
	if (TextCase_ == V)
		return;
	TextCase_ = V;
	Refresh();
}
