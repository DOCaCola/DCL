void ImageMembershipTransactions()
{
	TUiContext Ui;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& A = Root->Create<TImageList>();
	auto& B = Root->Create<TImageList>();
	const TImageCollection Original(std::array{ TImageAsset(VariantSource(16, 16, 41)) });
	const TImageCollection Next(std::array{ TImageAsset(VariantSource(16, 16, 83)) });
	A.SetImages(Original);
	B.SetImages(Original);
	const TComponentRef<TImageList> ARef(A), BRef(B);
	auto& Bar = Root->Create<TToolBar>();
	Bar.Parent = Root.get();
	auto& Actions = Root->Create<TActionList>();
	Actions.SetImages(ARef);
	auto& Action = Actions.Add();
	Action.SetImageIndex(0);
	Root->SetActionList(TComponentRef<TActionList>(Actions));
	auto& Button = Root->Create<TButton>();
	Button.Parent = Root.get();
	Button.SetAction(TComponentRef<TAction>(Action));
	auto& Tree = Root->Create<TTreeView>();
	Tree.Parent = Root.get();
	auto& List = Root->Create<TListView>();
	List.Parent = Root.get();
	const auto Check = [&](const TImageList& Source, std::array<std::size_t, 3> Clients, std::size_t Buttons, std::size_t Lists)
	{
		CHECK(Detail::TImageTestAccess::Clients(Source) == Clients);
		const std::array Sizes{ Clients[0], Buttons, Clients[1], Clients[2], Lists };
		CHECK(Detail::TImageTestAccess::RegistrySizes(Source) == Sizes);
		CHECK(Detail::TImageTestAccess::ActionClients(Source) == Lists);
	};
	for (const bool Prepared : { false, true })
	{
		const auto BindBar = [&](TComponentRef<TImageList> Value)
		{
			if (Prepared)
			{
				auto Write = Bar.StaticClass().PrepareEdit(Bar, std::array{ TPropertyAssignment{ "Images", TComponentRef<TComponent>(Value) } });
				Write.Apply();
			}
			else
				Bar.SetImages(Value);
		};
		const auto BindActions = [&](TComponentRef<TImageList> Value)
		{
			if (Prepared)
			{
				auto Write =
					Actions.StaticClass().PrepareEdit(Actions, std::array{ TPropertyAssignment{ "Images", TComponentRef<TComponent>(Value) } });
				Write.Apply();
			}
			else
				Actions.SetImages(Value);
		};
		const auto BindButton = [&](TComponentRef<TAction> Value)
		{
			if (Prepared)
			{
				auto Write =
					Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(Value) } });
				Write.Apply();
			}
			else
				Button.SetAction(Value);
		};
		BindBar(ARef);
		BindBar(BRef);
		BindBar(ARef);
		Check(A, { 1, 0, 0 }, 1, 1);
		Check(B, { 0, 0, 0 }, 0, 0);
		BindActions(BRef);
		BindActions(ARef);
		Check(A, { 1, 0, 0 }, 1, 1);
		Check(B, { 0, 0, 0 }, 0, 0);
		BindButton({});
		Check(A, { 1, 0, 0 }, 0, 1);
		BindButton(TComponentRef<TAction>(Action));
		Check(A, { 1, 0, 0 }, 1, 1);
		Tree.SetImages(ARef);
		Tree.SetImages(BRef);
		Tree.SetImages(ARef);
		List.SetSmallImages(ARef);
		List.SetLargeImages(ARef);
		List.SetSmallImages(BRef);
		Check(A, { 1, 1, 1 }, 1, 1);
		Check(B, { 0, 0, 1 }, 0, 0);
		List.SetLargeImages(BRef);
		Check(A, { 1, 1, 0 }, 1, 1);
		Check(B, { 0, 0, 1 }, 0, 0);
		List.SetSmallImages(ARef);
		List.SetLargeImages(ARef);
		Check(A, { 1, 1, 1 }, 1, 1);
		Check(B, { 0, 0, 0 }, 0, 0);
		Tree.SetImages({});
		List.SetSmallImages({});
		List.SetLargeImages({});
	}
	{
		{
			auto Temp = MakeComponent<TToolBar>(TConstructionContext(Ui));
			Temp->SetImages(ARef);
		}
		Bar.SetImages(BRef);
		Bar.SetImages(ARef);
		{
			auto Temp = MakeComponent<TActionList>(TConstructionContext(Ui));
			Temp->SetImages(ARef);
		}
		Actions.SetImages(BRef);
		Actions.SetImages(ARef);
		{
			auto Temp = MakeComponent<TButton>(TConstructionContext(Ui));
			Temp->SetAction(TComponentRef<TAction>(Action));
		}
		Button.SetAction({});
		Button.SetAction(TComponentRef<TAction>(Action));
		{
			auto Temp = MakeComponent<TTreeView>(TConstructionContext(Ui));
			Temp->SetImages(ARef);
		}
		Tree.SetImages(ARef);
		Tree.SetImages({});
		{
			auto Temp = MakeComponent<TListView>(TConstructionContext(Ui));
			Temp->SetSmallImages(ARef);
		}
		List.SetSmallImages(ARef);
		List.SetSmallImages({});
		Check(A, { 1, 0, 0 }, 1, 1);
		Check(B, { 0, 0, 0 }, 0, 0);
	}
	for (const bool ButtonAway : { false, true })
	{
		auto Pending = A.StaticClass().PrepareEdit(A, std::array{ TPropertyAssignment{ "Images", Next } });
		const auto BeforeRevision = Detail::TImageTestAccess::MembershipRevision(A);
		if (ButtonAway)
			Button.SetAction({});
		else
			Bar.SetImages(BRef);
		CHECK(Detail::TImageTestAccess::MembershipRevision(A) > BeforeRevision && !Pending.IsCurrent());
		CHECK(Throws<std::logic_error>(
				  [&]
				  {
					  Pending.Apply();
				  }) &&
			!Pending.WasPublished() && A.GetImages() == Original);
		if (ButtonAway)
			Button.SetAction(TComponentRef<TAction>(Action));
		else
			Bar.SetImages(ARef);
	}
	{
		const auto Before = Detail::TImageTestAccess::MembershipRevision(A);
		const auto Saved = Detail::TImageTestAccess::MembershipRevision(B);
		Detail::TImageTestAccess::SetMembershipRevision(B, UINT64_MAX);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Bar.SetImages(BRef);
			}));
		CHECK(Bar.GetImages().Get() == &A && Detail::TImageTestAccess::MembershipRevision(A) == Before &&
			Detail::TImageTestAccess::MembershipRevision(B) == UINT64_MAX);
		Check(A, { 1, 0, 0 }, 1, 1);
		Check(B, { 0, 0, 0 }, 0, 0);
		Detail::TImageTestAccess::SetMembershipRevision(B, Saved);
	}
	CHECK(!Root->HandleAllocated() && !Bar.HandleAllocated() && !Button.HandleAllocated());
	std::puts("IMAGE_MEMBERSHIP toolbar_button=unique_away_back tree_list_action=live away_only=stale exhausted=atomic hidden=1");
}
