void ToolbarCodec()
{
	const auto C = ToolbarFixture::Catalog();
	const auto D = NormalizeForm(ToolbarFixture::Document(true), C);
	const auto Bytes = WriteForm(D, C);
	CHECK(C.Find("TToolBar") == &TToolBar::StaticClass() && C.Find("TToolBarButton") == &TToolBarButton::StaticClass() &&
		WriteForm(ReadForm(Bytes, C), C) == Bytes);
	const auto& Bar = Node(const_cast<TFormDocument&>(D), ToolbarFixture::Bar);
	CHECK(std::get<TControlGeometry>(Property(const_cast<TFormNode&>(Bar), "Geometry").Value) ==
			TControlGeometry(TChildGeometry{ { 0, 0 }, 200, 34 }) &&
		std::get<std::int64_t>(Property(const_cast<TFormNode&>(Bar), "Align").Value) == 1);
	for (auto Align : { TAlign::Left, TAlign::Right, TAlign::Client })
	{
		auto Aligned = D;
		Property(Node(Aligned, ToolbarFixture::Bar), "Align").Value = static_cast<std::int64_t>(Align);
		auto Loaded = ReadForm(WriteForm(Aligned, C), C);
		auto& Nodes = Loaded.GetData().Nodes;
		const auto Found = std::ranges::find(Nodes, "Toolbar", &TFormNode::Name);
		CHECK(Found != Nodes.end() && std::get<std::int64_t>(Property(*Found, "Align").Value) == static_cast<std::int64_t>(Align));
	}
	const auto Refuse = [&](auto Change)
	{
		auto Bad = D;
		Change(Bad);
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(Bad, C);
			}));
	};
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, ToolbarFixture::Bound), "Style").Value = std::int64_t{ 5 };
		});
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, ToolbarFixture::Bar), "Align").Value = std::int64_t{ 6 };
		});
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, ToolbarFixture::Separator), "Caption").Value = std::string("conflict");
		});
	Refuse(
		[&](auto& B)
		{
			Node(B, ToolbarFixture::Separator).Events = { { "OnClick", "Click" } };
		});
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, B.GetData().Root), "ActionList").Value = TDocumentReference{};
		});
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, ToolbarFixture::Bound), "ImageIndex").Value = std::int64_t{ 3 };
		});
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, ToolbarFixture::Local), "Style").Value = std::int64_t{ 3 };
			Property(Node(B, ToolbarFixture::Bound), "Style").Value = std::int64_t{ 3 };
			Property(Node(B, ToolbarFixture::Local), "Checked").Value = true;
			Property(Node(B, ActionFixture::First), "Checked").Value = true;
		});
	auto Detached = D;
	Property(Node(Detached, ToolbarFixture::Bound), "Action").Value = TDocumentReference{};
	Property(Node(Detached, ToolbarFixture::Button), "Action").Value = TDocumentReference{};
	CHECK(WriteForm(ReadForm(WriteForm(Detached, C), C), C) == WriteForm(Detached, C));
}
