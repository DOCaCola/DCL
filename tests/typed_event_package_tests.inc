void TypedPackageIdentity()
{
	using namespace DclTestEvents;
	Refuse(dcl_pkg_wrong_toolset, Stage::Compatibility, false, false, false);
	bool Visible = false;
	try
	{
		(void)Load({ dcl_pkg_wrong_toolset });
	}
	catch (const TComponentPackageError& E)
	{
		Visible = std::string_view(E.what()).find("decorated event-signature") != std::string_view::npos;
	}
	CHECK(Visible);
	std::optional<TEventSignature> Owned;
	{
		auto Profile = Load({ dcl_pkg_typed_events });
		const auto Set = Profile.GetComponents();
		const auto* Type = Set->GetRegistry().Find("TTypedEventFixture");
		CHECK(Type);
		const auto* Event = Type->FindEvent("OnClose");
		CHECK(Event);
		Owned = Event->GetSignature();
		CHECK(*Owned == TEvent<TCloseQueryArgs&>::Signature());
		CHECK(!(*Owned == TEvent<TSameLayout&>::Signature()));
		TUiContext Ui;
		auto Root = MakeComponent<TFormReceiver>(TConstructionContext(Ui));
		auto C = Set->GetRegistry().Create("TTypedEventFixture", TConstructionContext(Ui));
		THandlerTable<TFormReceiver> Table(*Root);
		Register(*Root, Table);
		Event->Get(*C).BindNamed(Table, "OnClose");
		TCloseQueryArgs Q;
		Event->Get(*C).As<TCloseQueryArgs&>().Invoke(Q);
		CHECK(!Q.CanClose && Root->Calls == 1);
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Event->Get(*C).BindNamed(Table, "OnClick");
			}));
		CHECK(Event->Get(*C).GetSymbol() == "OnClose");
		Event->Get(*C).Clear();
	}
	CHECK(Owned && *Owned == TEvent<TCloseQueryArgs&>::Signature());
	CHECK(Owned->GetParameters()[0].Type == "DclTestEvents::TCloseQueryArgs&");
	std::puts("TYPED_PACKAGE identity=full_decorated_name owned_after_release=1 toolset_mismatch=admission_refusal");
}
