class TNativeScrollingPeer final : public TNativePassivePeer
{
public:
	// WhileActive publishes the Scroll pattern only while an axis is engaged.
	TNativeScrollingPeer(TScrollingWinControl& C, TAccessibleRole Role, bool WhileActive = false)
		: TNativePassivePeer(C, Role)
		, Viewport_(C)
		, WhileActive_(WhileActive)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		const auto& C = *Viewport_.Get();
		if (C.GetMode() == TCreationMode::Runtime && (!WhileActive_ || TScrollingAccess::Active(C)))
			Patterns.Add(TAccessiblePattern::Scroll);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto Result = TNativePassivePeer::ReadState(Part);
		auto& C = *Viewport_.Get();
		if (C.GetMode() == TCreationMode::Runtime && (!WhileActive_ || TScrollingAccess::Active(C)))
		{
			Result.Scroll = TScrollingAccess::AccessibleScroll(C);
		}
		return Result;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		(void)GetControl(Request.Part);
		TScrollingAccess::ExecuteAccessible(*Viewport_.Get(), Request);
	}

private:
	TComponentRef<TScrollingWinControl> Viewport_;
	bool WhileActive_;
};
