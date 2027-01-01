struct TMeterRangeOperands
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static HWND Window = nullptr;
	inline static unsigned Attempts = 0, Raised = 0, OtherRange = 0;
	inline static std::array<std::pair<double, double>, 16> Values{};

	explicit TMeterRangeOperands(HWND W)
	{
		Window = W;
		Attempts = Raised = OtherRange = 0;
		Previous = A::Observe(Observe);
	}

	~TMeterRangeOperands()
	{
		A::Observe(Previous);
		Window = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		if (O.Window == Window)
		{
			const std::string_view Event = O.Event;
			if (Event == "property-raise" && O.Result >= UIA_RangeValueValuePropertyId && O.Result <= UIA_RangeValueSmallChangePropertyId)
			{
				if (O.Result == UIA_RangeValueValuePropertyId)
				{
					CHECK(O.PreviousValue && O.NextValue && O.PreviousValue->vt == VT_R8 && O.NextValue->vt == VT_R8 && Attempts < Values.size());
					if (O.PreviousValue && O.NextValue && Attempts < Values.size())
						Values[Attempts++] = { O.PreviousValue->dblVal, O.NextValue->dblVal };
				}
				else
					++OtherRange;
			}
			if (Event == "property-raised" && O.Result == UIA_RangeValueValuePropertyId)
			{
				CHECK(O.Code == S_OK);
				++Raised;
			}
		}
		if (Previous)
			Previous(O);
	}
};

void AccessibilityMeterPublication()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using Fault = A::TNotificationFault;

	struct TMeterPublicationTag
	{
	};

	TNativeFixtureLease<TMeterPublicationTag> F;
	auto& Form = *F.Host();
	auto& M = Form.Create<DclExample::TMeter>();
	M.Parent = &Form;
	unsigned Calls = 0, Reports = 0;
	M.GetOnLevelChange().BindRuntime(Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &M && M.GetLevel() >= 40);
			++Calls;
		});
	F.App().GetOnDeferredFailure().BindRuntime(Form,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++Reports;
			CHECK(Error && Source == TDeferredFailureSource::ControlViews);
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(M);
	const std::array<PROPERTYID, 8> Properties{ UIA_ValueValuePropertyId, UIA_ValueIsReadOnlyPropertyId, UIA_RangeValueValuePropertyId,
		UIA_RangeValueMinimumPropertyId, UIA_RangeValueMaximumPropertyId, UIA_RangeValueSmallChangePropertyId, UIA_RangeValueLargeChangePropertyId,
		UIA_RangeValueIsReadOnlyPropertyId };
	TAccessibilityEventClient Client(M.GetHandle(), false, nullptr, {}, Properties);
	CHECK(Client.Code == S_OK && !Client.RootRuntime.empty());
	TMeterRangeOperands Operands(M.GetHandle());
	std::vector<TAccessibleClientExpectedEvent> Expected;
	const auto AddValue = [&]
	{
		Expected.push_back({ UIA_ValueValuePropertyId, Client.RootRuntime });
		Expected.push_back({ UIA_RangeValueValuePropertyId, Client.RootRuntime });
	};
	const auto Await = [&]
	{
		Client.Wait(
			[&](const auto& Events)
			{
				return AccessibleClientSequenceMatches(
					Events, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
			});
	};
	M.SetLevel(50);
	CHECK(Calls == 1 && Operands.Attempts == 1 && Operands.Raised == 1 && !Operands.OtherRange);
	CHECK((Operands.Values[0] == std::pair<double, double>{ 40, 50 }));
	AddValue();
	Await();
	M.SetLevel(50);
	M.SetEmphasized(true);
	CHECK(Calls == 1 && Operands.Attempts == 1 && !Operands.OtherRange);
	A::FailNotification(Fault::SnapshotRead);
	M.SetLevel(60);
	A::FailNotification(Fault::None);
	CHECK(M.GetLevel() == 60 && Calls == 2 && Reports == 1 && Operands.Attempts == 1);
	M.SetLevel(70);
	CHECK(Calls == 3 && Reports == 1 && Operands.Attempts == 2 && Operands.Raised == 2);
	CHECK((Operands.Values[1] == std::pair<double, double>{ 50, 70 }));
	AddValue();
	Await();
	A::FailNotification(Fault::EventRaise);
	M.SetLevel(80);
	A::FailNotification(Fault::None);
	CHECK(M.GetLevel() == 80 && Calls == 4 && Reports == 2 && Operands.Attempts == 2 && Operands.Raised == 2);
	M.Caption = L"After adopted failure";
	Expected.push_back({ UIA_NamePropertyId, Client.RootRuntime });
	Await();
	CHECK(Operands.Attempts == 2 && !Operands.OtherRange);
	M.SetLevel(90);
	CHECK(Calls == 5 && Reports == 2 && Operands.Attempts == 3 && Operands.Raised == 3);
	CHECK((Operands.Values[2] == std::pair<double, double>{ 80, 90 }));
	AddValue();
	Await();
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(
		Client.Events(), UIA_AutomationPropertyChangedEventId, Expected, true, TAccessibleClientEvent::TKind::Property));
	CHECK(!Operands.OtherRange && !F.App().GetLastException());
	F.App().GetOnDeferredFailure().Clear();
	std::puts(
		"ACCESSIBILITY_METER_PUBLICATION typed_range_old_new=1 real_client=1 nan_quiet=1 snapshot_retains=1 raise_adopts_no_replay=1 reports_once=1");
}
