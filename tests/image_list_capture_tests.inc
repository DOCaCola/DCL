int ImageCapture(const Fs::path& Output)
{
	const auto Folder = Fs::absolute(Output);
	Fs::create_directories(Folder);
	TFixture F(true);
	auto& S = *F.Shell;
	auto Seed = F.Session().BeginEdit("Image capture fixture");
	const auto Images =
		Seed.Insert("TImageList", F.Root(), {}, "ApplicationImages", false, std::array{ TFormProperty{ "Images", ImageFixture::Collection() } });
	const auto List =
		Seed.Insert("TActionList", F.Root(), {}, "ApplicationActions", false, std::array{ TFormProperty{ "Images", TDocumentReference(Images) } });
	const auto Action = Seed.Insert("TAction", List, {}, "ApplyAction", false, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ 2 } } });
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
	const auto Snapshot = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	Detail::TImageListDialogAccess::Visibility(SW_SHOWNOACTIVATE);

	struct TCaptureVisibility
	{
		~TCaptureVisibility()
		{
			Detail::TImageListDialogAccess::Visibility(SW_HIDE);
		}
	} Visibility;

	for (unsigned Phase = 0; Phase < 2; ++Phase)
	{
		F.Select(Phase ? Action : Images);
		const auto Selection = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
		ImageEdit(F, Phase ? "ImageIndex" : "Images",
			[&](TImageListDialog& D)
			{
				TModalCompletion Complete(D);
				CHECK(IsWindowVisible(D.GetHandle()));
				CHECK(!IsWindowEnabled(S.GetHandle()));
				CHECK(GetWindow(D.GetHandle(), GW_OWNER) == S.GetHandle());
				CHECK(!S.GetNativePopupActive());
				CHECK(ImageDialogAccess::Grid(D).GetItems().GetCount() == 3);
				CHECK(ImageDialogAccess::Toolbar(D).GetItemCount() == 7);
				ImageLayout(D, Phase == 0);
				if (Phase)
					CHECK(ImageDialogAccess::Grid(D).GetSelectedKey() == ImageDialogAccess::Grid(D).GetItems().Get(2).Key);
				ApplyDesktop(D.GetHandle(), TDesktopPolicy::Visible);
				CaptureWindowScene(S, D.GetHandle(), Folder / (Phase ? L"image-index-chooser.bmp" : L"image-list-editor.bmp"));
				ImageButton(ImageDialogAccess::Cancel(D));
			});
		CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument());
		CHECK(F.Session().GetUndoCount() == History);
		CHECK(!F.Session().IsContentModified());
		CHECK(std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end()) == Selection);
		CHECK(IsWindowEnabled(S.GetHandle()));
		CHECK(!S.GetDialogActive());
	}
	CHECK(F.Questions == 0);
	CHECK(!F.App.GetLastException());

	return Failures ? 1 : 0;
}
