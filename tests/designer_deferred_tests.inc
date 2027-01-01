using TDeferredForms = Detail::TFormTestAccess;

struct TDeferredDesignerFence
{
	bool Retrieved = false;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR, DWORD_PTR Data)
	{
		if (M == QueryCommandReady && A == 0x7E8)
			reinterpret_cast<TDeferredDesignerFence*>(Data)->Retrieved = true;
		return DefSubclassProc(W, M, A, B);
	}
};

void DeferredDesignerPumpObserved(TDesignerShell& Shell, const std::function<bool()>& Complete, bool Inject, const std::function<void()>& AfterStep)
{
	struct TRun
	{
		const std::function<bool()>& Complete;
		bool Inject;
		const std::function<void()>& AfterStep;
		bool Done = false;
		TDeferredDesignerFence Fence;
	};

	TRun Run{ Complete, Inject, AfterStep };
	CHECK(SetWindowSubclass(Shell.GetHandle(), TDeferredDesignerFence::Message, 0x7E8, reinterpret_cast<DWORD_PTR>(&Run.Fence)));
	CHECK(PostMessageW(Shell.GetHandle(), QueryCommandReady, 0x7E8, 0));
	TDeferredForms::WithPump(
		Shell,
		+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& R = *static_cast<TRun*>(Data);
			int Quit = 0;
			unsigned Triggers = 0;
			const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
			while (std::chrono::steady_clock::now() < Deadline)
			{
				MSG Queued{};
				if (!PeekMessageW(&Queued, nullptr, 0, 0, PM_NOREMOVE))
				{
					if (!R.Fence.Retrieved)
						break;
					if (R.Complete())
					{
						R.Done = true;
						break;
					}
					if (Triggers++ == 4)
						break;
					CHECK(PostMessageW(Form.GetHandle(), WM_NULL, 0, 0));
				}
				if (R.Inject)
				{
					CHECK(TDeferredForms::PumpStep(Form, Pump, Quit));
				}
				else
					CHECK(TDeferredForms::PumpStep(Form, Pump, Quit));
				if (R.AfterStep)
					R.AfterStep();
			}
		},
		&Run);
	CHECK(RemoveWindowSubclass(Shell.GetHandle(), TDeferredDesignerFence::Message, 0x7E8));
	if (!Run.Done)
		std::fprintf(stderr, "DEFERRED_PUMP_INCOMPLETE target_retrieved=%d fatal=%d receipts=%llu\n", Run.Fence.Retrieved,
			TApplication(Shell.GetContext()).GetLastException() != nullptr, Access::DeferredTotal(Shell));
	CHECK(Run.Fence.Retrieved && Run.Done);
}

void DeferredDesignerPump(TDesignerShell& Shell, const std::function<bool()>& Complete, bool Inject = false)
{
	DeferredDesignerPumpObserved(Shell, Complete, Inject, {});
}

unsigned DeferredImageOpenings = 0;

struct TDeferredEditorContinuation
{
	static constexpr UINT MessageId = WM_APP + 0x7E9;
	void (*Actor)(TForm&);
	TForm* Form = nullptr;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
	{
		if (M == MessageId)
		{
			auto& State = *reinterpret_cast<TDeferredEditorContinuation*>(P);
			State.Actor(*State.Form);
			return 0;
		}
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Message, Id);
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Queue(TForm& Value)
	{
		Form = &Value;
		CHECK(SetWindowSubclass(Value.GetHandle(), Message, 0x7E9, reinterpret_cast<DWORD_PTR>(this)));
		CHECK(PostMessageW(Value.GetHandle(), MessageId, 0, 0));
	}
};

std::uint64_t DeferredEditorWake = 0;
TImageListEditValue DeferredImageDraft({ 16, 16 }, { 16, 16 }, TImageColorDepth::Color32);
TStatusBarPanelCollection DeferredPanelsDraft;

void DesignerDeferredEditorViews()
{
	TFixture F;
	const auto Source = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	TDeferredEditorContinuation ImageNext{ +[](TForm& Form)
		{
			auto& D = static_cast<TImageListDialog&>(Form);
			CHECK(TDeferredForms::WakePosts(D) == DeferredEditorWake);
			CHECK(!Detail::TImageListDialogAccess::Pending(D));
			CHECK(Detail::TImageListDialogAccess::Draft(D) == DeferredImageDraft);
			auto& Grid = Detail::TImageListDialogAccess::Grid(D);
			CHECK(Grid.HandleAllocated() &&
				NativeSendMessage(Grid.GetHandle(), LVM_GETITEMCOUNT, 0, 0) == static_cast<LRESULT>(DeferredImageDraft.Images.GetCount()));
			D.FinishModal(TModalResult::Cancelled);
		} };
	static TDeferredEditorContinuation* Next = nullptr;
	Next = &ImageNext;
	Detail::TImageListDialogAccess::Opened(+[](TImageListDialog& D)
		{
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
			Detail::TImageListDialogAccess::Move(D, -1);
			DeferredImageDraft = Detail::TImageListDialogAccess::Draft(D);
			CHECK(!Detail::TImageListDialogAccess::Grid(D).HandleAllocated() && DeferredImageDraft.OriginalToFinal[1] == 0);
			DeferredEditorWake = TDeferredForms::WakePosts(D);
			Next->Queue(D);
		});
	auto Images = MakeComponent<TImageListDialog>(TConstructionContext(F.Ui));
	TImageListDialogOptions Options;
	Options.Images = ImageFixture::Collection();
	Options.SelectedIndex = 1;
	CHECK(Images->Execute(*F.Shell, Options, SW_HIDE).Result == TModalResult::Cancelled && !F.App.GetLastException());
	TDeferredEditorContinuation PanelsNext{ +[](TForm& Form)
		{
			auto& D = static_cast<TStatusBarPanelsDialog&>(Form);
			CHECK(TDeferredForms::WakePosts(D) == DeferredEditorWake);
			CHECK(!Detail::TStatusBarPanelsDialogAccess::Pending(D));
			CHECK(Detail::TStatusBarPanelsDialogAccess::Draft(D) == DeferredPanelsDraft);
			auto& Grid = Detail::TStatusBarPanelsDialogAccess::Grid(D);
			CHECK(Grid.HandleAllocated() &&
				NativeSendMessage(Grid.GetHandle(), LVM_GETITEMCOUNT, 0, 0) == static_cast<LRESULT>(DeferredPanelsDraft.GetCount()));
			D.FinishModal(TModalResult::Cancelled);
		} };
	Next = &PanelsNext;
	Detail::TStatusBarPanelsDialogAccess::Opened(+[](TStatusBarPanelsDialog& D)
		{
			const auto Before = Detail::TStatusBarPanelsDialogAccess::Draft(D).GetCount();
			Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
			Detail::TStatusBarPanelsDialogAccess::Add(D);
			DeferredPanelsDraft = Detail::TStatusBarPanelsDialogAccess::Draft(D);
			CHECK(!Detail::TStatusBarPanelsDialogAccess::Grid(D).HandleAllocated() && DeferredPanelsDraft.GetCount() == Before + 1);
			DeferredEditorWake = TDeferredForms::WakePosts(D);
			Next->Queue(D);
		});
	auto Panels = MakeComponent<TStatusBarPanelsDialog>(TConstructionContext(F.Ui));
	TStatusBarPanelsDialogOptions PanelOptions;
	PanelOptions.Value = TStatusBarPanelCollection{};
	CHECK(Panels->Execute(*F.Shell, PanelOptions, SW_HIDE).Result == TModalResult::Cancelled && !F.App.GetLastException());
	CHECK(Access::DeferredReceipts(*F.Shell, TDeferredFailureSource::EditorPreview) >= 2 && F.Snapshot().GetDocument() == Source.GetDocument() &&
		F.Session().GetUndoCount() == History);
}

unsigned DeferredImageCommitOpenings = 0;

void DesignerInertDialogConstruction()
{
	TFixture F;
	DeferredDesignerPump(*F.Shell,
		[]
		{
			return true;
		});
	auto Owner = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	TDeferredForms::WithPump(
		*F.Shell,
		+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& Owner = *static_cast<TForm*>(Data);
			const auto Before = TDeferredForms::Counts(Form);
			const auto Registry = TDeferredForms::ObservePump(Form, Pump);
			const auto Layouts = Detail::TLayoutTestAccess::LayoutQueueLength(Form);
			const auto Components = Owner.GetComponentCount(), Wake = TDeferredForms::WakePosts(Form);
			MSG Queued{};
			const bool HadQueue = PeekMessageW(&Queued, nullptr, WM_APP, 0xBFFF, PM_NOREMOVE) != FALSE;
			CHECK(!HadQueue);
			const auto Unchanged = [&]
			{
				const auto After = TDeferredForms::Counts(Form);
				CHECK(After.Endpoints == Before.Endpoints && After.ModalFrames == Before.ModalFrames && After.EnableLeases == Before.EnableLeases);
				const auto Current = TDeferredForms::ObservePump(Form, Pump);
				CHECK(Current.Forms == Registry.Forms && Current.Widgets == Registry.Widgets && Current.Bars == Registry.Bars);
				CHECK(Detail::TLayoutTestAccess::LayoutQueueLength(Form) == Layouts);
				CHECK(Owner.GetComponentCount() == Components);
				CHECK(TDeferredForms::WakePosts(Form) == Wake);
				MSG CurrentMessage{};
				const bool HasQueue = PeekMessageW(&CurrentMessage, nullptr, WM_APP, 0xBFFF, PM_NOREMOVE) != FALSE;
				CHECK(HasQueue == HadQueue);
				CHECK(!HasQueue ||
					(CurrentMessage.hwnd == Queued.hwnd && CurrentMessage.message == Queued.message && CurrentMessage.wParam == Queued.wParam &&
						CurrentMessage.lParam == Queued.lParam));
			};
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Owner.Create<TStringListDialog>();
				}));
			Unchanged();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Owner.Create<TImageListDialog>();
				}));
			Unchanged();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Owner.Create<TStatusBarPanelsDialog>();
				}));
			Unchanged();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Owner.Create<TFileFiltersDialog>();
				}));
			Unchanged();
		},
		Owner.get());
	CHECK(!F.App.GetLastException());
}
