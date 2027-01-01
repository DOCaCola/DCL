// Included inside Detail after the consumer registry preparation helpers.
struct TPopupAccess::TControlWrite final : TPreparedPropertyWrite
{
	struct TConsumer
	{
		TPopupConsumer Source;
		TComponentRef<TForm> Form;
		TComponentRef<TActionList> Actions;
		std::shared_ptr<TFormCommands> Commands;
		std::uint64_t Revision = 0, Epoch = 0;

		explicit TConsumer(const TPopupConsumer& C)
			: Source(C)
		{
			if (auto* F = Root(C))
			{
				Form = TComponentRef<TForm>(*F);
				Actions = F->GetActionList();
				Commands = TCommandAccess::State(*F);
				if (Commands)
				{
					Revision = Commands->Revision;
					Epoch = Commands->Epoch;
				}
			}
		}

		bool Current() const
		{
			if (!Source || Root(Source) != Form.Get())
				return false;
			if (Form.GetIdentity() && (!Form || Form.Get()->GetActionList().Get() != Actions.Get()))
				return false;
			return !Commands || (Commands->Revision == Revision && Commands->Epoch == Epoch);
		}
	};

	TComponentRef<TControl> Target;
	TComponentRef<TWinControl> Native;
	TComponentRef<TContextMenu>& Slot;
	TComponentRef<TContextMenu> Old, Next;
	std::shared_ptr<TMenuState> OldState, NextState;
	std::shared_ptr<const TPopupConsumers> PreviousOld, PreviousNext, Removed, Added;
	std::vector<TConsumer> Consumers;
	std::uint64_t Generation, ParentRevision, NativeGeneration = 0, OldMeaning = 0, NextMeaning = 0;
	HWND Window = nullptr;

	TControlWrite(TControl& C, TComponentRef<TContextMenu>& Binding, TComponentRef<TContextMenu> Value)
		: Target(C)
		, Slot(Binding)
		, Old(Binding)
		, Next(Value)
		, Generation(C.PopupGeneration_)
		, ParentRevision(C.ParentRevision_)
	{
		ValidateControl(C, Value);
		if (Generation == UINT64_MAX)
			throw std::overflow_error("Context generation exhausted.");
		if (auto* W = TControlAccess::Window(C))
		{
			Native = TComponentRef<TWinControl>(*W);
			Window = W->Handle_;
			NativeGeneration = W->NativeGeneration_;
		}
		if (Old)
		{
			OldState = Old.Get()->State_;
			PreviousOld = OldState->Consumers;
			OldMeaning = OldState->Meaning;
			Removed = OtherSlotUses(C, Slot) ? PreviousOld : PrepareConsumers(PreviousOld, Consumer(C), false);
		}
		if (Next)
		{
			NextState = Next.Get()->State_;
			PreviousNext = NextState->Consumers;
			NextMeaning = NextState->Meaning;
			Added = PrepareConsumers(PreviousNext, Consumer(C), true);
		}
		Consumers.emplace_back(Consumer(C));
		for (const auto& Registry : { PreviousOld, PreviousNext })
			if (Registry)
				for (const auto& Ref : *Registry)
					if (Ref)
						Consumers.emplace_back(Ref);
	}

	bool IsCurrent() const override
	{
		auto* C = Target.Get();
		if (!C || C->PopupGeneration_ != Generation || C->ParentRevision_ != ParentRevision)
			return false;
		if (Native.GetIdentity() && (!Native || Native.Get()->Handle_ != Window || Native.Get()->NativeGeneration_ != NativeGeneration))
			return false;
		if (OldState && (!Old || OldState->Meaning != OldMeaning || OldState->Consumers != PreviousOld))
			return false;
		if (NextState && (!Next || NextState->Meaning != NextMeaning || NextState->Consumers != PreviousNext))
			return false;
		return std::all_of(Consumers.begin(), Consumers.end(),
			[](const auto& C)
			{
				return C.Current();
			});
	}

	void Publish() noexcept override
	{
		PublishControl(*Target.Get(), Slot, Next, Removed, Added);
	}

	void Complete() override
	{
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		std::optional<TViewRetirement> Retirement;
		if (Native)
			Retirement = TDeferredAccess::Capture(*Native.Get(), TDeferredFailureSource::ControlViews);
		try
		{
			if (Native)
				Purge(*Native.Get());
			if (Target)
				if (auto* Form = Root(*Target.Get()))
					if (auto Commands = TCommandAccess::State(*Form))
						TCommandAccess::EndTracking(Commands);
			TCallbackFailureScope::Check();
		}
		catch (...)
		{
			if (Target && Target.Get()->PopupGeneration_ == Generation + 1 && Retirement)
				TDeferredAccess::Retire(*Retirement);
			throw;
		}
		if (!Target || Target.Get()->PopupGeneration_ != Generation + 1)
			throw std::logic_error("Prepared ContextMenu publication was superseded.");
	}
};

std::unique_ptr<TPreparedPropertyWrite> TPopupAccess::PrepareControl(
	TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
{
	const auto Ref = std::get<TComponentRef<TComponent>>(V[0]);
	auto* Menu = Ref.Get();
	if (Ref.GetIdentity() && !Menu)
		throw std::invalid_argument("ContextMenu requires a live Context Menu.");
	return std::make_unique<TControlWrite>(DescriptorReceiver<TControl>(C), DescriptorReceiver<TControl>(C).ContextMenu_,
		Menu ? TComponentRef<TContextMenu>(DescriptorReceiver<TContextMenu>(*Menu)) : TComponentRef<TContextMenu>{});
}

std::unique_ptr<TPreparedPropertyWrite> TPopupAccess::PrepareButtonDropDown(
	TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
{
	auto& Button = DescriptorReceiver<TButton>(Target);
	return std::make_unique<TControlWrite>(Button, Button.DropDownMenu_, StoredReferenceValue<TContextMenu>(Values.front()));
}
