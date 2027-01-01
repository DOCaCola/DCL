#define PAINT_DESIGN_CHECK(E)                                                                                                                        \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
		{                                                                                                                                            \
			std::fprintf(stderr, "PAINTED_DESIGN_OPERAND line=%d expression=%s\n", __LINE__, #E);                                                    \
			throw TScenarioFailure{};                                                                                                                \
		}                                                                                                                                            \
	}                                                                                                                                                \
	while (false)

void PaintedDesigner()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto Place = [&](std::string_view Class, int X, int Y)
	{
		F.Select(F.Root());
		DesignerToolboxInput(S, Class);
		F.Pointer(F.Root(), X, Y);
		Access::Settle(S);
		const auto Id = Access::Selected(S);
		PAINT_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Class);
		return Id;
	};
	const auto Paint = Place("TPaintBox", 25, 35), Bevel = Place("TBevel", 160, 35);
	F.Select(Paint);
	PAINT_DESIGN_CHECK(!F.Row("OnPaint").ReadOnly && !F.Row("OnPaint").Description.empty());
	PAINT_DESIGN_CHECK(F.Row("OnPaint").Value.empty() && !F.Row("Geometry.width").ReadOnly);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Type("Caption", L"Authored windowless canvas");
	F.Commit();
	Access::Settle(S);
	F.Type("OnPaint", L"DrawCanvas");
	F.Commit();
	Access::Settle(S);
	const auto Accepted = F.Snapshot();
	PAINT_DESIGN_CHECK(F.Session().GetUndoCount() == History + 2);
	PAINT_DESIGN_CHECK(Access::Preview(S).GetReference<TPaintBox>(Paint).Get()->GetOnPaint().GetBindingKind() == TEventBindingKind::Empty);
	F.Click(K::Undo);
	F.Click(K::Undo);
	PAINT_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	F.Click(K::Redo);
	PAINT_DESIGN_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Select(Bevel);
	CustomChoose(F, "Shape", L"1");
	CustomChoose(F, "Style", L"1");
	PAINT_DESIGN_CHECK(Access::Preview(S).GetReference<TBevel>(Bevel).Get()->GetShape() == TBevelShape::Frame);
	F.Select(Paint);
	const auto PaintScene = Access::PreparedScene(S);
	PAINT_DESIGN_CHECK(PaintScene.Eligible && PaintScene.Selected.GetIdentity() == Access::Preview(S).GetReference(Paint).GetIdentity());
	PAINT_DESIGN_CHECK(!PaintScene.Marks.empty() && !PaintScene.Cells.empty());
	F.Select(F.Root());
	F.Pointer(Paint, 5, 5);
	Access::Settle(S);
	PAINT_DESIGN_CHECK(Access::Selected(S) == Paint);
	NativeSendMessage(Access::Canvas(S).GetHandle(), WM_LBUTTONUP, 0, 0);
	Access::Settle(S);
	const auto GeometryBefore = F.Snapshot();
	const auto GeometryHistory = F.Session().GetUndoCount();
	const auto Original = std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Node(GeometryBefore.GetDocument(), Paint), "Geometry")));
	Access::GridSettings(S, { false, false, 8 });
	const auto OldFocus = GetFocus();
	SetFocus(Access::Canvas(S).GetHandle());
	PAINT_DESIGN_CHECK(GetFocus() == Access::Canvas(S).GetHandle());
	TDesignInput Key;
	Key.Kind = TDesignInputKind::KeyDown;
	Key.Key = VK_RIGHT;
	Key.Control = true;
	Key.Generation = Access::Canvas(S).GetViewGeneration();
	Access::Typed(S, Key);
	Access::Settle(S);
	const auto Moved = std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Paint), "Geometry")));
	PAINT_DESIGN_CHECK(Moved.Position.X == Original.Position.X + 1 && Moved.Position.Y == Original.Position.Y);
	Key.Control = false;
	Key.Shift = true;
	Key.Generation = Access::Canvas(S).GetViewGeneration();
	Access::Typed(S, Key);
	Access::Settle(S);
	const auto Resized = std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Paint), "Geometry")));
	PAINT_DESIGN_CHECK(Resized.Width.value() == Original.Width.value() + 1 && Resized.Height == Original.Height);
	PAINT_DESIGN_CHECK(F.Session().GetUndoCount() == GeometryHistory + 2);
	F.Click(K::Undo);
	F.Click(K::Undo);
	PAINT_DESIGN_CHECK(F.Snapshot().GetDocument() == GeometryBefore.GetDocument());
	SetFocus(OldFocus);
	F.Select(Paint);
	const auto CopiedBefore = F.Snapshot();
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(S);
	PAINT_DESIGN_CHECK(Copy != Paint && Node(F.Snapshot().GetDocument(), Copy).Class == "TPaintBox");
	PAINT_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Copy).Events == Node(CopiedBefore.GetDocument(), Paint).Events);
	F.Click(K::Undo);
	PAINT_DESIGN_CHECK(F.Snapshot().GetDocument() == CopiedBefore.GetDocument());
	auto Seed = F.Session().BeginEdit("Painted mixed layer and parent fixture");
	const auto Panel = Seed.Insert("TPanel", F.Root(), F.Root(), "NewParent", false,
		std::array{ TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 250, 140 }, 180, 120 } } } });
	const auto Button =
		Seed.Insert("TButton", F.Root(), F.Root(), "NativeLayer", false, std::array{ TFormProperty{ "Geometry", TControlGeometry{ Original } } });
	Seed.SetProperties(Bevel, std::array{ TFormProperty{ "Geometry", TControlGeometry{ Original } } });
	PAINT_DESIGN_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	F.Select(F.Root());
	F.Pointer(Paint, 5, 5);
	Access::Settle(S);
	PAINT_DESIGN_CHECK(Access::Selected(S) == Button);
	NativeSendMessage(Access::Canvas(S).GetHandle(), WM_LBUTTONUP, 0, 0);
	Access::Settle(S);
	F.Select(Button);
	F.Type("Geometry.x", L"180");
	F.Commit();
	Access::Settle(S);
	F.Select(F.Root());
	F.Pointer(Paint, 5, 5);
	Access::Settle(S);
	PAINT_DESIGN_CHECK(Access::Selected(S) == Bevel);
	NativeSendMessage(Access::Canvas(S).GetHandle(), WM_LBUTTONUP, 0, 0);
	Access::Settle(S);
	F.Select(Paint);
	const auto LayerBefore = F.Snapshot();
	F.Click(K::BringFront);
	const auto LayerAccepted = F.Snapshot();
	PAINT_DESIGN_CHECK(LayerAccepted.GetDocument() != LayerBefore.GetDocument());
	F.Select(F.Root());
	F.Pointer(Paint, 5, 5);
	Access::Settle(S);
	PAINT_DESIGN_CHECK(Access::Selected(S) == Paint);
	NativeSendMessage(Access::Canvas(S).GetHandle(), WM_LBUTTONUP, 0, 0);
	Access::Settle(S);
	F.Click(K::Undo);
	PAINT_DESIGN_CHECK(F.Snapshot().GetDocument() == LayerBefore.GetDocument());
	F.Click(K::Redo);
	F.Select(Paint);
	const auto ParentBefore = F.Snapshot();
	const auto Plan = Access::ParentPlan(S);
	auto Candidate = Access::ParentCandidate(S, *Plan, Panel);
	PAINT_DESIGN_CHECK(F.Session().Commit(std::move(Candidate)));
	Access::Settle(S);
	PAINT_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Paint).Parent.Id == Panel &&
		Node(F.Snapshot().GetDocument(), Paint).Events == Node(ParentBefore.GetDocument(), Paint).Events);
	F.Click(K::Undo);
	PAINT_DESIGN_CHECK(F.Snapshot().GetDocument() == ParentBefore.GetDocument());
	F.Click(K::Redo);
	F.Select(Paint);
	const auto Final = F.Snapshot();
	const auto Path = Directory / L"painted-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	PAINT_DESIGN_CHECK(SameFile(ReadFormFile(Path, Access::Catalog(S).GetFormCatalog()), Final.GetDocument(), Access::Catalog(S).GetFormCatalog()));
	F.Click(K::Delete);
	PAINT_DESIGN_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Access::Preview(S).GetReference(Paint);
		}));
	F.Click(K::Undo);
	PAINT_DESIGN_CHECK(F.Snapshot().GetDocument() == Final.GetDocument());
	F.Click(K::New);
	Open(F, Path);
	PAINT_DESIGN_CHECK(SameFile(F.Snapshot().GetDocument(), Final.GetDocument(), Access::Catalog(S).GetFormCatalog()));
	CustomClean(F);
	std::puts(
		"PAINTED_DESIGNER toolbox=2 inspector=real paint_binding=design_empty handles=present move_resize=history clipboard=preserved native_layer=above_graphics graphic_order=editable reparent=exact save_reopen=exact");
}

struct TPaintedPackageDesignerTag
{
	static const TComponentPackages& Profile()
	{
		static const auto P = LoadComponentPackages(std::array{ ::PackageFixturePaths::dcl_pkg_painted });
		return P;
	}

	static TDesignerHostOptions HostOptions()
	{
		TDesignerHostOptions O;
		O.Components = Profile().GetComponents();
		O.AdditionalPresentation = Profile().GetPresentation();
		return O;
	}
};

void PaintedPackageDesigner()
{
	TDesignerFixture<TPaintedPackageDesignerTag> F;
	auto& S = *F.Shell;
	const auto& Profile = TPaintedPackageDesignerTag::Profile();
	const auto& Entry = Access::Catalog(S).Find("TPackagePaintedControl");
	PAINT_DESIGN_CHECK(Entry.IsPlaceable() && Entry.Type->GetVisualCapabilities().Windowless);
	PAINT_DESIGN_CHECK(Entry.Type->GetBase() == &TPaintBox::StaticClass() && Entry.ResourceModule == Profile.GetPackages()[0].Module);
	PAINT_DESIGN_CHECK(FindResourceW(Entry.ResourceModule, MAKEINTRESOURCEW(Entry.IconResource), RT_GROUP_ICON));
	F.Select(F.Root());
	DesignerToolboxInput(S, "TPackagePaintedControl");
	F.Pointer(F.Root(), 23, 31);
	Access::Settle(S);
	const auto Paint = Access::Selected(S);
	PAINT_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Paint).Class == "TPackagePaintedControl" &&
		!dynamic_cast<TWinControl*>(Access::Preview(S).GetReference(Paint).Get()));
	F.Type("OnPaint", L"PackageCanvasPaint");
	F.Commit();
	Access::Settle(S);
	F.Type("Caption", L"Retained package drawing");
	F.Commit();
	Access::Settle(S);
	F.Select(F.Root());
	DesignerToolboxInput(S, "TButton");
	F.Pointer(F.Root(), 180, 140);
	Access::Settle(S);
	const auto Peer = Access::Selected(S);
	auto ShapeImageSeed = F.Session().BeginEdit("Stock Shape and Picture alongside package class");
	const auto Shape = ShapeImageSeed.Insert("TShape", F.Root(), F.Root(), "StockShape", false,
		std::array{ TFormProperty{ "Pen", TPenValue{ TRgbColor{ 21, 43, 65 }, 2, TPenStyle::Dot, TPenMode::Copy } },
			TFormProperty{ "Brush", TBrushValue{ TSystemColor::Highlight, TBrushStyle::Cross } } });
	const auto Picture = ShapeImageSeed.Insert("TImage", F.Root(), F.Root(), "StockPicture", false,
		std::array{ TFormProperty{ "Picture", DclShapeImageTests::Pixels() }, TFormProperty{ "Stretch", true } });
	PAINT_DESIGN_CHECK(F.Session().Commit(std::move(ShapeImageSeed)));
	Access::Settle(S);
	const auto Before = F.Snapshot();
	const auto Path = Directory / L"painted-package-known.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	PAINT_DESIGN_CHECK(SameFile(ReadFormFile(Path, Access::Catalog(S).GetFormCatalog()), Before.GetDocument(), Access::Catalog(S).GetFormCatalog()));
	const auto UnknownPath = Directory / L"painted-package-unknown.dclForm";
	{
		TFixture Stock;
		CustomOpen(Stock, Path);
		const auto Missing = Stock.Snapshot();
		PAINT_DESIGN_CHECK(Node(Missing.GetDocument(), Paint).Opaque.has_value());
		const auto Payload = Node(Missing.GetDocument(), Paint).Opaque;
		Stock.Select(Peer);
		Stock.Type("Caption", L"Edited alongside placeholder");
		Stock.Commit();
		Access::Settle(*Stock.Shell);
		PAINT_DESIGN_CHECK(Node(Stock.Snapshot().GetDocument(), Paint).Opaque == Payload);
		Stock.Select(Shape);
		CustomChoose(Stock, "Shape", L"5");
		Stock.Select(Picture);
		CustomChoose(Stock, "Center", L"true");
		PAINT_DESIGN_CHECK(Node(Stock.Snapshot().GetDocument(), Paint).Opaque == Payload);
		PAINT_DESIGN_CHECK(Value(Node(Stock.Snapshot().GetDocument(), Shape), "Pen") == Value(Node(Before.GetDocument(), Shape), "Pen") &&
			Value(Node(Stock.Snapshot().GetDocument(), Picture), "Picture") == Value(Node(Before.GetDocument(), Picture), "Picture"));
		Stock.Path(UnknownPath);
		Stock.Click(K::SaveAs);
		CustomClean(Stock);
	}
	CustomOpen(F, UnknownPath);
	const auto Restored = F.Snapshot();
	PAINT_DESIGN_CHECK(
		!Node(Restored.GetDocument(), Paint).Opaque && Node(Restored.GetDocument(), Paint).Events == Node(Before.GetDocument(), Paint).Events);
	PAINT_DESIGN_CHECK(std::get<std::string>(Value(Node(Restored.GetDocument(), Peer), "Caption")) == "Edited alongside placeholder");
	PAINT_DESIGN_CHECK(Access::Preview(S).GetReference<TPaintBox>(Paint).Get()->GetOnPaint().GetBindingKind() == TEventBindingKind::Empty);
	PAINT_DESIGN_CHECK(Access::Preview(S).GetReference<TShape>(Shape).Get()->GetShape() == TShapeKind::Circle &&
		Access::Preview(S).GetReference<TImage>(Picture).Get()->GetCenter());
	CustomClean(F);
	std::puts(
		"PAINTED_PACKAGE_DESIGNER shape_picture_peer_edit=lossless package_toolbox=1 per_module_icon=1 actual_windowless=1 unknown_placeholder=retained peer_edit=1 package_restore=exact design_event=empty");
}

#undef PAINT_DESIGN_CHECK
