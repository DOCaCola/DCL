namespace Detail
{
	namespace
	{
		int ShiftScrollAxis(int Current, std::int64_t Delta, int Last)
		{
			return static_cast<int>(std::clamp<std::int64_t>(static_cast<std::int64_t>(Current) + Delta, 0, Last));
		}
	}

	bool TScrollingAccess::Message(TWinControl& C, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (Message != WM_HSCROLL && Message != WM_VSCROLL && Message != WM_MOUSEWHEEL && Message != WM_MOUSEHWHEEL)
			return false;
		// A scroll notification naming a child control belongs to that control, not to the window scroll bars.
		if ((Message == WM_HSCROLL || Message == WM_VSCROLL) && L)
			return false;
		const auto S = State(C);
		if (!S || !S->Configuration.Active() || C.Handle_ != Window || !Window || C.Suppressed_ || !TLayoutAccess::Ready(C) ||
			S->ProjectedNativeGeneration != C.NativeGeneration_)
			return false;
		if (C.GetMode() == TCreationMode::Runtime && !TControlInputAccess::Eligible(C))
			return false;
		if (C.GetMode() == TCreationMode::Design &&
			(!C.Design_ || !C.Design_->Active || C.Design_->Building || !C.Design_->Projection.IsCurrent(C.Design_) ||
				C.Design_->Projection.DispatchStale(C.Design_, Window, Message, W, L)))
			return false;
		const bool Wheel = Message == WM_MOUSEWHEEL || Message == WM_MOUSEHWHEEL;
		bool Horizontal = Message == WM_HSCROLL || Message == WM_MOUSEHWHEEL;
		if (Wheel && Message == WM_MOUSEWHEEL && !S->Geometry.Vertical.Visible)
			Horizontal = true;
		const auto Axis = Horizontal ? S->Geometry.Horizontal : S->Geometry.Vertical;
		if (!Axis.Visible)
			return false;
		const auto& Bar = S->Configuration.Bar(Horizontal);
		auto Position = S->Offset;
		auto& Value = Horizontal ? Position.X : Position.Y;
		if (Wheel)
		{
			auto& Residual = Horizontal ? S->WheelHorizontal : S->WheelVertical;
			const int Delta = GET_WHEEL_DELTA_WPARAM(W) * (Message == WM_MOUSEHWHEEL ? 1 : -1);
			const auto Accumulation = AccumulateScrollWheel(Delta, Residual);
			const int Units = Accumulation.Notches;
			Residual = Accumulation.Residual;
			if (Units)
			{
				UINT Setting = 0;
				if (!SystemParametersInfoW(Horizontal ? SPI_GETWHEELSCROLLCHARS : SPI_GETWHEELSCROLLLINES, 0, &Setting, 0))
					NativeError("Read system wheel setting");
				const auto Step = ScrollWheelDistance(Setting, Axis.Page, Bar.Increment);
				Value = ShiftScrollAxis(Value, static_cast<std::int64_t>(Units) * Step, Axis.Last);
			}
		}
		else
		{
			if (L)
				return false;
			switch (LOWORD(W))
			{
				case SB_LINEUP:
					Value = ShiftScrollAxis(Value, -static_cast<std::int64_t>(Bar.Increment), Axis.Last);
					break;
				case SB_LINEDOWN:
					Value = ShiftScrollAxis(Value, Bar.Increment, Axis.Last);
					break;
				case SB_PAGEUP:
					Value = ShiftScrollAxis(Value, -static_cast<std::int64_t>(std::max(1, Axis.Page)), Axis.Last);
					break;
				case SB_PAGEDOWN:
					Value = ShiftScrollAxis(Value, std::max(1, Axis.Page), Axis.Last);
					break;
				case SB_TOP:
					Value = 0;
					break;
				case SB_BOTTOM:
					Value = Axis.Last;
					break;
				case SB_THUMBTRACK:
					// Without tracking only the native thumb follows the drag; the content moves on release.
					if (!Bar.Tracking)
					{
						Result = 0;
						return true;
					}
					[[fallthrough]];
				case SB_THUMBPOSITION:
				{
					SCROLLINFO Native{ sizeof(Native), SIF_TRACKPOS };
					if (!GetScrollInfo(C.Handle_, Horizontal ? SB_HORZ : SB_VERT, &Native))
						NativeError("Read viewport thumb position");
					Value = std::clamp(Native.nTrackPos, 0, Axis.Last);
					break;
				}
				case SB_ENDSCROLL:
					Result = 0;
					return true;
				default:
					return false;
			}
		}
		if (!S->Self)
			throw std::logic_error("The scrolling viewport expired during input.");
		SetOffset(*S->Self.Get(), Position);
		Result = 0;
		return true;
	}
}
