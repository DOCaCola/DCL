namespace Detail
{
	TPropertyValue TDatePickerAccess::Read(const TDateTimePicker& C, std::size_t Field)
	{
		C.GetContext().CheckThread();
		const auto& O = C.Picker_->Options;
		switch (Field)
		{
			case PickerKind:
				return static_cast<std::int64_t>(O.Kind);
			case PickerDateFormat:
				return static_cast<std::int64_t>(O.DateFormat);
			case PickerMode:
				return static_cast<std::int64_t>(O.Mode);
			case PickerFormat:
				return O.Format;
			case PickerMin:
				return TCivilPropertyValue{ O.Min };
			case PickerMax:
				return TCivilPropertyValue{ O.Max };
			case PickerValue:
				return PickerCivil(O.Value);
			case PickerShow:
				return O.Show;
			case PickerParse:
				return O.Parse;
			case PickerCheck:
				return O.Checked;
			default:
				throw std::logic_error("Unknown date picker field.");
		}
	}

	struct TDatePickerAccess::TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TDateTimePicker> Target;
		std::shared_ptr<TDatePickerState> State;
		std::shared_ptr<TWidgetState> Widget;
		TPickerOptions Candidate;
		std::optional<TCivilDateTime> Seed, Current;
		HWND Window;
		std::uint64_t Generation, Native;
		bool Checked, FollowingSeed, Changed, Recreate, SizeChanged;

		TWrite(TDateTimePicker& C, TPickerOptions V, bool ResetValue = false, bool ResetCheck = false)
			: Target(C)
			, State(C.Picker_)
			, Widget(C.Widget_)
			, Candidate(std::move(V))
			, Seed(State->Seed)
			, Current(State->Current)
			, Window(C.Handle_)
			, Generation(Widget->Generation)
			, Native(C.NativeGeneration_)
			, Checked(State->Checked)
			, FollowingSeed(State->FollowingSeed)
		{
			ValidatePicker(Candidate);
			const auto& Old = State->Options;
			const auto* PriorValue = std::get_if<TCivilDateTime>(&Old.Value);
			const auto* NewValue = std::get_if<TCivilDateTime>(&Candidate.Value);
			const bool BoundClamp = (Old.Min != Candidate.Min || Old.Max != Candidate.Max) && PriorValue && NewValue &&
				*NewValue == PickerClamp(*PriorValue, Candidate.Min, Candidate.Max);
			if ((Old.Value != Candidate.Value && !BoundClamp) || ResetValue)
			{
				FollowingSeed = std::holds_alternative<TCivilAutomatic>(Candidate.Value);
				if (const auto* Fixed = std::get_if<TCivilDateTime>(&Candidate.Value))
				{
					Current = *Fixed;
					Seed.reset();
				}
				else
				{
					Seed = LocalCivilSeed(C.GetMode());
					Current = Seed;
				}
			}
			else if (Seed && FollowingSeed)
				Current = Seed;
			if (!Current && C.IsLoading())
			{
				Seed = LocalCivilSeed(C.GetMode());
				Current = Seed;
			}
			if (Current)
				Current = PickerClamp(*Current, Candidate.Min, Candidate.Max);
			if (Old.Checked != Candidate.Checked || ResetCheck)
				Checked = Candidate.Checked;
			Changed = Old != Candidate || Current != State->Current || Checked != State->Checked || Seed != State->Seed ||
				FollowingSeed != State->FollowingSeed;
			Recreate = Old.Kind != Candidate.Kind || Old.DateFormat != Candidate.DateFormat || Old.Mode != Candidate.Mode ||
				Old.Show != Candidate.Show || Old.Parse != Candidate.Parse;
			SizeChanged = Recreate || Old.Format != Candidate.Format;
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
			State->Checked = Checked;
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
				if (Window && SizeChanged && Target)
					TLayoutAccess::RequestProjection(*Target.Get(), true);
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

	std::unique_ptr<TPreparedPropertyWrite> TDatePickerAccess::Prepare(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TDateTimePicker>(C), PickerOptions(V));
	}

	void TDatePickerAccess::Apply(TComponent& C, std::span<const TPropertyValue> V)
	{
		auto Write = Prepare(C, {}, V);
		if (!Write->IsCurrent())
			throw std::logic_error("Date picker settings changed during preparation.");
		TAccessiblePublicationBatch Batch(C.GetContext());
		Write->Publish();
		Write->Complete();
	}

	void TDatePickerAccess::Set(TDateTimePicker& C, std::size_t Field, const TPropertyValue& Value, bool Reset)
	{
		TDispatchScope Scope(C.GetContext());
		C.CheckMutable();
		auto O = C.Picker_->Options;
		PickerAssign(O, Field, Value);
		if (Field == PickerMin || Field == PickerMax)
		{
			if (auto* Fixed = std::get_if<TCivilDateTime>(&O.Value))
				*Fixed = PickerClamp(*Fixed, O.Min, O.Max);
		}
		TWrite Write(C, std::move(O), Reset && Field == PickerValue, Reset && Field == PickerCheck);
		TAccessiblePublicationBatch Batch(C.GetContext());
		Write.Publish();
		Write.Complete();
	}
} // namespace Detail
