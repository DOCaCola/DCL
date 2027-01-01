class TRegisteredTopLevel final : public TForm
{
public:
	inline static unsigned Observations = 0;

	explicit TRegisteredTopLevel(TConstructionKey Key)
		: TForm(Key)
	{
	}

	using TIdentityClass = TRegisteredTopLevel;
	static const Dcl::TClassIdentity& StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TRegisteredTopLevel", &TForm::StaticIdentity());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			return TClassDescriptor(StaticIdentity(), &TForm::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		++Observations;
		return StaticIdentity();
	}
};

void CaptureChildRoles()
{
	const auto Components = CreateFullFormComponentSet(
		std::array{ MakeFormComponentRegistration<TRegisteredTopLevel>("DclTests::CustomControls::TRegisteredTopLevel", "fixture.hpp") });
	CHECK(TRegisteredTopLevel::StaticClass().GetVisualCapabilities().TopLevelOnly);
	for (unsigned Kind = 0; Kind < 2; ++Kind)
	{
		TUiContext Ui;
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->Name = "CaptureRoles";
		Root->Visible = false;
		TForm* Child = Kind == 0 ? &Root->Create<TForm>() : &Root->Create<TRegisteredTopLevel>();
		Child->Name = "Nested";
		const auto Observations = TRegisteredTopLevel::Observations;
		TFormCaptureOptions Options;
		Options.Components = Kind == 0 ? GetBuiltinFormComponents() : Components;
		bool Refused = false;
		try
		{
			CaptureForm(*Root, Options);
		}
		catch (const TFormCaptureError& Error)
		{
			Refused = true;
			CHECK(Error.GetDiagnostic().Code == TFormCaptureCode::UnsupportedClass);
			CHECK(Error.GetDiagnostic().Phase == TFormCapturePhase::Membership);
			CHECK(Error.GetDiagnostic().Path == "/root/components/0");
		}
		CHECK(Refused && TRegisteredTopLevel::Observations == Observations);
		CHECK(Root->GetComponentCount() == 1 && Child->GetOwner() == Root.get() && !Root->HandleAllocated() && !Child->HandleAllocated());
		Root->Erase(*Child);
		const auto Captured = CaptureForm(*Root, Options);
		CHECK(Captured.GetDocument().GetData().Nodes.size() == 1 && Captured.GetDocument().GetData().Nodes[0].Class == "TForm");
	}
}
