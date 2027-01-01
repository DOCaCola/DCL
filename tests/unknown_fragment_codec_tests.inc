void UnknownFragments()
{
	constexpr std::string_view Text = R"({
      "format":"DCL.ComponentFragment","version":10,
      "selectionRoots":["00000000000000000000000000000003"],
      "components":[{"id":"00000000000000000000000000000003","class":"VendorContainer","name":"Missing",
        "parent":null,"properties":{"Empty" : [ ],"Link":{"$ref":"00000000000000000000000000000004"}},
        "events":{"VendorNotify":"HandleIt"},"components":[
          {"id":"00000000000000000000000000000004","class":"TButton","name":"Button1",
           "parent":"00000000000000000000000000000003","properties":{},"events":{},"components":[]}]}],
      "visualRoots":["00000000000000000000000000000003"],
      "zOrder":{"00000000000000000000000000000003":["00000000000000000000000000000004"]}})";
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Catalog = Builtins();
	const auto Fragment = ReadFragment(Text, Catalog, {}, Policy);
	CHECK(Fragment.Nodes.size() == 2 && Fragment.Nodes[0].Opaque);
	CHECK(!Fragment.Unresolved.empty());
	const auto Bytes = WriteFragment(Fragment, Catalog, {}, Policy);
	CHECK(Bytes.find(R"("Empty" : [ ])") != Bytes.npos);
	CHECK(Bytes.find(R"("VendorNotify":"HandleIt")") != Bytes.npos);
	CHECK(ReadFragment(Bytes, Catalog, {}, Policy) == Fragment);
	CHECK(WriteFragment(ReadFragment(Bytes, Catalog, {}, Policy), Catalog, {}, Policy) == Bytes);
	auto Diagnostics = Fragment;
	Diagnostics.Unresolved.emplace_back("synthetic", "ignored", "NotContent");
	CHECK(Diagnostics == Fragment);
	CHECK(WriteFragment(Diagnostics, Catalog, {}, Policy) == Bytes);
	Error(
		[&]
		{
			ReadFragment(Text, Catalog);
		},
		E::UnknownClass, {}, false);
	Error(
		[&]
		{
			NormalizeFragment(Fragment, Catalog);
		},
		E::UnknownClass, {}, false);
	const auto Bad =
		Replace(std::string(Text), R"("Link":{"$ref":"00000000000000000000000000000004"})", R"("Link":{"$ref":"00000000000000000000000000000099"})");
	try
	{
		ReadFragment(Bad, Catalog, {}, Policy);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		CHECK(Error.GetDiagnostic().Code == E::UnresolvedReference);
		CHECK(Error.GetDiagnostic().ComponentId == Ident(3));
		CHECK(Error.GetDiagnostic().ComponentClass == "VendorContainer");
	}
	std::printf("7V_OPAQUE_FRAGMENT exact=1 closure=2 references=1 strict_refusal=1\n");
}

std::string UnknownRoot(std::string_view Properties, std::string_view Events = "{}")
{
	return R"({"version":10,"root":{
      "class":"UnregisteredRoot","name":"MissingForm",
      "parent":null,"properties":)" +
		std::string(Properties) + ",\"events\":" + std::string(Events) + R"(,"components":[]},"zOrder":{"MissingForm":[]}})";
}

void UnknownLimits()
{
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Catalog = Builtins();
	const auto MissingComponents = Replace(UnknownRoot("{}"), R"(,"components":[])", std::string_view{});
	CHECK(ReadForm(MissingComponents, Catalog, {}, Policy).GetData().Nodes.front().Components.empty());
	const auto Input = UnknownRoot(R"({"A":"x","B":[ "a","\u0062" ],
        "C":[{"nested":[{"$ref":"MissingForm"}]}]})");
	const auto Document = ReadForm(Input, Catalog, {}, Policy);
	const auto Similar = UnknownRoot(R"({"Records":[{"resolutions":"opaque text","value":1}]})");
	const auto SimilarDocument = ReadForm(Similar, Catalog, {}, Policy);
	CHECK(WriteForm(SimilarDocument, Catalog, {}, Policy).find(R"({"Records":[{"resolutions":"opaque text","value":1}]})") != std::string::npos);
	auto Limits = TFormLimits{};
	Limits.PropertyEntries = 2;
	Error(
		[&]
		{
			WriteForm(Document, Catalog, Limits, Policy);
		},
		E::LimitExceeded, {}, false);
	Limits = {};
	Limits.JsonDepth = 6;
	Error(
		[&]
		{
			WriteForm(Document, Catalog, Limits, Policy);
		},
		E::LimitExceeded, {}, false);
	const auto Events = ReadForm(UnknownRoot("{}", R"({"E1":"One","E2":"Two"})"), Catalog, {}, Policy);
	Limits = {};
	Limits.EventEntries = 1;
	Error(
		[&]
		{
			WriteForm(Events, Catalog, Limits, Policy);
		},
		E::LimitExceeded, {}, false);
	std::string List = R"({"Rows":[)";
	for (unsigned I = 0; I < 40; ++I)
	{
		if (I)
			List += ',';
		List += "\"a\"";
	}
	List += "]}";
	const auto Strings = ReadForm(UnknownRoot(List), Catalog, {}, Policy);
	Limits = {};
	Limits.StringBytes = 39;
	Error(
		[&]
		{
			WriteForm(Strings, Catalog, Limits, Policy);
		},
		E::LimitExceeded, {}, false);
	Limits = {};
	Limits.ContainerEntries = 39;
	Error(
		[&]
		{
			WriteForm(Strings, Catalog, Limits, Policy);
		},
		E::LimitExceeded, {}, false);
	const auto Bytes = WriteForm(Document, Catalog, {}, Policy);
	Limits = {};
	Limits.InputBytes = Bytes.size();
	CHECK(WriteForm(Document, Catalog, Limits, Policy) == Bytes);
	--Limits.InputBytes;
	Error(
		[&]
		{
			WriteForm(Document, Catalog, Limits, Policy);
		},
		E::LimitExceeded, {}, false);
	std::printf("7V_OPAQUE_LIMITS properties=1 events=1 strings=1 containers=1 depth=1 bytes=inclusive\n");
}
