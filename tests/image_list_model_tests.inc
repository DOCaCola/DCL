#define IMAGE_MODEL_CHECK(E)                                                                                                                         \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool ModelCheckPassed = static_cast<bool>(E);                                                                                          \
		::DclTests::Check(ModelCheckPassed, #E, __LINE__);                                                                                           \
		if (!ModelCheckPassed)                                                                                                                       \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

void ImageModel()
{
	const auto Catalog = ImageFixture::Catalog();
	TEditingSessionOptions Options;
	Options.InitiallySaved = true;
	TEditingSession Session(ImageFixture::Document(), Catalog, Options);
	const std::array<std::string_view, 2> Both{ ImageFixture::Images, ImageFixture::Actions };
	Session.Select(Both);
	const auto Saved = Session.GetSnapshot();
	const auto Selection = std::vector<std::string>(Session.GetSelection().begin(), Session.GetSelection().end());
	const auto NodeOf = [](const TFormDocument& D, std::string_view Id) -> const TFormNode&
	{
		for (const auto& N : D.GetData().Nodes)
			if (N.Id == Id)
				return N;
		throw std::logic_error("Missing image model node.");
	};
	const auto ValueOf = [](const TFormNode& N, std::string_view Key) -> const TFormValue&
	{
		for (const auto& V : N.Properties)
			if (V.Name == Key)
				return V.Value;
		throw std::logic_error("Missing image model value.");
	};
	const auto Unchanged = [&]
	{
		IMAGE_MODEL_CHECK(&Session.GetSnapshot().GetDocument() == &Saved.GetDocument() && !Session.IsContentModified() && !Session.GetUndoCount() &&
			!Session.GetRedoCount() && std::vector<std::string>(Session.GetSelection().begin(), Session.GetSelection().end()) == Selection);
	};
	const auto Refuse = [&](auto&& Work)
	{
		bool Refused = false;
		try
		{
			Work();
		}
		catch (const TFormError& Error)
		{
			Refused = true;
			std::fprintf(stderr, "IMAGE_MODEL_REFUSAL expected=TFormError code=%d path=%s", static_cast<int>(Error.GetDiagnostic().Code),
				Error.GetDiagnostic().Path.c_str());
			std::fputc(10, stderr);
		}
		catch (const std::exception& Error)
		{
			std::fprintf(stderr, "IMAGE_MODEL_UNEXPECTED_EXCEPTION expected=TFormError actual=%s message=%s", typeid(Error).name(), Error.what());
			std::fputc(10, stderr);
		}
		IMAGE_MODEL_CHECK(Refused);
		Unchanged();
	};
	auto Profile = Session.BeginEdit("Image profile refusal");
	bool ProfileRefused = false;
	try
	{
		Profile.SetProperties(
			ImageFixture::Images, std::array{ TFormProperty{ "Images", TImageCollection{} }, TFormProperty{ "SourceWidth", std::int64_t{ 17 } } });
	}
	catch (const TImageError& Error)
	{
		ProfileRefused = Error.GetCode() == TImageErrorCode::SizeMismatch;
		std::fprintf(stderr, "IMAGE_MODEL_REFUSAL expected=SizeMismatch actual=%s message=%s", typeid(Error).name(), Error.what());
		std::fputc(10, stderr);
	}
	catch (const std::exception& Error)
	{
		std::fprintf(stderr, "IMAGE_MODEL_UNEXPECTED_EXCEPTION expected=SizeMismatch actual=%s message=%s", typeid(Error).name(), Error.what());
		std::fputc(10, stderr);
	}
	IMAGE_MODEL_CHECK(ProfileRefused && !Profile.IsUsable());
	Unchanged();
	Refuse(
		[&]
		{
			auto E = Session.BeginEdit("Dangling image deletion");
			E.Delete(std::array<std::string_view, 1>{ ImageFixture::Images });
			Session.Commit(std::move(E));
		});
	Refuse(
		[&]
		{
			auto E = Session.BeginEdit("Bound index refusal");
			E.SetProperties(ImageFixture::First, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ 3 } } });
			Session.Commit(std::move(E));
		});
	Session.Select(std::array<std::string_view, 1>{ ImageFixture::Actions });
	IMAGE_MODEL_CHECK(CopyComponents(Session).ExternalReferences.size() == 1);
	IMAGE_MODEL_CHECK(&Session.GetSnapshot().GetDocument() == &Saved.GetDocument() && !Session.GetUndoCount());
	Session.Select(Both);
	const auto Copy = CopyComponents(Session);
	IMAGE_MODEL_CHECK(Copy.Nodes.size() == 4 && Copy.OwnershipRoots.size() == 2 && ReadFragment(WriteFragment(Copy, Catalog), Catalog) == Copy);
	IMAGE_MODEL_CHECK(PasteComponents(Session, Copy, ImageFixture::Root, 0, 0, ImageFixture::Root));
	const auto Pasted = Session.GetSnapshot();
	std::string Images, List;
	for (const auto& Id : Session.GetSelection())
	{
		const auto& N = NodeOf(Pasted.GetDocument(), Id);
		if (N.Class == "TImageList")
			Images = Id;
		else if (N.Class == "TActionList")
			List = Id;
	}
	IMAGE_MODEL_CHECK(!Images.empty() && !List.empty() && Images != ImageFixture::Images && List != ImageFixture::Actions);
	IMAGE_MODEL_CHECK(std::get<TImageCollection>(ValueOf(NodeOf(Pasted.GetDocument(), Images), "Images")) == ImageFixture::Collection());
	const auto& NewList = NodeOf(Pasted.GetDocument(), List);
	IMAGE_MODEL_CHECK(std::get<TDocumentReference>(ValueOf(NewList, "Images")).Id == Images && NewList.Components.size() == 2 &&
		std::get<std::int64_t>(ValueOf(NodeOf(Pasted.GetDocument(), NewList.Components[0]), "ImageIndex")) == 2);
	IMAGE_MODEL_CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Saved.GetDocument() && !Session.IsContentModified());
	IMAGE_MODEL_CHECK(Session.Redo() && Session.GetSnapshot().GetDocument() == Pasted.GetDocument() && Session.Undo());
	Session.Select(std::array<std::string_view, 1>{ ImageFixture::Images });
	const auto ImageOnly = CopyComponents(Session);
	IMAGE_MODEL_CHECK(
		ImageOnly.Nodes.size() == 1 && std::get<TImageCollection>(ValueOf(ImageOnly.Nodes.front(), "Images")) == ImageFixture::Collection());
	IMAGE_MODEL_CHECK(PasteComponents(Session, ImageOnly, ImageFixture::Root, 0, 0, ImageFixture::Root));
	const auto ImageClone = Session.GetSelection().front();
	IMAGE_MODEL_CHECK(ImageClone != ImageFixture::Images &&
		std::get<TImageCollection>(ValueOf(NodeOf(Session.GetSnapshot().GetDocument(), ImageClone), "Images")) == ImageFixture::Collection());
	IMAGE_MODEL_CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Saved.GetDocument());
	auto Empty = Session.BeginEdit("Explicit empty profile transition");
	Empty.SetProperties(ImageFixture::Images,
		std::array{ TFormProperty{ "Images", TImageCollection{} }, TFormProperty{ "SourceWidth", std::int64_t{ 17 } },
			TFormProperty{ "SourceHeight", std::int64_t{ 19 } }, TFormProperty{ "DisplayWidth", std::int64_t{ 17 } },
			TFormProperty{ "DisplayHeight", std::int64_t{ 19 } }, TFormProperty{ "ColorDepth", std::int64_t{ 24 } } });
	for (const auto Id : { ImageFixture::First, ImageFixture::Second })
		Empty.SetProperties(Id, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ -1 } } });
	IMAGE_MODEL_CHECK(Session.Commit(std::move(Empty)) && Session.GetUndoCount() == 1);
	const auto Cleared = Session.GetSnapshot();
	const auto& Image = NodeOf(Cleared.GetDocument(), ImageFixture::Images);
	IMAGE_MODEL_CHECK(!std::get<TImageCollection>(ValueOf(Image, "Images")).GetCount() &&
		std::get<std::int64_t>(ValueOf(Image, "SourceWidth")) == 17 && std::get<std::int64_t>(ValueOf(Image, "SourceHeight")) == 19 &&
		std::get<std::int64_t>(ValueOf(Image, "ColorDepth")) == 24);
	IMAGE_MODEL_CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Saved.GetDocument() && !Session.IsContentModified());
	for (const auto Depth : { 16, 24, 32 })
	{
		auto Document = ImageFixture::Document();
		const auto Native = ImageFixture::NativeCollection();
		for (auto& N : Document.GetData().Nodes)
			if (N.Id == ImageFixture::Images)
			{
				for (auto& P : N.Properties)
					if (P.Name == "Images")
						P.Value = Native;
				N.Properties.emplace_back("ColorDepth", std::int64_t{ Depth });
			}
		TEditingSession NativeSession(Document, Catalog, Options);
		NativeSession.Select(Both);
		const auto Original = NativeSession.GetSnapshot();
		const auto Fragment = ReadFragment(WriteFragment(CopyComponents(NativeSession), Catalog), Catalog);
		IMAGE_MODEL_CHECK(PasteComponents(NativeSession, Fragment, ImageFixture::Root, 0, 0, ImageFixture::Root));
		const auto Cloned = NativeSession.GetSnapshot();
		std::string CloneImages, CloneActions;
		for (const auto& Id : NativeSession.GetSelection())
		{
			const auto& N = NodeOf(Cloned.GetDocument(), Id);
			if (N.Class == "TImageList")
				CloneImages = Id;
			else if (N.Class == "TActionList")
				CloneActions = Id;
		}
		IMAGE_MODEL_CHECK(!CloneImages.empty() && !CloneActions.empty());
		IMAGE_MODEL_CHECK(std::get<TImageCollection>(ValueOf(NodeOf(Cloned.GetDocument(), CloneImages), "Images")) == Native);
		IMAGE_MODEL_CHECK(std::get<TDocumentReference>(ValueOf(NodeOf(Cloned.GetDocument(), CloneActions), "Images")).Id == CloneImages);
		IMAGE_MODEL_CHECK(NativeSession.Undo() && NativeSession.GetSnapshot().GetDocument() == Original.GetDocument());
		IMAGE_MODEL_CHECK(NativeSession.Redo() && NativeSession.GetSnapshot().GetDocument() == Cloned.GetDocument());
		std::vector<TImageAsset> Reversed;
		for (std::size_t I = Native.GetCount(); I; --I)
			Reversed.push_back(Native.GetAsset(I - 1));
		auto Reorder = NativeSession.BeginEdit("Native source reorder");
		Reorder.SetProperties(CloneImages, std::array{ TFormProperty{ "Images", TImageCollection(Reversed) } });
		const auto& ListNode = NodeOf(Cloned.GetDocument(), CloneActions);
		for (const auto& Id : ListNode.Components)
		{
			const auto Old = std::get<std::int64_t>(ValueOf(NodeOf(Cloned.GetDocument(), Id), "ImageIndex"));
			Reorder.SetProperties(Id, std::array{ TFormProperty{ "ImageIndex", static_cast<std::int64_t>(Native.GetCount() - 1) - Old } });
		}
		IMAGE_MODEL_CHECK(NativeSession.Commit(std::move(Reorder)));
		const auto Reordered = NativeSession.GetSnapshot();
		const auto& Retained = std::get<TImageCollection>(ValueOf(NodeOf(Reordered.GetDocument(), CloneImages), "Images"));
		for (std::size_t I = 0; I < Native.GetCount(); ++I)
			IMAGE_MODEL_CHECK(Retained.GetAsset(I) == Native.GetAsset(Native.GetCount() - 1 - I));
		IMAGE_MODEL_CHECK(NativeSession.Undo() && NativeSession.GetSnapshot().GetDocument() == Cloned.GetDocument());
		IMAGE_MODEL_CHECK(NativeSession.Redo() && NativeSession.GetSnapshot().GetDocument() == Reordered.GetDocument());
	}
	std::printf("7T_IMAGE_MODEL native_variants=9 depths=3 fragment_remap=1 reorder_history=1 source_exact=1\n");
}

#undef IMAGE_MODEL_CHECK
