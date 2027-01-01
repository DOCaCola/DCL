void SplitterDesignerReferences()
{
	const auto BeforeFailures = Failures;
	TFixture F;
	auto& S = *F.Shell;
	auto Edit = F.Session().BeginEdit("Multiple splitter references");
	const auto Host = Edit.Insert("TPanel", F.Root(), F.Root(), "Host", false);
	const auto A = Edit.Insert("TPanel", Host, Host, "EdgeA", false, std::array{ TFormProperty("Align", std::int64_t{ 3 }) });
	const auto B = Edit.Insert("TPanel", Host, Host, "EdgeB", false, std::array{ TFormProperty("Align", std::int64_t{ 3 }) });
	const auto X = Edit.Insert(
		"TSplitter", Host, Host, "First", false, std::array{ TFormProperty("Visible", false), TFormProperty("EdgePane", TDocumentReference(A)) });
	const auto Y = Edit.Insert(
		"TSplitter", Host, Host, "Second", false, std::array{ TFormProperty("Visible", false), TFormProperty("EdgePane", TDocumentReference(B)) });
	const auto Client = Edit.Insert("TPanel", Host, Host, "Client", false, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto Foreign = Edit.Insert("TPanel", F.Root(), F.Root(), "OtherParent", false);
	const auto Wrong = Edit.Insert("TPanel", Foreign, Foreign, "WrongParent", false, std::array{ TFormProperty("Align", std::int64_t{ 3 }) });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	const auto Original = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Session().Select(std::array<std::string_view, 2>{ X, Y });
	Access::Settle(S);
	CHECK(F.Row("EdgePane").Mixed && F.Choices("EdgePane").size() == 3 && F.Choices("ClientPane").size() == 2);
	std::vector<std::wstring> Tokens;
	for (const auto& C : F.Choices("EdgePane"))
		Tokens.push_back(C.Token);
	const auto Wide = [](std::string_view V)
	{
		return std::wstring(V.begin(), V.end());
	};
	CHECK(std::find(Tokens.begin(), Tokens.end(), L"") != Tokens.end() && std::find(Tokens.begin(), Tokens.end(), Wide(A)) != Tokens.end() &&
		std::find(Tokens.begin(), Tokens.end(), Wide(B)) != Tokens.end() && std::find(Tokens.begin(), Tokens.end(), Wide(X)) == Tokens.end() &&
		std::find(Tokens.begin(), Tokens.end(), Wide(Y)) == Tokens.end() && std::find(Tokens.begin(), Tokens.end(), Wide(Wrong)) == Tokens.end());
	SplitterChoose(F, "EdgePane", A);
	CHECK(F.Session().GetUndoCount() == History + 1 && !F.Row("EdgePane").Mixed);
	for (const auto& Id : { X, Y })
		CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Id), "EdgePane")).Id == A);
	SplitterChoose(F, "EdgePane", A);
	CHECK(F.Session().GetUndoCount() == History + 1);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	F.Click(K::Redo);
	SplitterChoose(F, "ClientPane", Client);
	CHECK(F.Session().GetUndoCount() == History + 2);
	for (const auto& Id : { X, Y })
		CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Id), "ClientPane")).Id == Client);
	SplitterChoose(F, "EdgePane", {});
	CHECK(F.Session().GetUndoCount() == History + 3);
	CHECK(!F.Row("EdgePane").Mixed && F.Row("EdgePane").ChoiceToken.empty());
	F.Click(K::Undo);
	CHECK(!F.Row("EdgePane").Mixed && F.Row("EdgePane").ChoiceToken == Wide(A));
	F.Session().Select(std::array<std::string_view, 2>{ X, A });
	Access::Settle(S);
	CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:EdgePane") && F.Choices("Align").size() == 4);
	CHECK(!F.App.GetLastException());
	if (Failures != BeforeFailures)
		throw TScenarioFailure{};
	std::printf(
		"7M_DESIGN_REFERENCES genuine_two_positive_intersection=1 self_foreign_excluded=1 mixed_atomic_accept=1 no_op_no_history=1 exact_undo=1 explicit_clear=1\n");
}
