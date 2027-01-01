namespace Detail
{
	struct TButtonAccess::TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TButtonControl> Target;
		TComponentRef<TAction> Action;
		std::shared_ptr<TWidgetState> State;
		std::optional<TButtonView> View;
		std::optional<TPreparedActionLink> Link;
		TLayoutAccess::TWriteGuard Layout;
		std::wstring Hint;
		std::uint64_t Generation, Revision;
		bool Binding, Dormant = false;

		TWrite(TButtonControl& C, TComponentRef<TAction> Value)
			: Target(C)
			, Action(Value)
			, State(C.Widget_)
			, Layout(C)
			, Generation(State->Generation)
			, Revision(State->ButtonActionRevision)
			, Binding(true)
		{
			ValidateBinding(C, Value);
			View.emplace(Prepare(C, Value));
			Link.emplace(C, State->ActionLink, State, Value);
			PrepareRetirement(C);
		}

		TWrite(TButtonControl& C, std::wstring Value)
			: Target(C)
			, Action(C.Action_)
			, State(C.Widget_)
			, Layout(C)
			, Hint(std::move(Value))
			, Generation(State->Generation)
			, Revision(State->ButtonHintRevision)
			, Binding(false)
			, Dormant(C.HasActionPresentation())
		{
			TCommandAccess::Text(Hint, false);
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Button hint revision exhausted.");
			if (!Dormant)
			{
				View.emplace(Prepare(C, Action));
				View->Hint = Hint;
				PrepareRetirement(C, false);
			}
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			if (!C || (Link && !Link->Current()) || !Layout.Current() || State->Generation != Generation)
				return false;
			if (!Binding && C->HasActionPresentation() != Dormant)
				return false;
			if (View)
			{
				// The effective local hint is the candidate, while every other
				// prepared presentation dependency must still match its source.
				if (Binding)
				{
					if (!CurrentValues(*C, *View))
						return false;
				}
				else if (C->GetLocalCaption() != View->Caption || C->GetLocalEnabled() != View->Enabled)
					return false;
				if (View->ImageMembership && !View->ImageMembership->Current())
					return false;
			}
			return true;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Get();
			if (Binding)
			{
				PublishBinding(C, Action, &*View);
				Link->Publish();
			}
			else
			{
				PublishHint(C, Hint);
				if (!Dormant)
					CommitRetirement(C, false);
			}
		}

		void Complete() override
		{
			if (Dormant)
				return;
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			PublishNoThrow(*Target.Get(), std::move(*View), Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
			TCallbackFailureScope::Check();
			if (!Target || (Binding ? State->ButtonActionRevision : State->ButtonHintRevision) != Revision + 1)
				throw std::logic_error("Prepared Button publication was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TButtonAccess::PrepareActionWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* A = Ref.Get();
		if (Ref.GetIdentity() && !A)
			throw std::invalid_argument("Button Action reference expired.");
		return std::make_unique<TWrite>(
			DescriptorReceiver<TButtonControl>(C), A ? TComponentRef<TAction>(DescriptorReceiver<TAction>(*A)) : TComponentRef<TAction>{});
	}

	std::unique_ptr<TPreparedPropertyWrite> TButtonAccess::PrepareHintWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TButtonControl>(C), std::get<std::wstring>(V[0]));
	}

	// The native button shows line breaks and wraps long captions only with BS_MULTILINE.
	void TButtonAccess::ApplyWordWrap(TButtonControl& Button)
	{
		const auto Window = Button.GetHandle();
		if (!Window)
			return;
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		const LONG_PTR Wrap = BS_MULTILINE;
		const auto Next = Button.WordWrap_ ? Style | Wrap : Style & ~Wrap;
		SetLastError(0);
		if (!SetWindowLongPtrW(Window, GWL_STYLE, Next) && GetLastError())
			NativeError("Button word wrap style");
		if (!InvalidateRect(Window, nullptr, TRUE))
			NativeError("Button word wrap repaint");
	}

	struct TButtonAccess::TWordWrapWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TButtonControl> Target;
		bool Before;
		bool After;

		TWordWrapWrite(TButtonControl& Button, bool Value)
			: Target(Button)
			, Before(Button.WordWrap_)
			, After(Value)
		{
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->WordWrap_ == Before;
		}

		void Publish() noexcept override
		{
			Target.Get()->WordWrap_ = After;
		}

		void Complete() override
		{
			if (auto* Button = Target.Get())
				ApplyWordWrap(*Button);
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TButtonAccess::PrepareWordWrapWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWordWrapWrite>(DescriptorReceiver<TButtonControl>(C), std::get<bool>(V[0]));
	}
}

bool TButtonControl::GetWordWrap() const
{
	GetContext().CheckThread();
	return WordWrap_;
}

void TButtonControl::SetWordWrap(bool Value)
{
	CheckMutable();
	if (WordWrap_ == Value)
		return;
	WordWrap_ = Value;
	Detail::TButtonAccess::ApplyWordWrap(*this);
}
