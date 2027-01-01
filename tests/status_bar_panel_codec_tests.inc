void StatusBarPanelCodec()
{
	const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TStatusBar::StaticClass() };
	const TFormClassCatalog Catalog(Types);
	TFormDocument Document;
	auto& Data = Document.GetData();
	Data.Root = Ident(1);
	TFormNode Root;
	Root.Id = Data.Root;
	Root.Class = "TForm";
	Root.Name = "Form";
	Root.HasParent = true;
	Root.Components = { Ident(2) };
	TFormNode Status;
	Status.Id = Ident(2);
	Status.Class = "TStatusBar";
	Status.Name = "Status";
	Status.HasParent = true;
	Status.Parent = TDocumentReference(Root.Id);
	const TFormStatusBarPanelCollection Panels(std::array{ TFormStatusBarPanel{ "Ready", 120, TStatusBarPanelKind::Normal },
		TFormStatusBarPanel{ "\xF0\x9F\x98\x80\tDetails", -1, TStatusBarPanelKind::Warning } });
	Status.Properties = { { "Panels", Panels } };
	Data.Nodes = { Root, Status };
	Data.ZOrder.emplace_back(Root.Id).Children.push_back(Status.Id);
	Data.ZOrder.emplace_back(Status.Id);
	const auto Normalized = NormalizeForm(Document, Catalog);
	const auto Bytes = WriteForm(Normalized, Catalog);
	CHECK(ReadForm(Bytes, Catalog) == Normalized);
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Replace(Bytes, "\"width\": 120", "\"extent\": 120"), Catalog);
		}));
	CHECK(Bytes.find("\"text\"") != std::string::npos && Bytes.find("\"width\"") != std::string::npos && Bytes.find("\"kind\"") != std::string::npos);
	const auto& Values = Normalized.GetData().Nodes[1].Properties;
	CHECK(std::none_of(Values.begin(), Values.end(),
		[](const auto& P)
		{
			return P.Name == "Caption";
		}));
	auto Default = Document;
	Default.GetData().Nodes[1].Properties.clear();
	Default = NormalizeForm(Default, Catalog);
	const auto DefaultPanels = std::find_if(Default.GetData().Nodes[1].Properties.begin(), Default.GetData().Nodes[1].Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Panels";
		});
	CHECK(DefaultPanels != Default.GetData().Nodes[1].Properties.end() &&
		std::get<TFormStatusBarPanelCollection>(DefaultPanels->Value) == TFormStatusBarPanelCollection{});
	auto Caption = Document;
	Caption.GetData().Nodes[1].Properties.emplace_back("Caption", std::string("inert"));
	Error(
		[&]
		{
			NormalizeForm(Caption, Catalog);
		},
		E::UnknownProperty, {}, false);
	const auto InvalidCaption = Replace(Bytes, "\"Panels\":", "\"Caption\":\"inert\",\"Panels\":");
	Error(
		[&]
		{
			ReadForm(InvalidCaption, Catalog);
		},
		E::UnknownProperty, {}, false);
	CHECK(Factories == 0);
	for (const auto Replacement : std::array<std::string_view, 9>{ "\"width\":-2", "\"width\":2147483648", "\"width\":false", "\"width\":1.5",
			 "\"width\":null", "\"width\":\"120\"", "\"width\":[]", "\"width\":120,\"extra\":0", "\"width\":120,\"width\":120" })
		CHECK(Throws<TFormError>(
			[&]
			{
				ReadForm(Replace(Bytes, "\"width\": 120", Replacement), Catalog);
			}));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Replace(Bytes, "\"kind\": \"Warning\"", "\"kind\":4"), Catalog);
		}));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Replace(Bytes, "\"width\": 120", "\"width\":-1"), Catalog);
		}));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Replace(Bytes, "\"text\": \"Ready\"", "\"text\":\"line\\nline\""), Catalog);
		}));
	auto Limits = TFormLimits{};
	Limits.ContainerEntries = 1;
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Bytes, Catalog, Limits);
		}));
	CHECK(Throws<std::out_of_range>(
		[]
		{
			TStatusBarPanelCollection Empty(std::span<const TStatusBarPanel>{});
		}));
	CHECK(Throws<std::out_of_range>(
		[]
		{
			TStatusBarPanelCollection Overflow(std::array{ TStatusBarPanel{ L"", INT_MAX }, TStatusBarPanel{ L"", 1 } });
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			TStatusBarPanelCollection Bad(std::array{ TStatusBarPanel{ L"", 0, static_cast<TStatusBarPanelKind>(4) } });
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			TStatusBarPanelCollection Bad(std::array{ TStatusBarPanel{ std::wstring(1, L'\xd800'), -1 } });
		}));
	TStatusBarPanelCollection Value(std::array{ TStatusBarPanel{ L"shared\ttext", -1 } });
	const auto Copy = Value;
	const auto Moved = std::move(Value);
	CHECK(Value == Copy && Moved == Copy && Value.GetCount() == 1);
	std::printf(
		"STATUS_CODEC strict_format=3 caption_refused_before_construction=1 factories=%u actual_capture_fragment_generator_inspector_deferred=Stage2\n",
		Factories);
}
