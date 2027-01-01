namespace Detail
{
	std::shared_ptr<TScrollingState> TScrollingAccess::RequireView(const TScrollingWinControl& C)
	{
		C.GetContext().CheckThread();
		const auto S = State(C);
		if (!C.Handle_ || S->ProjectedNativeGeneration != C.NativeGeneration_)
			throw std::logic_error("Scrolling requires a realized viewport projection.");
		return S;
	}

	TPixelSize TScrollingAccess::BarArea(HWND Window, TDpi Dpi)
	{
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		return { (Style & WS_VSCROLL) ? GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi.Value) : 0,
			(Style & WS_HSCROLL) ? GetSystemMetricsForDpi(SM_CYHSCROLL, Dpi.Value) : 0 };
	}

	TPreparedScrollLayout TScrollingAccess::PrepareLayout(TWinControl& C, TPixelSize Content, TPixelSize Client, std::optional<TLogicalPoint> Offset)
	{
		const auto S = State(C);
		const auto Dpi = *C.GetWindowDpi();
		const TScrollBarMetrics Bars{ GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi.Value), GetSystemMetricsForDpi(SM_CYHSCROLL, Dpi.Value) };
		const auto Area = BarArea(C.Handle_, Dpi);
		const TPixelSize Unbarred{ CheckedScrollCoordinate(static_cast<std::int64_t>(Client.Width) + Area.Width),
			CheckedScrollCoordinate(static_cast<std::int64_t>(Client.Height) + Area.Height) };
		// Axes that are not engaged have no content, so their origin clamps to zero.
		const auto Geometry = SolveScrollGeometry(Unbarred, Content, Bars, Dpi);
		auto Position = Offset.value_or(S->Offset);
		if (Position.X < 0 || Position.Y < 0)
			throw std::out_of_range("Negative scroll offsets are invalid.");
		Position = { std::clamp(Position.X, 0, Geometry.Horizontal.Last), std::clamp(Position.Y, 0, Geometry.Vertical.Last) };
		return { S, Geometry, Position, S->ModelRevision, S->ViewRevision, C.NativeGeneration_, C.Handle_ };
	}

	bool TScrollingAccess::PublishLayout(TWinControl& C, const TPreparedScrollLayout& Plan)
	{
		const auto S = Plan.State;
		const auto Current = [&](std::uint64_t View)
		{
			return S->Self.Get() == &C && C.Handle_ == Plan.Window && C.NativeGeneration_ == Plan.NativeGeneration && State(C) == S &&
				S->ModelRevision == Plan.ModelRevision && S->ViewRevision == View;
		};
		if (!Current(Plan.ViewRevision))
			return false;
		// Hidden axes carry no view meaning, so a resize of an inactive viewport is no view change.
		const auto SameAxis = [](const TScrollAxisGeometry& A, const TScrollAxisGeometry& B)
		{
			return (!A.Visible && !B.Visible) || A == B;
		};
		const bool Visible =
			S->Geometry.Horizontal.Visible || S->Geometry.Vertical.Visible || Plan.Geometry.Horizontal.Visible || Plan.Geometry.Vertical.Visible;
		const bool Changed = S->ProjectionIncomplete || !SameAxis(S->Geometry.Horizontal, Plan.Geometry.Horizontal) ||
			!SameAxis(S->Geometry.Vertical, Plan.Geometry.Vertical) || S->Offset != Plan.Offset ||
			(Visible && S->ProjectedNativeGeneration != Plan.NativeGeneration);
		if (Changed && S->ViewRevision == UINT64_MAX)
			throw std::overflow_error("The scrolling revision is exhausted.");
		const auto Retirement = C.GetParent() ? std::optional<TViewRetirement>(TDeferredAccess::Capture(C, TDeferredFailureSource::Layout))
											  : std::optional<TViewRetirement>{};
		auto Published = S->ViewRevision;
		try
		{
			if (Changed)
			{
				if (C.Design_)
					C.Design_->Projection.Basis(C, true);
				// Publishing resized ranges keeps capture. Explicit scroll commands retire pointer input before layout.
				if (!Current(Plan.ViewRevision))
					return false;
				S->Offset = Plan.Offset;
				Published = ++S->ViewRevision;
			}
			S->Geometry = Plan.Geometry;
			const auto PublishAxis = [&](int Bar, const TScrollAxisGeometry& Axis, int Position)
			{
				SCROLLINFO Native{ sizeof(Native), static_cast<UINT>(SIF_RANGE | SIF_PAGE | SIF_POS | (Axis.Visible ? SIF_DISABLENOSCROLL : 0)) };
				Native.nMin = 0;
				Native.nMax = Axis.Visible ? std::max(0, Axis.Extent - 1) : 0;
				Native.nPage = Axis.Visible ? static_cast<UINT>(std::max(1, Axis.Page)) : 1;
				Native.nPos = Axis.Visible ? Position : 0;
				// Windows retains the old painted thumb when the position is set without redraw.
				SetScrollInfo(Plan.Window, Bar, &Native, IsWindowVisible(Plan.Window));
				if (!Current(Published))
					return false;
				if (Axis.Visible)
				{
					SCROLLINFO Actual{ sizeof(Actual), SIF_RANGE | SIF_PAGE | SIF_POS };
					if (!GetScrollInfo(Plan.Window, Bar, &Actual))
						NativeError("Read published viewport range");
					if (!Current(Published))
						return false;
					if (Actual.nMin != Native.nMin || Actual.nMax != Native.nMax || Actual.nPage != Native.nPage || Actual.nPos != Native.nPos)
						throw std::runtime_error("The viewport range differs from its prepared projection.");
				}
				return true;
			};
			const auto BarStyles = [&]
			{
				return GetWindowLongPtrW(Plan.Window, GWL_STYLE) & (WS_HSCROLL | WS_VSCROLL);
			};
			const auto StylesBefore = BarStyles();
			if (!PublishAxis(SB_HORZ, Plan.Geometry.Horizontal, Plan.Offset.X) || !PublishAxis(SB_VERT, Plan.Geometry.Vertical, Plan.Offset.Y))
				return false;
			// A window that is not visible receives the bar styles without a recalculated
			// frame, so a bar change recalculates it; the window size stays the same.
			if (BarStyles() != StylesBefore || S->ProjectedNativeGeneration != Plan.NativeGeneration || S->ProjectionIncomplete)
			{
				if (!CallbackNative(
						[&]
						{
							return SetWindowPos(
								Plan.Window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
						}))
					NativeError("Recalculate the viewport frame");
				if (!Current(Published))
					return false;
			}
			if (!Current(Published))
				return false;
			S->ProjectedNativeGeneration = Plan.NativeGeneration;
			S->ProjectionIncomplete = false;
			if (Changed)
			{
				if (!RedrawWindow(Plan.Window, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN))
					NativeError("Invalidate scrolled viewport");
				if (!Current(Published))
					return false;
				TNativeAccessibilityAccess::PhysicalChanged(C, TAccessibleChangeKind::State);
			}
			return Current(Published);
		}
		catch (...)
		{
			TProjectionFailureScope::Capture(TDeferredFailureSource::Layout);
			// A root keeps its window; its next publication counts as a change and republishes everything.
			if (Current(Published))
			{
				if (Retirement)
					TDeferredAccess::Retire(*Retirement);
				else
					S->ProjectionIncomplete = true;
			}
			throw;
		}
	}

	void TScrollingAccess::SetOffset(TScrollingWinControl& C, TLogicalPoint Value)
	{
		TDispatchScope Scope(C.GetContext());
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		C.CheckMutable();
		if (Value.X < 0 || Value.Y < 0)
			throw std::out_of_range("Negative scroll offsets are invalid.");
		const auto S = RequireView(C);
		const TComponentRef<TScrollingWinControl> Self(C);
		const TLayoutAccess::TWriteGuard Guard(C);
		RECT Client{};
		if (!GetClientRect(C.Handle_, &Client))
			NativeError("Scroll command client rectangle");
		auto Work = TLayoutAccess::PrepareDesignLayout(C);
		TLayoutAccess::PreparePlan(C, Client, *Work, nullptr, false, nullptr, Value);
		const auto Plan = *Work->Scroll;
		if (!Guard.Current() || !Self || S->ModelRevision != Plan.ModelRevision || S->ViewRevision != Plan.ViewRevision)
			throw std::logic_error("The scroll command was superseded.");
		if (Plan.Offset == S->Offset)
			return;
		if (S->ViewRevision == UINT64_MAX)
			throw std::overflow_error("The scrolling revision is exhausted.");
		if (C.Design_)
			C.Design_->Projection.Basis(C, true);
		TControlInputAccess::Retire(C, true, TControlInputRetirement::Pointer);
		if (!Guard.Current() || !Self || S->ModelRevision != Plan.ModelRevision || S->ViewRevision != Plan.ViewRevision)
			throw std::logic_error("The scroll command was superseded.");
		const auto Retirement = C.GetParent() ? std::optional<TViewRetirement>(TDeferredAccess::Capture(C, TDeferredFailureSource::Layout))
											  : std::optional<TViewRetirement>{};
		const auto Dpi = *C.GetWindowDpi();
		const auto Before = LogicalToPixels(S->Offset, Dpi);
		const auto After = LogicalToPixels(Plan.Offset, Dpi);
		C.NativeState_->PreparedLayout = std::move(Work);
		S->Geometry = Plan.Geometry;
		S->Offset = Plan.Offset;
		const auto Published = ++S->ViewRevision;
		const auto Current = [&]
		{
			return Self && C.Handle_ == Plan.Window && C.NativeGeneration_ == Plan.NativeGeneration && S->ModelRevision == Plan.ModelRevision &&
				S->ViewRevision == Published;
		};
		TNativeAccessibilityAccess::PhysicalChanged(C, TAccessibleChangeKind::State);
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		try
		{
			if (IsWindowVisible(Plan.Window))
			{
				// Translate the children and the pixels between them together before aligning the new view.
				if (CallbackNative(
						[&]
						{
							return ScrollWindowEx(Plan.Window, Before.X - After.X, Before.Y - After.Y, nullptr, nullptr, nullptr, nullptr,
								SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
						}) == ERROR)
					NativeError("Scroll viewport");
				if (!Current())
					return;
			}
			TLayoutAccess::RequestProjection(C);
			TLayoutAccess::Flush(C);
			// Finish the exposed strip before a following scroll can copy its old pixels.
			if (Current())
				TLayoutAccess::PaintPending(Plan.Window);
			TCallbackFailureScope::Check();
		}
		catch (...)
		{
			TProjectionFailureScope::Capture(TDeferredFailureSource::Layout);
			if (Retirement && Self && S->ModelRevision == Plan.ModelRevision && S->ViewRevision == Published)
				TDeferredAccess::Retire(*Retirement);
			throw;
		}
	}

	bool TScrollingAccess::HasScrollableAncestor(const TControl& C)
	{
		for (auto* Parent = C.GetParent(); Parent; Parent = Parent->GetParent())
			if (Active(*Parent))
				return true;
		return false;
	}

	void TScrollingAccess::Reveal(TScrollingWinControl& Viewport, TControl& Descendant)
	{
		TDispatchScope Scope(Viewport.GetContext());
		Viewport.CheckMutable();
		Descendant.CheckMutable();
		bool Within = false;
		for (auto* Parent = Descendant.GetParent(); Parent; Parent = Parent->GetParent())
			if (Parent == &Viewport)
			{
				Within = true;
				break;
			}
		if (!Within)
			throw std::invalid_argument("ScrollInView requires a descendant of this viewport.");
		const auto S = RequireView(Viewport);
		if (!S->Configuration.Active())
			return;
		const TComponentRef<TControl> Target(Descendant);
		const TComponentRef<TScrollingWinControl> Self(Viewport);
		const auto Native = Viewport.NativeGeneration_, View = S->ViewRevision;
		auto* Parent = Descendant.GetParent();
		if (!Parent || !Parent->HandleAllocated())
			throw std::logic_error("ScrollInView requires a projected descendant.");
		if (!Descendant.GetNativeBounds())
			throw std::logic_error("ScrollInView requires projected bounds.");
		const TLayoutAccess::TWriteGuard Layout(Descendant);
		const auto Dpi = *Viewport.GetWindowDpi();
		const auto Offset = LogicalToPixels(S->Offset, Dpi);
		const auto ProjectedBounds = [&](TControl& Control)
		{
			auto& Container = *Control.Parent_;
			if (Control.Align_ == TAlign::None)
				return TLayoutAccess::EffectiveBounds(Control, TLayoutAccess::ProjectGeometry(Control, Control.Geometry_, Dpi));
			RECT Client{};
			if (!GetClientRect(Container.Handle_, &Client))
				NativeError("Scroll reveal layout client");
			if (!Container.NativeState_->Scrolling && TLayoutAccess::AssignmentStatus(Container, Client) != TLayoutStatus::Ready)
				return TLayoutAccess::EffectiveBounds(Control, TLayoutAccess::ProjectGeometry(Control, Control.Geometry_, Dpi));
			TLayoutWorkspace Work;
			TLayoutAccess::PreparePlan(Container, Client, Work, nullptr, true);
			const auto At = std::find_if(Work.Plan.begin(), Work.Plan.end(),
				[&](const auto& Item)
				{
					return Item.Control.Get() == &Control;
				});
			if (At == Work.Plan.end())
				throw std::logic_error("The reveal target left its parent layout.");
			return At->Bounds;
		};
		const auto Bounds = ProjectedBounds(Descendant);
		std::int64_t LeftPixels = Bounds.Left, TopPixels = Bounds.Top;
		const auto WidthPixels = Bounds.Width, HeightPixels = Bounds.Height;
		for (auto* Ancestor = Parent; Ancestor != &Viewport; Ancestor = Ancestor->Parent_)
		{
			WINDOWINFO Frame{ sizeof(Frame) };
			if (!GetWindowInfo(Ancestor->Handle_, &Frame))
				NativeError("Scroll reveal client frame");
			const auto Assigned = ProjectedBounds(*Ancestor);
			LeftPixels += static_cast<std::int64_t>(Assigned.Left) + Frame.rcClient.left - Frame.rcWindow.left;
			TopPixels += static_cast<std::int64_t>(Assigned.Top) + Frame.rcClient.top - Frame.rcWindow.top;
		}
		if (!Self || !Target || !Layout.Current() || Viewport.NativeGeneration_ != Native || S->ViewRevision != View)
			throw std::logic_error("ScrollInView was superseded.");
		const auto Floor = [&](std::int64_t Pixel)
		{
			const auto N = Pixel * 96;
			return N >= 0 ? N / Dpi.Value : -((-N + Dpi.Value - 1) / Dpi.Value);
		};
		const auto Ceil = [&](std::int64_t Pixel)
		{
			return -Floor(-Pixel);
		};
		// Margin widens the target on each axis.
		const auto Margin = [&](bool Horizontal)
		{
			return static_cast<std::int64_t>(S->Configuration.Bar(Horizontal).Margin);
		};
		const auto Left = Floor(LeftPixels + Offset.X) - Margin(true);
		const auto Top = Floor(TopPixels + Offset.Y) - Margin(false);
		const auto Right = Ceil(LeftPixels + WidthPixels + Offset.X) + Margin(true);
		const auto Bottom = Ceil(TopPixels + HeightPixels + Offset.Y) + Margin(false);
		SetOffset(Viewport,
			{ RevealScrollAxis(S->Offset.X, S->Geometry.Horizontal, Left, Right), RevealScrollAxis(S->Offset.Y, S->Geometry.Vertical, Top, Bottom) });
	}

	void TScrollingAccess::RevealAncestors(TControl& C)
	{
		const TComponentRef<TControl> Target(C);
		std::vector<TComponentRef<TScrollingWinControl>> Ancestors;
		for (auto* Parent = C.GetParent(); Parent; Parent = Parent->GetParent())
			if (const auto S = State(*Parent); S && S->Configuration.Active())
				Ancestors.push_back(S->Self);
		for (const auto& Ref : Ancestors)
		{
			if (!Target || !Ref)
				throw std::logic_error("The reveal ancestry changed.");
			Reveal(*Ref.Get(), *Target.Get());
		}
	}
}

TLogicalPoint TScrollingWinControl::GetScrollOffset() const
{
	GetContext().CheckThread();
	return Scrolling_->Offset;
}

void TScrollingWinControl::SetScrollOffset(TLogicalPoint Value)
{
	Detail::TScrollingAccess::SetOffset(*this, Value);
}

TLogicalSize TScrollingWinControl::GetScrollExtent() const
{
	const auto S = Detail::TScrollingAccess::RequireView(*this);
	return { S->Geometry.Horizontal.Extent, S->Geometry.Vertical.Extent };
}

void TScrollingWinControl::ScrollInView(TControl& Descendant)
{
	Detail::TScrollingAccess::Reveal(*this, Descendant);
}
