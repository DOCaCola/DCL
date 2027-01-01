class TRangesPageCheck final : public TRangesPage
{
public:
	using TRangesPage::TRangesPage;

	void PrepareCapture() override
	{
		auto wnd = Demo<TScrollBar>("Fine").GetHandle();
		RECT rect{};
		GetClientRect(wnd, &rect);
		SendMessageW(wnd, WM_MOUSEMOVE, 0, MAKELPARAM(rect.right / 2, rect.bottom / 2));
	}

protected:
	bool OptionApplied() override
	{
		return Demo<TProgressBar>("Progress").State == TProgressBarState::Paused;
	}

	void VerifyExample() override
	{
		auto wnd = Demo<TScrollBar>("Fine").GetHandle();
		SCROLLBARINFO info{ sizeof(info) };
		if (!GetScrollBarInfo(wnd, OBJID_CLIENT, &info) || info.dxyLineButton <= 0 || info.xyThumbBottom - info.xyThumbTop < info.dxyLineButton ||
			info.rcScrollBar.bottom - info.rcScrollBar.top < GetSystemMetricsForDpi(SM_CYHSCROLL, GetDpiForWindow(wnd)))
			throw std::logic_error("Fine adjustment scrollbar has no usable thumb or arrow buttons");
		const auto tips = [this]
		{
			const auto level = Demo<TTrackBar>("Level").GetHandle();
			return (GetWindowLongPtrW(level, GWL_STYLE) & TBS_TOOLTIPS) && SendMessageW(level, TBM_GETTOOLTIPS, 0, 0);
		};
		const auto choose = [this](const char* name)
		{
			SendMessageW(Control<TRadioButton>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
		};
		if (!tips())
			throw std::logic_error("Transfer level has no position tip");
		choose("TipHidden");
		if (tips() || Demo<TTrackBar>("Level").PositionToolTip != TTrackBarPositionToolTip::None)
			throw std::logic_error("Hidden position tip is still shown");
		choose("TipBelow");
		if (!tips() || Demo<TTrackBar>("Level").PositionToolTip != TTrackBarPositionToolTip::Bottom)
			throw std::logic_error("Position tip did not move below the thumb");
		choose("TipAbove");
	}
};
