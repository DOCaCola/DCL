TSpinButton::TSpinButton(TConstructionKey Key)
	: TCustomControl(Key)
	, OnUpClick_(*this)
	, OnDownClick_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 20, 25 });
}

void TSpinButton::Refresh()
{
	if (HandleAllocated())
		Invalidate();
}

void TSpinButton::ClickDirection(int Direction)
{
	if (IsApplicationReady())
		(Direction > 0 ? OnUpClick_ : OnDownClick_).Invoke();
}

int TSpinButton::DirectionAt(TPixelPoint P) const
{
	const auto Box = ModernBounds(*this);
	if (P.X < 0 || P.Y < 0 || P.X >= Box.right || P.Y >= Box.bottom)
		return 0;
	return P.Y < Box.bottom / 2 ? 1 : -1;
}

void TSpinButton::Repeat()
{
	StopModernTimer(*this, Timer_);
	if (!Pressed_)
		return;
	Timer_ = AnimationTimers(*this).Start({ TComponentRef<TComponent>(*this),
											  [](TComponent& C, Detail::TNativeSession&)
											  {
												  auto& B = static_cast<TSpinButton&>(C);
												  if (B.Armed_)
													  B.ClickDirection(B.Pressed_);
											  } },
		100);
	if (Armed_)
		ClickDirection(Pressed_);
}

void TSpinButton::CancelInteraction()
{
	StopModernTimer(*this, Timer_);
	Pressed_ = 0;
	Armed_ = false;
	if (HandleAllocated() && GetCapture() == GetHandle())
		ReleaseCapture();
	Refresh();
}

void TSpinButton::ReleaseInteraction()
{
	StopModernTimer(*this, Timer_);
	Pressed_ = 0;
	Armed_ = false;
}

bool TSpinButton::Input(const TCustomInput& V)
{
	if (!IsApplicationReady())
		return false;
	if (V.Kind == TCustomInputKind::KeyDown && (V.Key == VK_UP || V.Key == VK_DOWN || V.Key == VK_SPACE))
	{
		if (V.Key != VK_SPACE)
			FocusedDirection_ = V.Key == VK_UP ? 1 : -1;
		ClickDirection(FocusedDirection_);
		return true;
	}
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		CancelInteraction();
		const TComponentRef<TSpinButton> Self(*this);
		if (auto* Target = FocusControl_.Get();
			Target && Target->HandleAllocated() && IsWindowVisible(Target->GetHandle()) && IsWindowEnabled(Target->GetHandle()))
			::SetFocus(Target->GetHandle());
		if (!Self)
			return true;
		Pressed_ = DirectionAt(V.ClientPosition);
		if (!Pressed_)
			return false;
		FocusedDirection_ = Pressed_;
		Armed_ = true;
		Detail::CaptureGesture(GetHandle());
		Refresh();
		Timer_ = AnimationTimers(*this).Start({ TComponentRef<TComponent>(*this),
												  [](TComponent& O, Detail::TNativeSession&)
												  {
													  static_cast<TSpinButton&>(O).Repeat();
												  } },
			400);
		return true;
	}
	if (V.Kind == TCustomInputKind::PointerMove && Pressed_)
	{
		const bool Over = DirectionAt(V.ClientPosition) == Pressed_;
		if (Armed_ != Over)
		{
			Armed_ = Over;
			Refresh();
		}
		return true;
	}
	if (V.Kind == TCustomInputKind::PointerUp && V.Button == TPointerButton::Left && Pressed_)
	{
		const int Click = DirectionAt(V.ClientPosition) == Pressed_ ? Pressed_ : 0;
		CancelInteraction();
		if (Click)
			ClickDirection(Click);
		return true;
	}
	return false;
}

void TSpinButton::Paint(HDC Dc, const RECT&)
{
	const RECT Bounds = ModernBounds(*this);
	const std::unique_ptr<std::remove_pointer_t<HTHEME>, decltype(&CloseThemeData)> Theme(
		::Dcl::Detail::OpenColorTheme(GetHandle(), L"SPIN"), CloseThemeData);
	for (int Direction : { 1, -1 })
	{
		RECT Box = Bounds;
		if (Direction > 0)
			Box.bottom = Bounds.bottom / 2;
		else
			Box.top = Bounds.bottom / 2;
		const auto& Glyph = Direction > 0 ? UpGlyph_ : DownGlyph_;
		const int State = !GetEnabled() ? UPS_DISABLED : Armed_ && Pressed_ == Direction ? UPS_PRESSED : UPS_NORMAL;
		if (!Glyph.GetCount() && Theme)
			DrawThemeBackground(Theme.get(), Dc, Direction > 0 ? SPNP_UP : SPNP_DOWN, State, &Box, nullptr);
		else if (!Glyph.GetCount())
			DrawFrameControl(Dc, &Box, DFC_SCROLL,
				(Direction > 0 ? DFCS_SCROLLUP : DFCS_SCROLLDOWN) | (GetEnabled() ? 0 : DFCS_INACTIVE) |
					(Armed_ && Pressed_ == Direction ? DFCS_PUSHED : 0));
		else
		{
			DrawFrameControl(Dc, &Box, DFC_BUTTON, DFCS_BUTTONPUSH | (Armed_ && Pressed_ == Direction ? DFCS_PUSHED : 0));
			int Side = std::min(Box.right - Box.left, Box.bottom - Box.top) - 2;
			if (Side <= 0)
				continue;
			const int Index = Direction > 0 ? 0 : 1;
			auto& View = Views_[Index];
			const TPixelSize Size{ Side, Side };
			if (!View || View->GetPixelSize() != Size || View->GetDpi() != *GetWindowDpi() || Glyph != Pictures_[Index])
			{
				View = Detail::TImageAccess::PictureView(
					Glyph.GetAsset(0), *GetWindowDpi(), { Side, Side }, true, std::make_shared<Detail::TImageProjectionBudget>());
				Pictures_[Index] = Glyph;
			}
			ImageList_Draw(View->GetHandle(), 0, Dc, (Box.left + Box.right - Side) / 2, (Box.top + Box.bottom - Side) / 2, ILD_TRANSPARENT);
		}
	}
}
