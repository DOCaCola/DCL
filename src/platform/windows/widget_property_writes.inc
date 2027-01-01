namespace
{
	struct TWidgetInputSnapshot
	{
		TComponentRef<TWinControl> Target;
		std::shared_ptr<TWidgetState> State;
		HWND Window;
		std::uint64_t Generation, ScrollRevision;
		std::wstring Draft;
		TTextSelection Selection;
		bool Composing, Limited, OperationLimited, CompositionLimited, CompositionChanged;

		static TTextSelection ReadSelection(const std::shared_ptr<TWidgetState>& S, HWND Window)
		{
			if (!Window)
				return S->Selection;
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			const auto Result = TWidgetAccess::NativeSelection(S, Window);
			TCallbackFailureScope::Check();
			return Result;
		}

		explicit TWidgetInputSnapshot(TWinControl& C)
			: Target(C)
			, State(TWidgetAccess::State(C))
			, Window(C.GetHandle())
			, Generation(State->Generation)
			, ScrollRevision(State->ScrollRevision)
			, Draft(State->Draft)
			, Selection(ReadSelection(State, Window))
			, Composing(State->Composing)
			, Limited(State->Limited)
			, OperationLimited(State->OperationLimited)
			, CompositionLimited(State->CompositionLimited)
			, CompositionChanged(State->CompositionChanged)
		{
			if (Generation == UINT64_MAX)
				throw std::overflow_error("Widget generation exhausted.");
		}

		bool Current() const
		{
			auto* C = Target.Get();
			if (!C || TWidgetAccess::State(*C) != State || C->GetHandle() != Window || State->Generation != Generation)
				return false;
			const auto Caret = ReadSelection(State, Window);
			return Target && State->Generation == Generation && State->ScrollRevision == ScrollRevision && State->Draft == Draft &&
				Caret == Selection && State->Composing == Composing && State->Limited == Limited && State->OperationLimited == OperationLimited &&
				State->CompositionLimited == CompositionLimited && State->CompositionChanged == CompositionChanged;
		}
	};
}

struct TWidgetAccess::TTextWrite final : TPreparedPropertyWrite
{
	TComponentRef<TTextEdit> Target;
	TWidgetInputSnapshot Before;
	std::wstring Caption, Draft, ProjectionText, Verify;
	TEditLines Lines;
	bool ReadOnly, Border;
	wchar_t PasswordChar;
	bool PasswordCharChanged;
	std::size_t Maximum;
	bool CaptionChanged, MaximumChanged, AutoHideChanged, ReadOnlyChanged, Recreate, Notify;

	TTextWrite(TTextEdit& C, std::span<const TPropertyValue> V)
		: Target(C)
		, Before(C)
		, Caption(std::get<std::wstring>(V[0]))
		, Lines{ std::get<bool>(V[1]), std::get<bool>(V[3]), std::get<bool>(V[8]), std::get<bool>(V[9]), std::get<bool>(V[5]) }
		, ReadOnly(std::get<bool>(V[2]))
		, Border(std::get<bool>(V[4]))
		, PasswordChar(PasswordMask(V[7]))
		, PasswordCharChanged(PasswordChar != C.GetPasswordChar())
		, Maximum(static_cast<std::size_t>(std::get<std::int64_t>(V[6])))
		, CaptionChanged(C.Caption_ != Caption)
		, MaximumChanged(C.MaxLength_ != Maximum)
		, AutoHideChanged(C.AutoHideVerticalScroll_ != Lines.AutoHide)
		, ReadOnlyChanged(C.ReadOnly_ != ReadOnly)
		, Recreate(EditLines(C).Style() != Lines.Style() || C.Border_ != Border || (CaptionChanged && MaximumChanged))
		, Notify(CaptionChanged && (Before.Draft != Caption || Status(*Before.State) != TTextEditStatus::Ready))
	{
		TRangeAccess::ValidateEditStyle(C, Lines.Multiline);
		if (Maximum > INT_MAX || !ValidTextEditText(Caption) || ((Lines.VerticalScroll || Lines.HorizontalScroll) && !Lines.Multiline))
			throw std::invalid_argument("Edit text and styles require a valid complete tuple.");
		if (CaptionChanged)
			Draft = Caption;
		if (Before.Window && CaptionChanged && !Recreate)
		{
			ProjectionText = Caption;
			Verify.resize(Caption.size() + 1);
		}
		PrepareTextScroll(C, Lines.AutoHide);
	}

	bool IsCurrent() const override
	{
		return Target && Before.Current();
	}

	void Publish() noexcept override
	{
		auto& C = *Target.Get();
		const auto S = Before.State;
		++S->Generation;
		S->PasswordChar = PasswordChar;
		PublishTextStyle(C, Caption, Draft, CaptionChanged, Lines, ReadOnly, Border, Maximum);
		if (Recreate)
		{
			S->Selection = CaptionChanged ? TTextSelection{} : Before.Selection;
			S->Composing = false;
		}
	}

	void Complete() override
	{
		auto& C = *Target.Get();
		const auto S = Before.State;
		if (PasswordCharChanged)
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		bool Changed = Notify;
		{
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			TWidgetMutation Mutation(S);
			TWidgetSuppression Quiet(S);
			const auto Generation = S->Generation;
			try
			{
				if (Before.Window && Recreate)
				{
					S->SkipSelectionCapture = true;

					struct TCapture
					{
						TWidgetState& State;

						~TCapture()
						{
							State.SkipSelectionCapture = false;
						}
					} Capture{ *S };

					TControlAccess::RecreateHandle(C,
						[&]
						{
							TCallbackFailureScope::Check();
							Mutation.Require(C.IsConstructionComplete());
							C.CheckMutable();
						});
				}
				else if (Before.Window)
				{
					Purge(S, Before.Window, Generation);
					Mutation.Require(C.IsConstructionComplete());
					C.CheckMutable();
					if (PasswordCharChanged && !Lines.Multiline)
					{
						CallbackSendMessage(Before.Window, EM_SETPASSWORDCHAR, PasswordChar);
						Require(S, Generation, Before.Window);
					}
					if (CaptionChanged)
						ProjectTextContent(C, ProjectionText, Verify);
					if (ReadOnlyChanged)
					{
						if (!CallbackSendMessage(Before.Window, EM_SETREADONLY, ReadOnly))
							throw std::runtime_error("Native edit read-only state was not applied.");
						Require(S, Generation, Before.Window);
					}
					if (MaximumChanged)
					{
						CallbackSendMessage(Before.Window, EM_LIMITTEXT, Maximum);
						Require(S, Generation, Before.Window);
						const auto Actual = CallbackSendMessage(Before.Window, EM_GETLIMITTEXT);
						Require(S, Generation, Before.Window);
						if (Actual != ExpectedEditLimit(Maximum, S->Multiline))
							throw std::runtime_error("Native edit capacity differs.");
					}
					if (CaptionChanged || AutoHideChanged)
					{
						RequestTextScroll(C);
						ArrangeTextScroll(C);
					}
				}
				TCallbackFailureScope::Check();
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					RemoveInconsistent(S, S->Generation);
				throw;
			}
			Changed = Changed && !Mutation.Superseded;
		}
		if (auto* Live = Target.Get())
			TRangeAccess::EligibilityChanged(*Live);
		if (auto* Live = Target.Get(); Changed && Live)
			EditChanged(*Live);
	}
};

std::unique_ptr<TPreparedPropertyWrite> TWidgetAccess::PrepareTextWrite(
	TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
{
	return std::make_unique<TTextWrite>(DescriptorReceiver<TTextEdit>(C), Values);
}
