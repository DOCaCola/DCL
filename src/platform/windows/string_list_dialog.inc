namespace Detail
{
	namespace
	{
		constexpr UINT StringListOpened = WM_APP + 0xDF2;
		constexpr UINT_PTR StringListObserver = 0xDCF2;
		thread_local int StringListVisibility = SW_SHOWNORMAL;
		thread_local void (*StringListActor)(TStringListDialog&) = nullptr;

		LRESULT CALLBACK StringListMessage(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Dialog = *reinterpret_cast<TStringListDialog*>(Data);
			if (M == StringListOpened)
			{
				try
				{
					if (auto Actor = std::exchange(StringListActor, nullptr))
						Actor(Dialog);
				}
				catch (...)
				{
					TCollectionAccess::Report(Dialog, std::current_exception());
				}
				return 0;
			}
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<StringListMessage>(Window, Id))
				FatalNativeCleanup();
			return DefSubclassProc(Window, M, W, L);
		}
	}

	void TStringListDialogAccess::Visibility(int ShowCommand)
	{
		StringListVisibility = ShowCommand;
	}

	int TStringListDialogAccess::Visibility()
	{
		return StringListVisibility;
	}

	void TStringListDialogAccess::Opened(void (*Actor)(TStringListDialog&))
	{
		StringListActor = Actor;
	}

	TTextEdit& TStringListDialogAccess::Text(TStringListDialog& D)
	{
		return *D.Text_;
	}

	TButton& TStringListDialogAccess::Ok(TStringListDialog& D)
	{
		return *D.Ok_;
	}

	TButton& TStringListDialogAccess::Clear(TStringListDialog& D)
	{
		return *D.Clear_;
	}

	TButton& TStringListDialogAccess::Cancel(TStringListDialog& D)
	{
		return *D.Cancel_;
	}

	void TStringListDialogAccess::Refresh(TStringListDialog& D)
	{
		D.Changed();
	}

	bool TStringListDialogAccess::Pending(const TStringListDialog& D)
	{
		return D.ViewPending_;
	}

	std::wstring_view TStringListDialogAccess::Status(TStringListDialog& D)
	{
		return D.Status_->GetCaption();
	}
}

TStringListDialog::TStringListDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("String list dialog requires Runtime mode.");
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& F) noexcept
		{
			auto& E = static_cast<TStringListDialog&>(F);
			if (E.Executing_ && E.ViewPending_)
				E.Changed();
		},
		nullptr);

	SetGeometry(TFormGeometry{ { 0, 0 }, { 560, 400 } });
	SetMinWidth(400);
	SetMinHeight(260);
	Text_ = &Create<TTextEdit>();
	Text_->Name = "ItemsText";
	Text_->Parent = this;
	Text_->Multiline = true;
	Text_->VerticalScroll = true;
	Text_->SetMaxLength(INT_MAX);
	Status_ = &Create<TLabel>();
	Status_->Name = "ItemsStatus";
	Status_->Parent = this;
	Clear_ = &Create<TButton>();
	Clear_->Name = "ClearList";
	Clear_->Caption = L"Clear list";
	Clear_->Parent = this;
	Clear_->ControlId = 3;
	Ok_ = &Create<TButton>();
	Ok_->Name = "ItemsOK";
	Ok_->Caption = L"OK";
	Ok_->Parent = this;
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Name = "ItemsCancel";
	Cancel_->Caption = L"Cancel";
	Cancel_->Parent = this;
	Cancel_->ControlId = IDCANCEL;
	Text_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
			{
				Specified_ = true;
				Changed();
			}
		});
	Clear_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			const TComponentRef<TStringListDialog> Self(*this);
			if (!Current())
				return;
			Text_->ReadOnly = false;
			if (!Self)
				return;
			Representable_ = true;
			Specified_ = true;
			{
				struct TPopulate
				{
					bool& Flag;
					bool Old;
					~TPopulate()
					{
						Flag = Old;
					}
				} Populate{ Populating_, std::exchange(Populating_, true) };
				Text_->SetText(L"");
			}
			if (Self)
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

void TStringListDialog::Resize(TPixelSize ClientPixels)
{
	const auto Client = PixelsToLogical(ClientPixels, *GetWindowDpi());
	Detail::FrameworkCallback(
		[&]
		{
			const auto Basis = Detail::TLayoutAccess::Basis(*this);
			const auto CurrentView = [&]
			{
				return Detail::TLayoutAccess::Current(Basis) && Current();
			};
			if (!CurrentView())
				return;
			const int ContentWidth = std::max(0, static_cast<int>(Client.Width) - 24), ContentHeight = std::max(0, static_cast<int>(Client.Height));
			Status_->SetGeometry(TChildGeometry{ { 12, 10 }, ContentWidth, 24 });
			if (!CurrentView())
				return;
			Text_->SetGeometry(TChildGeometry{ { 12, 38 }, ContentWidth, std::max(0, ContentHeight - 90) });
			if (!CurrentView())
				return;
			Clear_->SetGeometry(TChildGeometry{ { 12, std::max(0, ContentHeight - 40) }, 100, 28 });
			if (!CurrentView())
				return;
			Ok_->SetGeometry(TChildGeometry{ { std::max(12, static_cast<int>(Client.Width) - 204), std::max(0, ContentHeight - 40) }, 90, 28 });
			if (!CurrentView())
				return;
			Cancel_->SetGeometry(TChildGeometry{ { std::max(12, static_cast<int>(Client.Width) - 102), std::max(0, ContentHeight - 40) }, 90, 28 });
			if (!CurrentView())
				return;
		});
}

bool TStringListDialog::Current()
{
	const TComponentRef<TStringListDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return static_cast<bool>(Self);
	if (Self && Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
	return false;
}

void TStringListDialog::Changed()
{
	ViewPending_ = true;
	if (!Executing_)
	{
		ChangedCore();
		ViewPending_ = false;
		return;
	}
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

void TStringListDialog::ChangedCore()
{
	const TComponentRef<TStringListDialog> Self(*this);
	Candidate_.reset();
	if (!Representable_)
	{
		Ok_->Enabled = false;
		return;
	}
	if (!Specified_)
	{
		Status_->Caption = L"Mixed values; replacement not specified.";
		if (Self)
			Ok_->Enabled = false;
		return;
	}
	if (Text_->GetEditStatus() != TTextEditStatus::Ready)
	{
		Status_->Caption = L"Finish valid, untruncated input before accepting.";
		if (Self)
			Ok_->Enabled = false;
		return;
	}
	try
	{
		const auto Draft = Text_->GetEditText();
		auto Value = ParseStringListLines(Draft);
		Status_->Caption = std::to_wstring(Value.GetCount()) + (Value.GetCount() == 1 ? L" line" : L" lines");
		if (!Self)
			return;
		Candidate_ = std::move(Value);
		Ok_->Enabled = true;
	}
	catch (const std::out_of_range&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"The collection exceeds its item or text limits.";
		if (Self)
			Ok_->Enabled = false;
	}
	catch (const std::invalid_argument&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"Items require valid non-NUL UTF-16; an item cannot exceed 32,767 text units.";
		if (Self)
			Ok_->Enabled = false;
	}
}

void TStringListDialog::Accept()
{
	if (ViewPending_)
		return;
	const TComponentRef<TStringListDialog> Self(*this);
	if (!Current())
		return;
	Changed();
	if (!Self || !Candidate_ || !Ok_->GetEnabled())
		return;
	const auto Value = *Candidate_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Value) : TStringListAcceptResult{};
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

TStringListDialogResult TStringListDialog::Execute(TForm& Owner, const TStringListDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("String-list dialog execution is already active.");
	const TComponentRef<TStringListDialog> Self(*this);
	Aborted_ = false;
	OperationError_ = {};
	Options_ = Options;
	Specified_ = Options.Value.has_value();
	Representable_ = true;
	Candidate_.reset();
	SetWindowOwner(TComponentRef<TForm>(Owner));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	SetCaption(Options.Title);
	Populating_ = true;
	Text_->ReadOnly = false;
	if (Options.Value)
	{
		std::wstring Reason;
		for (std::size_t I = 0; I < Options.Value->GetCount(); ++I)
			if (Options.Value->GetItem(I).find_first_of(L"\r\n") != std::wstring_view::npos)
			{
				Reason = L"Item " + std::to_wstring(I + 1) + L" contains a line break. Cancel preserves it; Clear list starts a replacement.";
				break;
			}
		if (!Reason.empty())
		{
			Representable_ = false;
			Text_->SetText(L"");
			Text_->ReadOnly = true;
			Status_->Caption = Reason;
		}
		else
			Text_->SetText(SerializeStringListLines(*Options.Value));
	}
	else
		Text_->SetText(L"");
	Populating_ = false;
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	Visible = false;
	Realize();
	if (!Self)
		return { TModalResult::Aborted, {} };
	if (!::Dcl::Detail::SetModalPublicationSubclass<Detail::StringListMessage>(
			GetHandle(), Detail::StringListObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("String-list dialog observer");
	if (Detail::StringListActor && !PostMessageW(GetHandle(), Detail::StringListOpened, 0, 0))
		NativeError("String-list dialog fixture publication");
	if (Aborted_ || !Current())
		return { TModalResult::Aborted, {} };
	Executing_ = true;

	struct TExecution
	{
		TComponentRef<TStringListDialog> Dialog;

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
	return { Result, Result == TModalResult::Accepted ? Candidate_ : std::optional<TStringList>{} };
}

void TStringListDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Aborted_ = true;
	if (Executing_)
		Detail::TFormAccess::AbortModal(*this);
}
