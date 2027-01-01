void FontDesignerEditor()
{
	using FontAccess = Detail::TFontEditorDialogAccess;
	TFontModalActorScope Guard("designer_property_grid");
	TFixture F;
	auto& Shell = *F.Shell;
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::New);
	CHECK(!Access::QuestionPending(Shell) && Access::Path(Shell).empty() && F.Snapshot().GetDocument().GetData().Nodes.size() == 1 &&
		F.Session().IsContentModified() && F.Session().GetUndoCount() == 0 && F.Session().GetRedoCount() == 0);
	const auto Root = F.Root();
	const TFontValue First = TExplicitFont{ L"Segoe UI", 576, 400, false, false, false };
	const TFontValue Second = TExplicitFont{ L"Segoe UI", 768, 700, false, false, false };
	auto Setup = F.Session().BeginEdit("Font editor fixture");
	Setup.SetProperties(Root, std::array{ TFormProperty{ "Font", First } });
	const auto Left = Setup.Insert("TPanel", Root, Root, "FontLeft", false,
		std::array{ TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 160 } } }, TFormProperty{ "Font", First } });
	const auto Right = Setup.Insert("TPanel", Root, Root, "FontRight", false,
		std::array{ TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 220, 0 }, 200, 160 } } }, TFormProperty{ "Font", Second } });
	const std::array ButtonGeometry{ TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 8, 8 }, 120, 40 } } } };
	const auto A = Setup.Insert("TButton", Root, Left, "FontFirst", false, ButtonGeometry);
	const auto B = Setup.Insert("TButton", Root, Right, "FontSecond", false, ButtonGeometry);
	Setup.SetResultSelection(std::array<std::string_view, 2>{ A, B });
	CHECK(F.Session().Commit(std::move(Setup)));
	Access::Settle(Shell);
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	CHECK(F.Row("Font").Editor == TPropertyEditorKind::Dialog && !F.Row("Font").ReadOnly && !F.Row("Font").Mixed);
	const auto Visibility = FontAccess::Visibility();
	FontAccess::Visibility(SW_HIDE);

	struct TRestore
	{
		int Value;

		~TRestore()
		{
			FontAccess::Opened(nullptr);
			FontAccess::Visibility(Value);
		}
	} Restore{ Visibility };

	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	FontAccess::Opened(+[](TFontEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(FontAccess::Mode(D).GetItemIndex() == 0);
			CHECK(!FontAccess::Preview(D).GetVisible() && FontAccess::Realized(D).find(L"varies") != std::wstring_view::npos);
			CHECK(!IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
			NativeSendMessage(FontAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:Font") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	FontAccess::Opened(+[](TFontEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(FontAccess::Mode(D).GetItemIndex() == 0 && FontAccess::Italic(D).GetState() == TCheckBoxState::Grayed);
			CHECK(!FontAccess::Italic(D).GetEnabled() && !FontAccess::Preview(D).GetVisible());
			NativeSendMessage(D.GetHandle(), WM_COMMAND, IDOK, 0);
		});
	CHECK(Grid.SelectRow("property:Font") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	const TFontValue StyleFirst = TExplicitFont{ L"Segoe UI", 576, 537, false, false, false };
	const TFontValue StyleSecond = TExplicitFont{ L"Segoe UI", 576, 537, true, false, false };
	const TFontValue Chosen = TExplicitFont{ L"Segoe UI", 576, 537, true, false, false };
	auto Mixed = F.Session().BeginEdit("Mixed requested font styles");
	Mixed.SetProperties(A, std::array{ TFormProperty{ "Font", StyleFirst } });
	Mixed.SetProperties(B, std::array{ TFormProperty{ "Font", StyleSecond } });
	CHECK(F.Session().Commit(std::move(Mixed)));
	F.Session().Select(std::array<std::string_view, 2>{ A, B });
	Access::Settle(Shell);
	CHECK(F.Row("Font").Mixed);
	const auto Original = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	FontAccess::Opened(+[](TFontEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!FontAccess::Mode(D).GetItemIndex() && FontAccess::Italic(D).GetState() == TCheckBoxState::Grayed &&
				FontAccess::Underline(D).GetState() == TCheckBoxState::Unchecked && FontAccess::Bold(D).GetState() == TCheckBoxState::Unchecked);
			NativeSendMessage(D.GetHandle(), WM_COMMAND, IDCANCEL, 0);
		});
	CHECK(Grid.SelectRow("property:Font") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && F.Session().GetUndoCount() == Count);
	FontAccess::Opened(+[](TFontEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!FontAccess::Mode(D).GetItemIndex() && !FontAccess::Ok(D).GetEnabled());
			FontAccess::Mode(D).SetItemIndex(2);
			FontAccess::Family(D).SetText(L"Segoe UI");
			FontAccess::Size(D).SetText(L"9");
			FontAccess::Weight(D).SetText(L"537");
			FontAccess::Refresh(D);
			CHECK(!FontAccess::Ok(D).GetEnabled());
			NativeSendMessage(D.GetHandle(), WM_COMMAND, IDOK, 0);
			CHECK(D.GetDialogActive());
			NativeSendMessage(FontAccess::Italic(D).GetHandle(), BM_CLICK, 0, 0);
			CHECK(FontAccess::Ok(D).GetEnabled() && FontAccess::Italic(D).GetState() == TCheckBoxState::Checked);
			NativeSendMessage(FontAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:Font") && Grid.BeginEdit());
	Access::Settle(Shell);
	const auto Accepted = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == Count + 1);
	for (const auto& Id : { A, B })
		CHECK(std::get<TFontValue>(Value(Node(Accepted.GetDocument(), Id), "Font")) == Chosen);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Select(A);
	Access::Settle(Shell);
	const auto Single = F.Snapshot();
	const auto SingleCount = F.Session().GetUndoCount();
	FontAccess::Opened(+[](TFontEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(FontAccess::Mode(D).GetItemIndex() == 2 && FontAccess::Preview(D).GetVisible());
			NativeSendMessage(FontAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:Font") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(F.Snapshot().GetDocument() == Single.GetDocument() && F.Session().GetUndoCount() == SingleCount);
	FontAccess::Opened(+[](TFontEditorDialog& D)
		{
			TModalCompletion Completion(D);
			auto& Shell = dynamic_cast<TDesignerShell&>(*D.GetWindowOwnerReference().Get());
			auto& Session = Access::Session(Shell);
			const std::array<std::string_view, 1> Root{ Session.GetSnapshot().GetDocument().GetData().Root };
			Session.Select(Root);
			Access::Settle(Shell);
			CHECK(FontAccess::Aborted(D) && !FontAccess::PinnedCurrent(D));
		});
	CHECK(Grid.SelectRow("property:Font") && Grid.BeginEdit());
	Access::Settle(Shell);
	CHECK(!FontAccess::ActorArmed() && !Shell.GetDialogActive() && !Grid.HasPendingEdit() && F.Snapshot().GetDocument() == Single.GetDocument() &&
		F.Session().GetUndoCount() == SingleCount);
	const auto File = Directory / L"font-editor-roundtrip.dclForm";
	Fs::remove(File);
	F.Path(File);
	F.Click(K::SaveAs);
	CHECK(Access::Path(Shell) == Fs::absolute(File) && !F.Session().IsContentModified());
	CHECK(ReadFormFile(File, Catalog()) == Single.GetDocument());
	F.Click(K::New);
	Open(F, File);
	CHECK(F.Snapshot().GetDocument() == Single.GetDocument());
	CHECK(!F.App.GetLastException() && Access::DeferredTotal(Shell) == F.DeferredOnEntry);
	std::printf(
		"FONT_DESIGNER_EDITOR single_cancel=1 varying_parent=1 mixed_unspecified=1 typed_multi_accept=1 one_history=1 exact_undo_redo=1 stale_selection_abort=1 save_open=1 hidden_modals=1\n");
}
