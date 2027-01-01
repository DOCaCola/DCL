void DesignerNotebook()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TNotebook");
	F.Pointer(F.Root(), 8, 8);
	Access::Settle(Shell);
	const auto Book = Access::Selected(Shell);
	const auto& Orders = F.Snapshot().GetDocument().GetData().ZOrder;
	const auto First = std::ranges::find(Orders, Book, &TFormZOrder::Container)->Children.front();
	F.Click(K::AddPage);
	const auto Second = Access::Selected(Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Second).Class == "TPage");
	F.Select(First);
	CHECK(Access::Preview(Shell).GetReference<TPageControl>(Book).Get()->GetActivePage().Get() ==
		Access::Preview(Shell).GetReference<TTabSheet>(First).Get());
	F.Select(Book);
	F.Type("PageIndex", L"1");
	F.Commit();
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Book), "ActivePage")).Id == Second);
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TTabControl");
	F.Pointer(F.Root(), 240, 16);
	Access::Settle(Shell);
	const auto Tabs = Access::Selected(Shell);
	const TStringList Labels(std::array<std::wstring_view, 2>{ L"First", L"Second" });
	F.Items(Labels, "Tabs");
	F.Type("TabIndex", L"1");
	F.Commit();
	const auto Path = Directory / L"notebook.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(Access::Preview(Shell).GetReference<TNotebook>(Book).Get()->GetPageIndex() == 1);
	const auto& TabNode = Node(F.Snapshot().GetDocument(), Tabs);
	CHECK(std::get<TFormStringList>(Value(TabNode, "Tabs")) == TFormStringList(std::array<std::string_view, 2>{ "First", "Second" }));
	CHECK(std::get<std::int64_t>(Value(TabNode, "TabIndex")) == 1);
}

void DesignerCards()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TCardPanel");
	F.Pointer(F.Root(), 8, 8);
	Access::Settle(Shell);
	const auto Panel = Access::Selected(Shell);
	F.Click(K::AddPage);
	const auto Second = Access::Selected(Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Second).Class == "TCard");
	CHECK(Access::Preview(Shell).GetReference<TCardPanel>(Panel).Get()->ActiveCard.Get() == Access::Preview(Shell).GetReference<TCard>(Second).Get());
	F.Click(K::SetActivePage);
	F.Select(Panel);
	CHECK(!F.Row("ActiveCard").ReadOnly && F.Choices("ActiveCard").size() == 3);
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Panel), "ActiveCard")).Id == Second);
}

void DesignerClassicBook()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TTabbedNotebook");
	F.Pointer(F.Root(), 8, 8);
	Access::Settle(Shell);
	const auto Book = Access::Selected(Shell);
	CHECK(Access::Preview(Shell).GetReference<TNotebook>(Book).Get()->GetPageCount() == 1);
	F.Type("TabsPerRow", L"4");
	F.Commit();
	F.Click(K::AddPage);
	CHECK(Node(F.Snapshot().GetDocument(), Access::Selected(Shell)).Class == "TPage");
	F.Select(Book);
	CHECK(F.Row("TabsPerRow").Value == L"4" && !F.Row("TabFont").ReadOnly);
}
