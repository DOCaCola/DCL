class TBatchPages : public TPageControl
{
public:
	explicit TBatchPages(TConstructionKey Key)
		: TPageControl(Key)
	{
	}

	bool Reenter = false;

	void Batch(std::span<const TComponentRef<TComponent>> Targets)
	{
		EraseOwnedComponents(Targets);
	}

protected:
	void PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Targets) override
	{
		TPageControl::PrepareOwnedComponentsRemoval(Targets);
		if (Reenter)
		{
			Reenter = false;
			SetActivePage(TComponentRef<TTabSheet>(GetPage(GetPageCount() - 1)));
		}
	}
};

class TBatchBar : public TToolBar
{
public:
	explicit TBatchBar(TConstructionKey Key)
		: TToolBar(Key)
	{
	}

	bool Reenter = false;

	void Batch(std::span<const TComponentRef<TComponent>> Targets)
	{
		EraseOwnedComponents(Targets);
	}

protected:
	void PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Targets) override
	{
		TToolBar::PrepareOwnedComponentsRemoval(Targets);
		if (Reenter)
		{
			Reenter = false;
			GetItem(0).SetLocalCaption(L"Reentrant caption");
		}
	}
};

class TBatchTree : public TTreeView
{
public:
	explicit TBatchTree(TConstructionKey Key)
		: TTreeView(Key)
	{
	}

	bool Reenter = false;

protected:
	void PrepareOwnedComponentAdoption(TComponent& C) override
	{
		TTreeView::PrepareOwnedComponentAdoption(C);
		if (Reenter)
		{
			Reenter = false;
			MoveNode(GetRoot(GetRootCount() - 1), {}, 0);
		}
	}
};
