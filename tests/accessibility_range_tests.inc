#include "accessibility_focusability_tests.inc"
class TRangeTransportPeer;

class TRangeTransportControl final : public TCustomControl
{
public:
	explicit TRangeTransportControl(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}

	std::optional<TAccessibleRange> Range = TAccessibleRange{ 12.5, -10, 100, .5, 10, false };
	bool Present = true, TextReadOnly = true;
	std::wstring Text = L"draft";
	unsigned RangeCalls = 0, TextCalls = 0, DeliveryDepth = 99;

	void Changed()
	{
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
	}

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
};

class TRangeTransportPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TRangeTransportPeer(TRangeTransportControl& C)
		: TWinControlAccessiblePeer(C, TAccessibleRole::Slider, true, false)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		const auto& C = static_cast<const TRangeTransportControl&>(GetControl(Id));
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		if (C.GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Value);
			if (C.Present && C.Range)
				Patterns.Add(TAccessiblePattern::RangeValue);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto S = TWinControlAccessiblePeer::ReadState(Part);
		const auto& C = static_cast<TRangeTransportControl&>(GetControl(Part));
		S.Value = C.Text;
		S.ReadOnly = C.TextReadOnly;
		if (C.GetMode() == TCreationMode::Runtime)
		{
			if (C.Present && C.Range)
			{
				S.Range = C.Range;
			}
		}
		return S;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		auto& C = static_cast<TRangeTransportControl&>(GetControl(Request.Part));
		C.DeliveryDepth = Detail::TNativeAccessibilityTestAccess::ComDepth();
		if (Request.Operation == TAccessibleOperation::SetRangeValue)
		{
			CHECK(C.Range && !C.Range->ReadOnly);
			++C.RangeCalls;
			C.Range->Value = std::get<double>(Request.Argument);
		}
		else if (Request.Operation == TAccessibleOperation::SetValue)
		{
			CHECK(!C.TextReadOnly);
			auto Text = std::get<std::wstring>(Request.Argument);
			C.Text.swap(Text);
			++C.TextCalls;
		}
		else
		{
			TWinControlAccessiblePeer::Execute(Request);
			return;
		}
		C.Changed();
	}
};

std::unique_ptr<TAccessiblePeer> TRangeTransportControl::CreateAccessibilityPeer()
{
	return std::make_unique<TRangeTransportPeer>(*this);
}

void RangeNumber(IRawElementProviderSimple& Raw, PROPERTYID Property, double Expected)
{
	VARIANT V{};
	CHECK(Raw.GetPropertyValue(Property, &V) == S_OK && V.vt == VT_R8);
	CHECK(std::isnan(Expected) ? std::isnan(V.dblVal) : V.dblVal == Expected);
	VariantClear(&V);
}

void AccessibilityRangeTransport()
{
	AccessibilityNativeFocusability();
	if (Failures)
		throw TScenarioFailure{};
	using Microsoft::WRL::ComPtr;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TRangeTransportTag
		{
		};

		TNativeFixtureLease<TRangeTransportTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		auto& C = Form->Create<TRangeTransportControl>();
		C.Parent = Form.get();
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(C);
		ComPtr<IRangeValueProvider> Range;
		ComPtr<IValueProvider> Value;
		CHECK(Raw.As(&Range) == S_OK && Range && Raw.As(&Value) == S_OK && Value);
		ComPtr<IUnknown> RootIdentity, RangeIdentity, ValueIdentity;
		CHECK(Raw.As(&RootIdentity) == S_OK && Range.As(&RangeIdentity) == S_OK && Value.As(&ValueIdentity) == S_OK);
		CHECK(RootIdentity.Get() == RangeIdentity.Get() && RootIdentity.Get() == ValueIdentity.Get());
		CHECK(
			Range->get_Value(nullptr) == E_INVALIDARG && Range->get_Minimum(nullptr) == E_INVALIDARG && Range->get_Maximum(nullptr) == E_INVALIDARG);
		CHECK(Range->get_SmallChange(nullptr) == E_INVALIDARG && Range->get_LargeChange(nullptr) == E_INVALIDARG &&
			Range->get_IsReadOnly(nullptr) == E_INVALIDARG);
		double N = 0;
		BOOL ReadOnly = FALSE;
		ComPtr<IUnknown> Pattern;
		CHECK(Raw->GetPatternProvider(UIA_RangeValuePatternId, &Pattern) == S_OK);
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			CHECK(!Pattern && Range->get_Value(&N) == UIA_E_NOTSUPPORTED && Range->SetValue(25) == UIA_E_NOTSUPPORTED);
		}
		else
		{
			CHECK(Pattern);
			CHECK(Range->get_Value(&N) == S_OK && N == 12.5);
			CHECK(Range->get_Minimum(&N) == S_OK && N == -10 && Range->get_Maximum(&N) == S_OK && N == 100);
			CHECK(Range->get_SmallChange(&N) == S_OK && N == .5 && Range->get_LargeChange(&N) == S_OK && N == 10);
			CHECK(Range->get_IsReadOnly(&ReadOnly) == S_OK && !ReadOnly);
			CHECK(Value->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly);
			CHECK(Value->SetValue(L"blocked") == UIA_E_INVALIDOPERATION);
			CHECK(Range->SetValue(std::numeric_limits<double>::quiet_NaN()) == E_INVALIDARG);
			CHECK(Range->SetValue(std::numeric_limits<double>::infinity()) == E_INVALIDARG);
			CHECK(Range->SetValue(-10.5) == E_INVALIDARG && Range->SetValue(100.5) == E_INVALIDARG);
			CHECK(Range->SetValue(12.5) == S_OK && !C.RangeCalls);
			CHECK(Range->SetValue(37.5) == S_OK && C.RangeCalls == 1 && C.Range->Value == 37.5 && C.DeliveryDepth > 0);
			RangeNumber(*Raw.Get(), UIA_RangeValueValuePropertyId, 37.5);
			C.Range->ReadOnly = true;
			C.TextReadOnly = false;
			C.Changed();
			CHECK(Range->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly && Value->get_IsReadOnly(&ReadOnly) == S_OK && !ReadOnly);
			CHECK(Range->SetValue(50) == UIA_E_INVALIDOPERATION && Value->SetValue(L"edited") == S_OK);
			CHECK(C.TextCalls == 1 && C.Text == L"edited" && C.RangeCalls == 1);
			C.Range->ReadOnly = false;
			C.Range->SmallChange = C.Range->LargeChange = std::numeric_limits<double>::quiet_NaN();
			C.Changed();
			CHECK(Range->get_SmallChange(&N) == S_OK && std::isnan(N) && Range->get_LargeChange(&N) == S_OK && std::isnan(N));
			RangeNumber(*Raw.Get(), UIA_RangeValueSmallChangePropertyId, N);
			RangeNumber(*Raw.Get(), UIA_RangeValueLargeChangePropertyId, N);
			C.Range->Maximum = 40;
			C.Changed();
			CHECK(Range->SetValue(55) == E_INVALIDARG && C.RangeCalls == 1 && C.Range->Value == 37.5);
			C.Range->Maximum = 100;
			C.Enabled = false;
			CHECK(Range->SetValue(50) == UIA_E_ELEMENTNOTENABLED);
			C.Enabled = true;
			C.Present = false;
			CHECK(Range->get_Value(&N) == UIA_E_NOTSUPPORTED && Range->SetValue(50) == UIA_E_NOTSUPPORTED);
			Pattern.Reset();
			CHECK(Raw->GetPatternProvider(UIA_RangeValuePatternId, &Pattern) == S_OK && !Pattern);
			C.Present = true;
			C.Range.reset();
			CHECK(Range->get_Value(&N) == UIA_E_NOTSUPPORTED && Range->SetValue(50) == UIA_E_NOTSUPPORTED);
		}
		C.ReleaseHandle();
		CHECK(Range->get_Value(&N) == UIA_E_ELEMENTNOTAVAILABLE && Range->SetValue(20) == UIA_E_ELEMENTNOTAVAILABLE);
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		std::printf(
			"ACCESSIBILITY_RANGE_TRANSPORT mode=%u all_getters=1 independent_readonly=1 canonical_identity=1 synchronous_double=1 no_clamp=1 held_refusal=1\n",
			static_cast<unsigned>(Mode.GetCreationMode()));
	}
}
