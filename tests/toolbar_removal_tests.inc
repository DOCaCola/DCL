class TRemovalBar final : public TToolBar
{
public:
	explicit TRemovalBar(TConstructionKey K)
		: TToolBar(K)
	{
	}

protected:
	void PrepareOwnedComponentRemoval(TComponent& C) override
	{
		TToolBar::PrepareOwnedComponentRemoval(C);
		// This sweep certifies preparation; projection faults have their own boundary.
	}
};
