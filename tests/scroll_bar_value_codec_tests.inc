void ScrollBarValuesCodec()
{
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	constexpr std::string_view Source = R"({"version":10,
      "root":{"class":"TForm","name":"Main","parent":null,
      "properties":{"HorzScrollBar":{"increment":12,"margin":4,"range":900,"tracking":true,"visible":false}},
      "events":{},"components":[]},"zOrder":{"Main":[]}})";
	const auto Read = ReadForm(Source, Catalog);
	auto Root = Read.GetData().Nodes[0];
	CHECK(std::get<TControlScrollBarValue>(Property(Root, "HorzScrollBar").Value) == (TControlScrollBarValue{ 12, 4, 900, true, false }));
	CHECK(std::get<TControlScrollBarValue>(Property(Root, "VertScrollBar").Value) == TControlScrollBarValue{});
	CHECK(!std::get<bool>(Property(Root, "AutoScroll").Value));
	const auto Text = WriteForm(Read, Catalog);
	CHECK(Text.find("tracking") == Text.npos);
	const auto Deferred = ReadForm(Replace(std::string(Source), R"("tracking":true)", R"("tracking":false)"), Catalog);
	const auto Saved = WriteForm(Deferred, Catalog);
	CHECK(Saved.find(R"("tracking": false)") != Saved.npos && ReadForm(Saved, Catalog) == Deferred);
	CHECK(ReadForm(Text, Catalog) == Read && WriteForm(ReadForm(Text, Catalog), Catalog) == Text);
	CHECK(Text.find("\"kind\"") == Text.npos && Text.find("\"increment\": 12") != Text.npos);
	const auto Invalid = [&](std::string_view Before, std::string_view After, E Code)
	{
		Error(
			[&]
			{
				ReadForm(Replace(std::string(Source), Before, After), Catalog);
			},
			Code, {}, false);
	};
	Invalid("\"increment\":12", "\"increment\":0", E::InvalidValue);
	Invalid("\"increment\":12", "\"increment\":32768", E::InvalidValue);
	Invalid("\"margin\":4", "\"margin\":-1", E::InvalidValue);
	Invalid("\"margin\":4", "\"margin\":65536", E::InvalidValue);
	Invalid("\"range\":900", "\"range\":-1", E::InvalidValue);
	Invalid("\"range\":900", "\"range\":2147483648", E::IntegerRange);
	Invalid("\"tracking\":true", "\"tracking\":1", E::InvalidType);
	Invalid("\"visible\":false", "\"visible\":false,\"position\":0", E::UnknownField);
	Invalid("{\"increment\":12,\"margin\":4,\"range\":900,\"tracking\":true,\"visible\":false}", "12", E::InvalidType);
	// A complete document never pairs AutoScroll with an explicit range.
	Invalid("\"properties\":{", "\"properties\":{\"AutoScroll\":true,", E::InvalidGroup);
	const auto Automatic =
		Replace(Replace(std::string(Source), "\"range\":900", "\"range\":0"), "\"properties\":{", "\"properties\":{\"AutoScroll\":true,");
	CHECK(std::get<bool>(Property(ReadForm(Automatic, Catalog).GetData().Nodes[0], "AutoScroll").Value));
	auto Bad = Read;
	Property(Bad.GetData().Nodes[0], "HorzScrollBar").Value = TControlScrollBarValue{ 0, 0, 0, false, true };
	Error(
		[&]
		{
			WriteForm(Bad, Catalog);
		},
		E::InvalidValue, {}, false);
	std::puts("SCROLL_BAR_VALUE_CODEC members=sparse ranges=strict unknown_field=refused autoscroll_range=refused writer=strict");
}

void UnknownScrollBarValues()
{
	constexpr std::string_view Source = R"({"version":10,
      "root":{"class":"TForm","name":"Form1","parent":null,
      "properties":{},"events":{},"components":[
        {"class":"VendorScrollingPane","name":"MissingPane",
         "parent":"Form1",
         "properties":{ "VertScrollBar" : {"kind":"scrollBar","increment":24,"margin":6,"range":1200,"tracking":true,"visible":true},
           "HorzScrollBar":{"kind":"scrollBar","increment":8,"margin":0,"range":0,"tracking":false,"visible":false}},
         "events":{},"components":[]},
        {"class":"TBevel","name":"KnownEdge",
         "parent":"Form1","properties":{},"events":{},"components":[]}]},
      "zOrder":{"Form1":["MissingPane","KnownEdge"]}})";
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	auto D = ReadForm(Source, Catalog, {}, Policy);
	const auto Opaque = *Node(D, Ident(2)).Opaque;
	CHECK(Opaque.GetProperties().size() == 2 && Opaque.GetProperties()[0].GetName() == "VertScrollBar");
	Property(Node(D, Ident(3)), "Style").Value = std::int64_t{ 1 };
	const auto Text = WriteForm(D, Catalog, {}, Policy);
	auto Reopened = ReadForm(Text, Catalog, {}, Policy);
	CHECK(Reopened == D && Node(Reopened, Ident(2)).Opaque == Node(D, Ident(2)).Opaque && WriteForm(Reopened, Catalog, {}, Policy) == Text);
	for (const auto& P : Opaque.GetProperties())
		CHECK(Text.find(P.GetJson()) != Text.npos);
	std::puts("SCROLL_BAR_VALUE_UNKNOWN members=lossless raw_bytes=exact known_peer_edit=1");
}
