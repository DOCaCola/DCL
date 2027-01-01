class TTypedReceiver : public TComponent
{
public:
	explicit TTypedReceiver(TConstructionKey K)
		: TComponent(K)
	{
	}

	unsigned Calls = 0;

	void Query(TComponent&, DclTestEvents::TChangingArgs& A)
	{
		++Calls;
		A.Allow = false;
	}

	void Direction(TComponent&, DclTestEvents::TDirection)
	{
		++Calls;
	}

	void WrongConst(TComponent&, const DclTestEvents::TChangingArgs&)
	{
	}

	int WrongReturn(TComponent&, DclTestEvents::TChangingArgs&)
	{
		return 0;
	}
};

static_assert(TEventMember<TTypedReceiver, &TTypedReceiver::Query, DclTestEvents::TChangingArgs&>);
static_assert(!TEventMember<TTypedReceiver, &TTypedReceiver::WrongConst, DclTestEvents::TChangingArgs&>);
static_assert(!TEventMember<TTypedReceiver, &TTypedReceiver::WrongReturn, DclTestEvents::TChangingArgs&>);
static_assert(std::same_as<TEvent<const int>, TEvent<int>>);

void TypedEventIdentityAndDispatch()
{
	using namespace DclTestEvents;
	TUiContext Ui;
	auto Source = MakeComponent<TEventComponent>(TConstructionContext(Ui));
	auto Receiver = MakeComponent<TTypedReceiver>(TConstructionContext(Ui));
	using Alias = TChangingArgs;
	CHECK(TEvent<Alias&>::Signature() == TEvent<TChangingArgs&>::Signature());
	CHECK(TEvent<int>::Signature() == TEvent<const int>::Signature());
	CHECK(!(TEvent<TChangingArgs&>::Signature() == TEvent<const TChangingArgs&>::Signature()));
	CHECK(!(TEvent<TDirection>::Signature() == TEvent<int>::Signature()));
	CHECK(!(TEvent<TCloseQueryArgs&>::Signature() == TEvent<TSameLayout&>::Signature()));
	const auto Identity = Source->Changing.GetSignature();
	CHECK(!Identity.GetIdentity().empty() && Identity.GetParameters()[0].Type == "DclTestEvents::TChangingArgs&");
	THandlerTable<TTypedReceiver> Table(*Receiver);
	Table.Register<&TTypedReceiver::Query>("same");
	Table.Register<&TTypedReceiver::Direction>("same");
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Table.Register<&TTypedReceiver::Query>("same");
		}));
	Source->Changing.BindNamed(Table, "same");
	Source->Click.BindNamed(Table, "same");
	TChangingArgs A{ 3, 4, TDirection::Up, true };
	Source->Changing.Invoke(A);
	CHECK(!A.Allow && Receiver->Calls == 1);
	Source->Click.Invoke(TDirection::Down);
	CHECK(Receiver->Calls == 2);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Source->Close.BindNamed(Table, "same");
		}));
	CHECK(Source->Close.GetBindingKind() == TEventBindingKind::Empty && Source->Changing.GetSymbol() == "same");
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Source->Changing.BindNamed(Table, "absent");
		}));
	CHECK(Source->Changing.GetSymbol() == "same");
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Source->Changing.As<TCloseQueryArgs&>();
		}));
	TKeyArgs Key{ 65, 3 };
	DclTestEvents::TKeyPressArgs Press{ u'x' };
	TMouseArgs Mouse{ 1, 2, 3, 4 };
	TCloseQueryArgs Close;
	Source->Key.BindRuntime(*Receiver,
		[](TComponent&, TKeyArgs& V)
		{
			V.Key = 0;
		});
	Source->Press.BindRuntime(*Receiver,
		[](TComponent&, DclTestEvents::TKeyPressArgs& V)
		{
			V.Character = 0;
		});
	Source->Mouse.BindRuntime(*Receiver,
		[&](TComponent&, const TMouseArgs& V)
		{
			CHECK(V.Button == 1 && V.Shift == 2 && V.X == 3 && V.Y == 4);
		});
	Source->Close.BindRuntime(*Receiver,
		[](TComponent&, TCloseQueryArgs& V)
		{
			V.CanClose = false;
		});
	Source->Pair.BindRuntime(*Receiver,
		[](TComponent&, TDirection D, TCloseQueryArgs& V)
		{
			V.CanClose = D != TDirection::Down;
		});
	Source->Key.Invoke(Key);
	Source->Press.Invoke(Press);
	Source->Mouse.Invoke(Mouse);
	Source->Close.Invoke(Close);
	CHECK(Key.Key == 0 && Key.Shift == 3 && Press.Character == 0 && !Close.CanClose);
	Close.CanClose = true;
	Source->Pair.Invoke(TDirection::Down, Close);
	CHECK(!Close.CanClose);
	Receiver.reset();
	A.Allow = true;
	Source->Changing.Invoke(A);
	CHECK(A.Allow);
	CHECK(Source->Changing.GetBindingKind() == TEventBindingKind::Named && !Source->Changing.GetReceiver());
	CHECK(Identity == TEvent<TChangingArgs&>::Signature());
}

void TypedEventLifetimeAndReentry()
{
	using namespace DclTestEvents;
	TUiContext Ui;
	auto Source = MakeComponent<TEventComponent>(TConstructionContext(Ui));
	auto Receiver = MakeComponent<TTypedReceiver>(TConstructionContext(Ui));
	unsigned Old = 0, New = 0;
	Source->Changing.BindRuntime(*Receiver,
		[&](TComponent&, TChangingArgs& A)
		{
			++Old;
			Source->Changing.BindRuntime(*Receiver,
				[&](TComponent&, TChangingArgs&)
				{
					++New;
				});
			A.Allow = false;
		});
	TChangingArgs A;
	Source->Changing.Invoke(A);
	CHECK(Old == 1 && New == 0 && !A.Allow);
	Source->Changing.Invoke(A);
	CHECK(Old == 1 && New == 1);
	Source->Changing.BindRuntime(*Receiver,
		[&](TComponent&, TChangingArgs&)
		{
			Source->Changing.Clear();
			++Old;
		});
	Source->Changing.Invoke(A);
	Source->Changing.Invoke(A);
	CHECK(Old == 2 && Source->Changing.GetBindingKind() == TEventBindingKind::Empty);
	Source->Changing.BindRuntime(*Receiver,
		[](TComponent&, TChangingArgs&) -> void
		{
			throw std::runtime_error("typed callback");
		});
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			Source->Changing.Invoke(A);
		}));
	Source->Changing.BindRuntime(*Receiver,
		[&](TComponent&, TChangingArgs& Q)
		{
			Receiver.reset();
			Source.reset();
			Q.Allow = false;
		});
	Source->Changing.Invoke(A);
	CHECK(!Source && !Receiver && !A.Allow);
	auto Guard = MakeComponent<TEventComponent>(TConstructionContext(Ui));
	TEvent<TCloseQueryArgs&> Validated(
		*Guard,
		+[](const TComponent& C)
		{
			if (C.GetName() == "Refuse")
				throw std::invalid_argument("Typed source validator refused binding.");
		});
	Receiver = MakeComponent<TTypedReceiver>(TConstructionContext(Ui));
	Guard->SetName("Refuse");
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Validated.BindRuntime(*Receiver, [](TComponent&, TCloseQueryArgs&) {});
		}));
	CHECK(Validated.GetBindingKind() == TEventBindingKind::Empty);
	auto Design = MakeComponent<TEventComponent>(TConstructionContext(Ui, TConstructionMode::Design()));
	Receiver = MakeComponent<TTypedReceiver>(TConstructionContext(Ui));
	Design->Changing.Bind<&TTypedReceiver::Query>(*Receiver);
	A.Allow = true;
	Design->Changing.Invoke(A);
	CHECK(A.Allow && Receiver->Calls == 0);
	Source = MakeComponent<TEventComponent>(TConstructionContext(Ui));

	struct TCopyAction
	{
		std::function<void()> Action;

		explicit TCopyAction(std::function<void()> F)
			: Action(std::move(F))
		{
		}

		TCopyAction(const TCopyAction& Other)
			: Action(Other.Action)
		{
			Action();
		}

		void operator()(TComponent&, TChangingArgs&) const
		{
		}
	} Callback(
		[&]
		{
			Receiver.reset();
		});

	auto* Raw = Receiver.get();
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Source->Changing.BindRuntime(*Raw, Callback);
		}));
	CHECK(Source->Changing.GetBindingKind() == TEventBindingKind::Empty);
}
