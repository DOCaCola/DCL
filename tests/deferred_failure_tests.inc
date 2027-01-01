using TDeferredSource = TDeferredFailureSource;

struct TDeferredButtonSourceMutation
{
	TAction& Action;
	bool Entered = false;
	unsigned NativeCaptions = 0;
	std::exception_ptr Error;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TDeferredButtonSourceMutation*>(Data);
		if (M == WM_SETTEXT)
			++S.NativeCaptions;
		if (M == WM_SETTEXT && !std::exchange(S.Entered, true))
			try
			{
				S.Action.SetCaption(L"Newer source caption");
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(W, Message, Id);
		return DefSubclassProc(W, M, A, B);
	}
};

struct TDeferredReceiver : TComponent
{
	explicit TDeferredReceiver(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	unsigned Calls = 0;
	std::exception_ptr Error;
	TDeferredSource Source = TDeferredSource::Status;

	void Failed(std::exception_ptr E, TDeferredSource S)
	{
		++Calls;
		Error = std::move(E);
		Source = S;
	}
};

struct TDeferredBindingMutation
{
	TForm* Owner;
	TComponent* Victim;
	bool* Armed;

	TDeferredBindingMutation(TForm& F, TComponent& V, bool& A)
		: Owner(&F)
		, Victim(&V)
		, Armed(&A)
	{
	}

	TDeferredBindingMutation(const TDeferredBindingMutation& Other)
		: Owner(Other.Owner)
		, Victim(Other.Victim)
		, Armed(Other.Armed)
	{
		if (std::exchange(*Armed, false))
			Owner->Erase(*Victim);
	}

	void operator()(std::exception_ptr, TDeferredSource) const noexcept
	{
	}
};
template<class F>
concept TDeferredBindable = requires(TDeferredFailureEvent& E, TDeferredReceiver& R, F Fcn) { E.BindRuntime(R, Fcn); };
static_assert(TDeferredBindable<void (*)(std::exception_ptr, TDeferredSource)>);
static_assert(!TDeferredBindable<void (*)(std::exception_ptr)>);
static_assert(!TDeferredBindable<int (*)(std::exception_ptr, TDeferredSource)>);
static_assert(!TDeferredBindable<void (*)(const std::exception_ptr&, TDeferredSource)>);

void DeferredEventContract()
{
	TUiContext Ui;
	TApplication App(Ui), Alias(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Receiver = Form->Create<TDeferredReceiver>();
	const auto Error = std::make_exception_ptr(std::runtime_error("deferred event"));
	auto& Event = App.GetOnDeferredFailure();
	CHECK(&Event == &Alias.GetOnDeferredFailure());
	CHECK(Event.GetBindingKind() == TEventBindingKind::Empty);
	Event.Bind<&TDeferredReceiver::Failed>(Receiver);
	TPumpAccess::RaiseDeferred(*Form, Error, TDeferredSource::Status);
	CHECK(Receiver.Calls == 1 && Receiver.Error == Error && Receiver.Source == TDeferredSource::Status && !App.GetLastException());
	CHECK(Alias.GetLastDeferredFailure()->Exception == Error && Alias.GetLastDeferredFailure()->Source == TDeferredSource::Status);
	bool RecordedBeforeCallback = false;
	Event.BindRuntime(*Form,
		[&](std::exception_ptr E, TDeferredSource S)
		{
			RecordedBeforeCallback = Alias.GetLastDeferredFailure()->Exception == E && Alias.GetLastDeferredFailure()->Source == S;
			Event.Clear();
		});
	{
		TPumpAccess::RaiseDeferred(*Form, Error, TDeferredSource::Layout);
	}
	CHECK(RecordedBeforeCallback && Event.GetBindingKind() == TEventBindingKind::Empty && !App.GetLastException());
	unsigned First = 0, Second = 0;
	Event.BindRuntime(*Form,
		[&](std::exception_ptr, TDeferredSource)
		{
			++First;
			Event.BindRuntime(*Form,
				[&](std::exception_ptr, TDeferredSource)
				{
					++Second;
				});
			TPumpAccess::RaiseDeferred(*Form, Error, TDeferredSource::Menus);
			TPumpAccess::RaiseDeferred(*Form, Error, TDeferredSource::Menus);
		});
	TPumpAccess::RaiseDeferred(*Form, Error, TDeferredSource::Status);
	CHECK(First == 1 && Second == 0 && !App.GetLastException());
	TPumpAccess::DeliverDeferred(*Form);
	CHECK(First == 1 && Second == 1 && !App.GetLastException());
	auto& Victim = Form->Create<TDeferredReceiver>();
	const TComponentRef<TDeferredReceiver> VictimRef(Victim);
	bool Mutate = true;
	TDeferredBindingMutation CandidateMutation(*Form, Victim, Mutate);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Event.BindRuntime(Victim, CandidateMutation);
		}));
	CHECK(!VictimRef && Event.GetReceiver().Get() == Form.get() && !App.GetLastException());
	TUiContext Other;
	auto Foreign = MakeComponent<TForm>(TConstructionContext(Other));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Event.BindRuntime(*Foreign, [](std::exception_ptr, TDeferredSource) {});
		}));
	auto& Ephemeral = Form->Create<TDeferredReceiver>();
	const TComponentRef<TDeferredReceiver> EphemeralRef(Ephemeral);
	Event.BindRuntime(Ephemeral,
		[&](std::exception_ptr, TDeferredSource)
		{
			Form->Erase(Ephemeral);
		});
	TPumpAccess::RaiseDeferred(*Form, Error, TDeferredSource::ControlViews);
	CHECK(!EphemeralRef && !App.GetLastException());
	Event.BindRuntime(*Form,
		[&](std::exception_ptr, TDeferredSource)
		{
			++Second;
		});
}

void DeferredEventFatalContract()
{
	const auto Error = std::make_exception_ptr(std::runtime_error("unhandled deferred"));
	for (unsigned Mode = 0; Mode < 3; ++Mode)
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
		const auto HandlerError = std::make_exception_ptr(std::runtime_error("deferred handler failed"));
		if (Mode == 1)
		{
			auto& Receiver = Form->Create<TDeferredReceiver>();
			App.GetOnDeferredFailure().Bind<&TDeferredReceiver::Failed>(Receiver);
			Form->Erase(Receiver);
		}
		if (Mode == 2)
			App.GetOnDeferredFailure().BindRuntime(*Form,
				[&](std::exception_ptr, TDeferredSource)
				{
					std::rethrow_exception(HandlerError);
				});
		TPumpAccess::RaiseDeferred(*Form, Error, TDeferredSource::Buttons);
		CHECK(App.GetLastException() != nullptr && App.GetLastDeferredFailure()->Exception == Error);
		if (Mode != 2)
			CHECK(App.GetLastException() == Error);
		else
		{
			try
			{
				std::rethrow_exception(App.GetLastException());
			}
			catch (const std::runtime_error& E)
			{
				CHECK(typeid(E) == typeid(std::runtime_error) && std::string_view(E.what()) == "deferred handler failed");
			}
		}
		Callbacks.ExpectReported(App.GetLastException());
	}
}

void DeferredFrameworkViews()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	Form->Visible = false;
	auto& Actions = Form->Create<TActionList>();
	auto& Action = Actions.Add();
	Action.SetCaption(L"Initial command");
	Action.SetShortcut(TShortcut{ 'Q', true });
	Form->SetActionList(TComponentRef<TActionList>(Actions));
	auto& Menu = Form->Create<TMainMenu>();
	auto& File = Menu.AddItem(TMenuItemKind::Submenu);
	File.SetCaption(L"File");
	File.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Action));
	auto& Tools = Form->Create<TToolBar>();
	Tools.Parent = Form.get();
	Tools.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Action));
	auto& Button = Form->Create<TButton>();
	Button.Parent = Form.get();
	Button.SetAction(TComponentRef<TAction>(Action));
	auto& Status = Form->Create<TStatusBar>();
	Status.Parent = Form.get();
	Status.SetPanels(std::array{ TStatusBarPanel{ L"Initial", -1 } });
	auto& Tree = Form->Create<TTreeView>();
	Tree.Parent = Form.get();
	Tree.SetGeometry(Dcl::TChildGeometry{ { 0, 80 }, 180, 120 });
	auto& List = Form->Create<TListView>();
	List.Parent = Form.get();
	List.SetGeometry(Dcl::TChildGeometry{ { 200, 80 }, 180, 120 });
	Form->SetMainMenu(TComponentRef<TMainMenu>(Menu));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	const auto RootWindow = Form->GetHandle();
	unsigned Receipts = 0;
	TDeferredSource Source = TDeferredSource::Continuations;
	std::exception_ptr LastError;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr Error, TDeferredSource S)
		{
			CHECK(Error && !App.GetLastException());
			++Receipts;
			Source = S;
			LastError = Error;
		});
	TPumpNoop Noop;
	CHECK(SetWindowSubclass(RootWindow, TPumpNoop::Message, 0x7E3, reinterpret_cast<DWORD_PTR>(&Noop)));
	const auto Natural = [&]
	{
		TPumpAccess::WithPump(
			*Form,
			+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& P = *static_cast<TPumpNoop*>(Data);
				const auto Before = P.Calls;
				int Quit = 0;
				CHECK(PostMessageW(F.GetHandle(), TPumpNoop::MessageId, 0x12345, 0x45678));
				while (P.Calls == Before)
					CHECK(TPumpAccess::PumpStep(F, Pump, Quit));
				CHECK(P.Calls == Before + 1);
			},
			&Noop);
		CHECK(Form->GetHandle() == RootWindow && !App.GetLastException());
	};
	Natural();
	const auto BeforeRecovery = Detail::TBarTestAccess::InstalledView(Tools);
	CHECK(BeforeRecovery.Window == Tools.GetHandle() && BeforeRecovery.Entries &&
		BeforeRecovery.InstalledMembers == BeforeRecovery.CanonicalMembers && !BeforeRecovery.Completing);
	const auto BeforeAddCount = Actions.GetActionCount();
	const auto BeforeAddTable = Actions.GetAcceleratorHandle();
	const auto BeforeAddNative = Detail::TCommandTestAccess::Counts();
	Actions.Add();
	const auto Count = Actions.GetActionCount();
	const auto AfterAddNative = Detail::TCommandTestAccess::Counts();
	const auto AfterAddView = Detail::TBarTestAccess::InstalledView(Tools);
	std::printf(
		"DEFERRED_ACCELERATOR_ADD_QUIET fixture=views receipts=%u actions=%zu/%zu table_same=%d native_generation=%llu/%llu tables=%llu/%llu menus=%llu/%llu%c",
		Receipts, Count, BeforeAddCount, Actions.GetAcceleratorHandle() == BeforeAddTable, AfterAddView.NativeGeneration,
		BeforeRecovery.NativeGeneration, AfterAddNative.TablesCreated, BeforeAddNative.TablesCreated, AfterAddNative.MenusCreated,
		BeforeAddNative.MenusCreated, 10);
	CHECK(!Receipts && Count == BeforeAddCount + 1 && Actions.GetAcceleratorHandle() == BeforeAddTable &&
		AfterAddView.NativeGeneration == BeforeRecovery.NativeGeneration);
	CHECK(AfterAddNative.TablesCreated == BeforeAddNative.TablesCreated && AfterAddNative.TablesDestroyed == BeforeAddNative.TablesDestroyed &&
		AfterAddNative.MenusCreated == BeforeAddNative.MenusCreated && AfterAddNative.MenusDestroyed == BeforeAddNative.MenusDestroyed);
	Detail::TCommandTestAccess::InvalidateAcceleratorsForTesting(*Form);
	const auto Seeded = Detail::TCommandTestAccess::ObservePending(*Form);
	std::printf("DEFERRED_ACCELERATOR_OWNER_SEED fixture=views pending=%d failed=%d receipts=%u%c", Seeded.Pending, Seeded.Failed, Receipts, 10);
	CHECK(Seeded.Pending && !Seeded.Failed && !Receipts);
	Detail::TCommandTestAccess::Fail(Detail::TCommandFault::AcceleratorCreate);
	Detail::TFormAccess::UpdateCommandsNoThrow(*Form);
	const auto Failed = Detail::TCommandTestAccess::ObservePending(*Form);
	const auto Failure = App.GetLastDeferredFailure();
	std::printf("DEFERRED_ACCELERATOR_OWNER_FAILURE fixture=views receipts=%u source=%u failed=%d pending=%d same_error=%d%c", Receipts,
		static_cast<unsigned>(Source), Failed.Failed, Failed.Pending, Failure && Failure->Exception == LastError, 10);
	CHECK(Failed.Failed && !Failed.Pending && Failure && Failure->Exception == LastError && Failure->Source == TDeferredSource::Accelerators);
	CHECK(Receipts == 1 && Source == TDeferredSource::Accelerators && Actions.GetActionCount() == Count && !App.GetLastException());
	const auto ReleasedView = Detail::TBarTestAccess::InstalledView(Tools);
	CHECK(!Tools.HandleAllocated() && !ReleasedView.Window && !ReleasedView.Entries && !ReleasedView.InstalledMembers && !ReleasedView.Completing &&
		ReleasedView.CanonicalMembers == BeforeRecovery.CanonicalMembers);
	Natural();
	const auto RecoveredView = Detail::TBarTestAccess::InstalledView(Tools);
	CHECK(RecoveredView.Window == Tools.GetHandle() && RecoveredView.NativeGeneration > BeforeRecovery.NativeGeneration && RecoveredView.Entries &&
		RecoveredView.InstalledMembers == RecoveredView.CanonicalMembers && !RecoveredView.Completing);
	std::printf(
		"ACTION_TOOLBAR_RECOVERY old_native=%llu new_native=%llu released_entries=0 released_members=0 released_completing=0 canonical_retained=1 fresh_installed=1%c",
		static_cast<unsigned long long>(BeforeRecovery.NativeGeneration), static_cast<unsigned long long>(RecoveredView.NativeGeneration), 10);
	CHECK(Actions.GetAcceleratorHandle() && Menu.GetHandle() && Tools.HandleAllocated() && Button.HandleAllocated());
	Detail::TCommandTestAccess::Fail(Detail::TCommandFault::MenuPresent);
	Action.SetChecked(true);
	CHECK(Receipts == 2 && Source == TDeferredSource::Menus && Action.GetChecked() && !App.GetLastException());
	Natural();
	CHECK(Menu.GetHandle());
	Detail::TBarTestAccess::Fail(Detail::TBarFault::ToolBarPublish);
	Action.SetChecked(false);
	CHECK(Receipts == 3 && Source == TDeferredSource::ToolBars && !Action.GetChecked() && !Tools.HandleAllocated());
	Natural();
	CHECK(Tools.HandleAllocated());
	Detail::TBarTestAccess::Fail(Detail::TBarFault::StatusPublish);
	Status.SetPanelText(0, L"Committed status");
	CHECK(Receipts == 4 && Source == TDeferredSource::Status && Status.GetPanels().GetPanel(0).Text == L"Committed status" &&
		!Status.HandleAllocated());
	Natural();
	CHECK(Status.HandleAllocated());
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
	auto& Node = Tree.AddNode({}, L"Committed tree node");
	CHECK(Receipts == 5 && Source == TDeferredSource::ControlViews && Node.GetText() == L"Committed tree node" && !Tree.HandleAllocated());
	Natural();
	CHECK(Tree.HandleAllocated());
	const TListItemCollection Items(std::array{ TListViewItem{ "committed-list-item", L"Committed list item" } });
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
	List.SetItems(Items);
	CHECK(Receipts == 6 && Source == TDeferredSource::ControlViews && List.GetItems() == Items && !List.HandleAllocated());
	Natural();
	CHECK(List.HandleAllocated() && List.GetItems() == Items && NativeSendMessage(List.GetHandle(), LVM_GETITEMCOUNT, 0, 0) == 1);

	auto& Replacement = Actions.GetAction(1);
	Replacement.SetCaption(L"Prepared source caption");
	auto Binding = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(Replacement) } });
	TDeferredButtonSourceMutation Mutation{ Replacement };
	const auto BeforeMutation = Receipts;
	const auto BeforeMutationWindow = Button.GetHandle();
	const auto BeforeBinding = Detail::TCommandTestAccess::ObservePending(*Form);
	const auto CaptionIs = [&](std::wstring_view Expected)
	{
		std::array<wchar_t, 64> Caption{};
		return GetWindowTextW(Button.GetHandle(), Caption.data(), 64) == static_cast<int>(Expected.size()) &&
			std::wstring_view(Caption.data()) == Expected;
	};
	const auto MutationBoundary = [&](const char* Phase)
	{
		std::array<wchar_t, 64> Caption{};
		GetWindowTextW(Button.GetHandle(), Caption.data(), 64);
		const auto Now = Detail::TCommandTestAccess::ObservePending(*Form);
		std::printf("PREPARED_BUTTON_REENTRY_REVISION phase=%s before=%llu current=%llu epoch_before=%llu epoch_current=%llu native_captions=%u%c",
			Phase, static_cast<unsigned long long>(BeforeBinding.Revision), static_cast<unsigned long long>(Now.Revision),
			static_cast<unsigned long long>(BeforeBinding.Epoch), static_cast<unsigned long long>(Now.Epoch), Mutation.NativeCaptions, 10);
		std::printf(
			"PREPARED_BUTTON_REENTRY_BOUNDARY phase=%s entered=%d mutation_error=%d published=%d receipts=%u/%u window=%p/%p live=%d pending=%d app_error=%d caption=[%ls]\n",
			Phase, Mutation.Entered, static_cast<bool>(Mutation.Error), Binding.WasPublished(), BeforeMutation, Receipts, BeforeMutationWindow,
			Button.GetHandle(), Button.HandleAllocated(), Detail::TCommandTestAccess::Pending(*Form), static_cast<bool>(App.GetLastException()),
			Caption.data());
	};
	CHECK(SetWindowSubclass(Button.GetHandle(), TDeferredButtonSourceMutation::Message, 0x7E39, reinterpret_cast<DWORD_PTR>(&Mutation)));
	Binding.Apply();
	MutationBoundary("after-binding");
	CHECK(Mutation.Entered && !Mutation.Error && Binding.WasPublished() && Receipts == BeforeMutation && Button.GetHandle() == BeforeMutationWindow &&
		Button.GetAction().Get() == &Replacement && Replacement.GetCaption() == L"Newer source caption" && !App.GetLastException());
	CHECK(!Detail::TCommandTestAccess::Pending(*Form) && CaptionIs(L"Newer source caption"));
	Natural();
	CHECK(Button.HandleAllocated());
	MutationBoundary("after-queued-noop");

	CHECK(Button.GetHandle() == BeforeMutationWindow && Receipts == BeforeMutation && !Detail::TCommandTestAccess::Pending(*Form) &&
		CaptionIs(L"Newer source caption"));
	const auto Idle = [&]
	{
		unsigned Updates = 0;
		Replacement.GetOnUpdate().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Updates;
				if (Updates == 1)
					CHECK(PostMessageW(Form->GetHandle(), TPumpNoop::MessageId, 0x12345, 0x45678));
			});
		struct TReceipt
		{
			TPumpNoop& Noop;
			unsigned Before;
		} Receipt{ Noop, Noop.Calls };
		TPumpAccess::WithPump(
			*Form,
			+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& Receipt = *static_cast<TReceipt*>(Data);
				int Quit = 0;
				while (Receipt.Noop.Calls == Receipt.Before)
					CHECK(TPumpAccess::PumpStep(F, Pump, Quit));
			},
			&Receipt);
		Replacement.GetOnUpdate().Clear();
		CHECK(Updates == 1 && Noop.Calls == Receipt.Before + 1);
		return Updates;
	};
	const auto BeforeIdle = Mutation.NativeCaptions;
	const auto Updates = Idle();
	CHECK(Mutation.NativeCaptions == BeforeIdle && CaptionIs(L"Newer source caption") && !Detail::TCommandTestAccess::Pending(*Form) &&
		Button.GetHandle() == BeforeMutationWindow && Receipts == BeforeMutation && !App.GetLastException());
	MutationBoundary("after-idle");
	Replacement.SetCaption(L"Prepared source caption");
	CHECK(CaptionIs(L"Prepared source caption") && !Detail::TCommandTestAccess::Pending(*Form));
	Replacement.SetCaption(L"Newer source caption");
	CHECK(!Detail::TCommandTestAccess::Pending(*Form) && CaptionIs(L"Newer source caption"));
	Natural();
	CHECK(!Detail::TCommandTestAccess::Pending(*Form) && CaptionIs(L"Newer source caption"));
	const auto OrdinaryBefore = Mutation.NativeCaptions;
	const auto OrdinaryUpdates = Idle();
	CHECK(Mutation.NativeCaptions == OrdinaryBefore && CaptionIs(L"Newer source caption") && !Detail::TCommandTestAccess::Pending(*Form) &&
		Button.GetHandle() == BeforeMutationWindow && Receipts == BeforeMutation && !App.GetLastException());
	CHECK(RemoveWindowSubclass(Button.GetHandle(), TDeferredButtonSourceMutation::Message, 0x7E39));
	std::printf(
		"PREPARED_BUTTON_REENTRY published_binding=1 newer_source=1 window_preserved=1 deferred_errors=0 queued_noop_pending=0 idle_updates=%u idle_publications=0 ordinary_idle_updates=%u ordinary_publications=0 pending=0 synchronous_latest=1\n",
		Updates, OrdinaryUpdates);
	CHECK(Form->GetHandle() == RootWindow && !App.GetLastException());
}

void DeferredApplicationOrigin()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks("application update failed");
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Actions = Form->Create<TActionList>();
	auto& Action = Actions.Add();
	Form->SetActionList(TComponentRef<TActionList>(Actions));
	unsigned Deferred = 0;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr, TDeferredSource)
		{
			++Deferred;
		});
	Action.GetOnUpdate().BindRuntime(*Form,
		[](TComponent&)
		{
			throw std::runtime_error("application update failed");
		});
	Detail::TFormAccess::UpdateCommandsNoThrow(*Form);
	CHECK(Deferred == 0 && App.GetLastException() != nullptr && !App.GetLastDeferredFailure());
}

struct TDeferredResizeForm : TForm
{
	explicit TDeferredResizeForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	bool Fail = false;
	unsigned Calls = 0;

	void Resize(Dcl::TPixelSize) override
	{
		if (std::exchange(Fail, false))
		{
			++Calls;
			throw std::runtime_error("application resize failed");
		}
	}
};

void DeferredVirtualOrigin()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks("application resize failed");
	Callbacks.Enter(App);
	auto Form = MakeComponent<TDeferredResizeForm>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	unsigned Deferred = 0;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr, TDeferredSource)
		{
			++Deferred;
		});
	RECT Bounds{};
	CHECK(GetWindowRect(Form->GetHandle(), &Bounds));
	Form->Fail = true;
	CHECK(SetWindowPos(Form->GetHandle(), nullptr, 0, 0, Bounds.right - Bounds.left + 17, Bounds.bottom - Bounds.top + 19,
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
	CHECK(Form->Calls == 1 && Deferred == 0 && App.GetLastException() != nullptr && !App.GetLastDeferredFailure());
}

void DeferredAdornment()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Surface = Form->Create<TDesignSurface>();
	Surface.Parent = Form.get();
	Surface.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 300 });
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
	auto& Popup = Root->Create<TContextMenu>();
	Popup.AddItem(TMenuItemKind::Command).SetCaption(L"Owned preview");
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	Surface.Attach(*Root);
	Surface.RefreshView();
	Surface.OpenContextMenu(TComponentRef<TContextMenu>(Popup), { 10, 10 });
	const auto Plane = Detail::TDesignTestAccess::Plane(Surface);
	CHECK(Plane && Surface.IsViewActive());
	unsigned Receipts = 0;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr E, TDeferredSource S)
		{
			CHECK(E && S == TDeferredSource::Adornments && !Surface.IsViewActive() && !Detail::TDesignTestAccess::Plane(Surface));
			++Receipts;
		});
	const auto Dc = CreateCompatibleDC(nullptr);
	CHECK(Dc);
	Detail::TDesignTestAccess::Fail(Detail::TDesignFault::PlanePaint);
	NativeSendMessage(Plane, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc), PRF_CLIENT);
	CHECK(DeleteDC(Dc));
	CHECK(Receipts == 1 && !App.GetLastException() && Popup.GetItemCount() == 1);
	Surface.RefreshView();
	Surface.OpenContextMenu(TComponentRef<TContextMenu>(Popup), { 10, 10 });
	CHECK(Surface.IsViewActive() && Detail::TDesignTestAccess::Plane(Surface) && !App.GetLastException());
}

struct TDeferredRepeat
{
	static constexpr UINT MessageId = WM_APP + 0x7E4;
	TForm& Form;
	TApplication& App;
	unsigned& Receipts;
	std::uint64_t Before;
	unsigned Phase = 0;
	bool Done = false;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& R = *reinterpret_cast<TDeferredRepeat*>(Data);
		if (M == MessageId)
		{
			++R.Phase;
			CHECK(!R.App.GetLastException());
			const auto State = Detail::TCommandTestAccess::ObservePending(R.Form);
			std::printf("DEFERRED_ACCELERATOR_REPEAT_TURN phase=%u receipts=%u pending=%d failed=%d wake_posts=%llu/%llu%c", R.Phase, R.Receipts,
				State.Pending, State.Failed, TPumpAccess::WakePosts(R.Form), R.Before, 10);
			if (R.Phase <= 2)
			{
				CHECK(R.Receipts >= 2 && R.Receipts <= 3);
				CHECK(TPumpAccess::WakePosts(R.Form) == R.Before);
				CHECK(PostMessageW(W, MessageId, 0, 0));
			}
			else
			{
				CHECK(R.Phase == 3 && R.Receipts == 3);
				CHECK(R.Form.GetActionList().Get()->GetAcceleratorHandle());
				R.Done = true;
				PostQuitMessage(73705);
			}
			return 0;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(W, Message, Id);
		return DefSubclassProc(W, M, A, B);
	}
};

void DeferredRepeatedRecovery()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Actions = Form->Create<TActionList>();
	auto& Action = Actions.Add();
	Action.SetShortcut(TShortcut{ 'Q', true });
	Form->SetActionList(TComponentRef<TActionList>(Actions));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	unsigned Receipts = 0;
	std::optional<std::uint64_t> LastReceiptTurn;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr E, TDeferredSource S)
		{
			CHECK(E && S == TDeferredSource::Accelerators);
			const auto Turn = TPumpAccess::CurrentTurn(*Form);
			CHECK(!LastReceiptTurn || *LastReceiptTurn != Turn);
			LastReceiptTurn = Turn;
			++Receipts;
			const auto State = Detail::TCommandTestAccess::ObservePending(*Form);
			const auto Failure = App.GetLastDeferredFailure();
			std::printf("DEFERRED_ACCELERATOR_REPEAT_REPORT receipts=%u source=%u turn=%llu pending=%d failed=%d wake_posts=%llu same_error=%d%c",
				Receipts, static_cast<unsigned>(S), Turn, State.Pending, State.Failed, TPumpAccess::WakePosts(*Form),
				Failure && Failure->Exception == E, 10);
			CHECK(Failure && Failure->Exception == E && Failure->Source == S);
			if (Receipts < 3)
				Detail::TCommandTestAccess::Fail(Detail::TCommandFault::AcceleratorCreate);
		});
	const auto BeforeAddTable = Actions.GetAcceleratorHandle();
	const auto BeforeAddNative = Detail::TCommandTestAccess::Counts();
	const auto BeforeAddCount = Actions.GetActionCount();
	const auto BeforeAddGeneration = Detail::TFormTestAccess::NativeWindowGeneration(*Form);
	Actions.Add();
	const auto AfterAddNative = Detail::TCommandTestAccess::Counts();
	std::printf("DEFERRED_ACCELERATOR_ADD_QUIET fixture=repeat receipts=%u actions=%zu/%zu table_same=%d native_generation=%llu/%llu%c", Receipts,
		Actions.GetActionCount(), BeforeAddCount, Actions.GetAcceleratorHandle() == BeforeAddTable,
		Detail::TFormTestAccess::NativeWindowGeneration(*Form), BeforeAddGeneration, 10);
	CHECK(!Receipts && Actions.GetActionCount() == BeforeAddCount + 1 && Actions.GetAcceleratorHandle() == BeforeAddTable &&
		Detail::TFormTestAccess::NativeWindowGeneration(*Form) == BeforeAddGeneration);
	CHECK(AfterAddNative.TablesCreated == BeforeAddNative.TablesCreated && AfterAddNative.TablesDestroyed == BeforeAddNative.TablesDestroyed &&
		AfterAddNative.MenusCreated == BeforeAddNative.MenusCreated && AfterAddNative.MenusDestroyed == BeforeAddNative.MenusDestroyed);
	Detail::TCommandTestAccess::InvalidateAcceleratorsForTesting(*Form);
	const auto Seeded = Detail::TCommandTestAccess::ObservePending(*Form);
	std::printf("DEFERRED_ACCELERATOR_OWNER_SEED fixture=repeat pending=%d failed=%d receipts=%u%c", Seeded.Pending, Seeded.Failed, Receipts, 10);
	CHECK(Seeded.Pending && !Seeded.Failed && !Receipts);
	Detail::TCommandTestAccess::Fail(Detail::TCommandFault::AcceleratorCreate);
	Detail::TFormAccess::UpdateCommandsNoThrow(*Form);
	CHECK(Receipts == 1 && !App.GetLastException());
	TDeferredRepeat R{ *Form, App, Receipts, TPumpAccess::WakePosts(*Form) };
	CHECK(SetWindowSubclass(Form->GetHandle(), TDeferredRepeat::Message, 0x7E4, reinterpret_cast<DWORD_PTR>(&R)));
	CHECK(PostMessageW(Form->GetHandle(), TDeferredRepeat::MessageId, 0, 0));
	CHECK(App.Run(*Form) == 73705 && R.Done && Receipts == 3 && !App.GetLastException());
}

bool DeferredLayoutFault = false;

void DeferredLayoutOrder(bool Apply)
{
	if (Apply && std::exchange(DeferredLayoutFault, false))
		throw std::runtime_error("deferred native order");
}

void DeferredLayout()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& A = Form->Create<TButton>();
	A.Parent = Form.get();
	auto& B = Form->Create<TButton>();
	B.Parent = Form.get();
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	const auto Window = Form->GetHandle();
	auto& Child = Form->Create<TButton>();
	Child.Parent = Form.get();
	Detail::TLayoutTestAccess::BeforeZOrder(Form.get(), DeferredLayoutOrder);
	DeferredLayoutFault = true;
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			Child.Realize();
		}));
	CHECK(!Child.HandleAllocated() && Form->GetHandle() == Window && Detail::TLayoutTestAccess::ZOrderStale(*Form));
	unsigned Receipts = 0;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr E, TDeferredSource S)
		{
			CHECK(E && S == TDeferredSource::Layout && Form->GetLayoutPending());
			++Receipts;
		});
	// The failed child's HWND has gone. Leave an actual sibling move for the recovery pass.
	CHECK(SetWindowPos(A.GetHandle(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE));
	DeferredLayoutFault = true;
	TPumpAccess::WithPump(
		*Form,
		+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
		{
			int Quit = 0;
			while (!*static_cast<unsigned*>(Data))
				CHECK(TPumpAccess::PumpStep(F, Pump, Quit));
		},
		&Receipts);
	CHECK(Receipts == 1 && Form->GetHandle() == Window && Form->GetLayoutPending() && !App.GetLastException());
	CHECK(Detail::TLayoutTestAccess::FailureState(*Form).Quiescent);
	Detail::TLayoutTestAccess::BeforeZOrder(nullptr, nullptr);
	TPumpNoop Noop;
	CHECK(SetWindowSubclass(Window, TPumpNoop::Message, 0x7E3, reinterpret_cast<DWORD_PTR>(&Noop)));
	TPumpAccess::WithPump(
		*Form,
		+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& P = *static_cast<TPumpNoop*>(Data);
			int Quit = 0;
			CHECK(PostMessageW(F.GetHandle(), TPumpNoop::MessageId, 1, 2));
			while (!P.Calls)
				CHECK(TPumpAccess::PumpStep(F, Pump, Quit));
		},
		&Noop);
	CHECK(Receipts == 1 && Form->GetHandle() == Window && !Form->GetLayoutPending() && !Detail::TLayoutTestAccess::ZOrderStale(*Form) &&
		Form->GetLayoutStatus() == TLayoutStatus::Ready && !App.GetLastException());
}

void DeferredNeverPublished()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	const auto RootWindow = Form->GetHandle();
	unsigned Receipts = 0;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr, TDeferredSource)
		{
			++Receipts;
		});
	auto& Tools = Form->Create<TToolBar>();
	Tools.Parent = Form.get();
	Tools.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Not yet published");
	Detail::TBarTestAccess::Fail(Detail::TBarFault::ToolBarPublish);
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			Tools.Realize();
		}));
	CHECK(!Tools.HandleAllocated() && Form->GetHandle() == RootWindow && !App.GetLastException() && !App.GetLastDeferredFailure() && Receipts == 0);
	Detail::TFormAccess::UpdateCommandsNoThrow(*Form);
	TPumpNoop Noop;
	CHECK(SetWindowSubclass(RootWindow, TPumpNoop::Message, 0x7E3, reinterpret_cast<DWORD_PTR>(&Noop)));
	TPumpAccess::WithPump(
		*Form,
		+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& P = *static_cast<TPumpNoop*>(Data);
			int Quit = 0;
			CHECK(PostMessageW(F.GetHandle(), TPumpNoop::MessageId, 1, 2));
			while (!P.Calls)
				CHECK(TPumpAccess::PumpStep(F, Pump, Quit));
		},
		&Noop);
	CHECK(!Tools.HandleAllocated() && Form->GetHandle() == RootWindow && !App.GetLastException() && Receipts == 0);
}

struct TDeferredFrameworkResizeForm : TForm
{
	explicit TDeferredFrameworkResizeForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Failures = 0, Calls = 0;

	void Resize(Dcl::TPixelSize) override
	{
		Detail::FrameworkCallback(
			[&]
			{
				++Calls;
				if (Failures)
				{
					--Failures;
					throw std::runtime_error("framework resize projection");
				}
			});
	}
};

void DeferredFrameworkResize()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TDeferredFrameworkResizeForm>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	TPumpNoop Noop;
	CHECK(SetWindowSubclass(Form->GetHandle(), TPumpNoop::Message, 0x7E3, reinterpret_cast<DWORD_PTR>(&Noop)));
	const auto Natural = [&]
	{
		TPumpAccess::WithPump(
			*Form,
			+[](TForm& F, Detail::TPumpFrame& P, void* Data)
			{
				auto& N = *static_cast<TPumpNoop*>(Data);
				const auto Before = N.Calls;
				int Quit = 0;
				CHECK(PostMessageW(F.GetHandle(), TPumpNoop::MessageId, 0, 0));
				while (N.Calls == Before)
					CHECK(TPumpAccess::PumpStep(F, P, Quit));
			},
			&Noop);
	};
	Natural();
	const auto Calls = Form->Calls;
	const auto Window = Form->GetHandle();
	unsigned Receipts = 0;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr E, TDeferredSource Source)
		{
			CHECK(E && Source == TDeferredSource::Layout && Form->GetLayoutPending());
			++Receipts;
		});
	RECT Bounds{};
	CHECK(GetWindowRect(Window, &Bounds));
	Form->Failures = 1;
	CHECK(SetWindowPos(
		Window, nullptr, 0, 0, Bounds.right - Bounds.left + 17, Bounds.bottom - Bounds.top + 19, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
	CHECK(Receipts == 1 && Form->Calls == Calls + 1 && Form->GetLayoutPending() && !App.GetLastException());
	Natural();
	CHECK(Receipts == 1 && Form->Calls == Calls + 2 && !Form->GetLayoutPending() && Form->GetHandle() == Window && !App.GetLastException());
}

void DeferredLayoutRequeue()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
		Shell->Visible = false;
		auto& Surface = Shell->Create<TDesignSurface>();
		Surface.Parent = Shell.get();
		Surface.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 800, 600 });
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Visible = false;
		auto& Child = Root->Create<TPanel>();
		Child.Parent = Root.get();
		Child.Align = TAlign::Top;
		Child.SetGeometry(Dcl::TChildGeometry{ { 7, 9 }, 160, 40 });
		Shell->Realize();
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			Surface.Attach(*Root);
			Surface.RefreshView();
		}
		else
			Root->Realize();
		const auto Window = Child.GetHandle();
		Child.SetMinHeight(55);
		CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
		CHECK(Child.GetHandle() == Window && !Root->GetLayoutPending());
		CHECK(Child.GetLayoutStatus() == TLayoutStatus::Ready && Detail::TLayoutTestAccess::FailureState(*Root).Quiescent);
		if (Mode.GetCreationMode() == TCreationMode::Design)
			Surface.Detach();
	}
}

bool DeferredRetainedFault = false;

void DeferredRetainedOrder(bool Apply)
{
	if (Apply && DeferredRetainedFault)
		throw std::runtime_error("retained layout refusal");
}

void DeferredLayoutRetainedRequest()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& A = Form->Create<TButton>();
	A.Parent = Form.get();
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	const auto Window = Form->GetHandle();
	auto& B = Form->Create<TButton>();
	B.Parent = Form.get();
	Detail::TLayoutTestAccess::BeforeZOrder(Form.get(), DeferredRetainedOrder);
	DeferredRetainedFault = true;
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			B.Realize();
		}));
	// Once the failed HWND is released, refuse preparation of the retained request itself.
	Detail::TLayoutTestAccess::BeforeZOrder(
		Form.get(),
		+[](bool Applying)
		{
			DeferredRetainedOrder(!Applying);
		});
	unsigned Receipts = 0;
	App.GetOnDeferredFailure().BindRuntime(*Form,
		[&](std::exception_ptr E, TDeferredSource Source)
		{
			CHECK(E && Source == TDeferredSource::Layout);
			++Receipts;
		});
	TPumpAccess::WithPump(
		*Form,
		+[](TForm& F, Detail::TPumpFrame& P, void*)
		{
			int Quit = 0;
			MSG M{};
			const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
			while (PeekMessageW(&M, nullptr, 0, 0, PM_NOREMOVE) && std::chrono::steady_clock::now() < Deadline)
				CHECK(TPumpAccess::PumpStep(F, P, Quit));
			CHECK(!PeekMessageW(&M, nullptr, 0, 0, PM_NOREMOVE));
		},
		nullptr);
	CHECK(Receipts > 0 && !App.GetLastException() && Form->GetLayoutPending());
	CHECK(Detail::TLayoutTestAccess::FailureState(*Form).Queued && Detail::TLayoutTestAccess::FailureState(*Form).Quiescent);
	const auto Before = Receipts;
	DeferredRetainedFault = false;
	Detail::TLayoutTestAccess::RequestOnly(*Form);
	MSG Posted{};
	CHECK(PeekMessageW(&Posted, Form->GetHandle(), WM_APP + 0x4D2, WM_APP + 0x4D2, PM_NOREMOVE));
	TPumpAccess::WithPump(
		*Form,
		+[](TForm& F, Detail::TPumpFrame& P, void*)
		{
			int Quit = 0;
			while (F.GetLayoutPending())
				CHECK(TPumpAccess::PumpStep(F, P, Quit));
		},
		nullptr);
	CHECK(Receipts == Before && Form->GetHandle() == Window && !Form->GetLayoutPending() && !App.GetLastException());
	CHECK(Detail::TLayoutTestAccess::FailureState(*Form).Quiescent);
	Detail::TLayoutTestAccess::BeforeZOrder(nullptr, nullptr);
}

void DeferredActionLinkLifetime()
{
	for (const bool ControlsFirst : { false, true })
		for (unsigned Disposal = 0; Disposal < 3; ++Disposal)
		{
			const auto BeforeFailures = Failures;
			TUiContext Ui;
			TApplication App(Ui);
			TNativeCallbackScope Callbacks;
			Callbacks.Enter(App);
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->Visible = false;
			TActionList* Actions = nullptr;
			if (!ControlsFirst)
				Actions = &Form->Create<TActionList>();
			auto& Button = Form->Create<TButton>();
			Button.Parent = Form.get();
			auto& FirstBar = Form->Create<TToolBar>();
			FirstBar.Parent = Form.get();
			FirstBar.SetShowCaptions(true);
			auto& First = FirstBar.AddItem(TToolBarButtonStyle::Push);
			auto& Second = FirstBar.AddItem(TToolBarButtonStyle::Push);
			auto& SecondBar = Form->Create<TToolBar>();
			SecondBar.Parent = Form.get();
			SecondBar.SetShowCaptions(true);
			auto& Third = SecondBar.AddItem(TToolBarButtonStyle::Push);
			if (ControlsFirst)
				Actions = &Form->Create<TActionList>();
			Form->SetActionList(TComponentRef<TActionList>(*Actions));
			auto& Action = Actions->Add();
			Action.Caption = L"Shared source";
			auto& Next = Actions->Add();
			Next.Caption = L"Replacement source";
			unsigned Executions = 0;
			for (auto* A : { &Action, &Next })
				A->GetOnExecute().BindRuntime(*Form,
					[&](TComponent&)
					{
						++Executions;
					});
			// Late binding reverses construction order; one owner has two links.
			Third.SetAction(TComponentRef<TAction>(Action));
			Second.SetAction(TComponentRef<TAction>(Action));
			Button.SetAction(TComponentRef<TAction>(Action));
			First.SetAction(TComponentRef<TAction>(Action));
			RealizeHost(*Form, TDesktopPolicy::Hidden);
			const TComponentRef<TForm> FormRef(*Form);
			const TComponentRef<TAction> ActionRef(Action), NextRef(Next);
			const TComponentRef<TButton> ButtonRef(Button);
			const TComponentRef<TToolBar> FirstBarRef(FirstBar), SecondBarRef(SecondBar);
			const TComponentRef<TToolBarButton> FirstRef(First), SecondRef(Second), ThirdRef(Third);
			{
				auto ButtonEdit =
					Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(Next) } });
				auto ItemEdit =
					First.StaticClass().PrepareEdit(First, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(Next) } });
				auto DetachEdit = Third.StaticClass().PrepareEdit(Third, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>{} } });
				CHECK(ButtonEdit.IsCurrent() && ItemEdit.IsCurrent() && DetachEdit.IsCurrent());
				if (Disposal == 1)
				{
					Actions->Erase(Action);
					CHECK(!ActionRef && NextRef && ButtonRef && FirstRef && ThirdRef);
					CHECK(!ButtonEdit.IsCurrent() && !ItemEdit.IsCurrent() && !DetachEdit.IsCurrent());
				}
				else if (Disposal == 2)
				{
					FirstBar.Erase(First);
					CHECK(!FirstRef && SecondRef);
					Action.Caption = L"One same-owner link remains";
					std::array<wchar_t, 80> Text{};
					CHECK(GetWindowTextW(Button.GetHandle(), Text.data(), static_cast<int>(Text.size())) > 0);
					CHECK(std::wstring_view(Text.data()) == Action.GetCaption());
					CHECK(Second.GetAction().Get() == &Action && Third.GetAction().Get() == &Action);
					FirstBar.Erase(Second);
					Form->Erase(FirstBar);
					Form->Erase(SecondBar);
					Form->Erase(Button);
					CHECK(!FirstBarRef && !SecondBarRef && !ButtonRef && !SecondRef && !ThirdRef && ActionRef);
					auto Edit =
						Action.StaticClass().PrepareEdit(Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"No consumers") } });
					Edit.Apply();
					CHECK(Edit.WasPublished() && Action.GetCaption() == L"No consumers");
					Actions->Erase(Action);
					CHECK(!ActionRef);
				}
				Form.reset();
				CHECK(!FormRef && !ActionRef && !NextRef && !ButtonRef && !FirstBarRef && !SecondBarRef);
				CHECK(!FirstRef && !SecondRef && !ThirdRef);
				for (auto* Edit : { &ButtonEdit, &ItemEdit, &DetachEdit })
				{
					CHECK(!Edit->IsCurrent() && !Edit->WasPublished());
					CHECK(Throws<std::logic_error>(
						[&]
						{
							Edit->Apply();
						}));
					CHECK(!Edit->WasPublished());
				}
				CHECK(Executions == 0 && !App.GetLastException() && !App.GetLastDeferredFailure());
			}
			CHECK(Executions == 0 && !App.GetLastException() && !App.GetLastDeferredFailure());
			if (Failures == BeforeFailures)
				std::printf(
					"ACTION_LINK_LIFETIME controls_first=%d disposal=%u toolbars=2 items=3 retained_rebind=2 retained_detach=1 expired=1 callbacks=0 completed=1%c",
					ControlsFirst, Disposal, 10);
		}
}
