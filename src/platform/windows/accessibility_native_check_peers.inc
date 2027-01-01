TAccessibleSnapshot ReadNativeCheck(TButtonControl& C, bool Radio)
{
	auto S = ReadNativeAccessibleControl(C, Radio ? TAccessibleRole::RadioButton : TAccessibleRole::CheckBox, true, true, true);
	int Value;
	if (C.HandleAllocated())
	{
		const auto View = NativeAccessibleButtonRead(C);
		S.Name = ParseCaption(View.Caption).Text;
		S.KeyboardShortcut = View.Shortcut;
		S.Enabled = S.Enabled && View.Enabled;
		Value = View.Check;
	}
	else if (Radio)
		Value = static_cast<TRadioButton&>(C).GetChecked() ? 1 : 0;
	else
		Value = static_cast<int>(static_cast<TCheckBox&>(C).GetState());
	if (Radio)
	{
		S.Selected = Value == 1;
		S.Focusable = C.GetMode() == TCreationMode::Runtime && C.HandleAllocated() && TNativeAccessibilityAccess::CanFocus(C);
	}
	else
		S.Toggle = Value == 2 ? TAccessibleToggleState::Indeterminate : Value == 1 ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
	return S;
}

class TNativeCheckPeer final : public TNativePassivePeer
{
public:
	explicit TNativeCheckPeer(TButtonControl& C, bool Radio)
		: TNativePassivePeer(C, Radio ? TAccessibleRole::RadioButton : TAccessibleRole::CheckBox, true, true, true)
		, Owner_(C)
		, Radio_(Radio)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy };
		if (Owner(Id).GetMode() == TCreationMode::Runtime)
			Patterns.Add(Radio_ ? TAccessiblePattern::SelectionItem : TAccessiblePattern::Toggle);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		return ReadNativeCheck(Owner(Part), Radio_);
	}

	void Execute(const TAccessibleRequest& R) override
	{
		auto& C = Owner(R.Part);
		if (!std::holds_alternative<std::monostate>(R.Argument))
			throw std::invalid_argument("Check input requires no argument.");
		if (C.GetMode() != TCreationMode::Runtime || !C.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(C) || !Read(0).Enabled)
			throw std::logic_error("The checked control cannot accept input.");
		if (!Radio_)
		{
			if (R.Operation != TAccessibleOperation::Toggle)
				throw std::invalid_argument("The checkbox operation is unsupported.");
			SendMessageW(C.GetHandle(), BM_CLICK, 0, 0);
			return;
		}
		auto& Radio = static_cast<TRadioButton&>(C);
		switch (R.Operation)
		{
			case TAccessibleOperation::Select:
				if (Radio.GetChecked())
					return;
				break;
			case TAccessibleOperation::AddToSelection:
				if (Radio.GetChecked())
					return;
				if (Radio.GetParent() && !TCheckAccess::RadioSelection(*Radio.GetParent()).empty())
					throw std::logic_error("A radio group cannot add another selected member.");
				break;
			case TAccessibleOperation::RemoveFromSelection:
				if (!Radio.GetChecked())
					return;
				break;
			default:
				throw std::invalid_argument("The radio selection operation is unsupported.");
		}
		TCheckAccess::SelectRadio(Radio, R.Operation);
	}

private:
	TButtonControl& Owner(TAccessiblePartId Part) const
	{
		auto* C = Owner_.Get();
		if (!C || Part)
			throw std::out_of_range("The accessible checked control is unavailable.");
		return *C;
	}

	TComponentRef<TButtonControl> Owner_;
	const bool Radio_;
};

class TNativeChoiceGroupSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TNativeChoiceGroupSourceAdapter(TGroupBox& C)
		: Owner_(C)
	{
	}

	TNativeAccessiblePresentationReference Resolve(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
	{
		if (Ref.Owner.GetIdentity() != Owner_.GetIdentity())
			return TNativeAccessibleSourceAdapter::Resolve(Source, Ref);
		auto& C = Owner();
		const auto Root = TNativeAccessibilityAccess::SourceState(C);
		if (!Root || !Root->Current())
			throw std::out_of_range("The radio group presentation is unavailable.");
		if (!Ref.Part)
			return { Root, 0 };
		const auto Native = TCheckAccess::GroupWindow(C, Ref.Part);
		const auto Fragment = Root->FragmentRootSource();
		if (!Native || !Native->Presented || !Fragment)
			throw std::out_of_range("The radio item presentation is unavailable.");
		return { TNativeAccessibilityAccess::ChildSource(*Root, Ref, 0, Root->Adapter, Native, Fragment), Ref.Part };
	}

	std::optional<TAccessibleReference> OwnedWindow(const TNativeAccessiblePresentationSource&, HWND Window) const override
	{
		auto& C = Owner();
		for (const auto Part : TCheckAccess::GroupParts(C))
			if (const auto Native = TCheckAccess::GroupWindow(C, Part); Native && Native->Presented && Native->Window == Window)
				return TAccessibleReference{ Owner_, Part };
		return {};
	}

	std::optional<TNativeAccessiblePresentationReference> FocusTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
	{
		if (!Part)
			if (const auto Ref = OwnedWindow(Source, GetFocus()))
				return Resolve(Source, *Ref);
		return {};
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override
	{
		if (Part)
			return {};
		auto& C = Owner();
		if (!std::isfinite(X) || !std::isfinite(Y))
			return {};
		for (const auto Id : TCheckAccess::GroupParts(C))
			if (const auto Native = TCheckAccess::GroupWindow(C, Id); Native && Native->Presented && IsWindowVisible(Native->Window))
			{
				RECT Bounds{};
				RequireGeometry(GetWindowRect(Native->Window, &Bounds), "GetWindowRect accessible radio item");
				if (X >= Bounds.left && X < Bounds.right && Y >= Bounds.top && Y < Bounds.bottom)
					return Resolve(Source, { Owner_, Id });
			}
		return {};
	}

	bool FocusAllowed(const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		if (!Part)
			return false;
		const auto Native = TCheckAccess::GroupWindow(C, Part);
		return TNativeAccessibilityAccess::CanFocus(C) && Native && Native->Presented && IsWindowVisible(Native->Window) &&
			IsWindowEnabled(Native->Window) && (Source.RootPart == 0 || Source.Owned == Native);
	}

	void Execute(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& R) const override
	{
		if (R.Operation == TAccessibleOperation::FocusInternal)
		{
			auto& C = Owner();
			const auto Index = TCheckAccess::GroupIndex(C, R.Part);
			if (!Index || !std::holds_alternative<std::monostate>(R.Argument))
				throw std::invalid_argument("Radio item focus requires a current item and no argument.");
			TCheckAccess::GroupFocus(C, *Index);
			return;
		}
		TNativeAccessibleSourceAdapter::Execute(Source, R);
	}

private:
	TGroupBox& Owner() const
	{
		auto* C = Owner_.Get();
		if (!C)
			throw std::out_of_range("The accessible radio group is unavailable.");
		return *C;
	}

	TComponentRef<TGroupBox> Owner_;
};

template<class TGroup>
class TNativeChoiceGroupPeer final : public TNativePassivePeer
{
public:
	explicit TNativeChoiceGroupPeer(TGroup& C)
		: TNativePassivePeer(C, TAccessibleRole::Group, false, true, true)
		, Owner_(C)
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = Owner_;
		Config.Adapter = std::make_shared<const TNativeChoiceGroupSourceAdapter>(C);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
		if (Id)
			(void)Item(Id);
		if (Owner().GetMode() == TCreationMode::Runtime)
		{
			if (Id)
				Patterns.Add(std::is_same_v<TGroup, TRadioGroup> ? TAccessiblePattern::SelectionItem : TAccessiblePattern::Toggle);
			else if constexpr (std::is_same_v<TGroup, TRadioGroup>)
				Patterns.Add(TAccessiblePattern::Selection);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		auto S = TNativePassivePeer::ReadState(0);
		const bool Runtime = C.GetMode() == TCreationMode::Runtime;
		if (!Part)
		{
			if (Runtime && std::is_same_v<TGroup, TRadioGroup>)
			{
				S.SelectionPolicy = { false, false };
			}
			return S;
		}
		const auto Index = Item(Part);
		S.Role = std::is_same_v<TGroup, TRadioGroup> ? TAccessibleRole::RadioButton : TAccessibleRole::CheckBox;
		S.Name = ParseCaption(C.GetItems().GetItem(Index)).Text;
		S.AccessKey.clear();
		if constexpr (std::is_same_v<TGroup, TRadioGroup>)
			S.Selected = C.GetItemIndex() == Index;
		else
			S.Toggle = C.GetCheckedIndices().Contains(Index) ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
		S.Focusable = false;
		S.Focused = false;
		if (const auto Native = TCheckAccess::GroupWindow(C, Part); Native && Native->Presented)
		{
			S = ReadNativeAccessibleWindow(Native->Window, std::move(S));
			S.Focusable = Runtime && TNativeAccessibilityAccess::CanFocus(C);
		}
		else
		{
			S.Visible = false;
			S.Offscreen = true;
			S.Bounds = {};
		}
		if constexpr (std::is_same_v<TGroup, TCheckGroup>)
		{
			S.Enabled = S.Enabled && !C.GetDisabledIndices().Contains(Index);
			S.Focusable = S.Focusable && S.Enabled;
		}
		if (Runtime)
		{
			if (const auto Key = TFormMnemonicAccess::NormalizeCaptionKey(ParseCaption(C.GetItems().GetItem(Index)).Mnemonic))
			{
				S.AccessKey = L"Alt+";
				S.AccessKey.push_back(Key);
			}
		}
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		if (Part)
		{
			(void)Item(Part);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		for (const auto Id : TCheckAccess::GroupParts(Owner()))
			Result.push_back({ Owner_, Id });
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		if (!Part)
			return TNativePassivePeer::Parent(0);
		(void)Item(Part);
		return TAccessibleReference{ Owner_, 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		if (Part)
		{
			(void)Item(Part);
			return {};
		}
		auto& C = Owner();
		if constexpr (std::is_same_v<TGroup, TRadioGroup>)
			if (const auto Index = C.GetItemIndex())
				return { { Owner_, TCheckAccess::GroupParts(C)[*Index] } };
		return {};
	}

	void Execute(const TAccessibleRequest& R) override
	{
		auto& C = Owner();
		const auto Index = Item(R.Part);
		if (!std::holds_alternative<std::monostate>(R.Argument))
			throw std::invalid_argument("Radio group selection requires no argument.");
		if (C.GetMode() != TCreationMode::Runtime || !C.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(C) || !Read(R.Part).Enabled)
			throw std::logic_error("The radio group cannot accept input.");
		const auto Native = TCheckAccess::GroupWindow(C, R.Part);
		if (!Native || !Native->Presented)
			throw std::out_of_range("The accessible radio item is unavailable.");
		if constexpr (std::is_same_v<TGroup, TCheckGroup>)
		{
			if (R.Operation != TAccessibleOperation::Toggle)
				throw std::invalid_argument("A check group item supports Toggle.");
			TCheckAccess::GroupInput(C, Index, TCheckAccess::TGroupInputReason::Activation);
		}
		else
		{
			const auto Current = C.GetItemIndex();
			std::optional<std::size_t> Next = Index;
			switch (R.Operation)
			{
				case TAccessibleOperation::Select:
					if (Current == Index)
						return;
					break;
				case TAccessibleOperation::AddToSelection:
					if (Current == Index)
						return;
					if (Current)
						throw std::logic_error("The radio group cannot add another selected item.");
					break;
				case TAccessibleOperation::RemoveFromSelection:
					if (Current != Index)
						return;
					Next.reset();
					break;
				default:
					throw std::invalid_argument("The radio group selection operation is unsupported.");
			}
			TCheckAccess::GroupInput(C, Next, TCheckAccess::TGroupInputReason::Selection);
		}
	}

private:
	TGroup& Owner() const
	{
		auto* C = Owner_.Get();
		if (!C)
			throw std::out_of_range("The accessible radio group is unavailable.");
		return *C;
	}

	std::size_t Item(TAccessiblePartId Part) const
	{
		const auto Index = TCheckAccess::GroupIndex(Owner(), Part);
		if (!Index)
			throw std::out_of_range("The accessible radio item is unavailable.");
		return *Index;
	}

	TComponentRef<TGroup> Owner_;
};
