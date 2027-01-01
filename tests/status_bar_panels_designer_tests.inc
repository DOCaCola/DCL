std::function<void(TStatusBarPanelsDialog&)> DesignerPanelsActor;
std::function<void(TGridSpacingDialog&)> DesignerGridActor;

void StatusHistoryCommands(TFixture& F, bool Modal)
{
	auto& Shell = *F.Shell;
	for (const auto Key : { K::Undo, K::Redo })
	{
		const auto Action = Access::CommandAction(Shell, Key);
		const auto Expected = !Modal && (Key == K::Undo ? F.Session().GetUndoCount() != 0 : F.Session().GetRedoCount() != 0);
		const auto Id = NativeSendMessage(Shell.GetHandle(), QueryToolbarCommandId, static_cast<WPARAM>(Key), 0);
		const auto State = NativeSendMessage(DesignerToolbarWindow(Shell.GetHandle()), TB_GETSTATE, Id, 0);
		if (State == -1 || static_cast<bool>(State & TBSTATE_ENABLED) != Expected || Action.Get()->GetEnabled() != Expected)
			std::fprintf(stderr,
				"7J_MODAL_COMMAND_STATE key=%u modal_expected=%d dialog_active=%d owner_enabled=%d expected=%d toolbar=%p state=%lld action_enabled=%d undo=%zu redo=%zu\n",
				static_cast<unsigned>(Key), Modal, Shell.GetDialogActive(), IsWindowEnabled(Shell.GetHandle()), Expected,
				DesignerToolbarWindow(Shell.GetHandle()), static_cast<long long>(State), Action.Get()->GetEnabled(), F.Session().GetUndoCount(),
				F.Session().GetRedoCount());
		PANELS_CHECK(State != -1 && static_cast<bool>(State & TBSTATE_ENABLED) == Expected && Action.Get()->GetEnabled() == Expected);
	}
}

void StatusDiagnosticError(const char* Label, std::exception_ptr Error)
{
	if (!Error)
	{
		std::fprintf(stderr, "7J_PREVIEW_ERROR label=%s present=0\n", Label);
		return;
	}
	try
	{
		std::rethrow_exception(Error);
	}
	catch (const std::exception& E)
	{
		std::fprintf(stderr, "7J_PREVIEW_ERROR label=%s present=1 type=%s what=%s\n", Label, typeid(E).name(), E.what());
	}
	catch (...)
	{
		std::fprintf(stderr, "7J_PREVIEW_ERROR label=%s present=1 nonstandard=1\n", Label);
	}
}

auto StatusDiagnosticScene(TFixture& F, const std::array<std::string, 2>& StatusIds)
{
	auto& Shell = *F.Shell;
	auto& Canvas = Access::Canvas(Shell);
	auto& Preview = Access::Preview(Shell);

	struct TControlReceipt
	{
		TComponentId Id;
		std::string Class;
		HWND Window;
		BOOL Valid;
	};

	std::vector<TControlReceipt> Controls;
	for (const auto& N : F.Snapshot().GetDocument().GetData().Nodes)
		if (auto* C = dynamic_cast<TWinControl*>(Preview.GetReference(N.Id).Get()))
			Controls.push_back({ C->GetIdentity(), std::string(C->GetClassIdentity().GetName()), C->GetHandle(), IsWindow(C->GetHandle()) });

	struct TStatusReceipt
	{
		TComponentId Id = 0;
		HWND Window = nullptr, Parent = nullptr;
		Dcl::TControlGeometry Configured;
		TPixelBounds Assigned;
		Detail::TStatusViewObservation State{};
	};

	std::array<TStatusReceipt, 2> Status;
	for (std::size_t I = 0; I < StatusIds.size(); ++I)
		if (auto C = Preview.GetReference<TStatusBar>(StatusIds[I]))
		{
			const auto Parent = C.Get()->GetParent();
			Status[I] = { C.GetIdentity(), C.Get()->GetHandle(), Parent ? Parent->GetHandle() : nullptr, C.Get()->GetGeometry(),
				C.Get()->GetNativeBounds().value(), Detail::TBarTestAccess::View(*C.Get()) };
		}
	const auto CanvasWindow = Canvas.GetHandle(), RootWindow = Preview.GetRoot().GetHandle();
	const auto Active = Canvas.IsViewActive();
	const auto Generation = Canvas.GetViewGeneration();
	const auto Reported = F.App.GetLastException();
	try
	{
		return Access::PreparedScene(Shell);
	}
	catch (...)
	{
		const auto BoundaryError = GetLastError();
		std::fprintf(stderr, "7J_PREVIEW canvas=%p valid=%d active=%d generation=%llu root=%p root_valid=%d boundary_error=%lu\n", CanvasWindow,
			IsWindow(CanvasWindow), Active, static_cast<unsigned long long>(Generation), RootWindow, IsWindow(RootWindow), BoundaryError);
		for (const auto& C : Controls)
			std::fprintf(stderr, "7J_SCENE_CONTROL identity=%llu class=%s hwnd=%p valid=%d\n", static_cast<unsigned long long>(C.Id), C.Class.c_str(),
				C.Window, C.Valid);
		for (std::size_t I = 0; I < Status.size(); ++I)
		{
			const auto& C = Status[I];
			const auto& B = std::get<Dcl::TChildGeometry>(C.Configured);
			const auto& A = C.Assigned;
			std::fprintf(stderr,
				"7J_STATUS_VIEW index=%zu identity=%llu hwnd=%p valid=%d parent=%p configured=%d,%d,%d,%d assigned=%d,%d,%d,%d bar_window=%p generation=%llu failed=%d dirty=%d working=%d\n",
				I, static_cast<unsigned long long>(C.Id), C.Window, IsWindow(C.Window), C.Parent, B.Position.X, B.Position.Y, B.Width.value(),
				B.Height.value(), A.Left, A.Top, A.Width, A.Height, C.State.Window, static_cast<unsigned long long>(C.State.Generation),
				C.State.Failed, C.State.Dirty, C.State.Working);
			StatusDiagnosticError("status-session", C.State.ReportedError);
		}
		StatusDiagnosticError("application-session", Reported);
		StatusDiagnosticError("application-session-after", F.App.GetLastException());
		StatusDiagnosticError("model-error", Access::ModelError(Shell));
		Access::PrintListGateState(Shell);
		Access::ContextGateFailure(Shell);
		std::fprintf(stderr, "7J_PREVIEW_STATE text=[%ls] adornment_error=[%ls]\n",
			std::wstring(F.Control<TTextEdit>("PreviewState").GetText()).c_str(), std::wstring(Access::AdornmentError(Shell)).c_str());
		throw;
	}
}

void StatusBarPanelsDesignerWorkflow()
{
	TFixture F;
	auto& Shell = *F.Shell;
	const auto& Catalog = Access::Catalog(Shell);
	const auto& Entry = Catalog.Find("TStatusBar");
	PANELS_CHECK(Entry.DisplayName == L"Status Bar" && Entry.Category == L"Menus & Toolbars" && Entry.NameSeed == "StatusBar" &&
		Entry.IsPlaceable() && Entry.IsVisual());
	PANELS_CHECK(Entry.IconResource != Catalog.Find("TToolBar").IconResource);
	auto Seed = F.Session().BeginEdit("Status fixture");
	const auto First = Seed.Insert("TStatusBar", F.Root(), F.Root(), "StatusBar", true);
	const TFormStatusBarPanelCollection SecondValue(std::array{ TFormStatusBarPanel{ "Second", 80 }, TFormStatusBarPanel{ "Tail", -1 } });
	const auto Second = Seed.Insert("TStatusBar", F.Root(), F.Root(), "StatusBar", true, std::array{ TFormProperty{ "Panels", SecondValue } });
	PANELS_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(Shell);
	F.Select(First);
	PANELS_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Caption"));
	PANELS_CHECK(F.Row("Panels").Editor == TPropertyEditorKind::Dialog && F.Row("Panels").Value == L"1 panels" &&
		F.Row("Panels").Description.find(L"last panel") != std::wstring::npos);
	PANELS_CHECK(F.Row("OnPanelDoubleClick").Key == "event:OnPanelDoubleClick");
	const auto Scene = StatusDiagnosticScene(F, { First, Second });
	PANELS_CHECK(!Scene.Fixed && Scene.Eligible && Scene.Shape.GripCount == 1 && Scene.Shape.Grips[0].second == TGrip::N);
	const auto Live = Access::Preview(Shell).GetReference<TStatusBar>(First);
	PANELS_CHECK(Live);
	unsigned Events = 0;
	Live.Get()->GetOnPanelDoubleClick().BindRuntime(*Live.Get(),
		[&](TComponent&)
		{
			++Events;
		});
	NativeSendMessage(Live.Get()->GetHandle(), WM_LBUTTONDBLCLK, 0, MAKELPARAM(5, 5));
	PANELS_CHECK(!Events && !Live.Get()->GetClickedPanel());
	const auto Open = [&](std::function<void(TStatusBarPanelsDialog&)> Actor)
	{
		DesignerPanelsActor = std::move(Actor);
		PanelAccess::Opened(+[](TStatusBarPanelsDialog& D)
			{
				TModalCompletion Completion(D);
				DesignerPanelsActor(D);
			});
		struct TReset
		{
			~TReset()
			{
				PanelAccess::Opened(nullptr);
				DesignerPanelsActor = {};
			}
		} Reset;
		auto& Grid = F.Grid("Panels");
		PANELS_CHECK(Grid.SelectRow("property:Panels") && Grid.BeginEdit());
		Access::Settle(Shell);
		PANELS_CHECK(!Shell.GetDialogActive() && IsWindowEnabled(Shell.GetHandle()) && !Access::ModelError(Shell));
		StatusHistoryCommands(F, false);
	};
	const std::array<std::string_view, 2> Targets{ First, Second };
	F.Session().Select(Targets);
	Access::Settle(Shell);
	PANELS_CHECK(F.Row("Panels").Mixed && F.Row("Panels").Value == L"(mixed panels)");
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	TStatusBarPanelCollection Accepted;
	Open(
		[&](TStatusBarPanelsDialog& D)
		{
			StatusHistoryCommands(F, true);
			PANELS_CHECK(D.GetCaption() == L"Panels Editor - Panels (2 components)" && !PanelAccess::Ok(D).GetEnabled());
			PanelsTool(D, 0);
			PanelsText(PanelAccess::Text(D), L"Ready");
			PanelsText(PanelAccess::Width(D), L"120");
			PanelsChoice(PanelAccess::Kind(D), 1);
			Accepted = PanelAccess::Draft(D);
			NativeSendMessage(PanelAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	PANELS_CHECK(F.Session().GetUndoCount() == History + 1 && !F.Row("Panels").Mixed);
	for (const auto& Id : Targets)
	{
		const auto& N = Node(F.Snapshot().GetDocument(), Id);
		const auto P = std::find_if(N.Properties.begin(), N.Properties.end(),
			[](const auto& V)
			{
				return V.Name == "Panels";
			});
		PANELS_CHECK(P != N.Properties.end() &&
			std::get<TFormStatusBarPanelCollection>(P->Value) ==
				std::get<TFormStatusBarPanelCollection>(Detail::ConvertPropertyValue(TPropertyValue(Accepted))));
	}
	F.Click(K::Undo);
	PANELS_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	const auto Common = F.Snapshot();
	const auto CommonHistory = F.Session().GetUndoCount();
	Open(
		[&](TStatusBarPanelsDialog& D)
		{
			NativeSendMessage(PanelAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	PANELS_CHECK(&F.Snapshot().GetDocument() == &Common.GetDocument() && F.Session().GetUndoCount() == CommonHistory);
	F.Select(First);
	const auto CorrelatedHistory = F.Session().GetUndoCount();
	Open(
		[&](TStatusBarPanelsDialog& D)
		{
			PanelsTool(D, 0);
			auto Edit = F.Session().BeginEdit("External Panels edit");
			Edit.SetProperties(First, std::array{ TFormProperty{ "Panels", SecondValue } });
			PANELS_CHECK(F.Session().Commit(std::move(Edit)));
			Access::Settle(Shell);
			PANELS_CHECK(PanelAccess::Aborted(D) && !PanelAccess::PinnedCurrent(D));
			StatusHistoryCommands(F, true);
		});
	PANELS_CHECK(F.Session().GetUndoCount() == CorrelatedHistory + 1);
	const auto& ExternalNode = Node(F.Snapshot().GetDocument(), First);
	const auto ExternalProperty = std::find_if(ExternalNode.Properties.begin(), ExternalNode.Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Panels";
		});
	PANELS_CHECK(std::get<TFormStatusBarPanelCollection>(ExternalProperty->Value) == SecondValue);
	F.Click(K::Undo);
	PANELS_CHECK(F.Snapshot().GetDocument() == Common.GetDocument());
	F.Select(First);
	const auto DeleteHistory = F.Session().GetUndoCount();
	Open(
		[&](TStatusBarPanelsDialog& D)
		{
			auto Edit = F.Session().BeginEdit("External target deletion");
			Edit.Delete(std::array<std::string_view, 1>{ First });
			PANELS_CHECK(F.Session().Commit(std::move(Edit)));
			Access::Settle(Shell);
			PANELS_CHECK(PanelAccess::Aborted(D) && !PanelAccess::PinnedCurrent(D));
		});
	PANELS_CHECK(F.Session().GetUndoCount() == DeleteHistory + 1);
	F.Click(K::Undo);
	PANELS_CHECK(F.Snapshot().GetDocument() == Common.GetDocument());
	Open(
		[&](TStatusBarPanelsDialog& D)
		{
			StatusHistoryCommands(F, true);
			PanelsTool(D, 0);
			NativeSendMessage(PanelAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	PANELS_CHECK(&F.Snapshot().GetDocument() == &Common.GetDocument() && F.Session().GetUndoCount() == CommonHistory);
	Open(
		[&](TStatusBarPanelsDialog& D)
		{
			F.Session().Select(std::array<std::string_view, 1>{ Second });
			Access::Settle(Shell);
			PANELS_CHECK(PanelAccess::Aborted(D) && !PanelAccess::PinnedCurrent(D));
		});
	PANELS_CHECK(&F.Snapshot().GetDocument() == &Common.GetDocument() && F.Session().GetUndoCount() == CommonHistory);
	F.Select(First);
	F.Type("OnPanelDoubleClick", L"PanelActivated");
	F.Commit();
	Access::Settle(Shell);
	PANELS_CHECK((Node(F.Snapshot().GetDocument(), First).Events == std::vector<TFormEvent>{ { "OnPanelDoubleClick", "PanelActivated" } }));
	F.Click(K::Copy);
	F.Select(F.Root());
	const auto CopyHistory = F.Session().GetUndoCount();
	F.Click(K::Paste);
	PANELS_CHECK(F.Session().GetUndoCount() == CopyHistory + 1 && F.Session().GetSelection().size() == 1);
	const auto Pasted = F.Session().GetSelection().front();
	const auto& PastedNode = Node(F.Snapshot().GetDocument(), Pasted);
	PANELS_CHECK(PastedNode.Class == "TStatusBar" && Pasted != First && PastedNode.Events == Node(F.Snapshot().GetDocument(), First).Events);
	PANELS_CHECK(std::none_of(PastedNode.Properties.begin(), PastedNode.Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Caption";
		}));
	const auto ReplacementPath = Directory / L"status-editor-replacement.dclForm";
	SaveFormFile(ReplacementPath, StatusFixture::Document(), StatusFixture::Catalog());
	F.Select(First);
	Open(
		[&](TStatusBarPanelsDialog& D)
		{
			Access::LoadFixture(Shell, ReplacementPath);
			Access::Settle(Shell);
			PANELS_CHECK(PanelAccess::Aborted(D) && !PanelAccess::PinnedCurrent(D));
		});
	PANELS_CHECK(F.Snapshot().GetDocument() == NormalizeForm(StatusFixture::Document(), StatusFixture::Catalog()));
	Fs::remove(ReplacementPath);
	PANELS_CHECK(!F.App.GetLastException());
	std::printf(
		"7J_STATUS_DESIGN admission=17 inspector_panels=1 caption_absent=1 event=1 aligned_fixed=1 inert=1 multi_accept_history=1 exact_undo=1 equal_noop=1 cancel=1 pinned_selection_abort=1 clipboard=1\n");
}

void StatusModalCommandPaths()
{
	TFixture F;
	auto& S = *F.Shell;
	auto Seed = F.Session().BeginEdit("Modal command fixture");
	const auto Combo = Seed.Insert("TComboBox", F.Root(), F.Root(), "Choices", false);
	const auto Images = Seed.Insert("TImageList", F.Root(), {}, "Images", false);
	PANELS_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	auto Change = F.Session().BeginEdit("Second history entry");
	Change.SetProperties(F.Root(), std::array{ TFormProperty{ "Caption", std::string("Modal history") } });
	PANELS_CHECK(F.Session().Commit(std::move(Change)));
	Access::Settle(S);
	F.Click(K::Undo);
	const auto Before = F.Snapshot();
	const auto Undo = F.Session().GetUndoCount(), Redo = F.Session().GetRedoCount();
	const auto Closed = [&]
	{
		PANELS_CHECK(!S.GetDialogActive() && IsWindowEnabled(S.GetHandle()) && !Access::ModelError(S));
		PANELS_CHECK(F.Status().find(L"editor or question") == std::wstring::npos);
		PANELS_CHECK(
			&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Undo && F.Session().GetRedoCount() == Redo);
		StatusHistoryCommands(F, false);
	};
	F.Select(Combo);
	auto& Footer = F.Control<TStatusBar>("StatusBar");
	RECT ComboBounds{};
	PANELS_CHECK(GetWindowRect(Access::Preview(S).GetReference<TComboBox>(Combo).Get()->GetHandle(), &ComboBounds));
	const auto ComboGeometry = Access::Preview(S).GetReference<TComboBox>(Combo).Get()->GetGeometry();
	const auto& AuthoredCombo = std::get<TChildGeometry>(ComboGeometry);
	PANELS_CHECK(AuthoredCombo.Width == 80 && !AuthoredCombo.Height);
	const auto ComboDpi = Access::Preview(S).GetReference<TComboBox>(Combo).Get()->GetWindowDpi().value();
	const auto ComboHeight = PixelsToLogical(TPixelSize{ 0, ComboBounds.bottom - ComboBounds.top }, ComboDpi).Height;
	const auto ExpectedGeometry = std::to_wstring(AuthoredCombo.Position.X) + L", " + std::to_wstring(AuthoredCombo.Position.Y) + L"  80 \u00d7 " +
		std::to_wstring(ComboHeight);
	if (Footer.GetPanel(2).Text != ExpectedGeometry)
		std::fprintf(stderr, "STATUS_GEOMETRY actual=[%ls] expected=[%ls] dpi=%u authored_width=%d intrinsic_height=1\n",
			Footer.GetPanel(2).Text.c_str(), ExpectedGeometry.c_str(),
			GetDpiForWindow(Access::Preview(S).GetReference<TComboBox>(Combo).Get()->GetHandle()), *AuthoredCombo.Width);
	PANELS_CHECK(Footer.GetPanel(2).Text == ExpectedGeometry);
	PANELS_CHECK(Footer.GetPanel(1).Text.find(L"Width") == std::wstring::npos && Footer.GetPanel(2).Text.find(L"Height") == std::wstring::npos);
	PANELS_CHECK(F.Row("Geometry.height").ReadOnly);
	F.ParentPicker(
		[&](TParentPicker& D)
		{
			PANELS_CHECK(F.Status() == L"An editor or question is open.");
			StatusHistoryCommands(F, true);
			const auto Selected = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
			TScopedKeyboardState Keyboard;
			std::array<BYTE, 256> Keys{};
			Keys[VK_CONTROL] = Keys[VK_LCONTROL] = 0x80;
			Keyboard.Set(Keys);
			NativeSendMessage(RequireComponent<TTreeView>(S, "Components").GetHandle(), WM_KEYDOWN, VK_SPACE, 0);
			PANELS_CHECK(std::ranges::equal(F.Session().GetSelection(), Selected));
			NativeSendMessage(RequireComponent<TButton>(D, "ParentCancel").GetHandle(), BM_CLICK, 0, 0);
		});
	Closed();
	F.Select(Images);
	const auto GridBefore = Access::GridSettings(S);
	DesignerGridActor = [&](TGridSpacingDialog& D)
	{
		TModalCompletion Completion(D);
		PANELS_CHECK(F.Status() == L"An editor or question is open.");
		StatusHistoryCommands(F, true);
		auto& Value = RequireComponent<TTextEdit>(D, "GridSpacingValue");
		auto& Ok = RequireComponent<TButton>(D, "GridSpacingOK");
		PANELS_CHECK(D.GetDefaultButton().Get() == &Ok && D.GetCancelButton().Get() == &RequireComponent<TButton>(D, "GridSpacingCancel"));
		auto Geometry = std::get<TFormGeometry>(D.GetGeometry());
		Geometry.ClientSize.Height = D.GetMinHeight();
		D.SetGeometry(Geometry);
		RECT Client{}, Button{};
		PANELS_CHECK(GetClientRect(D.GetHandle(), &Client) && GetWindowRect(Ok.GetHandle(), &Button));
		MapWindowPoints(HWND_DESKTOP, D.GetHandle(), reinterpret_cast<POINT*>(&Button), 2);
		PANELS_CHECK(Button.bottom <= Client.bottom && Button.right <= Client.right);
		for (const auto Invalid : { L"0", L"257", L"1.5", L"", L" 8" })
		{
			Value.Text = Invalid;
			NativeSendMessage(Ok.GetHandle(), BM_CLICK, 0, 0);
			PANELS_CHECK(D.GetDialogActive() && Access::GridSettings(S) == GridBefore &&
				!RequireComponent<TLabel>(D, "GridSpacingStatus").GetCaption().empty());
		}
		Value.Text = L"256";
		NativeSendMessage(Ok.GetHandle(), BM_CLICK, 0, 0);
	};
	Access::GridSpacingOpened(
		S,
		+[](TGridSpacingDialog& D)
		{
			DesignerGridActor(D);
		});
	F.Click(K::GridSpacing);
	DesignerGridActor = {};
	PANELS_CHECK(Access::GridSettings(S).Spacing == 256);
	Closed();
	Access::GridSettings(S, GridBefore);
	std::puts(
		"7T_GRID_SPACING_DIALOG native_menu=1 owned_modal=1 invalid_retained=1 accepted_256=1 configured_ok_cancel=1 command_lock=1 document_history_unchanged=1");
	unsigned Questions = 0;
	Access::QuestionDecision(S,
		[&](const TQuestionOptions&)
		{
			++Questions;
			PANELS_CHECK(F.Status() == L"An editor or question is open.");
			StatusHistoryCommands(F, true);
			return TQuestionResult::Cancel;
		});
	F.Click(K::New);
	PANELS_CHECK(Questions == 1);
	Closed();
	std::printf(
		"7J_MODAL_COMMANDS parent_cancel=1 grid_spacing_accept=1 question_cancel=1 undo_redo_native_action_match=1 active_disabled=1 history_preserved=1\n");
}

void StatusDesignPreparationBoundary()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Host = MakeComponent<TForm>(TConstructionContext(Ui));
	Host->Visible = false;
	Host->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 720, 600 } });
	auto& Surface = Host->Create<TDesignSurface>();
	Surface.Parent = Host.get();
	Surface.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 680, 520 });
	Host->Realize();
	for (unsigned Family = 1; Family <= 3; ++Family)
	{
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
		Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 480, 320 } });
		TStatusBar* Status = nullptr;
		TToolBar* Toolbar = nullptr;
		if (Family & 1)
		{
			Status = &Root->Create<TStatusBar>();
			Status->Parent = Root.get();
		}
		if (Family & 2)
		{
			Toolbar = &Root->Create<TToolBar>();
			Toolbar->Parent = Root.get();
			Toolbar->SetAlign(TAlign::Top);
		}
		Surface.Attach(*Root);
		Surface.RefreshView();
		PANELS_CHECK(Surface.IsViewActive() && Root->HandleAllocated());
		if (Status)
			PANELS_CHECK(Status->HandleAllocated());
		if (Toolbar)
			PANELS_CHECK(Toolbar->HandleAllocated());
		Surface.RefreshView();
		PANELS_CHECK(Surface.IsViewActive() && Root->HandleAllocated());
		if (Status)
			PANELS_CHECK(Status->HandleAllocated());
		if (Toolbar)
			PANELS_CHECK(Toolbar->HandleAllocated());
		Surface.Detach();
		PANELS_CHECK(!Root->HandleAllocated());
		std::printf("7J_DESIGN_PREPARATION family=%u attach=1 refresh=2 detached=1\n", Family);
	}
	PANELS_CHECK(!App.GetLastException());
}

bool StatusPreviewLogicError = false;

void StatusPreviewFailure()
{
	if (StatusPreviewLogicError)
		throw std::logic_error("Injected preview logic failure");
	throw std::runtime_error("Injected preview runtime failure");
}

void StatusFailedPreviewBoundary()
{
	TFixture F;
	auto& Shell = *F.Shell;

	struct TReset
	{
		~TReset()
		{
			for (const auto Phase : { Detail::TDesignProjectionPhase::Attach, Detail::TDesignProjectionPhase::Refresh })
				Detail::TDesignTestAccess::BeforeProjection(Phase, nullptr);
		}
	} Reset;

	for (const auto Phase : { Detail::TDesignProjectionPhase::Attach, Detail::TDesignProjectionPhase::Refresh })
		for (const bool Logic : { false, true })
		{
			StatusPreviewLogicError = Logic;
			Detail::TDesignTestAccess::BeforeProjection(Phase, StatusPreviewFailure);
			Access::Refresh(Shell);
			Access::Settle(Shell);
			const auto Text = Logic ? L"Injected preview logic failure" : L"Injected preview runtime failure";
			PANELS_CHECK(!Access::HasPreview(Shell) && !Access::Canvas(Shell).IsViewActive());
			PANELS_CHECK(Access::PreviewError(Shell).find(Text) != std::wstring_view::npos);
			PANELS_CHECK(F.Control<TTextEdit>("PreviewState").GetVisible() &&
				F.Control<TTextEdit>("PreviewState").GetText().find(Text) != std::wstring_view::npos);
			PANELS_CHECK(!Access::ModelError(Shell) && !F.App.GetLastException());
			Access::Refresh(Shell);
			Access::Settle(Shell);
			PANELS_CHECK(Access::HasPreview(Shell) && Access::Canvas(Shell).IsViewActive() && Access::PreviewError(Shell).empty());
			std::printf(
				"7J_FAILED_PREVIEW phase=%u logic=%u detached=1 logical_empty=1 error_visible=1 recovered=1\n", static_cast<unsigned>(Phase), Logic);
		}
	Access::InjectModelError(Shell, std::make_exception_ptr(std::logic_error("Expected model reporting receipt")));
	Access::Settle(Shell, "Expected model reporting receipt");
	const bool Cleared = !Access::ModelError(Shell);
	const auto Actual = F.Status();
	const bool Shown = Actual.find(L"Expected model reporting receipt") != std::wstring::npos;
	if (!Cleared || !Shown)
	{
		Access::PrintStatusFailure(Shell, Cleared, Shown, Actual);
	}
	PANELS_CHECK(Cleared && Shown);
}
