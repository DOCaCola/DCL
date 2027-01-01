class TValidatedNode final : public TNode
{
public:
	TValidatedNode(TConstructionKey Key, TState& State, unsigned Id)
		: TNode(Key, State, Id)
		, Guarded(
			  *this,
			  +[](const TComponent& Source)
			  {
				  if (static_cast<const TValidatedNode&>(Source).Refuse)
					  throw std::invalid_argument("Event source refuses binding.");
			  })
	{
	}

	bool Refuse = false;
	TEvent<> Guarded;
};

void SourceValidationBoundary()
{
	TUiContext Ui;
	TState State;
	auto Source = MakeComponent<TValidatedNode>(TConstructionContext(Ui), State, 0);
	auto Old = MakeComponent<TNode>(TConstructionContext(Ui), State, 1);
	auto New = MakeComponent<TNode>(TConstructionContext(Ui), State, 2);
	THandlerTable<TNode> OldTable(*Old), NewTable(*New);
	OldTable.Register<&TNode::Hit>("Old");
	NewTable.Register<&TNode::Hit>("New");
	auto& Event = Source->Guarded;
	Event.BindNamed(OldTable, "Old");
	Source->Refuse = true;
	const auto Preserved = [&]
	{
		CHECK(Event.GetBindingKind() == TEventBindingKind::Named && Event.GetSymbol() == "Old" && Event.GetReceiver().Get() == Old.get());
	};
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Event.Bind<&TNode::Hit>(*New);
		}));
	Preserved();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Event.BindRuntime(*New, [](TComponent&) {});
		}));
	Preserved();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Event.BindNamed(NewTable, "New");
		}));
	Preserved();

	struct TCopy
	{
		TValidatedNode* Source;

		explicit TCopy(TValidatedNode* Value)
			: Source(Value)
		{
		}

		TCopy(const TCopy& Other)
			: Source(Other.Source)
		{
			Source->Refuse = true;
		}

		void operator()(TComponent&) const
		{
		}
	};

	Source->Refuse = false;
	const TCopy Callable(Source.get());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Event.BindRuntime(*New, Callable);
		}));
	Preserved();
	Event.Invoke();
	CHECK(Old->Hits == 1 && New->Hits == 0);
	Event.Clear();
	CHECK(Event.GetBindingKind() == TEventBindingKind::Empty);
	auto Item = MakeComponent<Dcl::TToolBarButton>(TConstructionContext(Ui), Dcl::TToolBarButtonStyle::Push);
	auto& Retained = Item->GetOnClick();
	Item->SetStyle(Dcl::TToolBarButtonStyle::Separator);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Retained.Bind<&TNode::Hit>(*Old);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Retained.BindRuntime(*Old, [](TComponent&) {});
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Retained.BindNamed(OldTable, "Old");
		}));
	CHECK(Retained.GetBindingKind() == TEventBindingKind::Empty);
	Retained.Clear();
	Item->SetStyle(Dcl::TToolBarButtonStyle::Push);

	struct TKindCopy
	{
		Dcl::TToolBarButton* Item;

		explicit TKindCopy(Dcl::TToolBarButton* Value)
			: Item(Value)
		{
		}

		TKindCopy(const TKindCopy& Other)
			: Item(Other.Item)
		{
			Item->SetStyle(Dcl::TToolBarButtonStyle::Separator);
		}

		void operator()(TComponent&) const
		{
		}
	};

	const TKindCopy KindCallable(Item.get());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Retained.BindRuntime(*Old, KindCallable);
		}));
	CHECK(Item->GetStyle() == Dcl::TToolBarButtonStyle::Separator && Retained.GetBindingKind() == TEventBindingKind::Empty);
}
