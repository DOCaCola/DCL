namespace Detail
{
	namespace
	{
		constexpr UINT AccessibleTextDialogOpened = WM_APP + 0xDF5;
		constexpr UINT_PTR AccessibleTextDialogObserver = 0xDCF5;
		thread_local void (*AccessibleTextDialogActor)(TAccessibleTextDialog&) = nullptr;
		thread_local int AccessibleTextDialogVisibility = SW_SHOWNORMAL;

		LRESULT CALLBACK AccessibleTextDialogMessage(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Dialog = *reinterpret_cast<TAccessibleTextDialog*>(Data);
			if (M == AccessibleTextDialogOpened)
			{
				try
				{
					if (auto Actor = std::exchange(AccessibleTextDialogActor, nullptr))
						Actor(Dialog);
				}
				catch (...)
				{
					TCollectionAccess::Report(Dialog, std::current_exception());
				}
				return 0;
			}
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<AccessibleTextDialogMessage>(Window, Id))
				FatalNativeCleanup();
			return DefSubclassProc(Window, M, W, L);
		}
	}

	void TAccessibleTextDialogAccess::Opened(void (*Actor)(TAccessibleTextDialog&))
	{
		AccessibleTextDialogActor = Actor;
	}

	bool TAccessibleTextDialogAccess::ActorArmed()
	{
		return AccessibleTextDialogActor != nullptr;
	}

	void TAccessibleTextDialogAccess::Visibility(int Value)
	{
		AccessibleTextDialogVisibility = Value;
	}

	int TAccessibleTextDialogAccess::Visibility()
	{
		return AccessibleTextDialogVisibility;
	}

	void TAccessibleTextDialogAccess::Refresh(TAccessibleTextDialog& Dialog)
	{
		Dialog.Changed();
	}
}

TAccessibleTextDialog::TAccessibleTextDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Accessible text dialog requires Runtime mode.");
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& Form) noexcept
		{
			auto& Dialog = static_cast<TAccessibleTextDialog&>(Form);
			if (Dialog.Executing_ && Dialog.ViewPending_)
				Dialog.Changed();
		},
		nullptr);
	SetGeometry(TFormGeometry{ { 0, 0 }, { 560, 380 } });
	SetMinWidth(400);
	SetMinHeight(280);
	Label_ = &Create<TLabel>();
	Label_->Parent = this;
	Label_->Caption = L"Mode";
	Mode_ = &Create<TComboBox>();
	Mode_->Parent = this;
	Mode_->SetItems(std::array<std::wstring_view, 2>{ L"Auto", L"Explicit" });
	Help_ = &Create<TLabel>();
	Help_->Parent = this;
	Help_->Caption = L"Auto uses the component's semantic text. Explicit overrides it, including an empty value.";
	Text_ = &Create<TTextEdit>();
	Text_->Parent = this;
	Text_->Multiline = true;
	Text_->VerticalScroll = true;
	Text_->SetMaxLength(0);
	Status_ = &Create<TLabel>();
	Status_->Parent = this;
	Ok_ = &Create<TButton>();
	Ok_->Parent = this;
	Ok_->Caption = L"OK";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Parent = this;
	Cancel_->Caption = L"Cancel";
	Cancel_->ControlId = IDCANCEL;
	Mode_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
				Changed();
		});
	Text_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
				Changed();
		});
	Ok_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			Accept();
		});
	Cancel_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			FinishModal(TModalResult::Cancelled);
		});
}

void TAccessibleTextDialog::Resize(TPixelSize Pixels)
{
	Detail::FrameworkCallback(
		[&]
		{
			const TComponentRef<TAccessibleTextDialog> Self(*this);
			const auto Size = PixelsToLogical(Pixels, *GetWindowDpi());
			const int W = static_cast<int>(Size.Width), H = static_cast<int>(Size.Height);
			Label_->SetGeometry(TChildGeometry{ { 12, 14 }, 70, 24 });
			if (!Self)
				return;
			Mode_->SetGeometry(TChildGeometry{ { 90, 10 }, W - 102, {} });
			if (!Self)
				return;
			Help_->SetGeometry(TChildGeometry{ { 12, 48 }, W - 24, 44 });
			if (!Self)
				return;
			Text_->SetGeometry(TChildGeometry{ { 12, 98 }, W - 24, H - 192 });
			if (!Self)
				return;
			Status_->SetGeometry(TChildGeometry{ { 12, H - 84 }, W - 24, 34 });
			if (!Self)
				return;
			Ok_->SetGeometry(TChildGeometry{ { W - 204, H - 42 }, 90, 28 });
			if (!Self)
				return;
			Cancel_->SetGeometry(TChildGeometry{ { W - 102, H - 42 }, 90, 28 });
		});
}

bool TAccessibleTextDialog::Current()
{
	const TComponentRef<TAccessibleTextDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return static_cast<bool>(Self);
	if (Self && Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
	return false;
}

void TAccessibleTextDialog::Changed()
{
	ViewPending_ = true;
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
	try
	{
		ChangedCore();
		ViewPending_ = false;
	}
	catch (...)
	{
		Candidate_.reset();
		Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), TDeferredFailureSource::EditorPreview);
	}
}

void TAccessibleTextDialog::ChangedCore()
{
	const TComponentRef<TAccessibleTextDialog> Self(*this);
	Candidate_.reset();
	if (!Current())
		return;
	const auto Mode = Mode_->GetSelectedIndex();
	Text_->Enabled = Mode == 1;
	if (!Self)
		return;
	std::wstring Error;
	if (!Mode)
		Error = L"Mixed values. Choose Auto or Explicit before accepting.";
	else if (*Mode == 0)
		Candidate_ = TAutomaticAccessibleText{};
	else if (Text_->GetEditStatus() != TTextEditStatus::Ready)
		Error = L"Finish valid, untruncated text before accepting.";
	else
	{
		TAccessibleText Value = TExplicitAccessibleText{ Text_->GetEditText() };
		try
		{
			Detail::ValidateAccessibleText(Value);
			Candidate_ = std::move(Value);
		}
		catch (const std::invalid_argument&)
		{
			Error = L"Text requires valid UTF-16 without NUL.";
		}
	}
	Status_->Caption = Error;
	if (Self)
		Ok_->Enabled = Candidate_.has_value();
}

void TAccessibleTextDialog::Accept()
{
	if (ViewPending_)
		return;
	const TComponentRef<TAccessibleTextDialog> Self(*this);
	if (!Current())
		return;
	Changed();
	if (!Self || !Candidate_ || !Ok_->GetEnabled())
		return;
	const auto Value = *Candidate_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Value) : TAccessibleTextAcceptResult{};
	if (!Self)
		return;
	if (!Result.Accepted)
	{
		Status_->Caption = Result.Error;
		return;
	}
	Candidate_ = Value;
	FinishModal(TModalResult::Accepted);
}

TAccessibleTextDialogResult TAccessibleTextDialog::Execute(TForm& Owner, const TAccessibleTextDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("Accessible text dialog execution is already active.");
	if (Options.Value)
		Detail::ValidateAccessibleText(*Options.Value);
	const TComponentRef<TAccessibleTextDialog> Self(*this);
	Aborted_ = false;
	Options_ = Options;
	Candidate_.reset();
	SetWindowOwner(TComponentRef<TForm>(Owner));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	SetCaption(Options.Title);
	Populating_ = true;
	Mode_->SetSelectedIndex(
		Options.Value ? std::optional<std::size_t>{ std::holds_alternative<TAutomaticAccessibleText>(*Options.Value) ? 0U : 1U } : std::nullopt);
	Text_->SetText(Options.Value && std::holds_alternative<TExplicitAccessibleText>(*Options.Value)
			? std::get<TExplicitAccessibleText>(*Options.Value).Text
			: L"");
	Populating_ = false;
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	Visible = false;
	Realize();
	if (!Self)
		return { TModalResult::Aborted, {} };
	if (!::Dcl::Detail::SetModalPublicationSubclass<Detail::AccessibleTextDialogMessage>(
			GetHandle(), Detail::AccessibleTextDialogObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("Accessible text dialog observer");
	if (Detail::AccessibleTextDialogActor && !PostMessageW(GetHandle(), Detail::AccessibleTextDialogOpened, 0, 0))
		NativeError("Accessible text dialog fixture publication");
	if (Aborted_ || !Current())
		return { TModalResult::Aborted, {} };
	Executing_ = true;

	struct TExecution
	{
		TComponentRef<TAccessibleTextDialog> Dialog;

		~TExecution()
		{
			if (Dialog)
				Dialog.Get()->Executing_ = false;
		}
	} Execution{ Self };

	const auto Result = ShowModal(Owner, ShowCommand);
	if (!Self)
		return { TModalResult::Aborted, {} };
	Executing_ = false;
	return { Result, Result == TModalResult::Accepted ? Candidate_ : std::optional<TAccessibleText>{} };
}

void TAccessibleTextDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Aborted_ = true;
	if (Executing_)
		Detail::TFormAccess::AbortModal(*this);
}
