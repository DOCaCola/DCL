void PopupCodec()
{
	const auto C = PopupFixture::Catalog();
	const auto D = NormalizeForm(PopupFixture::Document(true), C);
	CHECK(C.Find("TContextMenu") == &TContextMenu::StaticClass() && WriteForm(ReadForm(WriteForm(D, C), C), C) == WriteForm(D, C));
	auto WithClose = D;
	Node(WithClose, PopupFixture::Menu).Events.push_back({ "OnClose", "PopupClosed" });
	const auto Serialized = WriteForm(WithClose, C);
	const auto Bound = ReadForm(Serialized, C);
	const auto& Nodes = Bound.GetData().Nodes;
	const auto Shared = std::ranges::find(Nodes, "SharedPopup", &TFormNode::Name);
	CHECK((Shared != Nodes.end() && Shared->Events == std::vector<TFormEvent>{ { "OnClose", "PopupClosed" }, { "OnOpening", "PopupOpening" } }));
	CHECK(WriteForm(Bound, C) == Serialized);
	const auto Refuse = [&](auto Change)
	{
		auto B = D;
		Change(B);
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(B, C);
			}));
	};
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, ToolbarFixture::Button), "ContextMenu").Value = TDocumentReference(MenuFixture::Menu);
		});
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, ToolbarFixture::Local), "Style").Value = std::int64_t{ 0 };
		});
	Refuse(
		[&](auto& B)
		{
			Property(Node(B, B.GetData().Root), "ActionList").Value = TDocumentReference{};
		});
	Refuse(
		[&](auto& B)
		{
			Node(B, PopupFixture::Menu).Components.push_back(ToolbarFixture::Button);
		});
	auto Null = D;
	Property(Node(Null, ToolbarFixture::Local), "DropDownMenu").Value = TDocumentReference{};
	CHECK(WriteForm(ReadForm(WriteForm(Null, C), C), C) == WriteForm(Null, C));
	const auto& P = Node(const_cast<TFormDocument&>(D), PopupFixture::Menu);
	CHECK(P.Components == std::vector<std::string>({ PopupFixture::Local, PopupFixture::Separator, PopupFixture::Submenu }) && P.Events.size() == 1);
}
