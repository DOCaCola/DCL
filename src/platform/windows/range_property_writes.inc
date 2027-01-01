namespace Detail
{
	namespace
	{
		TComponentRef<TTextEdit> RangeBuddy(const TPropertyValue& V)
		{
			return StoredReferenceValue<TTextEdit>(V);
		}

		void AssignRangeValue(TRangeValues& V, std::string_view Name, const TPropertyValue& Value)
		{
			if (Name == "Min")
			{
				V.Min = RangeInt(Value);
				return;
			}
			if (Name == "Max")
			{
				V.Max = RangeInt(Value);
				return;
			}
			if (Name == "Position")
			{
				V.Position = RangeInt(Value);
				return;
			}
			if (Name == "Frequency")
			{
				V.Frequency = RangeInt(Value);
				return;
			}
			if (Name == "TickStyle")
			{
				V.TickStyle = static_cast<TTrackBarTickStyle>(RangeInt(Value));
				return;
			}
			if (Name == "PositionToolTip")
			{
				V.PositionToolTip = static_cast<TTrackBarPositionToolTip>(RangeInt(Value));
				return;
			}
			if (Name == "TickMarks")
			{
				V.TickMarks = static_cast<TTrackBarTickMarks>(RangeInt(Value));
				return;
			}
			if (Name == "Orientation")
			{
				V.Orientation = static_cast<TRangeOrientation>(RangeInt(Value));
				return;
			}
			if (Name == "ThumbLength")
			{
				V.ThumbLength = RangeInt(Value);
				return;
			}
			if (Name == "SliderVisible")
			{
				V.SliderVisible = std::get<bool>(Value);
				return;
			}
			if (Name == "LineSize")
			{
				V.LineSize = RangeInt(Value);
				return;
			}
			if (Name == "PageSize")
			{
				V.PageSize = RangeInt(Value);
				return;
			}
			if (Name == "SelStart")
			{
				V.SelStart = RangeInt(Value);
				return;
			}
			if (Name == "SelEnd")
			{
				V.SelEnd = RangeInt(Value);
				return;
			}
			if (Name == "ShowSelRange")
			{
				V.ShowSelRange = std::get<bool>(Value);
				return;
			}
			if (Name == "Step")
			{
				V.Step = RangeInt(Value);
				return;
			}
			if (Name == "Smooth")
			{
				V.Smooth = std::get<bool>(Value);
				return;
			}
			if (Name == "Marquee")
			{
				V.Marquee = std::get<bool>(Value);
				return;
			}
			if (Name == "MarqueeInterval")
			{
				V.MarqueeInterval = RangeInt(Value);
				return;
			}
			if (Name == "State")
			{
				V.State = static_cast<TProgressBarState>(RangeInt(Value));
				return;
			}
			if (Name == "Associate")
			{
				V.Associate = RangeBuddy(Value);
				return;
			}
			if (Name == "Increment")
			{
				V.Increment = RangeInt(Value);
				return;
			}
			if (Name == "Wrap")
			{
				V.Wrap = std::get<bool>(Value);
				return;
			}
			if (Name == "ArrowKeys")
			{
				V.ArrowKeys = std::get<bool>(Value);
				return;
			}
			if (Name == "Thousands")
			{
				V.Thousands = std::get<bool>(Value);
				return;
			}
			if (Name == "Kind")
			{
				V.Kind = static_cast<TScrollBarKind>(RangeInt(Value));
				return;
			}
			if (Name == "SmallChange")
			{
				V.SmallChange = RangeInt(Value);
				return;
			}
			if (Name == "LargeChange")
			{
				V.LargeChange = RangeInt(Value);
				return;
			}
			throw std::invalid_argument("Unknown range property.");
		}

		constexpr std::array<std::string_view, 3> RangeMembers{ "Min", "Max", "Position" };
		constexpr std::array<std::string_view, 7> TrackRangeMembers{ "Min", "Max", "Position", "SelStart", "SelEnd", "Frequency", "TickStyle" };
		constexpr std::array<std::string_view, 4> ScrollRangeMembers{ "Min", "Max", "Position", "PageSize" };

		std::span<const std::string_view> RangeGroupMembers(TRangeKind K)
		{
			if (K == TRangeKind::Track)
				return TrackRangeMembers;
			if (K == TRangeKind::Scroll)
				return ScrollRangeMembers;
			return RangeMembers;
		}

		TRangeValues ReadRangeGroup(std::span<const TPropertyValue> V, TRangeKind K, TRangeValues Values = {})
		{
			const auto Members = RangeGroupMembers(K);
			if (V.size() != Members.size())
				throw std::invalid_argument("Incomplete range property group.");
			for (std::size_t I = 0; I < V.size(); ++I)
				AssignRangeValue(Values, Members[I], V[I]);
			return Values;
		}

		void PatchRangeGroup(
			std::span<const TPropertyValue> Before, std::span<TPropertyValue> V, std::span<const std::string_view> Supplied, TRangeKind K)
		{
			const auto Has = [&](std::string_view N)
			{
				return std::find(Supplied.begin(), Supplied.end(), N) != Supplied.end();
			};
			const auto Old = ReadRangeGroup(Before, K);
			auto New = ReadRangeGroup(V, K);
			PatchBounds(Old, New, K, Has("Min"), Has("Max"), Has("Position"), Has("SelStart") || Has("SelEnd"));
			V[0] = std::int64_t{ New.Min };
			V[1] = std::int64_t{ New.Max };
			V[2] = std::int64_t{ New.Position };
			if (K == TRangeKind::Track)
			{
				V[3] = std::int64_t{ New.SelStart };
				V[4] = std::int64_t{ New.SelEnd };
			}
		}

		bool RecreateRange(const TRangeValues& A, const TRangeValues& B)
		{
			return A.Orientation != B.Orientation || A.TickStyle != B.TickStyle || A.TickMarks != B.TickMarks || A.ShowSelRange != B.ShowSelRange ||
				A.SliderVisible != B.SliderVisible || A.Smooth != B.Smooth || A.Marquee != B.Marquee || A.Wrap != B.Wrap ||
				A.ArrowKeys != B.ArrowKeys || A.Thousands != B.Thousands || A.Kind != B.Kind;
		}
	}

	void TRangeAccess::ValidateGroup(std::span<const TPropertyValue> V)
	{
		ValidateRange(ReadRangeGroup(V, TRangeKind::Spin), TRangeKind::Spin);
	}

	void TRangeAccess::ValidateTrackGroup(std::span<const TPropertyValue> V)
	{
		ValidateRange(ReadRangeGroup(V, TRangeKind::Track), TRangeKind::Track);
	}

	void TRangeAccess::ValidateScrollGroup(std::span<const TPropertyValue> V)
	{
		ValidateRange(ReadRangeGroup(V, TRangeKind::Scroll), TRangeKind::Scroll);
	}

	void TRangeAccess::PatchGroup(std::span<const TPropertyValue> B, std::span<TPropertyValue> V, std::span<const std::string_view> S)
	{
		PatchRangeGroup(B, V, S, TRangeKind::Spin);
	}

	void TRangeAccess::PatchTrackGroup(std::span<const TPropertyValue> B, std::span<TPropertyValue> V, std::span<const std::string_view> S)
	{
		PatchRangeGroup(B, V, S, TRangeKind::Track);
	}

	void TRangeAccess::PatchScrollGroup(std::span<const TPropertyValue> B, std::span<TPropertyValue> V, std::span<const std::string_view> S)
	{
		PatchRangeGroup(B, V, S, TRangeKind::Scroll);
	}

	namespace
	{
		struct TRangeBuddySnapshot
		{
			TComponentRef<TTextEdit> Ref;
			std::shared_ptr<TWidgetState> Widget;
			HWND Window = nullptr;
			TWinControl* Parent = nullptr;
			std::uint64_t Generation = 0;
			std::wstring Draft;
			bool Multiline = false;

			explicit TRangeBuddySnapshot(TComponentRef<TTextEdit> R)
				: Ref(R)
			{
				if (auto* E = Ref.Get())
				{
					Widget = TWidgetAccess::State(*E);
					Window = E->GetHandle();
					Parent = E->GetParent();
					Generation = Widget->Generation;
					Draft = Widget->Draft;
					Multiline = E->GetMultiline();
				}
			}

			bool Current() const
			{
				if (!Ref.GetIdentity())
					return true;
				const auto* E = Ref.Get();
				return E && E->GetHandle() == Window && E->GetParent() == Parent && E->GetMultiline() == Multiline &&
					TWidgetAccess::State(*E) == Widget && Widget->Generation == Generation && Widget->Draft == Draft;
			}
		};
	}

	struct TRangeAccess::TWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TWinControl> Target;
		std::shared_ptr<TRangeState> Range;
		std::shared_ptr<TWidgetState> Widget;
		TRangeValues Before, Values;
		TRangeBuddySnapshot OldBuddy, NewBuddy;
		int PreviousCurrent, Current;
		HWND Window;
		std::uint64_t Generation, Native;
		bool Changed, Recreate;

		TWrite(TWinControl& C, TRangeValues V, bool Reset = false)
			: Target(C)
			, Range(State(C))
			, Widget(C.Widget_)
			, Before(Range->Values)
			, Values(V)
			, OldBuddy(Before.Associate)
			, NewBuddy(V.Associate)
			, PreviousCurrent(Range->Current)
			, Current(Reset || V.Position != Before.Position ? V.Position : ClipRange(PreviousCurrent, V, Range->Kind))
			, Window(C.Handle_)
			, Generation(Widget->Generation)
			, Native(C.NativeGeneration_)
			, Changed(Before != V || PreviousCurrent != Current)
			, Recreate(RecreateRange(Before, V))
		{
			ValidateRange(Values, Range->Kind);
			if (Range->Kind == TRangeKind::Spin)
				ValidateAssociate(static_cast<TUpDown&>(C), Values.Associate);
			if (Changed)
				TWidgetAccess::Reserve(*Widget, Recreate && Window ? 5u : 3u, Recreate && Window ? 5u : 3u);
		}

		bool IsCurrent() const override
		{
			const auto* C = Target.Model();
			return C && State(*C) == Range && C->Handle_ == Window && C->NativeGeneration_ == Native && Widget->Generation == Generation &&
				Range->Values == Before && Range->Current == PreviousCurrent && OldBuddy.Current() && NewBuddy.Current() &&
				AssociateCurrent(*C, Values.Associate);
		}

		void Publish() noexcept override
		{
			if (!Changed)
				return;
			TWidgetAccess::Commit(*Widget);
			if (Before.Min != Values.Min)
				Range->Values.Min = Values.Min;
			if (Before.Max != Values.Max)
				Range->Values.Max = Values.Max;
			if (Before.Position != Values.Position)
				Range->Values.Position = Values.Position;
			if (Before.Frequency != Values.Frequency)
				Range->Values.Frequency = Values.Frequency;
			if (Before.TickStyle != Values.TickStyle)
				Range->Values.TickStyle = Values.TickStyle;
			if (Before.PositionToolTip != Values.PositionToolTip)
				Range->Values.PositionToolTip = Values.PositionToolTip;
			if (Before.TickMarks != Values.TickMarks)
				Range->Values.TickMarks = Values.TickMarks;
			if (Before.Orientation != Values.Orientation)
				Range->Values.Orientation = Values.Orientation;
			if (Before.LineSize != Values.LineSize)
				Range->Values.LineSize = Values.LineSize;
			if (Before.PageSize != Values.PageSize)
				Range->Values.PageSize = Values.PageSize;
			if (Before.SelStart != Values.SelStart)
				Range->Values.SelStart = Values.SelStart;
			if (Before.SelEnd != Values.SelEnd)
				Range->Values.SelEnd = Values.SelEnd;
			if (Before.ShowSelRange != Values.ShowSelRange)
				Range->Values.ShowSelRange = Values.ShowSelRange;
			if (Before.ThumbLength != Values.ThumbLength)
				Range->Values.ThumbLength = Values.ThumbLength;
			if (Before.SliderVisible != Values.SliderVisible)
				Range->Values.SliderVisible = Values.SliderVisible;
			if (Before.Step != Values.Step)
				Range->Values.Step = Values.Step;
			if (Before.Smooth != Values.Smooth)
				Range->Values.Smooth = Values.Smooth;
			if (Before.Marquee != Values.Marquee)
				Range->Values.Marquee = Values.Marquee;
			if (Before.MarqueeInterval != Values.MarqueeInterval)
				Range->Values.MarqueeInterval = Values.MarqueeInterval;
			if (Before.State != Values.State)
				Range->Values.State = Values.State;
			if (Before.Associate.GetIdentity() != Values.Associate.GetIdentity())
				Range->Values.Associate = Values.Associate;
			if (Before.Increment != Values.Increment)
				Range->Values.Increment = Values.Increment;
			if (Before.Wrap != Values.Wrap)
				Range->Values.Wrap = Values.Wrap;
			if (Before.ArrowKeys != Values.ArrowKeys)
				Range->Values.ArrowKeys = Values.ArrowKeys;
			if (Before.Thousands != Values.Thousands)
				Range->Values.Thousands = Values.Thousands;
			if (Before.Kind != Values.Kind)
				Range->Values.Kind = Values.Kind;
			if (Before.SmallChange != Values.SmallChange)
				Range->Values.SmallChange = Values.SmallChange;
			if (Before.LargeChange != Values.LargeChange)
				Range->Values.LargeChange = Values.LargeChange;
			if (Current != PreviousCurrent || Values.Min != Before.Min || Values.Max != Before.Max || Values.Position != Before.Position ||
				Values.PageSize != Before.PageSize)
				Range->Current = Current;
		}

		void Complete() override
		{
			if (!Changed || !Target)
				return;
			const auto Published = Widget->Generation;
			const auto Accepted = Range->Values;
			const auto AcceptedCurrent = Range->Current;
			auto& C = *Target.Get();
			TWidgetMutation Mutation(Widget);
			try
			{
				TWidgetAccess::Require(Widget, Published, Window);
				TWidgetAccess::Purge(Widget, Window, Published);
				if (Window && Recreate)
					TControlAccess::RecreateHandle(C,
						[&]
						{
							Mutation.Require(true);
							if (!Target || Range->Values != Accepted || Range->Current != AcceptedCurrent)
								throw std::logic_error("Range recreation was superseded.");
						});
				Mutation.Require(C.IsConstructionComplete());
				if (!Target || Range->Values != Accepted || Range->Current != AcceptedCurrent)
					throw std::logic_error("Range publication was superseded.");
				if (!Recreate || !Window)
					Project(C, &Before);
				if (Target && Range->Kind == TRangeKind::Spin && Target.Get()->GetMode() == TCreationMode::Runtime)
					if (const auto Buddy = Accepted.Associate; Buddy)
						SpinBuddyDisplay(*Buddy.Get(), FormatSpin(AcceptedCurrent, Accepted.Thousands));
				if (Target)
					RangeChanged(*Target.Get());
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					TWidgetAccess::RemoveInconsistent(Widget, Widget->Generation);
				throw;
			}
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TRangeAccess::PrepareRange(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		auto& Control = DescriptorReceiver<TWinControl>(C);
		const auto S = State(Control);
		return std::make_unique<TWrite>(Control, ReadRangeGroup(V, S->Kind, S->Values));
	}

	std::unique_ptr<TPreparedPropertyWrite> TRangeAccess::PrepareOption(TComponent& C, std::string_view N, const TPropertyValue& V)
	{
		auto& Control = DescriptorReceiver<TWinControl>(C);
		auto Values = State(Control)->Values;
		AssignRangeValue(Values, N, V);
		return std::make_unique<TWrite>(Control, Values);
	}

	void TRangeAccess::Write(TWinControl& C, std::string_view N, const TPropertyValue& V, bool Reset)
	{
		C.CheckMutable();
		const auto S = State(C);
		auto Values = S->Values;
		AssignRangeValue(Values, N, V);
		const auto K = Kind(C);
		if (N == "Position")
			Values.Position = ClipRange(Values.Position, Values, K);
		if (N == "Min" || N == "Max" || (K == TRangeKind::Scroll && N == "PageSize"))
			PatchBounds(S->Values, Values, K, N == "Min", N == "Max", false, false);
		TWrite Write(C, Values, Reset);
		if (!Write.IsCurrent())
			throw std::logic_error("Range preparation was superseded.");
		TAccessiblePublicationBatch Publication(C.GetContext());
		Write.Publish();
		Write.Complete();
	}

	void TRangeAccess::SetRange(TWinControl& C, int Min, int Max, int Position, bool Reset)
	{
		C.CheckMutable();
		if (Min > Max)
			throw std::invalid_argument("Range endpoints must be ordered.");
		const auto K = Kind(C);
		const auto S = State(C);
		auto V = S->Values;
		V.Min = Min;
		V.Max = Max;
		V.Position = ClipRange(Position, V, K);
		PatchBounds(S->Values, V, K, true, true, true, false);
		TWrite Write(C, V, Reset);
		if (!Write.IsCurrent())
			throw std::logic_error("Range preparation was superseded.");
		TAccessiblePublicationBatch Publication(C.GetContext());
		Write.Publish();
		Write.Complete();
	}
}
