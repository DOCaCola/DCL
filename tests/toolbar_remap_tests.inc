#define TOOLBAR_REMAP_CHECK(E)                                                                                                                       \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		::DclTests::Check(Passed, #E, __LINE__);                                                                                                     \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

void ToolbarImageRemapWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto Path = Directory / L"toolbar-remap.dclForm";
	SaveFormFile(Path, ToolbarFixture::Document(true), ToolbarFixture::Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
	F.Select(ToolbarFixture::Images);
	const auto Saved = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	std::function<void(TImageListDialog&, unsigned)> Step;
	Step = [&](TImageListDialog& D, unsigned Phase)
	{
		const auto Next = [&, Phase](TImageListDialog& Current)
		{
			Step(Current, Phase + 1);
		};
		if (Phase == 0)
		{
			TOOLBAR_REMAP_CHECK(!IsWindowVisible(D.GetHandle()) && ImageDialogAccess::Grid(D).GetItems().GetCount() == 3);
			ImageSelect(D, 2, Next);
			return;
		}
		if (Phase == 1)
		{
			ImageSelectionReceipt(D, 2);
			ImageTool(D, 5, Next);
			return;
		}
		if (Phase == 2)
		{
			ImageSelectionReceipt(D, 1);
			ImageTool(D, 5, Next);
			return;
		}
		TOOLBAR_REMAP_CHECK(Phase == 3);
		const auto Candidate = ImageDialogAccess::Draft(D);
		TOOLBAR_REMAP_CHECK(Candidate.OriginalToFinal == std::vector<std::optional<std::size_t>>({ 1, 2, 0 }));
		TOOLBAR_REMAP_CHECK(&F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == History);
		ImageButton(ImageDialogAccess::Ok(D));
		TOOLBAR_REMAP_CHECK(Detail::TFormTestAccess::ModalResult(D) == TModalResult::Accepted);
		TOOLBAR_REMAP_CHECK(F.Session().GetUndoCount() == History + 1);
	};
	ImageEdit(F, "Images",
		[&](TImageListDialog& D)
		{
			Step(D, 0);
		});
	const auto Accepted = F.Snapshot();
	TOOLBAR_REMAP_CHECK(Access::PreviewMatchesSource(S));
	TOOLBAR_REMAP_CHECK(F.Session().GetUndoCount() == History + 1 && F.Session().IsContentModified());
	TOOLBAR_REMAP_CHECK(std::get<std::int64_t>(Value(Node(Accepted.GetDocument(), ToolbarFixture::Local), "ImageIndex")) == 1);
	TOOLBAR_REMAP_CHECK(std::get<std::int64_t>(Value(Node(Accepted.GetDocument(), ToolbarFixture::Bound), "ImageIndex")) == 0);
	TOOLBAR_REMAP_CHECK(std::get<std::int64_t>(Value(Node(Accepted.GetDocument(), ActionFixture::First), "ImageIndex")) == 2);
	TOOLBAR_REMAP_CHECK(
		std::get<TDocumentReference>(Value(Node(Accepted.GetDocument(), ToolbarFixture::Bound), "Action")).Id == ActionFixture::First);
	const auto Item = Access::Preview(S).GetReference<TToolBarButton>(ToolbarFixture::Bound);
	if (Item.Get()->GetLocalImageIndex() != 0 || Item.Get()->GetImageIndex() != 2 || Item.Get()->GetLocalCaption() != L"Dormant tool")
	{
		const auto Caption = Item.Get()->GetLocalCaption();
		std::fprintf(stderr,
			"TOOLBAR_REMAP_PREVIEW local=%d effective=%d caption=%.*ls action=%llu expected_local=0 expected_effective=2 expected_caption=Dormant_tool\n",
			Item.Get()->GetLocalImageIndex(), Item.Get()->GetImageIndex(), static_cast<int>(Caption.size()), Caption.data(),
			static_cast<unsigned long long>(Item.Get()->GetAction().GetIdentity()));
	}
	TOOLBAR_REMAP_CHECK(
		Item.Get()->GetLocalImageIndex() == 0 && Item.Get()->GetImageIndex() == 2 && Item.Get()->GetLocalCaption() == L"Dormant tool");
	F.Click(K::Undo);
	TOOLBAR_REMAP_CHECK(F.Snapshot().GetDocument() == Saved.GetDocument() && !F.Session().IsContentModified());
	F.Click(K::Redo);
	TOOLBAR_REMAP_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	TOOLBAR_REMAP_CHECK(!S.GetDialogActive() && !F.App.GetLastException());
}

#undef TOOLBAR_REMAP_CHECK
