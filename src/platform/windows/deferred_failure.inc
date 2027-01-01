TComponentRef<TComponent> TDeferredFailureEvent::PrepareReceiver(TComponent& Receiver) const
{
	Context_.CheckThread();
	Receiver.CheckMutable();
	if (&Receiver.GetContext() != &Context_)
		throw std::invalid_argument("Deferred failure receiver requires the application's UI context.");
	return TComponentRef<TComponent>(Receiver);
}

void TDeferredFailureEvent::CommitBinding(std::shared_ptr<const Detail::TDeferredFailureBinding> Prepared)
{
	auto* Receiver = Prepared->Receiver.GetBindingTarget();
	if (!Receiver)
		throw std::logic_error("Deferred failure receiver was disposed during binding preparation.");
	PrepareReceiver(*Receiver);
	if (!Prepared->Callback)
		throw std::invalid_argument("Deferred failure event requires a callable.");
	auto Previous = std::exchange(Binding_, std::move(Prepared));
}

void TDeferredFailureEvent::Clear()
{
	TDispatchScope Scope(Context_);
	auto Previous = std::exchange(Binding_, {});
}

TEventBindingKind TDeferredFailureEvent::GetBindingKind() const
{
	Context_.CheckThread();
	return Binding_ ? TEventBindingKind::Runtime : TEventBindingKind::Empty;
}

TComponentRef<TComponent> TDeferredFailureEvent::GetReceiver() const
{
	Context_.CheckThread();
	return Binding_ ? Binding_->Receiver : TComponentRef<TComponent>{};
}

std::shared_ptr<const Detail::TDeferredFailureBinding> TDeferredFailureEvent::Acquire() const
{
	const auto Snapshot = Binding_;
	auto* Receiver = Snapshot ? Snapshot->Receiver.Get() : nullptr;
	return Receiver && Receiver->IsEventReady() ? Snapshot : nullptr;
}

TDeferredFailureEvent& TApplication::GetOnDeferredFailure() noexcept
{
	return Session_->DeferredFailure;
}

std::optional<TDeferredFailure> TApplication::GetLastDeferredFailure() const
{
	Context_.CheckThread();
	return Session_->LastDeferredFailure;
}

namespace Detail
{
	TDeferredRetirementScope::TDeferredRetirementScope(TNativeSession& S) noexcept
		: Session(S)
	{
		++Session.DeferredRetirementDepth;
	}

	TDeferredRetirementScope::~TDeferredRetirementScope() noexcept
	{
		--Session.DeferredRetirementDepth;
	}

	std::size_t DeferredSourceIndex(TDeferredFailureSource Source) noexcept
	{
		switch (Source)
		{
			case TDeferredFailureSource::CommandViews:
				return 0;
			case TDeferredFailureSource::Accelerators:
				return 1;
			case TDeferredFailureSource::Menus:
				return 2;
			case TDeferredFailureSource::ToolBars:
				return 3;
			case TDeferredFailureSource::Buttons:
				return 4;
			case TDeferredFailureSource::ControlViews:
				return 5;
			case TDeferredFailureSource::Status:
				return 6;
			case TDeferredFailureSource::Adornments:
				return 7;
			case TDeferredFailureSource::Layout:
				return 8;
			case TDeferredFailureSource::EditorPreview:
				return 9;
			case TDeferredFailureSource::Continuations:
				return 10;
		}
		FatalNativeCleanup();
	}

	void TNativeSession::ReportDeferred(std::exception_ptr FailureError, TDeferredFailureSource Source) noexcept
	{
		if (Error)
			return;
		if (auto ApplicationError = TApplicationFailureScope::CurrentError())
		{
			if (!TCallbackFailureScope::CaptureCaller(ApplicationError))
				Report(ApplicationError);
			return;
		}
		const TDeferredFailure Record{ std::move(FailureError), Source };
		LastDeferredFailure = Record;
		if (DeliveringDeferred)
		{
			PendingDeferred[DeferredSourceIndex(Source)] = Record;
			return;
		}
		try
		{
			TDispatchScope Scope(Context);
			DeliveringDeferred = true;

			struct TDelivery
			{
				bool& Value;

				~TDelivery()
				{
					Value = false;
				}
			} Delivery{ DeliveringDeferred };

			const auto Binding = DeferredFailure.Acquire();
			if (!Binding)
			{
				Report(Record.Exception);
				return;
			}
			Binding->Callback(Record.Exception, Record.Source);
		}
		catch (...)
		{
			LastDeferredFailure = Record;
			Report(std::current_exception());
		}
	}

	void TNativeSession::DeliverDeferred() noexcept
	{
		if (DeliveringDeferred || Error)
			return;
		// Each slot is visited once; a nested notification waits for another natural turn.
		const auto Pending = std::exchange(PendingDeferred, {});
		for (const auto& Record : Pending)
			if (Record && !Error)
				ReportDeferred(Record->Exception, Record->Source);
	}
}
