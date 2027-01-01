void ObserverAdornmentFailure()
{
	throw std::logic_error("Observer adornment preparation failed.");
}

void DesignerObserverRestoration()
{
	struct TObserverFixtureTag
	{
	};

	TDesignerFixtureLease<TObserverFixtureTag> Lease(false);
	auto& S = *Lease.Shell();
	auto& App = Lease.App();
	auto& Session = Access::Session(S);
	Access::Settle(S);
	const auto Root = Session.GetSnapshot().GetDocument().GetData().Root;
	const auto Queued = [&]
	{
		MSG M{};
		return PeekMessageW(&M, S.GetHandle(), RestoreAdornmentMessage, RestoreAdornmentMessage, PM_NOREMOVE) != FALSE;
	};
	const auto TakeOne = [&]
	{
		MSG M{};
		const bool Found = PeekMessageW(&M, S.GetHandle(), RestoreAdornmentMessage, RestoreAdornmentMessage, PM_REMOVE) != FALSE;
		CHECK(Found);
		if (!Found)
			throw TScenarioFailure{};
		CHECK(!Queued() && Access::RecoveryRestoreQueued(S));
		return M;
	};
	CHECK(!Queued() && !Access::RecoveryRestoreQueued(S));
	auto Insert = Session.BeginEdit("Observer content restoration");
	const auto Id = Insert.Insert("TButton", Root, Root, "ObserverButton", false);
	Insert.SetResultSelection(std::array<std::string_view, 1>{ Id });
	CHECK(Session.Commit(std::move(Insert)));
	CHECK(Access::RestorationPending(S) && Access::RecoveryRestoreQueued(S));
	const auto Message = TakeOne();
	auto Update = Session.BeginEdit("Observer coalesced restoration");
	Update.SetProperties(Id,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Id), "Geometry")));
				Geometry.Width = 140;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	CHECK(Session.Commit(std::move(Update)));
	CHECK(!Queued() && Access::RecoveryRestoreQueued(S));
	DispatchMessageW(&Message);
	CHECK(!Access::RecoveryRestoreQueued(S) && !Access::RestorationPending(S));
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Id), "Geometry")))
				.Width.value() == 140 &&
		Session.GetUndoCount() == 2);
	const auto Snapshot = Session.GetSnapshot();
	Session.Select(std::array<std::string_view, 1>{ Root });
	CHECK(Access::RestorationPending(S) && Access::RecoveryRestoreQueued(S));
	const auto Selection = TakeOne();
	DispatchMessageW(&Selection);
	CHECK(!Access::RestorationPending(S) && !Access::RecoveryRestoreQueued(S));
	CHECK(&Session.GetSnapshot().GetDocument() == &Snapshot.GetDocument() && Session.GetUndoCount() == 2);
	const auto Receipts = Access::DeferredReceipts(S, TDeferredFailureSource::Adornments);
	Access::ObserverAdornmentPreparation(S, ObserverAdornmentFailure);
	Session.Select(std::array<std::string_view, 1>{ Id });
	CHECK(Access::ObserverAdornmentConsumed(S) && Access::RestorationPending(S));
	CHECK(Session.GetSelection().size() == 1 && Session.GetSelection().front() == Id && Session.GetUndoCount() == 2);
	TDeferredForms::DeliverDeferred(S);
	const auto Failure = App.GetLastDeferredFailure();
	CHECK(Failure && Failure->Source == TDeferredFailureSource::Adornments);
	CHECK(Access::DeferredReceipts(S, TDeferredFailureSource::Adornments) == Receipts + 1 && !App.GetLastException());
	CHECK(Access::DeferredDetails(S).find(L"Observer adornment preparation failed.") != std::wstring::npos);
	DeferredDesignerPump(S,
		[&]
		{
			return !Access::RestorationPending(S) && !Access::RecoveryRestoreQueued(S) && !Access::DeferredOutputDirty(S);
		});
	CHECK(Access::DeferredReceipts(S, TDeferredFailureSource::Adornments) == Receipts + 1);
	CHECK(&Session.GetSnapshot().GetDocument() == &Snapshot.GetDocument() && Session.GetUndoCount() == 2);
	CHECK(!App.GetLastException() && !IsWindowVisible(S.GetHandle()));
	std::printf(
		"OBSERVER_RESTORATION hidden=1 content_selection=1 coalesced_continuations=1 deferred_adornments=1 handler_once=1 model_preserved=1 natural_recovery=1\n");
}
