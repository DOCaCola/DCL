class TNativeRangeSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	void ValidateRequest(const TNativeAccessiblePresentationSource&, const TAccessibleRequest& R) const override
	{
		if (R.Operation == TAccessibleOperation::SetRangeValue)
		{
			const auto* Value = std::get_if<double>(&R.Argument);
			if (!Value || !std::isfinite(*Value) || std::trunc(*Value) != *Value)
				throw std::invalid_argument("Range input requires an integer.");
		}
	}
};

class TNativeRangePeer final : public TNativePassivePeer
{
public:
	explicit TNativeRangePeer(TWinControl& C, TAccessibleRole Role, bool Focus)
		: TNativePassivePeer(C, Role, Focus)
		, Owner_(C)
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = Owner_;
		Config.Adapter = std::make_shared<const TNativeRangeSourceAdapter>();
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		const auto& C = Owner(Id);
		if (TRangeAccess::HasRangeValue(C))
			Patterns.Add(TAccessiblePattern::RangeValue);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = Owner(Part);
		auto S = TNativePassivePeer::ReadState(Part);
		TRangeAccess::ReadRange(C, S);
		return S;
	}

	void Execute(const TAccessibleRequest& R) override
	{
		auto& C = Owner(R.Part);
		const auto Snapshot = Read(R.Part);
		if (R.Operation != TAccessibleOperation::SetRangeValue || !std::holds_alternative<double>(R.Argument))
			throw std::invalid_argument("Range input requires a numeric absolute value.");
		if (!Snapshot.Range || Snapshot.Range->ReadOnly || !Snapshot.Enabled || !C.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(C))
			throw std::logic_error("The range cannot accept an absolute value.");
		const auto Value = std::get<double>(R.Argument);
		if (!std::isfinite(Value) || std::trunc(Value) != Value || Value < Snapshot.Range->Minimum || Value > Snapshot.Range->Maximum)
			throw std::out_of_range("Range input requires an in-range integer.");
		const auto Kind = TRangeAccess::Kind(C);
		TRangeAccess::Input(C, static_cast<int>(Value), Kind == TRangeKind::Track || Kind == TRangeKind::Scroll);
	}

private:
	TWinControl& Owner(TAccessiblePartId Part) const
	{
		auto* C = Owner_.Get();
		if (!C || Part)
			throw std::out_of_range("The accessible range is unavailable.");
		return *C;
	}

	TComponentRef<TWinControl> Owner_;
};
