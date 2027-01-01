void AccessibilityValuesCodec()
{
	using DclTests::AccessibilityValues::TAccessibleData;
	const std::array Types{ &TForm::StaticClass(), &TAccessibleData::StaticClass() };
	const TFormClassCatalog Catalog(Types);
	const auto Document = [&](TFormAccessibleText Text, TAccessibleRole Role)
	{
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = Ident(1);
		TFormNode Root;
		Root.Id = Data.Root;
		Root.Class = "TForm";
		Root.Name = "Accessible";
		Root.HasParent = true;
		Root.Components = { Ident(2) };
		Root.Properties = { { "Visible", false } };
		TFormNode Record;
		Record.Id = Ident(2);
		Record.Class = "TAccessibleData";
		Record.Name = "Data";
		Record.Properties = { { "Text", std::move(Text) }, { "Role", Role } };
		Data.Nodes.push_back(std::move(Root));
		Data.Nodes.push_back(std::move(Record));
		Data.ZOrder.emplace_back(Data.Root);
		return D;
	};
	const std::array<TFormAccessibleText, 4> Texts{ TAutomaticAccessibleText{}, TFormExplicitAccessibleText{ "" },
		TFormExplicitAccessibleText{ "Unicode \xe5\xad\x97 \xf0\x9f\x8c\x8d" }, TFormExplicitAccessibleText{ "Quote \" and line\n" } };
	for (const auto& Text : Texts)
	{
		for (unsigned I = 0; I <= static_cast<unsigned>(TAccessibleRole::ScrollBar); ++I)
		{
			const auto Role = static_cast<TAccessibleRole>(I);
			const auto D = Document(Text, Role);
			const auto Bytes = WriteForm(D, Catalog);
			auto Parsed = ReadForm(Bytes, Catalog);
			CHECK(Parsed == NormalizeForm(D, Catalog) && WriteForm(Parsed, Catalog) == Bytes);
			CHECK(std::get<TFormAccessibleText>(Property(Node(Parsed, Ident(2)), "Text").Value) == Text);
			CHECK(std::get<TAccessibleRole>(Property(Node(Parsed, Ident(2)), "Role").Value) == Role);
		}
	}
	const auto Sample = WriteForm(Document(TFormExplicitAccessibleText{ "" }, TAccessibleRole::Link), Catalog);
	CHECK(Sample.find("\"Text\": \"\"") != std::string::npos);
	const auto Invalid = [&](std::string_view Before, std::string_view After, E Code)
	{
		Error(
			[&]
			{
				ReadForm(Replace(Sample, Before, After), Catalog);
			},
			Code, {}, false);
	};
	Invalid("\"Text\": \"\"", "\"Text\": 1", E::InvalidType);
	Invalid("\"Role\": \"Link\"", "\"Role\": \"unknown\"", E::InvalidValue);
	Invalid("\"Role\": \"Link\"", "\"Role\": 0", E::InvalidType);
	Invalid("\"version\": 10", "\"version\": 5", E::UnsupportedVersion);
	Invalid("\"Text\": \"\"", "\"Text\": \"\\u0000\"", E::InvalidValue);
	const auto Auto = WriteForm(Document(TAutomaticAccessibleText{}, TAccessibleRole::Auto), Catalog);
	CHECK(Auto.find("\"Text\"") == std::string::npos && Auto.find("\"Role\"") == std::string::npos);
	const auto* TextProperty = TAccessibleData::StaticClass().FindProperty("Text");
	const auto* RoleProperty = TAccessibleData::StaticClass().FindProperty("Role");
	CHECK(TextProperty && RoleProperty);
	TextProperty->Validate(TAccessibleText{ TExplicitAccessibleText{ std::wstring(32767, L'x') } });
	TextProperty->Validate(TAccessibleText{ TExplicitAccessibleText{ std::wstring(32768, L'x') } });
	for (const auto& Bad : { std::wstring(1, L'\0'), std::wstring(1, wchar_t(0xd800)), std::wstring(1, wchar_t(0xdc00)) })
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				TextProperty->Validate(TAccessibleText{ TExplicitAccessibleText{ Bad } });
			}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			RoleProperty->Validate(static_cast<TAccessibleRole>(-1));
		}));
	unsigned Valueless = 0;

	std::printf("ACCESSIBILITY_VALUE_CODEC roles=27 texts=4 previous_schema_refused=1 valueless_refusals=%u\n", Valueless);
}
