struct TRangeFieldOperands
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static HWND Window = nullptr;
	inline static constexpr std::array<PROPERTYID, 6> Properties{ UIA_RangeValueValuePropertyId, UIA_RangeValueMinimumPropertyId,
		UIA_RangeValueMaximumPropertyId, UIA_RangeValueSmallChangePropertyId, UIA_RangeValueLargeChangePropertyId,
		UIA_RangeValueIsReadOnlyPropertyId };

	struct TValue
	{
		PROPERTYID Id;
		VARTYPE Type;
		double Before, After;
	};

	inline static std::array<TValue, 24> Values{};
	inline static std::size_t Count = 0, Raised = 0;

	explicit TRangeFieldOperands(HWND W)
	{
		Window = W;
		Count = Raised = 0;
		Previous = A::Observe(Observe);
	}

	~TRangeFieldOperands()
	{
		A::Observe(Previous);
		Window = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		if (O.Window == Window && std::ranges::find(Properties, O.Result) != Properties.end())
		{
			if (std::string_view(O.Event) == "property-raise")
			{
				const VARTYPE Type = static_cast<VARTYPE>(O.Result == UIA_RangeValueIsReadOnlyPropertyId ? VT_BOOL : VT_R8);
				CHECK(O.PreviousValue && O.NextValue && O.PreviousValue->vt == Type && O.NextValue->vt == Type && Count < Values.size());
				if (O.PreviousValue && O.NextValue && Count < Values.size())
					Values[Count++] = { static_cast<PROPERTYID>(O.Result), Type,
						Type == VT_R8 ? O.PreviousValue->dblVal : static_cast<double>(O.PreviousValue->boolVal != VARIANT_FALSE),
						Type == VT_R8 ? O.NextValue->dblVal : static_cast<double>(O.NextValue->boolVal != VARIANT_FALSE) };
			}
			if (std::string_view(O.Event) == "property-raised")
			{
				CHECK(O.Code == S_OK);
				++Raised;
			}
		}
		if (Previous)
			Previous(O);
	}
};

void AccessibilityRangePublication()
{
	struct TRangePublicationTag
	{
	};

	TNativeFixtureLease<TRangePublicationTag> F;
	auto& Form = *F.Host();
	auto& C = Form.Create<TRangeTransportControl>();
	C.Parent = &Form;
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(C);
	TAccessibilityEventClient Client(C.GetHandle(), false, nullptr, {}, TRangeFieldOperands::Properties);
	CHECK(Client.Code == S_OK);
	Client.ReadRange();
	CHECK(Client.Code == S_OK && Client.RangeValue == 12.5 && !Client.RangeReadOnly);
	TRangeFieldOperands Operands(C.GetHandle());
	std::vector<TAccessibleClientExpectedEvent> Expected;
	const auto Await = [&]
	{
		Client.Wait(
			[&](const auto& E)
			{
				return AccessibleClientSequenceMatches(
					E, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
			});
	};
	const std::array<double, 6> Before{ 12.5, -10, 100, .5, 10, 0 };
	const std::array<double, 6> After{ 25, -20, 200, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN(), 1 };
	for (unsigned I = 0; I < 6; ++I)
	{
		switch (I)
		{
			case 0:
				C.Range->Value = After[I];
				break;
			case 1:
				C.Range->Minimum = After[I];
				break;
			case 2:
				C.Range->Maximum = After[I];
				break;
			case 3:
				C.Range->SmallChange = After[I];
				break;
			case 4:
				C.Range->LargeChange = After[I];
				break;
			case 5:
				C.Range->ReadOnly = true;
				break;
		}
		C.Changed();
		CHECK(Operands.Count == I + 1 && Operands.Raised == I + 1);
		const auto& V = Operands.Values[I];
		CHECK(V.Id == TRangeFieldOperands::Properties[I] && V.Before == Before[I]);
		CHECK(std::isnan(After[I]) ? std::isnan(V.After) : V.After == After[I]);
		Expected.push_back({ TRangeFieldOperands::Properties[I], Client.RootRuntime });
		Await();
	}
	C.Changed();
	CHECK(Operands.Count == 6 && Operands.Raised == 6);
	Client.ReadRange();
	CHECK(Client.Code == S_OK && Client.RangeValue == 25 && Client.RangeMinimum == -20 && Client.RangeMaximum == 200 && Client.RangeReadOnly &&
		std::isnan(Client.RangeSmallChange) && std::isnan(Client.RangeLargeChange));
	const std::array<PROPERTYID, 1> Minimum{ UIA_RangeValueMinimumPropertyId };
	TAccessibilityEventClient Partial(C.GetHandle(), false, nullptr, {}, Minimum);
	CHECK(Partial.Code == S_OK);
	C.Range->Maximum = 250;
	C.Changed();
	Expected.push_back({ UIA_RangeValueMaximumPropertyId, Client.RootRuntime });
	Await();
	C.Range->Minimum = -30;
	C.Changed();
	Expected.push_back({ UIA_RangeValueMinimumPropertyId, Client.RootRuntime });
	Await();
	const std::vector<TAccessibleClientExpectedEvent> PartialExpected{ { UIA_RangeValueMinimumPropertyId, Partial.RootRuntime } };
	Partial.Wait(
		[&](const auto& E)
		{
			return AccessibleClientSequenceMatches(
				E, UIA_AutomationPropertyChangedEventId, PartialExpected, false, TAccessibleClientEvent::TKind::Property);
		});
	Partial.Close();
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(
		Partial.Events(), UIA_AutomationPropertyChangedEventId, PartialExpected, true, TAccessibleClientEvent::TKind::Property));
	CHECK(AccessibleClientSequenceMatches(
		Client.Events(), UIA_AutomationPropertyChangedEventId, Expected, true, TAccessibleClientEvent::TKind::Property));
	CHECK(Operands.Count == 8 && Operands.Raised == 8 && !C.RangeCalls && !F.App().GetLastException());
	std::puts("ACCESSIBILITY_RANGE_PUBLICATION fields=6 typed_old_new=1 real_client=1 partial_subscription=1 unchanged_nan_quiet=1");
}
