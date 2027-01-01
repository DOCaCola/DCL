void ColorDesignerEditor()
{
	using C = Detail::TColorEditorDialogAccess;
	TColorModalActorScope Guard;
	TFixture F;
	auto& Shell = *F.Shell;
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::New);
	const auto Root = F.Root();
	auto Setup = F.Session().BeginEdit("Color editor fixture");
	const auto Left =
		Setup.Insert("TPanel", Root, Root, "ColorLeft", false, std::array{ TFormProperty{ "BackgroundColor", TColorValue{ TSystemColor::Window } } });
	const auto Right = Setup.Insert(
		"TPanel", Root, Root, "ColorRight", false, std::array{ TFormProperty{ "BackgroundColor", TColorValue{ TSystemColor::Window } } });
	const auto A =
		Setup.Insert("TLabel", Root, Left, "ColorFirst", false, std::array{ TFormProperty{ "BackgroundColor", TColorValue{ TParentColor{} } } });
	const auto B =
		Setup.Insert("TTextEdit", Root, Right, "ColorSecond", false, std::array{ TFormProperty{ "BackgroundColor", TColorValue{ TParentColor{} } } });
	Setup.SetResultSelection(std::array<std::string_view, 2>{ A, B });
	CHECK(F.Session().Commit(std::move(Setup)));
	Access::Settle(Shell);
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	CHECK(F.Row("BackgroundColor").Editor == TPropertyEditorKind::Dialog && !F.Row("BackgroundColor").ReadOnly);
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
	C::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(C::Options(D).ParentColor == std::optional<TColorValue>{ TSystemColor::Window });
			CHECK(!C::Options(D).SemanticDefault && C::Mode(D).GetItemIndex() == 0);
			NativeSendMessage(C::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:BackgroundColor") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	auto Mixed = F.Session().BeginEdit("Mixed requested colors");
	Mixed.SetProperties(B, std::array{ TFormProperty{ "BackgroundColor", TColorValue{ TSystemColor::Highlight } } });
	Mixed.SetProperties(Right, std::array{ TFormProperty{ "BackgroundColor", TColorValue{ TSystemColor::ControlFace } } });
	CHECK(F.Session().Commit(std::move(Mixed)));
	F.Session().Select(std::array<std::string_view, 2>{ A, B });
	Access::Settle(Shell);
	CHECK(F.Row("BackgroundColor").Mixed);
	const auto Original = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	C::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!C::Mode(D).GetItemIndex() && !C::Ok(D).GetEnabled());
			C::Mode(D).SetItemIndex(2);
			C::Hex(D).SetText(L"#bad");
			C::Refresh(D);
			CHECK(!C::Ok(D).GetEnabled());
			NativeSendMessage(D.GetHandle(), WM_COMMAND, IDOK, 0);
			CHECK(D.GetDialogActive());
			NativeSendMessage(D.GetHandle(), WM_COMMAND, IDCANCEL, 0);
		});
	CHECK(Grid.SelectRow("property:BackgroundColor") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && F.Session().GetUndoCount() == Count);
	C::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!C::Options(D).ParentColor && !C::Options(D).SemanticDefault && !C::Mode(D).GetItemIndex());
			C::Mode(D).SetItemIndex(1);
			C::Role(D).SetSelectedIndex(static_cast<unsigned>(TSystemColor::InfoBackground));
			C::Refresh(D);
			NativeSendMessage(C::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:BackgroundColor") && Grid.BeginEdit());
	Access::Settle(Shell);
	const auto Accepted = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == Count + 1);
	for (const auto& Id : { A, B })
		CHECK(std::get<TColorValue>(Value(Node(Accepted.GetDocument(), Id), "BackgroundColor")) == TColorValue{ TSystemColor::InfoBackground });
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	CHECK(!F.App.GetLastException() && IsWindowEnabled(Shell.GetHandle()));
	std::puts(
		"COLOR_DESIGNER typed_multiple=1 parent_basis_independent=1 semantic_basis_independent=1 mixed_cancel=1 single_history=1 exact_undo_redo=1");
}
