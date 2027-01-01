void DesignerLayoutSpacing()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::New);
	const auto Root = F.Root();
	auto Setup = F.Session().BeginEdit("Add aligned button");
	const auto Button = Setup.Insert("TButton", Root, Root, "PaddedButton", false,
		std::array{ TFormProperty{ "Align", static_cast<std::int64_t>(TAlign::Client) }, TFormProperty{ "AlignWithMargins", true } });
	CHECK(F.Session().Commit(std::move(Setup)));
	Access::Settle(Shell);
	const auto SetMember = [&](const auto& Id, const char* Member, const wchar_t* Text)
	{
		F.Select(Id);
		F.Type(Member, Text);
		F.Commit();
		Access::Settle(Shell);
	};
	SetMember(Root, "Padding.left", L"12");
	SetMember(Button, "Margins.left", L"7");
	const auto& Preview = *Access::Preview(Shell).GetReference<TButton>(Button).Get();
	const auto Dpi = *Preview.GetWindowDpi();
	const int Left = LogicalToPixels(TLogicalSize{ 12, 0 }, Dpi).Width + LogicalToPixels(TLogicalSize{ 7, 0 }, Dpi).Width;
	CHECK(Preview.GetNativeBounds()->Left == Left);
	const auto Snapshot = F.Snapshot();
	const auto& Doc = Snapshot.GetDocument();
	CHECK((std::get<TInsets>(Value(Node(Doc, Root), "Padding")) == TInsets{ 12, 0, 0, 0 }));
	CHECK((std::get<TInsets>(Value(Node(Doc, Button), "Margins")) == TInsets{ 7, 3, 3, 3 }));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() != Doc);
	F.Click(K::Redo);
	auto Anchored = F.Session().BeginEdit("Resize parent with an anchored child");
	const auto Parent = Anchored.Insert("TPanel", Root, Root, "AnchorHost", false,
		std::array{ TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 80 } } } });
	const auto Child = Anchored.Insert("TPanel", Root, Parent, "AnchoredChild", false,
		std::array{
			TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 12, 8 }, 35, 20 } } }, TFormProperty{ "Anchors", std::int64_t{ 6 } } });
	Anchored.SetProperties(Parent, std::array{ TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 80 } } } });
	CHECK(F.Session().Commit(std::move(Anchored)));
	Access::Settle(Shell);
	const auto Resized = F.Snapshot();
	const auto& ChildGeometry = std::get<TControlGeometry>(Value(Node(Resized.GetDocument(), Child), "Geometry"));
	CHECK(std::get<TChildGeometry>(ChildGeometry).Position.X == 62);
	CHECK(Access::Preview(Shell).GetReference<TPanel>(Child).Get()->GetNativeBounds()->Left == LogicalToPixels(TLogicalPoint{ 62, 8 }, Dpi).X);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Doc);
	const auto Path = Directory / L"layout-spacing.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Doc && !F.App.GetLastException());
}
