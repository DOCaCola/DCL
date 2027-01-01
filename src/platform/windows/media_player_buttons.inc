namespace Detail
{
	RECT MediaButtonRect(RECT Client, unsigned Visible, int Index)
	{
		const auto Count = std::popcount(Visible);
		const auto Before = std::popcount(Visible & ((1U << Index) - 1));
		return { MulDiv(Client.right, Before, Count), 0, MulDiv(Client.right, Before + 1, Count), Client.bottom };
	}

	void MediaGlyph(HDC Dc, const RECT& R, TMediaButton B, COLORREF Color)
	{
		const int Radius = std::min(R.right - R.left, R.bottom - R.top) / 4;
		if (Radius < 2)
			return;
		const int X = (R.left + R.right) / 2, Y = (R.top + R.bottom) / 2;
		SetDCBrushColor(Dc, Color);
		const auto Bar = [&](int L, int T, int Right, int Bottom)
		{
			RECT Part{ L, T, Right, Bottom };
			FillRect(Dc, &Part, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		};
		const auto Arrow = [&](int Direction, int Offset)
		{
			const POINT Triangle[]{ { X + Offset - Direction * Radius / 2, Y - Radius }, { X + Offset + Direction * Radius, Y },
				{ X + Offset - Direction * Radius / 2, Y + Radius } };
			Polygon(Dc, Triangle, 3);
		};
		switch (B)
		{
			case TMediaButton::Play:
				Arrow(1, 0);
				break;
			case TMediaButton::Stop:
				Bar(X - Radius, Y - Radius, X + Radius, Y + Radius);
				break;
			case TMediaButton::Pause:
				Bar(X - Radius, Y - Radius, X - Radius / 3, Y + Radius);
				Bar(X + Radius / 3, Y - Radius, X + Radius, Y + Radius);
				break;
			case TMediaButton::Next:
			case TMediaButton::Prev:
			case TMediaButton::Step:
			case TMediaButton::Back:
			{
				const int D = (B == TMediaButton::Prev || B == TMediaButton::Back) ? -1 : 1;
				Arrow(D, -D * Radius / 2);
				if (B == TMediaButton::Next || B == TMediaButton::Prev)
					Arrow(D, D * Radius / 2);
				else
					Bar(X + D * Radius - 1, Y - Radius, X + D * Radius + 1, Y + Radius);
				break;
			}
			case TMediaButton::Record:
				DrawRoundedGlyph(Dc, { X - Radius, Y - Radius, X + Radius + 1, Y + Radius + 1 }, Radius + 0.5, Color, Color, 0);
				break;
			case TMediaButton::Eject:
			{
				const POINT Triangle[]{ { X - Radius, Y + Radius / 3 }, { X, Y - Radius }, { X + Radius, Y + Radius / 3 } };
				Polygon(Dc, Triangle, 3);
				Bar(X - Radius, Y + Radius / 2, X + Radius, Y + Radius);
				break;
			}
		}
	}
} // namespace Detail

bool TMediaPlayer::ButtonEnabled(int I) const
{
	if (!GetEnabled() || !(Settings_.EnabledButtons & (1U << I)))
		return false;
	if (GetMode() == TCreationMode::Design || !Settings_.AutoEnable)
		return true;
	if (ButtonMode_ == TMediaMode::NotReady)
		return false;
	const bool Running = ButtonMode_ == TMediaMode::Playing || ButtonMode_ == TMediaMode::Recording;
	switch (static_cast<TMediaButton>(I))
	{
		case TMediaButton::Play:
			return !Running && Capabilities_.CanPlay;
		case TMediaButton::Record:
			return !Running && Capabilities_.CanRecord;
		case TMediaButton::Stop:
		case TMediaButton::Pause:
			return Running || ButtonMode_ == TMediaMode::Paused;
		case TMediaButton::Step:
		case TMediaButton::Back:
			return Capabilities_.CanStep;
		case TMediaButton::Eject:
			return Capabilities_.CanEject;
		case TMediaButton::Next:
		case TMediaButton::Prev:
			return true;
	}
	return false;
}

void TMediaPlayer::Paint(HDC Dc, const RECT&)
{
	RECT Client{};
	GetClientRect(GetHandle(), &Client);
	FillRect(Dc, &Client, ::Dcl::SystemColorBrush(COLOR_BTNFACE));
	Detail::TCanvasDcScope Saved(Dc);
	SelectObject(Dc, GetStockObject(DC_BRUSH));
	SelectObject(Dc, GetStockObject(NULL_PEN));
	auto Theme = ExistingSession(GetContext())->Themes.Prepare(*GetWindowDpi(), L"BUTTON");
	for (int I = 0; I < 9; ++I)
	{
		if (!(Settings_.VisibleButtons & (1U << I)))
			continue;
		auto R = Detail::MediaButtonRect(Client, Settings_.VisibleButtons, I);
		const bool CanPress = ButtonEnabled(I);
		const bool Down = Pressed_ == I;
		if (Theme)
			DrawThemeBackground(Theme->GetHandle(), Dc, BP_PUSHBUTTON, !CanPress ? PBS_DISABLED : Down ? PBS_PRESSED : PBS_NORMAL, &R, nullptr);
		else
			DrawFrameControl(Dc, &R, DFC_BUTTON, DFCS_BUTTONPUSH | (Down ? DFCS_PUSHED : 0));
		auto Color = ::Dcl::SystemColor(CanPress ? COLOR_BTNTEXT : COLOR_GRAYTEXT);
		if (CanPress && (Settings_.ColoredButtons & (1U << I)))
		{
			const COLORREF Palette[]{ RGB(15, 121, 68), RGB(34, 83, 145), RGB(78, 82, 88), RGB(34, 83, 145), RGB(34, 83, 145), RGB(34, 83, 145),
				RGB(34, 83, 145), RGB(181, 36, 45), RGB(78, 82, 88) };
			Color = Palette[I];
		}
		Detail::MediaGlyph(Dc, R, static_cast<TMediaButton>(I), Color);
		if (Focused_ == I && GetFocus() == GetHandle())
		{
			InflateRect(&R, -3, -3);
			DrawFocusRect(Dc, &R);
		}
	}
}

int TMediaPlayer::HitButton(TPixelPoint P) const
{
	RECT Client{};
	GetClientRect(GetHandle(), &Client);
	for (int I = 0; I < 9; ++I)
		if (Settings_.VisibleButtons & (1U << I))
		{
			const auto R = Detail::MediaButtonRect(Client, Settings_.VisibleButtons, I);
			if (PtInRect(&R, { P.X, P.Y }))
				return I;
		}
	return -1;
}

void TMediaPlayer::Activate(int I)
{
	if (I < 0)
		return;
	RefreshButtonMode();
	if (!ButtonEnabled(I))
		return;
	const auto B = static_cast<TMediaButton>(I);
	const TComponentRef<TMediaPlayer> Self(*this);
	bool DoDefault = true;
	Detail::ApplicationCallback(
		[&]
		{
			OnClick_.Invoke(B, DoDefault);
		});
	if (!Self || !DoDefault)
		return;
	using TCommand = void (TMediaPlayer::*)();
	constexpr TCommand Commands[]{ &TMediaPlayer::Play, &TMediaPlayer::Pause, &TMediaPlayer::Stop, &TMediaPlayer::Next, &TMediaPlayer::Previous,
		&TMediaPlayer::Step, &TMediaPlayer::Back, &TMediaPlayer::StartRecording, &TMediaPlayer::Eject };
	(this->*Commands[I])();
	if (Self)
		Detail::ApplicationCallback(
			[&]
			{
				OnPostClick_.Invoke(B);
			});
}

UINT TMediaPlayer::GetDialogCode() const
{
	return DLGC_WANTARROWS;
}

void TMediaPlayer::CancelInteraction()
{
	if (std::exchange(Pressed_, -1) >= 0)
		Invalidate();
}

bool TMediaPlayer::Input(const TCustomInput& V)
{
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		auto I = HitButton(V.ClientPosition);
		RefreshButtonMode();
		if (I >= 0 && ButtonEnabled(I))
		{
			Focused_ = Pressed_ = I;
			Detail::CaptureGesture(GetHandle());
			Invalidate();
		}
		return true;
	}
	if (V.Kind == TCustomInputKind::PointerUp && V.Button == TPointerButton::Left)
	{
		const auto I = std::exchange(Pressed_, -1);
		if (GetCapture() == GetHandle())
			ReleaseCapture();
		Invalidate();
		if (I == HitButton(V.ClientPosition))
			Activate(I);
		return true;
	}
	if (V.Kind == TCustomInputKind::KeyDown)
	{
		if (V.Key == VK_SPACE || V.Key == VK_RETURN)
		{
			if (Settings_.VisibleButtons & (1U << Focused_))
				Activate(Focused_);
			return true;
		}
		if (V.Key == VK_LEFT || V.Key == VK_RIGHT)
		{
			RefreshButtonMode();
			for (int N = 1; N <= 9; ++N)
			{
				const int I = (Focused_ + (V.Key == VK_LEFT ? -N : N) + 9) % 9;
				if ((Settings_.VisibleButtons & (1U << I)) && ButtonEnabled(I))
				{
					Focused_ = I;
					Invalidate();
					break;
				}
			}
			return true;
		}
	}
	return TCustomControl::Input(V);
}

// The visible buttons in one row, named after their commands.
struct Detail::TMediaAccess::TButtonParts
{
	static constexpr TAccessibleRole Role = TAccessibleRole::ToolBar;
	static constexpr bool Focusable = true;

	static int Rows(const TMediaPlayer&)
	{
		return 1;
	}

	static int Columns(const TMediaPlayer& M)
	{
		return std::popcount(M.Settings_.VisibleButtons);
	}

	static std::uint64_t Revision(const TMediaPlayer& M)
	{
		return M.Settings_.VisibleButtons;
	}

	// The button shown in a column.
	static int Button(const TMediaPlayer& M, int Col)
	{
		int Seen = 0;
		for (int I = 0; I < 9; ++I)
		{
			if (!(M.Settings_.VisibleButtons & (1U << I)))
				continue;
			if (Seen == Col)
				return I;
			++Seen;
		}
		throw std::out_of_range("Media button unavailable.");
	}

	static RECT Bounds(const TMediaPlayer& M, int, int Col)
	{
		RECT Client{};
		GetClientRect(M.GetHandle(), &Client);
		return MediaButtonRect(Client, M.Settings_.VisibleButtons, Button(M, Col));
	}

	static std::optional<TGridCoord> Hit(const TMediaPlayer& M, TPixelPoint Point)
	{
		return HitGridPart<TButtonParts>(M, Point);
	}

	static void AddPatterns(const TMediaPlayer& C, bool Part, TAccessiblePatternSet& Patterns)
	{
		if (Part && C.GetMode() == TCreationMode::Runtime)
			Patterns.Add(TAccessiblePattern::Invoke);
	}

	static void ReadRoot(const TMediaPlayer&, TAccessibleSnapshot&)
	{
	}

	static void ReadPart(const TMediaPlayer& M, int, int Col, TAccessibleSnapshot& S)
	{
		constexpr std::array<const wchar_t*, 9> Names{ L"Play", L"Pause", L"Stop", L"Next", L"Previous", L"Step", L"Back", L"Record", L"Eject" };
		const int I = Button(M, Col);
		S.Role = TAccessibleRole::Button;
		S.Name = Names[I];
		S.Enabled = S.Enabled && M.ButtonEnabled(I);
	}

	static void Execute(TMediaPlayer& M, int, int Col, TAccessibleOperation Operation)
	{
		if (Operation != TAccessibleOperation::Invoke)
			throw std::logic_error("A media button supports only invoke.");
		M.Activate(Button(M, Col));
	}
};

std::unique_ptr<TAccessiblePeer> TMediaPlayer::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TGridPartPeer<TMediaPlayer, Detail::TMediaAccess::TButtonParts>>(*this);
}
