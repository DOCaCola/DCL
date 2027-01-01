#ifdef DCL_RUNTIME_INSTRUMENTED
UINT_PTR Detail::TWidgetTestAccess::AnimationTimer(TWinControl& Control)
{
	const auto& Timers = ExistingSession(Control.GetContext())->Timers;
	UINT_PTR Id = 0;
	if (Timers)
	{
		for (const auto& [Key, Registration] : Timers->Registrations)
		{
			if (Registration.Client.Owner.Get() == &Control)
			{
				if (Id)
					throw std::logic_error("Multiple animation timers registered.");
				Id = Key;
			}
		}
	}
	return Id;
}
#endif

namespace
{
	Detail::TTimerService& AnimationTimers(TWinControl& Control)
	{
		const auto Session = ExistingSession(Control.GetContext());
		if (!Session->Timers)
			Session->Timers = std::make_unique<Detail::TTimerService>(*Session);
		return *Session->Timers;
	}

	void StopModernTimer(TWinControl& Control, UINT_PTR& Id)
	{
		if (Id)
			ExistingSession(Control.GetContext())->Timers->Stop(std::exchange(Id, 0));
	}

	RECT ModernBounds(const TWinControl& C)
	{
		RECT R{};
		GetClientRect(C.GetHandle(), &R);
		return R;
	}

	class TSwitchPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TSwitchPeer(TToggleSwitch& C)
			: TWinControlAccessiblePeer(C, TAccessibleRole::CheckBox, true, true)
		{
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
			if (GetControl(Id).GetMode() == TCreationMode::Runtime)
			{
				Patterns.Add(TAccessiblePattern::Toggle);
			}
			return Patterns;
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
		{
			auto& C = static_cast<TToggleSwitch&>(GetControl(Id));
			auto S = TWinControlAccessiblePeer::ReadState(Id);
			S.Toggle = C.GetState() == TToggleSwitchState::On ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
			S.ReadOnly = C.GetReadOnly();
			if (S.Name.empty())
				S.Name = C.GetStateCaptions().GetItem(static_cast<unsigned>(C.GetState()));
			return S;
		}

		void Execute(const TAccessibleRequest& R) override
		{
			if (R.Operation != TAccessibleOperation::Toggle)
			{
				TWinControlAccessiblePeer::Execute(R);
				return;
			}
			auto& C = static_cast<TToggleSwitch&>(GetControl(R.Part));
			if (!std::holds_alternative<std::monostate>(R.Argument))
				throw std::invalid_argument("Toggle requires no argument.");
			if (C.GetMode() != TCreationMode::Runtime || !C.IsApplicationReady() || !C.HandleAllocated() || C.GetReadOnly() || !Read(R.Part).Enabled)
				throw std::logic_error("Switch cannot accept input.");
			C.Toggle();
		}
	};

	// An activity indicator reads as an indeterminate progress bar.
	class TActivityPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TActivityPeer(TActivityIndicator& C)
			: TWinControlAccessiblePeer(C, TAccessibleRole::ProgressBar, false, false)
		{
		}
	};

	// Frames in one cycle of each indicator type, and the frame Design mode shows
	// so the style is recognizable without animation.
	constexpr std::array<unsigned, 3> IndicatorFrameCount{ 75, 8, 16 };
	constexpr std::array<unsigned, 3> IndicatorDesignFrame{ 20, 0, 5 };
	constexpr std::array<int, 4> IndicatorPixels96{ 24, 32, 48, 64 };

	// Opacity of the ink at a point of an indicator frame of Size pixels, with the
	// shape edges antialiased over one pixel.
	//
	// Momentum dots: five dots start at the bottom three frames apart and each runs
	// two laps of 31 frames, fast through the bottom and slow over the top.
	// Rotating sector: one of eight ring segments is dark and steps on each frame.
	// Sector ring: the segments light up one per frame until the ring is full, then
	// dim again one per frame.
	class TIndicatorFrame
	{
	public:
		TIndicatorFrame(TActivityIndicatorType Type, unsigned Frame, int Size)
			: Type_(Type)
			, Half_(Size / 2.0)
			, DotRadius_(Size * 3.5 / 64)
			, Inner_(Size * 0.31)
		{
			if (Type == TActivityIndicatorType::MomentumDots)
			{
				const double Orbit = Half_ - DotRadius_;
				for (int Dot = 0; Dot < 5; ++Dot)
				{
					const int Local = static_cast<int>(Frame) - Dot * 3;
					if (Local < 0 || Local > 62)
						continue;
					const double V = 2.0 * (Local % 31) / 31.0 - 1.0;
					const double Angle = Pi * (0.2 * V + 0.8 * std::pow(V, 5));
					Dots_[DotCount_++] = { Half_ + Orbit * std::sin(Angle), Half_ - Orbit * std::cos(Angle) };
				}
				return;
			}
			for (unsigned Segment = 0; Segment < 8; ++Segment)
			{
				if (Type == TActivityIndicatorType::RotatingSector)
					Segments_[Segment] = Segment == Frame ? 0.85 : 0.24;
				else
				{
					const bool Lit = Frame < 8 ? Segment <= Frame : Segment > Frame - 8;
					Segments_[Segment] = Lit ? 1.0 : 0.25;
				}
			}
		}

		double Ink(double X, double Y) const
		{
			if (Type_ == TActivityIndicatorType::MomentumDots)
			{
				double Coverage = 0;
				for (int Dot = 0; Dot < DotCount_; ++Dot)
					Coverage = std::max(Coverage, DotRadius_ + 0.5 - std::hypot(X - Dots_[Dot].X, Y - Dots_[Dot].Y));
				return std::clamp(Coverage, 0.0, 1.0);
			}
			const double Dx = X - Half_, Dy = Y - Half_;
			const double Radius = std::hypot(Dx, Dy);
			const double Step = 2 * Pi / 8, HalfGap = 2 * Pi * 4.5 / 360;
			double Angle = std::atan2(Dx, -Dy);
			if (Angle < 0)
				Angle += 2 * Pi;
			const auto Segment = std::min(7u, static_cast<unsigned>(Angle / Step));
			const double Offset = Angle - Segment * Step;
			const double Across = std::max(HalfGap - Offset, Offset - (Step - HalfGap)) * Radius;
			const double Distance = std::max({ Inner_ - Radius, Radius - Half_, Across });
			return std::clamp(0.5 - Distance, 0.0, 1.0) * Segments_[Segment];
		}

	private:
		static constexpr double Pi = 3.141592653589793;

		struct TPoint
		{
			double X, Y;
		};

		TActivityIndicatorType Type_;
		double Half_, DotRadius_, Inner_;
		std::array<TPoint, 5> Dots_{};
		int DotCount_ = 0;
		std::array<double, 8> Segments_{};
	};

} // namespace

TActivityIndicator::~TActivityIndicator() noexcept
{
	StopModernTimer(*this, Timer_);
}

std::unique_ptr<TAccessiblePeer> TActivityIndicator::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<TActivityPeer>(*this);
}

void TActivityIndicator::ReleaseHiddenPaintResources() noexcept
{
	StopModernTimer(*this, Timer_);
	Frame_ = 0;
}

void TActivityIndicator::ReleaseInteraction()
{
	ReleaseHiddenPaintResources();
}

void TActivityIndicator::Refresh()
{
	ReleaseHiddenPaintResources();
	EnsureAnimation();
	Invalidate();
}

void TActivityIndicator::EnsureAnimation()
{
	if (!Timer_ && Animate_ && HandleAllocated() && GetMode() == TCreationMode::Runtime && IsWindowVisible(GetHandle()))
	{
		Timer_ = AnimationTimers(*this).Start({ TComponentRef<TComponent>(*this),
												  [](TComponent& O, Detail::TNativeSession&)
												  {
													  auto& C = static_cast<TActivityIndicator&>(O);
													  if (C.HandleAllocated() && C.IsApplicationReady())
													  {
														  ++C.Frame_;
														  C.Invalidate();
													  }
												  } },
			FrameDelay_);
	}
}

void TActivityIndicator::Paint(HDC Dc, const RECT&)
{
	EnsureAnimation();
	const bool Runtime = GetMode() == TCreationMode::Runtime;
	if (!Animate_ && Runtime)
		return;
	const auto R = ModernBounds(*this);
	const auto Type = static_cast<unsigned>(IndicatorType_);
	const int Size =
		std::min<int>({ R.right, R.bottom, MulDiv(IndicatorPixels96[static_cast<unsigned>(IndicatorSize_)], GetDpiForWindow(GetHandle()), 96) });
	if (Size <= 0)
		return;
	const TIndicatorFrame Frame(IndicatorType_, Runtime ? Frame_ % IndicatorFrameCount[Type] : IndicatorDesignFrame[Type], Size);
	const int Left = (R.right - Size) / 2, Top = (R.bottom - Size) / 2;
	const COLORREF Ink = IndicatorColor_ == TActivityIndicatorColor::White ? RGB(255, 255, 255) : RGB(0, 0, 0);
	Detail::DrawGlyphPixels(Dc, { Left, Top, Left + Size, Top + Size },
		[&](double X, double Y)
		{
			return Detail::GlyphInk(Ink, static_cast<unsigned>(std::lround(255 * Frame.Ink(X - Left, Y - Top))));
		});
}

void TToggleSwitch::Refresh()
{
	Invalidate();
	Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
}

std::unique_ptr<TAccessiblePeer> TToggleSwitch::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<TSwitchPeer>(*this);
}

void TToggleSwitch::Toggle()
{
	if (!ReadOnly_)
		SetState(State_ == TToggleSwitchState::Off ? TToggleSwitchState::On : TToggleSwitchState::Off);
}

bool TToggleSwitch::Input(const TCustomInput& V)
{
	if (V.Kind == TCustomInputKind::Cancel)
	{
		Pressed_ = false;
		return false;
	}
	if (ReadOnly_)
		return false;
	if (V.Kind == TCustomInputKind::KeyUp && V.Key == VK_SPACE)
	{
		Toggle();
		return true;
	}
	if (V.Button != TPointerButton::Left)
		return false;
	if (V.Kind == TCustomInputKind::PointerDown)
	{
		const TComponentRef<TToggleSwitch> Self(*this);
		SetFocus(GetHandle());
		if (!Self)
			return true;
		Pressed_ = true;
		Detail::CaptureGesture(GetHandle());
		return true;
	}
	if (V.Kind != TCustomInputKind::PointerUp || !std::exchange(Pressed_, false))
		return false;
	const auto R = ModernBounds(*this);
	if (GetCapture() == GetHandle())
		ReleaseCapture();
	if (PtInRect(&R, { V.ClientPosition.X, V.ClientPosition.Y }))
		Toggle();
	return true;
}

void TToggleSwitch::Paint(HDC Dc, const RECT&)
{
	auto R = ModernBounds(*this);
	const auto Dpi = GetDpiForWindow(GetHandle());
	const int W = std::min<int>(R.right, MulDiv(SwitchWidth_, Dpi, 96)), H = std::min<int>(R.bottom, MulDiv(SwitchHeight_, Dpi, 96));
	const int X = Alignment_ == TSwitchAlignment::Right ? 0 : R.right - W, Y = (R.bottom - H) / 2;
	const int Thumb = std::max(1, std::min({ W - 4, H - 4, MulDiv(ThumbWidth_, Dpi, 96) }));
	const bool On = State_ == TToggleSwitchState::On;
	const auto Save = SaveDC(Dc);
	const auto Env = Detail::ReadNativeColorEnvironment();
	const auto Color = [&](const TColorValue& V)
	{
		return std::holds_alternative<TParentColor>(V) ? ::GetTextColor(Dc) : Detail::ProjectNativeColor(V, TSystemColor::ControlText, Env).Color;
	};
	const auto Face = ::Dcl::SystemColor(On ? COLOR_HIGHLIGHT : COLOR_WINDOW);
	Detail::DrawRoundedGlyph(Dc, { X, Y, X + W, Y + H }, H / 2.0, Face, Color(GetEnabled() ? FrameColor_ : DisabledColor_), 1);
	const int Left = On ? X + W - Thumb - 2 : X + 2, Top = Y + (H - Thumb) / 2;
	const auto Ink = Color(GetEnabled() ? ThumbColor_ : DisabledColor_);
	if (W >= Thumb + 4 && H >= Thumb)
		Detail::DrawRoundedGlyph(Dc, { Left, Top, Left + Thumb, Top + Thumb }, Thumb / 2.0, Ink, Ink, 0);
	if (ShowStateCaption_)
	{
		if (Alignment_ == TSwitchAlignment::Right)
			R.left = X + W + MulDiv(4, Dpi, 96);
		else
			R.right = X - MulDiv(4, Dpi, 96);
		const auto Label = StateCaptions_.GetItem(On ? 1 : 0);
		DrawTextW(Dc, Label.data(), static_cast<int>(Label.size()), &R, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
	}
	RestoreDC(Dc, Save);
}

void TSearchBox::InvokeSearch()
{
	CheckMutable();
	if (GetMode() == TCreationMode::Runtime && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				OnInvokeSearch_.Invoke();
			});
}

void TSearchBox::Refresh()
{
	RefreshParts();
	Detail::TEditAccess::UpdateSearchButton(*this);
}

std::wstring_view TSearchBox::GetText() const
{
	return GetCaption();
}

void TSearchBox::SetText(std::wstring_view V)
{
	AssignText(V);
}

TSplitView::~TSplitView() noexcept
{
	StopModernTimer(*this, Timer_);
}

int TSplitView::TargetExtent() const noexcept
{
	return Opened_ ? OpenedWidth_ : CloseStyle_ == TSplitViewCloseStyle::Compact ? CompactWidth_ : 0;
}

void TSplitView::FinishAnimation()
{
	if (Timer_)
	{
		StopModernTimer(*this, Timer_);
		Extent_ = TargetExtent();
	}
}

void TSplitView::NativeHandleReleasing()
{
	FinishAnimation();
	TPanel::NativeHandleReleasing();
}

void TSplitView::NativeHandleDestroyed()
{
	FinishAnimation();
	TPanel::NativeHandleDestroyed();
}

void TSplitView::Open()
{
	SetOpened(true);
}

void TSplitView::Close()
{
	SetOpened(false);
}

void TSplitView::Relayout()
{
	Detail::TLayoutAccess::ChangePublished(*this);
}

void TSplitView::Refresh()
{
	const auto Side = Placement_ == TSplitViewPlacement::Left ? TAlign::Left : TAlign::Right;
	if (GetAlign() != Side)
		SetAlign(Side);
	const bool Transition = Opened_ != ProjectedOpened_;
	const bool Notify = IsApplicationReady() && GetMode() == TCreationMode::Runtime;
	const bool Target = Opened_;
	const TComponentRef<TSplitView> Self(*this);
	const bool WasAnimating = Timer_ != 0;
	StopModernTimer(*this, Timer_);
	if (HandleAllocated() && GetParent())
		GetParent()->SynchronizeZOrder();
	if (Transition)
	{
		ProjectedOpened_ = Target;
		if (Notify && UseAnimation_ && AnimationDelay_)
			Detail::ApplicationCallback(
				[&]
				{
					(Target ? OnOpening_ : OnClosing_).Invoke();
				});
		if (!Self || Opened_ != Target)
			return;
	}
	const int End = TargetExtent();
	if ((Transition || WasAnimating) && Notify && UseAnimation_ && AnimationDelay_ && HandleAllocated() && Extent_ != End)
	{
		Timer_ = AnimationTimers(*this).Start({ TComponentRef<TComponent>(*this),
												  [](TComponent& O, Detail::TNativeSession&)
												  {
													  static_cast<TSplitView&>(O).Step();
												  } },
			AnimationDelay_);
		return;
	}
	Extent_ = End;
	Relayout();
	if ((Transition || WasAnimating) && Notify && Self && Opened_ == Target)
		Detail::ApplicationCallback(
			[&]
			{
				(Target ? OnOpened_ : OnClosed_).Invoke();
			});
}

void TSplitView::Step()
{
	const int End = TargetExtent();
	Extent_ += std::clamp(End - Extent_, -AnimationStep_, AnimationStep_);
	const bool Done = Extent_ == End;
	if (Done)
		StopModernTimer(*this, Timer_);
	const TComponentRef<TSplitView> Self(*this);
	const bool Target = Opened_;
	Relayout();
	if (Self && Done && Target == Opened_ && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				(Target ? OnOpened_ : OnClosed_).Invoke();
			});
}
