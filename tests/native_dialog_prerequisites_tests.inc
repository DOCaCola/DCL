struct TNativeDialogLease
{
	std::shared_ptr<Detail::TModalFrame> Frame;

	explicit TNativeDialogLease(TForm& Owner)
		: Frame(Detail::TFormAccess::BeginNativeDialog(Owner))
	{
	}

	~TNativeDialogLease()
	{
		Detail::TFormAccess::EndNativeDialog(Frame);
	}
};

void NativeDialogPrerequisites()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	Owner->Visible = false;
	auto& Open = Owner->Create<TFileOpenDialog>();
	auto& Save = Owner->Create<TFileSaveDialog>();
	const auto Empty = Detail::TFormTestAccess::Counts(*Owner);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)AskSaveChanges(*Owner, {});
		}));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)Open.Execute(*Owner);
		}));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)Save.Execute(*Owner);
		}));
	CHECK(!Owner->GetDialogActive() && !Owner->HandleAllocated());
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	RealizeHost(*Owner, TDesktopPolicy::Visible);
	bool ModalOwner = false;
	CHECK(Ui.GetDispatcher().Queue(
		[&]
		{
			const HWND Box = GetActiveWindow();
			ModalOwner = Owner->GetDialogActive() && GetWindow(Box, GW_OWNER) == Owner->GetHandle() && !IsWindowEnabled(Owner->GetHandle()) &&
				GetDlgItem(Box, IDYES);
			PostMessageW(Box, WM_COMMAND, IDYES, 0);
		}));
	CHECK(App.MessageBox(L"Continue?", L"DCL message box", MB_YESNO | MB_ICONQUESTION) == IDYES);
	CHECK(ModalOwner && !Owner->GetDialogActive() && IsWindowEnabled(Owner->GetHandle()));
	Owner->Visible = false;
	auto& Button = Owner->Create<TButton>();
	Button.Parent = Owner.get();
	Button.Realize();
	auto& Enabled = Owner->Create<TForm>();
	Enabled.Visible = false;
	Enabled.SetWindowOwner(TComponentRef<TForm>(*Owner));
	Enabled.Realize();
	auto& Disabled = Owner->Create<TForm>();
	Disabled.Visible = false;
	Disabled.Enabled = false;
	Disabled.SetWindowOwner(TComponentRef<TForm>(*Owner));
	Disabled.Realize();
	auto Unrelated = MakeComponent<TForm>(TConstructionContext(Ui));
	Unrelated->Visible = false;
	Unrelated->Realize();
	const auto Before = Detail::TFormTestAccess::Counts(*Owner);
	CHECK(Before.ModalFrames == Empty.ModalFrames && Before.EnableLeases == Empty.EnableLeases);
	CHECK(GetWindow(Enabled.GetHandle(), GW_OWNER) == Owner->GetHandle() && GetWindow(Disabled.GetHandle(), GW_OWNER) == Owner->GetHandle());
	CHECK(Detail::TFormAccess::Input(Button) && IsWindowEnabled(Enabled.GetHandle()) && !IsWindowEnabled(Disabled.GetHandle()));
	{
		TNativeDialogLease Native(*Owner);
		const auto During = Detail::TFormTestAccess::Counts(*Owner);
		CHECK(During.ModalFrames == Before.ModalFrames + 1 && During.EnableLeases == Before.EnableLeases + 3);
		CHECK(Owner->GetDialogActive() && Detail::TFormAccess::Leased(*Owner) && Detail::TFormAccess::Leased(Enabled) &&
			Detail::TFormAccess::Leased(Disabled));
		CHECK(!Detail::TFormAccess::Leased(*Unrelated) && !Detail::TFormAccess::Input(Button));
		CHECK(!IsWindowEnabled(Enabled.GetHandle()) && !IsWindowEnabled(Disabled.GetHandle()));
		// The native dialog has not been shown: Windows has not disabled its owner.
		CHECK(IsWindowEnabled(Owner->GetHandle()) && !IsWindowVisible(Owner->GetHandle()));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				(void)Detail::TFormAccess::BeginNativeDialog(*Owner);
			}));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				(void)Open.Execute(*Owner);
			}));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				(void)Save.Execute(*Owner);
			}));
		auto Nested = MakeComponent<TForm>(TConstructionContext(Ui));
		Nested->Visible = false;
		CHECK(Throws<std::logic_error>(
			[&]
			{
				(void)Nested->ShowModal(*Owner, SW_HIDE);
			}));
		CHECK(!Nested->HandleAllocated() && !App.GetLastException());
	}
	CHECK(!Owner->GetDialogActive() && Detail::TFormAccess::Input(Button));
	CHECK(IsWindowEnabled(Enabled.GetHandle()) && !IsWindowEnabled(Disabled.GetHandle()));
	{
		TNativeDialogLease Native(*Owner);
		Enabled.Enabled = false;
		Disabled.Enabled = true;
		CHECK(!IsWindowEnabled(Enabled.GetHandle()) && !IsWindowEnabled(Disabled.GetHandle()));
	}
	CHECK(!IsWindowEnabled(Enabled.GetHandle()) && IsWindowEnabled(Disabled.GetHandle()));
	Enabled.Enabled = true;
	Disabled.Enabled = false;
	Owner->Enabled = false;
	{
		TNativeDialogLease Native(*Owner);
		CHECK(!IsWindowEnabled(Owner->GetHandle()));
	}
	CHECK(!Owner->GetEnabled() && !IsWindowEnabled(Owner->GetHandle()));
	Owner->Enabled = true;
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)AskSaveChanges(*Owner, {});
		}));
	CHECK(!Owner->GetDialogActive() && !App.GetLastException());

	constexpr int QuitCode = 74103;
	PostQuitMessage(QuitCode);
	{
		TNativeDialogLease Native(*Owner);
		CHECK(Owner->GetDialogActive());
	}
	CHECK(!Owner->GetDialogActive() && Detail::TFormAccess::Input(Button));
	MSG Pending{};
	const bool Posted = PeekMessageW(&Pending, nullptr, 0, 0, PM_NOREMOVE) != FALSE;
	std::printf("7T_NATIVE_QUIT_QUEUE pending=%u message=%u hwnd=%p expected_quit=%d\n", Posted, Posted ? Pending.message : 0,
		Posted ? static_cast<void*>(Pending.hwnd) : nullptr, QuitCode);
	{
		TNativeDialogLease Native(*Owner);
		Owner.reset();
		CHECK(Unrelated->GetDialogActive());
	}
	const auto After = Detail::TFormTestAccess::Counts(*Unrelated);
	CHECK(After.ModalFrames == Before.ModalFrames && After.EnableLeases == Before.EnableLeases);
	CHECK(Detail::TFormAccess::Eligible(*Unrelated) && !App.GetLastException());
	CHECK(App.Run(*Unrelated) == QuitCode && !App.GetLastException());
	CHECK(!Unrelated->GetDialogActive() && !Unrelated->HandleAllocated());
	std::puts(
		"7T_NATIVE_DIALOG_PREREQUISITES question_open_save=refused_without_show leases=3 nested=refused enabled_state=restored owner_disposal=clean quit=preserved native_ui=0");
}
