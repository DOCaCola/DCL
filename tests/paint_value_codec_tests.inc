void PaintValuesCodec()
{
	using DclTests::PaintValues::TPaintData;
	const std::array Types{ &TForm::StaticClass(), &TPaintData::StaticClass() };
	const TFormClassCatalog Catalog(Types);
	const auto Document = [&](TPenValue Pen, TBrushValue Brush)
	{
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = Ident(1);
		TFormNode Root;
		Root.Id = Data.Root;
		Root.Class = "TForm";
		Root.Name = "Paint";
		Root.HasParent = true;
		Root.Components = { Ident(2) };
		Root.Properties = { { "Visible", false } };
		TFormNode Record;
		Record.Id = Ident(2);
		Record.Class = "TPaintData";
		Record.Name = "Style";
		Record.Properties = { { "Pen", Pen }, { "Brush", Brush } };
		Data.Nodes.push_back(std::move(Root));
		Data.Nodes.push_back(std::move(Record));
		Data.ZOrder.emplace_back(Data.Root);
		return D;
	};
	unsigned Roundtrips = 0;
	std::vector<std::pair<TPenValue, TBrushValue>> Values;
	for (unsigned Mode = 0; Mode <= static_cast<unsigned>(TPenMode::White); ++Mode)
	{
		TPenValue Pen;
		Pen.Mode = static_cast<TPenMode>(Mode);
		Values.emplace_back(Pen, TBrushValue{});
	}
	for (unsigned Style = 0; Style <= static_cast<unsigned>(TPenStyle::InsideFrame); ++Style)
	{
		TPenValue Pen{ TRgbColor{ 17, 34, 51 }, 0, static_cast<TPenStyle>(Style), TPenMode::Copy };
		Values.emplace_back(Pen, TBrushValue{});
	}
	for (unsigned Style = 0; Style <= static_cast<unsigned>(TBrushStyle::DiagCross); ++Style)
		Values.emplace_back(TPenValue{}, TBrushValue{ TSystemColor::ControlFace, static_cast<TBrushStyle>(Style) });
	for (const auto& [Pen, Brush] : Values)
	{
		const auto D = Document(Pen, Brush);
		const auto Before = D;
		const auto Text = WriteForm(D, Catalog);
		auto Read = ReadForm(Text, Catalog);
		CHECK(D == Before && Read == NormalizeForm(D, Catalog) && WriteForm(Read, Catalog) == Text);
		CHECK(std::get<TPenValue>(Property(Node(Read, Ident(2)), "Pen").Value) == Pen);
		CHECK(std::get<TBrushValue>(Property(Node(Read, Ident(2)), "Brush").Value) == Brush);
		++Roundtrips;
	}
	CHECK(Roundtrips == 31);
	TPenValue SamplePen;
	SamplePen.Style = TPenStyle::Dash;
	SamplePen.Width = 2;
	SamplePen.Mode = TPenMode::ExclusiveOr;
	SamplePen.Color = TRgbColor{ 17, 34, 51 };
	TBrushValue SampleBrush;
	SampleBrush.Style = TBrushStyle::Cross;
	const auto Sample = WriteForm(Document(SamplePen, SampleBrush), Catalog);
	const auto Invalid = [&](std::string_view Before, std::string_view After, E Code)
	{
		Error(
			[&]
			{
				ReadForm(Replace(Sample, Before, After), Catalog);
			},
			Code, {}, false);
	};
	Invalid("\"width\": 2", "\"width\": -1", E::InvalidValue);
	Invalid("\"width\": 2", "\"width\": 2147483648", E::IntegerRange);
	Invalid("\"width\": 2", "\"width\": false", E::InvalidType);
	Invalid("\"mode\": \"ExclusiveOr\"", "\"mode\": \"Future\"", E::InvalidValue);
	Invalid("\"style\": \"Dash\"", "\"style\": 1", E::InvalidType);
	Invalid("\"style\": \"Cross\"", "\"style\": \"Cross\", \"bitmap\": null", E::UnknownField);
	Invalid("#112233", "#11223Z", E::InvalidValue);
	auto Pen = TPenValue{};
	Pen.Width = -1;
	Error(
		[&]
		{
			WriteForm(Document(Pen, TBrushValue{}), Catalog);
		},
		E::InvalidValue, {}, false);
	auto Brush = TBrushValue{};
	Brush.Style = static_cast<TBrushStyle>(999);
	Error(
		[&]
		{
			WriteForm(Document(TPenValue{}, Brush), Catalog);
		},
		E::InvalidValue, {}, false);
	std::printf("PAINT_VALUE_CODEC roundtrips=%u strict_tags=1 strict_members=1 invalid_values_refused=1\n", Roundtrips);
}

void UnknownPaintValues()
{
	constexpr std::string_view Source = R"({"version":10,
      "root":{"class":"TForm","name":"Form1","parent":null,
      "properties":{},"events":{},"components":[
        {"class":"Vendor\u0050aintBox","name":"MissingPaint",
         "parent":"Form1",
         "properties":{ "Pen" : {"kind":"pen","color":{"kind":"rgb","value":"#0B1621"},"width":2,"style":3,"mode":6},
           "Brush" : {"kind":"brush","color":{"kind":"rgb","value":"#2C3742"},"style":6},
           "Peer":{"$ref":"KnownEdge"}},
         "events":{ "OnPaint" : "\u0050ainted" },"components":[]},
        {"class":"TBevel","name":"KnownEdge",
         "parent":"Form1","properties":{},"events":{},"components":[]}]},
      "zOrder":{"Form1":["MissingPaint","KnownEdge"]}})";
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	auto D = ReadForm(Source, Catalog, {}, Policy);
	const auto Opaque = *Node(D, Ident(2)).Opaque;
	CHECK(Opaque.GetProperties().size() == 3 && Opaque.GetEvents().size() == 1 && Opaque.GetReferences().size() == 1);
	CHECK(Opaque.GetProperties()[0].GetName() == "Pen" && Opaque.GetProperties()[1].GetName() == "Brush");
	Property(Node(D, Ident(3)), "Style").Value = std::int64_t{ 1 };
	const auto Text = WriteForm(D, Catalog, {}, Policy);
	auto Reopened = ReadForm(Text, Catalog, {}, Policy);
	CHECK(Reopened == D && Node(Reopened, Ident(2)).Opaque == Node(D, Ident(2)).Opaque);
	CHECK(WriteForm(Reopened, Catalog, {}, Policy) == Text);
	for (const auto& P : Opaque.GetProperties())
		CHECK(Text.find(P.GetJson()) != Text.npos);
	CHECK(Text.find(R"("OnPaint" : "\u0050ainted")") != Text.npos);
	CHECK(Text.find(R"("class":"Vendor\u0050aintBox")") != Text.npos);
	CHECK(std::get<std::int64_t>(Property(Node(Reopened, Ident(3)), "Style").Value) == 1);
	std::puts("PAINTED_UNKNOWN pen_brush=lossless paint_event=lossless escaped_class_symbol=exact references=preserved known_peer_edit=1");
}
