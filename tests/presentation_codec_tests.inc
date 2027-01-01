using TStyleData = DclTests::PresentationValues::TStyleData;

struct TColorConversionFailure
{
};

struct TFailedColorConversion
{
	operator TSystemColor() const
	{
		throw TColorConversionFailure{};
	}
};

void PresentationValuesCodec()
{
	const std::array Types{ &TForm::StaticClass(), &TStyleData::StaticClass() };
	const TFormClassCatalog Catalog(Types);
	const auto Document = [&](TFontValue Font, TColorValue Color)
	{
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = Ident(1);
		TFormNode Root;
		Root.Id = Data.Root;
		Root.Class = "TForm";
		Root.Name = "Presentation";
		Root.HasParent = true;
		Root.Components = { Ident(2) };
		Root.Properties = { { "Visible", false } };
		TFormNode Record;
		Record.Id = Ident(2);
		Record.Class = "TStyleData";
		Record.Name = "Style";
		Record.Properties = { { "Typeface", std::move(Font) }, { "Ink", std::move(Color) } };
		Data.Nodes.push_back(std::move(Root));
		Data.Nodes.push_back(std::move(Record));
		Data.ZOrder.emplace_back(Data.Root);
		return D;
	};
	const TExplicitFont Explicit{ L"Segoe UI", 576, 401, true, false, true };
	const std::array<TFontValue, 5> Fonts{ TParentFont{}, TSystemMessageFont{}, Explicit, TExplicitFont{ L"字型", 64, 1, false, true, false },
		TExplicitFont{ std::wstring(31, L'x'), INT_MAX, 1000, false, false, false } };
	std::vector<TColorValue> Colors{ TParentColor{}, TRgbColor{ 0x20, 0x40, 0x80 } };
	constexpr std::array<std::string_view, 12> Roles{ "Window", "WindowText", "ControlFace", "ControlText", "Highlight", "HighlightText", "GrayText",
		"InfoBackground", "InfoText", "HotText", "Shadow", "Light" };
	for (unsigned I = 0; I <= static_cast<unsigned>(TSystemColor::Light); ++I)
		Colors.emplace_back(static_cast<TSystemColor>(I));
	unsigned Roundtrips = 0;
	for (const auto& Font : Fonts)
		for (const auto& Color : Colors)
		{
			const auto D = Document(Font, Color);
			const auto Text = WriteForm(D, Catalog);
			auto Parsed = ReadForm(Text, Catalog);
			CHECK(Parsed == NormalizeForm(D, Catalog) && WriteForm(Parsed, Catalog) == Text);
			CHECK(std::get<TFontValue>(Property(Node(Parsed, Ident(2)), "Typeface").Value) == Font);
			CHECK(std::get<TColorValue>(Property(Node(Parsed, Ident(2)), "Ink").Value) == Color);
			if (const auto* System = std::get_if<TSystemColor>(&Color))
				CHECK(Text.find("\"Ink\": \"" + std::string(Roles[static_cast<unsigned>(*System)]) + "\"") != std::string::npos);
			++Roundtrips;
		}
	const auto Sample = WriteForm(Document(Explicit, TRgbColor{ 0x20, 0x40, 0x80 }), Catalog);
	CHECK(Sample.find("\"pointSize\": 9") != std::string::npos && Sample.find("#204080") != std::string::npos);
	const auto Invalid = [&](std::string_view Before, std::string_view After, E Code)
	{
		Error(
			[&]
			{
				ReadForm(Replace(Sample, Before, After), Catalog);
			},
			Code, {}, false);
	};
	Invalid("\"pointSize\": 9", "\"pointSize\": 0.99", E::InvalidValue);
	Invalid("\"pointSize\": 9", "\"pointSize\": 33554432", E::InvalidValue);
	Invalid("\"pointSize\": 9", "\"pointSize\": 9.001", E::InvalidValue);
	Invalid("\"weight\": 401", "\"weight\": 0", E::InvalidValue);
	Invalid("\"weight\": 401", "\"weight\": 1001", E::InvalidValue);
	Invalid("\"family\": \"Segoe UI\"", "\"family\": \"\"", E::InvalidValue);
	Invalid("\"family\": \"Segoe UI\"", "\"family\": \"nul\\u0000family\"", E::InvalidValue);
	Invalid("\"italic\": true", "\"italic\": 1", E::InvalidType);
	Invalid("\"family\":", "\"height\": 12, \"family\":", E::UnknownField);
	Invalid("#204080", "#204080FF", E::InvalidValue);
	Invalid("#204080", "#20408G", E::InvalidValue);
	const auto System = WriteForm(Document(TParentFont{}, TSystemColor::Window), Catalog);
	Error(
		[&]
		{
			ReadForm(Replace(System, "\"Window\"", "\"window\""), Catalog);
		},
		E::InvalidValue, {}, false);
	const auto Lowercase = ReadForm(Replace(Sample, "#204080", "#abcdef"), Catalog);
	CHECK(WriteForm(Lowercase, Catalog).find("#ABCDEF") != std::string::npos);
	auto BadFont = Explicit;
	BadFont.Family = std::wstring(32, L'x');
	Error(
		[&]
		{
			WriteForm(Document(BadFont, TParentColor{}), Catalog);
		},
		E::InvalidValue, {}, false);
	Error(
		[&]
		{
			WriteForm(Document(TExplicitFont{}, TParentColor{}), Catalog);
		},
		E::InvalidValue, {}, false);
	Error(
		[&]
		{
			WriteForm(Document(TParentFont{}, static_cast<TSystemColor>(999)), Catalog);
		},
		E::InvalidValue, {}, false);
	TColorValue InterruptedColor = TParentColor{};
	CHECK(Throws<TColorConversionFailure>(
		[&]
		{
			InterruptedColor.emplace<TSystemColor>(TFailedColorConversion{});
		}));
	CHECK(InterruptedColor.valueless_by_exception());
	Error(
		[&]
		{
			WriteForm(Document(TParentFont{}, InterruptedColor), Catalog);
		},
		E::InvalidValue, {}, false);

	CHECK(MetadataValueText(TMetadataValue{ TFontValue{ TExplicitFont{ L"Exact", 577, 400, false, false, false } } }) ==
		L"Exact; 9.015625 pt; weight 400");
	CHECK(MetadataValueText(TMetadataValue{ TColorValue{ TRgbColor{ 0xAB, 0xCD, 0xEF } } }) == L"#ABCDEF");
	const auto Opaque =
		R"({"version":10,"root":{"class":"TForm","name":"Root","parent":null,"properties":{},"events":{},"components":[{"class":"MissingStyle","name":"Unknown","properties":{"Font": { "kind" : "future", "heightPx": 17 },"BackgroundColor": { "kind": "rgb", "value": "not-a-color" }},"events":{},"components":[]} ]},"zOrder":{"Root":[]}})";
	auto Unknown = ReadForm(Opaque, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown);
	const auto Preserved = WriteForm(Unknown, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown);
	CHECK(Preserved.find(R"({ "kind" : "future", "heightPx": 17 })") != std::string::npos);
	CHECK(Preserved.find(R"({ "kind": "rgb", "value": "not-a-color" })") != std::string::npos);
	CHECK(DclTests::PresentationValues::Constructions == 0);
	std::printf("PRESENTATION_VALUE_CODEC roundtrips=%u strict_font=1 named_colors=12 rgb_canonical=1 opaque_bytes=1 factories=0\n", Roundtrips);
}
