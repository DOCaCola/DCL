void AccessibilityMeterInputAndLifetime()
{
	using Microsoft::WRL::ComPtr;

	struct TMeterLifetimeTag
	{
	};

	TNativeFixtureLease<TMeterLifetimeTag> F;
	auto& Form = *F.Host();
	auto& M = Form.Create<DclExample::TMeter>();
	M.Parent = &Form;
	unsigned Calls = 0;
	M.GetOnLevelChange().BindRuntime(Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &M);
			++Calls;
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(M);
	ComPtr<IRangeValueProvider> Range;
	ComPtr<IValueProvider> Value;
	ComPtr<IInvokeProvider> Invoke;
	CHECK(Raw.As(&Range) == S_OK && Raw.As(&Value) == S_OK && Raw.As(&Invoke) == S_OK);
	TAccessibilityEventClient Client(M.GetHandle());
	CHECK(Client.Code == S_OK);
	Client.ReadRange();
	CHECK(Client.Code == S_OK && Client.RangeValue == 40 && Client.RangeMinimum == 0 && Client.RangeMaximum == 100 && Client.RangeReadOnly &&
		std::isnan(Client.RangeSmallChange) && std::isnan(Client.RangeLargeChange));
	Client.ReadValue();
	CHECK(Client.Code == S_OK && Client.ValueText == L"40" && Client.ValueReadOnly);

	NativeSendMessage(M.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 28));
	NativeSendMessage(M.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(8, 28));
	CHECK(M.GetLevel() == 41 && Calls == 1);
	Client.ReadRange();
	CHECK(Client.Code == S_OK && Client.RangeValue == 41);
	Client.SetRange(50);
	CHECK(Client.Code == UIA_E_INVALIDOPERATION && M.GetLevel() == 41 && Calls == 1);
	M.SetLevel(100);
	NativeSendMessage(M.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 28));
	NativeSendMessage(M.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(8, 28));
	CHECK(M.GetLevel() == 100 && Calls == 2);
	TComponentRef<DclExample::TMeter> Weak(M);
	const auto Window = M.GetHandle();
	Form.Erase(M);
	CHECK(!Weak && !IsWindow(Window));
	double N = 0;
	BOOL ReadOnly = FALSE;
	BSTR Text = nullptr;
	CHECK(Range->get_Value(&N) == UIA_E_ELEMENTNOTAVAILABLE && Range->get_Minimum(&N) == UIA_E_ELEMENTNOTAVAILABLE &&
		Range->get_Maximum(&N) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(Range->get_SmallChange(&N) == UIA_E_ELEMENTNOTAVAILABLE && Range->get_LargeChange(&N) == UIA_E_ELEMENTNOTAVAILABLE &&
		Range->get_IsReadOnly(&ReadOnly) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(Range->SetValue(20) == UIA_E_ELEMENTNOTAVAILABLE && Value->get_Value(&Text) == UIA_E_ELEMENTNOTAVAILABLE && !Text &&
		Invoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE);
	Client.ReadRange();
	CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
	Client.ReadValue();
	CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
	Client.Close();
	CHECK(Calls == 2 && !F.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_METER_LIFETIME native_pointer_increment=1 max_noop=1 real_client_methods=1 held_range_value_invoke_retired=1 weak_owner_expired=1");
}

void AccessibilityMeterReentrantCompletion()
{
	for (unsigned Kind = 0; Kind < 3; ++Kind)
	{
		struct TMeterReentrantTag
		{
		};

		TNativeFixtureLease<TMeterReentrantTag> F;
		auto& Form = *F.Host();
		auto& M = Form.Create<DclExample::TMeter>();
		M.Parent = &Form;
		unsigned Calls = 0;
		bool Original = false;
		M.GetOnLevelChange().BindRuntime(Form,
			[&](TComponent& Sender)
			{
				auto& Current = static_cast<DclExample::TMeter&>(Sender);
				++Calls;
				if (Kind == 0 && Current.GetLevel() == 50)
					Current.SetLevel(70);
				if (Kind == 1)
					Form.Erase(Current);
				if (Kind == 2)
					throw std::runtime_error("Meter completion marker");
			});
		RealizeHost(Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(M);
		const std::array<PROPERTYID, 2> Properties{ UIA_ValueValuePropertyId, UIA_RangeValueValuePropertyId };
		TAccessibilityEventClient Client(M.GetHandle(), false, nullptr, {}, Properties);
		CHECK(Client.Code == S_OK);
		Client.ReadRange();
		CHECK(Client.Code == S_OK && Client.RangeValue == 40);
		const TComponentRef<DclExample::TMeter> Weak(M);
		TMeterRangeOperands Operands(M.GetHandle());
		try
		{
			M.SetLevel(50);
		}
		catch (const std::runtime_error& E)
		{
			Original = std::string_view(E.what()) == "Meter completion marker";
		}
		CHECK(Original == (Kind == 2));
		if (Kind == 1)
		{
			CHECK(!Weak && Calls == 1 && !Operands.Attempts);
			Client.ReadRange();
			CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
		}
		else
		{
			const double Final = Kind == 0 ? 70 : 50;
			CHECK(Weak && M.GetLevel() == Final && Calls == (Kind == 0 ? 2u : 1u));
			CHECK(Operands.Attempts == 1 && Operands.Raised == 1 && Operands.Values[0].first == 40 && Operands.Values[0].second == Final);
			const std::vector<TAccessibleClientExpectedEvent> Expected{ { UIA_ValueValuePropertyId, Client.RootRuntime },
				{ UIA_RangeValueValuePropertyId, Client.RootRuntime } };
			Client.Wait(
				[&](const auto& E)
				{
					return AccessibleClientSequenceMatches(
						E, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
				});
			Client.ReadRange();
			CHECK(Client.Code == S_OK && Client.RangeValue == Final);
		}
		Client.Close();
		CHECK(!F.App().GetLastException());
		std::printf("ACCESSIBILITY_METER_REENTRANT kind=%u supersession_disposal_original_error=1 publication_final=1\n", Kind);
	}
}
