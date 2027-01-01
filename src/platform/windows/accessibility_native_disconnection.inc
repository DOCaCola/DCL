void TDisconnectQueue::Append(TNativeProvider* P) noexcept
{
	P->NextRetired_ = nullptr;
	if (Last)
		Last->NextRetired_ = P;
	else
		First = P;
	Last = P;
}

void TDisconnectQueue::Drop(TNativeProvider* P) noexcept
{
	auto** Link = &First;
	TNativeProvider* Previous = nullptr;
	while (*Link != P)
	{
		Previous = *Link;
		Link = &(*Link)->NextRetired_;
	}
	*Link = P->NextRetired_;
	if (Last == P)
		Last = Previous;
	P->NextRetired_ = nullptr;
	P->Queued_ = false;
	P->Selection_ = nullptr;
	P->Release();
}

bool TDisconnectQueue::Disconnect(TNativeProvider* P, bool Destruction) noexcept
{
	using Phase = TNativeDisconnectionPhase;
	if (P->Disconnection_ == Phase::Calling || P->Disconnection_ == Phase::Finished)
		return true;
	ComPtr<TNativeProvider> Hold = P;
	const auto Lifetime = P->WindowLifetime_;
	const auto Reporting = P->RetiredSession_.lock();
	const unsigned Reservation = 0;
	P->DestructionOwned_ = P->DestructionOwned_ || Destruction;
	P->Disconnection_ = Phase::Reserved;
	P->DisconnectionOwner_ = &Reservation;
	TDisconnectFrame Disconnecting;
	P->ObserveLifecycle("disconnect-reserved");
	const auto Current = [&]
	{
		return P->DisconnectionOwner_ == &Reservation && P->Disconnection_ == Phase::Reserved;
	};
	if (!Current())
		return true;
	if (!P->WindowDestructionCompleted())
		P->ObserveLifecycle("disconnect-begin");
	if (!Current())
		return true;
	if (P->WindowDestructionCompleted() && !P->DestructionPending())
	{
		P->Disconnection_ = Phase::Finished;
		P->DisconnectionOwner_ = nullptr;
		P->Disconnected_ = true;
		P->ObserveLifecycle("disconnect-cancelled-completed");
		return true;
	}
	if (Destruction && InSendMessageEx(nullptr) != ISMEX_NOSEND)
	{
		P->Disconnection_ = Phase::Unclaimed;
		P->DisconnectionOwner_ = nullptr;
		return false;
	}
	P->Disconnection_ = Phase::Calling;
	auto Result = UiaDisconnectProvider(static_cast<IRawElementProviderSimple*>(P));
#ifdef DCL_RUNTIME_INSTRUMENTED
	if (FAILED(DisconnectionFailure))
		Result = std::exchange(DisconnectionFailure, S_OK);
#endif
	P->DisconnectionOwner_ = nullptr;
	const bool Retry = Result == RPC_E_CANTCALLOUT_ININPUTSYNCCALL && !P->DestructionOwned_ && !P->WindowDestructionCompleted();
	P->Disconnection_ = Retry ? Phase::Unclaimed : Phase::Finished;
	P->Disconnected_ = !Retry;
	P->ObserveLifecycle("disconnect-end", Result);
	TObservation O{ "disconnect" };
	O.Canonical = static_cast<IRawElementProviderSimple*>(P);
	O.WindowLifetime = P->WindowLifetime_.get();
	O.Window = P->RetiredWindow_;
	O.Presentation = P->RetiredPresentation_;
	O.Part = P->Part_;
	O.Object = P->ReturnedToUia_ ? UiaRootObjectId : OBJID_CLIENT;
	O.Code = Result;
	Observe(O);
	if (FAILED(Result) && !Retry)
	{
		P->ObserveLifecycle("disconnect-failure", Result);
		try
		{
			throw std::system_error(static_cast<int>(Result), std::system_category(),
				P->DestructionOwned_ ? "UiaDisconnectProvider at window destruction" : "UiaDisconnectProvider");
		}
		catch (...)
		{
			TNativeAccessibilityAccess::Report(Reporting, std::current_exception());
		}
	}
	return !Retry;
}

void TDisconnectQueue::Drain() noexcept
{
	if (AccessibleComDepth || InSendMessageEx(nullptr) != ISMEX_NOSEND)
		return;
	for (;;)
	{
		auto* P = First;
		while (P &&
			(P->Selection_ || P->Disconnection_ == TNativeDisconnectionPhase::Calling || P->Disconnection_ == TNativeDisconnectionPhase::Reserved))
			P = P->NextRetired_;
		if (!P)
			return;
		if (!P->WindowDestructionCompleted() && TNativeAccessibilityAccess::PublicationActive(P->RetiredSession_))
			return;
		if ((P->WindowDestructionCompleted() && !P->DestructionPending()) || P->Disconnected_)
		{
			ComPtr<TNativeProvider> Hold = P;
			const auto Event =
				P->WindowDestructionCompleted() ? (P->Part_ ? "destroyed-fragment-release" : "destroyed-root-release") : "disconnect-release";
			Drop(P);
			Hold->ObserveLifecycle(Event);
			continue;
		}
		ComPtr<TNativeProvider> Hold = P;
		if (!Disconnect(P, false))
			return;
		if (P->Queued_ && !P->Selection_)
			Drop(P);
	}
}

TDisconnectionScope::~TDisconnectionScope()
{
	for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
		if (P->Selection_ == this)
			P->Selection_ = nullptr;
}

void TDisconnectionScope::Select(TNativeProvider* P, std::size_t Order) noexcept
{
	if (P->Selection_ == this)
		return;
	P->Selection_ = this;
	P->SelectionOrder_ = Order;
	P->DestructionOwned_ = true;
	P->SelectedNative_ = false;
}

void TDisconnectionScope::Lifetime(const std::shared_ptr<TNativeAccessibleWindowLifetime>& Lifetime) noexcept
{
	const auto Order = NextOrder++;
	for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
		if (P->WindowLifetime_ == Lifetime)
		{
			Select(P, Order);
			P->SelectedNative_ = true;
		}
}

void TDisconnectionScope::Owner(const TComponent& C, const std::shared_ptr<const TAccessibleDisconnectionIdentity>& Backend) noexcept
{
	for (const bool Owned : { true, false })
	{
		const auto Order = NextOrder++;
		for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
			if (P->BackendIdentity_ == Backend && P->SemanticOwner_.GetIdentity() == C.GetIdentity() && P->OwnedWindow_ == Owned)
				Select(P, Order);
	}
	for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
		if (P->Selection_ == this && P->Policy_.NativeTeardown)
			Lifetime(P->WindowLifetime_);
}

void TDisconnectionScope::Parts(const std::shared_ptr<TNativeAccessibleWindowLifetime>& Lifetime, bool Native) noexcept
{
	if (InSendMessageEx(nullptr) != ISMEX_NOSEND)
		return;
	for (;;)
	{
		auto* P = DisconnectQueue.First;
		while (P &&
			(P->Selection_ != this || P->WindowLifetime_ != Lifetime || P->Policy_.NativeTeardown != Native || P->Disconnected_ ||
				P->Disconnection_ == TNativeDisconnectionPhase::Calling))
			P = P->NextRetired_;
		if (!P)
			return;
		if (P->WindowDestructionCompleted() && !P->DestructionPending())
		{
			P->Disconnection_ = TNativeDisconnectionPhase::Finished;
			P->DisconnectionOwner_ = nullptr;
			P->Disconnected_ = true;
			continue;
		}
		if (!DisconnectQueue.Disconnect(P, true))
			return;
	}
}

void TDisconnectQueue::DestroyWindow(
	HWND Window, const std::shared_ptr<TNativeAccessibleWindowLifetime>& Lifetime, TDisconnectionScope& Scope) noexcept
{
	using Phase = TNativeDisconnectionPhase;
	if (!Lifetime->HasProviders || Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
		return;
	TDisconnectFrame Disconnecting;
	const unsigned Reservation = 0;
	const bool CanReserve = Lifetime->Notification == Phase::Unclaimed || Lifetime->Notification == Phase::Reserved;
	if (CanReserve)
	{
		Lifetime->Notification = Phase::Reserved;
		Lifetime->NotificationOwner = &Reservation;
	}
	ObserveDisconnection(Window, "window-disconnect-begin");
	Scope.Parts(Lifetime, false);
	if (Lifetime->Notification == Phase::Reserved && Lifetime->NotificationOwner == &Reservation &&
		!Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
	{
		// There is no application callback between claiming the call and invoking it.
		Lifetime->Notification = Phase::Calling;
		const auto Result = UiaReturnRawElementProvider(Window, 0, 0, nullptr);
		Lifetime->Notification = Phase::Finished;
		Lifetime->NotificationOwner = nullptr;
		TObservation O{ "destroy-notify" };
		O.Window = Window;
		O.Result = Result;
		O.WindowLifetime = Lifetime.get();
		O.WindowValid = !Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire);
		O.Thread = GetCurrentThreadId();
		O.Depth = AccessibleComDepth;
		O.Sync = InSendMessageEx(nullptr);
		Observe(O);
	}
	Scope.Parts(Lifetime, true);
	if (Lifetime->NotificationOwner == &Reservation)
		Lifetime->NotificationOwner = nullptr;
	ObserveDisconnection(Window, "window-disconnect-end");
}

void TDisconnectionScope::Drain() noexcept
{
	if (InSendMessageEx(nullptr) != ISMEX_NOSEND)
	{
		for (;;)
		{
			TNativeProvider* Next = nullptr;
			for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
				if (P->Selection_ == this && (P->SelectedNative_ || P->Policy_.NativeTeardown) && !P->WindowDestructionCompleted() &&
					(P->WindowLifetime_->Notification == TNativeDisconnectionPhase::Unclaimed ||
						P->WindowLifetime_->Notification == TNativeDisconnectionPhase::Reserved) &&
					(!Next || P->SelectionOrder_ < Next->SelectionOrder_))
					Next = P;
			if (!Next)
				return;
			const auto Lifetime = Next->WindowLifetime_;
			const auto Window = Next->IdentityWindow_;
			for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
			{
				if (P->Selection_ != this || P->WindowLifetime_ != Lifetime || !P->Policy_.NativeIdentity || P->DestructionHost_)
					continue;
				const auto Result = UiaHostProviderFromHwnd(Window, &P->DestructionHost_);
				P->ObserveLifecycle("destruction-host-capture", Result);
				if (FAILED(Result))
				{
					try
					{
						throw std::system_error(static_cast<int>(Result), std::system_category(), "UiaHostProviderFromHwnd at window destruction");
					}
					catch (...)
					{
						TNativeAccessibilityAccess::Report(P->RetiredSession_.lock(), std::current_exception());
					}
				}
			}
			DisconnectQueue.DestroyWindow(Window, Lifetime, *this);
		}
	}
	for (;;)
	{
		TNativeProvider* Next = nullptr;
		for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
			if (P->Selection_ == this && !P->Disconnected_ && P->Disconnection_ != TNativeDisconnectionPhase::Calling &&
				(!Next || P->SelectionOrder_ < Next->SelectionOrder_))
				Next = P;
		if (!Next)
			return;
		const auto Lifetime = Next->WindowLifetime_;
		const auto Window = Next->IdentityWindow_;
		bool Native = false;
		for (auto* P = DisconnectQueue.First; P; P = P->NextRetired_)
			if (P->Selection_ == this && P->WindowLifetime_ == Lifetime && (P->SelectedNative_ || P->Policy_.NativeTeardown))
			{
				Native = true;
				break;
			}
		if (Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
		{
			Parts(Lifetime, false);
			Parts(Lifetime, true);
		}
		else if (Native)
			DisconnectQueue.DestroyWindow(Window, Lifetime, *this);
		else
			Parts(Lifetime, false);
	}
}
