void NativeRangeFormBindings()
{
	using namespace DclRangeTests;
	TUiContext Ui;
	const auto Components = GetBuiltinFormComponents();
	const auto D = Document();
	const auto Json = WriteForm(D, Components->GetCatalog());
	CHECK(ReadForm(Json, Components->GetCatalog()) == D);
	const TTypedFormRuntimeAdapter<TReceiver> Adapter(&DclRangeTests::Register);
	TFormLoadOptions O;
	O.Components = Components;
	O.RuntimeAdapter = &Adapter;
	auto Loaded = LoadForm(Ui, D, O);
	auto& Root = dynamic_cast<TReceiver&>(Loaded.GetRoot());
	auto Spin = Loaded.GetReference<TUpDown>(DclRangeTests::SpinId);
	auto Buddy = Loaded.GetReference<TTextEdit>(DclRangeTests::BuddyId);
	CHECK(Spin.Get()->GetAssociate().Get() == Buddy.Get());
	TUpDownChangingArgs Args{ 0, 2, TUpDownDirection::Up };
	Spin.Get()->GetOnChanging().Invoke(Args);
	Spin.Get()->GetOnClick().Invoke(TUpDownDirection::Down);
	CHECK(!Args.Allow && Root.Calls == 2 && Args.Previous == 0 && Args.Proposed == 2 && Args.Direction == TUpDownDirection::Up);
	auto Bar = Loaded.GetReference<TScrollBar>(DclRangeTests::BarId);
	CHECK(Bar.Get()->GetKind() == TScrollBarKind::Vertical && Bar.Get()->GetPositionLimit() == 191 && Bar.Get()->GetPosition() == 50);
	TScrollBarScrollArgs Scroll{ TScrollCode::LineDown, 50, 55 };
	Bar.Get()->GetOnScroll().Invoke(Scroll);
	Bar.Get()->GetOnChange().Invoke();
	CHECK(Root.Calls == 4 && Scroll.Position == 50 && Scroll.Code == TScrollCode::LineDown);
	CHECK(CaptureForm(Loaded).GetDocument() == D);
	const auto Identity = Loaded.GetReference(DclRangeTests::RootId).GetIdentity();
	auto Bad = D;
	Bad.GetData().Nodes.back().Events.back().Symbol = "WrongSignature";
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
	CHECK(Refused && Loaded.GetReference(DclRangeTests::RootId).GetIdentity() == Identity && Loaded.GetSource() == D &&
		Spin.Get()->GetAssociate().Get() == Buddy.Get());
	auto WrongClass = D;
	for (auto& P : WrongClass.GetData().Nodes.back().Properties)
		if (P.Name == "Associate")
			P.Value = TDocumentReference(DclRangeTests::TrackId);
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(WrongClass, Components->GetCatalog());
		}));
	auto Multiline = D;
	Multiline.GetData().Nodes[3].Properties.emplace_back("Multiline", true);
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Multiline, Components->GetCatalog());
		}));
	auto Duplicate = D;
	auto Second = Duplicate.GetData().Nodes.back();
	Second.Id = "00000000000000000000000000000006";
	Second.Name = "OtherSpin";
	Duplicate.GetData().Nodes[0].Components.push_back(Second.Id);
	Duplicate.GetData().ZOrder[0].Children.push_back(Second.Id);
	Duplicate.GetData().Nodes.push_back(Second);
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Duplicate, Components->GetCatalog());
		}));
	for (const auto& [Name, Value] :
		{ std::pair{ "PageSize", std::int64_t{ 202 } }, std::pair{ "Position", std::int64_t{ 192 } }, std::pair{ "SmallChange", std::int64_t{ 0 } } })
	{
		auto Page = D;
		for (auto& N : Page.GetData().Nodes)
			if (N.Id == DclRangeTests::BarId)
				for (auto& P : N.Properties)
					if (P.Name == Name)
						P.Value = Value;
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(Page, Components->GetCatalog());
			}));
	}
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, D, O);
	CHECK(Design.GetSource() == D && !Design.GetRoot().IsApplicationReady());
	for (const auto& N : D.GetData().Nodes)
		for (const auto& E : N.Events)
		{
			auto& C = *Design.GetReference(N.Id).Get();
			CHECK(Components->Describe(C).FindEvent(E.Name)->Get(C).GetBindingKind() == TEventBindingKind::Empty);
		}
	std::puts("NATIVE_RANGES_FORMS typed_named=exact mismatch=atomic associate_graph=strict design=empty capture=configured");
}
