void DesignerTextControls()
{
	TFixture F;
	const auto Place = [&](const char* Class, int X)
	{
		F.Select(F.Root());
		DesignerToolboxInput(*F.Shell, Class);
		F.Pointer(F.Root(), X, 30);
		Access::Settle(*F.Shell);
		const auto Id = Access::Selected(*F.Shell);
		CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Class);
		return Id;
	};
	const auto Link = Place("TLinkLabel", 10);
	const std::wstring Markup = L"<a id=\"help\">Help</a>";
	F.Type("Caption", Markup);
	F.Commit();
	F.Type("OnLinkClick", L"ShowHelp");
	F.Commit();
	const auto LinkSnapshot = F.Snapshot();
	const auto& LinkNode = Node(LinkSnapshot.GetDocument(), Link);
	CHECK(std::get<std::string>(Value(LinkNode, "Caption")) == R"(<a id="help">Help</a>)");
	CHECK(std::ranges::find(LinkNode.Events, TFormEvent{ "OnLinkClick", "ShowHelp" }) != LinkNode.Events.end());
	const auto Edit = Place("TRichEdit", 180);
	const TStringList Lines(std::array<std::wstring_view, 2>{ L"{\\rtf1 literal}", L"Second paragraph" });
	F.Items(Lines, "Lines");
	const auto Original = F.Snapshot();
	const TFormStringList Stored(std::array<std::string_view, 2>{ R"({\rtf1 literal})", "Second paragraph" });
	CHECK(std::get<TFormStringList>(Value(Node(Original.GetDocument(), Edit), "Lines")) == Stored);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() != Original.GetDocument());
	F.Click(K::Redo);
	const auto Path = Directory / L"text-controls.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && !F.App.GetLastException());
}
