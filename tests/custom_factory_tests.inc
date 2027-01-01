class TFactoryMeter : public TCustomControl
{
public:
	inline static int Instances = 0;
	inline static unsigned Fault = 0;
	inline static TUiContext* OtherUi = nullptr;

	explicit TFactoryMeter(TConstructionKey Key)
		: TCustomControl(Key)
	{
		++Instances;
	}

	static TComponentPtr<TComponent> CreateRegistered(const TConstructionContext&);
	using TIdentityClass = TFactoryMeter;
	static const TClassIdentity& StaticIdentity();
	static const TClassDescriptor& StaticClass();

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}

protected:
	~TFactoryMeter() noexcept override
	{
		--Instances;
	}
};

class TFactoryFurther final : public TFactoryMeter
{
public:
	explicit TFactoryFurther(TConstructionKey Key)
		: TFactoryMeter(Key)
	{
	}
};

TComponentPtr<TComponent> TFactoryMeter::CreateRegistered(const TConstructionContext& C)
{
	switch (Fault)
	{
		case 0:
			return MakeComponent<TFactoryFurther>(C);
		case 1:
			return MakeComponent<TFactoryMeter>(TConstructionContext(C.GetUiContext()));
		case 2:
			return MakeComponent<TFactoryMeter>(TConstructionContext(*OtherUi, TConstructionMode::Design()));
		case 3:
			return MakeComponent<TFactoryMeter>(TConstructionContext(C.GetUiContext(), TConstructionMode::Design()));
		case 4:
			return MakeComponent<TCustomControl>(C);
		case 5:
			return {};
		default:
			return MakeComponent<TFactoryMeter>(C);
	}
}

const Dcl::TClassIdentity& TFactoryMeter::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TFactoryMeter", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TFactoryMeter::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
	}();
	return Type;
}

void FactoryRefusals()
{
	const auto Components = CreateFullFormComponentSet(
		std::array{ MakeFormComponentRegistration<TFactoryMeter>("Tests::TFactoryMeter", "fixture.hpp", &TFactoryMeter::CreateRegistered) });
	auto Document = Dcl::ReadForm(DclForm_CustomMeterOracle::GetSource(), DclForm_CustomMeterOracle::MakeComponentSet()->GetCatalog());
	auto& Node = Document.GetData().Nodes[1];
	Node.Class = "TFactoryMeter";
	Node.Properties.clear();
	Node.Events.clear();
	Document.GetData().ZOrder.emplace_back(MeterId);
	TUiContext Ui, OtherUi;
	TFactoryMeter::OtherUi = &OtherUi;
	TFormLoadOptions Options;
	Options.Components = Components;
	Options.Mode = TConstructionMode::Design();
	for (unsigned Fault = 0; Fault < 6; ++Fault)
	{
		TFactoryMeter::Fault = Fault;
		bool Refused = false;
		try
		{
			LoadForm(Ui, Document, Options);
		}
		catch (const TFormLoadError& Error)
		{
			Refused = true;
			CHECK(Error.GetDiagnostic().Phase == TFormLoadPhase::Construction);
			CHECK(Error.GetDiagnostic().ComponentId == MeterId && Error.GetDiagnostic().Cause);
		}
		CHECK(Refused && TFactoryMeter::Instances == 0);
	}
	TFactoryMeter::Fault = 6;
	{
		TLoadCoordinator Candidate(Ui);
		auto Fresh = Components->GetRegistry().Create("TFactoryMeter", Candidate.GetConstructionContext());
		const auto& Descriptor = Components->Describe(*Fresh);
		for (const auto* P : Descriptor.GetEffectiveProperties())
		{
			if (P->GetRole() == TPropertyRole::PersistentValue)
				CHECK(Dcl::Detail::EqualPersistentValue(P->Get(*Fresh), *Descriptor.FindDefault(P->GetName())));
		}
	}
	{
		auto Loaded = LoadForm(Ui, Document, Options);
		CHECK(typeid(*Loaded.GetReference(MeterId).Get()) == typeid(TFactoryMeter) && TFactoryMeter::Instances == 1);
	}
	CHECK(TFactoryMeter::Instances == 0);
	TFactoryMeter::OtherUi = nullptr;
}
