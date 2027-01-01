std::function<void(TFileFiltersDialog&)> DesignerFiltersActor;
unsigned DesignerFiltersCalls = 0;

void DesignerFiltersOpened(TFileFiltersDialog& D)
{
	TModalCompletion Completion(D);
	++DesignerFiltersCalls;
	const auto Actor = DesignerFiltersActor;
	Actor(D);
}

void FileDialogDesignerWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	const int OldVisibility = FilterAccess::Visibility();
	FilterAccess::Visibility(SW_HIDE);

	struct TReset
	{
		int Visibility;

		~TReset()
		{
			FilterAccess::Visibility(Visibility);
			FilterAccess::Opened(nullptr);
			DesignerFiltersActor = {};
		}
	} Reset{ OldVisibility };

	const auto& Catalog = Access::Catalog(S);

	for (const auto Name : { "TFileOpenDialog", "TFileSaveDialog" })
	{
		const auto& E = Catalog.Find(Name);
		FILTER_CHECK(E.IsPlaceable() && E.TrayItem && !E.IsVisual() && E.Type->CanConstruct());
		DesignerToolboxInput(S, Name);
		DesignerTrayBackgroundInput(S);
		Access::Settle(S);
		FILTER_CHECK(Node(F.Snapshot().GetDocument(), Access::Selected(S)).Class == Name);
	}
	std::string Open, Save;
	for (const auto& N : F.Snapshot().GetDocument().GetData().Nodes)
	{
		if (N.Class == "TFileOpenDialog")
			Open = N.Id;
		if (N.Class == "TFileSaveDialog")
			Save = N.Id;
	}
	FILTER_CHECK(!Open.empty() && !Save.empty() && Open != Save);
	F.Select(Open);
	FILTER_CHECK(F.Row("Filters").Editor == TPropertyEditorKind::Dialog && !F.Row("Filters").ReadOnly);
	FILTER_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Parent"));
	FILTER_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Geometry"));
	FILTER_CHECK(F.Control<TPropertyGrid>("EventsGrid").GetRowCount() == 0);
	const auto Live = Access::Preview(S).GetReference<TFileOpenDialog>(Open);
	FILTER_CHECK(Live && Live.Get()->GetMode() == TCreationMode::Design);
	auto& Root = *Access::Preview(S).GetReference<TForm>(F.Root()).Get();
	FILTER_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Live.Get()->Execute(Root);
		}));
	const auto BadGuidHistory = F.Session().GetUndoCount();
	F.Type("ClientGuid", L"NOT-A-GUID");
	F.Commit();
	FILTER_CHECK(F.Grid("ClientGuid").HasPendingEdit() && F.Session().GetUndoCount() == BadGuidHistory);
	FILTER_CHECK(F.Grid("ClientGuid").GetError().find(L"xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx") != std::wstring_view::npos);
	F.Cancel();
	F.Type("ClientGuid", L"00000000-0000-0000-0000-000000000000");
	F.Commit();
	Access::Settle(S);
	F.Type("Title", L"Open configured document");
	F.Commit();
	Access::Settle(S);
	F.Type("DefaultExtension", L"tar.gz");
	F.Commit();
	Access::Settle(S);
	F.Type("InitialFolder", L"C:\\DCL\\Future");
	F.Commit();
	Access::Settle(S);
	const TFormFileDialogFilterCollection Filters(std::array{ TFormFileDialogFilter{ "Same", "*.one" }, TFormFileDialogFilter{ "Same", "*.two" } });
	auto Seed = F.Session().BeginEdit("Filter fixture");
	Seed.SetProperties(Open, std::array{ TFormProperty{ "Filters", Filters }, TFormProperty{ "FilterIndex", std::int64_t{ 1 } } });
	FILTER_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	const auto OpenEditor = [&](std::function<void(TFileFiltersDialog&)> Actor, bool Verb = false)
	{
		DesignerFiltersActor = std::move(Actor);
		DesignerFiltersCalls = 0;
		FilterAccess::Opened(DesignerFiltersOpened);
		if (Verb)
			DesignerCommandInput(S, K::FileFilters);
		else
		{
			auto& Grid = F.Grid("Filters");
			FILTER_CHECK(Grid.SelectRow("property:Filters") && Grid.BeginEdit());
		}
		FILTER_CHECK(DesignerFiltersCalls == 1);
		FilterAccess::Opened(nullptr);
		DesignerFiltersActor = {};
		Access::Settle(S);
		FILTER_CHECK(!S.GetDialogActive() && IsWindowEnabled(S.GetHandle()) && !Access::ModelError(S) && !F.App.GetLastException());
	};
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	OpenEditor(
		[&](TFileFiltersDialog& D)
		{
			FILTER_CHECK(!IsWindowVisible(D.GetHandle()) && !IsWindowEnabled(S.GetHandle()));
			FILTER_CHECK(F.Status() == L"An editor or question is open.");
			FILTER_CHECK(FilterAccess::Draft(D).FilterIndex == 1 && FilterAccess::Draft(D).Filters.GetCount() == 2);
			FilterTool(D, 2);
			FILTER_CHECK(FilterAccess::Draft(D).FilterIndex == 0);
			NativeSendMessage(FilterAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	FILTER_CHECK(F.Session().GetUndoCount() == History + 1);
	FILTER_CHECK(F.Status().find(L"editor or question") == std::wstring::npos);
	const auto Accepted = F.Snapshot();
	const auto& AcceptedNode = Node(Accepted.GetDocument(), Open);
	FILTER_CHECK(std::get<std::int64_t>(Value(AcceptedNode, "FilterIndex")) == 0);
	FILTER_CHECK(std::get<TFormFileDialogFilterCollection>(Value(AcceptedNode, "Filters")).Get(0).Pattern == "*.two");
	F.Click(K::Undo);
	FILTER_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	FILTER_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	const auto AcceptedHistory = F.Session().GetUndoCount();
	OpenEditor(
		[](TFileFiltersDialog& D)
		{
			NativeSendMessage(FilterAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		},
		true);
	FILTER_CHECK(F.Session().GetUndoCount() == AcceptedHistory && F.Snapshot().GetDocument() == Accepted.GetDocument());
	OpenEditor(
		[](TFileFiltersDialog& D)
		{
			FilterTool(D, 0);
			NativeSendMessage(FilterAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	FILTER_CHECK(F.Session().GetUndoCount() == AcceptedHistory && F.Snapshot().GetDocument() == Accepted.GetDocument());
	OpenEditor(
		[&](TFileFiltersDialog& D)
		{
			FilterTool(D, 0);
			auto Edit = F.Session().BeginEdit("External correlated title");
			Edit.SetProperties(Open, std::array{ TFormProperty{ "Title", std::string("External title") } });
			FILTER_CHECK(F.Session().Commit(std::move(Edit)));
			Access::Settle(S);
			FILTER_CHECK(!FilterAccess::PinnedCurrent(D));
		});
	FILTER_CHECK(F.Session().GetUndoCount() == AcceptedHistory + 1);
	FILTER_CHECK(std::get<TFormFileDialogFilterCollection>(Value(Node(F.Snapshot().GetDocument(), Open), "Filters")) ==
		std::get<TFormFileDialogFilterCollection>(Value(AcceptedNode, "Filters")));
	F.Click(K::Undo);
	F.Select(Open);
	OpenEditor(
		[&](TFileFiltersDialog& D)
		{
			F.Session().Select(std::array<std::string_view, 1>{ Save });
			Access::Settle(S);
			FILTER_CHECK(!FilterAccess::PinnedCurrent(D));
		});
	FILTER_CHECK(F.Session().GetUndoCount() == AcceptedHistory && F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Session().Select(std::array<std::string_view, 2>{ Open, Save });
	Access::Settle(S);
	FILTER_CHECK(F.Row("Filters").ReadOnly);
	F.Select(Open);
	OpenEditor(
		[&](TFileFiltersDialog& D)
		{
			FilterTool(D, 0);
			auto Delete = F.Session().BeginEdit("External target deletion");
			Delete.Delete(std::array<std::string_view, 1>{ Open });
			FILTER_CHECK(F.Session().Commit(std::move(Delete)));
			Access::Settle(S);
			FILTER_CHECK(!FilterAccess::PinnedCurrent(D));
		});
	FILTER_CHECK(F.Session().GetUndoCount() == AcceptedHistory + 1);
	F.Click(K::Undo);
	FILTER_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Select(Open);
	F.Click(K::Copy);
	F.Select(F.Root());
	const auto CopyHistory = F.Session().GetUndoCount();
	F.Click(K::Paste);
	FILTER_CHECK(F.Session().GetUndoCount() == CopyHistory + 1 && F.Session().GetSelection().size() == 1);
	const auto Pasted = F.Session().GetSelection().front();
	FILTER_CHECK(Pasted != Open && Node(F.Snapshot().GetDocument(), Pasted).Class == "TFileOpenDialog");
	FILTER_CHECK(Node(F.Snapshot().GetDocument(), Pasted).Properties == AcceptedNode.Properties);
	F.Select(Save);
	auto& BooleanGrid = F.Grid("OverwritePrompt");
	FILTER_CHECK(BooleanGrid.SelectRow("property:OverwritePrompt") && BooleanGrid.BeginEdit());
	auto& Boolean = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*BooleanGrid.GetEditControl());
	Boolean.SetSelectedIndex(static_cast<std::size_t>(0));
	NativeSendMessage(Boolean.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(S);
	FILTER_CHECK(!Access::Preview(S).GetReference<TFileSaveDialog>(Save).Get()->GetOverwritePrompt());
	const auto File = Directory / L"file-dialog-designer.dclForm";
	F.Path(File);
	F.Click(K::Save);
	const auto Saved = F.Snapshot();
	FILTER_CHECK(ReadFormFile(File, Catalog.GetFormCatalog()) == Saved.GetDocument() && !F.Session().IsContentModified());
	unsigned Observed = 0;
	Access::SavePathDecision(S,
		[&]() -> std::optional<Fs::path>
		{
			++Observed;
			auto& Dialog = Access::SaveDialog(S);
			FILTER_CHECK(Dialog.GetMode() == TCreationMode::Runtime && Dialog.GetDefaultExtension() == L"dclForm");
			FILTER_CHECK(Dialog.GetFilters().GetCount() == 1 && Dialog.GetFilters().Get(0).Pattern == L"*.dclForm");
			FILTER_CHECK(Dialog.GetFileName() == File.filename().native() && Dialog.GetInitialFolder() == File.parent_path());
			FILTER_CHECK(Dialog.GetClientGuid().has_value());
			return {};
		});
	DesignerCommandInput(S, K::SaveAs);
	Access::Settle(S);
	FILTER_CHECK(Observed == 1 && F.Snapshot().GetDocument() == Saved.GetDocument() && !F.Session().IsContentModified());
	FILTER_CHECK(Access::OpenDialog(S).GetTitle() == L"Open Direct Component Form");
	FILTER_CHECK(Access::OpenDialog(S).GetFilters().GetCount() == 1 && Access::OpenDialog(S).GetFileMustExist());
	F.Select(Open);
	const auto Serial = Access::SessionSerial(S);
	OpenEditor(
		[&](TFileFiltersDialog& D)
		{
			Access::LoadFixture(S, File);
			Access::Settle(S);
			FILTER_CHECK(!FilterAccess::PinnedCurrent(D));
		});
	FILTER_CHECK(Access::SessionSerial(S) != Serial && F.Snapshot().GetDocument() == Saved.GetDocument());
	Fs::remove(File);
	std::printf(
		"7P_DESIGNER_DIALOGS catalog=25 placeable=19 typed_filters_index=1 one_history=1 cancel_noop_stale=1 clipboard=1 save_reopen=1 no_execute=1\n");
}
