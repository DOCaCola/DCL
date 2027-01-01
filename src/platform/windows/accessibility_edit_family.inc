template<class T>
class TEditFamilyPeer : public TNativePassivePeer
{
	static TAccessibleRole RoleOf(const T& C)
	{
		const auto& Identity = C.GetClassIdentity();
		if (Identity.IsA(TNumericUpDown::StaticIdentity()) || Identity.IsA(TDomainUpDown::StaticIdentity()))
			return TAccessibleRole::Spinner;
		return TAccessibleRole::Edit;
	}

public:
	explicit TEditFamilyPeer(T& C)
		: TNativePassivePeer(C, RoleOf(C), true, false)
		, Owner_(C)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		if (GetControl(Id).GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Value);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto State = TNativePassivePeer::ReadState(Part);
		auto& Owner = *Owner_.Get();
		State.ReadOnly = Owner.GetReadOnly();
		if constexpr (std::same_as<T, THotKey>)
			State.Value = TEditAccess::KeyText(Owner);
		else
		{
			if constexpr (std::same_as<T, TIPAddress>)
				State.Value = Owner.GetAddress();
			else
			{
				State.Value = Owner.GetEditText();
				if (Owner.GetClassIdentity().IsA(TLabeledEdit::StaticIdentity()))
					State.Name = static_cast<TLabeledEdit&>(Owner).GetLabelCaption();
			}
			if (Owner.HandleAllocated() && IsChild(Owner.GetHandle(), GetFocus()))
				State.Focused = true;
		}
		return State;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		const auto State = Read(Request.Part);
		auto& Owner = *Owner_.Get();
		if (!Owner.HandleAllocated() || !State.Enabled || State.ReadOnly || !State.Patterns.Contains(TAccessiblePattern::Value))
			throw std::logic_error("Edit value is unavailable for input.");
		const auto* Text = std::get_if<std::wstring>(&Request.Argument);
		if (Request.Operation != TAccessibleOperation::SetValue || !Text)
			throw std::invalid_argument("Edit requires a text value.");
		if constexpr (std::same_as<T, THotKey>)
			TEditAccess::KeyText(Owner, *Text);
		else if constexpr (std::same_as<T, TIPAddress>)
			Owner.SetAddress(*Text);
		else if (!TEditAccess::Commit(Owner, *Text))
			throw std::invalid_argument("Invalid edit value.");
	}

private:
	TComponentRef<T> Owner_;
};

template<class T>
class TEditButtonPeer final : public TEditFamilyPeer<TCustomEditBox>
{
public:
	explicit TEditButtonPeer(T& Box)
		: TEditFamilyPeer(Box)
		, Button_(NewPartId())
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Part) const override
	{
		if (Part != Button_)
			return TEditFamilyPeer::GetPatterns(Part);
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy };
		if (GetControl(0).GetMode() == TCreationMode::Runtime)
			Patterns.Add(TAccessiblePattern::Invoke);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		if (Part != Button_)
			return TEditFamilyPeer::ReadState(Part);
		auto& Box = static_cast<T&>(GetControl(0));
		auto State = ReadNativeAccessibleControl(Box, TAccessibleRole::Button, false, false, false);
		RECT Bounds{};
		if constexpr (std::same_as<T, TPathEdit>)
		{
			State.Name = Box.PathKind == TPathKind::Folder ? L"Browse for folder" : L"Browse for file";
			State.Enabled = State.Enabled && !Box.GetReadOnly();
			if (Box.HandleAllocated())
				GetWindowRect(GetDlgItem(Box.GetHandle(), 4), &Bounds);
		}
		else
		{
			State.Name = State.HelpText = TEditAccess::SearchButtonName(Box);
			Bounds = TEditAccess::SearchButtonBounds(Box);
		}
		State.Bounds = { static_cast<double>(Bounds.left), static_cast<double>(Bounds.top), static_cast<double>(Bounds.right - Bounds.left),
			static_cast<double>(Bounds.bottom - Bounds.top) };
		State.Offscreen = State.Offscreen || IsRectEmpty(&Bounds);
		State.Focused = false;
		return State;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		if (Part == Button_)
			return {};
		auto Children = TEditFamilyPeer::Children(Part);
		if (HasButton())
			Children.push_back({ TComponentRef<TComponent>(GetControl(0)), Button_ });
		return Children;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		if (Part == Button_)
			return TAccessibleReference{ TComponentRef<TComponent>(GetControl(0)), 0 };
		return TEditFamilyPeer::Parent(Part);
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		if (Part == Button_)
			return {};
		return TEditFamilyPeer::Selection(Part);
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		if (Request.Part != Button_)
			return TEditFamilyPeer::Execute(Request);
		auto& Box = static_cast<T&>(GetControl(0));
		if (Request.Operation != TAccessibleOperation::Invoke)
			throw std::invalid_argument("Unsupported edit button operation.");
		if (!HasButton() || !TNativeAccessibilityAccess::InputAllowed(Box))
			throw std::logic_error("Edit button is unavailable for input.");
		if constexpr (std::same_as<T, TPathEdit>)
		{
			if (Box.GetReadOnly())
				throw std::logic_error("Path edit is read-only.");
			Box.Browse();
		}
		else
			TEditAccess::ActivateSearchButton(Box);
	}

private:
	bool HasButton() const
	{
		if constexpr (std::same_as<T, TSearchBox>)
			return static_cast<T&>(GetControl(0)).GetButtonWidth() != 0;
		else
			return true;
	}

	TAccessiblePartId Button_;
};
