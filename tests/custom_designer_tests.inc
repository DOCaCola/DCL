#define CUSTOM_DESIGN_CHECK(E)                                                                                                                       \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TMeterDesignerTag
{
	static TDesignerHostOptions HostOptions()
	{
		TDesignerHostOptions O;
		O.Components = DclExample::MeterComponents();
		O.AdditionalPresentation = DclExample::MeterPresentation();
		O.ResourceModule = GetModuleHandleW(nullptr);
		return O;
	}
};

using TMeterFixture = TDesignerFixture<TMeterDesignerTag>;
using TCompositeMeter = DclTests::CustomControls::Fixture::TCompositeMeter;

struct TCompositeDesignerTag
{
	static std::shared_ptr<const TFormComponentSet> Components()
	{
		static const auto Set = CreateFullFormComponentSet(std::array{
			MakeFormComponentRegistration<DclExample::TMeter>("DclExample::TMeter", "dcl_example/meter.hpp"),
			MakeFormComponentRegistration<DclTests::CustomControls::Fixture::TIntermediateMeter>(
				"DclTests::CustomControls::Fixture::TIntermediateMeter", "custom_graph_components.hpp", nullptr),
			MakeFormComponentRegistration<TCompositeMeter>("DclTests::CustomControls::Fixture::TCompositeMeter", "custom_graph_components.hpp") });
		return Set;
	}

	static TDesignerHostOptions HostOptions()
	{
		static const auto Presentation = []
		{
			auto P = DclExample::MeterPresentation();
			std::vector<TComponentPresentation> V(P.begin(), P.end());
			V.push_back({ "TCompositeMeter", L"Composite Meter", L"Application", 1, "Composite", 1001, L"Composite meter", true, false });
			return V;
		}();
		TDesignerHostOptions O;
		O.Components = Components();
		O.AdditionalPresentation = Presentation;
		O.ResourceModule = GetModuleHandleW(nullptr);
		return O;
	}
};

using TCompositeFixture = TDesignerFixture<TCompositeDesignerTag>;

template<class F>
std::string PlaceCustom(F& Fixture, std::string_view Class = "TExampleMeter")
{
	DesignerToolboxInput(*Fixture.Shell, Class);
	Fixture.Pointer(Fixture.Root(), 23, 31);
	Access::Settle(*Fixture.Shell);
	const auto Id = Access::Selected(*Fixture.Shell);
	if (Node(Fixture.Snapshot().GetDocument(), Id).Class != Class)
		std::fprintf(stderr, "CUSTOM_PLACEMENT class=%.*s selected=%s status=[%ls]\n", static_cast<int>(Class.size()), Class.data(), Id.c_str(),
			Fixture.Status().c_str());
	CUSTOM_DESIGN_CHECK(Node(Fixture.Snapshot().GetDocument(), Id).Class == Class);
	return Id;
}

// The same designer scenarios exercise compiled-in controls and controls loaded from a package.
struct TMeterProperties
{
	const TClassDescriptor& Type;

	std::int64_t Level(const TComponent& Meter) const
	{
		return std::get<std::int64_t>(Type.FindProperty("Level")->Get(Meter));
	}

	bool Emphasized(const TComponent& Meter) const
	{
		return std::get<bool>(Type.FindProperty("Emphasized")->Get(Meter));
	}

	TEventBindingKind Binding(TComponent& Meter) const
	{
		return Type.FindEvent("OnLevelChange")->Get(Meter).GetBindingKind();
	}
};

template<class T = TCustomControl, class F>
T& CustomPreview(F& Fixture, std::string_view Id)
{
	const auto Ref = Access::Preview(*Fixture.Shell).template GetReference<T>(Id);
	CUSTOM_DESIGN_CHECK(Ref);
	return *Ref.Get();
}

template<class F>
void CustomChoose(F& Fixture, std::string_view Property, std::wstring_view Token)
{
	auto& G = Fixture.Grid(Property);
	const auto Key = Fixture.RowKey(Property);
	Access::InspectorPage(*Fixture.Shell, false);
	CUSTOM_DESIGN_CHECK(G.SelectRow(Key) && G.BeginEdit());
	auto& Editor = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*G.GetEditControl());
	const auto Choices = G.ResolveChoices(Key);
	const auto I = std::find_if(Choices.begin(), Choices.end(),
		[&](const auto& C)
		{
			return C.Token == Token;
		});
	CUSTOM_DESIGN_CHECK(I != Choices.end());
	Editor.SetSelectedIndex(static_cast<std::size_t>(I - Choices.begin()));
	NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	if (G.HasPendingEdit())
		NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(*Fixture.Shell);
	CUSTOM_DESIGN_CHECK(!G.HasPendingEdit());
}

template<class F>
void CustomClean(F& Fixture)
{
	CUSTOM_DESIGN_CHECK(!Fixture.App.GetLastException() && Access::DeferredTotal(*Fixture.Shell) == Fixture.DeferredOnEntry);
	CUSTOM_DESIGN_CHECK(!IsWindowVisible(Fixture.Shell->GetHandle()) && !GetCapture());
	CUSTOM_DESIGN_CHECK(!Access::Scene(*Fixture.Shell).Snapshot && !Access::Active(*Fixture.Shell));
}

template<class F>
void CustomOpen(F& Fixture, const Fs::path& Path)
{
	const auto Questions = Fixture.Questions;
	const auto Modified = Fixture.Session().IsContentModified();
	std::printf("7R_CUSTOM_OPEN before_modified=%d before_questions=%u before_pending=%d before_nodes=%zu\n", Modified, Questions,
		Access::QuestionPending(*Fixture.Shell), Fixture.Snapshot().GetDocument().GetData().Nodes.size());
	Fixture.Decide(TQuestionResult::DontSave);
	Fixture.Path(Path);
	Fixture.Click(K::Open);
	std::printf("7R_CUSTOM_OPEN after_questions=%u after_pending=%d after_nodes=%zu selected=%s path_matches=%d\n", Fixture.Questions,
		Access::QuestionPending(*Fixture.Shell), Fixture.Snapshot().GetDocument().GetData().Nodes.size(), Access::Selected(*Fixture.Shell).c_str(),
		Access::Path(*Fixture.Shell) == Fs::absolute(Path));
	CUSTOM_DESIGN_CHECK(!Access::QuestionPending(*Fixture.Shell));
}

template<class Tag>
void CustomDesignerFoundationFor()
{
	TDesignerFixture<Tag> F;
	auto& S = *F.Shell;
	const auto& Catalog = Access::Catalog(S);
	const auto& Entry = Catalog.Find("TExampleMeter");
	const TMeterProperties Meter{ *Entry.Type };
	unsigned Placeable = 0;
	for (std::size_t I = 0; I < Catalog.GetCount(); ++I)
		Placeable += Catalog.GetEntry(I).IsPlaceable() ? 1 : 0;
	CUSTOM_DESIGN_CHECK(F.template Control<TListView>("Toolbox").GetItems().GetCount() == 2 * Placeable + 1);
	CUSTOM_DESIGN_CHECK(Entry.DisplayName == L"Application Meter" && Entry.Category == L"Application" && Entry.NameSeed == "Meter");
	CUSTOM_DESIGN_CHECK(Entry.IconResource == 1001 && Entry.IsVisual() && Entry.IsPlaceable() && !Entry.TrayItem);
	if constexpr (std::same_as<Tag, TMeterDesignerTag>)
	{
		CUSTOM_DESIGN_CHECK(FindResourceW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(Entry.IconResource), RT_GROUP_ICON));
	}
	else
		CUSTOM_DESIGN_CHECK(FindResourceW(Entry.ResourceModule, MAKEINTRESOURCEW(Entry.IconResource), RT_GROUP_ICON));
	CUSTOM_DESIGN_CHECK(F.template Control<TListView>("Toolbox").FindItem("TExampleMeter"));
	const auto History = F.Session().GetUndoCount();
	const auto Id = PlaceCustom(F);
	const auto& N = Node(F.Snapshot().GetDocument(), Id);
	CUSTOM_DESIGN_CHECK(N.Name == "Meter1" && N.Parent.Id == F.Root() && N.Components.empty() && F.Session().GetUndoCount() == History + 1);
	CUSTOM_DESIGN_CHECK(Access::BrowserNode(S, Id) && !F.template Control<TListView>("ComponentTray").FindItem(Id));
	CUSTOM_DESIGN_CHECK(typeid(CustomPreview(F, Id)) == typeid(DclExample::TMeter));
	CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).GetMode() == TCreationMode::Design && Meter.Level(CustomPreview(F, Id)) == 40);
	for (const auto Name : { "Name", "Caption", "Geometry.x", "Geometry.y", "Geometry.width", "Geometry.height", "Align", "LayoutOrder", "MinWidth",
			 "MinHeight", "Enabled", "Visible", "Level", "Emphasized", "OnLevelChange" })
		CUSTOM_DESIGN_CHECK(!F.Row(Name).ReadOnly);
	CUSTOM_DESIGN_CHECK(
		F.Row("Owner").ReadOnly && F.Row("Parent").ReadOnly && !F.template Control<TPropertyGrid>("PropertiesGrid").FindRow("property:ControlId"));
	CUSTOM_DESIGN_CHECK(
		F.Choices("Emphasized").size() == 2 && F.Choices("Align").size() == 6 && F.Row("ContextMenu").Editor == TPropertyEditorKind::Reference);
	F.Type("Level", L"67");
	F.Commit();
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(Meter.Level(CustomPreview(F, Id)) == 67);
	for (const auto Text : { L"-1", L"101", L"invalid" })
	{
		const auto Before = F.Snapshot();
		const auto Count = F.Session().GetUndoCount();
		const TComponentRef<TCustomControl> Old(CustomPreview(F, Id));
		F.Type("Level", Text);
		F.Commit();
		CUSTOM_DESIGN_CHECK(F.Grid("Level").HasPendingEdit() && !F.Grid("Level").GetError().empty());
		CUSTOM_DESIGN_CHECK(
			&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Count && Old && Old.Get() == &CustomPreview(F, Id));
		F.Cancel();
	}
	CustomChoose(F, "Emphasized", L"true");
	CUSTOM_DESIGN_CHECK(Meter.Emphasized(CustomPreview(F, Id)));
	F.Type("Caption", L"Registered application display");
	F.Commit();
	Access::Settle(S);
	F.Type("OnLevelChange", L"HandleLevel");
	F.Commit();
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).GetCaption() == L"Registered application display" && F.Row("OnLevelChange").Value == L"HandleLevel");
	CUSTOM_DESIGN_CHECK(Meter.Binding(CustomPreview(F, Id)) == TEventBindingKind::Empty);
	const auto Stable = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	const TComponentRef<TCustomControl> Old(CustomPreview(F, Id));
	Access::Refresh(S);
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(!Old && F.Snapshot().GetDocument() == Stable.GetDocument() && F.Session().GetUndoCount() == Count);
	const auto Second = PlaceCustom(F);
	CUSTOM_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Second).Name == "Meter2");
	F.Session().Select(std::array<std::string_view, 2>{ Id, Second });
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(F.Row("Level").Mixed);
	const auto Mixed = F.Snapshot();
	const auto MixedCount = F.Session().GetUndoCount();
	F.Type("Level", L"82");
	F.Commit();
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(
		Meter.Level(CustomPreview(F, Id)) == 82 && Meter.Level(CustomPreview(F, Second)) == 82 && F.Session().GetUndoCount() == MixedCount + 1);
	F.Click(K::Undo);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Mixed.GetDocument());
	F.Click(K::Redo);
	CustomClean(F);
	std::printf("7R_DESIGN_FOUNDATION profile=31/27/27/21/22 provider_icon=1001 placement=1 inspector=1 input_inert=1 multi_edit=1\n");
}

void CustomDesignerFoundation()
{
	CustomDesignerFoundationFor<TMeterDesignerTag>();
}

template<class Tag>
void CustomDesignerDocumentsFor()
{
	TDesignerFixture<Tag> F;
	auto& S = *F.Shell;
	const auto Id = PlaceCustom(F);
	const auto& Catalog = Access::Catalog(S).GetFormCatalog();
	auto Seed = F.Session().BeginEdit("Application meter document");
	const TMeterProperties Meter{ *Catalog.Find("TExampleMeter") };
	Seed.SetProperties(Id,
		std::array{ TFormProperty("Level", std::int64_t{ 67 }), TFormProperty("Emphasized", true),
			TFormProperty("Caption", std::string("Persistent meter")) });
	Seed.SetEventSymbol(Id, "OnLevelChange", "MeterChanged");
	const auto Owned = Seed.Insert("TComponent", Id, {}, "MeterData", false);
	CUSTOM_DESIGN_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	F.Select(Id);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto Fragment = CopyComponents(F.Session());
	CUSTOM_DESIGN_CHECK(
		Fragment.Nodes.size() == 2 && ReadFragment(WriteFragment(Fragment, Catalog), Catalog) == NormalizeFragment(Fragment, Catalog));
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto CopyId = Access::Selected(S);
	const auto& Copy = Node(F.Snapshot().GetDocument(), CopyId);
	CUSTOM_DESIGN_CHECK(CopyId != Id && Copy.Class == "TExampleMeter" && Copy.Name == "Meter2" &&
		Copy.Events == Node(Before.GetDocument(), Id).Events && Copy.Components.size() == 1);
	CUSTOM_DESIGN_CHECK(Meter.Level(CustomPreview(F, CopyId)) == 67 && Meter.Emphasized(CustomPreview(F, CopyId)) &&
		CustomPreview(F, CopyId).GetCaption() == L"Persistent meter");
	CUSTOM_DESIGN_CHECK(F.Session().GetUndoCount() == History + 1 && F.Snapshot().GetDocument().GetData().Nodes.size() == 5);
	F.Click(K::Undo);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	F.Select(CopyId);
	F.Click(K::Delete);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Select(Id);
	F.Click(K::Cut);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1);
	F.Click(K::Undo);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Select(Id);
	const auto File = Directory / L"custom-meter-designer.dclForm";
	F.Path(File);
	F.Click(K::Save);
	CUSTOM_DESIGN_CHECK(ReadFormFile(File, Catalog) == Before.GetDocument() && !F.Session().IsContentModified());
	const TComponentRef<TCustomControl> Old(CustomPreview(F, Id));
	F.Click(K::New);
	CUSTOM_DESIGN_CHECK(!Old);
	CustomOpen(F, File);
	F.Select(Id);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && typeid(CustomPreview(F, Id)) == typeid(DclExample::TMeter));
	CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).FindComponent("MeterData") == Access::Preview(S).GetReference(Owned).Get());
	CUSTOM_DESIGN_CHECK(F.Row("OnLevelChange").Value == L"MeterChanged" && Meter.Binding(CustomPreview(F, Id)) == TEventBindingKind::Empty);
	const auto Stable = F.Snapshot();
	const auto Undo = F.Session().GetUndoCount();
	const auto Redo = F.Session().GetRedoCount();
	const TComponentRef<TCustomControl> Current(CustomPreview(F, Id));
	const auto SavedPath = Access::Path(S);
	const auto Selected = Access::Selected(S);
	const auto Source = WriteForm(Stable.GetDocument(), Catalog);
	std::optional<TFormDocument> MissingDocument;
	Fs::path MissingPath;
	for (const auto& [From, To] : std::array{ std::pair{ "TExampleMeter", "TMissingProviderMeter" }, std::pair{ "Level", "UnsupportedLevel" } })
	{
		auto Invalid = Source;
		const auto At = Invalid.find(From);
		CUSTOM_DESIGN_CHECK(At != Invalid.npos);
		Invalid.replace(At, std::char_traits<char>::length(From), To);
		bool Exact = false;
		try
		{
			ReadForm(Invalid, Catalog);
		}
		catch (const TFormError& Error)
		{
			const auto& D = Error.GetDiagnostic();
			const bool Unknown = std::string_view(From) == "TExampleMeter";
			Exact = D.Code == (Unknown ? TFormErrorCode::UnknownClass : TFormErrorCode::UnknownProperty) && D.ComponentId == Id &&
				D.Path == (Unknown ? "/root/components/0/class" : "/root/components/0/properties/UnsupportedLevel") && D.Actual == To;
		}
		CUSTOM_DESIGN_CHECK(Exact);
		const auto Bad = Directory / (std::string("custom-invalid-") + From + ".dclForm");
		{
			std::ofstream Out(Bad, std::ios::binary);
			Out << Invalid;
		}
		if (std::string_view(From) == "TExampleMeter")
		{
			MissingPath = Bad;
			MissingDocument = ReadForm(Invalid, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown);
			continue;
		}
		F.Path(Bad);
		F.Click(K::Open);
		CUSTOM_DESIGN_CHECK(
			&F.Snapshot().GetDocument() == &Stable.GetDocument() && F.Session().GetUndoCount() == Undo && F.Session().GetRedoCount() == Redo);
		CUSTOM_DESIGN_CHECK(Current && Current.Get() == &CustomPreview(F, Id) && Access::Selected(S) == Selected && Access::Path(S) == SavedPath &&
			!F.Status().empty());
	}
	auto BadOptions = Tag::HostOptions();
	BadOptions.Components = GetBuiltinFormComponents();
	CUSTOM_DESIGN_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			MakeComponent<TDesignerShell>(TConstructionContext(F.Ui), BadOptions);
		}));
	CUSTOM_DESIGN_CHECK(Current && &F.Snapshot().GetDocument() == &Stable.GetDocument() && F.Session().GetUndoCount() == Undo);
	CUSTOM_DESIGN_CHECK(MissingDocument.has_value());
	CustomOpen(F, MissingPath);
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(
		!Current && F.Snapshot().GetDocument() == *MissingDocument && F.Session().GetUndoCount() == 0 && F.Session().GetRedoCount() == 0);
	CUSTOM_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Id).Class == "TMissingProviderMeter" && Node(F.Snapshot().GetDocument(), Id).Opaque);
	CUSTOM_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Id).Components == std::vector<std::string>{ Owned });
	CUSTOM_DESIGN_CHECK(Access::Path(S) == Fs::absolute(MissingPath) && Access::HasPreview(S));
	{
		TFixture Stock;
		Stock.Place();
		Access::Settle(*Stock.Shell);
		const auto StockId = Access::Selected(*Stock.Shell);
		const auto StockView = Access::Preview(*Stock.Shell).GetReference(StockId);
		Stock.Decide(TQuestionResult::DontSave);
		Stock.Path(File);
		Stock.Click(K::Open);
		const auto& StockCatalog = Access::Catalog(*Stock.Shell).GetFormCatalog();
		CUSTOM_DESIGN_CHECK(Throws<TFormError>(
			[&]
			{
				ReadForm(Source, StockCatalog);
			}));
		CUSTOM_DESIGN_CHECK(Stock.Snapshot().GetDocument() == ReadForm(Source, StockCatalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown));
		CUSTOM_DESIGN_CHECK(!StockView && Stock.Session().GetUndoCount() == 0 && Stock.Session().GetRedoCount() == 0);
		CUSTOM_DESIGN_CHECK(Node(Stock.Snapshot().GetDocument(), Id).Class == "TExampleMeter" && Node(Stock.Snapshot().GetDocument(), Id).Opaque);
		CUSTOM_DESIGN_CHECK(Node(Stock.Snapshot().GetDocument(), Id).Components == std::vector<std::string>{ Owned });
		CUSTOM_DESIGN_CHECK(Access::Selected(*Stock.Shell) == Stock.Root() && Access::Path(*Stock.Shell) == Fs::absolute(File));
		CustomClean(Stock);
	}
	CustomClean(F);
	std::printf(
		"7R_DESIGN_DOCUMENTS typed_preview=1 owned_closure=1 clipboard_duplicate=1 cut_delete_history=1 save_reload=1 known_invalid_replacement=refused missing_class=preserved strict_reader=refused immutable_profile=1\n");
}

void CustomDesignerDocuments()
{
	CustomDesignerDocumentsFor<TMeterDesignerTag>();
}

template<class Tag>
void CustomDesignerGeometryFor()
{
	TDesignerFixture<Tag> F;
	auto& S = *F.Shell;
	const auto Id = PlaceCustom(F);
	const auto NativeGeometry = [&]
	{
		auto& Meter = CustomPreview(F, Id);
		const auto Bounds = Meter.GetNativeBounds().value();
		RECT Native{};
		CUSTOM_DESIGN_CHECK(GetWindowRect(Meter.GetHandle(), &Native));
		MapWindowPoints(nullptr, Meter.GetParent()->GetHandle(), reinterpret_cast<POINT*>(&Native), 2);
		CUSTOM_DESIGN_CHECK(Native.left == Bounds.Left && Native.top == Bounds.Top && Native.right - Native.left == Bounds.Width &&
			Native.bottom - Native.top == Bounds.Height);
	};
	for (const bool Resize : { false, true })
	{
		const auto Scene = Access::PreparedScene(S);
		CUSTOM_DESIGN_CHECK(Scene.Eligible && !Scene.Fixed && Scene.Shape.GripCount == 8);
		NativeGeometry();
		const auto Before = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		auto Expected = std::get<Dcl::TChildGeometry>(CustomPreview(F, Id).GetGeometry());
		if (Resize)
		{
			*Expected.Width += 17;
			*Expected.Height += 13;
		}
		else
		{
			Expected.Position.X += 17;
			Expected.Position.Y += 13;
		}
		auto E = F.Session().BeginEdit(Resize ? "Resize custom meter" : "Move custom meter");
		E.SetProperties(Id, std::array{ TFormProperty("Geometry", Dcl::TControlGeometry{ Expected }) });
		CUSTOM_DESIGN_CHECK(F.Session().Commit(std::move(E)));
		Access::Settle(S);
		CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).GetGeometry() == Dcl::TControlGeometry(Expected) && F.Session().GetUndoCount() == History + 1);
		NativeGeometry();
		F.Click(K::Undo);
		CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
		F.Click(K::Redo);
	}
	auto E = F.Session().BeginEdit("Custom client geometry");
	const auto Panel = E.Insert("TPanel", F.Root(), F.Root(), "LayoutHost", false,
		std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 320, 180 } }) });
	E.SetParent(Id, Panel);
	E.MoveOwner(Id, Panel);
	E.SetProperties(Id,
		std::array{ TFormProperty("Align", std::int64_t{ 5 }), TFormProperty("MinWidth", std::int64_t{ 90 }),
			TFormProperty("MinHeight", std::int64_t{ 45 }) });
	CUSTOM_DESIGN_CHECK(F.Session().Commit(std::move(E)));
	Access::Settle(S);
	F.Select(Id);
	CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).GetOwner() == Access::Preview(S).GetReference(Panel).Get() &&
		CustomPreview(F, Id).GetParent() == Access::Preview(S).GetReference<TPanel>(Panel).Get());
	const auto Scene = Access::PreparedScene(S);
	CUSTOM_DESIGN_CHECK(Scene.Fixed && Scene.Shape.GripCount == 0);
	RECT Client{};
	CUSTOM_DESIGN_CHECK(GetClientRect(CustomPreview(F, Id).GetParent()->GetHandle(), &Client));
	// The host panel has no bevel, so its aligned client fills the whole client area.
	CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).GetNativeBounds().value() == (TPixelBounds{ 0, 0, Client.right, Client.bottom }));
	NativeGeometry();
	auto Shrink = F.Session().BeginEdit("Custom client minimum");
	Shrink.SetProperties(Panel, std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 50, 30 } }) });
	CUSTOM_DESIGN_CHECK(F.Session().Commit(std::move(Shrink)));
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).GetParent()->GetLayoutStatus() == TLayoutStatus::Overflow);
	const auto MinimumPixels = LogicalToPixels(TLogicalSize{ 90, 45 }, CustomPreview(F, Id).GetWindowDpi().value());
	CUSTOM_DESIGN_CHECK(CustomPreview(F, Id).GetNativeBounds().value().Width >= MinimumPixels.Width &&
		CustomPreview(F, Id).GetNativeBounds().value().Height >= MinimumPixels.Height);
	NativeGeometry();
	CustomClean(F);
	std::printf("7R_DESIGN_GEOMETRY ordinary_grips=8 graph_move_resize=1 native_bounds=1 client_grips=0 minima_overflow=1 parent_owner=1\n");
}

void CustomDesignerGeometry()
{
	CustomDesignerGeometryFor<TMeterDesignerTag>();
}

void CustomDesignerMetadata()
{
	TCompositeFixture F;
	auto& S = *F.Shell;
	const auto& Catalog = Access::Catalog(S);
	unsigned Placeable = 0;
	for (std::size_t I = 0; I < Catalog.GetCount(); ++I)
		Placeable += Catalog.GetEntry(I).IsPlaceable() ? 1 : 0;

	CUSTOM_DESIGN_CHECK(
		F.Control<TListView>("Toolbox").GetItems().GetCount() == 2 * Placeable + 1 && !Catalog.GetFormCatalog().Find("TIntermediateMeter"));
	const auto Parent = PlaceCustom(F, "TCompositeMeter");
	for (const auto Name : { "Caption", "Level", "Low", "High", "Target", "OnLevelChange", "OnRangeChange" })
		CUSTOM_DESIGN_CHECK(!F.Row(Name).ReadOnly);
	for (const auto Name : { "Emphasized", "ContextMenu", "TraceCounter", "ControlId" })
		CUSTOM_DESIGN_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow(std::string("property:") + Name));
	F.Type("Low", L"20");
	F.Commit();
	Access::Settle(S);
	F.Type("High", L"80");
	F.Commit();
	Access::Settle(S);
	const auto Before = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	F.Type("Low", L"90");
	F.Commit();
	CUSTOM_DESIGN_CHECK(F.Grid("Low").HasPendingEdit() && !F.Grid("Low").GetError().empty() && &F.Snapshot().GetDocument() == &Before.GetDocument() &&
		F.Session().GetUndoCount() == Count);
	F.Cancel();
	for (const auto& [Event, Symbol] : std::array{ std::pair{ "OnLevelChange", L"InheritedChanged" }, std::pair{ "OnRangeChange", L"RangeChanged" } })
	{
		F.Type(Event, Symbol);
		F.Commit();
		Access::Settle(S);
	}
	auto E = F.Session().BeginEdit("Custom container graph");
	const auto Child = E.Insert("TExampleMeter", Parent, Parent, "ChildMeter", false);
	E.SetProperties(Parent, std::array{ TFormProperty("Target", TDocumentReference(Child)) });
	CUSTOM_DESIGN_CHECK(F.Session().Commit(std::move(E)));
	Access::Settle(S);
	F.Select(Parent);
	CUSTOM_DESIGN_CHECK(typeid(CustomPreview<TCompositeMeter>(F, Parent)) == typeid(TCompositeMeter));
	CUSTOM_DESIGN_CHECK(CustomPreview<TCompositeMeter>(F, Parent).GetTarget().Get() == &CustomPreview(F, Child));
	CUSTOM_DESIGN_CHECK(F.Row("Target").Editor == TPropertyEditorKind::Reference);
	const std::wstring ChildToken(Child.begin(), Child.end());
	const auto TargetChoices = F.Choices("Target");
	CUSTOM_DESIGN_CHECK(std::any_of(TargetChoices.begin(), TargetChoices.end(),
		[&](const auto& C)
		{
			return C.Token == ChildToken;
		}));
	CustomChoose(F, "Target", L"");
	CUSTOM_DESIGN_CHECK(!CustomPreview<TCompositeMeter>(F, Parent).GetTarget());
	CustomChoose(F, "Target", ChildToken);
	const auto Stable = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	CUSTOM_DESIGN_CHECK(Throws<TFormError>(
		[&]
		{
			auto Bad = F.Session().BeginEdit("Wrong reference");
			Bad.SetProperties(Parent, std::array{ TFormProperty("Target", std::int64_t{ 3 }) });
		}));
	CUSTOM_DESIGN_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			auto Bad = F.Session().BeginEdit("Leaf child");
			Bad.Insert("TButton", F.Root(), Child, "Forbidden");
		}));
	CUSTOM_DESIGN_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			auto Bad = F.Session().BeginEdit("Leaf parent");
			Bad.SetParent(Parent, Child);
		}));
	CUSTOM_DESIGN_CHECK(&F.Snapshot().GetDocument() == &Stable.GetDocument() && F.Session().GetUndoCount() == History);
	F.Session().Select(std::array<std::string_view, 2>{ Parent, Child });
	Access::Settle(S);
	CUSTOM_DESIGN_CHECK(F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Level") &&
		F.Control<TPropertyGrid>("EventsGrid").FindRow("event:OnLevelChange"));
	CUSTOM_DESIGN_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Low") &&
		!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Emphasized") &&
		!F.Control<TPropertyGrid>("EventsGrid").FindRow("event:OnRangeChange"));
	F.Select(Parent);
	const auto Fragment = CopyComponents(F.Session());
	CUSTOM_DESIGN_CHECK(Fragment.Nodes.size() == 2);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto CopyId = Access::Selected(S);
	const auto& Copy = Node(F.Snapshot().GetDocument(), CopyId);
	CUSTOM_DESIGN_CHECK(Copy.Class == "TCompositeMeter" && Copy.Components.size() == 1 && Copy.Events == Node(Stable.GetDocument(), Parent).Events);
	const auto CopiedChild = Copy.Components.front();
	CUSTOM_DESIGN_CHECK(CopiedChild != Child && Node(F.Snapshot().GetDocument(), CopiedChild).Parent.Id == CopyId);
	CUSTOM_DESIGN_CHECK(CustomPreview<TCompositeMeter>(F, CopyId).GetTarget().Get() == &CustomPreview(F, CopiedChild));
	CUSTOM_DESIGN_CHECK(CustomPreview<TCompositeMeter>(F, CopyId).GetLow() == 20 && CustomPreview<TCompositeMeter>(F, CopyId).GetHigh() == 80);
	CUSTOM_DESIGN_CHECK(CustomPreview<TCompositeMeter>(F, CopyId).GetOnLevelChange().GetBindingKind() == TEventBindingKind::Empty &&
		CustomPreview<TCompositeMeter>(F, CopyId).GetOnRangeChange().GetBindingKind() == TEventBindingKind::Empty);
	F.Click(K::Undo);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Stable.GetDocument());
	F.Click(K::Redo);
	F.Select(CopyId);
	F.Click(K::Delete);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Stable.GetDocument());
	const auto File = Directory / L"custom-container-designer.dclForm";
	F.Path(File);
	F.Click(K::Save);
	F.Click(K::New);
	CustomOpen(F, File);
	F.Select(Parent);
	CUSTOM_DESIGN_CHECK(F.Snapshot().GetDocument() == Stable.GetDocument() &&
		CustomPreview<TCompositeMeter>(F, Parent).GetTarget().Get() == &CustomPreview(F, Child));
	CUSTOM_DESIGN_CHECK(F.Row("OnRangeChange").Value == L"RangeChanged" && F.Row("OnLevelChange").Value == L"InheritedChanged");
	auto Inherit = F.Session().BeginEdit("Popup through a withheld container property");
	const auto Popup = Inherit.Insert("TContextMenu", F.Root(), {}, "InheritedPopup", false);
	Inherit.Insert("TMenuItem", Popup, {}, "InheritedCommand", false, std::array{ TFormProperty("Caption", std::string("Inherited command")) });
	Inherit.SetProperties(F.Root(), std::array{ TFormProperty("ContextMenu", TDocumentReference(Popup)) });
	CUSTOM_DESIGN_CHECK(F.Session().Commit(std::move(Inherit)));
	Access::Settle(S);
	F.Select(Child);
	CUSTOM_DESIGN_CHECK(F.Row("ContextMenu").ChoiceToken.empty() &&
		F.Row("ContextMenu").Description.find(L"InheritedPopup from " + DclDesigner::Wide(Node(F.Snapshot().GetDocument(), F.Root()).Name)) !=
			std::wstring::npos);
	CUSTOM_DESIGN_CHECK(Detail::TCommandTestAccess::ContextProvider(CustomPreview(F, Child)).Get() == &Access::Preview(S).GetRoot());
	F.Click(K::OpenContextMenu);
	CUSTOM_DESIGN_CHECK(Access::Canvas(S).GetOpenContextMenu().GetIdentity() == Access::Preview(S).GetReference<TContextMenu>(Popup).GetIdentity());
	Access::Canvas(S).CloseContextMenu();
	CustomClean(F);
	std::printf(
		"7R_DESIGN_METADATA profile=33/28/28/22/23 inherited_declared_events=1 runtimeonly_withholding=1 group_validation=1 reference_remap=1 leaf_refusal=1 closure=1\n");
}

#undef CUSTOM_DESIGN_CHECK
