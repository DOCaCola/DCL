struct TInputDesignerReceiver : public TForm
{
	explicit TInputDesignerReceiver(TConstructionKey K)
		: TForm(K)
	{
	}

	unsigned Calls = 0;

	void Notify(TComponent&)
	{
		++Calls;
	}

	void Mouse(TComponent&, const TMouseEventArgs&)
	{
		++Calls;
	}

	void Move(TComponent&, const TMouseMoveArgs&)
	{
		++Calls;
	}

	void Key(TComponent&, TKeyEventArgs& A)
	{
		++Calls;
		++A.Key;
	}

	void Character(TComponent&, TKeyPressArgs& A)
	{
		++Calls;
		A.Character = L'Q';
	}
};

void RegisterInputDesigner(TInputDesignerReceiver&, THandlerTable<TInputDesignerReceiver>& Table)
{
	Table.Register<&TInputDesignerReceiver::Notify>("InputHandler");
	Table.Register<&TInputDesignerReceiver::Mouse>("InputHandler");
	Table.Register<&TInputDesignerReceiver::Move>("InputHandler");
	Table.Register<&TInputDesignerReceiver::Mouse>("MultiMouse");
	Table.Register<&TInputDesignerReceiver::Key>("InputHandler");
	Table.Register<&TInputDesignerReceiver::Character>("InputHandler");
	Table.Register<&TInputDesignerReceiver::Key>("MultiKey");
}

#define PROJECTION_CHECK(E)                                                                                                                          \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TInspectorProjectionFixtureScope
{
	const bool BeforeRule = TCompositeMeter::EventReferenceRule;
	std::function<void()> BeforeActor = std::move(TCompositeMeter::DesignConstruction);

	TInspectorProjectionFixtureScope()
	{
		TCompositeMeter::EventReferenceRule = true;
	}

	~TInspectorProjectionFixtureScope()
	{
		TCompositeMeter::DesignConstruction = std::move(BeforeActor);
		TCompositeMeter::EventReferenceRule = BeforeRule;
	}
};

void InspectorProjectionReferenceChoices()
{
	TInspectorProjectionFixtureScope Scope;
	TCompositeFixture F;
	auto& Shell = *F.Shell;
	auto Edit = F.Session().BeginEdit("Event-sensitive reference choices");
	const auto Meter = Edit.Insert("TCompositeMeter", F.Root(), F.Root(), "ProjectionMeter", false);
	const auto Button = Edit.Insert("TButton", F.Root(), F.Root(), "ProjectionButton", false);
	const auto Data = Edit.Insert("TComponent", F.Root(), {}, "ProjectionData", false);
	PROJECTION_CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(Shell);
	F.Select(Meter);
	const auto Has = [&](std::string_view Id)
	{
		const auto& Choices = F.Choices("Target");
		const auto Token = Wide(Id);
		return std::ranges::any_of(Choices,
			[&](const auto& C)
			{
				return C.Token == Token;
			});
	};
	const auto Check = [&](bool DataAllowed, std::wstring_view Symbol)
	{
		PROJECTION_CHECK(Has(Button) && Has(Data) == DataAllowed && F.Row("OnRangeChange").Value == Symbol);
		const auto& Source = Node(Access::Preview(Shell).GetSource(), Meter);
		PROJECTION_CHECK(Source.Events == Node(F.Snapshot().GetDocument(), Meter).Events && Access::PreviewMatchesSource(Shell));
		PROJECTION_CHECK(CustomPreview<TCompositeMeter>(F, Meter).GetOnRangeChange().GetBindingKind() == TEventBindingKind::Empty);
	};
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	Check(true, L"");
	F.Type("OnRangeChange", L"RestrictedTarget");
	F.Commit();
	Access::Settle(Shell);
	Check(false, L"RestrictedTarget");
	const auto Restricted = F.Snapshot();
	PROJECTION_CHECK(F.Session().GetUndoCount() == History + 1);
	F.Click(K::Undo);
	Check(true, L"");
	PROJECTION_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	Check(false, L"RestrictedTarget");
	PROJECTION_CHECK(F.Snapshot().GetDocument() == Restricted.GetDocument());
	const auto Stable = F.Snapshot();
	const auto StableHistory = F.Session().GetUndoCount();
	const auto Preview = Access::Preview(Shell).GetReference(Meter);
	PROJECTION_CHECK(Throws<TFormError>(
		[&]
		{
			auto Bad = F.Session().BeginEdit("Refuse event-incompatible target");
			Bad.SetProperties(Meter, std::array{ TFormProperty("Target", TDocumentReference(Data)) });
			F.Session().Commit(std::move(Bad));
		}));
	PROJECTION_CHECK(F.Snapshot().GetDocument() == Stable.GetDocument() && F.Session().GetUndoCount() == StableHistory && Preview &&
		Access::Preview(Shell).GetReference(Meter).GetIdentity() == Preview.GetIdentity());
	F.Type("OnRangeChange", L"OpenTarget");
	F.Commit();
	Access::Settle(Shell);
	Check(true, L"OpenTarget");
	F.Type("OnRangeChange", L"");
	F.Commit();
	Access::Settle(Shell);
	Check(true, L"");
	F.Click(K::Undo);
	Check(true, L"OpenTarget");
	F.Click(K::Redo);
	Check(true, L"");
	unsigned Reentries = 0;
	TCompositeMeter::DesignConstruction = [&]
	{
		++Reentries;
		F.Session().Select(std::array<std::string_view, 1>{ Data });
	};
	Access::Refresh(Shell);
	Access::Settle(Shell);
	PROJECTION_CHECK(Reentries == 1 && !TCompositeMeter::DesignConstruction && Access::Selected(Shell) == Data);
	PROJECTION_CHECK(F.Row("Name").Value == L"ProjectionData" && !F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Target"));
	PROJECTION_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && Access::PreviewMatchesSource(Shell));
	CustomClean(F);
	std::puts(
		"INSPECTOR_PROJECTION choices=event_sensitive set_replace_clear=exact undo_redo=exact design_bindings=empty source=coherent selection_reentry=fresh");
}

void InspectorProjectionAnnotations()
{
	TFixture F;
	auto& Shell = *F.Shell;
	auto Edit = F.Session().BeginEdit("Fresh preview descriptions");
	const auto Panel = Edit.Insert("TPanel", F.Root(), F.Root(), "AnnotationPanel", false,
		std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 13, 17 }, 110, 70 } }) });
	const auto Pages = Edit.Insert("TPageControl", F.Root(), F.Root(), "AnnotationPages", false);
	const auto First = Edit.Insert("TTabSheet", Pages, Pages, "FirstPage", false);
	const auto Second = Edit.Insert("TTabSheet", Pages, Pages, "SecondPage", false);
	Edit.SetProperties(Pages, std::array{ TFormProperty("ActivePage", TDocumentReference(Second)) });
	PROJECTION_CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(Shell);
	F.Select(Pages);
	PROJECTION_CHECK(F.Row("ActivePage").Value == L"SecondPage : Tab Sheet");
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Select(First);
	F.Select(Pages);
	PROJECTION_CHECK(F.Row("ActivePage").Value == L"SecondPage : Tab Sheet");
	PROJECTION_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	F.Select(Panel);
	F.Type("Geometry.x", L"37");
	F.Commit();
	Access::Settle(Shell);
	Access::Refresh(Shell);
	Access::Settle(Shell);
	F.Select(Panel);
	PROJECTION_CHECK(F.Row("Geometry.x").Value == L"37");
	F.Select(Panel);
	const auto Stable = F.Snapshot();
	const auto StableHistory = F.Session().GetUndoCount();
	Access::FailPreview(Shell);
	Access::Refresh(Shell);
	Access::Settle(Shell);
	PROJECTION_CHECK(!Access::HasPreview(Shell) && Access::PreviewFailure(Shell));
	PROJECTION_CHECK(F.Snapshot().GetDocument() == Stable.GetDocument() && F.Session().GetUndoCount() == StableHistory);
	Access::Refresh(Shell);
	Access::Settle(Shell);
	PROJECTION_CHECK(Access::HasPreview(Shell) && Access::PreviewMatchesSource(Shell));
	CustomClean(F);
	std::puts("INSPECTOR_PROJECTION_ANNOTATIONS page=configured geometry=fresh failure=pristine recovery=coherent");
}

void UnknownShellWorkflow();
void UnknownOwnedEditorWorkflow();
void UnknownImageDependencyWorkflow();
#undef PROJECTION_CHECK

void ControlInputDesigner()
{
	InspectorProjectionReferenceChoices();
	InspectorProjectionAnnotations();
	TFixture F;
	auto& Shell = *F.Shell;
	auto E = F.Session().BeginEdit("Input designer graph");
	const auto Host = E.Insert("TPanel", F.Root(), F.Root(), "InputHost", false);
	const auto Child = E.Insert("TLabel", Host, Host, "InputChild", false);
	CHECK(F.Session().Commit(std::move(E)));
	Access::Settle(Shell);
	F.Select(Host);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const std::array<std::string_view, 7> Events{ "OnClick", "OnDblClick", "OnMouseDown", "OnMouseUp", "OnMouseMove", "OnMouseEnter",
		"OnMouseLeave" };
	for (const auto Name : Events)
	{
		const auto* Descriptor = TPanel::StaticClass().FindEvent(Name);
		CHECK(Descriptor);
		CHECK(!F.Row(Name).ReadOnly && F.Row(Name).Description == Descriptor->GetDescription());
		F.Type(Name, L"InputHandler");
		F.Commit();
		Access::Settle(Shell);
	}
	const auto Accepted = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == History + 7);
	for (unsigned I = 0; I < 7; ++I)
		F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	for (unsigned I = 0; I < 7; ++I)
		F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Session().Select(std::array<std::string_view, 2>{ Host, Child });
	Access::Settle(Shell);
	CHECK(!F.Row("OnMouseDown").ReadOnly);
	F.Type("OnMouseDown", L"MultiMouse");
	F.Commit();
	Access::Settle(Shell);
	const auto Multi = F.Snapshot();
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Multi.GetDocument());
	F.Select(Host);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(Shell);
	const auto Copied = F.Snapshot();
	const auto& CopyNode = Node(Copied.GetDocument(), Copy);
	CHECK(Copy != Host && CopyNode.Events == Node(Multi.GetDocument(), Host).Events && CopyNode.Components.size() == 1);
	const auto CopyChild = CopyNode.Components.front();
	CHECK(CopyChild != Child);
	CHECK(Node(Copied.GetDocument(), CopyChild).Parent.Id == Copy &&
		Node(Copied.GetDocument(), CopyChild).Events == Node(Multi.GetDocument(), Child).Events);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Multi.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Copied.GetDocument());
	const auto& Catalog = Access::Catalog(Shell).GetFormCatalog();
	const auto Bytes = WriteForm(Copied.GetDocument(), Catalog);
	CHECK(ReadForm(Bytes, Catalog) == Copied.GetDocument());
	const auto Path = Directory / L"control-input-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	CHECK(!F.Session().IsContentModified() && ReadFormFile(Path, Catalog) == Copied.GetDocument());
	const auto Components = GetBuiltinFormComponents();
	const TTypedFormRuntimeAdapter<TInputDesignerReceiver> Adapter(&RegisterInputDesigner);
	TFormLoadOptions O;
	O.Components = Components;
	O.RuntimeAdapter = &Adapter;
	auto Runtime = LoadForm(F.Ui, Bytes, O);
	CHECK(CaptureForm(Runtime).GetDocument() == Copied.GetDocument());
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(F.Ui, Bytes, O);
	unsigned Calls = 0;
	for (const auto& N : Design.GetSource().GetData().Nodes)
		for (const auto& V : N.Events)
		{
			auto& C = *Design.GetReference(N.Id).Get();
			auto& Event = Components->Describe(C).FindEvent(V.Name)->Get(C);
			CHECK(Event.GetBindingKind() == TEventBindingKind::Empty);
			if (Event.GetSignature() == TEvent<const TMouseEventArgs&>::Signature())
			{
				Event.As<const TMouseEventArgs&>().BindRuntime(Design.GetRoot(),
					[&](TComponent&, const TMouseEventArgs&)
					{
						++Calls;
					});
				const TMouseEventArgs Args{ TMouseButton::Left, TShiftState::None, { 2, 3 } };
				Event.As<const TMouseEventArgs&>().Invoke(Args);
			}
			else if (Event.GetSignature() == TEvent<const TMouseMoveArgs&>::Signature())
			{
				Event.As<const TMouseMoveArgs&>().BindRuntime(Design.GetRoot(),
					[&](TComponent&, const TMouseMoveArgs&)
					{
						++Calls;
					});
				const TMouseMoveArgs Args{ TShiftState::None, { 2, 3 } };
				Event.As<const TMouseMoveArgs&>().Invoke(Args);
			}
			else
			{
				Event.As<>().BindRuntime(Design.GetRoot(),
					[&](TComponent&)
					{
						++Calls;
					});
				Event.As<>().Invoke();
			}
			Event.Clear();
		}
	CHECK(Calls == 0 && !Design.GetRoot().HandleAllocated() && !Design.GetRoot().IsApplicationReady());
	CustomClean(F);
	std::puts(
		"CONTROL_INPUT_DESIGNER rows=7 descriptions=exact history=exact multi_signature=compatible clipboard=remapped save=exact runtime_capture=exact design_calls=0");
}
