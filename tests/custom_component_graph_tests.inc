using Fixture::TIntermediateMeter;
using Fixture::TCompositeMeter;

void CustomGraphs()
{
	const auto Meter = MakeFormComponentRegistration<DclExample::TMeter>("DclExample::TMeter", "dcl_example/meter.hpp");
	const auto Base =
		MakeFormComponentRegistration<TIntermediateMeter>("DclTests::CustomControls::TIntermediateMeter", "custom_fixture.hpp", nullptr);
	const auto Derived = MakeFormComponentRegistration<TCompositeMeter>("DclTests::CustomControls::TCompositeMeter", "custom_fixture.hpp");
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)CreateFullFormComponentSet(std::array{ Meter, Derived, Base });
		}));
	const auto Components = CreateFullFormComponentSet(std::array{ Meter, Base, Derived });
	CHECK(!Components->GetCatalog().Find("TIntermediateMeter"));
	const auto& Type = TCompositeMeter::StaticClass();
	CHECK(
		Type.FindProperty("Level") && !Type.FindProperty("Emphasized") && Type.FindProperty("TraceCounter")->GetRole() == TPropertyRole::RuntimeOnly);
	CHECK(Type.FindEvent("OnLevelChange") == DclExample::TMeter::StaticClass().FindEvent("OnLevelChange"));
	TUiContext Ui;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->Name = "CustomGraphRoot";
	Root->Visible = false;
	auto& Composite = Root->Create<TCompositeMeter>();
	Composite.Name = "Container";
	Composite.Parent = Root.get();
	auto& Child = Root->Create<DclExample::TMeter>();
	Child.Name = "Child";
	Child.Parent = &Composite;
	Child.SetAlign(TAlign::Client);
	Type.PreparePersistentValues(std::array{ TPropertyAssignment{ "Low", std::int64_t{ 20 } }, TPropertyAssignment{ "High", std::int64_t{ 80 } } })
		.Apply(Composite);
	CHECK(Composite.GetLow() == 20 && Composite.GetHigh() == 80);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PreparePersistentValues(
				std::array{ TPropertyAssignment{ "Low", std::int64_t{ 90 } }, TPropertyAssignment{ "High", std::int64_t{ 80 } } });
		}));
	CHECK(Composite.GetLow() == 20 && Composite.GetHigh() == 80);
	Composite.SetTarget(TComponentRef<TComponent>(Child));
	TFormCaptureOptions CaptureOptions;
	CaptureOptions.Components = Components;
	auto Captured = CaptureForm(*Root, CaptureOptions);
	const auto& Nodes = Captured.GetDocument().GetData().Nodes;
	CHECK(Nodes.size() == 3);
	CHECK(std::none_of(Nodes[1].Properties.begin(), Nodes[1].Properties.end(),
		[](const auto& P)
		{
			return P.Name == "TraceCounter" || P.Name == "Emphasized";
		}));
	TFormLoadOptions LoadOptions;
	LoadOptions.Components = Components;
	auto Reload = LoadForm(Ui, Captured.GetDocument(), LoadOptions);
	auto& Other = RequireComponent<TCompositeMeter>(Reload.GetRoot(), "Container");
	auto& OtherChild = RequireComponent<DclExample::TMeter>(Reload.GetRoot(), "Child");
	CHECK(Other.GetTarget().Get() == &OtherChild && OtherChild.GetParent() == &Other && Other.GetLow() == 20 && Other.GetHigh() == 80);
	CHECK(CaptureForm(Reload).GetDocument() == Captured.GetDocument());
	auto Invalid = Captured.GetDocument();
	auto& Data = Invalid.GetData();
	Data.Nodes[1].Parent = TDocumentReference(Data.Nodes[2].Id);
	Data.Nodes[2].Parent = TDocumentReference(Data.Root);
	Data.ZOrder[0].Children = { Data.Nodes[2].Id };
	Data.ZOrder[1].Children.clear();
	Data.ZOrder.emplace_back(Data.Nodes[2].Id);
	Data.ZOrder.back().Children = { Data.Nodes[1].Id };
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Invalid, Components->GetCatalog());
		}));
}
