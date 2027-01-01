struct TTypedEventDesignerTag
{
	static TDesignerHostOptions HostOptions()
	{
		static const std::array Presentation{ TComponentPresentation{ "TTypedEventFixture", L"Typed events", L"Tests", 2, "Events",
			TDesignerComponentCatalog::Builtins().front().IconResource, L"", true, true } };
		TDesignerHostOptions O;
		O.Components = DclTestEvents::Components();
		O.AdditionalPresentation = Presentation;
		O.ResourceModule = GetModuleHandleW(nullptr);
		return O;
	}
};

void TypedEventInspector()
{
	using namespace DclTestEvents;
	TDesignerFixture<TTypedEventDesignerTag> F;
	auto E = F.Session().BeginEdit("Typed events fixture");
	const auto Id = E.Insert("TTypedEventFixture", F.Root(), std::nullopt, "Events", false);
	CHECK(F.Session().Commit(std::move(E)));
	Access::Settle(*F.Shell);
	F.Select(Id);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	for (const auto& Event : TEventComponent::StaticClass().GetDeclaredEvents())
	{
		const auto Name = Event.GetName();
		CHECK(!F.Row(Name).ReadOnly && F.Row(Name).Description == Event.GetDescription());
		F.Type(Name, L"TypedHandler");
		F.Commit();
		Access::Settle(*F.Shell);
		CHECK(std::any_of(Node(F.Snapshot().GetDocument(), Id).Events.begin(), Node(F.Snapshot().GetDocument(), Id).Events.end(),
			[&](const auto& V)
			{
				return V.Name == Name && V.Symbol == "TypedHandler";
			}));
	}
	const auto Accepted = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == History + 8);
	for (unsigned I = 0; I < 8; ++I)
		F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	for (unsigned I = 0; I < 8; ++I)
		F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	auto& Live = *Access::Preview(*F.Shell).GetReference<TEventComponent>(Id).Get();
	Fire(Live);
	for (const auto& Event : Live.StaticClass().GetDeclaredEvents())
		CHECK(Event.Get(Live).GetBindingKind() == TEventBindingKind::Empty);
	CHECK(ReadForm(WriteForm(Accepted.GetDocument(), DclTestEvents::Components()->GetCatalog()), DclTestEvents::Components()->GetCatalog()) ==
		Accepted.GetDocument());
}
