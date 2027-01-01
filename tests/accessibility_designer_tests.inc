void AccessibleTextDesignerEditor()
{
	using C = Detail::TAccessibleTextDialogAccess;
	TAccessibleTextModalActorScope Guard;
	TFixture F;
	auto& Shell = *F.Shell;
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::New);
	const auto Root = F.Root();
	auto Setup = F.Session().BeginEdit("Accessible text editor fixture");
	const auto A = Setup.Insert("TLabel", Root, Root, "AccessibleFirst", false);
	const auto B = Setup.Insert("TTextEdit", Root, Root, "AccessibleSecond", false,
		std::array{ TFormProperty{ "AccessibleName", TFormAccessibleText{ TFormExplicitAccessibleText{ "" } } } });
	Setup.SetResultSelection(std::array<std::string_view, 2>{ A, B });
	CHECK(F.Session().Commit(std::move(Setup)));
	Access::Settle(Shell);
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	CHECK(F.Row("AccessibleName").Mixed && F.Row("AccessibleName").Editor == TPropertyEditorKind::Dialog && !F.Row("AccessibleName").ReadOnly);
	const auto Roles = F.Choices("AccessibleRole");
	CHECK(std::ranges::find(Roles, L"Link", &TMetadataChoice::Label) != Roles.end());
	const auto Visibility = C::Visibility();
	C::Visibility(SW_HIDE);

	struct TRestore
	{
		int Visibility;

		~TRestore()
		{
			C::Opened(nullptr);
			C::Visibility(Visibility);
		}
	} Restore{ Visibility };

	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	C::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!C::Mode(D).GetSelectedIndex() && !C::Ok(D).GetEnabled());
			NativeSendMessage(C::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:AccessibleName") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(!C::ActorArmed());
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	C::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			C::Mode(D).SetSelectedIndex(1);
			C::Refresh(D);
			CHECK(C::Text(D).GetEditText().empty() && C::Ok(D).GetEnabled());
			NativeSendMessage(C::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:AccessibleName") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(!C::ActorArmed());
	const auto Accepted = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == History + 1);
	for (const auto& Id : { A, B })
		CHECK(std::get<TFormAccessibleText>(Value(Node(Accepted.GetDocument(), Id), "AccessibleName")) ==
			TFormAccessibleText{ TFormExplicitAccessibleText{ "" } });
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	const auto Original = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	C::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			C::Mode(D).SetSelectedIndex(1);
			C::Text(D).SetText(L"Description\n\u2713");
			C::Refresh(D);
			NativeSendMessage(C::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:AccessibleDescription") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(!C::ActorArmed());
	const auto Description = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == Count + 1);
	for (const auto& Id : { A, B })
		CHECK(std::get<TFormAccessibleText>(Value(Node(Description.GetDocument(), Id), "AccessibleDescription")) ==
			TFormAccessibleText{ TFormExplicitAccessibleText{ "Description\n\xE2\x9C\x93" } });
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Description.GetDocument());
	const auto BeforeUnrelated = F.Snapshot();
	const auto UnrelatedHistory = F.Session().GetUndoCount();
	C::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			C::Mode(D).SetSelectedIndex(1);
			C::Text(D).SetText(L"Survives an unrelated geometry edit");
			C::Refresh(D);
			auto& Owner = dynamic_cast<TDesignerShell&>(*D.GetWindowOwnerReference().Get());
			auto& Session = Access::Session(Owner);
			const auto Target = Session.GetSelection().front();
			const auto Snapshot = Session.GetSnapshot();
			auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Node(Snapshot.GetDocument(), Target), "Geometry")));
			Geometry.Position.X += 8;
			auto Edit = Session.BeginEdit("Unrelated geometry while accessible text is open");
			Edit.SetProperties(Target, std::array{ TFormProperty{ "Geometry", TControlGeometry{ Geometry } } });
			CHECK(Session.Commit(std::move(Edit)));
			Access::Settle(Owner);
			CHECK(D.GetDialogActive() && RequireComponent<TPropertyGrid>(Owner, "PropertiesGrid").HasPendingEdit());
			NativeSendMessage(C::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:AccessibleName") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(!C::ActorArmed());
	const auto Survived = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == UnrelatedHistory + 2);
	for (const auto& Id : { A, B })
		CHECK(std::get<TFormAccessibleText>(Value(Node(Survived.GetDocument(), Id), "AccessibleName")) ==
			TFormAccessibleText{ TFormExplicitAccessibleText{ "Survives an unrelated geometry edit" } });
	F.Click(K::Undo);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == BeforeUnrelated.GetDocument());
	F.Click(K::Redo);
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Survived.GetDocument());
	F.Click(K::Undo);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == BeforeUnrelated.GetDocument());
	const auto BeforeRole = F.Snapshot();
	const auto RoleHistory = F.Session().GetUndoCount();
	CHECK(Grid.SelectRow("property:AccessibleRole") && Grid.BeginEdit());
	const auto Choices = Grid.ResolveChoices("property:AccessibleRole");
	const auto At = std::find_if(Choices.begin(), Choices.end(),
		[](const auto& Choice)
		{
			return Choice.Token == L"Table";
		});
	CHECK(At != Choices.end());
	if (At == Choices.end())
		throw TScenarioFailure{};
	auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	Combo.SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
	NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(Shell);
	CHECK(!Grid.HasPendingEdit() && F.Session().GetUndoCount() == RoleHistory + 1);
	const auto RoleAccepted = F.Snapshot();
	for (const auto& Id : { A, B })
		CHECK(std::get<TAccessibleRole>(Value(Node(RoleAccepted.GetDocument(), Id), "AccessibleRole")) == TAccessibleRole::Table);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == BeforeRole.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == RoleAccepted.GetDocument());
	const auto CorrelatedHistory = F.Session().GetUndoCount();
	C::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			auto& Owner = dynamic_cast<TDesignerShell&>(*D.GetWindowOwnerReference().Get());
			auto& Session = Access::Session(Owner);
			const auto Targets = Session.GetSelection();
			auto Edit = Session.BeginEdit("Change correlated accessible role");
			for (const auto& Id : Targets)
				Edit.SetProperties(Id, std::array{ TFormProperty{ "AccessibleRole", TAccessibleRole::Slider } });
			CHECK(Session.Commit(std::move(Edit)));
			Access::Settle(Owner);
			C::Refresh(D);
		});
	CHECK(Grid.SelectRow("property:AccessibleName") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(!C::ActorArmed());
	CHECK(F.Session().GetUndoCount() == CorrelatedHistory + 1);
	const auto Correlated = F.Snapshot();
	for (const auto& Id : { A, B })
	{
		CHECK(std::get<TAccessibleRole>(Value(Node(Correlated.GetDocument(), Id), "AccessibleRole")) == TAccessibleRole::Slider);
		CHECK(Value(Node(Correlated.GetDocument(), Id), "AccessibleName") == Value(Node(RoleAccepted.GetDocument(), Id), "AccessibleName"));
	}
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == RoleAccepted.GetDocument());
	CHECK(!F.App.GetLastException() && IsWindowEnabled(Shell.GetHandle()));
	std::puts(
		"ACCESSIBLE_TEXT_DESIGNER typed_multiple=1 auto_empty_mixed=1 cancel=1 single_history=1 exact_undo_redo=1 multiline=1 role_choice=1 correlated_stale=1 actor_consumed=1 unrelated_survives=1");
}
