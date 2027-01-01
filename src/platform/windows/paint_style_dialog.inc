namespace Detail
{
	namespace
	{
		constexpr UINT PaintStyleOpened = WM_APP + 0xDF9;
		constexpr UINT_PTR PaintStyleObserver = 0xDCF9;
		thread_local void (*PaintStyleActor)(TPaintStyleDialog&) = nullptr;
		thread_local int PaintStyleVisibility = SW_SHOWNORMAL;

		LRESULT CALLBACK PaintStyleMessage(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& D = *reinterpret_cast<TPaintStyleDialog*>(Data);
			if (Message == PaintStyleOpened)
			{
				try
				{
					if (auto Actor = std::exchange(PaintStyleActor, nullptr))
						Actor(D);
				}
				catch (...)
				{
					TCollectionAccess::Report(D, std::current_exception());
				}
				return 0;
			}
			if (Message == WM_NCDESTROY && !RemoveModalPublicationSubclass<PaintStyleMessage>(Window, Id))
				FatalNativeCleanup();
			return DefSubclassProc(Window, Message, W, L);
		}

	}

	void TPaintStyleDialogAccess::Refresh(TPaintStyleDialog& D)
	{
		D.Changed();
	}

	void TPaintStyleDialogAccess::Opened(void (*Actor)(TPaintStyleDialog&))
	{
		PaintStyleActor = Actor;
	}

	int TPaintStyleDialogAccess::Visibility()
	{
		return PaintStyleVisibility;
	}

	void TPaintStyleDialogAccess::Visibility(int Value)
	{
		PaintStyleVisibility = Value;
	}
}

TPaintStyleDialog::TPaintStyleDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Drawing style dialog requires Runtime mode.");
	SetGeometry(TFormGeometry{ { 0, 0 }, { 460, 340 } });
	SetMinWidth(400);
	SetMinHeight(320);
	for (auto*& Label : Labels_)
	{
		Label = &Create<TLabel>();
		Label->Parent = this;
	}
	Labels_[0]->Caption = L"&Style";
	Labels_[1]->Caption = L"&Width";
	Labels_[2]->Caption = L"Raster &operation";
	Style_ = &Create<TComboBox>();
	Style_->Parent = this;
	Mode_ = &Create<TComboBox>();
	Mode_->Parent = this;
	Mode_->SetItems(Detail::PenModeNames);
	Width_ = &Create<TTextEdit>();
	Width_->Parent = this;
	Width_->SetMaxLength(10);
	for (auto* Choice : { Style_, Mode_ })
		Choice->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Populating_)
					Changed();
			});
	Width_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
				Changed();
		});
	Color_ = &Create<TButton>();
	Color_->Parent = this;
	Color_->Caption = L"&Color…";
	Color_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			EditColor();
		});
	Preview_ = &Create<TPaintBox>();
	Preview_->Parent = this;
	Preview_->GetOnPaint().BindRuntime(*this,
		[this](TComponent&, TPaintEventArgs& A)
		{
			auto Value = Draft_;
			const auto B = A.Canvas.GetBounds();
			if (Options_.Color.ParentColor)
			{
				auto& Color = Pen_ ? std::get<TPenValue>(Value).Color : std::get<TBrushValue>(Value).Color;
				if (std::holds_alternative<TParentColor>(Color))
					Color = *Options_.Color.ParentColor;
			}
			if (const auto* Pen = std::get_if<TPenValue>(&Value))
				A.Canvas.Rectangle(
					{ 8, 8, std::max(0, B.Width - 16), std::max(0, B.Height - 16) }, *Pen, TBrushValue{ TParentColor{}, TBrushStyle::Clear });
			else
				A.Canvas.Rectangle({ 8, 8, std::max(0, B.Width - 16), std::max(0, B.Height - 16) },
					TPenValue{ TSystemColor::ControlText, 0, TPenStyle::Solid, TPenMode::Copy }, std::get<TBrushValue>(Value));
		});
	Status_ = &Create<TLabel>();
	Status_->Parent = this;
	Ok_ = &Create<TButton>();
	Ok_->Parent = this;
	Ok_->Caption = L"O&K";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Parent = this;
	Cancel_->Caption = L"C&ancel";
	Cancel_->ControlId = IDCANCEL;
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

void TPaintStyleDialog::Resize(TPixelSize Pixels)
{
	const auto Size = PixelsToLogical(Pixels, *GetWindowDpi());
	const int W = Size.Width, H = Size.Height;
	Labels_[0]->SetGeometry(TChildGeometry{ { 12, 14 }, 130, 22 });
	Style_->SetGeometry(TChildGeometry{ { 150, 10 }, W - 162, {} });
	Labels_[1]->SetGeometry(TChildGeometry{ { 12, 52 }, 130, 22 });
	Width_->SetGeometry(TChildGeometry{ { 150, 48 }, W - 282, 26 });
	Color_->SetGeometry(TChildGeometry{ { W - 120, 48 }, 108, 28 });
	Labels_[2]->SetGeometry(TChildGeometry{ { 12, 90 }, 130, 22 });
	Mode_->SetGeometry(TChildGeometry{ { 150, 86 }, W - 162, {} });
	Preview_->SetGeometry(TChildGeometry{ { 12, 124 }, W - 24, std::max(32, H - 220) });
	Status_->SetGeometry(TChildGeometry{ { 12, H - 88 }, W - 24, 38 });
	Ok_->SetGeometry(TChildGeometry{ { W - 194, H - 40 }, 84, 28 });
	Cancel_->SetGeometry(TChildGeometry{ { W - 98, H - 40 }, 86, 28 });
}

bool TPaintStyleDialog::Current()
{
	const TComponentRef<TPaintStyleDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return static_cast<bool>(Self);
	if (Self)
		Abort();
	return false;
}

void TPaintStyleDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (ColorDialog_ && ColorDialog_.Get()->GetDialogActive())
		Detail::TFormAccess::AbortModal(*ColorDialog_.Get());
	if (Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
}

void TPaintStyleDialog::Changed()
{
	if (Populating_ || !Current())
		return;
	const TComponentRef<TPaintStyleDialog> Self(*this);
	try
	{
		const auto Style = Style_->GetSelectedIndex();
		if (!Style)
			throw std::invalid_argument("Select a drawing style.");
		if (Pen_)
		{
			auto Value = std::get<TPenValue>(Draft_);
			const auto Text = Width_->GetEditText();
			std::int64_t Width = 0;
			if (Text.empty())
				throw std::invalid_argument("Enter a nonnegative pen width.");
			for (const auto C : Text)
			{
				if (C < L'0' || C > L'9')
					throw std::invalid_argument("Pen width requires decimal digits.");
				Width = Width * 10 + C - L'0';
				if (Width > INT32_MAX)
					throw std::out_of_range("Pen width exceeds the metadata range.");
			}
			const auto Mode = Mode_->GetSelectedIndex();
			if (!Mode)
				throw std::invalid_argument("Select a raster operation.");
			Value.Width = static_cast<std::int32_t>(Width);
			Value.Style = static_cast<TPenStyle>(*Style);
			Value.Mode = static_cast<TPenMode>(*Mode);
			Detail::ValidatePenValue(Value);
			Draft_ = Value;
		}
		else
		{
			auto Value = std::get<TBrushValue>(Draft_);
			Value.Style = static_cast<TBrushStyle>(*Style);
			Detail::ValidateBrushValue(Value);
			Draft_ = Value;
		}
		Candidate_ = Draft_;
		Status_->Caption = L"";
		if (!Self)
			return;
		Ok_->Enabled = true;
		if (Self)
			Preview_->Invalidate();
	}
	catch (const std::exception& E)
	{
		if (!Self)
			return;
		Candidate_.reset();
		Status_->Caption = Detail::Wide(E.what());
		if (Self)
			Ok_->Enabled = false;
	}
}

void TPaintStyleDialog::EditColor()
{
	const TComponentRef<TPaintStyleDialog> Self(*this);
	if (!Current())
		return;
	auto Dialog = MakeComponent<TColorEditorDialog>(TConstructionContext(GetContext()));
	ColorDialog_ = TComponentRef<TColorEditorDialog>(*Dialog);

	struct TActive
	{
		TComponentRef<TPaintStyleDialog> Self;

		~TActive()
		{
			if (Self)
				Self.Get()->ColorDialog_ = {};
		}
	} Active{ Self };

	auto Options = Options_.Color;
	Options.Title = Pen_ ? L"Pen Color" : L"Brush Color";
	Options.Value = Pen_ ? std::get<TPenValue>(Draft_).Color : std::get<TBrushValue>(Draft_).Color;
	Options.Current = [Self]
	{
		return Self && Self.Get()->Current();
	};
	Options.Accept = {};
	const auto Result = Dialog->Execute(*this, Options, Detail::TColorEditorDialogAccess::Visibility());
	if (!Self || !Current() || Result.Result != TModalResult::Accepted)
		return;
	if (Pen_)
		std::get<TPenValue>(Draft_).Color = *Result.Value;
	else
		std::get<TBrushValue>(Draft_).Color = *Result.Value;
	Changed();
}

void TPaintStyleDialog::Accept()
{
	const TComponentRef<TPaintStyleDialog> Self(*this);
	if (!Current())
		return;
	Changed();
	if (!Self || !Candidate_)
		return;
	const auto Value = *Candidate_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Value) : TPaintStyleAcceptResult{};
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

TPaintStyleDialogResult TPaintStyleDialog::Execute(TForm& Owner, const TPaintStyleDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("Drawing style dialog is already active.");
	if (!std::holds_alternative<TPenValue>(Options.Value) && !std::holds_alternative<TBrushValue>(Options.Value))
		throw std::invalid_argument("Drawing style dialog requires a Pen or Brush value.");
	const TComponentRef<TPaintStyleDialog> Self(*this);
	Options_ = Options;
	Draft_ = Options.Value;
	Candidate_.reset();
	Pen_ = std::holds_alternative<TPenValue>(Draft_);
	Populating_ = true;
	SetWindowOwner(TComponentRef<TForm>(Owner));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	Caption = Options.Title;
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	if (Pen_)
	{
		const auto& Value = std::get<TPenValue>(Draft_);
		Detail::ValidatePenValue(Value);
		Style_->SetItems(Detail::PenStyleNames);
		Style_->SetSelectedIndex(static_cast<unsigned>(Value.Style));
		Width_->SetText(std::to_wstring(Value.Width));
		Mode_->SetSelectedIndex(static_cast<unsigned>(Value.Mode));
	}
	else
	{
		const auto& Value = std::get<TBrushValue>(Draft_);
		Detail::ValidateBrushValue(Value);
		Style_->SetItems(Detail::BrushStyleNames);
		Style_->SetSelectedIndex(static_cast<unsigned>(Value.Style));
	}
	Width_->Visible = Pen_;
	Mode_->Visible = Pen_;
	Labels_[1]->Visible = Pen_;
	Labels_[2]->Visible = Pen_;
	Populating_ = false;
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	Visible = false;
	Realize();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	if (!Detail::SetModalPublicationSubclass<Detail::PaintStyleMessage>(GetHandle(), Detail::PaintStyleObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("Drawing style modal observer");
	if (Detail::PaintStyleActor && !PostMessageW(GetHandle(), Detail::PaintStyleOpened, 0, 0))
		NativeError("Drawing style fixture publication");
	Executing_ = true;

	struct TExecuting
	{
		TComponentRef<TPaintStyleDialog> Self;

		~TExecuting()
		{
			if (Self)
				Self.Get()->Executing_ = false;
		}
	} Execution{ Self };

	const auto Result = ShowModal(Owner, ShowCommand);
	if (!Self)
		return { TModalResult::Aborted, {} };
	return { Result, Result == TModalResult::Accepted ? Candidate_ : std::optional<TPropertyDialogValue>{} };
}
