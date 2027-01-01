constexpr std::string_view UnknownEditingText = R"({
 "version":10,
 "root":{"class":"EditingForm","name":"Main",
 "parent":null,"properties":{},"events":{},"components":[
 {"class":"EditingButton","name":"Button1",
  "parent":"Main","properties":{},"events":{},"components":[]},
 {"class":"Missing\u0043ontrol","name":"Missing1",
  "parent":"Main",
  "properties":{ "Left":-0, "Records" : [ {"Target":{"$ref":"Button1"}} ],
   "OrdinaryText":"00000000000000000000000000000002" },
  "events":{ "UnknownEvent" : "\u0048andler" },"components":[
   {"class":"EditingButton","name":"OwnedButton",
    "parent":"Main","properties":{},"events":{},"components":[]}]},
 {"class":"EditingButton","name":"VisualButton",
  "parent":"Missing1","properties":{},"events":{},"components":[]}]},
 "zOrder":{"Main":[
 "Button1","Missing1",
 "Missing1.OwnedButton"],
 "Missing1":["VisualButton"]}
})";
constexpr std::string_view UnknownOwned = "00000000000000000000000000000004";
constexpr std::string_view UnknownVisual = "00000000000000000000000000000005";

TEditingSessionOptions PreservingOptions()
{
	auto Options = Opened();
	Options.DocumentPolicy = TFormDocumentPolicy::DesignerPreserveUnknown;
	return Options;
}

TFormDocument UnknownEditingDocument()
{
	return ReadForm(UnknownEditingText, Catalog(), {}, TFormDocumentPolicy::DesignerPreserveUnknown);
}

void UnknownEditing()
{
	const auto Source = UnknownEditingDocument();
	const auto Classes = Catalog();
	const auto Validated = Detail::NormalizePreservedWithDependencies(Source, Classes, {});
	CHECK(Validated.Document == Source);
	for (const auto Id : { UnknownOwned, UnknownVisual })
		CHECK(std::any_of(Validated.Dependencies.begin(), Validated.Dependencies.end(),
			[&](const auto& Dependency)
			{
				return Dependency.Consumer == Id && Dependency.Dependency == Second &&
					Dependency.Rule == (Id == UnknownOwned ? "Owner" : "VisualParent");
			}));
	CHECK(Throws<TFormError>(
		[&]
		{
			TEditingSession Strict(Source, Classes);
		}));
	TEditingSession Session(Source, Classes, PreservingOptions());
	CHECK(Session.GetDocumentPolicy() == TFormDocumentPolicy::DesignerPreserveUnknown);
	const auto Original = Session.GetSnapshot();
	CHECK(!Session.IsContentModified());
	Session.Select(std::array{ Second });
	auto Edit = Session.BeginEdit("Rename unavailable component");
	Edit.Rename(Second, "RenamedMissing");
	const auto Candidate = Edit.Validate();
	CHECK(Node(Candidate, Second).Name == "RenamedMissing");
	CHECK(Session.Commit(std::move(Edit)));
	CHECK(Session.GetUndoCount() == 1 && Session.IsContentModified());
	const auto Renamed = Session.GetSnapshot();
	CHECK(Node(Original.GetDocument(), Second).Name == "Missing1");
	CHECK(Node(Renamed.GetDocument(), Second).Opaque == Node(Source, Second).Opaque);
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Source && !Session.IsContentModified());
	CHECK(Session.Redo() && Session.GetSnapshot().GetDocument() == Renamed.GetDocument());
	auto Known = Session.BeginEdit("Edit known child");
	Known.SetProperties(UnknownOwned, std::array{ Caption("Still editable") });
	Known.SetEventSymbol(UnknownOwned, "OnClick", "KnownClick");
	CHECK(Session.Commit(std::move(Known)));
	CHECK(std::get<std::string>(Value(Session.GetSnapshot().GetDocument(), UnknownOwned, "Caption")) == "Still editable");
	CHECK(Node(Session.GetSnapshot().GetDocument(), Second).Opaque == Node(Source, Second).Opaque);
	const auto Bytes = WriteForm(Session.GetSnapshot().GetDocument(), Classes, {}, Session.GetDocumentPolicy());
	CHECK(Bytes.find(R"("class":"Missing\u0043ontrol")") != Bytes.npos);
	CHECK(Bytes.find(R"("Records" : [ {"Target":{"$ref":"Button1"}} ])") != Bytes.npos);
	CHECK(Bytes.find(R"("UnknownEvent" : "\u0048andler")") != Bytes.npos);
	for (unsigned Kind = 0; Kind < 10; ++Kind)
	{
		const TObserved Before(Session);
		auto Refused = Session.BeginEdit("Unavailable operation");
		try
		{
			switch (Kind)
			{
				case 0:
					Refused.SetProperties(Second, std::array{ Caption("Guess") });
					break;
				case 1:
					Refused.SetEventSymbol(Second, "UnknownEvent", "NewHandler");
					break;
				case 2:
					Refused.ClearEvent(Second, "UnknownEvent");
					break;
				case 3:
					Refused.MoveOwner(Second, Root);
					break;
				case 4:
					Refused.SetParent(Second, Root);
					break;
				case 5:
					Refused.Reorder(Second, std::array{ UnknownVisual });
					break;
				case 6:
					Refused.Insert("EditingButton", Second, Root, "New");
					break;
				case 7:
					Refused.Insert("EditingButton", Root, Second, "New");
					break;
				case 8:
					Refused.MoveOwner(UnknownOwned, Root);
					break;
				case 9:
					Refused.SetParent(UnknownVisual, Root);
					break;
			}
			CHECK(false);
		}
		catch (const std::invalid_argument& Error)
		{
			CHECK(std::string_view(Error.what()).find("MissingControl") != std::string_view::npos);
			CHECK(std::string_view(Error.what()).find(Second) != std::string_view::npos);
		}
		CHECK(!Refused.IsUsable());
		Before.Check(Session);
	}
	{
		const TObserved Before(Session);
		auto Refused = Session.BeginEdit("Delete referenced component");
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Refused.Delete(std::array{ First });
			}));
		Before.Check(Session);
	}
	const auto BeforeDelete = Session.GetSnapshot();
	const auto Selection = Session.GetSelection().back();
	auto Delete = Session.BeginEdit("Delete unavailable closure");
	Delete.Delete(std::array{ Second });
	CHECK(Session.Commit(std::move(Delete)));
	CHECK(Session.GetSnapshot().GetDocument().GetData().Nodes.size() == 2);
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == BeforeDelete.GetDocument());
	CHECK(Session.GetSelection().back() == Selection);
	const auto Marker = Session.PrepareSavedMarker(Session.GetSnapshot());
	Marker.Publish();
	CHECK(!Session.IsContentModified());
	std::printf("7V_UNKNOWN_EDITING rename=1 known_child=1 refused=10 opaque_reference_blocks_delete=1 visual_owned_closure=1 history=exact\n");
}

void UnknownEditingFragments()
{
	const auto Source = UnknownEditingDocument();
	const auto Classes = Catalog();
	TEditingSession Session(Source, Classes, PreservingOptions());
	Session.Select(std::array{ Second });
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			CopyComponents(Session);
		}));
	Session.Select(std::array{ First });
	const auto Known = CopyComponents(Session);
	Session.Select(std::array{ Second, First });
	const TObserved Before(Session);
	const auto Fragment = CopyComponents(Session);
	CHECK(Fragment.Nodes.size() == 4);
	Before.Check(Session);
	const auto Bytes = WriteFragment(Fragment, Classes, {}, Session.GetDocumentPolicy());
	const auto RoundTrip = ReadFragment(Bytes, Classes, {}, Session.GetDocumentPolicy());
	CHECK(RoundTrip == Fragment);
	CHECK(Throws<TFormError>(
		[&]
		{
			WriteFragment(Fragment, Classes);
		}));
	for (unsigned Kind = 0; Kind < 3; ++Kind)
	{
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				if (Kind == 0)
					PasteComponents(Session, Fragment, Second, 500, 400);
				if (Kind == 1)
					PasteComponents(Session, Fragment, Root, 500, 400, Second);
				if (Kind == 2)
					PasteComponents(Session, Known, Second, 500, 400);
			}));
		Before.Check(Session);
	}
	CHECK(PasteComponents(Session, RoundTrip, Root, 500, 400));
	const auto Pasted = Session.GetSnapshot();
	CHECK(Pasted.GetDocument().GetData().Nodes.size() == 9);
	const auto& Nodes = Pasted.GetDocument().GetData().Nodes;
	const auto At = std::find_if(Nodes.begin(), Nodes.end(),
		[](const auto& N)
		{
			return N.Opaque && N.Id != Second;
		});
	CHECK(At != Nodes.end());
	if (At == Nodes.end())
		throw std::logic_error("Missing imported unavailable node.");
	const auto FirstPasteId = At->Id;
	CHECK(At->Name == "Missing2" && At->Components.size() == 1);
	const auto& Payload = *At->Opaque;
	CHECK(Payload.GetReferences().size() == 1 && Payload.GetReferences()[0].GetId() != First);
	CHECK(Node(Pasted.GetDocument(), Payload.GetReferences()[0].GetId()).Class == "EditingButton");
	CHECK(Node(Pasted.GetDocument(), At->Components[0]).Name == "OwnedButton");
	CHECK(Node(Pasted.GetDocument(), At->Components[0]).Parent.Id == Root);
	const auto Left = std::find_if(Payload.GetProperties().begin(), Payload.GetProperties().end(),
		[](const auto& P)
		{
			return P.GetName() == "Left";
		});
	const auto Text = std::find_if(Payload.GetProperties().begin(), Payload.GetProperties().end(),
		[](const auto& P)
		{
			return P.GetName() == "OrdinaryText";
		});
	CHECK(Left->GetJson() == "-0");
	CHECK(Text->GetJson() == R"("00000000000000000000000000000002")");
	CHECK(Payload.GetEvents()[0].GetJson() == R"("\u0048andler")");
	CHECK(std::count_if(Nodes.begin(), Nodes.end(),
			  [&](const auto& N)
			  {
				  return N.Parent.Id == FirstPasteId;
			  }) == 1);
	CHECK(ReadForm(WriteForm(Pasted.GetDocument(), Classes, {}, Session.GetDocumentPolicy()), Classes, {}, Session.GetDocumentPolicy()) ==
		Pasted.GetDocument());
	CHECK(PasteComponents(Session, Fragment, Root, 500, 400));
	CHECK(Session.GetSnapshot().GetDocument().GetData().Nodes.size() == 13);
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Pasted.GetDocument());
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Source);
	CHECK(Session.GetSelection().size() == 2 && Session.GetSelection()[0] == Second && Session.GetSelection()[1] == First);
	CHECK(Session.Redo() && Session.GetSnapshot().GetDocument() == Pasted.GetDocument());
	CHECK(At->Id == FirstPasteId && Left->GetJson() == "-0");
	std::printf(
		"7V_UNKNOWN_FRAGMENTS closure=4 external_ref_refused=1 destinations_refused=3 ids=fresh text=unchanged bounds=preserved history=exact\n");
}
