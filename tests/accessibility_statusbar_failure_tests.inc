void AccessibilityStatusBarRecovery()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using F = A::TNotificationFault;

	struct TStatusRecoveryTag
	{
	};

	TNativeFixtureLease<TStatusRecoveryTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Bar = Form.Create<TStatusBar>();
	Bar.Parent = &Form;
	Bar.SetPanelText(0, std::wstring(16, L'A'));
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Bar);
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> RootFragment, Slot;
	CHECK(Raw.As(&RootFragment) == S_OK && RootFragment->Navigate(NavigateDirection_FirstChild, &Slot) == S_OK && Slot);
	unsigned Deferred = 0;
	Fixture.App().GetOnDeferredFailure().BindRuntime(Form,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++Deferred;
			CHECK(Source == TDeferredFailureSource::ControlViews);
			CHECK(Throws<std::bad_alloc>(
				[&]
				{
					std::rethrow_exception(Error);
				}));
		});
	TAccessiblePublicationTrace Trace(
		Bar.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			return std::string_view(O.Event) == "property-raise" || std::string_view(O.Event) == "snapshot-adopted";
		});
	A::FailNotification(F::SnapshotRead, 1);
	Bar.SetPanelText(0, std::wstring(32, L'B'));
	A::FailNotification(F::None);
	CHECK(Deferred == 1 && Bar.HandleAllocated() && Bar.GetPanel(0).Text == std::wstring(32, L'B'));
	Bar.SetPanelText(0, std::wstring(64, L'C'));
	const auto Part = Detail::TAccessibilityAccess::Peer(Bar)->Children(0).front().Part;
	std::vector<std::pair<std::uint64_t, std::uint64_t>> Names;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "property-raise" && O.Result == UIA_NamePropertyId && O.Part == Part)
			Names.emplace_back(O.PreviousTextLength, O.NextTextLength);
	CHECK((Names == std::vector<std::pair<std::uint64_t, std::uint64_t>>{ { 16, 64 } }));
	CHECK(Deferred == 1 && Bar.HandleAllocated() && !Fixture.App().GetLastException());
	Fixture.App().GetOnDeferredFailure().Clear();
	std::puts("ACCESSIBILITY_STATUSBAR_RECOVERY snapshot_refusal=1 published_value_retained=1 C_compares_A=1 report_once=1 view_kept=1 no_replay=1");
}
