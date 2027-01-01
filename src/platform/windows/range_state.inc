namespace Detail
{
	struct TRangeValues
	{
		int Min = 0;
		int Max = 100;
		int Position = 0;
		int Frequency = 1;
		TTrackBarTickStyle TickStyle = TTrackBarTickStyle::Auto;
		TTrackBarPositionToolTip PositionToolTip = TTrackBarPositionToolTip::None;
		TTrackBarTickMarks TickMarks = TTrackBarTickMarks::BottomRight;
		TRangeOrientation Orientation = TRangeOrientation::Horizontal;
		int LineSize = 1;
		int PageSize = 2;
		int SelStart = 0;
		int SelEnd = 0;
		bool ShowSelRange = true;
		int ThumbLength = 20;
		bool SliderVisible = true;
		int Step = 10;
		bool Smooth = false;
		bool Marquee = false;
		int MarqueeInterval = 10;
		TProgressBarState State = TProgressBarState::Normal;
		TComponentRef<TTextEdit> Associate = {};
		int Increment = 1;
		bool Wrap = false;
		bool ArrowKeys = true;
		bool Thousands = true;
		TScrollBarKind Kind = TScrollBarKind::Horizontal;
		int SmallChange = 1;
		int LargeChange = 1;

		bool operator==(const TRangeValues& B) const
		{
			return Associate.GetIdentity() == B.Associate.GetIdentity() &&
				std::tie(Min, Max, Position, Frequency, TickStyle, TickMarks, PositionToolTip, Orientation, LineSize, PageSize, SelStart, SelEnd,
					ShowSelRange, ThumbLength, SliderVisible, Step, Smooth, Marquee, MarqueeInterval, State, Increment, Wrap, ArrowKeys, Thousands,
					Kind, SmallChange, LargeChange) ==
				std::tie(B.Min, B.Max, B.Position, B.Frequency, B.TickStyle, B.TickMarks, B.PositionToolTip, B.Orientation, B.LineSize, B.PageSize,
					B.SelStart, B.SelEnd, B.ShowSelRange, B.ThumbLength, B.SliderVisible, B.Step, B.Smooth, B.Marquee, B.MarqueeInterval, B.State,
					B.Increment, B.Wrap, B.ArrowKeys, B.Thousands, B.Kind, B.SmallChange, B.LargeChange);
		}
	};

	struct TRangeState
	{
		explicit TRangeState(TRangeKind Kind)
			: Kind(Kind)
		{
		}

		const TRangeKind Kind;
		TRangeValues Values;
		int Current = 0;
	};

	std::shared_ptr<TRangeState> TRangeAccess::State(const TWinControl& C)
	{
		return C.NativeRange();
	}

	TUpDown* TRangeAccess::Spin(TControl& Control)
	{
		auto* Window = Control.WindowControl();
		const auto Range = Window ? State(*Window) : nullptr;
		return Range && Range->Kind == TRangeKind::Spin ? static_cast<TUpDown*>(Window) : nullptr;
	}

	bool TRangeAccess::IsRange(const TWinControl& C)
	{
		return static_cast<bool>(State(C));
	}

	TRangeKind TRangeAccess::Kind(const TWinControl& C)
	{
		return State(C)->Kind;
	}

	namespace
	{
		int RangeInt(const TPropertyValue& V)
		{
			const auto N = std::get<std::int64_t>(V);
			if (!std::in_range<int>(N))
				throw std::out_of_range("Range value exceeds signed 32-bit storage.");
			return static_cast<int>(N);
		}

		// A scroll bar page restricts the reachable position to Max-PageSize+1, as native scroll information does.
		std::int64_t PositionLimit(const TRangeValues& V, TRangeKind K)
		{
			return K == TRangeKind::Scroll && V.PageSize > 1 ? static_cast<std::int64_t>(V.Max) - (V.PageSize - 1) : static_cast<std::int64_t>(V.Max);
		}

		int ClipRange(std::int64_t N, const TRangeValues& V, TRangeKind K)
		{
			return static_cast<int>(std::clamp(N, static_cast<std::int64_t>(V.Min), std::max(static_cast<std::int64_t>(V.Min), PositionLimit(V, K))));
		}

		void ValidateRange(const TRangeValues& V, TRangeKind K)
		{
			if (V.Min > V.Max)
				throw std::invalid_argument("The complete range tuple is not canonical.");
			if (K == TRangeKind::Scroll && (V.PageSize < 0 || V.PageSize > static_cast<std::int64_t>(V.Max) - V.Min + 1))
				throw std::invalid_argument("The scroll page exceeds the range.");
			if (V.Position < V.Min || V.Position > PositionLimit(V, K))
				throw std::invalid_argument("The complete range tuple is not canonical.");
			if (V.Frequency < 1 || V.LineSize < 1 || (K != TRangeKind::Scroll && V.PageSize < 1) || V.Increment < 1 || V.MarqueeInterval < 1)
				throw std::out_of_range("Range intervals must be positive.");
			if (V.SmallChange < 1 || V.SmallChange > 32767 || V.LargeChange < 1 || V.LargeChange > 32767)
				throw std::out_of_range("Scroll steps must be within 1..32767.");
			if (V.Orientation < TRangeOrientation::Horizontal || V.Orientation > TRangeOrientation::Vertical ||
				V.TickStyle < TTrackBarTickStyle::None || V.TickStyle > TTrackBarTickStyle::Manual || V.TickMarks < TTrackBarTickMarks::BottomRight ||
				V.PositionToolTip < TTrackBarPositionToolTip::None || V.PositionToolTip > TTrackBarPositionToolTip::Right ||
				V.TickMarks > TTrackBarTickMarks::Both || V.State < TProgressBarState::Normal || V.State > TProgressBarState::Paused ||
				V.Kind < TScrollBarKind::Horizontal || V.Kind > TScrollBarKind::Vertical)
				throw std::invalid_argument("Unknown range presentation choice.");
			if (K == TRangeKind::Track)
			{
				if (V.ThumbLength < 1)
					throw std::out_of_range("Thumb length must be positive.");
				if ((V.SelStart || V.SelEnd) && (V.SelStart < V.Min || V.SelStart > V.SelEnd || V.SelEnd > V.Max))
					throw std::invalid_argument("The selected track range is not canonical.");
			}
		}

		void PatchBounds(const TRangeValues& Before, TRangeValues& V, TRangeKind K, bool Min, bool Max, bool Position, bool Selection)
		{
			if (Min && !Max)
				V.Max = std::max(V.Min, V.Max);
			if (Max && !Min)
				V.Min = std::min(V.Min, V.Max);
			if (V.Min > V.Max)
				throw std::invalid_argument("Range endpoints must be ordered.");
			if (!Position)
				V.Position = ClipRange(V.Position, V, K);
			if (!Selection && (Before.SelStart || Before.SelEnd))
			{
				V.SelStart = ClipRange(V.SelStart, V, K);
				V.SelEnd = ClipRange(V.SelEnd, V, K);
			}
		}
	}
}
