namespace Detail
{
	TPropertyValue TCalendarAccess::Read(const TMonthCalendar& C, std::size_t Field)
	{
		C.GetContext().CheckThread();
		const auto& O = C.Calendar_->Options;
		switch (Field)
		{
			case CalDate:
				return CalendarCivil(O.Date);
			case CalEndDate:
				return CalendarCivil(O.EndDate);
			case CalMinDate:
				return TCivilPropertyValue{ O.MinDate };
			case CalMaxDate:
				return TCivilPropertyValue{ O.MaxDate };
			case CalMultiSelect:
				return O.MultiSelect;
			case CalMaxSelectRange:
				return std::int64_t{ O.MaxSelectRange };
			case CalFirstDayOfWeek:
				return std::string(WeekStarts.at(static_cast<std::size_t>(O.FirstDayOfWeek)));
			case CalWeekNumbers:
				return O.WeekNumbers;
			case CalShowToday:
				return O.ShowToday;
			case CalShowTodayCircle:
				return O.ShowTodayCircle;
			default:
				throw std::logic_error("Unknown calendar field.");
		}
	}

	struct TCalendarAccess::TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TMonthCalendar> Target;
		std::shared_ptr<TCalendarState> State;
		std::shared_ptr<TWidgetState> Widget;
		TCalendarOptions Candidate;
		std::optional<TCivilDate> Seed;
		std::optional<TCalendarPair> Current;
		HWND Window;
		std::uint64_t Generation, Native;
		bool FollowingSeed, Changed, Recreate;

		TWrite(TMonthCalendar& C, TCalendarOptions V, bool Reset = false, bool Resample = false)
			: Target(C)
			, State(C.Calendar_)
			, Widget(C.Widget_)
			, Candidate(std::move(V))
			, Seed(State->Seed)
			, Current(State->Current)
			, Window(C.Handle_)
			, Generation(Widget->Generation)
			, Native(C.NativeGeneration_)
			, FollowingSeed(State->FollowingSeed)
		{
			ValidateCalendar(Candidate);
			const auto& Old = State->Options;
			auto Adjusted = Old;
			Adjusted.MinDate = Candidate.MinDate;
			Adjusted.MaxDate = Candidate.MaxDate;
			Adjusted.MaxSelectRange = Candidate.MaxSelectRange;
			Adjusted.MultiSelect = Candidate.MultiSelect;
			NormalizeCalendar(Adjusted, "MinDate");
			NormalizeCalendar(Adjusted, "MaxSelectRange");
			NormalizeCalendar(Adjusted, "MultiSelect");
			const bool Assign = Reset || Adjusted.Date != Candidate.Date || Adjusted.EndDate != Candidate.EndDate;
			if (Assign || !Current || FollowingSeed)
			{
				if ((!Seed || Resample) && std::holds_alternative<TCivilAutomatic>(Candidate.Date))
					Seed = LocalCivilSeed(C.GetMode()).GetDate();
				Current = ResolveCalendar(Candidate, Seed);
				FollowingSeed = std::holds_alternative<TCivilAutomatic>(Candidate.Date);
			}
			else
			{
				auto& [Start, End] = *Current;
				Start = std::clamp(Start, Candidate.MinDate, Candidate.MaxDate);
				End = Candidate.MultiSelect ? std::clamp(End, Start, CalendarLastAllowed(Start, Candidate.MaxSelectRange, Candidate.MaxDate)) : Start;
			}
			Changed = Old != Candidate || State->Current != Current || State->Seed != Seed || FollowingSeed != State->FollowingSeed;
			Recreate = Old.MultiSelect != Candidate.MultiSelect || Old.WeekNumbers != Candidate.WeekNumbers || Old.ShowToday != Candidate.ShowToday ||
				Old.ShowTodayCircle != Candidate.ShowTodayCircle ||
				(Old.FirstDayOfWeek != Candidate.FirstDayOfWeek && Candidate.FirstDayOfWeek == TCalendarWeekStart::LocaleDefault);
			if (Changed)
				TWidgetAccess::Reserve(*Widget, Recreate && Window ? 5u : 3u, Recreate && Window ? 5u : 3u);
		}

		bool IsCurrent() const override
		{
			const auto* C = Target.Get();
			return C && C->Handle_ == Window && C->NativeGeneration_ == Native && Widget->Generation == Generation;
		}

		void Publish() noexcept override
		{
			if (!Changed)
				return;
			TWidgetAccess::Commit(*Widget);
			std::swap(State->Options, Candidate);
			State->FollowingSeed = FollowingSeed;
			State->Seed = Seed;
			State->Current = Current;
		}

		void Complete() override
		{
			if (!Changed || !Target)
				return;
			auto& C = *Target.Get();
			const auto Revision = Widget->Generation;
			TWidgetMutation Mutation(Widget);
			try
			{
				TWidgetAccess::Require(Widget, Revision, Window);
				TWidgetAccess::Purge(Widget, Window, Revision);
				if (Recreate && Window)
					TControlAccess::RecreateHandle(C,
						[&]
						{
							Mutation.Require(true);
						});
				else
					Project(C);
				Mutation.Require(C.IsConstructionComplete());
				if (Window && Recreate && Target)
					TLayoutAccess::RequestProjection(*Target.Get(), true);
				if (Target)
					TAccessibilityAccess::Changed(*Target.Get(),
						std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties },
							TAccessibleChange{ 0, TAccessibleChangeKind::Selection }, TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					TWidgetAccess::RemoveInconsistent(Widget, Widget->Generation);
				throw;
			}
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCalendarAccess::Prepare(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TMonthCalendar>(C), CalendarOptions(V));
	}

	void TCalendarAccess::Apply(TComponent& C, std::span<const TPropertyValue> V)
	{
		auto Write = Prepare(C, {}, V);
		if (!Write->IsCurrent())
			throw std::logic_error("Calendar settings changed during preparation.");
		TAccessiblePublicationBatch Batch(C.GetContext());
		Write->Publish();
		Write->Complete();
	}

	void TCalendarAccess::Set(TMonthCalendar& C, std::size_t Field, const TPropertyValue& Value, bool Reset)
	{
		TDispatchScope Scope(C.GetContext());
		C.CheckMutable();
		auto O = C.Calendar_->Options;
		CalendarAssign(O, Field, Value);
		NormalizeCalendar(O, CalendarFields.at(Field));
		TWrite Write(C, std::move(O), Reset, Reset && Field == CalDate);
		TAccessiblePublicationBatch Batch(C.GetContext());
		Write.Publish();
		Write.Complete();
	}
} // namespace Detail
