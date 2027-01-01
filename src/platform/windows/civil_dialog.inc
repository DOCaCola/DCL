namespace Detail
{
	namespace
	{
		constexpr UINT CivilDialogOpened = WM_APP + 0xDF6;
		constexpr UINT_PTR CivilDialogObserver = 0xDCF6;
		thread_local void (*CivilDialogActor)(TCivilDialog&) = nullptr;
		thread_local int CivilDialogVisibility = SW_SHOWNORMAL;

		LRESULT CALLBACK CivilDialogMessage(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Dialog = *reinterpret_cast<TCivilDialog*>(Data);
			if (M == CivilDialogOpened)
			{
				try
				{
					if (auto Actor = std::exchange(CivilDialogActor, nullptr))
						Actor(Dialog);
				}
				catch (...)
				{
					TCollectionAccess::Report(Dialog, std::current_exception());
				}
				return 0;
			}
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<CivilDialogMessage>(Window, Id))
				FatalNativeCleanup();
			return DefSubclassProc(Window, M, W, L);
		}
	} // namespace

	void TCivilDialogAccess::Opened(void (*Actor)(TCivilDialog&))
	{
		CivilDialogActor = Actor;
	}

	bool TCivilDialogAccess::ActorArmed()
	{
		return CivilDialogActor != nullptr;
	}

	void TCivilDialogAccess::Visibility(int Value)
	{
		CivilDialogVisibility = Value;
	}

	int TCivilDialogAccess::Visibility()
	{
		return CivilDialogVisibility;
	}

	void TCivilDialogAccess::Refresh(TCivilDialog& Dialog)
	{
		Dialog.Changed();
	}
} // namespace Detail

TCivilDialog::TCivilDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Civil value dialog requires Runtime mode.");
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& Form) noexcept
		{
			auto& Dialog = static_cast<TCivilDialog&>(Form);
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
	Help_ = &Create<TLabel>();
	Help_->Parent = this;

	Text_ = &Create<TTextEdit>();
	Text_->Parent = this;
	Text_->SetMaxLength(10);
	TimeLabel_ = &Create<TLabel>();
	TimeLabel_->Parent = this;
	TimeLabel_->Caption = L"Time (HH:MM:SS.mmm)";
	Time_ = &Create<TTextEdit>();
	Time_->Parent = this;
	Time_->SetMaxLength(12);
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
	Time_->GetOnEditChange().BindRuntime(*this,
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

void TCivilDialog::Resize(TPixelSize Pixels)
{
	Detail::FrameworkCallback(
		[&]
		{
			const TComponentRef<TCivilDialog> Self(*this);
			const auto Size = PixelsToLogical(Pixels, *GetWindowDpi());
			const int W = static_cast<int>(Size.Width), H = static_cast<int>(Size.Height);
			Label_->SetGeometry(TChildGeometry{ { 12, 14 }, 70, 24 });
			if (!Self)
				return;
			Mode_->SetGeometry(TChildGeometry{ { 90, 10 }, W - 102, {} });
			if (!Self)
				return;
			Help_->SetGeometry(TChildGeometry{ { 12, 52 }, 180, 24 });
			if (!Self)
				return;
			Text_->SetGeometry(TChildGeometry{ { 196, 48 }, W - 208, 28 });
			if (!Self)
				return;
			TimeLabel_->SetGeometry(TChildGeometry{ { 12, 92 }, 180, 24 });
			if (!Self)
				return;
			Time_->SetGeometry(TChildGeometry{ { 196, 88 }, W - 208, 28 });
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

bool TCivilDialog::Current()
{
	const TComponentRef<TCivilDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return static_cast<bool>(Self);
	if (Self && Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
	return false;
}

void TCivilDialog::Changed()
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

void TCivilDialog::ChangedCore()
{
	const TComponentRef<TCivilDialog> Self(*this);
	Candidate_.reset();
	if (!Current())
		return;
	const auto Mode = Mode_->GetSelectedIndex();
	const auto Role = Options_.Limits.Role;
	const bool HasTime = Role == TCivilEditorRole::DateTime || Role == TCivilEditorRole::Time;
	const bool Automatic = Mode == 0 && (HasTime || Role == TCivilEditorRole::Date);
	const bool Same = Mode == 0 && (Role == TCivilEditorRole::EndDate || Role == TCivilEditorRole::SameAsStart);
	Text_->Enabled = Role != TCivilEditorRole::Time && !Automatic && !Same;
	if (!Self)
		return;
	Time_->Enabled = !Automatic && HasTime;
	if (!Self)
		return;
	std::wstring Error;
	if (!Mode)
		Error = L"Choose a value mode.";
	else if (Same)
		Candidate_ = TCivilSameAsStart{};
	else if (Automatic)
		Candidate_ = TCivilAutomatic{};
	else if ((Role != TCivilEditorRole::Time && Text_->GetEditStatus() != TTextEditStatus::Ready) ||
		(HasTime && Time_->GetEditStatus() != TTextEditStatus::Ready))
		Error = L"Finish entering the date value.";
	else
		try
		{
			auto Input = Role == TCivilEditorRole::Time ? std::string("2000-01-01") : Detail::Utf8(Text_->GetEditText());
			if (HasTime)
				Input += "T" + Detail::Utf8(Time_->GetEditText());
			auto V = ParseCivilValue(Input);
			const auto* Time = std::get_if<TCivilDateTime>(&V);
			const auto* Day = std::get_if<TCivilDate>(&V);
			if ((HasTime && !Time) || (!HasTime && !Day))
				throw std::invalid_argument("Enter a value in the displayed format.");
			const auto Date = Time ? Time->GetDate() : *Day;
			if (Date < Options_.Limits.Min || Date > Options_.Limits.Max)
				throw std::invalid_argument("Date is outside the permitted range.");
			Candidate_ = std::move(V);
		}
		catch (const std::invalid_argument& E)
		{
			Error = Detail::Wide(E.what());
		}
	Status_->Caption = Error;
	if (Self)
		Ok_->Enabled = Candidate_.has_value();
}

void TCivilDialog::Accept()
{
	if (ViewPending_)
		return;
	const TComponentRef<TCivilDialog> Self(*this);
	if (!Current())
		return;
	Changed();
	if (!Self || !Candidate_ || !Ok_->GetEnabled())
		return;
	const auto Value = *Candidate_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Value) : TCivilAcceptResult{};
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

TCivilDialogResult TCivilDialog::Execute(TForm& Owner, const TCivilDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("Civil value dialog execution is already active.");

	const TComponentRef<TCivilDialog> Self(*this);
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
	const auto Role = Options.Limits.Role;
	const bool HasTime = Role == TCivilEditorRole::DateTime || Role == TCivilEditorRole::Time;
	const bool CanSelectMode = HasTime || Role == TCivilEditorRole::Date || Role == TCivilEditorRole::EndDate;
	if (CanSelectMode)
	{
		const auto Label = Role == TCivilEditorRole::Time ? L"Current local time"
			: HasTime                                     ? L"Current local date/time"
			: Role == TCivilEditorRole::Date              ? L"Today"
														  : L"Same as start";
		Mode_->SetItems(std::array<std::wstring_view, 2>{ Label, L"Explicit" });
	}
	else
		Mode_->SetItems(std::array<std::wstring_view, 1>{ Role == TCivilEditorRole::SameAsStart ? L"Same as start" : L"Explicit" });
	const bool Auto =
		Options.Value && (std::holds_alternative<TCivilAutomatic>(*Options.Value) || std::holds_alternative<TCivilSameAsStart>(*Options.Value));
	Mode_->SetSelectedIndex(Options.Value ? std::optional<std::size_t>{ CanSelectMode && !Auto ? 1u : 0u } : std::nullopt);
	Help_->Caption = L"Date (YYYY-MM-DD)";
	Help_->Visible = Role != TCivilEditorRole::Time;
	Text_->Visible = Role != TCivilEditorRole::Time;
	TimeLabel_->Visible = HasTime;
	Time_->Visible = HasTime;
	const auto Initial = Options.Value && !Auto ? Detail::Wide(FormatCivilValue(*Options.Value)) : std::wstring{};
	Text_->SetText(Initial.substr(0, 10));
	Time_->SetText(Initial.size() > 10 ? Initial.substr(11) : L"00:00:00.000");
	Populating_ = false;
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	Visible = false;
	Realize();
	if (!Self)
		return { TModalResult::Aborted, {} };
	if (!::Dcl::Detail::SetModalPublicationSubclass<Detail::CivilDialogMessage>(
			GetHandle(), Detail::CivilDialogObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("Civil value dialog observer");
	if (Detail::CivilDialogActor && !PostMessageW(GetHandle(), Detail::CivilDialogOpened, 0, 0))
		NativeError("Civil value dialog fixture publication");
	if (Aborted_ || !Current())
		return { TModalResult::Aborted, {} };
	Executing_ = true;

	struct TExecution
	{
		TComponentRef<TCivilDialog> Dialog;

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
	return { Result, Result == TModalResult::Accepted ? Candidate_ : std::optional<TCivilPropertyValue>{} };
}

void TCivilDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Aborted_ = true;
	if (Executing_)
		Detail::TFormAccess::AbortModal(*this);
}
