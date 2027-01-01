constexpr std::string_view UnknownPreviewText = R"({
 "version":10,
 "root":{"class":"TForm","name":"Main",
 "parent":null,"properties":{"ActionList":{"$ref":"Actions"}},"events":{},"components":[
 {"class":"TButton","name":"Button1",
  "parent":"Main",
  "properties":{"Action":{"$ref":"Actions.MissingData"}},"events":{},"components":[]},
 {"class":"MissingContainer","name":"Missing1",
  "parent":"Main",
  "properties":{ "Left":24, "Top":40, "Width":180, "Height":100,
   "Geometry":"package-defined geometry payload" },
  "events":{ "UnknownEvent" : "\u0048andler" },"components":[
   {"class":"TButton","name":"ChildButton",
    "parent":"Missing1","properties":{},"events":{},"components":[]}]},
 {"class":"TPageControl","name":"Pages",
  "parent":"Main",
  "properties":{"ActivePage":{"$ref":"Pages.MissingSheet"},
   "Geometry":{"x":300,"y":160,"width":300,"height":200}},"events":{},"components":[
   {"class":"MissingSheet","name":"MissingSheet",
    "parent":"Pages","properties":{},"events":{},"components":[]},
   {"class":"TTabSheet","name":"KnownSheet",
    "parent":"Pages","properties":{},"events":{},"components":[
     {"class":"TButton","name":"SheetButton",
      "parent":"Pages.KnownSheet","properties":{},"events":{},"components":[]}]}]},
 {"class":"TActionList","name":"Actions",
  "properties":{},"events":{},"components":[
   {"class":"MissingData","name":"MissingData",
    "properties":{"Records":[{"Value":1,"Target":{"$ref":"Missing1"}}]},"events":{},"components":[
     {"class":"TComponent","name":"KnownData",
      "properties":{},"events":{},"components":[]}]}]}
 ]},
 "zOrder":{"Main":[
 "Button1","Missing1","Pages"],
 "Missing1":["Missing1.ChildButton"],
 "Pages":["Pages.MissingSheet","Pages.KnownSheet"],
 "Pages.KnownSheet":["Pages.KnownSheet.SheetButton"]}
})";

std::string PreviewFixtureId(const TFormDocument& Document, std::string_view Name)
{
	for (const auto& Item : Document.GetData().Nodes)
		if (Item.Name == Name)
			return Item.Id;
	throw std::logic_error("Missing named preview component.");
}

void UnknownPreviewFoundation()
{
	auto Components = CreateFullFormComponentSet();
	const auto Catalog = Components->GetCatalog();
	const auto Source = ReadForm(UnknownPreviewText, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown);
	const auto Before = Source;
	const auto Encoded = WriteForm(Source, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown);
	const auto Plan = PrepareDesignerPreview(Source, Catalog, Components);
	CHECK(Source == Before && Plan.Entries.size() == Source.GetData().Nodes.size());
	for (const auto& Entry : Plan.Entries)
		CHECK(Entry.OriginalId == Entry.ProjectionId);
	for (const auto Name : { "Missing1", "MissingData", "MissingSheet" })
		CHECK(PreviewEntry(Plan.Entries, PreviewFixtureId(Source, Name)).Kind == TPreviewKind::Unavailable);
	for (const auto Name : { "Pages", "KnownSheet", "Actions" })
	{
		CHECK(PreviewEntry(Plan.Entries, PreviewFixtureId(Source, Name)).Kind == TPreviewKind::Blocked);
		CHECK(!PreviewEntry(Plan.Entries, PreviewFixtureId(Source, Name)).Reason.empty());
	}
	for (const auto Name : { "Main", "Button1", "ChildButton", "KnownData", "SheetButton" })
		CHECK(PreviewEntry(Plan.Entries, PreviewFixtureId(Source, Name)).Kind == TPreviewKind::Actual);
	CHECK(PreviewEntry(Plan.Entries, PreviewFixtureId(Source, "Button1")).OmittedReferences == std::vector<std::string>{ "Action" });
	CHECK(Node(Source, PreviewFixtureId(Source, "Button1")).Properties != Node(Plan.Document, PreviewFixtureId(Source, "Button1")).Properties);
	const auto& Unknown = Node(Plan.Document, PreviewFixtureId(Source, "Missing1"));
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Unknown, "Geometry"))).Position.X == 68);
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Unknown, "Geometry"))).Position.Y == 60);
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Unknown, "Geometry"))).Width.value() == 180);
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Unknown, "Geometry"))).Height.value() == 72);
	CHECK(!Components->FindClass("_DclDesignerPreview") && !Catalog.Find("MissingContainer"));
	CHECK(WriteForm(Source, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown) == Encoded);
	TUiContext Ui;
	TFormLoadOptions Options;
	Options.Mode = TConstructionMode::Design();
	Options.Components = Plan.Components;
	auto Graph = [&]
	{
		const TDesignerPreviewFactoryScope Factory(Plan.Components);
		return LoadForm(Ui, Plan.Document, Options);
	}();
	CHECK(!Graph.GetRoot().HandleAllocated() && Graph.GetRoot().GetMode() == TCreationMode::Design);
	CHECK(typeid(*Graph.GetReference(PreviewFixtureId(Source, "Button1")).Get()) == typeid(TButton));
	CHECK(typeid(*Graph.GetReference(PreviewFixtureId(Source, "ChildButton")).Get()) == typeid(TButton));
	CHECK(typeid(*Graph.GetReference(PreviewFixtureId(Source, "SheetButton")).Get()) == typeid(TButton));
	CHECK(Graph.GetReference<TCustomControl>(PreviewFixtureId(Source, "Missing1")).Get()->GetComponentCount() == 1);
	CHECK(!Graph.GetReference<TButton>(PreviewFixtureId(Source, "Button1")).Get()->GetAction());
	CHECK(Graph.GetReference<TButton>(PreviewFixtureId(Source, "ChildButton")).Get()->GetParent() ==
		Graph.GetReference(PreviewFixtureId(Source, "Missing1")).Get());
	CHECK(Graph.GetReference<TButton>(PreviewFixtureId(Source, "SheetButton")).Get()->GetParent() ==
		Graph.GetReference(PreviewFixtureId(Source, "KnownSheet")).Get());
	auto RootText = std::string(UnknownPreviewText);
	const auto At = RootText.find("\"class\":\"TForm\"");
	CHECK(At != RootText.npos);
	RootText.replace(At, 15, "\"class\":\"MissingRoot\"");
	const auto UnknownRoot = ReadForm(RootText, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown);
	const auto RootPlan = PrepareDesignerPreview(UnknownRoot, Catalog, Components);
	CHECK(PreviewEntry(RootPlan.Entries, PreviewFixtureId(Source, "Main")).Kind == TPreviewKind::Unavailable);
	CHECK(Node(RootPlan.Document, PreviewFixtureId(Source, "Main")).Class == "TForm");
	TLoadedForm RetainedGraph;
	std::weak_ptr<const TFormComponentSet> Profile;
	{
		const auto Origin = CreateFullFormComponentSet();
		Profile = Origin;
		const auto RetainedPlan = PrepareDesignerPreview(Source, Origin->GetCatalog(), Origin);
		TFormLoadOptions RetainedOptions;
		RetainedOptions.Mode = TConstructionMode::Design();
		RetainedOptions.Components = RetainedPlan.Components;
		const TDesignerPreviewFactoryScope Factory(RetainedPlan.Components);
		RetainedGraph = LoadForm(Ui, RetainedPlan.Document, RetainedOptions);
	}
	CHECK(!Profile.expired());
	RetainedGraph = {};
	CHECK(Profile.expired());
	std::printf(
		"7V_PREVIEW_PLAN unavailable=3 blocked=3 real_known=5 omitted_reference=1 unknown_bounds=neutral known_bounds=validated root=inert authoritative=unchanged\n");
}

template<unsigned Index>
class TPreviewNameCollision final : public TCustomControl
{
public:
	explicit TPreviewNameCollision(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}

	using TIdentityClass = TPreviewNameCollision;
	static const Dcl::TClassIdentity& StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity(Index == 0 ? "_DclDesignerPreview" : "_DclDesignerPreview1", &TCustomControl::StaticIdentity());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const auto& Layout = GetCustomControlLayoutMetadata();

			return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::vector(Layout.Properties.begin(), Layout.Properties.end()),
				{}, Dcl::TClassConstruction::Concrete, std::vector(Layout.Defaults.begin(), Layout.Defaults.end()), {},
				TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {}, Layout.Capabilities);
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

std::shared_ptr<const TFormComponentSet> PreviewCollisionComponents()
{
	return CreateFullFormComponentSet(std::array{ MakeFormComponentRegistration<TPreviewNameCollision<0>>("Test::TPreviewNameCollision0", "test.hpp"),
		MakeFormComponentRegistration<TPreviewNameCollision<1>>("Test::TPreviewNameCollision1", "test.hpp") });
}

class TPreviewDiagnosticControl final : public TCustomControl
{
public:
	explicit TPreviewDiagnosticControl(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}

	using TIdentityClass = TPreviewDiagnosticControl;
	static const Dcl::TClassIdentity& StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("_DclDesignerPreviewX", &TCustomControl::StaticIdentity());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const auto& Layout = GetCustomControlLayoutMetadata();

			return TClassDescriptor(
				StaticIdentity(), &TCustomControl::StaticClass(), std::vector(Layout.Properties.begin(), Layout.Properties.end()), {},
				Dcl::TClassConstruction::Concrete, std::vector(Layout.Defaults.begin(), Layout.Defaults.end()), {},
				TVisualCapabilities{ true, false, false }, nullptr, nullptr,
				+[](const TComponentGraphNode& Node, const TComponentGraphView& View)
				{
					if (!Node.Parent)
						return;
					const auto& Parent = View.Find(*Node.Parent);
					if (!Parent.IsClassAvailable())
					{
						View.Defer(Parent, "_DclDesignerPreviewX sizing");
						return;
					}
					if (Parent.GetClassNameUtf8().starts_with("_DclDesignerPreview"))
						throw TComponentGraphError(
							TComponentGraphErrorKind::Property, Node.Id, "Geometry", "_DclDesignerPreviewX Geometry cannot use a private parent");
				},
				{}, Layout.Capabilities);
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

void UnknownShellWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto DeferredBefore = Access::DeferredTotal(S);
	const auto Path = Directory / L"unknown-shell.dclForm";
	{
		std::ofstream Out(Path, std::ios::binary);
		Out << UnknownPreviewText;
		Out.close();
		CHECK(Out.good());
	}
	CustomOpen(F, Path);
	Access::Settle(S);
	CHECK(Access::HasPreview(S) && F.Snapshot().GetDocument().GetData().Nodes.size() == 11);
	CHECK(F.Session().GetDocumentPolicy() == TFormDocumentPolicy::DesignerPreserveUnknown);
	const auto Original = F.Snapshot();
	const auto Missing = PreviewFixtureId(Original.GetDocument(), "Missing1"), Child = PreviewFixtureId(Original.GetDocument(), "ChildButton");
	F.Select(Missing);
	Access::Settle(S);
	CHECK(!Access::CommandAction(S, K::MoveToParent).Get()->GetEnabled());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Access::ParentPlan(S);
		}));
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	CHECK(!F.Row("Name").ReadOnly && Grid.FindRow("opaque:class") && Grid.FindRow("opaque:id"));
	CHECK(Grid.FindRow("opaque:availability") && Grid.FindRow("opaque:property:0")->ReadOnly);
	auto& Events = F.Control<TPropertyGrid>("EventsGrid");
	CHECK(Events.FindRow("opaque:event:0") && Events.FindRow("opaque:event:0")->ReadOnly);
	CHECK(!Grid.FindRow("property:Geometry") && !Events.FindRow("event:UnknownEvent"));
	CHECK(!Access::CommandAction(S, K::OpenContextMenu).Get()->GetEnabled());
	CHECK(Access::CommandAction(S, K::OpenContextMenu).Get()->GetHint().find(L"unavailable") != std::wstring::npos);
	const auto StatusText = F.Control<TStatusBar>("StatusBar").GetPanel(1).Text;
	CHECK(F.Control<TStatusBar>("StatusBar").GetPanel(2).Text == L"Unavailable");
	CHECK(StatusText.find(L"MissingContainer") != StatusText.npos && StatusText.find(L"unavailable") != StatusText.npos);
	CHECK(PreviewEntry(Access::PreviewMapping(S), Missing).Kind == TPreviewKind::Unavailable);
	const auto Native = Access::Preview(S).GetReference<TCustomControl>(Missing);
	CHECK(Native.Get()->GetMode() == TCreationMode::Design);
	RECT PlaceholderClient{};
	CHECK(GetClientRect(Native.Get()->GetHandle(), &PlaceholderClient));
	CHECK(PlaceholderClient.right > 0 && PlaceholderClient.bottom > 0);
	POINT Point{ PlaceholderClient.right / 2, PlaceholderClient.bottom / 2 };
	SetLastError(0);
	CHECK(MapWindowPoints(Native.Get()->GetHandle(), Access::Canvas(S).GetHandle(), &Point, 1) || !GetLastError());
	CHECK(Access::HitVisual(S, Point) == Missing);
	const auto Paint = Access::Preview(S).GetReference<TCustomControl>(PreviewFixtureId(Original.GetDocument(), "MissingSheet"));
	RECT Client{};
	CHECK(GetClientRect(Paint.Get()->GetHandle(), &Client));
	TImageBitmap Image(Client.right, Client.bottom);
	NativeSendMessage(Paint.Get()->GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
	CHECK(Image.Pixel(0, 0) == GetSysColor(COLOR_3DSHADOW));
	CHECK(Image.Pixel(Client.right - 2, Client.bottom - 2) == GetSysColor(COLOR_BTNFACE));
	const auto History = F.Session().GetUndoCount();
	F.Type("Name", L"RenamedMissing");
	F.Commit();
	Access::Settle(S);
	CHECK(!Native && Node(F.Snapshot().GetDocument(), Missing).Name == "RenamedMissing");
	CHECK(Node(F.Snapshot().GetDocument(), Missing).Opaque == Node(Original.GetDocument(), Missing).Opaque);
	CHECK(F.Session().GetUndoCount() == History + 1);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	F.Click(K::Redo);
	F.Select(Child);
	Access::Settle(S);
	CHECK(!Access::CommandAction(S, K::MoveToParent).Get()->GetEnabled());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Access::ParentPlan(S);
		}));
	F.Type("Caption", L"Known child edit");
	F.Commit();
	Access::Settle(S);
	CHECK(Access::Preview(S).GetReference<TButton>(Child).Get()->GetCaption() == L"Known child edit");
	F.Type("Geometry.x", L"36");
	F.Type("Geometry.width", L"120");
	F.Type("OnClick", L"KnownChildClick");
	F.Commit();
	Access::Settle(S);
	CHECK(std::get<Dcl::TChildGeometry>(Access::Preview(S).GetReference<TButton>(Child).Get()->GetGeometry()).Position.X == 36);
	CHECK(std::get<Dcl::TChildGeometry>(Access::Preview(S).GetReference<TButton>(Child).Get()->GetGeometry()).Width.value() == 120);
	CHECK(Node(F.Snapshot().GetDocument(), Child).Events == std::vector<TFormEvent>{ TFormEvent("OnClick", "KnownChildClick") });
	CHECK(Access::Preview(S).GetReference<TButton>(Child).Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
	F.Select(PreviewFixtureId(Original.GetDocument(), "Button1"));
	Access::Settle(S);
	if (!Grid.FindRow("preview:status") || Grid.FindRow("preview:status")->Value != L"Limited")
		std::printf(
			"7V_PREVIEW_STATUS expected=Limited selected=%s pending=%d has_preview=%d source_matches=%d rows=%zu mapped_kind=%u omitted=%zu status=[%ls]\n",
			Access::Selected(S).c_str(), Grid.HasPendingEdit(), Access::HasPreview(S), Access::PreviewMatchesSource(S), Grid.GetRowCount(),
			static_cast<unsigned>(PreviewEntry(Access::PreviewMapping(S), PreviewFixtureId(Original.GetDocument(), "Button1")).Kind),
			PreviewEntry(Access::PreviewMapping(S), PreviewFixtureId(Original.GetDocument(), "Button1")).OmittedReferences.size(),
			F.Status().c_str());
	CHECK(Grid.FindRow("preview:status") && Grid.FindRow("preview:status")->Value == L"Limited");
	F.Select(PreviewFixtureId(Original.GetDocument(), "Pages"));
	Access::Settle(S);
	if (!Grid.FindRow("preview:status") || Grid.FindRow("preview:status")->Value != L"Blocked")
		std::printf(
			"7V_PREVIEW_STATUS expected=Blocked selected=%s pending=%d has_preview=%d source_matches=%d rows=%zu mapped_kind=%u omitted=%zu status=[%ls]\n",
			Access::Selected(S).c_str(), Grid.HasPendingEdit(), Access::HasPreview(S), Access::PreviewMatchesSource(S), Grid.GetRowCount(),
			static_cast<unsigned>(PreviewEntry(Access::PreviewMapping(S), PreviewFixtureId(Original.GetDocument(), "Pages")).Kind),
			PreviewEntry(Access::PreviewMapping(S), PreviewFixtureId(Original.GetDocument(), "Pages")).OmittedReferences.size(), F.Status().c_str());
	CHECK(Grid.FindRow("preview:status") && Grid.FindRow("preview:status")->Value == L"Blocked");
	F.Select(PreviewFixtureId(Original.GetDocument(), "MissingData"));
	Access::Settle(S);
	CHECK(F.Control<TListView>("ComponentTray").FindItem(PreviewFixtureId(Original.GetDocument(), "MissingData")));
	F.Click(K::Save);
	const auto Saved = ReadFormFile(Path, Access::Catalog(S).GetFormCatalog(), {}, TFormDocumentPolicy::DesignerPreserveUnknown);
	CHECK(Saved == F.Snapshot().GetDocument() && !F.Session().IsContentModified());
	CHECK(Node(Saved, Missing).Class == "MissingContainer" && Node(Saved, Missing).Opaque);
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadFormFile(Path, Access::Catalog(S).GetFormCatalog());
		}));
	const auto Stable = F.Snapshot();
	const auto StableHistory = F.Session().GetUndoCount();
	F.Select(Missing);
	Access::Settle(S);
	F.Click(K::Cut);
	CHECK(F.Snapshot().GetDocument() == Stable.GetDocument() && F.Session().GetUndoCount() == StableHistory);
	CHECK(F.Status().find(L"copied but not cut") != std::wstring::npos);
	CHECK(TTestClipboardScope::Current && TTestClipboardScope::Current->Present);
	const auto FragmentBytes = TTestClipboardScope::Current->Bytes();
	const auto Fragment = ReadFragment(FragmentBytes, Access::Catalog(S).GetFormCatalog(), {}, F.Session().GetDocumentPolicy());
	CHECK(Fragment.Nodes.size() == 2 && Fragment.Nodes[0].Opaque);
	CHECK(FragmentBytes.find(R"("UnknownEvent" : "\u0048andler")") != FragmentBytes.npos);
	auto& Clipboard = *TTestClipboardScope::Current;
	for (const auto Failure : { TTestClipboardScope::TFail::Allocate, TTestClipboardScope::TFail::Open })
	{
		Clipboard.Fail = Failure;
		F.Click(K::Cut);
		CHECK(F.Snapshot().GetDocument() == Stable.GetDocument() && F.Session().GetUndoCount() == StableHistory);
		CHECK(Clipboard.Bytes() == FragmentBytes && Clipboard.Fail == TTestClipboardScope::TFail::None);
	}
	Clipboard.Fail = TTestClipboardScope::TFail::Set;
	F.Click(K::Cut);
	CHECK(F.Snapshot().GetDocument() == Stable.GetDocument() && F.Session().GetUndoCount() == StableHistory);
	CHECK(!Clipboard.Present && Clipboard.Fail == TTestClipboardScope::TFail::None);
	F.Click(K::Copy);
	CHECK(Clipboard.Bytes() == FragmentBytes);
	Clipboard.DuringSet = [&]
	{
		F.Session().Select(std::array<std::string_view, 1>{ Child });
	};
	F.Click(K::Cut);
	Clipboard.DuringSet = {};
	Access::Settle(S);
	CHECK(F.Snapshot().GetDocument() == Stable.GetDocument() && F.Session().GetUndoCount() == StableHistory);
	CHECK(Clipboard.Bytes() == FragmentBytes && F.Status().find(L"copied but not cut") != std::wstring::npos);
	F.Select(Missing);
	F.Click(K::Paste);
	CHECK(F.Snapshot().GetDocument() == Stable.GetDocument());
	CHECK(TTestClipboardScope::Current->Bytes() == FragmentBytes);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto FirstPaste = Access::Selected(S);
	const auto Pasted = F.Snapshot();
	CHECK(FirstPaste != Missing && Pasted.GetDocument().GetData().Nodes.size() == 13);
	CHECK(Node(Pasted.GetDocument(), FirstPaste).Class == "MissingContainer");
	CHECK(Node(Pasted.GetDocument(), FirstPaste).Opaque == Node(Stable.GetDocument(), Missing).Opaque);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto SecondPaste = Access::Selected(S);
	CHECK(SecondPaste != FirstPaste && SecondPaste != Missing && F.Snapshot().GetDocument().GetData().Nodes.size() == 15);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Stable.GetDocument());
	F.Click(K::Redo);
	F.Select(FirstPaste);
	F.Click(K::Cut);
	CHECK(F.Snapshot().GetDocument() == Stable.GetDocument());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Stable.GetDocument());
	F.Select(Child);
	Access::Settle(S);
	const auto BeforeFailure = F.Snapshot();
	const auto BeforeFailureHistory = F.Session().GetUndoCount();
	const auto BoundPath = Access::Path(S);
	Access::FailPreview(S);
	F.Type("Caption", L"Edit survives unavailable preview");
	F.Commit();
	Access::Settle(S);
	CHECK(!Access::HasPreview(S) && F.Session().GetUndoCount() == BeforeFailureHistory + 1);
	CHECK(Node(F.Snapshot().GetDocument(), Missing).Opaque == Node(BeforeFailure.GetDocument(), Missing).Opaque);
	CHECK(Access::Path(S) == BoundPath);
	F.Click(K::RetryPreview);
	CHECK(Access::HasPreview(S));
	CHECK(Access::Preview(S).GetReference<TButton>(Child).Get()->GetCaption() == L"Edit survives unavailable preview");
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == BeforeFailure.GetDocument());
	const auto BeforeBadOpen = F.Snapshot();
	const auto BeforeBadHistory = F.Session().GetUndoCount();
	const auto BeforeBadSelection = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
	const auto BeforeBadPath = Access::Path(S);
	auto InvalidText = std::string(UnknownPreviewText);
	const auto InvalidAt = InvalidText.find("\"properties\":{},\"events\":{},\"components\":[]}]");
	CHECK(InvalidAt != InvalidText.npos);
	if (InvalidAt == InvalidText.npos)
		throw TScenarioFailure{};
	InvalidText.replace(InvalidAt, 15, R"("properties":{"Geometry":{"x":0,"y":0,"width":-1,"height":24}})");
	const auto InvalidPath = Directory / L"unknown-invalid-known.dclForm";
	{
		std::ofstream Out(InvalidPath, std::ios::binary);
		Out << InvalidText;
		Out.close();
		CHECK(Out.good());
	}
	CustomOpen(F, InvalidPath);
	Access::Settle(S);
	CHECK(F.Snapshot().GetDocument() == BeforeBadOpen.GetDocument() && F.Session().GetUndoCount() == BeforeBadHistory);
	CHECK(std::equal(F.Session().GetSelection().begin(), F.Session().GetSelection().end(), BeforeBadSelection.begin(), BeforeBadSelection.end()));
	CHECK(Access::Path(S) == BeforeBadPath && F.Status().find(L"TButton") != std::wstring::npos);
	CHECK(F.Status().find(DclDesigner::Wide(Child)) != std::wstring::npos && F.Status().find(L"Geometry") != std::wstring::npos);
	auto RootText = std::string(UnknownPreviewText);
	const auto RootAt = RootText.find("\"class\":\"TForm\"");
	CHECK(RootAt != RootText.npos);
	RootText.replace(RootAt, 15, "\"class\":\"MissingRoot\"");
	const auto RootPath = Directory / L"unknown-root-shell.dclForm";
	{
		std::ofstream Out(RootPath, std::ios::binary);
		Out << RootText;
		Out.close();
		CHECK(Out.good());
	}
	CustomOpen(F, RootPath);
	Access::Settle(S);
	CHECK(Node(F.Snapshot().GetDocument(), F.Root()).Opaque && Access::HasPreview(S));
	CHECK(!F.Row("Name").ReadOnly && Grid.FindRow("opaque:availability"));
	CHECK(Access::Preview(S).GetRoot().GetMode() == TCreationMode::Design);
	F.Type("Name", L"MissingRootRenamed");
	F.Commit();
	Access::Settle(S);
	F.Click(K::Save);
	const auto RootSaved = ReadFormFile(RootPath, Access::Catalog(S).GetFormCatalog(), {}, F.Session().GetDocumentPolicy());
	CHECK(Node(RootSaved, RootSaved.GetData().Root).Class == "MissingRoot");
	CHECK(Node(RootSaved, RootSaved.GetData().Root).Name == "MissingRootRenamed");
	CHECK(!F.App.GetLastException() && Access::DeferredTotal(S) == DeferredBefore);
	CHECK(!IsWindowVisible(S.GetHandle()) && !GetCapture());
	std::printf(
		"7V_UNKNOWN_SHELL open=1 readonly=1 rename_history=1 real_child_edit=1 hit=root-scoped pixels=exact save=authoritative tray=1 clipboard=exact failure=retained unknown_root=1 hidden=1\n");
}

void UnknownOwnedEditorWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto DeferredBefore = Access::DeferredTotal(S);
	const auto& Catalog = Access::Catalog(S).GetFormCatalog();
	auto Text = WriteForm(ToolbarFixture::Document(true), Catalog);
	const auto ButtonAt = Text.find("\"class\": \"TButton\"");
	CHECK(ButtonAt != Text.npos);
	if (ButtonAt == Text.npos)
		throw TScenarioFailure{};
	Text.replace(ButtonAt, 18, "\"class\": \"MissingButton\"");
	const auto Path = Directory / L"unknown-owned-editors.dclForm";
	{
		std::ofstream Out(Path, std::ios::binary);
		Out << Text;
		Out.close();
		CHECK(Out.good());
	}
	CustomOpen(F, Path);
	Access::Settle(S);
	const auto Before = F.Snapshot();
	const auto Source = ToolbarFixture::Document(true);
	const auto BarId = ReopenedId(Source, Before.GetDocument(), ToolbarFixture::Bar);
	const auto LocalId = ReopenedId(Source, Before.GetDocument(), ToolbarFixture::Local);
	const auto BoundId = ReopenedId(Source, Before.GetDocument(), ToolbarFixture::Bound);
	const auto ButtonId = ReopenedId(Source, Before.GetDocument(), ToolbarFixture::Button);
	const auto MenuId = ReopenedId(Source, Before.GetDocument(), MenuFixture::Menu);
	const auto ItemId = ReopenedId(Source, Before.GetDocument(), MenuFixture::Item);
	const auto SubmenuId = ReopenedId(Source, Before.GetDocument(), MenuFixture::Submenu);
	const auto Opaque = Node(Before.GetDocument(), ButtonId).Opaque;
	F.Select(BarId);
	F.Click(K::ToolbarEditor);
	auto Bar = Access::ToolbarEditor(S, BarId);
	CHECK(Bar && Access::ToolbarReady(*Bar.Get()));
	if (!Bar || !Access::ToolbarReady(*Bar.Get()))
		throw TScenarioFailure{};
	CHECK(Access::ToolbarPreview(*Bar.Get()).GetItemCount() == 3 && !IsWindowVisible(Bar.Get()->GetHandle()));
	F.Select(LocalId);
	F.Type("Caption", L"Known toolbar item");
	F.Commit();
	Access::Settle(S);
	CHECK(Access::ToolbarNode(*Bar.Get(), LocalId).Get()->GetText().find(L"Known toolbar item") != std::wstring_view::npos);
	F.Select(ItemId);
	F.Click(K::MenuEditor);
	const auto Menu = Access::MenuEditor(S, MenuId);
	CHECK(Menu && Access::MenuReady(*Menu.Get()));
	if (!Menu || !Access::MenuReady(*Menu.Get()))
		throw TScenarioFailure{};
	MenuTool(*Menu.Get(), "AddItem");
	Access::Settle(S);
	CHECK(Node(F.Snapshot().GetDocument(), SubmenuId).Components.size() == 3);
	CHECK(Node(F.Snapshot().GetDocument(), ButtonId).Opaque == Opaque);
	F.Click(K::Undo);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	Access::CloseToolbarEditors(S);
	Access::CloseMenuEditors(S);
	TListDesignerSeed List(F);
	bool ListOpened = false;
	ListEdit(F, TListDataEditorKind::Items,
		[&](auto& E)
		{
			ListOpened = true;
			CHECK(Access::ListEditorReady(E));
			ListSelect(E, 0);
			ListField(E, "ItemText", L"Known list item");
			ListButton(E, "ListOK");
		});
	CHECK(ListOpened && ListDocumentItems(F.Snapshot().GetDocument(), List.List).Get(0).Text == "Known list item");
	TTreeDesignerSeed Tree(F);
	bool TreeOpened = false;
	TreeEdit(F,
		[&](auto& E)
		{
			TreeOpened = true;
			CHECK(Access::TreeReady(E));
			TreeEditorSelect(E, Tree.First);
			TreeField(E, "NodeText", L"Known tree item");
			TreeButton(E, "TreeOK");
		});
	CHECK(TreeOpened && std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Tree.First), "Text")) == "Known tree item");
	CHECK(Node(F.Snapshot().GetDocument(), ButtonId).Opaque == Opaque);
	const auto RootAt = Text.find("\"class\": \"TForm\"");
	CHECK(RootAt != Text.npos);
	if (RootAt == Text.npos)
		throw TScenarioFailure{};
	Text.replace(RootAt, 16, "\"class\": \"MissingRoot\"");
	{
		std::ofstream Out(Path, std::ios::binary);
		Out << Text;
		Out.close();
		CHECK(Out.good());
	}
	CustomOpen(F, Path);
	Access::Settle(S);
	F.Select(BarId);
	F.Click(K::ToolbarEditor);
	Bar = Access::ToolbarEditor(S, BarId);
	CHECK(!Bar && !Access::CommandAction(S, K::ToolbarEditor).Get()->GetEnabled());
	CHECK(PreviewEntry(Access::PreviewMapping(S), BarId).Kind == TPreviewKind::Blocked);
	CHECK(PreviewEntry(Access::PreviewMapping(S), BoundId).Reason.find("Action") != std::string::npos);
	CHECK(PreviewEntry(Access::PreviewMapping(S), BoundId).Reason.find("MissingRoot") != std::string::npos);
	auto Unlink = F.Session().BeginEdit("Clear unavailable root action context");
	Unlink.SetProperties(BoundId, std::array{ TFormProperty("Action", TDocumentReference{}) });
	CHECK(F.Session().Commit(std::move(Unlink)));
	Access::Settle(S);
	F.Select(BarId);
	F.Click(K::ToolbarEditor);
	Bar = Access::ToolbarEditor(S, BarId);
	CHECK(Bar && Access::ToolbarReady(*Bar.Get()));
	if (!Bar || !Access::ToolbarReady(*Bar.Get()))
		throw TScenarioFailure{};
	CHECK(Access::ToolbarPreview(*Bar.Get()).GetItemCount() == 3);
	Access::CloseToolbarEditors(S);
	CHECK(!F.App.GetLastException() && Access::DeferredTotal(S) == DeferredBefore);
	std::printf(
		"7V_UNKNOWN_EDITORS toolbar=actual menu=actual list=actual tree=actual shared_history=1 opaque=exact unknown_root=1 dependency_block=truthful hidden=1\n");
}

void UnknownImageDependencyWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto DeferredBefore = Access::DeferredTotal(S);
	TListDesignerSeed List(F, true);
	TTreeDesignerSeed Tree(F);
	auto Bind = F.Session().BeginEdit("Shared image dependency");
	Bind.SetProperties(Tree.Tree, std::array{ TFormProperty("Images", TDocumentReference(List.Small)) });
	CHECK(F.Session().Commit(std::move(Bind)));
	Access::Settle(S);
	const auto Source = F.Snapshot();
	auto Text = WriteForm(Source.GetDocument(), Access::Catalog(S).GetFormCatalog());
	const auto IdAt = Text.find("\"name\": \"" + Node(Source.GetDocument(), List.Small).Name + "\"");
	const auto ClassAt = Text.rfind("\"class\": \"TImageList\"", IdAt);
	CHECK(IdAt != Text.npos && ClassAt != Text.npos);
	if (ClassAt == Text.npos)
		throw TScenarioFailure{};
	Text.replace(ClassAt, 21, "\"class\": \"MissingImages\"");
	const auto Path = Directory / L"unknown-image-dependencies.dclForm";
	{
		std::ofstream Out(Path, std::ios::binary);
		Out << Text;
		Out.close();
		CHECK(Out.good());
	}
	CustomOpen(F, Path);
	Access::Settle(S);
	const auto Before = F.Snapshot();
	const auto SourceImages = ReopenedId(Source.GetDocument(), Before.GetDocument(), List.Small);
	const auto ListId = ReopenedId(Source.GetDocument(), Before.GetDocument(), List.List);
	const auto TreeId = ReopenedId(Source.GetDocument(), Before.GetDocument(), Tree.Tree);
	const auto Opaque = Node(Before.GetDocument(), SourceImages).Opaque;
	F.Select(ListId);
	Access::Settle(S);
	CHECK(F.Row("Items").ReadOnly && !F.Row("Name").ReadOnly);
	CHECK(F.Row("Items").Description.find(L"available image sources") != std::wstring::npos);
	CHECK(!Access::CommandAction(S, K::ListItems).Get()->GetEnabled());
	CHECK(Access::ListOpen(S, TListDataEditorKind::Items).Result == TModalResult::Aborted && !Access::AnyCollectionEditorActive(S));
	CHECK(F.Status().find(L"available image sources") != std::wstring::npos);
	F.Select(TreeId);
	Access::Settle(S);
	CHECK(!Access::CommandAction(S, K::TreeItems).Get()->GetEnabled());
	Access::OpenTreeForTest(S);
	CHECK(!Access::AnyCollectionEditorActive(S));
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Select(ListId);
	CustomChoose(F, "SmallImages", L"");
	CHECK(!F.Row("Items").ReadOnly && Access::CommandAction(S, K::ListItems).Get()->GetEnabled());
	bool Opened = false;
	ListEdit(F, TListDataEditorKind::Items,
		[&](auto& E)
		{
			Opened = true;
			CHECK(Access::ListEditorReady(E));
			ListButton(E, "ListCancel");
		});
	CHECK(Opened && Node(F.Snapshot().GetDocument(), SourceImages).Opaque == Opaque);
	F.Select(TreeId);
	CustomChoose(F, "Images", L"");
	CHECK(Access::CommandAction(S, K::TreeItems).Get()->GetEnabled());
	CHECK(!F.App.GetLastException() && Access::DeferredTotal(S) == DeferredBefore);
	std::printf("7V_UNKNOWN_IMAGES source=unavailable editors=refused reason=explicit known_repair=available opaque=exact hidden=1\n");
}
