namespace Detail
{
	struct TNativeUiDispatcher;

	struct TTimerClient
	{
		TComponentRef<TComponent> Owner;
		void (*Dispatch)(TComponent&, TNativeSession&);
	};

	struct TTimerService final
	{
		explicit TTimerService(TNativeSession& Session)
			: Native(Session)
		{
		}

		~TTimerService()
		{
			if (Window && !DestroyWindow(Window))
				FatalNativeCleanup();
		}

		TNativeSession& Native;
		HWND Window = nullptr;

		struct TRegistration
		{
			TTimerClient Client;
			bool NativeTimer;
		};

		std::unordered_map<UINT_PTR, TRegistration> Registrations;
		std::vector<TComponentRef<TTimer>> Timers;

		TNativeUiDispatcher* Dispatcher = nullptr;
		static constexpr UINT DispatcherMessage = WM_APP + 0x51B;
		static void DispatchWork(TNativeUiDispatcher&);
		static constexpr UINT ProcessMessage = WM_APP + 0x51A;

		static LRESULT CALLBACK WindowProc(HWND W, UINT Message, WPARAM Id, LPARAM Data)
		{
			if (Message == WM_NCCREATE)
			{
				auto* Creation = reinterpret_cast<CREATESTRUCTW*>(Data);
				SetWindowLongPtrW(W, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(Creation->lpCreateParams));
			}
			if (Message != WM_TIMER && Message != ProcessMessage && Message != DispatcherMessage)
				return DefWindowProcW(W, Message, Id, Data);
			auto& Service = *reinterpret_cast<TTimerService*>(GetWindowLongPtrW(W, GWLP_USERDATA));
			if (Message == DispatcherMessage)
			{
				if (Service.Dispatcher)
					DispatchWork(*Service.Dispatcher);
				return 0;
			}
			if (Message == ProcessMessage)
			{
				auto Session = ExistingSession(Service.Native.Context);
				try
				{
					TDispatchScope Scope(Session->Context);
					DispatchProcessWake(*Session, Id, Data);
				}
				catch (...)
				{
					Session->Report(std::current_exception());
				}
				return 0;
			}
			const auto Found = Service.Registrations.find(Id);
			if (Found == Service.Registrations.end())
				return 0;
			const auto Client = Found->second.Client;
			// A callback may retire its registration and the last owner of the session.
			auto Session = ExistingSession(Service.Native.Context);
			try
			{
				TDispatchScope Scope(Session->Context);
				if (auto* Owner = Client.Owner.Get())
					Client.Dispatch(*Owner, *Session);
			}
			catch (...)
			{
				Session->Report(std::current_exception());
			}
			return 0;
		}

		HWND EnsureWindow()
		{
			if (!Window)
			{
				const auto& Class = Native.AuxiliaryWindowClass(WindowProc, TWindowClassKind::Timer);
				Window = CreateWindowExW(0, Class.Name(), L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, Class.Module(), this);
				if (!Window)
					NativeError("Create timer receiver");
			}
			return Window;
		}

		UINT_PTR NextRegistration()
		{
			EnsureWindow();
			static thread_local UINT_PTR NextId = 1;
			if (!NextId)
				throw std::overflow_error("Timer registration identities exhausted.");
			return NextId++;
		}

		UINT_PTR Post(TTimerClient Client)
		{
			const auto Id = NextRegistration();
			Registrations.emplace(Id, TRegistration{ std::move(Client), false });
			if (!PostMessageW(Window, WM_TIMER, Id, 0))
			{
				const auto Error = GetLastError();
				Registrations.erase(Id);
				throw std::system_error(static_cast<int>(Error), std::system_category(), "Queue timer dispatch");
			}
			return Id;
		}

		UINT_PTR Start(TTimerClient Client, std::uint32_t Interval)
		{
			const auto Id = NextRegistration();
			Registrations.emplace(Id, TRegistration{ std::move(Client), true });
			if (!SetTimer(Window, Id, Interval, nullptr))
			{
				const auto Error = GetLastError();
				Registrations.erase(Id);
				throw std::system_error(static_cast<int>(Error), std::system_category(), "SetTimer");
			}
			return Id;
		}

		void Stop(UINT_PTR Id) noexcept
		{
			if (!Id)
				return;
			const auto Found = Registrations.find(Id);
			if (Found == Registrations.end())
				FatalNativeCleanup();
			if (Found->second.NativeTimer && !KillTimer(Window, Id))
				FatalNativeCleanup();
			Registrations.erase(Found);
		}

		void ReadinessChanged() noexcept
		{
			for (const auto& Ref : Timers)
			{
				if (auto* Timer = Ref.Get())
				{
					try
					{
						Timer->Configure(Timer->Interval_, Timer->Enabled_, Timer->OnTimer_.GetReceiver().Get(), false);
					}
					catch (...)
					{
						Native.Report(std::current_exception());
					}
				}
			}
		}
	};
}

TTimer::TTimer(TConstructionKey Key)
	: TComponent(Key)
	, OnTimer_(*this)
{
	Detail::TEventBindingAccess::SetChanging(OnTimer_, BindingChanging);
	if (GetMode() == TCreationMode::Runtime)
	{
		Session_ = Detail::TNativeSession::Acquire(GetContext());
		if (!Session_->Timers)
			Session_->Timers = std::make_unique<Detail::TTimerService>(*Session_);
		Session_->ObserveReadiness();
		Session_->Timers->Timers.emplace_back(*this);
	}
}

TTimer::~TTimer() noexcept = default;

void TTimer::PrepareDisposal() noexcept
{
	if (Session_)
	{
		Session_->Timers->Stop(std::exchange(Registration_, 0));
		std::erase_if(Session_->Timers->Timers,
			[this](const auto& Ref)
			{
				return Ref.GetIdentity() == GetIdentity();
			});
	}
	TComponent::PrepareDisposal();
}

void TTimer::Configure(std::uint32_t Period, bool Enable, TComponent* Receiver, bool Restart)
{
	if (!Session_)
		return;
	const bool Run = Enable && Period && IsApplicationReady() && Receiver && Receiver->IsApplicationReady();
	if (Run && Registration_ && !Restart)
		return;
	const auto Id = Run ? Session_->Timers->Start({ TComponentRef<TComponent>(*this),
													  [](TComponent& Source, Detail::TNativeSession&)
													  {
														  static_cast<TTimer&>(Source).OnTimer_.Invoke();
													  } },
							  Period)
						: 0;
	Session_->Timers->Stop(std::exchange(Registration_, Id));
}

void TTimer::BindingChanging(TComponent& Source, TComponent* Receiver)
{
	auto& Timer = static_cast<TTimer&>(Source);
	Timer.Configure(Timer.Interval_, Timer.Enabled_, Receiver, true);
}

std::uint32_t TTimer::GetInterval() const
{
	GetContext().CheckThread();
	return Interval_;
}

void TTimer::SetInterval(std::uint32_t Value)
{
	CheckMutable();
	if (Value == Interval_)
		return;
	Configure(Value, Enabled_, OnTimer_.GetReceiver().Get(), true);
	Interval_ = Value;
}

bool TTimer::GetEnabled() const
{
	GetContext().CheckThread();
	return Enabled_;
}

void TTimer::SetEnabled(bool Value)
{
	CheckMutable();
	if (Value == Enabled_)
		return;
	Configure(Interval_, Value, OnTimer_.GetReceiver().Get(), false);
	Enabled_ = Value;
}

TEvent<>& TTimer::GetOnTimer() noexcept
{
	return OnTimer_;
}

struct TTimer::TWrite final : TPreparedPropertyWrite
{
	TComponentRef<TTimer> Target;
	TPropertyValue Value;

	explicit TWrite(TTimer& Timer, const TPropertyValue& Candidate)
		: Target(Timer)
		, Value(Candidate)
	{
	}

	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> After)
	{
		return std::make_unique<TWrite>(Detail::DescriptorReceiver<TTimer>(C), After.front());
	}

	bool IsCurrent() const override
	{
		return static_cast<bool>(Target);
	}

	void Publish() noexcept override
	{
		auto& Timer = *Target.Get();
		if (Timer.Registration_)
			Timer.Session_->Timers->Stop(std::exchange(Timer.Registration_, 0));
		if (const auto* EnabledValue = std::get_if<bool>(&Value))
			Timer.Enabled_ = *EnabledValue;
		else
			Timer.Interval_ = static_cast<std::uint32_t>(std::get<std::int64_t>(Value));
	}

	void Complete() override
	{
		auto& Timer = *Target.Get();
		Timer.Configure(Timer.Interval_, Timer.Enabled_, Timer.OnTimer_.GetReceiver().Get(), false);
	}
};

const TClassIdentity& TTimer::StaticIdentity()
{
	static const TClassIdentity Identity("TTimer", &TComponent::StaticIdentity());
	return Identity;
}

const TClassDescriptor& TTimer::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		const std::array Properties{ MakeProperty<TTimer, bool, &TTimer::GetEnabled, &TTimer::SetEnabled>("Enabled", nullptr, Persistent, nullptr,
										 L"Allow the bound timer to run in a Runtime session.", {}, TWrite::Prepare)
										 .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTimer, std::int64_t, &TTimer::GetInterval, &TTimer::SetInterval>("Interval", nullptr, Persistent, nullptr,
				L"Requested time between UI-thread ticks, in milliseconds. Zero stops the timer.", {}, TWrite::Prepare)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array Events{ MakeEvent<TTimer, &TTimer::GetOnTimer>("OnTimer", L"When a live enabled timer receives a tick. Sender is the timer.")
				.WithCategory(TPropertyCategory::Action) };
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), { Properties.begin(), Properties.end() },
			{ Events.begin(), Events.end() }, TClassConstruction::Concrete, { { "Enabled", true }, { "Interval", std::int64_t{ 1000 } } });
	}();
	return Type;
}

const TClassIdentity& TTimer::GetClassIdentity() const
{
	return StaticIdentity();
}
