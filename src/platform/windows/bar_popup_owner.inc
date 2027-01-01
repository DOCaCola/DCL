namespace Detail
{
	TPopupConsumer TPopupAccess::Consumer(TToolBarButton& Item)
	{
		static constexpr TPopupConsumerOperations Operations{ +[](TComponent& Source) -> const TControl*
			{
				return TBarAccess::Owner(static_cast<TToolBarButton&>(Source));
			},
			+[](TComponent& Source)
			{
				if (auto* Bar = TBarAccess::Owner(static_cast<TToolBarButton&>(Source)))
				{
					const auto State = TBarAccess::State(*Bar);
					TBarAccess::CounterCapacity(State).Ordinary(2, 2);
					TBarAccess::PrepareRetirement(State);
				}
			},
			+[](TComponent& Source) noexcept
			{
				if (auto* Bar = TBarAccess::Owner(static_cast<TToolBarButton&>(Source)))
					TBarAccess::Advance(TBarAccess::State(*Bar));
			},
			+[](TComponent& Source)
			{
				if (auto* Bar = TBarAccess::Owner(static_cast<TToolBarButton&>(Source)))
					TBarAccess::Refresh(*Bar, true, true);
			} };
		return { TComponentRef<TComponent>(Item), &Operations };
	}

	void TPopupAccess::ConsumerDisposed(TToolBarButton& Item) noexcept
	{
		try
		{
			if (Item.GetDropDownMenu())
				if (auto* Form = ComponentCommandRoot(Item, TBarAccess::Owner(Item), nullptr, nullptr))
					if (auto Commands = TCommandAccess::State(*Form))
						TCommandAccess::EndTracking(Commands);
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
	}

	void TPopupAccess::ValidateToolbar(TToolBarButton& Item, TComponentRef<TContextMenu> Value)
	{
		if (Value.GetIdentity() && Item.Kind_ != TToolBarButtonStyle::DropDown)
			throw std::invalid_argument("Only DropDown accepts a menu.");
		if (Value.GetIdentity())
		{
			auto* Menu = Value.Get();
			if (!Menu)
				throw std::invalid_argument("DropDownMenu requires a live popup.");
			Item.CheckRelationship(*Menu);
			if (Item.GetMode() != Menu->GetMode())
				throw std::invalid_argument("DropDownMenu requires matching creation mode.");
			Validate(*Menu, Consumer(Item));
		}
	}

	void TPopupAccess::PublishToolbar(TToolBarButton& Item, TComponentRef<TContextMenu> Value, const std::shared_ptr<const TPopupConsumers>& Removed,
		const std::shared_ptr<const TPopupConsumers>& Added) noexcept
	{
		if (Item.Popup_)
			Item.Popup_.Get()->State_->Consumers = Removed;
		if (Value)
			Value.Get()->State_->Consumers = Added;
		Item.Popup_ = Value;
	}

	void TPopupAccess::Set(TToolBarButton& Item, TComponentRef<TContextMenu> Value)
	{
		if (Value.GetIdentity() && Item.Kind_ != TToolBarButtonStyle::DropDown)
			throw std::invalid_argument("Only DropDown accepts a menu.");
		if (Item.Popup_.GetIdentity() == Value.GetIdentity())
			return;
		ValidateToolbar(Item, Value);
		const auto Old = Item.Popup_;
		const auto Removed = Old ? PrepareConsumers(Old.Get()->State_->Consumers, Consumer(Item), false) : nullptr;
		const auto Added = Value ? PrepareConsumers(Value.Get()->State_->Consumers, Consumer(Item), true) : nullptr;
		auto Plan = TBarAccess::PrepareItemChange(Item, {}, {}, true, true);
		Plan.CheckCurrent();
		PublishToolbar(Item, Value, Removed, Added);
		TBarAccess::ItemChanged(Item, Plan);
	}
}
