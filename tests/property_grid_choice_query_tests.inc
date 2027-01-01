class TGridChoiceSourceProbe final : public TComponent
{
public:
	explicit TGridChoiceSourceProbe(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	unsigned Queries = 0;
	std::vector<TMetadataChoice> Offered{ { L"(none)", L"" }, { L"One", L"one" } };

	static std::vector<TMetadataChoice> Query(TComponent& Receiver, std::string_view Key)
	{
		auto& Source = static_cast<TGridChoiceSourceProbe&>(Receiver);
		CHECK(Key == "reference");
		++Source.Queries;
		return Source.Offered;
	}
};

void GridChoiceQueries()
{
	const auto Before = Failures;
	TFixture F;
	auto& Grid = F.Add<TPropertyGrid>();
	auto& Source = F.Form->Create<TGridChoiceSourceProbe>();
	Grid.SetPropertySort(TPropertySort::Unsorted);
	Detail::TPropertyGridChoicesAccess::SetSource(Grid, Source, TGridChoiceSourceProbe::Query);
	TPropertyGridRow Reference;
	Reference.Key = "reference";
	Reference.Name = L"Reference";
	Reference.Editor = TPropertyEditorKind::Reference;
	Reference.Value = L"(none)";
	TPropertyGridRow Flag;
	Flag.Key = "flag";
	Flag.Name = L"Flag";
	Flag.Value = L"false";
	Flag.Editor = TPropertyEditorKind::Choice;
	Flag.Choices = { { L"false", L"false" }, { L"true", L"true" } };
	Grid.SetRows(std::array{ Reference, Flag });
	F.Realize();
	CHECK(Source.Queries == 0 && Grid.FindRow("reference")->Choices.empty());
	CHECK(Grid.FindRow("flag")->Choices == Flag.Choices && Grid.ResolveChoices("flag") == Flag.Choices && Source.Queries == 0);
	CHECK(Grid.SelectRow("flag") && Grid.BeginEdit());
	dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl()).SetSelectedIndex(1);
	CHECK(Grid.AcceptEdit() && Grid.FindRow("flag")->Value == L"true" && Source.Queries == 0);
	const auto First = Grid.ResolveChoices("reference");
	CHECK(First == Source.Offered && Source.Queries == 1);
	Source.Offered.push_back({ L"Two", L"two" });
	CHECK(Grid.ResolveChoices("reference") == Source.Offered && Source.Queries == 2 && First.size() == 2);
	CHECK(Grid.SelectRow("reference") && Grid.BeginEdit() && Source.Queries == 3);
	CHECK(dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl()).GetItems().GetCount() == Source.Offered.size());
	dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl()).SetSelectedIndex(2);
	Source.Offered.pop_back();
	CHECK(!Grid.AcceptEdit() && Grid.HasPendingEdit() && Grid.FindRow("reference")->ChoiceToken.empty());
	CHECK(Grid.GetError().find(L"changed") != std::wstring_view::npos);
	Grid.CancelEdit();
	F.Form->Erase(Source);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)Grid.ResolveChoices("reference");
		}));
	bool Expired = false;
	try
	{
		(void)Grid.BeginEdit();
	}
	catch (const std::logic_error& Error)
	{
		Expired = std::string_view(Error.what()).find("expired") != std::string_view::npos;
	}
	CHECK(Expired && !Grid.HasPendingEdit());
	CHECK(!F.App.GetLastException());
	if (Failures == Before)
		std::puts("GRID_CHOICE_QUERIES no_render_query=1 static_rows=1 fresh_query=1 editor_snapshot=1 stale_refused=1 expired_visible=1");
}
