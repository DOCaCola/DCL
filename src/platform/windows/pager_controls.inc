namespace Detail
{
	namespace
	{
		constexpr const char* PagerControlRule = "PageScroller Control requires a direct native child with Align None.";
		// The native pager refuses buttons smaller than 12 pixels; 12 logical units project to at least that at every desktop DPI.
		constexpr int PagerMinimumButton = 12;

		int PagerInt(const TPropertyValue& V)
		{
			const auto N = std::get<std::int64_t>(V);
			if (!std::in_range<int>(N))
				throw std::out_of_range("Page scroller value exceeds signed 32-bit storage.");
			return static_cast<int>(N);
		}

		int PagerPixels(int Logical, TDpi Dpi)
		{
			return LogicalToPixels(TLogicalSize{ Logical, 0 }, Dpi).Width;
		}

		int PagerLogical(int Pixels, TDpi Dpi)
		{
			return PixelsToLogical(TPixelSize{ Pixels, 0 }, Dpi).Width;
		}

		void ValidatePagerValues(const TPagerValues& V)
		{
			if (V.Orientation < TRangeOrientation::Horizontal || V.Orientation > TRangeOrientation::Vertical)
				throw std::invalid_argument("Unknown page scroller orientation.");
			if (V.ButtonSize < PagerMinimumButton)
				throw std::out_of_range("Page scroller buttons must be at least 12 logical units.");
			if (V.Margin < 0)
				throw std::out_of_range("Page scroller margin must not be negative.");
		}

		bool PagerControlCurrent(const TPageScroller& Pager, const TComponentRef<TWinControl>& Ref)
		{
			if (!Ref.GetIdentity())
				return true;
			const auto* C = Ref.Get();
			return C && &C->GetContext() == &Pager.GetContext() && C->GetParent() == &Pager && C->GetAlign() == TAlign::None;
		}

		void ValidatePagerControl(const TPageScroller& Pager, const TComponentRef<TWinControl>& Ref)
		{
			if (!PagerControlCurrent(Pager, Ref))
				throw std::invalid_argument(PagerControlRule);
		}

		void AssignPagerValue(TPagerValues& V, TPagerAccess::TProperty P, const TPropertyValue& Value)
		{
			switch (P)
			{
				case TPagerAccess::TProperty::Control:
					V.Control = StoredReferenceValue<TWinControl>(Value);
					return;
				case TPagerAccess::TProperty::Orientation:
				{
					const auto N = PagerInt(Value);
					if (N < 0 || N > 1)
						throw std::invalid_argument("Unknown page scroller orientation.");
					V.Orientation = static_cast<TRangeOrientation>(N);
					return;
				}
				case TPagerAccess::TProperty::ButtonSize:
					V.ButtonSize = PagerInt(Value);
					return;
				case TPagerAccess::TProperty::Margin:
					V.Margin = PagerInt(Value);
					return;
				case TPagerAccess::TProperty::AutoScroll:
					V.AutoScroll = std::get<bool>(Value);
					return;
				case TPagerAccess::TProperty::DragScroll:
					V.DragScroll = std::get<bool>(Value);
					return;
			}
			throw std::invalid_argument("Unknown page scroller property.");
		}

		bool PagerEligible(const TPageScroller& C)
		{
			return C.GetMode() == TCreationMode::Runtime && C.HandleAllocated() && TControlInputAccess::Eligible(C);
		}

		void PagerChanged(TWinControl& C)
		{
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		}
	}

	DWORD TPagerAccess::Style(const TPageScroller& C)
	{
		const auto& V = C.Pager_->Values;
		return WS_CLIPCHILDREN | (V.Orientation == TRangeOrientation::Vertical ? PGS_VERT : PGS_HORZ) | (V.AutoScroll ? PGS_AUTOSCROLL : 0) |
			(V.DragScroll ? PGS_DRAGNDROP : 0);
	}

	TPixelSize TPagerAccess::AuthoredExtent(const TWinControl& Child, TDpi Dpi)
	{
		TPixelSize Result{ Child.NativeBounds_.Width, Child.NativeBounds_.Height };
		if (const auto* Geometry = std::get_if<TChildGeometry>(&Child.Geometry_))
		{
			if (Geometry->Width)
				Result.Width = PagerPixels(*Geometry->Width, Dpi);
			if (Geometry->Height)
				Result.Height = PagerPixels(*Geometry->Height, Dpi);
		}
		return Result;
	}

	void TPagerAccess::Restore(TWinControl& Child, HWND Window)
	{
		// A released assignment returns the child to its authored geometry under the pager.
		if (Child.Handle_ != Window)
			return;
		const auto Dpi = *Child.GetWindowDpi();
		TControlAccess::SetViewPixelBounds(Child, MeasuredBounds(Child, ProjectControlGeometry(Child, Child.Geometry_, Dpi)));
	}

	void TPagerAccess::Project(TPageScroller& C)
	{
		const auto S = C.Pager_;
		const auto W = C.Handle_;
		if (!W)
			return;
		const TComponentRef<TPageScroller> Self(C);
		const auto Native = C.NativeGeneration_;
		const auto Revision = S->Revision;
		const auto Current = [&]
		{
			return Self && C.Handle_ == W && C.NativeGeneration_ == Native && C.Pager_ == S && S->Revision == Revision;
		};
		const auto Send = [&](UINT M, WPARAM A = 0, LPARAM B = 0)
		{
			const auto R = CallbackSendMessage(W, M, A, B);
			if (!Current())
				throw std::logic_error("Page scroller native publication was superseded.");
			return R;
		};
		const auto Dpi = *C.GetWindowDpi();
		const auto V = S->Values;
		const auto Button = PagerPixels(V.ButtonSize, Dpi), Border = PagerPixels(V.Margin, Dpi);
		Send(PGM_SETBUTTONSIZE, 0, Button);
		if (static_cast<int>(Send(PGM_GETBUTTONSIZE)) != Button)
			throw std::runtime_error("Native page scroller button size differs from ButtonSize.");
		Send(PGM_SETBORDER, 0, Border);
		if (static_cast<int>(Send(PGM_GETBORDER)) != Border)
			throw std::runtime_error("Native page scroller border differs from Margin.");
		HWND Desired = nullptr;
		if (auto* Child = V.Control.Get(); Child && C.GetMode() == TCreationMode::Runtime && Child->Parent_ == &C && Child->Handle_)
			Desired = Child->Handle_;
		if (Desired == S->AssignedChild)
		{
			// The native pager recalculates from its message queue; the child's WM_SIZE keeps NativeBounds_ in sync.
			if (Desired)
				Send(PGM_RECALCSIZE);
			return;
		}
		const auto Previous = S->AssignedControl;
		const auto PreviousWindow = S->AssignedChild;
		if (PreviousWindow)
			S->Position = PagerLogical(static_cast<int>(Send(PGM_GETPOS)), Dpi);
		// The native pager asks for the child extent while it accepts the child, so the assignment is published first.
		S->AssignedChild = Desired;
		S->AssignedControl = Desired ? V.Control : TComponentRef<TWinControl>{};
		Send(PGM_SETCHILD, 0, reinterpret_cast<LPARAM>(Desired));
		if (Desired)
		{
			Send(PGM_SETPOS, 0, View(C)->Clamp(PagerPixels(S->Position, Dpi)));
			auto& Child = *V.Control.Get();
			if (Child.Handle_ != Desired)
				throw std::logic_error("Page scroller child assignment was superseded.");
			Child.NativeBounds_ = *Child.GetNativeBounds();
		}
		if (auto* Old = Previous.Get(); Old && Old->Parent_ == &C)
			Restore(*Old, PreviousWindow);
	}

	void TPagerAccess::Disposing(TPageScroller& Pager, TControl& C) noexcept
	{
		if (Pager.Pager_->Values.Control.GetIdentity() != C.GetIdentity())
			return;
		const auto Session = Pager.Session_;
		const auto S = Pager.Pager_;
		S->Values.Control = {};
		++S->Revision;
		try
		{
			if (const auto* Native = TControlAccess::Window(C); Native && Native->Handle_ && S->AssignedChild == Native->Handle_ && Pager.Handle_)
			{
				S->AssignedChild = nullptr;
				S->AssignedControl = {};
				CallbackSendMessage(Pager.Handle_, PGM_SETCHILD, 0, 0);
			}
			PagerChanged(Pager);
		}
		catch (...)
		{
			Session->Report(std::current_exception());
		}
	}

	bool TPagerAccess::Message(TPageScroller& C, HWND Window, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		auto* Pager = &C;
		if (C.GetMode() == TCreationMode::Design && (M == PGM_SETCHILD || M == PGM_SETPOS || M == PGM_RECALCSIZE))
		{
			Result = 0;
			return true;
		}
		if (M == WM_DPICHANGED_AFTERPARENT)
		{
			const TComponentRef<TPageScroller> Self(*Pager);
			Result = DefSubclassProc(Window, M, W, L);
			// Button size and border are logical; the native child extent follows the new window DPI.
			if (Self && Pager->Handle_ == Window)
				Project(*Pager);
			return true;
		}
		return false;
	}

	bool TPagerAccess::Notify(TPageScroller& Control, LPARAM L, LRESULT& Result)
	{
		const auto& Header = *reinterpret_cast<const NMHDR*>(L);
		if (Header.code != PGN_CALCSIZE && Header.code != PGN_SCROLL)
			return false;
		auto* Pager = &Control;
		Result = 0;
		const auto S = Pager->Pager_;
		if (Header.code == PGN_CALCSIZE)
		{
			// Layout queries answer regardless of input state: the extent is Control's authored main axis at window DPI.
			auto& Size = *reinterpret_cast<NMPGCALCSIZE*>(L);
			const auto* Child = S->AssignedControl.Get();
			if (!Child || Child->Handle_ != S->AssignedChild)
				return true;
			const auto Extent = AuthoredExtent(*Child, *Pager->GetWindowDpi());
			if (Size.dwFlag == PGF_CALCWIDTH)
				Size.iWidth = Extent.Width;
			else if (Size.dwFlag == PGF_CALCHEIGHT)
				Size.iHeight = Extent.Height;
			return true;
		}
		auto& Scroll = *reinterpret_cast<NMPGSCROLL*>(L);
		if (!PagerEligible(*Pager))
		{
			Scroll.iScroll = 0;
			return true;
		}
		const auto Dpi = *Pager->GetWindowDpi();
		const bool Horizontal = S->Values.Orientation == TRangeOrientation::Horizontal;
		auto Shift = TShiftState::None;
		if (Scroll.fwKeys & PGK_SHIFT)
			Shift = Shift | TShiftState::Shift;
		if (Scroll.fwKeys & PGK_CONTROL)
			Shift = Shift | TShiftState::Control;
		if (Scroll.fwKeys & PGK_MENU)
			Shift = Shift | TShiftState::Alt;
		const auto Direction =
			Scroll.iDir == PGF_SCROLLUP || Scroll.iDir == PGF_SCROLLLEFT ? TPageScrollDirection::Backward : TPageScrollDirection::Forward;
		const auto Proposed = std::max(0, PagerLogical(Scroll.iScroll, Dpi));
		TPageScrollArgs Args{ Shift, Direction, PagerLogical(Horizontal ? Scroll.iXpos : Scroll.iYpos, Dpi), Proposed };
		const TComponentRef<TPageScroller> Self(*Pager);
		const auto Window = Pager->Handle_;
		const auto Native = Pager->NativeGeneration_;
		const auto Session = Pager->Session_;
		try
		{
			ApplicationCallback(
				[&]
				{
					Pager->OnScroll_.Invoke(Args);
				});
		}
		catch (...)
		{
			Scroll.iScroll = 0;
			if (!TCallbackFailureScope::Capture(std::current_exception()))
				Session->Report(std::current_exception());
			return true;
		}
		if (!Self || Pager->Handle_ != Window || Pager->NativeGeneration_ != Native || !PagerEligible(*Pager))
		{
			Scroll.iScroll = 0;
			return true;
		}
		const auto Accepted = std::max(0, Args.Delta);
		if (Accepted != Proposed)
			Scroll.iScroll = PagerPixels(Accepted, Dpi);
		if (Accepted)
			PagerChanged(*Pager);
		return true;
	}

	void TPagerAccess::ValidateGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto Ref = N.GetReference("Control", "PageScrollerControl");
		if (!Ref)
			return;
		const auto& Target = G.Find(*Ref);
		if (!Target.RequireClass("PageScrollerControl").IsA(TWinControl::StaticIdentity()) || !Target.HasParent || Target.Parent != N.Id ||
			std::get<std::int64_t>(Target.GetValue("Align", "PageScrollerControl")) != static_cast<std::int64_t>(TAlign::None))
			throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, "Control", PagerControlRule);
	}

	int TPagerAccess::GetPosition(const TPageScroller& C)
	{
		const auto S = C.Pager_;
		if (!C.Handle_ || !S->AssignedChild)
			return S->Position;
		return PagerLogical(static_cast<int>(SendMessageW(C.Handle_, PGM_GETPOS, 0, 0)), *C.GetWindowDpi());
	}

	void TPagerAccess::SetPosition(TPageScroller& C, int Value)
	{
		C.CheckMutable();
		if (Value < 0)
			throw std::out_of_range("Page scroller position must not be negative.");
		const auto S = C.Pager_;
		if (!C.Handle_ || !S->AssignedChild)
		{
			S->Position = Value;
			return;
		}
		const TComponentRef<TPageScroller> Self(C);
		const auto Window = C.Handle_;
		const auto Native = C.NativeGeneration_;
		const auto Dpi = *C.GetWindowDpi();
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		CallbackSendMessage(Window, PGM_SETPOS, 0, View(C)->Clamp(PagerPixels(Value, Dpi)));
		if (!Self || C.Handle_ != Window || C.NativeGeneration_ != Native || C.Pager_ != S)
			throw std::logic_error("Page scroller position was superseded.");
		S->Position = PagerLogical(static_cast<int>(CallbackSendMessage(Window, PGM_GETPOS)), Dpi);
		if (Self)
			PagerChanged(C);
	}

	struct TPagerAccess::TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TPageScroller> Target;
		std::shared_ptr<TPagerState> Source;
		TPagerValues Before, Values;
		std::uint64_t Revision, Published = 0;
		HWND Window;
		std::uint64_t Native;
		bool Changed, Recreate;

		TWrite(TPageScroller& C, TPagerValues V)
			: Target(C)
			, Source(C.Pager_)
			, Before(Source->Values)
			, Values(std::move(V))
			, Revision(Source->Revision)
			, Window(C.Handle_)
			, Native(C.NativeGeneration_)
			, Changed(!(Before == Values))
			, Recreate(Before.Orientation != Values.Orientation || Before.AutoScroll != Values.AutoScroll || Before.DragScroll != Values.DragScroll)
		{
			if (Revision == UINT64_MAX)
				throw std::overflow_error("The page scroller revision is exhausted.");
			ValidatePagerValues(Values);
			ValidatePagerControl(C, Values.Control);
		}

		bool IsCurrent() const override
		{
			const auto* C = Target.Get();
			return C && C->Pager_ == Source && Source->Revision == Revision && C->Handle_ == Window && C->NativeGeneration_ == Native &&
				PagerControlCurrent(*C, Values.Control);
		}

		void Publish() noexcept override
		{
			if (!Changed)
				return;
			Source->Values = Values;
			Published = ++Source->Revision;
		}

		void Complete() override
		{
			if (!Changed || !Target)
				return;
			const auto Current = [&]
			{
				return Target && Target.Get()->Pager_ == Source && Source->Revision == Published;
			};
			if (!Current())
				throw std::logic_error("The page scroller edit was superseded.");
			auto& C = *Target.Get();
			if (C.Handle_ && Recreate)
				TControlAccess::RecreateHandle(C,
					[&]
					{
						if (!Current())
							throw std::logic_error("Page scroller recreation was superseded.");
					});
			else if (C.Handle_)
				Project(C);
			if (Current())
				PagerChanged(*Target.Get());
		}
	};

	void TPagerAccess::Write(TPageScroller& C, TProperty P, const TPropertyValue& V)
	{
		C.CheckMutable();
		auto Values = C.Pager_->Values;
		AssignPagerValue(Values, P, V);
		TWrite Write(C, std::move(Values));
		if (!Write.IsCurrent())
			throw std::logic_error("Page scroller preparation was superseded.");
		TAccessiblePublicationBatch Publication(C.GetContext());
		Write.Publish();
		Write.Complete();
	}

	std::unique_ptr<TPreparedPropertyWrite> TPagerAccess::Prepare(TComponent& C, TProperty P, const TPropertyValue& V)
	{
		auto& Pager = DescriptorReceiver<TPageScroller>(C);
		auto Values = Pager.Pager_->Values;
		AssignPagerValue(Values, P, V);
		return std::make_unique<TWrite>(Pager, std::move(Values));
	}

	// The native pager resets a position beyond the child extent to 0, so every position write is clamped first.
	int TPagerAccess::TView::Clamp(std::int64_t Pixels) const
	{
		return static_cast<int>(std::clamp<std::int64_t>(Pixels, 0, Last));
	}

	std::optional<TPagerAccess::TView> TPagerAccess::View(const TPageScroller& C)
	{
		const auto S = C.Pager_;
		const auto* Child = S->AssignedControl.Get();
		if (C.GetMode() != TCreationMode::Runtime || !C.Handle_ || !S->AssignedChild || !Child || Child->Handle_ != S->AssignedChild)
			return {};
		RECT Client{}, Content{};
		if (!GetClientRect(C.Handle_, &Client))
			NativeError("Page scroller client");
		if (!GetWindowRect(S->AssignedChild, &Content))
			NativeError("Page scroller content");
		const bool Horizontal = S->Values.Orientation == TRangeOrientation::Horizontal;
		TView Result{ C.Handle_, S->AssignedChild, *C.GetWindowDpi() };
		Result.Position = static_cast<int>(SendMessageW(C.Handle_, PGM_GETPOS, 0, 0));
		Result.View = Horizontal ? Client.right - Client.left : Client.bottom - Client.top;
		Result.Extent = Horizontal ? Content.right - Content.left : Content.bottom - Content.top;
		Result.Last = std::max(0, Result.Extent - Result.View);
		return Result;
	}

	TAccessibleScroll TPagerAccess::AccessibleScroll(const TPageScroller& C)
	{
		C.GetContext().CheckThread();
		TAccessibleScroll Result;
		const auto V = View(C);
		if (!V || !V->Last || V->Extent <= 0)
			return Result;
		const double Percent = std::clamp(100.0 * V->Position / V->Last, 0.0, 100.0);
		const double Size = std::clamp(100.0 * V->View / V->Extent, 0.0, 100.0);
		if (C.Pager_->Values.Orientation == TRangeOrientation::Horizontal)
		{
			Result.HorizontalScrollable = true;
			Result.HorizontalPercent = Percent;
			Result.HorizontalViewSize = Size;
		}
		else
		{
			Result.VerticalScrollable = true;
			Result.VerticalPercent = Percent;
			Result.VerticalViewSize = Size;
		}
		return Result;
	}

	void TPagerAccess::ValidateAccessible(TPageScroller& C, const TAccessibleRequest& R)
	{
		if (R.Part)
			throw std::invalid_argument("Page scrolling requires its root.");
		if (!PagerEligible(C))
			throw std::logic_error("The page scroller cannot accept accessible input.");
		const auto V = View(C);
		const bool Scrollable = V && V->Last > 0;
		const bool Horizontal = C.Pager_->Values.Orientation == TRangeOrientation::Horizontal;
		if (R.Operation == TAccessibleOperation::Scroll)
		{
			const auto* Value = std::get_if<TAccessibleScrollRequest>(&R.Argument);
			if (!Value)
				throw std::invalid_argument("Page scrolling requires amounts.");
			const auto Main = Horizontal ? Value->Horizontal : Value->Vertical, Cross = Horizontal ? Value->Vertical : Value->Horizontal;
			for (const auto Amount : { Main, Cross })
				if (Amount < TAccessibleScrollAmount::LargeDecrement || Amount > TAccessibleScrollAmount::SmallIncrement)
					throw std::invalid_argument("Invalid page scroll amount.");
			if (Cross != TAccessibleScrollAmount::None || (Main != TAccessibleScrollAmount::None && !Scrollable))
				throw std::logic_error("The page scroller axis cannot scroll.");
		}
		else if (R.Operation == TAccessibleOperation::SetScrollPercent)
		{
			const auto* Value = std::get_if<TAccessibleScrollPercent>(&R.Argument);
			if (!Value)
				throw std::invalid_argument("Page scrolling requires percentages.");
			const auto Main = Horizontal ? Value->Horizontal : Value->Vertical, Cross = Horizontal ? Value->Vertical : Value->Horizontal;
			for (const auto Percent : { Main, Cross })
				if (!std::isfinite(Percent) || (Percent != -1 && (Percent < 0 || Percent > 100)))
					throw std::invalid_argument("Invalid page scroll percentage.");
			if (Cross != -1 || (Main != -1 && !Scrollable))
				throw std::logic_error("The page scroller axis cannot scroll.");
		}
		else
			throw std::invalid_argument("Unsupported page scroller accessibility operation.");
	}

	void TPagerAccess::ExecuteAccessible(TPageScroller& C, const TAccessibleRequest& R)
	{
		ValidateAccessible(C, R);
		const auto V = View(C);
		if (!V)
			return;
		const bool Horizontal = C.Pager_->Values.Orientation == TRangeOrientation::Horizontal;
		std::int64_t Target = V->Position;
		if (R.Operation == TAccessibleOperation::Scroll)
		{
			const auto& Amount = std::get<TAccessibleScrollRequest>(R.Argument);
			switch (Horizontal ? Amount.Horizontal : Amount.Vertical)
			{
				case TAccessibleScrollAmount::None:
					return;
				case TAccessibleScrollAmount::SmallDecrement:
					Target -= PagerPixels(ScrollLine, V->Dpi);
					break;
				case TAccessibleScrollAmount::SmallIncrement:
					Target += PagerPixels(ScrollLine, V->Dpi);
					break;
				case TAccessibleScrollAmount::LargeDecrement:
					Target -= std::max(1, V->View);
					break;
				case TAccessibleScrollAmount::LargeIncrement:
					Target += std::max(1, V->View);
					break;
			}
		}
		else
		{
			const auto& Percent = std::get<TAccessibleScrollPercent>(R.Argument);
			const auto Main = Horizontal ? Percent.Horizontal : Percent.Vertical;
			if (Main == -1)
				return;
			Target = std::llround(Main * V->Last / 100.0);
		}
		SetPosition(C, PagerLogical(V->Clamp(Target), V->Dpi));
	}

	std::optional<RECT> TPagerAccess::ScreenBounds(const TControl& C)
	{
		RECT Result{};
		if (const auto* Native = TControlAccess::Window(C))
		{
			if (!Native->Handle_)
				return {};
			if (!GetWindowRect(Native->Handle_, &Result))
				NativeError("Page scroller reveal bounds");
			return Result;
		}
		if (!C.Parent_ || !C.Parent_->Handle_)
			return {};
		POINT Origin{};
		if (!ClientToScreen(C.Parent_->Handle_, &Origin))
			NativeError("Page scroller reveal origin");
		Result = { Origin.x + C.NativeBounds_.Left, Origin.y + C.NativeBounds_.Top, Origin.x + C.NativeBounds_.Left + C.NativeBounds_.Width,
			Origin.y + C.NativeBounds_.Top + C.NativeBounds_.Height };
		return Result;
	}

	void TPagerAccess::Reveal(TPageScroller& Pager, TControl& Target)
	{
		const auto V = View(Pager);
		if (!V || !V->Last)
			return;
		const auto Item = ScreenBounds(Target);
		if (!Item)
			throw std::logic_error("Page scroller reveal requires projected bounds.");
		RECT Content{};
		if (!GetWindowRect(V->Child, &Content))
			NativeError("Page scroller reveal content");
		const bool Horizontal = Pager.Pager_->Values.Orientation == TRangeOrientation::Horizontal;
		// Content moves by the position, so the item offset within Control is independent of the current scroll.
		const auto Start = static_cast<std::int64_t>(Horizontal ? Item->left - Content.left : Item->top - Content.top);
		const auto End = static_cast<std::int64_t>(Horizontal ? Item->right - Content.left : Item->bottom - Content.top);
		std::int64_t Next = V->Position;
		if (Start < V->Position || End - Start >= V->View)
			Next = Start;
		else if (End > static_cast<std::int64_t>(V->Position) + V->View)
			Next = End - V->View;
		Next = V->Clamp(Next);
		if (Next != V->Position)
			SetPosition(Pager, PagerLogical(static_cast<int>(Next), V->Dpi));
	}

	bool TPagerState::Manages(const TControl& Child) const
	{
		return AssignedChild && AssignedControl.GetIdentity() == Child.GetIdentity();
	}

	void TPagerState::Created(TWinControl& C)
	{
		if (Owner.GetHandle() && Values.Control.Get() == &C)
			TPagerAccess::Project(Owner);
	}

	void TPagerState::Releasing(TWinControl& C)
	{
		if (C.GetHandle() && C.GetHandle() == AssignedChild && Owner.GetHandle())
		{
			Position = PagerLogical(static_cast<int>(CallbackSendMessage(Owner.GetHandle(), PGM_GETPOS)), *Owner.GetWindowDpi());
			AssignedChild = nullptr;
			AssignedControl = {};
			CallbackSendMessage(Owner.GetHandle(), PGM_SETCHILD, 0, 0);
		}
	}

	void TPagerState::Detached(TControl& C)
	{
		if (C.GetParent() != &Owner && Values.Control.GetIdentity() == C.GetIdentity())
			Owner.SetControl({});
	}

	void TPagerState::Disposing(TControl& C) noexcept
	{
		TPagerAccess::Disposing(Owner, C);
	}

	void TPagerState::ValidateAlign(const TControl& C, TAlign A) const
	{
		if (A != TAlign::None && Values.Control.GetIdentity() == C.GetIdentity())
			throw std::invalid_argument(PagerControlRule);
	}

	void TPagerState::GeometryChanged(TControl& C)
	{
		if (Manages(C))
			CallbackSendMessage(Owner.GetHandle(), PGM_RECALCSIZE);
	}

	void TPagerState::ValidateScroll(const TAccessibleRequest& R)
	{
		TPagerAccess::ValidateAccessible(Owner, R);
	}

	void TPagerState::Reveal(TControl& C)
	{
		TPagerAccess::Reveal(Owner, C);
	}

}

Detail::TChildViewport* TPageScroller::ChildViewport() const noexcept
{
	return Pager_.get();
}

HWND TPageScroller::CreateWindowHandle(CREATESTRUCTW P)
{
	P.style |= Detail::TPagerAccess::Style(*this);
	return TWinControl::CreateWindowHandle(P);
}

void TPageScroller::NativeHandleCreated()
{
	Detail::TPagerAccess::Project(*this);
}

void TPageScroller::NativeHandleReleasing()
{
	if (GetHandle() && Pager_->AssignedChild)
	{
		Pager_->Position = Detail::PagerLogical(static_cast<int>(Detail::CallbackSendMessage(GetHandle(), PGM_GETPOS)), *GetWindowDpi());
		Pager_->AssignedChild = nullptr;
		Pager_->AssignedControl = {};
	}
}

TPageScroller::TPageScroller(TConstructionKey K)
	: TWinControl(K, TNativeKind::PageScroller, TConstructionModes::RuntimeAndDesign)
	, Pager_(std::make_shared<Detail::TPagerState>(*this))
	, OnScroll_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 150, 45 });
}

TComponentRef<TWinControl> TPageScroller::GetControl() const
{
	GetContext().CheckThread();
	return Pager_->Values.Control;
}

void TPageScroller::SetControl(TComponentRef<TWinControl> V)
{
	TDispatchScope Scope(GetContext());
	Detail::TPagerAccess::Write(*this, Detail::TPagerAccess::TProperty::Control, TComponentRef<TComponent>(V));
}

TRangeOrientation TPageScroller::GetOrientation() const
{
	GetContext().CheckThread();
	return Pager_->Values.Orientation;
}

void TPageScroller::SetOrientation(TRangeOrientation V)
{
	TDispatchScope Scope(GetContext());
	Detail::TPagerAccess::Write(*this, Detail::TPagerAccess::TProperty::Orientation, static_cast<std::int64_t>(V));
}

int TPageScroller::GetButtonSize() const
{
	GetContext().CheckThread();
	return Pager_->Values.ButtonSize;
}

void TPageScroller::SetButtonSize(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TPagerAccess::Write(*this, Detail::TPagerAccess::TProperty::ButtonSize, static_cast<std::int64_t>(V));
}

int TPageScroller::GetMargin() const
{
	GetContext().CheckThread();
	return Pager_->Values.Margin;
}

void TPageScroller::SetMargin(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TPagerAccess::Write(*this, Detail::TPagerAccess::TProperty::Margin, static_cast<std::int64_t>(V));
}

bool TPageScroller::GetAutoScroll() const
{
	GetContext().CheckThread();
	return Pager_->Values.AutoScroll;
}

void TPageScroller::SetAutoScroll(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TPagerAccess::Write(*this, Detail::TPagerAccess::TProperty::AutoScroll, V);
}

bool TPageScroller::GetDragScroll() const
{
	GetContext().CheckThread();
	return Pager_->Values.DragScroll;
}

void TPageScroller::SetDragScroll(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TPagerAccess::Write(*this, Detail::TPagerAccess::TProperty::DragScroll, V);
}

int TPageScroller::GetPosition() const
{
	GetContext().CheckThread();
	return Detail::TPagerAccess::GetPosition(*this);
}

void TPageScroller::SetPosition(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TPagerAccess::SetPosition(*this, V);
}

TEvent<TPageScrollArgs&>& TPageScroller::GetOnScroll() noexcept
{
	return OnScroll_;
}

std::optional<TContentColorDefaults> TPageScroller::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

void TPageScroller::ApplyNativeContentColors(const Detail::TNativeContentColors& View)
{
	const TComponentRef<TPageScroller> Self(*this);
	const auto Mode = Detail::TNativeContentAccess::DeliveryMode(*this, View);
	Detail::TNativeContentAccess::SendColor(*this, View, PGM_SETBKCOLOR, View.Background->GetProjection().Color);
	(void)Detail::TNativeContentAccess::DeliveryCurrent(
		Self && Detail::TNativeContentAccess::Current(*Self.Get(), View), Mode, "Page scroller color delivery was superseded.");
}

const TClassIdentity& TPageScroller::StaticIdentity()
{
	static const TClassIdentity I("TPageScroller", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, true, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 45 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputEnter | Dcl::Detail::InputExit |
				Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TPageScroller::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using P = Detail::TPagerAccess::TProperty;
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TPageScroller>(C);
		};
		const std::array OrientationChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Horizontal" }, TPropertyChoice{ std::int64_t{ 1 }, L"Vertical" } };
		const std::array Own{ TPropertyDescriptor(
								  "Control", TValueKind::ComponentReference,
								  +[](const TComponent& C) -> TPropertyValue
								  {
									  return TComponentRef<TComponent>(Detail::DescriptorReceiver<TPageScroller>(C).GetControl());
								  },
								  +[](TComponent& C, const TPropertyValue& V)
								  {
									  Detail::TPagerAccess::Write(Detail::DescriptorReceiver<TPageScroller>(C), P::Control, V);
								  },
								  &TWinControl::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
								  L"Direct native child with Align None that the pager scrolls; other children lay out normally.",
								  std::span<const TPropertyChoice>{}, TReferenceLoadPhase::Attachments, nullptr,
								  +[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
								  {
									  return Detail::TPagerAccess::Prepare(C, P::Control, V[0]);
								  },
								  std::make_shared<const Detail::TChildAdoptionRole>(), TReferenceDeletion::Clear)
								  .WithCategory(TPropertyCategory::Layout),
			TPropertyDescriptor(
				"Orientation", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TPageScroller>(C).GetOrientation());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TPagerAccess::Write(Detail::DescriptorReceiver<TPageScroller>(C), P::Orientation, V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = std::get<std::int64_t>(V);
					if (N < 0 || N > 1)
						throw std::invalid_argument("Unknown page scroller orientation.");
				},
				nullptr, Receiver, L"Scrolling axis; changing it recreates the window.", OrientationChoices, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TPagerAccess::Prepare(C, P::Orientation, V[0]);
				})
				.WithCategory(TPropertyCategory::Layout),
			TPropertyDescriptor(
				"ButtonSize", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TPageScroller>(C).GetButtonSize());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TPagerAccess::Write(Detail::DescriptorReceiver<TPageScroller>(C), P::ButtonSize, V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = std::get<std::int64_t>(V);
					if (N < Detail::PagerMinimumButton || N > INT_MAX)
						throw std::out_of_range("Page scroller buttons must be at least 12 logical units.");
				},
				nullptr, Receiver, L"Logical size of the scroll buttons; the native minimum is 12 pixels.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TPagerAccess::Prepare(C, P::ButtonSize, V[0]);
				})
				.WithCategory(TPropertyCategory::Layout),
			TPropertyDescriptor(
				"Margin", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TPageScroller>(C).GetMargin());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TPagerAccess::Write(Detail::DescriptorReceiver<TPageScroller>(C), P::Margin, V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = std::get<std::int64_t>(V);
					if (N < 0 || N > INT_MAX)
						throw std::out_of_range("Page scroller margin must not be negative.");
				},
				nullptr, Receiver, L"Logical border between the pager edge and Control.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TPagerAccess::Prepare(C, P::Margin, V[0]);
				})
				.WithCategory(TPropertyCategory::Layout),
			TPropertyDescriptor(
				"AutoScroll", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TPageScroller>(C).GetAutoScroll();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TPagerAccess::Write(Detail::DescriptorReceiver<TPageScroller>(C), P::AutoScroll, V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
				L"Scroll while the pointer rests over a button; changing it recreates the window.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TPagerAccess::Prepare(C, P::AutoScroll, V[0]);
				})
				.WithCategory(TPropertyCategory::Layout),
			TPropertyDescriptor(
				"DragScroll", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TPageScroller>(C).GetDragScroll();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TPagerAccess::Write(Detail::DescriptorReceiver<TPageScroller>(C), P::DragScroll, V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
				L"Scroll while a drag operation hovers over a button; changing it recreates the window.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TPagerAccess::Prepare(C, P::DragScroll, V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 7> OwnDefaults{ { { "Control", TComponentRef<TComponent>{} },
			{ "Orientation", static_cast<std::int64_t>(TRangeOrientation::Horizontal) }, { "ButtonSize", std::int64_t{ 12 } },
			{ "Margin", std::int64_t{ 0 } }, { "AutoScroll", false }, { "DragScroll", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 45 } } } } };
		const std::array Events{ MakeEvent<TPageScroller, &TPageScroller::GetOnScroll>("OnScroll",
			L"Before a native scroll step on the orientation axis. Read Shift, Direction and Previous; change Delta to adjust the step, or set it to zero to veto.")
				.WithCategory(TPropertyCategory::Layout) };
		auto Colors = MakeContentColorMetadata(ColorDefaults_);
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TPageScroller,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown |
					Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, true, false }, nullptr,
			nullptr, Detail::TPagerAccess::ValidateGraph, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TPageScroller::GetClassIdentity() const
{
	return StaticIdentity();
}

bool TPageScroller::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TPagerAccess::Message(*this, GetHandle(), Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TPageScroller::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && Detail::TPagerAccess::Notify(*this, LParam, Result))
		return true;
	return TWinControl::ReflectedQuery(Message, WParam, LParam, Result);
}
