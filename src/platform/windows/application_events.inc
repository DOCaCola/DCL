struct TApplicationEvents::TState
{
	TState(TApplicationEvents& Owner, bool NeedsOwner)
		: OnShowHint(Owner)
		, OnHint(Owner)
		, OnActivate(Owner)
		, OnDeactivate(Owner)
		, OnTitleChange(Owner)
		, OnMinimize(Owner)
		, OnRestore(Owner)
		, OnSettingChange(Owner)
		, OnIdle(Owner)
		, OnModalBegin(Owner)
		, OnModalEnd(Owner)
		, OnMessage(Owner)
		, OnShortCut(Owner)
		, OnActionUpdate(Owner)
		, OnActionExecute(Owner)
		, OnException(Owner)
		, OnHelp(Owner)
		, RequiresOwner(NeedsOwner)
	{
	}

	TEvent<std::wstring&, bool&> OnShowHint;
	TEvent<> OnHint, OnActivate, OnDeactivate, OnTitleChange, OnMinimize, OnRestore;
	TEvent<UINT, const std::wstring&> OnSettingChange;
	TEvent<bool&> OnIdle;
	TEvent<> OnModalBegin, OnModalEnd;
	TEvent<const MSG&, bool&> OnMessage;
	TEvent<const TShortcut&, bool&> OnShortCut;
	TEvent<TAction&, bool&> OnActionUpdate, OnActionExecute;
	TEvent<const std::exception_ptr&> OnException;
	TEvent<const std::wstring&, bool&> OnHelp;
	TComponentRef<THTMLHelpDatabase> HelpDatabase;
	std::shared_ptr<Detail::TNativeSession> Session;
	bool RequiresOwner;

	bool Available(const TApplicationEvents& Source) const
	{
		return (!RequiresOwner || Source.GetOwner()) && Source.IsApplicationReady();
	}
};

namespace Detail
{
	template<class Getter>
	bool TApplicationEventSource::HasListener(Getter Event) const
	{
		return Depth &&
			std::any_of(Subscribers.begin(), Subscribers.end(),
				[&](const auto& Ref)
				{
					auto* Subscriber = Ref.Get();
					if (!Subscriber || !Subscriber->State_->Available(*Subscriber))
						return false;
					auto* Receiver = (Subscriber->*Event)().GetReceiver().Get();
					return Receiver && Receiver->IsApplicationReady();
				});
	}

	template<class Getter, class Invoke>
	void TApplicationEventSource::Dispatch(Getter Event, Invoke Call)
	{
		if (!HasListener(Event))
			return;
		const auto Snapshot = Subscribers;
		bool Cancelled = false;

		struct TFrame
		{
			bool*& Current;
			bool* Previous;

			~TFrame()
			{
				Current = Previous;
			}
		} Frame{ Cancellation, std::exchange(Cancellation, &Cancelled) };

		for (auto It = Snapshot.rbegin(); It != Snapshot.rend() && !Cancelled; ++It)
		{
			auto* Subscriber = It->Get();
			if (Subscriber && Subscriber->State_->Available(*Subscriber) && !Call((Subscriber->*Event)()))
				break;
		}
	}

	template<class Getter, class... Args>
	void TApplicationEventSource::Publish(TNativeSession& Session, Getter Event, Args&... Arguments) noexcept
	{
		try
		{
			const auto Prior = Session.Error;
			Dispatch(Event,
				[&](auto& Slot)
				{
					Slot.Invoke(Arguments...);
					return Session.Error == Prior;
				});
		}
		catch (...)
		{
			Session.Report(std::current_exception());
		}
	}

	template<class Getter, class Argument, class Current>
	bool TApplicationEventSource::Offer(Getter Event, Argument& Value, Current IsCurrent)
	{
		bool Handled = false;
		Dispatch(Event,
			[&](auto& Slot)
			{
				Slot.Invoke(Value, Handled);
				return !Handled && IsCurrent();
			});
		return Handled;
	}

	void TApplicationEventSource::ObserveException(TNativeSession& Session) noexcept
	{
		if (Depth != 1 || !std::exchange(ExceptionPending, false))
			return;
		const auto Original = Session.Error;
		try
		{
			Dispatch(&TApplicationEvents::GetOnException,
				[&](auto& Slot)
				{
					Slot.Invoke(Original);
					return true;
				});
		}
		catch (...)
		{
			// An observer cannot replace the terminal exception or re-enter notification.
		}
	}

	void TApplicationEventSource::Activation(TNativeSession& Session, bool Active)
	{
		if (!Depth || Active == AppActive)
			return;
		AppActive = Active;
		Publish(Session, Active ? &TApplicationEvents::GetOnActivate : &TApplicationEvents::GetOnDeactivate);
	}

	void TApplicationEventSource::WindowState(TNativeSession& Session, HWND Window)
	{
		const bool Minimized = IsIconic(Window) != FALSE;
		if (Minimized == AppMinimized)
			return;
		AppMinimized = Minimized;
		Publish(Session, Minimized ? &TApplicationEvents::GetOnMinimize : &TApplicationEvents::GetOnRestore);
	}

	void TApplicationEventSource::SettingChange(TNativeSession& Session, UINT Flag, LPCWSTR Section)
	{
		if (!HasListener(&TApplicationEvents::GetOnSettingChange))
			return;
		const std::wstring Name(Section ? Section : L"");
		Publish(Session, &TApplicationEvents::GetOnSettingChange, Flag, Name);
	}

	struct TApplicationEventScope
	{
		TNativeSession& Session;
		TApplicationEventSource& Source;

		explicit TApplicationEventScope(TNativeSession& Value)
			: Session(Value)
			, Source(Value.ApplicationEvents)
		{
			++Source.Depth;
		}

		~TApplicationEventScope()
		{
			Source.ObserveException(Session);
			if (!--Source.Depth)
			{
				Source.AppActive.reset();
				Source.AppMinimized = false;
			}
		}

		TApplicationEventScope(const TApplicationEventScope&) = delete;
	};

	struct TModalEventScope : TApplicationEventScope
	{
		bool Began;

		TModalEventScope(TNativeSession& Value, bool Ready)
			: TApplicationEventScope(Value)
			, Began(Ready)
		{
			if (Began)
				Source.Publish(Session, &TApplicationEvents::GetOnModalBegin);
		}

		~TModalEventScope()
		{
			if (Began)
				Source.Publish(Session, &TApplicationEvents::GetOnModalEnd);
			Session.HandleExceptions(GetActiveWindow());
		}
	};
}

TApplicationEvents::TApplicationEvents(TConstructionKey Key)
	: TApplicationEvents(Key, nullptr)
{
}

TApplicationEvents::TApplicationEvents(TConstructionKey Key, TOwnerPredicate OwnerCheck)
	: TComponent(Key, OwnerCheck)
	, State_(std::make_unique<TState>(*this, OwnerCheck != nullptr))
{
	if (GetMode() == TCreationMode::Runtime)
	{
		State_->Session = Detail::TNativeSession::Acquire(GetContext());
		State_->Session->ApplicationEvents.Subscribers.emplace_back(*this);
	}
}

TApplicationEvents::~TApplicationEvents() noexcept = default;

void TApplicationEvents::PrepareDisposal() noexcept
{
	if (State_->Session)
		std::erase_if(State_->Session->ApplicationEvents.Subscribers,
			[this](const auto& Ref)
			{
				return Ref.GetIdentity() == GetIdentity();
			});
	TComponent::PrepareDisposal();
}

void TApplicationEvents::Activate()
{
	CheckMutable();
	if (!State_->Session)
		return;
	auto& Subscribers = State_->Session->ApplicationEvents.Subscribers;
	const auto Position = std::find_if(Subscribers.begin(), Subscribers.end(),
		[this](const auto& Ref)
		{
			return Ref.GetIdentity() == GetIdentity();
		});
	std::rotate(Position, std::next(Position), Subscribers.end());
}

void TApplicationEvents::CancelDispatch()
{
	GetContext().CheckThread();
	if (State_->Session && State_->Session->ApplicationEvents.Cancellation)
		*State_->Session->ApplicationEvents.Cancellation = true;
}

TEvent<std::wstring&, bool&>& TApplicationEvents::GetOnShowHint() noexcept
{
	return State_->OnShowHint;
}

TEvent<>& TApplicationEvents::GetOnHint() noexcept
{
	return State_->OnHint;
}

TEvent<>& TApplicationEvents::GetOnActivate() noexcept
{
	return State_->OnActivate;
}

TEvent<>& TApplicationEvents::GetOnDeactivate() noexcept
{
	return State_->OnDeactivate;
}

TEvent<>& TApplicationEvents::GetOnTitleChange() noexcept
{
	return State_->OnTitleChange;
}

TEvent<>& TApplicationEvents::GetOnMinimize() noexcept
{
	return State_->OnMinimize;
}

TEvent<>& TApplicationEvents::GetOnRestore() noexcept
{
	return State_->OnRestore;
}

TEvent<UINT, const std::wstring&>& TApplicationEvents::GetOnSettingChange() noexcept
{
	return State_->OnSettingChange;
}

TEvent<bool&>& TApplicationEvents::GetOnIdle() noexcept
{
	return State_->OnIdle;
}

TEvent<>& TApplicationEvents::GetOnModalBegin() noexcept
{
	return State_->OnModalBegin;
}

TEvent<>& TApplicationEvents::GetOnModalEnd() noexcept
{
	return State_->OnModalEnd;
}

TEvent<const MSG&, bool&>& TApplicationEvents::GetOnMessage() noexcept
{
	return State_->OnMessage;
}

TEvent<const TShortcut&, bool&>& TApplicationEvents::GetOnShortCut() noexcept
{
	return State_->OnShortCut;
}

TEvent<TAction&, bool&>& TApplicationEvents::GetOnActionUpdate() noexcept
{
	return State_->OnActionUpdate;
}

TEvent<TAction&, bool&>& TApplicationEvents::GetOnActionExecute() noexcept
{
	return State_->OnActionExecute;
}

TEvent<const std::exception_ptr&>& TApplicationEvents::GetOnException() noexcept
{
	return State_->OnException;
}

TEvent<const std::wstring&, bool&>& TApplicationEvents::GetOnHelp() noexcept
{
	return State_->OnHelp;
}

const TClassIdentity& TApplicationEvents::StaticIdentity()
{
	static const TClassIdentity Identity("TApplicationEvents", &TComponent::StaticIdentity());
	return Identity;
}

const TClassDescriptor& TApplicationEvents::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(), {},
		{ MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnShowHint>("OnShowHint", L"Adjust the short hint text or prevent display.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnHint>("OnHint", L"When the application hint changes.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnActivate>(
				"OnActivate", L"When the application becomes active. Sender is this Application Events component.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnDeactivate>(
				"OnDeactivate", L"When the application becomes inactive. Sender is this Application Events component.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnTitleChange>("OnTitleChange", L"When the application title changes.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnMinimize>("OnMinimize", L"When the application's main form is minimized.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnRestore>("OnRestore", L"When the main form leaves the minimized state.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnSettingChange>(
				"OnSettingChange", L"When the application receives a settings change with its flag and section name.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnIdle>(
				"OnIdle", L"When the message queue becomes idle. Set Done to false to request another pass after pending messages.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnModalBegin>("OnModalBegin", L"When a modal form finishes entering its scope.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnModalEnd>("OnModalEnd", L"When a modal form finishes leaving its scope.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnMessage>(
				"OnMessage", L"When an application message is retrieved. Set Handled to consume it before translation.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnShortCut>(
				"OnShortCut", L"When an eligible shortcut reaches the application. Set Handled to consume the chord.")
				.WithCategory(TPropertyCategory::Key),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnActionUpdate>(
				"OnActionUpdate", L"When an action updates. Set Handled to complete the update here.")
				.WithCategory(TPropertyCategory::Action),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnActionExecute>(
				"OnActionExecute", L"When an enabled action executes. Set Handled to complete the command here.")
				.WithCategory(TPropertyCategory::Action),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnException>("OnException",
				L"Handles an unhandled callback exception in place of the application error dialog. Also observes terminal loop errors.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TApplicationEvents, &TApplicationEvents::GetOnHelp>(
				"OnHelp", L"When help is requested. Set Handled to consume the keyword before opening its HTML topic.")
				.WithCategory(TPropertyCategory::Behavior) },
		TClassConstruction::Concrete);
	return Type;
}

const TClassIdentity& TApplicationEvents::GetClassIdentity() const
{
	return StaticIdentity();
}
