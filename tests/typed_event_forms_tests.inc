void TypedFormBindings()
{
	using namespace DclTestEvents;
	TUiContext Ui;
	const auto Types = Components();
	const auto Doc = Document();
	const auto Json = WriteForm(Doc, Types->GetCatalog());
	CHECK(ReadForm(Json, Types->GetCatalog()) == Doc);
	const TTypedFormRuntimeAdapter<TFormReceiver> Adapter(&DclTestEvents::Register, &DclTestEvents::BindFields);
	TFormLoadOptions O;
	O.Components = Types;
	O.RuntimeAdapter = &Adapter;
	auto Loaded = LoadForm(Ui, Doc, O);
	auto& R = dynamic_cast<TFormReceiver&>(Loaded.GetRoot());
	CHECK(R.Field.Get() == Loaded.GetReference(EventId).Get());
	Fire(*R.Field.Get());
	CHECK(R.Calls == 8);
	TChangingArgs A;
	R.Field.Get()->Changing.Invoke(A);
	CHECK(!A.Allow && R.Calls == 9);
	TFormCaptureOptions CO;
	CO.Components = Types;
	const auto Captured = CaptureForm(Loaded, CO);
	CHECK(Captured.GetDocument() == Doc);
	const auto Identity = TComponentRef<TForm>(Loaded.GetRoot()).GetIdentity();
	const auto Field = R.Field;
	auto Bad = Doc;
	Bad.GetData().Nodes[1].Events.back().Symbol = "WrongSignature";
	const TTypedFormRuntimeAdapter<TFormReceiver> Wrong(&RegisterMismatched, &BindFields);
	O.RuntimeAdapter = &Wrong;
	bool Refused = false;
	try
	{
		auto Candidate = LoadForm(Ui, Bad, O);
		Loaded = std::move(Candidate);
	}
	catch (const TFormLoadError& E)
	{
		Refused = true;
		CHECK(E.GetDiagnostic().Phase == TFormLoadPhase::Binding);
	}
	CHECK(Refused && TComponentRef<TForm>(Loaded.GetRoot()).GetIdentity() == Identity && R.Field.GetIdentity() == Field.GetIdentity() &&
		Loaded.GetSource() == Doc);
	O.Mode = TConstructionMode::Design();
	O.RuntimeAdapter = nullptr;
	auto Design = LoadForm(Ui, Doc, O);
	auto& D = *Design.GetReference<TEventComponent>(EventId).Get();
	Fire(D);
	for (const auto& E : D.StaticClass().GetDeclaredEvents())
		CHECK(E.Get(D).GetBindingKind() == TEventBindingKind::Empty);
	CHECK(Design.GetSource() == Doc && ReadForm(WriteForm(Design.GetSource(), Types->GetCatalog()), Types->GetCatalog()) == Doc);
	R.Field.Get()->Close.BindRuntime(R, [](TComponent&, TCloseQueryArgs&) {});
	CHECK(Throws<TFormCaptureError>(
		[&]
		{
			CaptureForm(Loaded, CO);
		}));
}
