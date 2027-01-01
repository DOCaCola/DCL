class TResizeParent final : public TPanel
{
public:
	TResizeParent(TConstructionKey Key, std::vector<int>& Order)
		: TPanel(Key)
		, Order_(Order)
	{
	}

	TComponentRef<TCustomControl> Child;
	unsigned Calls = 0;
	std::function<void()> OnResize;

protected:
	void Resize(Dcl::TPixelSize) override
	{
		++Calls;
		Order_.push_back(1);
		if (Child)
			Child.Get()->SetGeometry(Dcl::TChildGeometry{ { 4, 6 }, 110, 50 });
		if (OnResize)
			OnResize();
	}

private:
	std::vector<int>& Order_;
};

class TResizeChild final : public TCustomControl
{
public:
	TResizeChild(TConstructionKey Key, std::vector<int>& Order)
		: TCustomControl(Key)
		, Order_(Order)
	{
	}

	unsigned Calls = 0;
	Dcl::TPixelSize Delivered{};

protected:
	void Resize(Dcl::TPixelSize Size) override
	{
		++Calls;
		Delivered = Size;
		Order_.push_back(2);
	}

private:
	std::vector<int>& Order_;
};

void CompletedResize(TFixture& F)
{
	std::vector<int> Order(0);
	Order.reserve(32);
	auto& Parent = F.Form->Create<TResizeParent>(Order);
	Parent.Parent = F.Form.get();
	Parent.SetGeometry(Dcl::TChildGeometry{ { 8, 8 }, 240, 180 });
	auto& Child = F.Form->Create<TResizeChild>(Order);
	Child.Parent = &Parent;
	Child.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, 24 });
	Parent.Child = TComponentRef<TCustomControl>(Child);
	F.Realize();
	CHECK(!IsWindowVisible(F.Form->GetHandle()) && Order == std::vector<int>({ 1, 2 }) && Parent.Calls == 1 && Child.Calls == 1);
	RECT Client{};
	CHECK(GetClientRect(Child.GetHandle(), &Client));
	CHECK(Child.Delivered.Width == Client.right && Child.Delivered.Height == Client.bottom && Client.right == 110 && Client.bottom == 50);
	const auto ParentWindow = Parent.GetHandle(), ChildWindow = Child.GetHandle();
	Parent.Realize();
	CHECK(Parent.GetHandle() == ParentWindow);
	CHECK(Child.GetHandle() == ChildWindow);
	CHECK(Parent.Calls == 1);
	CHECK(Child.Calls == 1);
	Order.clear();
	Parent.RecreateHandle();
	CHECK(Order == std::vector<int>({ 1, 2 }) && Parent.Calls == 2 && Child.Calls == 2 && Parent.GetHandle() != ParentWindow &&
		Child.GetHandle() != ChildWindow);
	CHECK(Child.Delivered.Width == 110 && Child.Delivered.Height == 50);
	bool Superseded = false;
	Parent.OnResize = [&]
	{
		if (!Superseded)
		{
			Superseded = true;
			Parent.RecreateHandle();
		}
	};
	Order.clear();
	Parent.RecreateHandle();
	CHECK(Superseded && Order == std::vector<int>({ 1, 1, 2 }) && Parent.Calls == 4 && Child.Calls == 3 && !F.App.GetLastException());
	Parent.OnResize = [&]
	{
		F.Form->Erase(Parent);
	};
	const TComponentRef<TResizeParent> ParentRef(Parent);
	const TComponentRef<TResizeChild> ChildRef(Child);
	const auto ChildCalls = Child.Calls;
	Order.clear();
	Parent.RecreateHandle();
	CHECK(!ParentRef && ChildRef && Child.GetParent() == nullptr && !Child.HandleAllocated() && Child.Calls == ChildCalls &&
		Order == std::vector<int>{ 1 } && !F.App.GetLastException());
	F.Form->Erase(Child);
}
