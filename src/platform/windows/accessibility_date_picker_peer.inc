TCivilDateTime PickerAccessibleValue(TDateTimePicker& C, const TAccessibleRequest& R)
{
	const auto* Text = std::get_if<std::wstring>(&R.Argument);
	if (!Text)
		throw std::invalid_argument("Date picker requires a text value.");
	const auto Parsed = ParseCivilValue(Utf8(*Text));
	const auto* V = std::get_if<TCivilDateTime>(&Parsed);
	if (!V || V->GetDate() < C.GetMinDate() || V->GetDate() > C.GetMaxDate())
		throw std::invalid_argument("Expected a complete in-range civil date and time.");
	return *V;
}

class TDatePickerSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& R) const override
	{
		if (R.Operation == TAccessibleOperation::SetValue)
			(void)PickerAccessibleValue(static_cast<TDateTimePicker&>(*Source.Owner.Get()), R);
	}
};

class TDatePickerPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TDatePickerPeer(TDateTimePicker& C)
		: TWinControlAccessiblePeer(C, TAccessibleRole::ComboBox, true, false)
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = TComponentRef<TComponent>(C);
		Config.Adapter = std::make_shared<const TDatePickerSourceAdapter>();
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		const auto& C = static_cast<const TDateTimePicker&>(GetControl(Id));
		if (C.GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Value);
			if (C.GetShowCheckBox())
				Patterns.Add(TAccessiblePattern::Toggle);
			if (C.GetKind() == TDateTimeKind::Date && C.GetDateMode() == TDateMode::ComboBox)
				Patterns.Add(TAccessiblePattern::ExpandCollapse);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = static_cast<TDateTimePicker&>(GetControl(Part));
		auto S = TWinControlAccessiblePeer::ReadState(Part);
		const bool Calendar = C.GetKind() == TDateTimeKind::Date && C.GetDateMode() == TDateMode::ComboBox;
		S.Role = Calendar ? TAccessibleRole::ComboBox : TAccessibleRole::Spinner;
		if (C.GetMode() == TCreationMode::Design)
			return S;
		S.ReadOnly = !S.Enabled;
		if (!C.GetShowCheckBox() || C.GetChecked())
			S.Value = Wide(FormatCivilValue(C.GetDateTime()));
		if (C.GetShowCheckBox())
		{
			S.Toggle = C.GetChecked() ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
		}
		if (Calendar)
		{
			S.HasPopup = true;
			S.Expand = C.GetDroppedDown() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
		}
		return S;
	}

	void Execute(const TAccessibleRequest& R) override
	{
		auto& C = static_cast<TDateTimePicker&>(GetControl(R.Part));
		if (!C.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(C))
			throw std::logic_error("Date picker input is unavailable.");
		switch (R.Operation)
		{
			case TAccessibleOperation::SetValue:
				TDatePickerAccess::UserChange(C, PickerAccessibleValue(C, R), C.GetShowCheckBox() || C.GetChecked(), true);
				return;
			case TAccessibleOperation::Toggle:
				if (C.GetShowCheckBox())
				{
					TDatePickerAccess::UserChange(C, C.GetDateTime(), !C.GetChecked(), true);
					return;
				}
				break;
			case TAccessibleOperation::Expand:
			case TAccessibleOperation::Collapse:
				if (C.GetKind() == TDateTimeKind::Date && C.GetDateMode() == TDateMode::ComboBox)
				{
					if (R.Operation == TAccessibleOperation::Expand && !C.GetDroppedDown())
						SendMessageW(C.GetHandle(), WM_SYSKEYDOWN, VK_DOWN, 0);
					if (R.Operation == TAccessibleOperation::Collapse && C.GetDroppedDown())
						SendMessageW(C.GetHandle(), DTM_CLOSEMONTHCAL, 0, 0);
					return;
				}
				break;
			default:
				TWinControlAccessiblePeer::Execute(R);
				return;
		}
		throw std::logic_error("The date picker does not offer this operation.");
	}
};
