namespace Detail
{
	TComponentRef<TGraphicControl> TGraphicAccess::HitTest(TWinControl& Parent, TPixelPoint Point, bool InputOnly)
	{
		const auto Contains = [&](TPixelBounds B)
		{
			return Point.X >= B.Left && Point.Y >= B.Top && static_cast<std::int64_t>(Point.X) < static_cast<std::int64_t>(B.Left) + B.Width &&
				static_cast<std::int64_t>(Point.Y) < static_cast<std::int64_t>(B.Top) + B.Height;
		};
		for (auto* C : Parent.Controls_)
			if (auto* Native = C->WindowControl();
				Native && Native->Handle_ && (GetWindowLongPtrW(Native->Handle_, GWL_STYLE) & WS_VISIBLE) && Contains(Native->NativeBounds_))
				return {};
		for (auto I = Parent.Controls_.rbegin(); I != Parent.Controls_.rend(); ++I)
			if (auto* C = (*I)->GraphicControl();
				C && C->Visible_ && TDockProjection::IsShown(*C) && (!InputOnly || TControlInputAccess::Eligible(*C)) && Contains(C->NativeBounds_))
				return TComponentRef<TGraphicControl>(*C);
		return {};
	}

	std::optional<LRESULT> TGraphicAccess::Input(TWinControl& Parent, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
	{
		if (Parent.GetMode() != TCreationMode::Runtime || !HasChildren(Parent))
			return {};
		if (Message == WM_MOUSEWHEEL || Message == WM_MOUSEHWHEEL)
		{
			POINT Point{ GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) };
			if (!ScreenToClient(Window, &Point))
				NativeError("Graphic wheel position");
			if (const auto Target = HitTest(Parent, { Point.x, Point.y }, true))
			{
				TControlInputFrame Frame(*Target.Get(), Window, Message, WParam, LParam);
				if (!Frame.Before(WParam))
					return 0;
			}
			return {};
		}
		const bool Pointer = MouseDownMessage(Message) || MouseUpMessage(Message) || MouseDoubleMessage(Message) || Message == WM_MOUSEMOVE ||
			Message == WM_MOUSELEAVE;
		const bool Cancel = Message == WM_CAPTURECHANGED || Message == WM_CANCELMODE;
		if (!Pointer && !Cancel)
			return {};
		const auto State = Parent.NativeState_->Graphics;
		const TComponentRef<TWinControl> Host(Parent);
		const auto Native = Parent.NativeGeneration_;
		const auto HostCurrent = [&]
		{
			return Host && Host.Get()->Handle_ == Window && Host.Get()->NativeGeneration_ == Native;
		};
		TComponentRef<TGraphicControl> Captured;
		if (auto* C = State->Capture.Get(); C && C->Parent_ == &Parent && (C->Input_->CaptureOwned || C->Input_->Releasing))
			Captured = State->Capture;
		else
			State->Capture = {};
		if (Cancel)
		{
			if (!Captured)
				return {};
			auto* C = Captured.Get();
			TControlInputFrame Frame(*C, Window, Message, WParam, LParam);
			Frame.After();
			if (Captured)
				Captured.Get()->PointerStateChanged();
			State->Capture = {};
			return 0;
		}
		const auto Leave = [&](TControl& C)
		{
			const TComponentRef<TControl> Previous(C);
			UINT LeaveMessage = WM_MOUSELEAVE;
			TControlInputFrame Frame(C, Window, LeaveMessage, 0, 0);
			Frame.After();
			if (Previous)
				if (auto* Graphic = Previous.Get()->GraphicControl())
					Graphic->PointerStateChanged();
		};
		if (Message == WM_MOUSELEAVE)
		{
			if (auto* Old = State->Hover.Get())
				Leave(*Old);
			State->Hover = {};
			return {};
		}
		const POINT Point{ GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) };
		const auto Contains = [&](const TGraphicControl& C)
		{
			const auto B = C.NativeBounds_;
			return Point.x >= B.Left && Point.y >= B.Top && static_cast<std::int64_t>(Point.x) < static_cast<std::int64_t>(B.Left) + B.Width &&
				static_cast<std::int64_t>(Point.y) < static_cast<std::int64_t>(B.Top) + B.Height;
		};
		const auto Hit = HitTest(Parent, { Point.x, Point.y }, true);
		const auto Hover = Captured ? (Contains(*Captured.Get()) ? Captured : TComponentRef<TGraphicControl>{}) : Hit;
		if (State->Hover.GetIdentity() != Hover.GetIdentity())
		{
			const auto Old = State->Hover;
			State->Hover = Hover;
			if (auto* C = Old.Get())
				Leave(*C);
			if (!HostCurrent())
				return 0;
		}
		auto Target = Captured ? Captured : Hit;
		if (!Target)
			return {};
		if (Parent.NativeOwner_ && TNativeControlOwnerAccess::Stale(Parent, Window, Message))
			return 0;
		if (TWidgetAccess::DispatchStale(*Parent.Session_, Window, Message, WParam, LParam))
			return 0;
		if (Parent.Input_->Inside)
		{
			Leave(Parent);
			if (!HostCurrent() || !Target)
				return 0;
		}
		if (MouseDownMessage(Message) || MouseDoubleMessage(Message))
			TControlInputAccess::Retire(Parent, false, TControlInputRetirement::Pointer);
		if (!HostCurrent() || !Target || Target.Get()->Parent_ != Host.Get())
			return 0;
		// The shared frame owns the logical claim; this state only chooses its HWND transport.
		State->Capture = Target;
		const bool WasPressed = Target.Get()->Input_->Pressed, WasInside = Target.Get()->Input_->Inside;
		bool Context = false;
		{
			TControlInputFrame Frame(*Target.Get(), Window, Message, WParam, LParam);
			Frame.After();
			Context = Message == WM_RBUTTONUP && Frame.Current();
		}
		if (auto* C = Target.Get(); C && (WasPressed != C->Input_->Pressed || WasInside != C->Input_->Inside))
			C->PointerStateChanged();
		if (Context && HostCurrent() && Target && Target.Get()->Parent_ == Host.Get())
		{
			POINT Screen = Point;
			if (!ClientToScreen(Window, &Screen))
				NativeError("Graphic context screen mapping");
			CallbackSendMessage(Window, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Window), MAKELPARAM(Screen.x, Screen.y));
		}
		if (auto* C = Target.Get(); !C || !C->Input_->CaptureOwned)
			State->Capture = {};
		return 0;
	}
}
