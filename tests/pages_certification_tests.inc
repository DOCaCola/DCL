void PageGeneratedBoundaries()
{
	CHECK(OnPrivateDesktop(VisiblePageHeaders) == 0);
	TUiContext Ui;
	TApplication App(Ui);
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Adapter = DclForm_PagesOracle::MakeAdapter<TPageOracleForm>();
	TCompiledFormLoadOptions Options;
	Options.RuntimeAdapter = &Adapter;
	const auto SourceDocument = Dcl::ReadForm(DclForm_PagesOracle::GetSource(), DclForm_PagesOracle::MakeComponentSet()->GetCatalog());
	auto Loaded = DclForm_PagesOracle::Load(Ui, Options);
	auto& Root = dynamic_cast<TPageOracleForm&>(Loaded.GetRoot());
	Root.Realize();
	auto& Fields = Root.FormFields;
	auto& Pages = *Fields.Field_Pages.Get();
	auto& First = *Dcl::GetFormComponent<Dcl::TTabSheet>(*Fields.Field_Pages.Get(), "First").Get();
	auto& Second = *Dcl::GetFormComponent<Dcl::TTabSheet>(*Fields.Field_Pages.Get(), "Second").Get();
	auto& Command = *Dcl::GetFormComponent<Dcl::TButton>(*Fields.Field_Pages.Get(), "First.Top").Get();
	CHECK(Pages.GetActivePage().Get() == &Second && Root.Changes == 0 && Root.Clicks == 0);
	const auto Click = [&]
	{
		NativeSendMessage(
			First.GetHandle(), WM_COMMAND, MAKEWPARAM(Command.GetControlId(), BN_CLICKED), reinterpret_cast<LPARAM>(Command.GetHandle()));
	};
	CHECK(Second.HandleAllocated() && !First.HandleAllocated() && !Command.HandleAllocated());
	NMHDR Notice{ Pages.GetHandle(), Pages.GetControlId(), TCN_SELCHANGING };
	Root.Permit = false;
	CHECK(NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Pages.GetControlId(), reinterpret_cast<LPARAM>(&Notice)) == 1);
	CHECK(Root.Attempts == 1 && !First.HandleAllocated());
	Root.Permit = true;
	CHECK(NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Pages.GetControlId(), reinterpret_cast<LPARAM>(&Notice)) == 0);
	CHECK(Pages.GetActivePage().Get() == &Second && Root.Changes == 0);
	NativeSendMessage(Pages.GetHandle(), TCM_SETCURSEL, 1, 0);
	CHECK(Pages.GetActivePage().Get() == &Second && Root.Changes == 0);
	Notice.code = TCN_SELCHANGE;
	NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Pages.GetControlId(), reinterpret_cast<LPARAM>(&Notice));
	CHECK(Pages.GetActivePage().Get() == &First && Pages.GetConfiguredActivePage().Get() == &Second && Root.Changes == 1);
	PageNativeVisibility(Pages);
	CHECK(First.HandleAllocated() && Command.HandleAllocated());
	auto& Nested = *GetFormComponent<TPageControl>(First, "Content.Nested").Get();
	CHECK(Root.Attempts == 2 && Nested.GetPageCount() == 2 && !GetFormComponent<TTabSheet>(Nested, "InnerFirst").Get()->GetTabVisible() &&
		Nested.GetActivePage().Get()->GetTabVisible() && TabCtrl_GetItemCount(Nested.GetHandle()) == 1);
	Click();
	CHECK(Root.Clicks == 1);
	NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(Command.GetControlId(), BN_CLICKED), reinterpret_cast<LPARAM>(Command.GetHandle()));
	CHECK(Root.Clicks == 1);
	CHECK(CaptureForm(Loaded).GetDocument() == SourceDocument);
	Root.RecreateHandle();
	CHECK(Root.Shows == 1 && Root.Hides == 0 && Nested.TabPosition == TTabPosition::Bottom);
	CHECK(Pages.GetActivePage().Get() == &First && Root.Changes == 1);
	PageNativeVisibility(Pages);
	Click();
	CHECK(Root.Clicks == 2);
	// Public C++ extension hosted by the actual emitted typed root. Built-in
	// generated children retain their real descriptors and factories.
	auto& Veto = Root.Create<TPages>();
	Veto.Parent = &Root;
	Veto.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 160, 120 });
	auto& A = Veto.AddPage(L"Veto first");
	auto& B = Veto.AddPage(L"Veto second");
	Veto.GetOnPageChange().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			Root.Handle_PageChanged(Sender);
		});
	Veto.Realize();
	Veto.Permit = false;
	NMHDR VetoNotice{ Veto.GetHandle(), Veto.GetControlId(), TCN_SELCHANGING };
	CHECK(NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Veto.GetControlId(), reinterpret_cast<LPARAM>(&VetoNotice)) == 1);
	CHECK(Veto.LastCandidateEmpty && Veto.Attempts == 1 && Veto.GetActivePage().Get() == &A && Root.Changes == 1);
	Veto.Permit = true;
	CHECK(NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Veto.GetControlId(), reinterpret_cast<LPARAM>(&VetoNotice)) == 0);
	NativeSendMessage(Veto.GetHandle(), TCM_SETCURSEL, 1, 0);
	VetoNotice.code = TCN_SELCHANGE;
	NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Veto.GetControlId(), reinterpret_cast<LPARAM>(&VetoNotice));
	CHECK(Veto.GetActivePage().Get() == &B && !Veto.GetConfiguredActivePage() && Root.Changes == 2 && Veto.Attempts == 2);
	Veto.SetActivePage(TComponentRef<TTabSheet>(A));
	CHECK(Root.Changes == 2 && Veto.Attempts == 2);
	CHECK(!App.GetLastException());
	std::printf(
		"7L_GENERATED_BOUNDARIES actual_emitted_fields=1 native_pre_post=1 inactive_child=1 current_recreate=1 public_veto_extension_on_emitted_root=1 hidden=1\n");
}
