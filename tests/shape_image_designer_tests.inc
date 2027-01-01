#define SHAPE_DESIGN_CHECK(E)                                                                                                                        \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
		{                                                                                                                                            \
			std::fprintf(stderr, "SHAPE_IMAGE_DESIGN_OPERAND line=%d expression=%s\n", __LINE__, #E);                                                \
			throw TScenarioFailure{};                                                                                                                \
		}                                                                                                                                            \
	}                                                                                                                                                \
	while (false)
std::function<void(TPaintStyleDialog&)> ShapeStyleActor;

void ShapeStyleOpened(TPaintStyleDialog& D)
{
	TModalCompletion Complete(D);
	ShapeStyleActor(D);
}

void ShapeStyleEdit(TFixture& F, std::string_view Field, const std::function<void(TPaintStyleDialog&)>& Actor)
{
	using A = Detail::TPaintStyleDialogAccess;
	const auto Visibility = A::Visibility();
	A::Visibility(SW_HIDE);
	ShapeStyleActor = Actor;
	A::Opened(ShapeStyleOpened);

	struct TReset
	{
		int Value;

		~TReset()
		{
			A::Opened(nullptr);
			A::Visibility(Value);
			ShapeStyleActor = {};
		}
	} Reset{ Visibility };

	auto& Grid = F.Grid(Field);
	SHAPE_DESIGN_CHECK(Grid.SelectRow(F.RowKey(Field)) && Grid.BeginEdit());
	Access::Settle(*F.Shell);
}

void ShapeImageDesigner()
{
	using A = Detail::TPaintStyleDialogAccess;
	TFixture F;
	auto& S = *F.Shell;
	const auto Place = [&](std::string_view Class, int X, int Y)
	{
		F.Select(F.Root());
		DesignerToolboxInput(S, Class);
		F.Pointer(F.Root(), X, Y);
		Access::Settle(S);
		const auto Id = Access::Selected(S);
		SHAPE_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Class);
		return Id;
	};
	const auto Shape = Place("TShape", 20, 20), OtherShape = Place("TShape", 110, 20);
	const auto Picture = Place("TImage", 20, 110), OtherPicture = Place("TImage", 140, 110);
	F.Select(Shape);
	SHAPE_DESIGN_CHECK(F.Row("Pen.width").Editor == TPropertyEditorKind::Text && F.Row("Brush.color").Editor == TPropertyEditorKind::Dialog);
	SHAPE_DESIGN_CHECK(F.Row("Pen").Editor == TPropertyEditorKind::Dialog && F.Row("Brush").Editor == TPropertyEditorKind::Dialog);
	F.Type("Pen.width", L"2");
	F.Commit();
	Access::Settle(S);
	SHAPE_DESIGN_CHECK(std::get<TPenValue>(Value(Node(F.Snapshot().GetDocument(), Shape), "Pen")).Width == 2);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	TColorModalActorScope ColorGuard;
	using Color = Detail::TColorEditorDialogAccess;
	const auto ColorVisibility = Color::Visibility();
	Color::Visibility(SW_HIDE);

	struct TColorReset
	{
		int Value;

		~TColorReset()
		{
			Color::Opened(nullptr);
			Color::Visibility(Value);
		}
	} ColorReset{ ColorVisibility };

	ShapeStyleEdit(F, "Pen",
		[&](TPaintStyleDialog& D)
		{
			SHAPE_DESIGN_CHECK(!IsWindowVisible(D.GetHandle()) && D.GetWindowOwnerReference().Get() &&
				!IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
			A::Width(D).SetText(L"-1");
			A::Refresh(D);
			SHAPE_DESIGN_CHECK(!A::Ok(D).GetEnabled() && F.Snapshot().GetDocument() == Before.GetDocument());
			Color::Opened(+[](TColorEditorDialog& C)
				{
					TModalCompletion Complete(C);
					Color::Mode(C).SetItemIndex(1);
					Color::Role(C).SetSelectedIndex(static_cast<unsigned>(TSystemColor::Highlight));
					Color::Refresh(C);
					NativeSendMessage(Color::Ok(C).GetHandle(), BM_CLICK, 0, 0);
				});
			NativeSendMessage(A::Color(D).GetHandle(), BM_CLICK, 0, 0);
			SHAPE_DESIGN_CHECK(std::get<TPenValue>(A::Draft(D)).Color == TColorValue{ TSystemColor::Highlight });
			SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
			A::Width(D).SetText(L"3");
			A::Style(D).SetSelectedIndex(static_cast<unsigned>(TPenStyle::Dot));
			A::Refresh(D);
			NativeSendMessage(A::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	const std::array<std::string_view, 2> Shapes{ Shape, OtherShape };
	F.Session().Select(Shapes);
	Access::Settle(S);
	ShapeStyleEdit(F, "Pen",
		[&](TPaintStyleDialog& D)
		{
			A::Width(D).SetText(L"3");
			A::Style(D).SetSelectedIndex(static_cast<unsigned>(TPenStyle::Dot));
			A::Mode(D).SetSelectedIndex(static_cast<unsigned>(TPenMode::ExclusiveOr));
			A::Refresh(D);
			NativeSendMessage(A::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	const auto Accepted = F.Snapshot();
	SHAPE_DESIGN_CHECK(F.Session().GetUndoCount() == History + 1);
	SHAPE_DESIGN_CHECK(Value(Node(Accepted.GetDocument(), Shape), "Pen") == Value(Node(Accepted.GetDocument(), OtherShape), "Pen"));
	SHAPE_DESIGN_CHECK(std::get<TPenValue>(Value(Node(Accepted.GetDocument(), Shape), "Pen")).Width == 3);
	F.Click(K::Undo);
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Session().Select(Shapes);
	Access::Settle(S);
	ShapeStyleEdit(F, "Brush",
		[](TPaintStyleDialog& D)
		{
			A::Style(D).SetSelectedIndex(static_cast<unsigned>(TBrushStyle::Cross));
			A::Refresh(D);
			NativeSendMessage(A::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	SHAPE_DESIGN_CHECK(Value(Node(F.Snapshot().GetDocument(), Shape), "Brush") == Value(Node(F.Snapshot().GetDocument(), OtherShape), "Brush"));
	F.Select(Picture);
	SHAPE_DESIGN_CHECK(F.Row("Picture").Editor == TPropertyEditorKind::Dialog);
	const auto Path = Directory / L"shape-picture.png";
	{
		std::ofstream File(Path, std::ios::binary);
		const auto& B = PngFixtures::Rgba;
		File.write(reinterpret_cast<const char*>(B.data()), B.size());
		SHAPE_DESIGN_CHECK(File.good());
	}
	const auto PictureBefore = F.Snapshot();
	const auto PictureHistory = F.Session().GetUndoCount();
	ImageEdit(F, "Picture",
		[&](TImageListDialog& D)
		{
			ImageDialogAccess::Import(D, Path, false);
			SHAPE_DESIGN_CHECK(ImageDialogAccess::Draft(D).Images.GetCount() == 1);
			const auto Good = ImageDialogAccess::Draft(D);
			auto Bad = Good;
			Bad.Images = TImageCollection(std::array{ Good.Images.GetAsset(0), Good.Images.GetAsset(0) });
			ImageDialogAccess::Submit(D, Bad);
			SHAPE_DESIGN_CHECK(D.GetDialogActive() && F.Snapshot().GetDocument() == PictureBefore.GetDocument());
			ImageButton(ImageDialogAccess::Cancel(D));
		});
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == PictureBefore.GetDocument() && F.Session().GetUndoCount() == PictureHistory);
	const std::array<std::string_view, 2> Pictures{ Picture, OtherPicture };
	F.Session().Select(Pictures);
	Access::Settle(S);
	ImageEdit(F, "Picture",
		[&](TImageListDialog& D)
		{
			ImageDialogAccess::Import(D, Path, false);
			const auto Good = ImageDialogAccess::Draft(D);
			ImageDialogAccess::Import(D, Path, false);
			SHAPE_DESIGN_CHECK(ImageDialogAccess::Draft(D).Images == Good.Images);
			ImageButton(ImageDialogAccess::Ok(D));
		});
	const auto PictureAccepted = F.Snapshot();
	SHAPE_DESIGN_CHECK(F.Session().GetUndoCount() == PictureHistory + 1);
	SHAPE_DESIGN_CHECK(
		Value(Node(PictureAccepted.GetDocument(), Picture), "Picture") == Value(Node(PictureAccepted.GetDocument(), OtherPicture), "Picture"));
	F.Click(K::Undo);
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == PictureBefore.GetDocument());
	F.Click(K::Redo);
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == PictureAccepted.GetDocument());
	F.Select(Picture);
	F.Type("OnClick", L"PictureClicked");
	F.Commit();
	Access::Settle(S);
	SHAPE_DESIGN_CHECK(Access::Preview(S).GetReference<TImage>(Picture).Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(S);
	SHAPE_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Copy).Class == "TImage" &&
		Value(Node(F.Snapshot().GetDocument(), Copy), "Picture") == Value(Node(F.Snapshot().GetDocument(), Picture), "Picture"));
	const auto Final = F.Snapshot();
	const auto Saved = Directory / L"shape-image-designer.dclForm";
	F.Path(Saved);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Saved);
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == Final.GetDocument());
	F.Select(Shape);
	const auto StaleBefore = F.Snapshot();
	const auto StaleHistory = F.Session().GetUndoCount();
	auto& StaleGrid = F.Grid("Pen");
	ShapeStyleEdit(F, "Pen",
		[&](TPaintStyleDialog& D)
		{
			F.Session().Select(std::array<std::string_view, 1>{ Picture });
			Access::Settle(S);
			SHAPE_DESIGN_CHECK(Detail::TFormTestAccess::ModalResult(D) == TModalResult::Aborted);
		});
	SHAPE_DESIGN_CHECK(!S.GetDialogActive() && IsWindowEnabled(S.GetHandle()) && !StaleGrid.HasPendingEdit() &&
		F.Snapshot().GetDocument() == StaleBefore.GetDocument() && F.Session().GetUndoCount() == StaleHistory);
	Open(F, std::filesystem::path(DCL_BINARY_ROOT) / "generated" / "LargePicture.dclForm");
	const auto Large = F.Snapshot();
	const auto PhotoId = Large.GetDocument().GetData().Nodes.back().Id;
	F.Select(PhotoId);
	ImageEdit(F, "Picture",
		[&](TImageListDialog& D)
		{
			SHAPE_DESIGN_CHECK(ImageDialogAccess::Draft(D).Images.GetAsset(0).GetVariant(0).GetWidth() == 2048);
			ImageButton(ImageDialogAccess::Ok(D));
		});
	const auto SavedPhoto = Directory / L"large-picture-designer.dclForm";
	F.Path(SavedPhoto);
	F.Click(K::SaveAs);
	SHAPE_DESIGN_CHECK(std::filesystem::file_size(SavedPhoto) > TFormLimits{}.InputBytes);
	F.Click(K::New);
	Open(F, SavedPhoto);
	SHAPE_DESIGN_CHECK(F.Snapshot().GetDocument() == Large.GetDocument());
	CustomClean(F);
	std::puts(
		"SHAPE_IMAGE_DESIGNER toolbox=2 modal_windows=real invalid_width=refused cancel=exact multi_pen_brush_picture=atomic undo_redo=exact asset_limit=1 copy=lossless save_reopen=exact stale=aborted design_bindings=empty");
}

#undef SHAPE_DESIGN_CHECK
