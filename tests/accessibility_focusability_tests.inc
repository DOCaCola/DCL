void AccessibilityNativeFocusability()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TNativeFocusabilityTag
		{
		};

		TNativeFixtureLease<TNativeFocusabilityTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		auto& Panel = Form->Create<TPanel>();
		Panel.Parent = Form.get();
		auto& Edit = Panel.Create<TTextEdit>();
		Edit.Parent = &Panel;
		auto& List = Panel.Create<TListBox>();
		List.Parent = &Panel;
		const std::array<std::wstring_view, 2> Items{ L"One", L"Two" };
		List.SetItems(Items, 0);
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		const auto Check = [&](IRawElementProviderSimple& Raw, TWinControl& Control, HRESULT Expected)
		{
			const auto Focus = GetFocus(), Active = GetActiveWindow(), Capture = GetCapture();
			const auto Pending = A::PendingCommands(Control);
			VARIANT Value{};
			const auto PropertyCode = Raw.GetPropertyValue(UIA_IsKeyboardFocusablePropertyId, &Value);
			CHECK(PropertyCode == S_OK && Value.vt == VT_BOOL && Value.boolVal == VARIANT_FALSE);
			VariantClear(&Value);
			ComPtr<IRawElementProviderFragment> Fragment;
			CHECK(Raw.QueryInterface(IID_PPV_ARGS(&Fragment)) == S_OK);
			if (!Fragment)
				throw TScenarioFailure{};
			const auto FocusCode = Fragment->SetFocus();

			CHECK(FocusCode == Expected && GetFocus() == Focus && GetActiveWindow() == Active && GetCapture() == Capture &&
				A::PendingCommands(Control) == Pending);
		};
		const std::array<TWinControl*, 2> Controls{ &Edit, &List };
		for (auto* Control : Controls)
		{
			auto Raw = NativeAccessibleRaw(*Control);
			Check(*Raw.Get(), *Control, UIA_E_INVALIDOPERATION);
			Control->SetEnabled(false);
			Check(*Raw.Get(), *Control, UIA_E_ELEMENTNOTENABLED);
			Control->SetEnabled(true);
			Check(*Raw.Get(), *Control, UIA_E_INVALIDOPERATION);
		}
		auto ListRaw = NativeAccessibleRaw(List);
		ComPtr<IRawElementProviderFragment> Root, First;
		CHECK(ListRaw.As(&Root) == S_OK && Root->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
		if (!First)
			throw TScenarioFailure{};
		ComPtr<IRawElementProviderSimple> Member;
		CHECK(First.As(&Member) == S_OK);
		Check(*Member.Get(), List, UIA_E_INVALIDOPERATION);
		Panel.Enabled = false;
		Check(*Member.Get(), List, UIA_E_ELEMENTNOTENABLED);
		for (auto* Control : Controls)
		{
			auto Raw = NativeAccessibleRaw(*Control);
			Check(*Raw.Get(), *Control, UIA_E_ELEMENTNOTENABLED);
		}
		Panel.Enabled = true;
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
}
