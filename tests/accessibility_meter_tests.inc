class TAccessibleCustomFloor final : public TCustomControl
{
public:
	explicit TAccessibleCustomFloor(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}
};

void AccessibilityCustomFloor()
{
	using Microsoft::WRL::ComPtr;

	struct TCustomFloorTag
	{
	};

	TNativeFixtureLease<TCustomFloorTag> F;
	auto& Form = *F.Host();
	auto& Custom = Form.Create<TAccessibleCustomFloor>();
	Custom.Parent = &Form;
	Custom.Caption = L"Custom floor";
	auto& Surface = Form.Create<TDesignSurface>();
	Surface.Parent = &Form;
	Surface.SetGeometry(TChildGeometry{ { 0, 90 }, 200, 100 });
	auto Peer = Detail::TAccessibilityAccess::Create(Custom);
	CHECK(Peer && Peer->Read(0).Role == TAccessibleRole::Pane);
	CHECK(!Custom.HandleAllocated() && Peer->Read(0).Offscreen && Peer->Read(0).Patterns == TAccessiblePatternSet{ TAccessiblePattern::Legacy });
	RealizeHost(Form, TDesktopPolicy::Hidden);
	for (auto* Control : std::array<TWinControl*, 2>{ &Custom, &Surface })
	{
		auto Raw = NativeAccessibleRaw(*Control);
		VARIANT V{};
		CHECK(Raw->GetPropertyValue(UIA_ControlTypePropertyId, &V) == S_OK && V.vt == VT_I4 && V.lVal == UIA_PaneControlTypeId);
		VariantClear(&V);
		ComPtr<IUnknown> Pattern;
		CHECK(Raw->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && !Pattern);
		CHECK(Raw->GetPatternProvider(UIA_RangeValuePatternId, &Pattern) == S_OK && !Pattern);
		ComPtr<IValueProvider> Value;
		CHECK(Raw.As(&Value) == S_OK && Value->SetValue(L"inert") == UIA_E_NOTSUPPORTED);
	}
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts("ACCESSIBILITY_CUSTOM_FLOOR C04=Pane C31=Pane passive=1 unrealized_quiet=1 no_factory_optout=1");
}

void AccessibilityMeterPeers()
{
	using Microsoft::WRL::ComPtr;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TMeterPeerTag
		{
		};

		TNativeFixtureLease<TMeterPeerTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		auto& M = Form->Create<DclExample::TMeter>();
		M.Parent = Form.get();
		unsigned Changes = 0;
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			M.GetOnLevelChange().BindRuntime(*Form,
				[&](TComponent& Sender)
				{
					CHECK(&Sender == &M);
					++Changes;
				});
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(M);
		ComPtr<IRangeValueProvider> Range;
		ComPtr<IValueProvider> Value;
		ComPtr<IInvokeProvider> Invoke;
		CHECK(Raw.As(&Range) == S_OK && Raw.As(&Value) == S_OK && Raw.As(&Invoke) == S_OK);
		VARIANT V{};
		CHECK(Raw->GetPropertyValue(UIA_ControlTypePropertyId, &V) == S_OK && V.vt == VT_I4 && V.lVal == UIA_ProgressBarControlTypeId);
		VariantClear(&V);
		CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &V) == S_OK && V.vt == VT_BSTR && std::wstring_view(V.bstrVal) == L"Application meter");
		VariantClear(&V);
		CHECK(Raw->GetPropertyValue(UIA_IsKeyboardFocusablePropertyId, &V) == S_OK && V.vt == VT_BOOL && V.boolVal == VARIANT_FALSE);
		VariantClear(&V);

		const auto Focus = GetFocus(), Active = GetActiveWindow(), Capture = GetCapture();
		double N = 0;
		BOOL ReadOnly = FALSE;
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			CHECK(Range->get_Value(&N) == UIA_E_NOTSUPPORTED && Range->SetValue(50) == UIA_E_NOTSUPPORTED);
			CHECK(Value->SetValue(L"50") == UIA_E_NOTSUPPORTED && Invoke->Invoke() == UIA_E_NOTSUPPORTED);
			M.SetLevel(65);
			NativeSendMessage(M.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 28));
			CHECK(!Changes && M.GetLevel() == 65);
		}
		else
		{
			CHECK(Range->get_Value(&N) == S_OK && N == 40 && Range->get_Minimum(&N) == S_OK && N == 0);
			CHECK(Range->get_Maximum(&N) == S_OK && N == 100 && Range->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly);
			CHECK(Value->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly);
			CHECK(Range->get_SmallChange(&N) == S_OK && std::isnan(N) && Range->get_LargeChange(&N) == S_OK && std::isnan(N));
			RangeNumber(*Raw.Get(), UIA_RangeValueSmallChangePropertyId, N);
			RangeNumber(*Raw.Get(), UIA_RangeValueLargeChangePropertyId, N);
			CHECK(
				Range->SetValue(50) == UIA_E_INVALIDOPERATION && Value->SetValue(L"50") == UIA_E_INVALIDOPERATION && !Changes && M.GetLevel() == 40);
			M.SetLevel(65);
			CHECK(Changes == 1 && Range->get_Value(&N) == S_OK && N == 65);
			auto Edit = M.StaticClass().PrepareEdit(M, std::array{ TPropertyAssignment{ "Level", std::int64_t{ 75 } } });
			CHECK(Edit.HasChanges() && Edit.IsCurrent());
			Edit.Apply();
			CHECK(M.GetLevel() == 75 && Changes == 2);
			M.SetLevel(75);
			CHECK(Changes == 2);
			CHECK(Invoke->Invoke() == S_OK && M.GetLevel() == 75 && Changes == 2);
			DrainAccessibleSourceCommands();
			CHECK(M.GetLevel() == 76 && Changes == 3);
			M.SetLevel(100);
			CHECK(Changes == 4 && Invoke->Invoke() == S_OK);
			DrainAccessibleSourceCommands();
			CHECK(M.GetLevel() == 100 && Changes == 4);
			BSTR Text = nullptr;
			CHECK(Value->get_Value(&Text) == S_OK && std::wstring_view(Text) == L"100");
			SysFreeString(Text);
		}
		CHECK(GetFocus() == Focus && GetActiveWindow() == Active && GetCapture() == Capture);
		M.SetAccessibleName(TExplicitAccessibleText{ L"" });
		M.SetAccessibleDescription(TExplicitAccessibleText{ L"Meter description" });
		M.SetAccessibleRole(TAccessibleRole::Slider);
		CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &V) == S_OK && V.vt == VT_BSTR && SysStringLen(V.bstrVal) == 0);
		VariantClear(&V);
		CHECK(Raw->GetPropertyValue(UIA_ControlTypePropertyId, &V) == S_OK && V.lVal == UIA_SliderControlTypeId);
		VariantClear(&V);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			CHECK(Range->SetValue(40) == UIA_E_INVALIDOPERATION && M.GetLevel() == 100 && Changes == 4);
		M.RecreateHandle();
		CHECK(Range->get_Value(&N) == UIA_E_ELEMENTNOTAVAILABLE && Invoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE);
		auto Fresh = NativeAccessibleRaw(M);
		ComPtr<IRangeValueProvider> NewRange;
		CHECK(Fresh.As(&NewRange) == S_OK);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			CHECK(NewRange->get_Value(&N) == S_OK && N == 100 && Changes == 4);
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		std::printf(
			"ACCESSIBILITY_METER_PEER mode=%u progress_bar=1 readonly_range=1 unavailable_changes=NaN root_invoke=1 prepared=1 authored=1 stale=1\n",
			static_cast<unsigned>(Mode.GetCreationMode()));
	}
}
