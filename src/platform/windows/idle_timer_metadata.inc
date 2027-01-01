namespace Detail
{
	void ValidateIdleTimerEdge(std::int64_t Value)
	{
		if (Value < 0 || Value > 2)
			throw std::invalid_argument("Invalid idle timer transition.");
	}
} // namespace Detail

bool TIdleTimer::GetEnabled() const
{
	GetContext().CheckThread();
	return State_->Enabled;
}

void TIdleTimer::SetEnabled(bool Value)
{
	CheckMutable();
	if (State_->Enabled == Value)
		return;
	State_->Enabled = Value;
	++State_->Revision;
	State_->Gate = false;
	State_->Refresh();
}

std::uint32_t TIdleTimer::GetInterval() const
{
	GetContext().CheckThread();
	return State_->Interval;
}

void TIdleTimer::SetInterval(std::uint32_t Value)
{
	CheckMutable();
	if (State_->Interval == Value)
		return;
	State_->Interval = Value;
	State_->Refresh();
}

bool TIdleTimer::GetAutoEnabled() const
{
	GetContext().CheckThread();
	return State_->AutoEnabled;
}

void TIdleTimer::SetAutoEnabled(bool Value)
{
	CheckMutable();
	if (State_->AutoEnabled == Value)
		return;
	State_->AutoEnabled = Value;
	++State_->Revision;
	State_->Gate = false;
	State_->Refresh();
}

TIdleTimerAutoEvent TIdleTimer::GetAutoStartEvent() const
{
	GetContext().CheckThread();
	return State_->Start;
}

void TIdleTimer::SetAutoStartEvent(TIdleTimerAutoEvent Value)
{
	CheckMutable();
	Detail::ValidateIdleTimerEdge(static_cast<std::int64_t>(Value));
	if (State_->Start == Value)
		return;
	State_->Start = Value;
}

TIdleTimerAutoEvent TIdleTimer::GetAutoEndEvent() const
{
	GetContext().CheckThread();
	return State_->End;
}

void TIdleTimer::SetAutoEndEvent(TIdleTimerAutoEvent Value)
{
	CheckMutable();
	Detail::ValidateIdleTimerEdge(static_cast<std::int64_t>(Value));
	if (State_->End == Value)
		return;
	State_->End = Value;
}

struct TIdleTimer::TWrite final : TPreparedPropertyWrite
{
	enum class TField
	{
		Enabled,
		Interval,
		AutoEnabled,
		AutoStartEvent,
		AutoEndEvent
	};
	TComponentRef<TIdleTimer> Self;
	TField Field;
	TPropertyValue Value;

	TWrite(TIdleTimer& Timer, TField F, const TPropertyValue& V)
		: Self(Timer)
		, Field(F)
		, Value(V)
	{
	}

	template<TField F>
	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> After)
	{
		return std::make_unique<TWrite>(Detail::DescriptorReceiver<TIdleTimer>(C), F, After.front());
	}

	bool IsCurrent() const override
	{
		return static_cast<bool>(Self);
	}

	void Publish() noexcept override
	{
		auto& S = *Self.Get()->State_;
		switch (Field)
		{
			case TField::Enabled:
				if (S.Enabled != std::get<bool>(Value))
				{
					++S.Revision;
					S.Gate = false;
				}
				S.Enabled = std::get<bool>(Value);
				break;
			case TField::Interval:
				S.Interval = static_cast<std::uint32_t>(std::get<std::int64_t>(Value));
				break;
			case TField::AutoEnabled:
				if (S.AutoEnabled != std::get<bool>(Value))
				{
					++S.Revision;
					S.Gate = false;
				}
				S.AutoEnabled = std::get<bool>(Value);
				break;
			case TField::AutoStartEvent:
				S.Start = static_cast<TIdleTimerAutoEvent>(std::get<std::int64_t>(Value));
				break;
			case TField::AutoEndEvent:
				S.End = static_cast<TIdleTimerAutoEvent>(std::get<std::int64_t>(Value));
				break;
		}
	}

	void Complete() override
	{
		if (Self)
			Self.Get()->State_->Refresh();
	}
};

const TClassIdentity& TIdleTimer::StaticIdentity()
{
	static const TClassIdentity Identity("TIdleTimer", &TComponent::StaticIdentity());
	return Identity;
}

const TClassDescriptor& TIdleTimer::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using F = TWrite::TField;
		constexpr auto P = TPropertyRole::PersistentValue;
		const TPropertyChoice Choices[]{ { std::int64_t{ 0 }, L"OnIdle" }, { std::int64_t{ 1 }, L"OnIdleEnd" },
			{ std::int64_t{ 2 }, L"OnUserInput" } };
		const auto Edge = [&]<auto Get, auto Set>(const char* Name, const wchar_t* Description, auto Prepare)
		{
			return TPropertyDescriptor(
				Name, TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>((Detail::DescriptorReceiver<TIdleTimer>(C).*Get)());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					(Detail::DescriptorReceiver<TIdleTimer>(C).*Set)(static_cast<TIdleTimerAutoEvent>(std::get<std::int64_t>(V)));
				},
				nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::ValidateIdleTimerEdge(std::get<std::int64_t>(V));
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TIdleTimer>(C);
				},
				Description, Choices, TReferenceLoadPhase::References, nullptr, Prepare)
				.WithCategory(TPropertyCategory::Behavior);
		};
		const std::array Properties{
			MakeProperty<TIdleTimer, bool, &TIdleTimer::GetEnabled, &TIdleTimer::SetEnabled>(
				"Enabled", nullptr, P, nullptr, L"Allow the timer to run when its scheduling conditions are met.", {}, TWrite::Prepare<F::Enabled>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TIdleTimer, std::int64_t, &TIdleTimer::GetInterval, &TIdleTimer::SetInterval>(
				"Interval", nullptr, P, nullptr, L"Requested tick period in milliseconds. Zero disarms the timer.", {}, TWrite::Prepare<F::Interval>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TIdleTimer, bool, &TIdleTimer::GetAutoEnabled, &TIdleTimer::SetAutoEnabled>("AutoEnabled", nullptr, P, nullptr,
				L"Use application idle and input transitions to control the timer.", {}, TWrite::Prepare<F::AutoEnabled>)
				.WithCategory(TPropertyCategory::Behavior),
			Edge.operator()<&TIdleTimer::GetAutoStartEvent, &TIdleTimer::SetAutoStartEvent>(
				"AutoStartEvent", L"Application transition that opens the automatic timer gate.", TWrite::Prepare<F::AutoStartEvent>),
			Edge.operator()<&TIdleTimer::GetAutoEndEvent, &TIdleTimer::SetAutoEndEvent>(
				"AutoEndEvent", L"Application transition that closes the automatic timer gate.", TWrite::Prepare<F::AutoEndEvent>),
		};
		const std::array Events{ MakeEvent<TIdleTimer, &TIdleTimer::GetOnStartTimer>(
									 "OnStartTimer", L"After a timer registration starts. Sender is the idle timer.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TIdleTimer, &TIdleTimer::GetOnStopTimer>("OnStopTimer", L"After a timer registration stops. Sender is the idle timer.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TIdleTimer, &TIdleTimer::GetOnTimer>("OnTimer", L"When the timer receives a UI-thread tick. Sender is the idle timer.")
				.WithCategory(TPropertyCategory::Action) };
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), { Properties.begin(), Properties.end() },
			{ Events.begin(), Events.end() }, TClassConstruction::Concrete,
			{ { "Enabled", true }, { "Interval", std::int64_t{ 1000 } }, { "AutoEnabled", false }, { "AutoStartEvent", std::int64_t{ 0 } },
				{ "AutoEndEvent", std::int64_t{ 2 } } });
	}();
	return Type;
}

const TClassIdentity& TIdleTimer::GetClassIdentity() const
{
	return StaticIdentity();
}
