void TControl::DispatchInputClick(const Detail::TControlInputFrame&)
{
	Detail::ApplicationCallback(
		[&]
		{
			Input_->Click.Invoke();
		});
}

void TSpeedButton::DispatchInputClick(const Detail::TControlInputFrame&)
{
	Detail::ActivateSpeedButton(*this);
}

void TShape::DispatchInputClick(const Detail::TControlInputFrame& Input)
{
	TControl::DispatchInputClick(Input);
	if (Input.Current() && GetOnShapeClick().GetReceiver() && PtInShape(Input.Point) && Input.Current())
		Detail::ApplicationCallback(
			[&]
			{
				GetOnShapeClick().Invoke();
			});
}

namespace Detail
{
	namespace
	{
		// Native controls can take capture again on the same window. The declaration
		// belongs to this capture only, including for composite controls' child windows.
		LRESULT CALLBACK GestureMarker(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR)
		{
			if (Message == WM_CAPTURECHANGED || Message == WM_NCDESTROY)
				RemoveWindowSubclass(Window, GestureMarker, Id);
			return DefSubclassProc(Window, Message, W, L);
		}

		void TrackGestureCapture(HWND Window)
		{
			if (GetCapture() == Window && !SetWindowSubclass(Window, GestureMarker, 0, 0))
			{
				ReleaseCapture();
				throw std::runtime_error("Cannot register pointer capture.");
			}
		}

		bool GestureCaptured()
		{
			const auto Window = GetCapture();
			DWORD_PTR Data{};
			return Window && GetWindowSubclass(Window, GestureMarker, 0, &Data);
		}

		bool DragModifier(TNativeSession&, UINT Message, WPARAM Key);

		bool ConsumeGestureEscape(UINT Message, WPARAM Key, bool Repeat)
		{
			if (Key != VK_ESCAPE)
				return false;
			// Capture ends synchronously on the down stroke. Its repeats, translated
			// character and release still belong to that stroke, even if focus moves.
			thread_local bool Consumed = false;
			switch (Message)
			{
				case WM_KEYDOWN:
				case WM_SYSKEYDOWN:
					if (Consumed && Repeat)
						return true;
					Consumed = GestureCaptured();
					if (!Consumed)
						return false;
					ReleaseCapture();
					return true;
				case WM_CHAR:
				case WM_SYSCHAR:
					return Consumed;
				case WM_KEYUP:
				case WM_SYSKEYUP:
					return std::exchange(Consumed, false);
				default:
					return false;
			}
		}

		TPixelPoint MouseScreen(HWND Window, LPARAM L)
		{
			POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			ClientToScreen(Window, &P);
			return { P.x, P.y };
		}

		class TPointerMessagePosition
		{
		public:
			TPointerMessagePosition(TNativeSession& Session, HWND Window, UINT Message, LPARAM Position)
				: Session_(Session)
				, Previous_(Session.MouseScreenPosition)
			{
				if (Message >= WM_MOUSEFIRST && Message <= WM_MOUSELAST && Message != WM_MOUSEWHEEL && Message != WM_MOUSEHWHEEL)
					Session.MouseScreenPosition = MouseScreen(Window, Position);
			}

			~TPointerMessagePosition()
			{
				Session_.MouseScreenPosition = Previous_;
			}

		private:
			TNativeSession& Session_;
			std::optional<TPixelPoint> Previous_;
		};

		bool MouseDownMessage(UINT M) noexcept
		{
			return M == WM_LBUTTONDOWN || M == WM_RBUTTONDOWN || M == WM_MBUTTONDOWN || M == WM_XBUTTONDOWN;
		}

		bool MouseUpMessage(UINT M) noexcept
		{
			return M == WM_LBUTTONUP || M == WM_RBUTTONUP || M == WM_MBUTTONUP || M == WM_XBUTTONUP;
		}

		bool MouseDoubleMessage(UINT M) noexcept
		{
			return M == WM_LBUTTONDBLCLK || M == WM_RBUTTONDBLCLK || M == WM_MBUTTONDBLCLK || M == WM_XBUTTONDBLCLK;
		}

		UINT OrdinaryMouseDown(UINT M) noexcept
		{
			switch (M)
			{
				case WM_LBUTTONDBLCLK:
					return WM_LBUTTONDOWN;
				case WM_RBUTTONDBLCLK:
					return WM_RBUTTONDOWN;
				case WM_MBUTTONDBLCLK:
					return WM_MBUTTONDOWN;
				case WM_XBUTTONDBLCLK:
					return WM_XBUTTONDOWN;
				default:
					return M;
			}
		}

		std::optional<TMouseButton> MouseButton(UINT M, WPARAM W) noexcept
		{
			switch (M)
			{
				case WM_LBUTTONDOWN:
				case WM_LBUTTONUP:
				case WM_LBUTTONDBLCLK:
					return TMouseButton::Left;
				case WM_RBUTTONDOWN:
				case WM_RBUTTONUP:
				case WM_RBUTTONDBLCLK:
					return TMouseButton::Right;
				case WM_MBUTTONDOWN:
				case WM_MBUTTONUP:
				case WM_MBUTTONDBLCLK:
					return TMouseButton::Middle;
				case WM_XBUTTONDOWN:
				case WM_XBUTTONUP:
				case WM_XBUTTONDBLCLK:
					switch (GET_XBUTTON_WPARAM(W))
					{
						case XBUTTON1:
							return TMouseButton::X1;
						case XBUTTON2:
							return TMouseButton::X2;
						default:
							return {};
					}
				default:
					return {};
			}
		}

		TShiftState MouseShift(WPARAM W, bool Double) noexcept
		{
			TShiftState S = TShiftState::None;
			for (const auto& [Flag, State] : std::array{ std::pair{ MK_SHIFT, TShiftState::Shift }, std::pair{ MK_CONTROL, TShiftState::Control },
					 std::pair{ MK_LBUTTON, TShiftState::LeftButton }, std::pair{ MK_RBUTTON, TShiftState::RightButton },
					 std::pair{ MK_MBUTTON, TShiftState::MiddleButton }, std::pair{ MK_XBUTTON1, TShiftState::X1Button },
					 std::pair{ MK_XBUTTON2, TShiftState::X2Button } })
				if (LOWORD(W) & Flag)
					S = S | State;
			if (GetKeyState(VK_MENU) & 0x8000)
				S = S | TShiftState::Alt;
			if (Double)
				S = S | TShiftState::Double;
			return S;
		}
	}

	TWinControl* TControlInputAccess::Transport(TControl& C) noexcept
	{
		if (auto* Native = C.WindowControl())
			return Native;
		return C.Parent_;
	}

	std::uint64_t TControlInputAccess::Meaning(const TControl& C)
	{
		if (const auto* Native = C.WindowControl())
			return Native->NativePopupGeneration();
		return C.Input_->Revision;
	}

	bool TControlInputAccess::Eligible(const TControl& C)
	{
		const auto* Native = C.WindowControl();
		if (Native)
			return Eligible(*Native);
		return C.Parent_ && C.GetEnabled() && C.IsApplicationReady() && Eligible(*C.Parent_);
	}

	void TControlInputAccess::SetClickCapture(TControl& C, TClickCapture Policy)
	{
		C.Input_->ClickCapture = Policy;
	}

	void TControlInputAccess::Route(TControl& C, TControlClickRoute Route)
	{
		C.Input_->ClickRoute = Route;
	}

	void TControlInputAccess::ClientHit(TControl& C)
	{
		C.Input_->ClientHit = true;
	}

	void TControlInputAccess::AddInputWindow(TControl& C, HWND W)
	{
		auto& Windows = C.Input_->InputWindows;
		if (std::find(Windows.begin(), Windows.end(), W) == Windows.end())
			Windows.push_back(W);
	}

	void TControlInputAccess::RemoveInputWindow(TControl& C, HWND W) noexcept
	{
		if (const auto Session = ExistingSession(C.GetContext()); Session && Session->HintSource == W)
			CancelAutomaticHint(*Session, C);
		auto& Windows = C.Input_->InputWindows;
		Windows.erase(std::remove(Windows.begin(), Windows.end(), W), Windows.end());
	}

	bool TControlInputAccess::Reset(TControl& C, HWND Capture, bool ResetPointer, TControlInputRetirement Kind) noexcept
	{
		auto& S = *C.Input_;
		if (S.Revision == UINT64_MAX || S.Epoch == UINT64_MAX)
			FatalNativeCleanup();
		++S.Revision;
		const bool PointerFrame = !S.Frame || (!S.Frame->KeyMessage && !S.Frame->FocusMessage && !S.Frame->FocusNotification);
		if (Kind == TControlInputRetirement::Source || PointerFrame)
			++S.Epoch;
		S.Pressed = false;
		S.DoubleUp = false;
		S.GestureFocus = nullptr;
		S.CompletedUpToken = 0;
		if (ResetPointer)
		{
			S.Inside = false;
			S.PointerWindow = nullptr;
		}
		if (Kind == TControlInputRetirement::Source || PointerFrame)
		{
			if (auto* Frame = std::exchange(S.Frame, nullptr))
				Frame->Retired = true;
		}
		else
			for (auto* Frame = S.Frame->Previous; Frame; Frame = Frame->Previous)
				if (!Frame->KeyMessage && !Frame->FocusMessage && !Frame->FocusNotification)
					Frame->Retired = true;
		bool Release = S.CaptureOwned && S.CaptureWindow == Capture && Capture;
		S.CaptureOwned = false;
		S.CaptureWindow = nullptr;
		if (ResetPointer)
			if (auto* Parent = C.WindowControl())
				for (auto* Child : Parent->Controls_)
					Release = Reset(*Child, Capture, true, Kind) || Release;
		return Release;
	}

	void TControlInputAccess::Retire(TControl& C, bool ResetPointer, TControlInputRetirement Kind) noexcept
	{
		const TComponentRef<TControl> Self(C);
		auto* Native = Transport(C);
		const auto Session = Native ? Native->Session_ : std::shared_ptr<TNativeSession>{};
		TControl* Root = &C;
		while (Root->Parent_)
			Root = Root->Parent_;
		auto& Path = Root->Input_->FocusPath;
		const auto Focus = std::find_if(Path.begin(), Path.end(),
			[&](const auto& E)
			{
				return E.Source.GetIdentity() == Self.GetIdentity();
			});
		if (Kind == TControlInputRetirement::Source && Focus != Path.end())
		{
			Path.erase(Focus, Path.end());
			++Root->Input_->FocusRevision;
		}
		const bool Capture = Reset(C, GetCapture(), ResetPointer, Kind);
		C.Input_->Retiring = true;
		if (Capture && !ReleaseCapture())
		{
			if (!Session)
				FatalNativeCleanup();
			try
			{
				NativeError("ReleaseCapture");
			}
			catch (...)
			{
				Session->ReportFatal(std::current_exception());
			}
		}
		if (Self)
			Self.Get()->Input_->Retiring = false;
	}

	void CaptureGesture(HWND Window)
	{
		SetCapture(Window);
		TrackGestureCapture(Window);
	}

	TControlInputFrame::TFocusDelivery::~TFocusDelivery()
	{
		if (Presentation)
			--Presentation->FocusDepth;
	}

	TControlInputFrame::TControlInputFrame(
		TControl& C, HWND H, UINT& M, WPARAM W, LPARAM L, const void* Cookie, bool (*Validate)(const void*), bool FocusEvent)
		: Source(C)
		, Window(H)
		, Message(M)
		, WParam(W)
		, SourceCookie(Cookie)
		, SourceCurrent(Validate)
	{
		if (C.GetMode() == TCreationMode::Design)
		{
			M = OrdinaryMouseDown(M);
			Message = M;
			return;
		}
		auto* NativeSource = TControlInputAccess::Transport(C);
		if (!NativeSource)
			return;
		Transport = TComponentRef<TWinControl>(*NativeSource);
		OwnerWindow = NativeSource->Handle_;
		auto& S = *C.Input_;
		KeyMessage = M == WM_KEYDOWN || M == WM_SYSKEYDOWN || M == WM_KEYUP || M == WM_SYSKEYUP || M == WM_CHAR || M == WM_SYSCHAR;
		Repeat = (HIWORD(L) & KF_REPEAT) != 0;
		AltContext = (HIWORD(L) & KF_ALTDOWN) != 0;
		FocusMessage = M == WM_SETFOCUS || M == WM_KILLFOCUS;
		FocusNotification = FocusEvent;
		if (FocusMessage)
		{
			FocusDelivery.Presentation = TFormAccess::BeginFocusDelivery(*NativeSource);
			TControl* R = &C;
			while (R->Parent_)
				R = R->Parent_;
			FocusSerial = R->Input_->FocusRevision;
		}
		if (M == WM_CAPTURECHANGED)
		{
			const auto* F = S.Frame;
			const bool NativeRelease = F && F->NativePhase && !F->ApplicationDepth && F->Window == H && F->Button && !L && F->Current(false);
			if (S.Releasing || NativeRelease)
			{
				if (NativeRelease)
				{
					S.Frame->NativeReleased = true;
					S.Frame->ArmNativeCompletion();
				}
				S.CaptureOwned = false;
				S.CaptureWindow = nullptr;
				return;
			}
			TControlInputAccess::Retire(C, false, TControlInputRetirement::Pointer);
			return;
		}
		if (M == WM_CANCELMODE)
		{
			TControlInputAccess::Retire(C, false, TControlInputRetirement::Pointer);
			return;
		}
		if (M == WM_SHOWWINDOW || M == WM_NCDESTROY || (H == OwnerWindow && M == WM_ENABLE && !W))
		{
			TControlInputAccess::Retire(C);
			return;
		}
		if (M == WM_NCHITTEST || M == WM_SETCURSOR)
			return;
		Wheel = M == WM_MOUSEWHEEL || M == WM_MOUSEHWHEEL;
		if (Wheel)
		{
			// Default processing can forward the inner editor's wheel to the same logical control.
			if (S.MouseWheel.GetBindingKind() == TEventBindingKind::Empty ||
				(S.Frame && S.Frame->Message == M && S.Frame->NativePhase && !S.Frame->ApplicationDepth && S.Frame->Window != H))
				return;
		}
		Relevant = MouseDownMessage(M) || MouseUpMessage(M) || MouseDoubleMessage(M) || M == WM_MOUSEMOVE || M == WM_MOUSELEAVE;
		if (Relevant)
		{
			Relevant = (C.GetClassIdentity().GetTraits().InputEvents & (InputClick | InputDoubleClick | InputMouse)) != 0;
		}
		Relevant = Relevant || Wheel || KeyMessage || FocusMessage || FocusNotification;
		if (Relevant && (NativeSource->Creating_ || !NativeSource->NativePublished_ || !C.IsApplicationReady()))
			Relevant = false;
		if (!Relevant)
			return;
		Button = MouseButton(M, W);
		if (MouseUpMessage(M) && Button == TMouseButton::Left && S.CompletedUpToken && S.CompletedUpToken == S.PressToken)
		{
			S.CompletedUpToken = 0;
			SuppressUp = true;
		}
		Native = NativeSource->NativeGeneration_;
		Parent = C.ParentRevision_;
		Meaning = TControlInputAccess::Meaning(C);
		Previous = S.Frame;
		const bool NativePointerContinuation = Previous && Previous->NativePhase && !Previous->ApplicationDepth &&
			(M == WM_MOUSEMOVE || M == WM_MOUSELEAVE || FocusMessage || FocusNotification) && Previous->Current(false);
		Epoch = (SuppressUp || NativePointerContinuation || FocusMessage || FocusNotification) ? S.Epoch : ++S.Epoch;
		Press = S.PressToken;
		S.Frame = this;
		try
		{
			auto* R = NativeSource;
			while (R->Parent_)
				R = R->Parent_;
			Root = TComponentRef<TWinControl>(*R);
			RootEpoch = R->Input_->Epoch;
			RootNative = R->NativeGeneration_;
			Focus = NativePointerContinuation ? GetFocus() : S.GestureFocus;
			FocusTracked = NativePointerContinuation || S.Pressed || S.DoubleUp;
			if (MouseDownMessage(M) || MouseDoubleMessage(M))
				FocusTracked = false;
			if (!Current())
			{
				Retired = true;
				return;
			}
			if (KeyMessage || FocusMessage || FocusNotification)
			{
				Focus = GetFocus();
				FocusTracked = true;
				NativePhase = true;
				Applications.emplace(this, &BeforeApplication, &AfterApplication);
				return;
			}
			Double = MouseDoubleMessage(M);
			if (Double && C.WindowControl() && NativeSource->Widget_ && NativeSource->Widget_->ButtonSource && !DoubleSupported())
			{
				M = OrdinaryMouseDown(M);
				Message = M;
				Double = false;
			}
			Point = { GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			if (Wheel || H != OwnerWindow)
			{
				POINT P{ Point.X, Point.Y };
				SetLastError(0);
				if (!MapWindowPoints(Wheel ? nullptr : H, OwnerWindow, &P, 1) && GetLastError() != 0)
					NativeError("Input client coordinates");
				Point = { P.x, P.y };
			}
			if (!C.WindowControl())
			{
				Point.X -= C.NativeBounds_.Left;
				Point.Y -= C.NativeBounds_.Top;
			}
			Shift = MouseShift(W, Double);
			Press = S.PressToken;
			DragRelease = M == WM_LBUTTONUP && std::exchange(S.DragRelease, false);
			SuppressClick = DragRelease || SuppressUp || (MouseUpMessage(M) && Button == TMouseButton::Left && S.DoubleUp) ||
				(Double && Button == TMouseButton::Left && DoubleSupported());
			if ((MouseDownMessage(M) || Double) && Button == TMouseButton::Left)
			{
				S.CompletedUpToken = 0;
				S.PressPoint = MouseScreen(H, L);
				S.Pressed = !Double;
				S.DoubleUp = Double;
				Press = ++S.PressToken;
			}
			NativePhase = true;
			Applications.emplace(this, &BeforeApplication, &AfterApplication);
		}
		catch (...)
		{
			if (auto* Live = Source.Get(); Live && Live->Input_->Frame == this)
			{
				TControlInputAccess::Retire(*Live);
			}
			throw;
		}
	}

	bool TControlInputFrame::Current(bool CheckMeaning) const
	{
		auto* C = Source.Get();
		auto* NativeSource = Transport.Get();
		if (!C || !NativeSource || Retired || NativeSource->Handle_ != OwnerWindow || NativeSource->NativeGeneration_ != Native ||
			C->ParentRevision_ != Parent || TControlInputAccess::Transport(*C) != NativeSource)
			return false;
		const auto& S = *C->Input_;
		auto* R = Root.Get();
		if (!R || R->Input_->Epoch != RootEpoch || R->NativeGeneration_ != RootNative)
			return false;
		const TControl* Last = nullptr;
		for (const TControl* P = C; P; P = P->Parent_)
		{
			if (const auto* W = P->WindowControl())
			{
				if (W->DeferredRetired_ || (W->Handle_ ? !IsWindowEnabled(W->Handle_) : !W->Enabled_))
					return false;
			}
			else if (!P->Enabled_)
				return false;
			Last = P;
		}
		return Last == R && S.Frame == this && S.Epoch == Epoch && !S.Retiring && !NativeSource->Creating_ && NativeSource->NativePublished_ &&
			C->IsApplicationReady() && IsWindowEnabled(Window) && !NativeSource->Suppressed_ &&
			(!NativeSource->Widget_ || !NativeSource->Widget_->Suppression) && TCollectionAccess::InputActive(*NativeSource) &&
			TFormAccess::Input(*NativeSource) && (!SourceCurrent || SourceCurrent(SourceCookie)) &&
			(!CheckMeaning || ((!FocusTracked || GetFocus() == Focus) && TControlInputAccess::Meaning(*C) == Meaning));
	}

	TControlInputFrame::~TControlInputFrame() noexcept
	{
		if (Relevant)
		{
			if (std::uncaught_exceptions() || Retired)
				if (auto* C = Source.Get(); C && C->Input_->PressToken == Press &&
					(!(KeyMessage || FocusMessage || FocusNotification) || (C->Input_->Frame == this && C->Input_->Epoch == Epoch)))
					TControlInputAccess::Retire(*C, std::uncaught_exceptions() != 0, TControlInputRetirement::Pointer);
			if (auto* C = Source.Get(); C && C->Input_->Frame == this)
				C->Input_->Frame = Previous;
		}
	}

	void TControlInputFrame::BeforeApplication(void* Value) noexcept
	{
		auto& F = *static_cast<TControlInputFrame*>(Value);
		if (F.ApplicationDepth++ || F.Retired)
			return;
		if (!F.Current(false))
		{
			F.Retired = true;
			return;
		}
		F.ObserveNativeCapture();
		if (F.NativePhase)
		{
			F.Meaning = TControlInputAccess::Meaning(*F.Source.Get());
			F.Focus = GetFocus();
			F.FocusTracked = true;
		}
		else if (!F.Current())
			F.Retired = true;
	}

	void TControlInputFrame::AfterApplication(void* Value) noexcept
	{
		auto& F = *static_cast<TControlInputFrame*>(Value);
		if (--F.ApplicationDepth)
			return;
		if (!F.Current())
			F.Retired = true;
	}

	bool TControlInputFrame::Published(unsigned Mask) const
	{
		const auto* C = Source.Get();
		return C && (C->GetClassIdentity().GetTraits().InputEvents & Mask);
	}

	bool TControlInputFrame::DoubleSupported() const
	{
		auto* C = Source.Get();
		return C && Published(InputDoubleClick);
	}

	bool TControlInputFrame::GestureClick() const
	{
		auto* C = Source.Get();
		if (!C)
			return false;
		const auto& S = *C->Input_;
		return (S.ClickRoute == TControlClickRoute::Gesture || (S.ClickRoute == TControlClickRoute::Composite && Window == OwnerWindow)) &&
			Published(InputClick);
	}

	void TControlInputFrame::ObserveNativeCapture() noexcept
	{
		if (Button != TMouseButton::Left || !Source || !Source.Get()->WindowControl() || !Current(false))
			return;
		auto& S = *Source.Get()->Input_;
		// A popup can own capture across several presses on the same window.
		if (S.ClickCapture != TClickCapture::Independent && GetCapture() == Window)
		{
			S.CaptureOwned = true;
			S.CaptureWindow = Window;
		}
	}

	void TControlInputFrame::ReleaseCaptureClaim()
	{
		auto* C = Source.Get();
		if (!C)
			return;
		auto& S = *C->Input_;
		const bool Release = S.CaptureOwned && GetCapture() == S.CaptureWindow;
		S.Releasing = true;
		if (Release && !ReleaseCapture())
			NativeError("ReleaseCapture");
		if (auto* Live = Source.Get())
		{
			Live->Input_->CaptureOwned = false;
			Live->Input_->CaptureWindow = nullptr;
			Live->Input_->Releasing = false;
		}
	}

	void TControlInputFrame::ArmNativeCompletion()
	{
		if (NativeCompleted || (!NativeReleased && !NativeClickCompleted) || !NativeCompletion || Button != TMouseButton::Left ||
			(!MouseDownMessage(Message) && !Double) || !Current(false))
			return;
		auto* C = Source.Get();
		NativeCompleted = true;
		C->Input_->Pressed = false;
		C->Input_->DoubleUp = false;
		C->Input_->CompletedUpToken = Press;
	}

	void TControlInputFrame::CompleteNativeUp()
	{
		if (!NativeCompleted || !NativeCompletion || !Current())
			return;
		auto* C = Source.Get();
		ReleaseCaptureClaim();
		if (!Current())
			return;
		if (PendingClick)
		{
			PendingClick = false;
			C = Source.Get();
			if (auto* NativeSource = C->WindowControl())
				TControlInputAccess::Click(*NativeSource);
			else
				C->DispatchInputClick(*this);
			if (!Current())
				return;
		}
		const TMouseEventArgs Args{ TMouseButton::Left, NativeCompletion->Shift, NativeCompletion->ClientPosition };
		C = Source.Get();
		ApplicationCallback(
			[&]
			{
				C->Input_->MouseUp.Invoke(Args);
			});
	}

	void TControlInputFrame::PublishDouble()
	{
		if (!Current() || DoublePublished || !DoubleSupported())
			return;
		DoublePublished = true;
		auto* C = Source.Get();
		ApplicationCallback(
			[&]
			{
				C->Input_->DoubleClick.Invoke();
			});
	}

	void TControlInputFrame::ObserveMove()
	{
		if (!Current())
			return;
		RECT Bounds{};
		if (Source.Get()->WindowControl())
		{
			if (!GetClientRect(Window, &Bounds))
				NativeError("Input client bounds");
		}
		else
		{
			const auto B = Source.Get()->NativeBounds_;
			Bounds = { 0, 0, B.Width, B.Height };
		}
		POINT P{ Point.X, Point.Y };
		if (Window != OwnerWindow)
		{
			SetLastError(0);
			if (!MapWindowPoints(OwnerWindow, Window, &P, 1) && GetLastError() != 0)
				NativeError("Input move coordinates");
		}
		auto* C = Source.Get();
		auto& S = *C->Input_;
		if (PtInRect(&Bounds, P))
		{
			S.PointerWindow = Window;
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, Window, 0 };
			if (!TrackMouseEvent(&Track))
				NativeError("TrackMouseEvent");
			if (!S.Inside)
			{
				S.Inside = true;
				ApplicationCallback(
					[&]
					{
						C->Input_->MouseEnter.Invoke();
					});
			}
		}
		if (!Current())
			return;
		const TMouseMoveArgs Args{ Shift, Point };
		C = Source.Get();
		ApplicationCallback(
			[&]
			{
				C->Input_->MouseMove.Invoke(Args);
			});
	}

	void TControlInputFrame::ObserveLeave()
	{
		if (!Current())
			return;
		auto* C = Source.Get();
		auto& S = *C->Input_;
		if (!S.Inside || S.PointerWindow != Window)
			return;
		POINT P{};
		// WM_MOUSELEAVE also arrives when the input desktop changes. Only suppress it
		// for a move between parts when Windows can locate the pointer on this desktop.
		if (!S.InputWindows.empty() && GetCursorPos(&P))
		{
			for (const auto Other : S.InputWindows)
				if (Other != Window && (GetWindowLongPtrW(Other, GWL_STYLE) & WS_VISIBLE))
				{
					RECT Bounds{};
					if (GetWindowRect(Other, &Bounds) && PtInRect(&Bounds, P))
						return;
				}
			if (Window != OwnerWindow)
			{
				RECT Bounds{};
				if (GetWindowRect(OwnerWindow, &Bounds) && PtInRect(&Bounds, P))
					return;
			}
		}
		S.Inside = false;
		S.PointerWindow = nullptr;
		ApplicationCallback(
			[&]
			{
				C->Input_->MouseLeave.Invoke();
			});
	}

	bool TControlInputFrame::BeforeWheel()
	{
		if (!Current())
			return false;
		NativePhase = false;
		const TMouseWheelArgs Args{ Shift, Point, GET_WHEEL_DELTA_WPARAM(WParam), Message == WM_MOUSEHWHEEL };
		bool Handled = false;
		ApplicationCallback(
			[&]
			{
				Source.Get()->Input_->MouseWheel.Invoke(Args, Handled);
			});
		NativePhase = true;
		return !Handled && Current();
	}

	void TControlInputAccess::Resized(TControl& C)
	{
		if (C.IsApplicationReady() && C.Input_->Resize.GetBindingKind() != TEventBindingKind::Empty)
			ApplicationCallback(
				[&]
				{
					C.Input_->Resize.Invoke();
				});
	}

	void TControlInputFrame::After()
	{
		// Native tracking that returns to the pump with capture still held is
		// cancellable here. A modal tracking loop has already released capture.
		if (Message == WM_LBUTTONDOWN && Source && Source.Get()->Input_->ClickCapture == TClickCapture::NativeGesture)
			TrackGestureCapture(Window);
		if (FocusMessage)
		{
			if (!Current(false))
				return;
			auto& Receiver = static_cast<TWinControl&>(*Source.Get());
			if (auto* Push = TComponentAccess::As<TButton>(&Receiver))
			{
				if (auto* Form = TFormAccess::Physical(Receiver))
					TFormAccess::ProjectDefaultButtons(*Form, TComponentRef<TButton>(*Push));
				if (!Current(false))
					return;
			}
			if (const auto* Dock = TDockProjection::Get(Receiver))
				Dock->FocusChanged(Receiver, Message == WM_SETFOCUS, reinterpret_cast<HWND>(WParam));
			TControlInputAccess::Focus(Receiver, Message, WParam, FocusSerial);
			return;
		}
		if (Wheel || KeyMessage || FocusNotification)
			return;

		if (!Relevant || SuppressUp)
			return;
		if (!Current(false))
		{
			Retired = true;
			return;
		}
		ObserveNativeCapture();
		auto* C = Source.Get();
		Meaning = TControlInputAccess::Meaning(*C);
		Focus = GetFocus();
		FocusTracked = true;
		NativePhase = false;
		if (Message == WM_MOUSEMOVE)
		{
			ObserveMove();
			return;
		}
		if (Message == WM_MOUSELEAVE)
		{
			ObserveLeave();
			return;
		}
		if (!Button)
			return;
		if (MouseDownMessage(Message) || Double)
		{
			if (*Button == TMouseButton::Left)
				C->Input_->GestureFocus = Focus;
			if (*Button == TMouseButton::Left && C->Input_->ClickCapture == TClickCapture::AcquireOnPress && GestureClick() &&
				Window == OwnerWindow && !NativeReleased && !NativeCompleted)
			{
				const auto Capture = GetCapture();
				if (!Capture)
				{
					C->Input_->CaptureOwned = true;
					C->Input_->CaptureWindow = Window;
					Detail::CaptureGesture(Window);
					if (!Current())
						return;
					if (GetCapture() != Window)
						throw std::runtime_error("Native pointer capture was not acquired.");
				}
				else if (Capture != Window || (C->Windowless_ && !C->Input_->CaptureOwned))
				{
					C->Input_->Pressed = false;
					C->Input_->DoubleUp = false;
				}
			}
			if (Double && *Button == TMouseButton::Left)
			{
				PublishDouble();
				if (!Current())
					return;
			}
			const TMouseEventArgs Args{ *Button, Shift, Point };
			C = Source.Get();
			ApplicationCallback(
				[&]
				{
					C->Input_->MouseDown.Invoke(Args);
				});
			if (Current())
				CompleteNativeUp();
			return;
		}
		if (MouseUpMessage(Message))
		{
			if (*Button == TMouseButton::Left)
			{
				const bool Armed = C->Input_->Pressed && C->Input_->PressToken == Press;
				C->Input_->Pressed = false;
				C->Input_->DoubleUp = false;
				ReleaseCaptureClaim();
				if (!Current())
					return;
				RECT Bounds{};
				if (C->WindowControl())
				{
					if (!GetClientRect(OwnerWindow, &Bounds))
						NativeError("Input release bounds");
				}
				else
				{
					const auto B = C->NativeBounds_;
					Bounds = { 0, 0, B.Width, B.Height };
				}
				if (Armed && !SuppressClick && !ClickPublished && GestureClick() && PtInRect(&Bounds, POINT{ Point.X, Point.Y }))
				{
					ClickPublished = true;
					C = Source.Get();
					C->DispatchInputClick(*this);
					if (!Current())
						return;
				}
			}
			const TMouseEventArgs Args{ *Button, Shift, Point };
			C = Source.Get();
			ApplicationCallback(
				[&]
				{
					C->Input_->MouseUp.Invoke(Args);
				});
		}
	}

	void TControlInputAccess::Capture(TNativeSession& Session, std::vector<TControlMouseStamp>& Result) noexcept
	{
		Result.clear();
		for (const auto& Weak : Session.InputControls)
			if (auto* C = Weak.Get(); C && !C->Widget_ && !C->NativeOwner_ && C->Handle_)
			{
				auto* Root = C;
				while (Root->Parent_)
					Root = Root->Parent_;
				Result.push_back({ Weak, TComponentRef<TWinControl>(*Root), C->Handle_, C->NativeGeneration_, C->ParentRevision_, C->Input_->Revision,
					Root->NativeGeneration_, Root->Input_->Revision });
			}
	}

	HWND TControlInputAccess::PopupRoot(const std::vector<TControlMouseStamp>& Stamps, HWND Popup)
	{
		for (const auto& S : Stamps)
		{
			auto* Owner = S.Source.Get();
			if (Owner && std::ranges::find(Owner->Input_->InputWindows, Popup) != Owner->Input_->InputWindows.end() &&
				!StaleMouse(S.Source, S.Window, S.Native, S.Parent, S.Revision, S.Root, S.RootNative, S.RootRevision))
				return S.Root.Get()->GetHandle();
		}
		return nullptr;
	}

	bool TControlInputAccess::Stale(const std::vector<TControlMouseStamp>& Stamps, const MSG& Message)
	{
		for (const auto& S : Stamps)
		{
			const bool Input = Pointer(Message.message) && Message.hwnd == S.Window;
			const bool Command = Message.message == WM_COMMAND && reinterpret_cast<HWND>(Message.lParam) == S.Window;
			if (Input || Command)
				return StaleMouse(S.Source, S.Window, S.Native, S.Parent, S.Revision, S.Root, S.RootNative, S.RootRevision);
		}
		return false;
	}

	bool TControlInputAccess::StaleMouse(const TComponentRef<TWinControl>& Source, HWND Window, std::uint64_t Native, std::uint64_t Parent,
		std::uint64_t Revision, const TComponentRef<TWinControl>& Root, std::uint64_t RootNative, std::uint64_t RootRevision)
	{
		auto* C = Source.Get();
		auto* R = Root.Get();
		if (!C || !R || C->Handle_ != Window || C->NativeGeneration_ != Native || C->ParentRevision_ != Parent || C->Input_->Revision != Revision ||
			R->NativeGeneration_ != RootNative || R->Input_->Revision != RootRevision)
			return true;
		auto* Current = C;
		while (Current->Parent_)
			Current = Current->Parent_;
		return Current != R;
	}

	bool TControlInputAccess::Eligible(const TWinControl& C)
	{
		for (auto* P = &C; P; P = P->Parent_)
			if (P->DeferredRetired_ || (P->Handle_ ? !IsWindowEnabled(P->Handle_) : !P->Enabled_))
				return false;
		return C.Handle_ && C.NativePublished_ && !C.Creating_ && C.IsApplicationReady() && !C.Suppressed_ &&
			(!C.Widget_ || !C.Widget_->Suppression) && TCollectionAccess::InputActive(C) && TFormAccess::Input(C);
	}

	bool TControlInputAccess::Continue(TWinControl& C)
	{
		if (!Eligible(C))
			return false;
		auto* F = C.Input_->Frame;
		if (!F || F->ApplicationDepth)
			return true;
		if (F->NativePhase && F->Current(false))
		{
			F->Meaning = C.NativePopupGeneration();
			F->Focus = GetFocus();
			F->FocusTracked = true;
		}
		return F->Current();
	}

	bool TControlInputAccess::NativeClick(TWinControl& C)
	{
		auto& S = *C.Input_;
		auto* F = S.Frame;
		if (!F)
		{
			++S.Epoch;
			return Eligible(C);
		}
		if (F->ApplicationDepth)
		{
			++S.Epoch;
			return Eligible(C);
		}
		if (F->NativePhase && F->Current(false))
		{
			F->Meaning = C.NativePopupGeneration();
			F->Focus = GetFocus();
			F->FocusTracked = true;
		}
		if (!F->Current() || F->SuppressClick || F->ClickPublished)
			return false;
		F->ClickPublished = true;
		return true;
	}

	bool TControlInputAccess::NativeDrag(TWinControl& C)
	{
		auto* F = C.Input_->Frame;
		if (!F || F->Message != WM_LBUTTONDOWN || C.GetDragMode() != TDragMode::Automatic || C.GetDragKind() == TDragKind::Dock)
			return false;
		F->NativeDrag = true;
		return true;
	}

	void TControlInputAccess::Click(TWinControl& C)
	{
		if (NativeClick(C))
			ApplicationCallback(
				[&]
				{
					C.Input_->Click.Invoke();
				});
	}

	bool TControlInputAccess::NativeDoubleClick(TWinControl& C)
	{
		if (!Eligible(C))
			return false;
		auto& S = *C.Input_;
		if (!(C.GetClassIdentity().GetTraits().InputEvents & InputDoubleClick))
			return false;
		if (auto* F = S.Frame; F && !F->ApplicationDepth)
		{
			if (F->NativePhase && F->Current(false))
			{
				F->Meaning = C.NativePopupGeneration();
				F->Focus = GetFocus();
				F->FocusTracked = true;
			}
			if (F->DoublePublished)
				return false;
			F->PublishDouble();
			return F->DoublePublished && F->Current();
		}
		++S.Epoch;
		const TComponentRef<TWinControl> Self(C);
		const auto Window = C.Handle_;
		const auto Native = C.NativeGeneration_, Parent = C.ParentRevision_, Revision = S.Revision, Epoch = S.Epoch;
		const auto Focus = GetFocus();
		ApplicationCallback(
			[&]
			{
				C.Input_->DoubleClick.Invoke();
			});
		auto* Live = Self.Get();
		return Live && Live->Handle_ == Window && Live->NativeGeneration_ == Native && Live->ParentRevision_ == Parent &&
			Live->Input_->Revision == Revision && Live->Input_->Epoch == Epoch && GetFocus() == Focus && Eligible(*Live);
	}

	TMouseMoveArgs TControlInputAccess::LeftReleaseAt(TPixelPoint Point)
	{
		WPARAM Keys = 0;
		for (const auto& [Key, Flag] :
			std::array{ std::pair{ VK_SHIFT, MK_SHIFT }, std::pair{ VK_CONTROL, MK_CONTROL }, std::pair{ VK_RBUTTON, MK_RBUTTON },
				std::pair{ VK_MBUTTON, MK_MBUTTON }, std::pair{ VK_XBUTTON1, MK_XBUTTON1 }, std::pair{ VK_XBUTTON2, MK_XBUTTON2 } })
			if (GetKeyState(Key) & 0x8000)
				Keys |= Flag;
		return { MouseShift(Keys, false), Point };
	}

	void TControlInputAccess::NativeButtonCompletion(TWinControl& C, const TMouseMoveArgs& Args)
	{
		auto* F = C.Input_->Frame;
		if (F && F->NativePhase && !F->ApplicationDepth && F->Button == TMouseButton::Left && (MouseDownMessage(F->Message) || F->Double) &&
			Continue(C))
		{
			if (!F->NativeCompletion)
				F->NativeCompletion.emplace(Args);
			F->ArmNativeCompletion();
		}
	}

	void TControlInputAccess::NativeClickNotification(TWinControl& C, const TMouseMoveArgs& Args)
	{
		NativeButtonCompletion(C, Args);
		if (auto* F = C.Input_->Frame; F && F->NativeCompletion && F->NativePhase && !F->ApplicationDepth && Continue(C))
		{
			F->NativeClickCompleted = true;
			F->ArmNativeCompletion();
		}
		auto* F = C.Input_->Frame;
		if (F && !F->ApplicationDepth)
		{
			if (Continue(C) && !F->SuppressClick && !F->ClickPublished)
				F->PendingClick = true;
		}
		else
			Click(C);
	}

	bool TControlInputAccess::CompleteClick(TWinControl& C)
	{
		if (auto* F = C.Input_->Frame; F && !F->ApplicationDepth && F->PendingClick)
		{
			if (F->NativePhase && (MouseDownMessage(F->Message) || F->Double))
				return F->Current();
			F->PendingClick = false;
			Click(C);
			return F->Current();
		}
		return true;
	}

	bool TControlInputAccess::CompleteDouble(TWinControl& C)
	{
		if (const auto* F = C.Input_->Frame; F && !F->ApplicationDepth && F->Double && F->Button == TMouseButton::Left)
		{
			NativeDoubleClick(C);
			return F->Current();
		}
		return true;
	}

	LRESULT TControlInputAccess::HitTest(TWinControl& C, HWND W, LPARAM L, LRESULT Result)
	{
		if (Result != HTTRANSPARENT || !C.Input_->ClientHit || C.GetMode() != TCreationMode::Runtime || C.Handle_ != W || !Eligible(C))
			return Result;
		POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		RECT Bounds{};
		if (!ScreenToClient(W, &P) || !GetClientRect(W, &Bounds))
			NativeError("Control client hit policy");
		return PtInRect(&Bounds, P) ? HTCLIENT : Result;
	}

#include "control_keyboard_focus.inc"
}

TEvent<>& TControl::GetOnClick() noexcept
{
	return Input_->Click;
}

TEvent<>& TControl::GetOnDblClick() noexcept
{
	return Input_->DoubleClick;
}

TEvent<const TMouseEventArgs&>& TControl::GetOnMouseDown() noexcept
{
	return Input_->MouseDown;
}

TEvent<const TMouseEventArgs&>& TControl::GetOnMouseUp() noexcept
{
	return Input_->MouseUp;
}

TEvent<const TMouseWheelArgs&, bool&>& TControl::GetOnMouseWheel() noexcept
{
	return Input_->MouseWheel;
}

TEvent<const TContextPopupArgs&, bool&>& TControl::GetOnContextPopup() noexcept
{
	return Input_->ContextPopup;
}

TEvent<TDpi, TDpi>& TControl::GetOnDpiChanged() noexcept
{
	return Input_->DpiChanged;
}

TEvent<>& TControl::GetOnResize() noexcept
{
	return Input_->Resize;
}

TEvent<const TMouseMoveArgs&>& TControl::GetOnMouseMove() noexcept
{
	return Input_->MouseMove;
}

TEvent<>& TControl::GetOnMouseEnter() noexcept
{
	return Input_->MouseEnter;
}

TEvent<>& TControl::GetOnMouseLeave() noexcept
{
	return Input_->MouseLeave;
}

TEvent<TKeyEventArgs&>& TWinControl::GetOnKeyDown() noexcept
{
	return Input_->KeyDown;
}

TEvent<TKeyEventArgs&>& TWinControl::GetOnKeyUp() noexcept
{
	return Input_->KeyUp;
}

TEvent<TKeyPressArgs&>& TWinControl::GetOnKeyPress() noexcept
{
	return Input_->KeyPress;
}

TEvent<>& TWinControl::GetOnEnter() noexcept
{
	return Input_->Enter;
}

TEvent<>& TWinControl::GetOnExit() noexcept
{
	return Input_->Exit;
}
