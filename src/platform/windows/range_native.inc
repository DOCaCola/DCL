namespace Detail
{
	namespace
	{
		bool RangeEligible(const TWinControl& C)
		{
			if (!C.IsApplicationReady() || !C.HandleAllocated() || !C.GetEnabled() || !IsWindowEnabled(C.GetHandle()) || !C.GetVisible() ||
				!TNativeAccessibilityAccess::InputAllowed(C))
				return false;
			for (auto* P = C.GetParent(); P; P = P->GetParent())
				if (!P->GetEnabled() || (P->HandleAllocated() && !IsWindowEnabled(P->GetHandle())))
					return false;
			return true;
		}

		void RangeChanged(TWinControl& C)
		{
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		}

		TOOLINFOW TrackTool(HWND Window)
		{
			TOOLINFOW Tool{ sizeof(Tool) };
			Tool.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE | TTF_CENTERTIP;
			Tool.hwnd = Window;
			Tool.uId = reinterpret_cast<UINT_PTR>(Window);
			Tool.lpszText = LPSTR_TEXTCALLBACKW;
			return Tool;
		}

		int ThumbPixels(const TWinControl& Control, int Length)
		{
			return LogicalToPixels(TLogicalSize{ Length, 0 }, *Control.GetWindowDpi()).Width;
		}

		void SetTrackTip(HWND Window, TTrackBarPositionToolTip Side)
		{
			const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
			auto Tip = reinterpret_cast<HWND>(SendMessageW(Window, TBM_GETTOOLTIPS, 0, 0));
			if (Side == TTrackBarPositionToolTip::None)
			{
				if (Tip)
				{
					SendMessageW(Window, TBM_SETTOOLTIPS, 0, 0);
					SetWindowLongPtrW(Window, GWL_STYLE, Style & ~TBS_TOOLTIPS);
					DestroyWindow(Tip);
				}
				return;
			}
			if (!Tip)
			{
				Tip = CreateWindowExW(0, TOOLTIPS_CLASSW, nullptr, WS_POPUP | WS_CLIPSIBLINGS, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
					CW_USEDEFAULT, Window, nullptr, GetModuleHandleW(nullptr), nullptr);
				if (!Tip)
					NativeError("CreateWindowExW trackbar position tip");
				auto Tool = TrackTool(Window);
				if (!SendMessageW(Tip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&Tool)))
				{
					DestroyWindow(Tip);
					throw std::runtime_error("The trackbar position tip could not register its thumb.");
				}
				ApplyWindowColorMode(Tip);
				SetWindowLongPtrW(Window, GWL_STYLE, Style | TBS_TOOLTIPS);
				SendMessageW(Window, TBM_SETTOOLTIPS, reinterpret_cast<WPARAM>(Tip), 0);
			}
			AttachPassiveTip(Tip);
			constexpr std::array Sides{ TBTS_TOP, TBTS_LEFT, TBTS_BOTTOM, TBTS_RIGHT };
			SendMessageW(Window, TBM_SETTIPSIDE, Sides[static_cast<std::size_t>(Side) - 1], 0);
		}

		void TrackKeyTip(HWND Window, TTrackBarPositionToolTip Side, bool Show)
		{
			const auto Tip = reinterpret_cast<HWND>(SendMessageW(Window, TBM_GETTOOLTIPS, 0, 0));
			if (!Tip)
				return;
			auto Tool = TrackTool(Window);
			if (Show)
			{
				RECT Thumb{}, Bounds{};
				SendMessageW(Window, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&Thumb));
				MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&Thumb), 2);
				GetWindowRect(Window, &Bounds);
				const auto Size = SendMessageW(Tip, TTM_GETBUBBLESIZE, 0, reinterpret_cast<LPARAM>(&Tool));
				POINT Point{ (Thumb.left + Thumb.right) / 2, (Thumb.top + Thumb.bottom) / 2 };
				switch (Side)
				{
					case TTrackBarPositionToolTip::Top:
						Point.y = Bounds.top - (HIWORD(Size) + 1) / 2;
						break;
					case TTrackBarPositionToolTip::Bottom:
						Point.y = Bounds.bottom + (HIWORD(Size) + 1) / 2;
						break;
					case TTrackBarPositionToolTip::Left:
						Point.x = Bounds.left - (LOWORD(Size) + 1) / 2;
						break;
					case TTrackBarPositionToolTip::Right:
						Point.x = Bounds.right + (LOWORD(Size) + 1) / 2;
						break;
					case TTrackBarPositionToolTip::None:
						return;
				}
				SendMessageW(Tip, TTM_TRACKPOSITION, 0, MAKELPARAM(Point.x, Point.y));
				SendMessageW(Tip, TTM_UPDATE, 0, 0);
			}
			SendMessageW(Tip, TTM_TRACKACTIVATE, Show, reinterpret_cast<LPARAM>(&Tool));
		}

		std::wstring FormatSpin(int Value, bool Thousands)
		{
			return FormatSpinValue(std::to_wstring(Value), 0, Thousands);
		}

		std::optional<int> ParseSpin(std::wstring_view Text, bool Thousands)
		{
			const auto Parsed = SpinIntegerDigits(Text, Thousands ? LocaleText(LOCALE_STHOUSAND) : std::wstring{});
			if (!Parsed)
				return {};
			const auto& Digits = *Parsed;
			std::int64_t Value = 0;
			std::size_t I = (Digits[0] == L'-' || Digits[0] == L'+') ? 1 : 0;
			const bool Negative = Digits[0] == L'-';
			for (; I < Digits.size(); ++I)
			{
				Value = Value * 10 + (Digits[I] - L'0');
				if (Value > static_cast<std::int64_t>(INT_MAX) + (Negative ? 1 : 0))
					return {};
			}
			return static_cast<int>(Negative ? -Value : Value);
		}

		bool SpinBuddyDisplay(TTextEdit& Edit, const std::wstring& Text)
		{
			const auto S = TWidgetAccess::State(Edit);
			if (S->Draft == Text)
				return false;
			const auto Window = Edit.GetHandle();
			const auto Self = TComponentRef<TTextEdit>(Edit);
			std::wstring Draft = Text, Projection = Text, Verify(Window ? Text.size() + 1 : 0, L'\0');
			TWidgetMutation Mutation(S);
			TWidgetAccess::Advance(*S);
			const auto Generation = S->Generation;
			TWidgetSuppression Quiet(S);
			S->Draft.swap(Draft);
			S->Selection = {};
			S->Composing = false;
			S->Limited = false;
			S->OperationLimited = false;
			S->CompositionLimited = false;
			S->CompositionChanged = false;
			try
			{
				TWidgetAccess::Purge(S, Window, Generation);
				if (Window)
					TWidgetAccess::ProjectTextContent(Edit, Projection, Verify);
				Mutation.Require(Edit.IsConstructionComplete());
				TWidgetAccess::Require(S, Generation, Window);
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					TWidgetAccess::RemoveInconsistent(S, Generation);
				throw;
			}
			if (Self)
				RangeChanged(Edit);
			return true;
		}

		bool AssociateCurrent(const TWinControl& Spin, TComponentRef<TTextEdit> Ref)
		{
			if (!Ref.GetIdentity())
				return true;
			auto* Edit = Ref.Get();
			if (!Edit || &Edit->GetContext() != &Spin.GetContext() || Edit->GetParent() != Spin.GetParent() || Edit->GetMultiline())
				return false;
			if (const auto* Parent = Spin.GetParent())
				for (std::size_t I = 0; I < Parent->GetControlCount(); ++I)
					if (const auto* Other = TRangeAccess::Spin(Parent->GetControl(I));
						Other && Other != &Spin && Other->GetAssociate().GetIdentity() == Ref.GetIdentity())
						return false;
			return true;
		}

		void ValidateAssociate(const TUpDown& Spin, TComponentRef<TTextEdit> Ref)
		{
			if (!AssociateCurrent(Spin, Ref))
				throw std::invalid_argument("Associate requires one live single-line TextEdit in the same context and visual parent.");
		}
	}

	// Only positions a pixel apart can produce distinct ticks. Round up to
	// a multiple of the requested frequency so ticks stay on its lattice.
	int TrackTickSpacing(HWND Window, const TRangeValues& V)
	{
		RECT Client{};
		GetClientRect(Window, &Client);
		const auto Pixels = (std::max)(1L, V.Orientation == TRangeOrientation::Vertical ? Client.bottom : Client.right);
		const auto Extent = static_cast<std::int64_t>(V.Max) - V.Min;
		const auto Minimum = (Extent + Pixels - 1) / Pixels;
		const auto Multiple = (std::max<std::int64_t>)(1, (Minimum + V.Frequency - 1) / V.Frequency);
		return static_cast<int>((std::min<std::int64_t>)(INT_MAX, Multiple * V.Frequency));
	}

	DWORD TRangeAccess::Style(const TWinControl& C)
	{
		const auto S = State(C);
		const auto& V = S->Values;
		if (S->Kind == TRangeKind::Track)
		{
			DWORD Style = TBS_FIXEDLENGTH;
			if (!V.SliderVisible)
				Style |= TBS_NOTHUMB;
			Style |= V.Orientation == TRangeOrientation::Vertical ? TBS_VERT : TBS_HORZ;
			Style |= V.TickStyle == TTrackBarTickStyle::None ? TBS_NOTICKS : V.TickStyle == TTrackBarTickStyle::Auto ? TBS_AUTOTICKS : 0;
			if (V.PositionToolTip != TTrackBarPositionToolTip::None)
				Style |= TBS_TOOLTIPS;
			Style |= V.TickMarks == TTrackBarTickMarks::Both ? TBS_BOTH : V.TickMarks == TTrackBarTickMarks::TopLeft ? TBS_TOP : 0;
			if (V.ShowSelRange)
				Style |= TBS_ENABLESELRANGE;
			return Style;
		}
		if (S->Kind == TRangeKind::Progress)
			return (V.Orientation == TRangeOrientation::Vertical ? PBS_VERTICAL : 0) | (V.Smooth ? PBS_SMOOTH : 0) | (V.Marquee ? PBS_MARQUEE : 0);
		if (S->Kind == TRangeKind::Scroll)
			return (V.Kind == TScrollBarKind::Vertical ? SBS_VERT : SBS_HORZ);
		return (V.Orientation == TRangeOrientation::Horizontal ? UDS_HORZ : 0) | (V.Wrap ? UDS_WRAP : 0) | (V.ArrowKeys ? UDS_ARROWKEYS : 0) |
			(V.Thousands ? 0 : UDS_NOTHOUSANDS);
	}

	void TRangeAccess::Project(TWinControl& C, const TRangeValues* Previous)
	{
		const auto S = State(C);
		const auto W = C.Handle_;
		if (!S || !W)
			return;
		const auto Widget = C.Widget_;
		const auto Generation = Widget->Generation, Native = C.NativeGeneration_;
		const auto Self = TComponentRef<TWinControl>(C);
		const auto Send = [&](UINT M, WPARAM A = 0, LPARAM B = 0)
		{
			const auto R = CallbackSendMessage(W, M, A, B);
			TWidgetAccess::Require(Widget, Generation, W);
			if (!Self || C.NativeGeneration_ != Native || State(C) != S)
				throw std::logic_error("Range native publication was superseded.");
			return R;
		};
		const auto V = S->Values;
		TWidgetSuppression Quiet(Widget);
		if (S->Kind == TRangeKind::Track)
		{
			if (!Previous || Previous->ThumbLength != V.ThumbLength)
				Send(TBM_SETTHUMBLENGTH, ThumbPixels(C, V.ThumbLength));
			if (!Previous || Previous->PositionToolTip != V.PositionToolTip)
				SetTrackTip(W, V.PositionToolTip);
			const bool Bounds = !Previous || Previous->Min != V.Min || Previous->Max != V.Max;
			if (V.TickStyle == TTrackBarTickStyle::Auto && Bounds)
				Send(TBM_SETTICFREQ, INT_MAX);
			if (!Previous || Previous->Min != V.Min)
				Send(TBM_SETRANGEMIN, FALSE, V.Min);
			if (!Previous || Previous->Max != V.Max)
				Send(TBM_SETRANGEMAX, FALSE, V.Max);
			if (!Previous || Previous->LineSize != V.LineSize)
				Send(TBM_SETLINESIZE, 0, V.LineSize);
			if (!Previous || Previous->PageSize != V.PageSize)
				Send(TBM_SETPAGESIZE, 0, V.PageSize);
			if (V.TickStyle == TTrackBarTickStyle::Auto && (Bounds || Previous->Frequency != V.Frequency))
				Send(TBM_SETTICFREQ, TrackTickSpacing(W, V));
			if (V.TickStyle == TTrackBarTickStyle::None && !Previous)
				Send(TBM_CLEARTICS, FALSE);
			if (!Previous || Previous->SelStart != V.SelStart)
				Send(TBM_SETSELSTART, FALSE, V.SelStart);
			if (!Previous || Previous->SelEnd != V.SelEnd)
				Send(TBM_SETSELEND, FALSE, V.SelEnd);
			if (!Previous || Send(TBM_GETPOS) != S->Current || Previous->Min != V.Min || Previous->Max != V.Max || Previous->SelStart != V.SelStart ||
				Previous->SelEnd != V.SelEnd)
				Send(TBM_SETPOS, TRUE, S->Current);
			if (Send(TBM_GETPOS) != S->Current)
				throw std::runtime_error("Native TrackBar position differs from its current value.");
		}
		else if (S->Kind == TRangeKind::Progress)
		{
			const bool MarqueeWindow = (GetWindowLongPtrW(W, GWL_STYLE) & PBS_MARQUEE) != 0;
			Send(PBM_SETRANGE32, V.Min, V.Max);
			Send(PBM_SETSTEP, V.Step);
			if (!MarqueeWindow)
				Send(PBM_SETPOS, S->Current);
			const auto NativeState = V.State == TProgressBarState::Error ? PBST_ERROR
				: V.State == TProgressBarState::Paused                   ? PBST_PAUSED
																		 : PBST_NORMAL;
			Send(PBM_SETSTATE, NativeState);
			if (MarqueeWindow)
				Send(PBM_SETMARQUEE, V.Marquee && C.GetMode() == TCreationMode::Runtime && IsWindowVisible(W), V.MarqueeInterval);
			if (!MarqueeWindow && static_cast<int>(Send(PBM_GETPOS)) != S->Current)
				throw std::runtime_error("Native ProgressBar position differs from its current value.");
		}
		else if (S->Kind == TRangeKind::Scroll)
		{
			SCROLLINFO Info{ sizeof(Info), SIF_RANGE | SIF_PAGE | SIF_POS, V.Min, V.Max, static_cast<UINT>(V.PageSize), S->Current };
			Send(SBM_SETSCROLLINFO, TRUE, reinterpret_cast<LPARAM>(&Info));
			SCROLLINFO Read{ sizeof(Read), SIF_RANGE | SIF_PAGE | SIF_POS };
			if (!Send(SBM_GETSCROLLINFO, 0, reinterpret_cast<LPARAM>(&Read)))
				NativeError("SBM_GETSCROLLINFO scroll bar state");
			if (Read.nMin != V.Min || Read.nMax != V.Max || Read.nPage != static_cast<UINT>(V.PageSize) || Read.nPos != S->Current)
				throw std::runtime_error("Native ScrollBar state differs from the published tuple.");
		}
		else
		{
			Send(UDM_SETRANGE32, V.Min, V.Max);
			Send(UDM_SETPOS32, 0, S->Current);
			UDACCEL Acceleration{ 0, 1 };
			Send(UDM_SETACCEL, 1, reinterpret_cast<LPARAM>(&Acceleration));
			const auto Buddy = V.Associate;
			HWND BuddyWindow = nullptr;
			if (Buddy && Buddy.Get()->HandleAllocated() && Buddy.Get()->GetParent() == C.GetParent() && C.GetMode() == TCreationMode::Runtime &&
				C.GetEnabled() && Buddy.Get()->GetEnabled() && !Buddy.Get()->GetReadOnly())
				BuddyWindow = Buddy.Get()->GetHandle();
			// Reassigning an unchanged buddy repositions the up-down and repaints its parent.
			if (reinterpret_cast<HWND>(Send(UDM_GETBUDDY)) != BuddyWindow)
				AssignBuddy(static_cast<TUpDown&>(C), BuddyWindow);
			TWidgetAccess::Require(Widget, Generation, W);
			if (!Self || C.NativeGeneration_ != Native || State(C) != S)
				throw std::logic_error("Range native publication was superseded.");
			if (reinterpret_cast<HWND>(Send(UDM_GETBUDDY)) != BuddyWindow)
				throw std::runtime_error("Native UpDown buddy differs from the explicit association.");
			int Minimum = 0, Maximum = 0;
			Send(UDM_GETRANGE32, reinterpret_cast<WPARAM>(&Minimum), reinterpret_cast<LPARAM>(&Maximum));
			if (Minimum != V.Min || Maximum != V.Max)
				throw std::runtime_error("Native UpDown bounds differ from the published tuple.");
		}
	}

	void TRangeAccess::AssignBuddy(TUpDown& Spin, HWND Buddy)
	{
		// Assigning the buddy resizes a vertical up-down to the system arrow width; the assigned size stays authoritative.
		const auto W = Spin.Handle_;
		const TComponentRef<TWinControl> Self(Spin);
		RECT Assigned{};
		if (!GetWindowRect(W, &Assigned))
			NativeError("GetWindowRect up-down bounds");

		struct TBoundsWork
		{
			const TComponentRef<TWinControl>& Control;
			bool Previous;

			~TBoundsWork()
			{
				if (auto* P = Control.Get())
					P->ApplyingBounds_ = Previous;
			}
		} BoundsWork{ Self, Spin.ApplyingBounds_ };

		Spin.ApplyingBounds_ = true;
		CallbackSendMessage(W, UDM_SETBUDDY, reinterpret_cast<WPARAM>(Buddy), 0);
		if (!Self || Spin.Handle_ != W)
			throw std::logic_error("Up-down buddy assignment was superseded.");
		if (!CallbackNative(
				[&]
				{
					return SetWindowPos(
						W, nullptr, 0, 0, Assigned.right - Assigned.left, Assigned.bottom - Assigned.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
				}))
			NativeError("SetWindowPos up-down bounds");
	}

	namespace
	{
		std::vector<TComponentRef<TUpDown>> SpinsIn(const TWinControl* Parent)
		{
			std::vector<TComponentRef<TUpDown>> Result;
			if (Parent)
				for (std::size_t I = 0; I < Parent->GetControlCount(); ++I)
					if (auto* Spin = TRangeAccess::Spin(Parent->GetControl(I)))
						Result.emplace_back(*Spin);
			return Result;
		}

		std::vector<TComponentRef<TUpDown>> ParentSpins(const TControl& C)
		{
			return SpinsIn(C.GetParent());
		}
	}

	void TRangeAccess::Created(TWinControl& C)
	{
		const auto Self = TComponentRef<TWinControl>(C);
		if (const auto S = State(C))
		{
			Project(C);
			if (Self && S->Kind == TRangeKind::Spin && C.GetMode() == TCreationMode::Runtime)
				if (const auto Buddy = S->Values.Associate; Buddy && AssociateCurrent(C, Buddy))
					SpinBuddyDisplay(*Buddy.Get(), FormatSpin(S->Current, S->Values.Thousands));
			// The progress class discards the creation window name, so the caption is assigned after creation.
			if (Self && S->Kind == TRangeKind::Progress)
				C.ApplyCaption(C.EffectiveCaption());
		}
		if (!Self)
			return;
		for (const auto& Ref : ParentSpins(C))
			if (auto* Spin = Ref.Get(); Spin && Spin != &C && Spin->GetAssociate().Get() == &C)
			{
				TWidgetAccess::Advance(*Spin->Widget_);
				TWidgetAccess::Purge(Spin->Widget_, Spin->Handle_, Spin->Widget_->Generation);
				Project(*Spin);
			}
	}

	void TRangeAccess::Releasing(TWinControl& C)
	{
		if (!C.HandleAllocated())
			return;
		const auto Identity = C.GetIdentity();
		const auto Refs = ParentSpins(C);
		for (const auto& Ref : Refs)
			if (auto* Spin = Ref.Get(); Spin && Spin->HandleAllocated() && (Spin == &C || Spin->GetAssociate().GetIdentity() == Identity))
			{
				const auto Widget = Spin->Widget_;
				if (Spin != &C)
				{
					TWidgetAccess::Advance(*Widget);
					TWidgetAccess::Purge(Widget, Spin->GetHandle(), Widget->Generation);
				}
				TWidgetSuppression Quiet(Widget);
				AssignBuddy(*Spin, nullptr);
			}
	}

	void TRangeAccess::ChangedParent(TControl& C, TWinControl* OldParent)
	{
		if (auto* Spin = TRangeAccess::Spin(C))
		{
			const auto Buddy = Spin->GetAssociate();
			if (Buddy.GetIdentity() && (!Buddy || Buddy.Get()->GetParent() != C.GetParent()))
				Spin->SetAssociate({});
		}
		for (const auto& Ref : SpinsIn(OldParent))
			if (auto* Spin = Ref.Get(); Spin && Spin->GetAssociate().GetIdentity() == C.GetIdentity() && C.GetParent() != Spin->GetParent())
				Spin->SetAssociate({});
	}

	void TRangeAccess::EligibilityChanged(TControl& C)
	{
		const auto Self = TComponentRef<TControl>(C);
		if (auto* Native = C.WindowControl(); Native && State(*Native))
		{
			TWidgetAccess::Advance(*Native->Widget_);
			TWidgetAccess::Purge(Native->Widget_, Native->Handle_, Native->Widget_->Generation);
			Project(*Native);
		}
		if (!Self)
			return;
		for (const auto& Ref : ParentSpins(C))
			if (auto* Spin = Ref.Get(); Spin && Spin != &C && Spin->GetAssociate().Get() == &C)
			{
				TWidgetAccess::Advance(*Spin->Widget_);
				TWidgetAccess::Purge(Spin->Widget_, Spin->Handle_, Spin->Widget_->Generation);
				Project(*Spin);
			}
		if (auto* Parent = Self ? Self.Get()->WindowControl() : nullptr)
		{
			std::vector<TComponentRef<TControl>> Children;
			Children.reserve(Parent->GetControlCount());
			for (std::size_t I = 0; I < Parent->GetControlCount(); ++I)
				Children.emplace_back(Parent->GetControl(I));
			for (const auto& Child : Children)
				if (Child)
					EligibilityChanged(*Child.Get());
		}
	}

	void TRangeAccess::DraftChanged(TWinControl& C)
	{
		for (const auto& Ref : ParentSpins(C))
			if (auto* Spin = Ref.Get(); Spin && Spin->GetAssociate().GetIdentity() == C.GetIdentity())
			{
				TWidgetAccess::Advance(*Spin->Widget_);
				TWidgetAccess::Purge(Spin->Widget_, Spin->Handle_, Spin->Widget_->Generation);
			}
	}

	void TRangeAccess::ValidateEditStyle(const TTextEdit& C, bool Multiline)
	{
		if (Multiline)
			for (const auto& Ref : ParentSpins(C))
				if (Ref && Ref.Get()->GetAssociate().GetIdentity() == C.GetIdentity())
					throw std::invalid_argument("A spin-associated TextEdit must remain single-line.");
	}

	bool TRangeAccess::HasRangeValue(const TWinControl& C)
	{
		return C.GetMode() == TCreationMode::Runtime && !State(C)->Values.Marquee;
	}

	void TRangeAccess::ReadRange(const TWinControl& C, TAccessibleSnapshot& Snapshot)
	{
		const auto S = State(C);
		const auto& V = S->Values;
		const bool Horizontal = S->Kind == TRangeKind::Scroll ? V.Kind == TScrollBarKind::Horizontal : V.Orientation == TRangeOrientation::Horizontal;
		Snapshot.Orientation = Horizontal ? TAccessibleOrientation::Horizontal : TAccessibleOrientation::Vertical;
		if (!HasRangeValue(C))
			return;
		TAccessibleRange Range{ static_cast<double>(S->Current), static_cast<double>(V.Min), static_cast<double>(PositionLimit(V, S->Kind)), 0, 0,
			!Snapshot.Enabled || S->Kind == TRangeKind::Progress };
		if (S->Kind == TRangeKind::Scroll)
		{
			Range.SmallChange = V.SmallChange;
			Range.LargeChange = V.LargeChange;
		}
		else if (S->Kind == TRangeKind::Track)
		{
			Range.SmallChange = V.LineSize;
			Range.LargeChange = V.PageSize;
		}
		else if (S->Kind == TRangeKind::Spin)
		{
			Range.SmallChange = V.Increment;
			Range.ReadOnly = Range.ReadOnly || (V.Associate && V.Associate.Get()->GetReadOnly());
		}
		Snapshot.Range = Range;
	}

	void TRangeAccess::Input(TWinControl& C, int Position, bool Notify)
	{
		C.CheckMutable();
		const auto S = State(C);
		if (S->Kind == TRangeKind::Progress || !RangeEligible(C))
			throw std::logic_error("The range cannot accept input.");
		if (Position < S->Values.Min || Position > PositionLimit(S->Values, S->Kind))
			throw std::out_of_range("Input position is outside the range.");
		if (S->Current == Position)
			return;
		const auto Self = TComponentRef<TWinControl>(C);
		const auto Widget = C.Widget_;
		TWidgetAccess::Advance(*Widget);
		const auto Generation = Widget->Generation;
		const auto Source = TNativeAccessibilityAccess::CaptureSource(C);
		S->Current = Position;
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		try
		{
			Project(C, &S->Values);
		}
		catch (...)
		{
			TWidgetAccess::RemoveInconsistent(Widget, Generation);
			throw;
		}
		if (!Self || Widget->Generation != Generation || !TNativeAccessibilityAccess::SourceCurrent(Source))
			return;
		RangeChanged(C);
		if (!Self || Widget->Generation != Generation || !TNativeAccessibilityAccess::SourceCurrent(Source))
			return;
		if (S->Kind == TRangeKind::Spin)
		{
			const auto Buddy = S->Values.Associate;
			if (Buddy)
			{
				const auto Text = FormatSpin(Position, S->Values.Thousands);
				const bool Changed = SpinBuddyDisplay(*Buddy.Get(), Text);
				if (Notify && Changed && Buddy)
					TWidgetAccess::EditChanged(*Buddy.Get(), false);
			}
			return;
		}
		if (S->Kind == TRangeKind::Scroll)
		{
			if (Notify)
				ApplicationCallback(
					[&]
					{
						static_cast<TScrollBar&>(C).OnChange_.Invoke();
					});
			return;
		}
		if (Notify)
			ApplicationCallback(
				[&]
				{
					static_cast<TTrackBar&>(C).OnChange_.Invoke();
				});
	}

	void TRangeAccess::Scroll(TScrollBar& C, TScrollCode Code, int TrackPosition)
	{
		C.CheckMutable();
		if (!RangeEligible(C))
			return;
		const auto S = C.Range_;
		const auto V = S->Values;
		const auto Widget = C.Widget_;
		const TComponentRef<TScrollBar> Self(C);
		const auto Window = C.Handle_;
		const auto Native = C.NativeGeneration_;
		TWidgetAccess::Advance(*Widget);
		const auto Generation = Widget->Generation;
		const auto Source = TNativeAccessibilityAccess::CaptureSource(C);
		const int Previous = S->Current;
		std::int64_t Candidate = Previous;
		switch (Code)
		{
			case TScrollCode::LineUp:
				Candidate -= V.SmallChange;
				break;
			case TScrollCode::LineDown:
				Candidate += V.SmallChange;
				break;
			case TScrollCode::PageUp:
				Candidate -= V.LargeChange;
				break;
			case TScrollCode::PageDown:
				Candidate += V.LargeChange;
				break;
			case TScrollCode::Position:
			case TScrollCode::Track:
				Candidate = TrackPosition;
				break;
			case TScrollCode::Top:
				Candidate = V.Min;
				break;
			case TScrollCode::Bottom:
				Candidate = PositionLimit(V, TRangeKind::Scroll);
				break;
			case TScrollCode::EndScroll:
				break;
		}
		const auto Current = [&]
		{
			auto* Bar = Self.Get();
			return Bar && Bar->Range_ == S && S->Values == V && S->Current == Previous && Bar->Handle_ == Window &&
				Bar->NativeGeneration_ == Native && Widget->Generation == Generation && RangeEligible(*Bar) &&
				TNativeAccessibilityAccess::SourceCurrent(Source);
		};
		TScrollBarScrollArgs Args{ Code, Previous, ClipRange(Candidate, V, TRangeKind::Scroll) };
		ApplicationCallback(
			[&]
			{
				C.OnScroll_.Invoke(Args);
			});
		if (!Current())
			return;
		const auto Accepted = ClipRange(Args.Position, V, TRangeKind::Scroll);
		if (Accepted == Previous)
			return;
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		S->Current = Accepted;
		try
		{
			Project(C);
		}
		catch (...)
		{
			TWidgetAccess::RemoveInconsistent(Widget, Generation);
			throw;
		}
		if (!Self || Widget->Generation != Generation || !TNativeAccessibilityAccess::SourceCurrent(Source))
			return;
		RangeChanged(C);
		if (!Self || Widget->Generation != Generation || !TNativeAccessibilityAccess::SourceCurrent(Source))
			return;
		ApplicationCallback(
			[&]
			{
				Self.Get()->OnChange_.Invoke();
			});
	}

	void TRangeAccess::Step(TUpDown& C, int Delta)
	{
		C.CheckMutable();
		if (!RangeEligible(C))
			return;
		const auto S = C.Range_;
		const auto V = S->Values;
		const auto Widget = C.Widget_;
		const auto Self = TComponentRef<TUpDown>(C);
		const auto Buddy = V.Associate;
		if (Buddy && (!Buddy.Get()->GetEnabled() || Buddy.Get()->GetReadOnly() || !TCollectionAccess::InputActive(*Buddy.Get())))
			return;
		const auto BuddyWidget = Buddy ? TWidgetAccess::State(*Buddy.Get()) : nullptr;
		auto BuddyGeneration = BuddyWidget ? BuddyWidget->Generation : 0;
		auto Draft = Buddy ? Buddy.Get()->GetEditText() : std::wstring{};
		const auto Window = C.Handle_;
		const auto Native = C.NativeGeneration_;
		const auto BuddyWindow = Buddy ? Buddy.Get()->GetHandle() : nullptr;
		const auto BuddyNative = Buddy ? Buddy.Get()->NativeGeneration_ : 0;
		TWidgetAccess::Advance(*Widget);
		const auto Generation = Widget->Generation;
		const auto Source = TNativeAccessibilityAccess::CaptureSource(C);
		const int Previous = S->Current;
		int Expected = Previous;
		const auto Seed = Buddy ? ParseSpin(Draft, V.Thousands).value_or(Previous) : Previous;
		const auto Attempt = static_cast<std::int64_t>(ClipRange(Seed, V, TRangeKind::Spin)) +
			(Delta > 0          ? static_cast<std::int64_t>(V.Increment)
					: Delta < 0 ? -static_cast<std::int64_t>(V.Increment)
								: 0);
		const auto Proposed = V.Wrap && Attempt > V.Max ? V.Min : V.Wrap && Attempt < V.Min ? V.Max : ClipRange(Attempt, V, TRangeKind::Spin);
		const auto Direction = Proposed == Previous ? TUpDownDirection::None : Delta > 0 ? TUpDownDirection::Up : TUpDownDirection::Down;
		const auto Text = FormatSpin(Proposed, V.Thousands);
		const auto Current = [&]
		{
			auto* Spin = Self.Get();
			if (!Spin || Spin->Range_ != S || S->Values != V || S->Current != Expected || Spin->Handle_ != Window ||
				Spin->NativeGeneration_ != Native || Widget->Generation != Generation || !RangeEligible(*Spin) ||
				!TNativeAccessibilityAccess::SourceCurrent(Source))
				return false;
			return !Buddy.GetIdentity() ||
				(Buddy && Buddy.Get()->GetHandle() == BuddyWindow && Buddy.Get()->NativeGeneration_ == BuddyNative &&
					BuddyWidget->Generation == BuddyGeneration && Buddy.Get()->GetEditText() == Draft && !Buddy.Get()->GetReadOnly() &&
					TCollectionAccess::InputActive(*Buddy.Get()));
		};
		TUpDownChangingArgs Args{ Previous, Proposed, Direction };
		ApplicationCallback(
			[&]
			{
				C.OnChanging_.Invoke(Args);
			});
		if (!Current() || !Args.Allow || Previous == Proposed)
			return;
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		S->Current = Expected = Proposed;
		try
		{
			Project(C);
		}
		catch (...)
		{
			TWidgetAccess::RemoveInconsistent(Widget, Generation);
			throw;
		}
		if (!Current())
			return;
		RangeChanged(C);
		if (!Current())
			return;
		if (Buddy)
		{
			const bool Changed = SpinBuddyDisplay(*Buddy.Get(), Text);
			if (!Self || Widget->Generation != Generation || !Buddy)
				return;
			BuddyGeneration = BuddyWidget->Generation;
			Draft = Buddy.Get()->GetEditText();
			if (!Current())
				return;
			if (Changed)
				TWidgetAccess::EditChanged(*Buddy.Get(), false);
			if (!Current())
				return;
		}
		ApplicationCallback(
			[&]
			{
				Self.Get()->OnClick_.Invoke(Direction);
			});
	}

	bool TRangeAccess::Notify(TUpDown& C, UINT M, WPARAM, LPARAM L, LRESULT& Result)
	{
		if (!(M == WM_NOTIFY && reinterpret_cast<NMHDR*>(L)->code == UDN_DELTAPOS))
			return false;
		Result = TRUE;
		if (C.Widget_->Suppression || !RangeEligible(C))
			return true;
		const auto Session = C.Session_;
		const auto Delta = reinterpret_cast<NMUPDOWN*>(L)->iDelta;
		try
		{
			Step(C, Delta);
		}
		catch (...)
		{
			if (!TCallbackFailureScope::Capture(std::current_exception()))
				Session->Report(std::current_exception());
		}
		return true;
	}

	bool TRangeAccess::Notify(TTrackBar& C, UINT M, WPARAM W, LPARAM, LRESULT& Result)
	{
		if (!(M == WM_HSCROLL || M == WM_VSCROLL))
			return false;
		const auto Window = C.GetHandle();
		Result = 0;
		if (C.Widget_->Suppression || !RangeEligible(C))
			return true;
		const auto Self = TComponentRef<TWinControl>(C);
		const auto Widget = C.Widget_;
		const auto Generation = Widget->Generation;
		if (C.Range_->Values.PositionToolTip != TTrackBarPositionToolTip::None && GetCapture() != Window && GetFocus() == Window)
		{
			const auto Code = LOWORD(W);
			if (Code == TB_ENDTRACK || Code <= TB_PAGEDOWN || Code == TB_TOP || Code == TB_BOTTOM)
				TrackKeyTip(Window, C.Range_->Values.PositionToolTip, Code != TB_ENDTRACK);
		}
		const auto Position = CallbackSendMessage(Window, TBM_GETPOS);
		if (!Self || C.Handle_ != Window || Widget->Generation != Generation)
			return true;
		const auto Native = C.NativeGeneration_;
		Input(C, static_cast<int>(Position), true);
		if (Self && C.NativeGeneration_ == Native && C.Range_->Current == Position && RangeEligible(C))
		{
			ApplicationCallback(
				[&]
				{
					C.OnTracking_.Invoke();
				});
		}
		return true;
	}

	bool TRangeAccess::Notify(TScrollBar& C, UINT M, WPARAM W, LPARAM, LRESULT& Result)
	{
		if (!(M == WM_HSCROLL || M == WM_VSCROLL))
			return false;
		const auto Window = C.GetHandle();
		Result = 0;
		if (C.Widget_->Suppression || !RangeEligible(C))
			return true;
		const auto Request = LOWORD(W);
		if (Request > SB_ENDSCROLL)
			return true;
		const auto Code = static_cast<TScrollCode>(Request);
		int Track = 0;
		const auto Self = TComponentRef<TWinControl>(C);
		const auto Widget = C.Widget_;
		const auto Generation = Widget->Generation;
		if (Code == TScrollCode::Position || Code == TScrollCode::Track)
		{
			// The notification carries only 16 bits; the 32-bit track position comes from the control.
			SCROLLINFO Info{ sizeof(Info), SIF_TRACKPOS };
			if (!CallbackSendMessage(Window, SBM_GETSCROLLINFO, 0, reinterpret_cast<LPARAM>(&Info)))
				NativeError("SBM_GETSCROLLINFO scroll bar track position");
			Track = Info.nTrackPos;
		}
		if (!Self || C.Handle_ != Window || Widget->Generation != Generation)
			return true;
		const auto Session = C.Session_;
		try
		{
			Scroll(C, Code, Track);
		}
		catch (...)
		{
			if (!TCallbackFailureScope::Capture(std::current_exception()))
				Session->Report(std::current_exception());
		}
		return true;
	}

	bool TRangeAccess::Message(TProgressBar& C, HWND Window, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (C.Widget_->Suppression)
			return false;
		if (M == WM_SHOWWINDOW)
		{
			const auto Self = TComponentRef<TWinControl>(C);
			const auto Widget = C.Widget_;
			const auto Generation = Widget->Generation, Native = C.NativeGeneration_;
			Result = DefSubclassProc(Window, M, W, L);
			if (Self && C.Handle_ == Window && C.NativeGeneration_ == Native && Widget->Generation == Generation &&
				(GetWindowLongPtrW(Window, GWL_STYLE) & PBS_MARQUEE))
			{
				const auto Interval = State(C)->Values.MarqueeInterval;
				TWidgetSuppression Quiet(Widget);
				CallbackSendMessage(Window, PBM_SETMARQUEE, State(C)->Values.Marquee && C.GetMode() == TCreationMode::Runtime && W != 0, Interval);
				TWidgetAccess::Require(Widget, Generation, Window);
			}
			return true;
		}
		return false;
	}

	void TRangeAccess::SetTick(TTrackBar& C, int Position)
	{
		C.CheckMutable();
		const auto S = C.Range_;
		if (Position < S->Values.Min || Position > S->Values.Max)
			throw std::out_of_range("Tick position is outside the range.");
		if (!C.HandleAllocated())
			throw std::logic_error("Manual ticks require a realized TrackBar.");
		const auto Widget = C.Widget_;
		const auto Generation = Widget->Generation;
		const auto Window = C.Handle_;
		TWidgetSuppression Quiet(Widget);
		if (!CallbackSendMessage(Window, TBM_SETTIC, 0, Position))
			throw std::runtime_error("Native manual tick insertion failed.");
		TWidgetAccess::Require(Widget, Generation, Window);
	}
}

bool TTrackBar::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_SIZE && Range_->Values.TickStyle == TTrackBarTickStyle::Auto)
		SendMessageW(GetHandle(), TBM_SETTICFREQ, Detail::TrackTickSpacing(GetHandle(), Range_->Values), 0);
	if ((Message == WM_KILLFOCUS || Message == WM_CANCELMODE || Message == WM_CAPTURECHANGED) &&
		Range_->Values.PositionToolTip != TTrackBarPositionToolTip::None)
		Detail::TrackKeyTip(GetHandle(), Range_->Values.PositionToolTip, false);
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TTrackBar::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

bool TProgressBar::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

bool TProgressBar::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TRangeAccess::Message(*this, GetHandle(), Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TScrollBar::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

bool TUpDown::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

bool TUpDown::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TRangeAccess::Notify(*this, Message, WParam, LParam, Result))
		return true;
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

bool TTrackBar::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TRangeAccess::Notify(*this, Message, WParam, LParam, Result))
		return true;
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

bool TScrollBar::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TRangeAccess::Notify(*this, Message, WParam, LParam, Result))
		return true;
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
