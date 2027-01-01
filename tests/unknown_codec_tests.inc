std::string UnknownFixture()
{
	return R"json({
 "version":10,
 "root":{"class":"TForm","name":"Form1",
 "parent":null,"properties":{},"events":{},"components":[
  {"class":"TPanel","name":"Panel1",
   "parent":"Form1","properties":{},"events":{},"components":[]},
  { "events" : { "VendorEvent" : "\u0048andler" },
    "class":"Vendor\u0043ontrol","name":"Missing1",
    "parent":"Form1",
    "properties" : { "NegativeZero" : -0, "Low":-9223372036854775808,
      "High":9223372036854775807, "Text":"quote: \" slash: \\ \u00e9",
      "Empty" : [ ], "Records" : [ { "x" : { "$ref" : "Panel1" } } ],
      "OrdinaryText":"00000000000000000000000000000002" },
    "components":[{"class":"TButton","name":"Button1",
      "parent":"Form1","properties":{},"events":{},"components":[]}]}
 ]},
 "zOrder":{"Form1":[
 "Panel1","Missing1",
 "Missing1.Button1"],"Panel1":[]}
})json";
}

void UnknownPreservation()
{
	static_assert(!std::is_constructible_v<TFormOpaqueEntry, std::string_view, std::string_view>);
	static_assert(!std::is_constructible_v<TFormOpaqueReference, std::string_view, std::string_view>);
	static_assert(!std::is_default_constructible_v<TFormOpaqueEntry>);
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Catalog = Builtins();
	auto Input = UnknownFixture();
	const auto Original = Input;
	auto Document = ReadForm(Input, Catalog, {}, Policy);
	Input.assign(Input.size(), 'x');
	CHECK(Document.GetData().Nodes.size() == 4);
	auto& Missing = Node(Document, Ident(3));
	CHECK(Missing.Opaque.has_value());
	CHECK(Missing.Class == "VendorControl");
	CHECK(Missing.Properties.empty() && Missing.Events.empty());
	const auto Payload = *Missing.Opaque;
	CHECK(Payload.GetProperties().size() == 7 && Payload.GetEvents().size() == 1);
	CHECK(Payload.GetProperties()[0].GetName() == "NegativeZero");
	CHECK(Payload.GetProperties()[0].GetJson() == "-0");
	CHECK(Payload.GetProperties()[4].GetJson() == "[ ]");
	CHECK(Payload.GetEvents()[0].GetJson() == R"("\u0048andler")");
	CHECK(Payload.GetReferences().size() == 1);
	CHECK(Payload.GetReferences()[0].GetId() == Ident(2));
	const auto Bytes = WriteForm(Document, Catalog, {}, Policy);
	const std::array Exact{ R"("class":"Vendor\u0043ontrol")", R"("NegativeZero" : -0)", R"("Low":-9223372036854775808)",
		R"("High":9223372036854775807)", R"("Text":"quote: \" slash: \\ \u00e9")", R"("Empty" : [ ])",
		R"("Records" : [ { "x" : { "$ref" : "Panel1" } } ])", R"("VendorEvent" : "\u0048andler")" };
	for (const auto Text : Exact)
	{
		CHECK(Original.find(Text) != Original.npos);
		CHECK(Bytes.find(Text) != Bytes.npos);
	}
	CHECK(ReadForm(Bytes, Catalog, {}, Policy) == Document);
	CHECK(WriteForm(ReadForm(Bytes, Catalog, {}, Policy), Catalog, {}, Policy) == Bytes);
	Missing.Name = "Renamed1";
	Property(Node(Document, Ident(2)), "Caption").Value = std::string("Edited panel");
	const auto Changed = WriteForm(Document, Catalog, {}, Policy);
	CHECK(Changed.find("\"name\":\"Renamed1\"") != Changed.npos);
	for (const auto Text : Exact)
		CHECK(Changed.find(Text) != Changed.npos);
	CHECK(Changed.find("Edited panel") != Changed.npos);
	CHECK(ReadForm(Changed, Catalog, {}, Policy) == Document);
	auto Remapped = Document;
	const auto BeforeRemap = Document;
	const std::array Mapping{ std::pair{ Ident(2), Ident(1) } };
	Dcl::Detail::TOpaqueFormAccess::RemapReferences(Node(Remapped, Ident(3)), Mapping, {});
	const auto RemappedBytes = WriteForm(Remapped, Catalog, {}, Policy);
	CHECK(Document == BeforeRemap);
	CHECK(Node(Remapped, Ident(3)).Opaque->GetReferences()[0].GetId() == Ident(1));
	CHECK(RemappedBytes.find(R"("x" : { "$ref" : "Form1" })") != RemappedBytes.npos);
	CHECK(RemappedBytes.find(R"("OrdinaryText":"00000000000000000000000000000002")") != RemappedBytes.npos);
	CHECK(RemappedBytes.find("\"name\":\"Renamed1\"") != RemappedBytes.npos);
	CHECK(ReadForm(RemappedBytes, Catalog, {}, Policy) == Remapped);
	const auto BeforeBadMap = Remapped;
	const std::array DuplicateMap{ std::pair{ Ident(1), Ident(2) }, std::pair{ Ident(1), Ident(3) } };
	Error(
		[&]
		{
			Dcl::Detail::TOpaqueFormAccess::RemapReferences(Node(Remapped, Ident(3)), DuplicateMap, {});
		},
		E::DuplicateId, {}, false);
	CHECK(Remapped == BeforeBadMap);
	auto Diagnostics = Document;
	Diagnostics.GetData().Unresolved.emplace_back("synthetic", "Unknown", "NotContent");
	CHECK(Diagnostics == Document);
	CHECK(WriteForm(Diagnostics, Catalog, {}, Policy) == Changed);
	const auto Recomputed = NormalizeForm(Diagnostics, Catalog, {}, Policy);
	CHECK(std::none_of(Recomputed.GetData().Unresolved.begin(), Recomputed.GetData().Unresolved.end(),
		[](const auto& Rule)
		{
			return Rule.Rule == "NotContent";
		}));
	Error(
		[&]
		{
			ReadForm(Original, Catalog);
		},
		E::UnknownClass, {}, false);
	Error(
		[&]
		{
			WriteForm(Document, Catalog);
		},
		E::UnknownClass, {}, false);
	Error(
		[&]
		{
			NormalizeForm(Document, Catalog);
		},
		E::UnknownClass, {}, false);
	{
		TUiContext Ui;
		for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
		{
			TFormLoadOptions Options;
			Options.Components = Dcl::GetBuiltinFormComponents();
			Options.Mode = Mode;
			Error(
				[&]
				{
					LoadForm(Ui, Document, Options);
				},
				E::UnknownClass, {}, false);
		}
	}
	try
	{
		ReadForm(Original, Catalog);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		CHECK(Error.GetDiagnostic().ComponentId == Ident(3));
		CHECK(Error.GetDiagnostic().ComponentClass == "VendorControl");
		CHECK(Error.GetDiagnostic().Path == "/root/components/1/class");
	}
	auto Bad = Replace(Original, R"("NegativeZero" : -0)", R"("NegativeZero":-0,"Negative\u005aero":1)");
	Error(
		[&]
		{
			ReadForm(Bad, Catalog, {}, Policy);
		},
		E::DuplicateKey, {}, false);
	Bad = Replace(Original, R"("$ref" : "Panel1")", R"("$ref" : "MissingTarget")");
	Error(
		[&]
		{
			ReadForm(Bad, Catalog, {}, Policy);
		},
		E::UnresolvedReference, {}, false);
	auto Limits = TFormLimits{};
	Limits.PropertyEntries = 6;
	Error(
		[&]
		{
			WriteForm(Document, Catalog, Limits, Policy);
		},
		E::LimitExceeded, {}, false);
	auto Root = Replace(Original, R"("class":"TForm")", R"("class":"UnavailableForm")");
	CHECK(ReadForm(Root, Catalog, {}, Policy).GetData().Nodes.front().Opaque.has_value());
	auto OpaqueRoot = ReadForm(Root, Catalog, {}, Policy);
	CHECK(ReadForm(WriteForm(OpaqueRoot, Catalog, {}, Policy), Catalog, {}, Policy) == OpaqueRoot);
	CHECK(Catalog.Classify("TPanel") == TFormClassStatus::Available);
	CHECK(Catalog.Classify("TWinControl") == TFormClassStatus::Ineligible);
	CHECK(GetBuiltinFormComponents()->GetCatalog().Classify("TCustomControl") == TFormClassStatus::Ineligible);
	CHECK(Catalog.Classify("VendorControl") == TFormClassStatus::Unknown);
	Bad = Replace(Original, R"("class":"Vendor\u0043ontrol")", R"("class":"TWinControl")");
	Error(
		[&]
		{
			ReadForm(Bad, Catalog, {}, Policy);
		},
		E::UnknownClass, {}, false);
	auto Reordered = Original;
	const auto Start = Reordered.find(R"("components":[{"class":"TButton")");
	CHECK(Start != Reordered.npos);
	const auto End = Reordered.find("}]}", Start) + 2;
	const auto Comma = Reordered.rfind(',', Start);
	const auto Children = Reordered.substr(Comma + 1, End - Comma - 1);
	Reordered.erase(Comma, End - Comma);
	Reordered.insert(Reordered.find(R"({ "events")") + 1, Children + ",");
	const auto ReorderedDocument = ReadForm(Reordered, Catalog, {}, Policy);
	const auto ReorderedBytes = WriteForm(ReorderedDocument, Catalog, {}, Policy);
	for (const auto Text : Exact)
		CHECK(ReorderedBytes.find(Text) != ReorderedBytes.npos);
	CHECK(ReadForm(ReorderedBytes, Catalog, {}, Policy) == ReorderedDocument);
	Document = TFormDocument{};
	CHECK(Payload.GetProperties()[0].GetJson() == "-0");
	std::printf("7V_OPAQUE_CODEC owned=1 exact_fields=%zu references=1 strict_refusal=1 diagnostics=derived\n", Exact.size());
}
