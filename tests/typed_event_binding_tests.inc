class TUnpublishedEvent : public Dcl::TComponent
{
public:
	explicit TUnpublishedEvent(Dcl::TConstructionKey K)
		: TComponent(K)
		, Event(*this)
	{
	}

	Dcl::TEvent<DclTestEvents::TUnpublishedArgs&> Event;

	auto& GetEvent()
	{
		return Event;
	}

	using TIdentityClass = TUnpublishedEvent;
	static const Dcl::TClassIdentity& StaticIdentity()
	{
		static const Dcl::TClassIdentity I("TUnpublishedEvent", &Dcl::TComponent::StaticIdentity());
		return I;
	}

	static const Dcl::TClassDescriptor& StaticClass()
	{
		static const Dcl::TClassDescriptor T(StaticIdentity(), &Dcl::TComponent::StaticClass(), {},
			{ Dcl::MakeEvent<TUnpublishedEvent, &TUnpublishedEvent::GetEvent>("OnMissing", L"An event without a generator recipe.") },
			Dcl::TClassConstruction::Concrete);
		return T;
	}

	const Dcl::TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

void TypedPlanning()
{
	using namespace DclTestEvents;
	const auto D = Document();
	const auto Types = Components();
	const auto H = Render(D, "TypedEvents", *Types);
	const auto Declarations = Render(D, "TypedEvents", *Types, OutputKind::HandlerDeclarations);
	CHECK(H == Render(D, "TypedEvents", *Types) && Declarations == Render(D, "TypedEvents", *Types, OutputKind::HandlerDeclarations));
	CHECK(H.find("#include <typed_event_args.hpp>") != H.npos);
	CHECK(H.find("Dcl::TEventMember<T, &T::Handle_OnChanging, DclTestEvents::TChangingArgs&>") != H.npos);
	CHECK(
		Declarations.find("void Handle_OnPair(Dcl::TComponent&, DclTestEvents::TDirection, DclTestEvents::TCloseQueryArgs&);") != Declarations.npos);
	CHECK(Declarations.find("void Handle_OnMouse(Dcl::TComponent&, const DclTestEvents::TMouseArgs&);") != Declarations.npos);
	auto Bad = D;
	Bad.GetData().Nodes[1].Events[1].Symbol = Bad.GetData().Nodes[1].Events[0].Symbol;
	CHECK(Throws<Error>(
		[&]
		{
			Render(Bad, "TypedEvents", *Types);
		}));
	const auto Missing = Dcl::CreateFullFormComponentSet(std::array{
		Dcl::MakeFormComponentRegistration<TUnpublishedEvent>("DclTests::Bindings::TUnpublishedEvent", "typed_event_binding_tests.inc") });
	auto M = D;
	M.GetData().Nodes[1].Class = "TUnpublishedEvent";
	M.GetData().Nodes[1].Events = { { "OnMissing", "Missing" } };
	CHECK(Throws<Error>(
		[&]
		{
			Render(M, "Missing", *Missing);
		}));
}

void TypedPublication(const std::filesystem::path& Root)
{
	using namespace DclTestEvents;
	const auto Types = Components();
	const auto D = Document();
	const auto Folder = Root / "typed";
	std::filesystem::create_directories(Folder);
	Paths P{ Folder / "Typed.dclForm", Folder, Folder / "Typed.handlers.inc" };
	Write(P.Form, Dcl::WriteForm(D, Types->GetCatalog()));
	CHECK(Throws<Error>(
		[&]
		{
			ResolvePaths(P);
		}));
	CHECK(ResolvePaths(P, OutputKind::HandlerDeclarations).Output.extension() == ".inc");
	auto HeaderPath = P;
	HeaderPath.Output = Folder / "Typed.hpp";
	CHECK(Throws<Error>(
		[&]
		{
			ResolvePaths(HeaderPath, OutputKind::HandlerDeclarations);
		}));
	CHECK(ResolvePaths(HeaderPath).Output.extension() == ".hpp");
	CHECK(Generate(P, Types, OutputKind::HandlerDeclarations) == Outcome::Written);
	CHECK(Generate(P, Types, OutputKind::HandlerDeclarations) == Outcome::Unchanged);
	const auto Original = Raw(P.Output);
	auto Bad = D;
	Bad.GetData().Nodes[1].Events[1].Symbol = Bad.GetData().Nodes[1].Events[0].Symbol;
	Write(P.Form, Dcl::WriteForm(Bad, Types->GetCatalog()));
	CHECK(Throws<Error>(
		[&]
		{
			Generate(P, Types, OutputKind::HandlerDeclarations);
		}));
	CHECK(Raw(P.Output) == Original);
	std::array<std::wstring, 9> Args{ L"typed", L"--form", P.Form.wstring(), L"--output-root", Folder.wstring(), L"--output", P.Output.wstring(),
		L"--emit-handler-declarations", L"--emit-handler-declarations" };
	std::array<wchar_t*, 9> Pointers;
	for (std::size_t I = 0; I < Args.size(); ++I)
		Pointers[I] = Args[I].data();
	CHECK(Dcl::RunFormBindings(static_cast<int>(Pointers.size()), Pointers.data(), DclTestEvents::Components) == 1 && Raw(P.Output) == Original);
}

std::shared_ptr<const Dcl::TFormComponentSet> ThrowingComponentFactory()
{
	throw std::runtime_error("Component registration failed in the factory");
}

void FactoryFailure()
{
	std::ostringstream Diagnostic;
	int Result;
	{
		struct TRestoreErrorStream
		{
			std::streambuf* Previous;

			~TRestoreErrorStream()
			{
				std::cerr.rdbuf(Previous);
			}
		} Restore{ std::cerr.rdbuf(Diagnostic.rdbuf()) };

		wchar_t Program[] = L"bindings";
		wchar_t* Arguments[]{ Program, nullptr };
		Result = Dcl::RunFormBindings(1, Arguments, ThrowingComponentFactory);
	}
	CHECK(Result == 1);
	std::istringstream Lines(Diagnostic.str());
	std::string FirstLine;
	std::getline(Lines, FirstLine);
	CHECK(FirstLine == "Component registration failed in the factory");
}
