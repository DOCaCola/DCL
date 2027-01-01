namespace Detail
{
	struct TNativeUiDispatcher final : TUiDispatcherState
	{
		struct TJob
		{
			std::optional<TComponentRef<TComponent>> Owner;
			std::function<void()> Work;
		};

		explicit TNativeUiDispatcher(TUiContext& Context)
			: Session(TNativeSession::Acquire(Context))
		{
			Window = Session->MessageWindow();
			Session->Timers->Dispatcher = this;
		}

		bool Post(std::optional<TComponentRef<TComponent>> Owner, std::function<void()> Work) override
		{
			// Callable moves and destructors can run application code. Transfer only
			// the owning pointer while holding the queue lock.
			auto Job = std::make_unique<TJob>(std::move(Owner), std::move(Work));
			const std::lock_guard Lock(Mutex);
			if (!Window)
				return false;
			if (!Job->Work)
				throw std::invalid_argument("Queue requires a callback.");
			if (Job->Owner && !OwnerBelongsTo(*Job->Owner, Session->Context))
				throw std::invalid_argument("Dispatcher and owner must belong to the same context.");
			Pending.push_back(std::move(Job));
			if (!WakePending && !PostWake())
			{
				const auto Error = GetLastError();
				Job = std::move(Pending.back());
				Pending.pop_back();
				throw std::system_error(static_cast<int>(Error), std::system_category(), "Post UI dispatcher wake");
			}
			return true;
		}

		// Called with Mutex held. A posted wake stays available to a nested modal loop.
		bool PostWake()
		{
			WakePending = PostMessageW(Window, TTimerService::DispatcherMessage, 0, 0) != FALSE;
			return WakePending;
		}

		void Drain()
		{
			std::unique_lock Lock(Mutex);
			WakePending = false;
			while (!Pending.empty())
			{
				if (Pending.size() > 1 && !WakePending && !PostWake())
				{
					const auto Code = GetLastError();
					Lock.unlock();
					try
					{
						throw std::system_error(Code, std::system_category(), "Post UI dispatcher continuation");
					}
					catch (...)
					{
						Session->ReportFatal(std::current_exception());
						return;
					}
				}
				{
					TDispatchScope Dispatch(Session->Context);
					auto Job = std::move(Pending.front());
					Pending.pop_front();
					Lock.unlock();
					if (!Job->Owner || Job->Owner->Get())
						ApplicationCallback(Job->Work);
				}
				Lock.lock();
			}
		}

		void Close() noexcept override
		{
			{
				const std::lock_guard Lock(Mutex);
				Window = nullptr;
			}
			Session->Timers->Dispatcher = nullptr;
			Pending.clear();
			Session.reset();
		}

		std::shared_ptr<TNativeSession> Session;
		std::mutex Mutex;
		HWND Window = nullptr;
		bool WakePending = false;
		std::deque<std::unique_ptr<TJob>> Pending;
	};

	void TTimerService::DispatchWork(TNativeUiDispatcher& State)
	{
		try
		{
			State.Drain();
		}
		catch (...)
		{
			State.Session->Report(std::current_exception());
		}
	}
} // namespace Detail

TUiDispatcher TUiContext::GetDispatcher()
{
	CheckThread();
	if (!Dispatcher_)
		Dispatcher_ = std::make_shared<Detail::TNativeUiDispatcher>(*this);
	return TUiDispatcher(Dispatcher_);
}

bool TUiDispatcher::Queue(std::function<void()> Work) const
{
	return State_ && State_->Post(std::nullopt, std::move(Work));
}

bool TUiDispatcher::Queue(TComponentRef<TComponent> Owner, std::function<void()> Work) const
{
	return State_ && State_->Post(std::move(Owner), std::move(Work));
}
