class TToggleTransportControl;

class TToggleTransportPeer final : public TAccessiblePeer
{
public:
	explicit TToggleTransportPeer(TToggleTransportControl&);
	TAccessiblePatternSet GetPatterns(TAccessiblePartId) const override;
	TAccessibleSnapshot ReadState(TAccessiblePartId) const override;

	std::vector<TAccessibleReference> Children(TAccessiblePartId) const override
	{
		return {};
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId) const override;

	std::vector<TAccessibleReference> Selection(TAccessiblePartId) const override
	{
		return {};
	}

	void Execute(const TAccessibleRequest&) override;

private:
	TComponentRef<TToggleTransportControl> Owner_;
};

class TToggleTransportControl final : public TPanel
{
public:
	explicit TToggleTransportControl(TConstructionKey Key)
		: TPanel(Key)
	{
	}

	bool Present = true;
	std::optional<TAccessibleToggleState> State = TAccessibleToggleState::Off;
	unsigned Calls = 0;

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override
	{
		return std::make_unique<TToggleTransportPeer>(*this);
	}
};

TToggleTransportPeer::TToggleTransportPeer(TToggleTransportControl& C)
	: TAccessiblePeer(C)
	, Owner_(C)
{
}

TAccessiblePatternSet TToggleTransportPeer::GetPatterns(TAccessiblePartId Part) const
{
	auto* C = Owner_.Get();
	if (!C || Part)
		throw std::out_of_range("Toggle fixture unavailable.");
	if (C->Present && C->GetMode() == TCreationMode::Runtime)
		return { TAccessiblePattern::Legacy, TAccessiblePattern::Toggle };
	return { TAccessiblePattern::Legacy };
}

TAccessibleSnapshot TToggleTransportPeer::ReadState(TAccessiblePartId Part) const
{
	auto* C = Owner_.Get();
	if (!C || Part)
		throw std::out_of_range("Toggle fixture unavailable.");
	auto S = Detail::ReadNativeAccessibleControl(*C, TAccessibleRole::Button, false, false);
	S.Toggle = C->State;
	return S;
}

std::optional<TAccessibleReference> TToggleTransportPeer::Parent(TAccessiblePartId) const
{
	return TAccessibleReference{ TComponentRef<TComponent>(*Owner_.Get()->GetParent()), 0 };
}

void TToggleTransportPeer::Execute(const TAccessibleRequest& R)
{
	CHECK(!R.Part && R.Operation == TAccessibleOperation::Toggle && Detail::TNativeAccessibilityTestAccess::ComDepth() > 0);
	++Owner_.Get()->Calls;
}

void AccessibilityToggleTransport()
{
	using Microsoft::WRL::ComPtr;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TToggleTransportTag
		{
		};

		TNativeFixtureLease<TToggleTransportTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		auto& C = Form->Create<TToggleTransportControl>();
		C.Parent = Form.get();
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(C);
		ComPtr<IToggleProvider> Toggle;
		CHECK(Raw.As(&Toggle) == S_OK && Toggle);
		ToggleState State = ToggleState_Off;
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			CHECK(Toggle->Toggle() == UIA_E_NOTSUPPORTED && Toggle->get_ToggleState(&State) == UIA_E_NOTSUPPORTED);
		}
		else
		{
			const std::array Values{ std::pair{ TAccessibleToggleState::Off, ToggleState_Off },
				std::pair{ TAccessibleToggleState::On, ToggleState_On },
				std::pair{ TAccessibleToggleState::Indeterminate, ToggleState_Indeterminate } };
			for (const auto& [Semantic, Native] : Values)
			{
				C.State = Semantic;
				CHECK(Toggle->get_ToggleState(&State) == S_OK && State == Native);
				ToolbarInteger(*Raw.Get(), UIA_ToggleToggleStatePropertyId, Native);
			}
			CHECK(Toggle->Toggle() == S_OK && C.Calls == 1 && C.State == TAccessibleToggleState::Indeterminate);
			CHECK(Toggle->Toggle() == S_OK && C.Calls == 2);
			C.Present = false;
			CHECK(Toggle->Toggle() == UIA_E_NOTSUPPORTED && Toggle->get_ToggleState(&State) == UIA_E_NOTSUPPORTED);
			C.Present = true;
			C.State.reset();
			CHECK(Toggle->Toggle() == UIA_E_NOTSUPPORTED && Toggle->get_ToggleState(&State) == UIA_E_NOTSUPPORTED);
			C.State = TAccessibleToggleState::Off;
			C.Enabled = false;
			CHECK(Toggle->Toggle() == UIA_E_ELEMENTNOTENABLED);
			C.Enabled = true;
		}
		C.ReleaseHandle();
		CHECK(Toggle->get_ToggleState(&State) == UIA_E_ELEMENTNOTAVAILABLE && Toggle->Toggle() == UIA_E_ELEMENTNOTAVAILABLE);
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		std::printf("ACCESSIBILITY_TOGGLE_TRANSPORT mode=%u held_qi=1 typed_values=1 synchronous=1 absent_disabled_stale=1\n",
			static_cast<unsigned>(Mode.GetCreationMode()));
	}
}
