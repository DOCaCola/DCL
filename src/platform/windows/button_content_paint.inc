namespace Detail
{
	namespace
	{
		std::optional<TCommandGlyph> KindGlyph(TBitButtonKind Kind)
		{
			using G = TCommandGlyph;
			switch (Kind)
			{
				case TBitButtonKind::OK:
				case TBitButtonKind::Yes:
					return G::Check;
				case TBitButtonKind::Cancel:
				case TBitButtonKind::Close:
				case TBitButtonKind::No:
					return G::ButtonCancel;
				case TBitButtonKind::Help:
					return G::ButtonHelp;
				case TBitButtonKind::Abort:
					return G::ButtonAbort;
				case TBitButtonKind::Ignore:
					return G::MoveRight;
				case TBitButtonKind::Retry:
					return G::Retry;
				case TBitButtonKind::All:
					return G::CheckGroup;
				case TBitButtonKind::Custom:
					return {};
			}
			throw std::invalid_argument("Unknown button glyph.");
		}
	} // namespace

	void TButtonContent::Paint(HDC Dc, RECT Area, TDpi Dpi, TComponentRef<TAction> Action, std::wstring_view Text, int State, bool Flat, bool Focus,
		bool HidePrefix, bool WordWrap, TBitButtonKind Kind)
	{
		if (IsRectEmpty(&Area))
			return;
		const auto Session = ExistingSession(Self.Get()->GetContext());
		const auto Font = Session->Fonts.Prepare(TNativeFontAccess::Resolve(*Self.Get()), Dpi);
		TCanvasDcScope Save(Dc);
		CanvasSelect(Dc, Font->GetHandle());
		if (IntersectClipRect(Dc, Area.left, Area.top, Area.right, Area.bottom) == ERROR)
			NativeError("Clip button content");
		if (!Flat || State == PBS_HOT || State == PBS_PRESSED)
		{
			if (!Theme || !Theme->IsCurrent() || Theme->GetDpi() != Dpi)
				Theme = Session->Themes.Prepare(Dpi, L"BUTTON");
			if (Theme && !Session->Colors.GetEnvironment().HighContrast)
			{
				if (FAILED(DrawThemeBackground(Theme->GetHandle(), Dc, BP_PUSHBUTTON, State, &Area, nullptr)))
					throw std::runtime_error("Could not draw the button theme.");
			}
			else
			{
				UINT Flags = DFCS_BUTTONPUSH;
				if (State == PBS_PRESSED)
					Flags |= DFCS_PUSHED;
				if (State == PBS_DISABLED)
					Flags |= DFCS_INACTIVE;
				if (State == PBS_DEFAULTED)
				{
					FrameRect(Dc, &Area, ::Dcl::SystemColorBrush(COLOR_WINDOWFRAME));
					InflateRect(&Area, -1, -1);
				}
				if (!DrawFrameControl(Dc, &Area, DFC_BUTTON, Flags))
					NativeError("Draw classic button");
			}
		}
		if (auto* Control = Self.Get(); Control && Control->GetClassIdentity().IsA(TButton::StaticIdentity()))
		{
			auto& Button = static_cast<TButton&>(*Control);
			if (Button.GetStyle() == TButtonStyle::SplitButton)
				DrawSplitButtonArrow(Button.GetHandle(), Dc, Area, State != PBS_DISABLED);
		}
		const auto Inset = LogicalToPixels(TLogicalSize{ 3, 3 }, Dpi);
		InflateRect(&Area, -Inset.Width, -Inset.Height);
		if (IsRectEmpty(&Area))
			return;
		if (Focus)
			DrawFocusRect(Dc, &Area);
		auto Source = Images;
		int Slot = Index;
		if (Action)
		{
			const auto List = Action.Get()->GetActionList();
			if (List && List.Get()->GetImages() && Action.Get()->GetImageIndex() >= 0)
			{
				Source = List.Get()->GetImages();
				Slot = Action.Get()->GetImageIndex();
			}
		}
		const TNativeImageView* Image = nullptr;
		if (Source && Slot >= 0)
		{
			const auto ImageVersion = TImageAccess::Revision(*Source.Get());
			if (!SourceImage || PaintedImages.Get() != Source.Get() || PaintedRevision != ImageVersion || SourceImage->GetDpi() != Dpi)
			{
				SourceImage = Source.Get()->AcquireNativeView(Dpi);
				PaintedImages = Source;
				PaintedRevision = ImageVersion;
			}
			Image = &*SourceImage;
		}
		else if (const auto Glyph = KindGlyph(Kind))
		{
			if (!StockImage || StockKind != Kind || StockImage->GetDpi() != Dpi)
			{
				StockImage = TImageAccess::PictureView(
					CommandAsset(*Glyph), Dpi, LogicalToPixels(TLogicalSize{ 16, 16 }, Dpi), true, std::make_shared<TImageProjectionBudget>());
				StockKind = Kind;
			}
			Image = &*StockImage;
			Slot = 0;
		}
		const TPixelSize Icon = Image ? Image->GetPixelSize() : TPixelSize{};
		const int Length = static_cast<int>(Text.size());
		const UINT Flags = (WordWrap ? DT_WORDBREAK : DT_SINGLELINE) | (HidePrefix ? DT_HIDEPREFIX : 0);
		RECT Measure{};
		if (WordWrap)
			Measure.right = Area.right - Area.left;
		if (Length)
			DrawTextW(Dc, Text.data(), Length, &Measure, Flags | DT_CALCRECT);
		auto Placement = MeasureButtonContent(Area, Layout, Dpi, Margin, Spacing, Icon, { Measure.right, Measure.bottom });
		if (Image)
		{
			if (State == PBS_DISABLED)
				DrawDisabledImage(Dc, Image->GetHandle(), Slot, Placement.Icon.X, Placement.Icon.Y);
			else if (!ImageList_Draw(Image->GetHandle(), Slot, Dc, Placement.Icon.X, Placement.Icon.Y, ILD_TRANSPARENT))
				NativeError("Draw button image");
		}
		if (!IsRectEmpty(&Placement.Label) && Length)
		{
			SetBkMode(Dc, TRANSPARENT);
			SetTextColor(Dc, ::Dcl::SystemColor(State == PBS_DISABLED ? COLOR_GRAYTEXT : COLOR_BTNTEXT));
			auto Label = Placement.Label;
			if (WordWrap)
			{
				// Wrapped text has no vertical centering flag; center the measured block.
				RECT Block = Label;
				DrawTextW(Dc, Text.data(), Length, &Block, Flags | DT_CALCRECT);
				Label.top += std::max(0L, ((Label.bottom - Label.top) - (Block.bottom - Block.top)) / 2);
			}
			DrawTextW(Dc, Text.data(), Length, &Label, Flags | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
		}
	}

	void TBitButtonAccess::Draw(TBitBtn& Button, const NMCUSTOMDRAW& Draw)
	{
		const auto UiState = SendMessageW(Draw.hdr.hwndFrom, WM_QUERYUISTATE, 0, 0);
		const bool Focus = (Draw.uItemState & CDIS_FOCUS) && !(UiState & UISF_HIDEFOCUS);
		int State = PBS_NORMAL;
		if (Draw.uItemState & CDIS_DISABLED)
			State = PBS_DISABLED;
		else if (Draw.uItemState & CDIS_SELECTED)
			State = PBS_PRESSED;
		else if (Draw.uItemState & CDIS_HOT)
			State = PBS_HOT;
		else if (const auto Type = GetWindowLongPtrW(Draw.hdr.hwndFrom, GWL_STYLE) & BS_TYPEMASK;
			Type == BS_DEFPUSHBUTTON || Type == BS_DEFSPLITBUTTON)
			State = PBS_DEFAULTED;
		const auto Action = Button.GetAction();
		const auto Caption =
			Action.GetIdentity() && !Action ? std::wstring_view(TWidgetAccess::State(Button)->InstalledButton.Caption) : Button.GetCaption();
		Button.Content_->Paint(Draw.hdc, Draw.rc, *Button.GetWindowDpi(), Action, Caption, State, false, Focus, (UiState & UISF_HIDEACCEL) != 0,
			Button.GetWordWrap(), Button.GetKind());
	}
} // namespace Detail
