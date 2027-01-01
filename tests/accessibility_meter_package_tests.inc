void AccessibilityMeterPackage()
{
	using Microsoft::WRL::ComPtr;

	struct TMeterPackageTag
	{
	};

	TNativeFixtureLease<TMeterPackageTag> F;
	auto& Form = *F.Host();
	ComPtr<IRangeValueProvider> HeldRange;
	ComPtr<IInvokeProvider> HeldInvoke;
	std::unique_ptr<TAccessibilityEventClient> Client;
	std::weak_ptr<const void> Lifetime;
	unsigned Calls = 0;
	{
		auto Packages = LoadComponentPackages(std::array{ PackageFixturePaths::dcl_meter_package_test });
		Lifetime = Detail::TComponentPackageAccess::Lifetime(Packages.GetComponents()->GetCatalog());
		auto Object = Packages.GetComponents()->GetRegistry().Create("TExampleMeter", TConstructionContext(F.Ui()));
		const auto& Type = Packages.GetComponents()->Describe(*Object);
		const auto& Level = *Type.FindProperty("Level");
		auto& M = Detail::DescriptorReceiver<TCustomControl>(*Object);
		M.Parent = &Form;
		Type.FindEvent("OnLevelChange")
			->Get(M)
			.As<>()
			.BindRuntime(M,
				[&](TComponent&)
				{
					++Calls;
				});
		RealizeHost(Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(M);
		CHECK(Raw.As(&HeldRange) == S_OK && Raw.As(&HeldInvoke) == S_OK);
		const std::array<PROPERTYID, 2> Properties{ UIA_ValueValuePropertyId, UIA_RangeValueValuePropertyId };
		Client = std::make_unique<TAccessibilityEventClient>(M.GetHandle(), false, nullptr, std::span<const EVENTID>{}, Properties);
		CHECK(Client->Code == S_OK);
		Client->ReadRange();
		CHECK(Client->Code == S_OK && Client->RangeValue == 40 && Client->RangeReadOnly);
		Level.Set(M, std::int64_t{ 50 });
		std::vector<TAccessibleClientExpectedEvent> Expected{ { UIA_ValueValuePropertyId, Client->RootRuntime },
			{ UIA_RangeValueValuePropertyId, Client->RootRuntime } };
		const auto Await = [&]
		{
			Client->Wait(
				[&](const auto& E)
				{
					return AccessibleClientSequenceMatches(
						E, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
				});
		};
		Await();
		CHECK(Calls == 1 && std::get<std::int64_t>(Level.Get(M)) == 50);
		Client->InvokeRoot();
		CHECK(Client->Code == S_OK);
		Expected.push_back({ UIA_ValueValuePropertyId, Client->RootRuntime });
		Expected.push_back({ UIA_RangeValueValuePropertyId, Client->RootRuntime });
		Await();
		CHECK(Calls == 2 && std::get<std::int64_t>(Level.Get(M)) == 51);
		Client->ReadValue();
		CHECK(Client->Code == S_OK && Client->ValueText == L"51" && Client->ValueReadOnly);
		Object.reset();
		double N = 0;
		CHECK(HeldRange->get_Value(&N) == UIA_E_ELEMENTNOTAVAILABLE && HeldInvoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE);
		Client->ReadRange();
		CHECK(Client->Code == UIA_E_ELEMENTNOTAVAILABLE);
	}
	CHECK(Lifetime.expired());
	double N = 0;
	CHECK(HeldRange->get_Value(&N) == UIA_E_ELEMENTNOTAVAILABLE && HeldRange->SetValue(25) == UIA_E_ELEMENTNOTAVAILABLE);
	Client->ReadRange();
	CHECK(Client->Code == UIA_E_ELEMENTNOTAVAILABLE);
	Client->InvokeRoot();
	CHECK(Client->Code == UIA_E_ELEMENTNOTAVAILABLE);
	Client->Close();
	CHECK(Calls == 2 && !F.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_METER_PACKAGE shared_source_peer=1 metadata_setter=1 real_client_range_value_invoke=1 events=typed held_after_component_catalog=1 weak_package_expired=1");
}
