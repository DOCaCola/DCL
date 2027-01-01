namespace Detail
{
	struct TIdleTimerState
	{
		using Edge = TIdleTimerAutoEvent;

		explicit TIdleTimerState(TIdleTimer& Timer)
			: Self(Timer)
			, Tick(Timer)
			, Started(Timer)
			, Stopped(Timer)
		{
		}

		TComponentRef<TIdleTimer> Self;
		TEvent<> Tick, Started, Stopped;
		std::shared_ptr<TNativeSession> Session;
		UINT_PTR Registration = 0, ReadinessPost = 0;
		std::uint32_t Interval = 1000, ArmedInterval = 0;
		bool Enabled = true, AutoEnabled = false, Gate = false, FireOnIdle = false;
		Edge Start = Edge::OnIdle, End = Edge::OnUserInput;
		std::uint64_t Revision = 0;

		bool CanTick() const
		{
			const auto* Timer = Self.Get();
			auto* Target = Tick.GetReceiver().Get();
			return Timer && Timer->IsApplicationReady() && !Session->Stopped && !Session->Error && Enabled && Target && Target->IsApplicationReady();
		}

		bool WantsTimer() const
		{
			return Interval && (!AutoEnabled || Gate) && CanTick();
		}

		void Retire() noexcept
		{
			Session->Timers->Stop(std::exchange(Registration, 0));
			Session->Timers->Stop(std::exchange(ReadinessPost, 0));
			++Revision;
			Gate = false;
		}

		static void DispatchTick(TComponent& Source, TNativeSession&)
		{
			auto& S = *static_cast<TIdleTimer&>(Source).State_;
			if (S.ArmedInterval == S.Interval && S.WantsTimer())
				S.Tick.Invoke();
		}

		void Refresh(bool NewBinding = false)
		{
			if (!Session)
				return;
			TDispatchScope Scope(Session->Context);
			const auto Ref = Self;
			if (Registration && (NewBinding || ArmedInterval != Interval || !WantsTimer()))
			{
				Session->Timers->Stop(std::exchange(Registration, 0));
				Stopped.Invoke();
			}
			if (!Ref || Registration || !WantsTimer())
				return;
			Registration = Session->Timers->Start({ Self, DispatchTick }, Interval);
			ArmedInterval = Interval;
			Started.Invoke();
		}

		void EdgeReceived(Edge Value)
		{
			if (!Enabled || !AutoEnabled || Session->Stopped || Session->Error || !Self.Get()->IsApplicationReady())
				return;
			const auto Version = Revision;
			const auto Ref = Self;
			if (End == Value && Gate)
			{
				Gate = false;
				Refresh();
			}
			if (Ref && Revision == Version && Start == Value && !Gate)
			{
				Gate = true;
				Refresh();
			}
		}
	};

	struct TIdleTimerService
	{
		std::vector<TComponentRef<TIdleTimer>> Timers;

		// Construction, ownership publication and receiver invalidation cannot run application callbacks.
		static void QueueRefresh(TIdleTimer& Timer)
		{
			auto& S = *Timer.State_;
			if (!Timer.IsApplicationReady())
			{
				if (S.Registration || S.ReadinessPost)
					S.Retire();
				return;
			}
			if (S.ReadinessPost || S.WantsTimer() == (S.Registration != 0))
				return;
			S.ReadinessPost = S.Session->Timers->Post({ S.Self, CompleteReadiness });
		}

		static void CompleteReadiness(TComponent& Source, TNativeSession&)
		{
			auto& State = *static_cast<TIdleTimer&>(Source).State_;
			State.Session->Timers->Stop(std::exchange(State.ReadinessPost, 0));
			State.Refresh();
		}

		void Ready()
		{
			for (const auto& Ref : Timers)
				if (auto* Timer = Ref.Get())
					QueueRefresh(*Timer);
		}

		bool RunIdleWork(bool& Done) const
		{
			const auto Next = [&]() -> TEvent<>*
			{
				for (const auto& Ref : Timers)
				{
					auto* Timer = Ref.Get();
					if (!Timer)
						continue;
					auto& State = *Timer->State_;
					if (State.AutoEnabled && State.FireOnIdle && State.CanTick())
						return &State.Tick;
				}
				return nullptr;
			};
			auto* Tick = Next();
			if (!Tick)
				return false;
			Tick->Invoke();
			Done = !Next();
			return true;
		}

		void Publish(TIdleTimerAutoEvent Edge)
		{
			std::vector<TComponentRef<TIdleTimer>> Snapshot;
			for (const auto& Ref : Timers)
			{
				auto* Timer = Ref.Get();
				if (!Timer || !Timer->State_->AutoEnabled)
					continue;
				auto& State = *Timer->State_;
				if (Edge == TIdleTimerAutoEvent::OnUserInput)
					State.FireOnIdle = false;
				if (State.Enabled && (State.Start == Edge || State.End == Edge))
					Snapshot.push_back(Ref);
			}
			for (const auto& Ref : Snapshot)
				if (auto* Timer = Ref.Get())
					Timer->State_->EdgeReceived(Edge);
		}

		void Reset() noexcept
		{
			for (const auto& Ref : Timers)
				if (auto* Timer = Ref.Get())
					Timer->State_->Retire();
		}
	};

	void StopIdleTimers(TNativeSession& Session) noexcept
	{
		Session.InIdleEpisode = false;
		if (Session.IdleTimers)
			Session.IdleTimers->Reset();
	}
} // namespace Detail

TIdleTimer::TIdleTimer(TConstructionKey Key)
	: TComponent(Key)
	, State_(std::make_unique<Detail::TIdleTimerState>(*this))
{
	if (GetMode() != TCreationMode::Runtime)
		return;
	auto& S = *State_;
	S.Session = Detail::TNativeSession::Acquire(GetContext());
	auto& Session = *S.Session;
	if (!Session.Timers)
		Session.Timers = std::make_unique<Detail::TTimerService>(Session);
	if (!Session.IdleTimers)
		Session.IdleTimers = std::make_unique<Detail::TIdleTimerService>();
	Session.ObserveReadiness();
	Detail::TEventBindingAccess::SetChanged(S.Tick,
		[](TComponent& C)
		{
			static_cast<TIdleTimer&>(C).State_->Refresh(true);
		});
	Session.IdleTimers->Timers.emplace_back(*this);
}

TIdleTimer::~TIdleTimer() noexcept = default;

void TIdleTimer::PrepareDisposal() noexcept
{
	auto& S = *State_;
	if (S.Session)
	{
		S.Retire();
		std::erase_if(S.Session->IdleTimers->Timers,
			[this](const auto& Ref)
			{
				return Ref.GetIdentity() == GetIdentity();
			});
	}
	TComponent::PrepareDisposal();
}

bool TIdleTimer::GetFireOnIdle() const
{
	GetContext().CheckThread();
	return State_->FireOnIdle;
}

void TIdleTimer::SetFireOnIdle(bool Value)
{
	CheckMutable();
	State_->FireOnIdle = Value;
}

TEvent<>& TIdleTimer::GetOnTimer() noexcept
{
	return State_->Tick;
}

TEvent<>& TIdleTimer::GetOnStartTimer() noexcept
{
	return State_->Started;
}

TEvent<>& TIdleTimer::GetOnStopTimer() noexcept
{
	return State_->Stopped;
}
