class TIdentityProbe final : public TComponent
{
public:
	inline static unsigned MetadataBuilt = 0, Constructed = 0;

	explicit TIdentityProbe(TConstructionKey Key)
		: TComponent(Key)
	{
		++Constructed;
	}

	using TIdentityClass = TIdentityProbe;
	static const TClassIdentity& StaticIdentity()
	{
		static const TClassIdentity Identity("TIdentityProbe", &TComponent::StaticIdentity());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			++MetadataBuilt;
			return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), {}, {}, TClassConstruction::Concrete);
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

void ClassIdentityAndFactory()
{
	const auto& Identity = TIdentityProbe::StaticIdentity();
	CHECK(Identity.GetName() == "TIdentityProbe" && Identity.GetBase() == &TComponent::StaticIdentity());
	CHECK(Identity.IsA(TComponent::StaticIdentity()) && Identity.IsA(Identity));
	CHECK(TIdentityProbe::MetadataBuilt == 0 && TIdentityProbe::Constructed == 0);
	const auto& Metadata = TIdentityProbe::StaticClass();
	CHECK(&Metadata.GetIdentity() == &Identity && Metadata.CanConstruct());
	CHECK(Metadata.IsA(TComponent::StaticIdentity()) && TIdentityProbe::MetadataBuilt == 1);
	TUiContext Ui;
	TClassRegistry MetadataOnly;
	MetadataOnly.Register(TComponent::StaticClass(), nullptr);
	MetadataOnly.Register(Metadata, nullptr);
	CHECK(MetadataOnly.Find("TIdentityProbe") == &Metadata && !MetadataOnly.CanCreate("TIdentityProbe"));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			MetadataOnly.Create("TIdentityProbe", TConstructionContext(Ui));
		}));
	CHECK(TIdentityProbe::Constructed == 0);
	TClassRegistry Creatable;
	Creatable.Register(TComponent::StaticClass(), nullptr);
	Creatable.Register(Metadata, MakeComponentFactory<TIdentityProbe>());
	CHECK(Creatable.CanCreate("TIdentityProbe") && !Creatable.CanCreate("TComponent"));
	auto Object = Creatable.Create("TIdentityProbe", TConstructionContext(Ui));
	CHECK(typeid(*Object) == typeid(TIdentityProbe) && &Object->GetClassIdentity() == &Identity);
	CHECK(&Creatable.Find("TIdentityProbe")->GetIdentity() == &Identity && TIdentityProbe::Constructed == 1);
	const TFormComponentSet BaseOnly(
		TExactFormComponents{}, std::array{ MakeFormComponentRegistration<TComponent>("Dcl::TComponent", "dcl/component.hpp", nullptr) });
	CHECK(&BaseOnly.Describe(*Object) == &TComponent::StaticClass());
	const TFormComponentSet Empty(TExactFormComponents{}, {});
	try
	{
		(void)Empty.Describe(*Object);
		CHECK(false);
	}
	catch (const std::invalid_argument& Error)
	{
		CHECK(std::string_view(Error.what()).find(Identity.GetName()) != std::string_view::npos);
	}
	const TClassIdentity Impostor("TIdentityProbe", &TComponent::StaticIdentity());
	CHECK(!Identity.IsA(Impostor) && !Impostor.IsA(Identity));
	const TClassDescriptor Duplicate(Impostor, &TComponent::StaticClass(), {}, {}, TClassConstruction::Concrete);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Creatable.Register(Duplicate, MakeComponentFactory<TIdentityProbe>());
		}));
	CHECK(TIdentityProbe::MetadataBuilt == 1 && !Creatable.CanCreate("Missing"));
	std::puts(
		"CLASS_IDENTITY_FACTORY identity_only=1 same_identity=1 metadata_only_no_factory=1 explicit_factory=1 exact_type=1 ancestry=1 no_native=1");
}
