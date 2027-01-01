struct TContentColorPairFixtureTag
{
};

void ContentColorPairWrite()
{
	using namespace Detail;
	TNativeFixtureLease<TContentColorPairFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& Parent = Root.Create<TPanel>();
	Parent.Parent = &Root;
	auto& Background = Root.Create<TLabel>();
	Background.Parent = &Parent;
	Background.BackgroundColor = TParentColor{};
	Background.TextColor = TSystemColor::InfoText;
	auto& Text = Root.Create<TTextEdit>();
	Text.Parent = &Parent;
	Text.BackgroundColor = TSystemColor::InfoBackground;
	Text.TextColor = TParentColor{};
	auto& Both = Root.Create<TLabel>();
	Both.Parent = &Parent;
	Both.BackgroundColor = TParentColor{};
	Both.TextColor = TParentColor{};
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const TColorValue NextBackground = TRgbColor{ 13, 47, 89 }, NextText = TRgbColor{ 101, 139, 173 };
	const auto& Type = TPanel::StaticClass();
	auto Pair = Type.PrepareEdit(
		Parent, std::array{ TPropertyAssignment{ "BackgroundColor", NextBackground }, TPropertyAssignment{ "TextColor", NextText } });
	CHECK(Pair.HasChanges() && Pair.IsCurrent());
	Pair.Apply();
	CHECK(Pair.WasPublished() && Parent.GetBackgroundColor() == NextBackground && Parent.GetTextColor() == NextText);
	const auto View = [](const TWinControl& C)
	{
		return TNativeContentTestAccess::View(C);
	};
	CHECK(View(Background)->ResolvedBackground == NextBackground && View(Background)->ResolvedText == TColorValue{ TSystemColor::InfoText });
	CHECK(View(Text)->ResolvedBackground == TColorValue{ TSystemColor::InfoBackground } && View(Text)->ResolvedText == NextText);
	CHECK(View(Both)->ResolvedBackground == NextBackground && View(Both)->ResolvedText == NextText);
	const auto TextView = View(Text);
	const TColorValue SingleBackground = TRgbColor{ 19, 53, 97 };
	auto Single = Type.PrepareEdit(Parent, std::array{ TPropertyAssignment{ "BackgroundColor", SingleBackground } });
	Single.Apply();
	CHECK(Parent.GetTextColor() == NextText && View(Text) == TextView && View(Background)->ResolvedBackground == SingleBackground);
	const auto BeforeParent = View(Parent), BeforeBackground = View(Background), BeforeText = View(Text), BeforeBoth = View(Both);
	const TColorValue FinalBackground = TRgbColor{ 31, 67, 107 }, FinalText = TRgbColor{ 127, 163, 199 };

	CHECK(!Fixture.App().GetLastException());
	std::puts("CONTENT_COLOR_PAIR prepared_group=1 two_channels=1 disjoint_dependencies=1 one_field_preserves_other=1");
}
