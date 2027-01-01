namespace Detail
{
	namespace
	{
		constexpr UINT ColorDialogOpened = WM_APP + 0xDF4;
		constexpr UINT_PTR ColorDialogObserver = 0xDCF4;
		thread_local void (*ColorDialogActor)(TColorEditorDialog&) = nullptr;
		thread_local void (*ColorChooserActor)(HWND) = nullptr;
		thread_local int ColorDialogVisibility = SW_SHOWNORMAL;

		LRESULT CALLBACK ColorDialogMessage(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& D = *reinterpret_cast<TColorEditorDialog*>(Data);
			if (Message == ColorDialogOpened)
			{
				try
				{
					if (auto Actor = std::exchange(ColorDialogActor, nullptr))
						Actor(D);
				}
				catch (...)
				{
					TCollectionAccess::Report(D, std::current_exception());
				}
				return 0;
			}
			if (Message == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<ColorDialogMessage>(Window, Id))
				FatalNativeCleanup();
			return DefSubclassProc(Window, Message, W, L);
		}

		class TColorSample final : public TCustomControl
		{
		public:
			explicit TColorSample(TConstructionKey Key)
				: TCustomControl(Key)
			{
			}

			void SetSample(std::optional<COLORREF> Color)
			{
				if ((!Color && !Brush_) || (Color && Brush_ && Brush_->GetProjection().Color == *Color))
					return;
				TNativeColorLease Next;
				if (Color)
				{
					const TRgbColor Rgb{ GetRValue(*Color), GetGValue(*Color), GetBValue(*Color) };
					Next = std::make_shared<TNativeColorResource>(TNativeColorProjection{ Rgb, *Color, false }, 1);
				}
				Brush_ = std::move(Next);
				Invalidate();
			}

		protected:
			void Paint(HDC Dc, const RECT&) override
			{
				const auto Brush = Brush_;
				RECT Bounds{};
				if (!GetClientRect(GetHandle(), &Bounds))
					NativeError("Color preview bounds");
				const auto SwatchInset = LogicalToPixels(TLogicalSize{ 4, 4 }, *GetWindowDpi());
				InflateRect(&Bounds, -SwatchInset.Width, -SwatchInset.Height);
				if (Brush && !FillRect(Dc, &Bounds, Brush->GetHandle()))
					NativeError("Effective color preview");
				if (!FrameRect(Dc, &Bounds, ::Dcl::SystemColorBrush(COLOR_WINDOWTEXT)))
					NativeError("Color preview frame");
			}

		private:
			TNativeColorLease Brush_;
		};

		struct TColorChooserState
		{
			std::shared_ptr<TModalFrame> Frame;
			std::exception_ptr Error;

			static void Cancel(HWND Window, void*) noexcept
			{
				SendMessageW(Window, WM_COMMAND, IDCANCEL, 0);
			}

			static UINT_PTR CALLBACK Hook(HWND Window, UINT Message, WPARAM, LPARAM L) noexcept
			{
				if (Message != WM_INITDIALOG)
					return 0;
				auto& Request = *reinterpret_cast<CHOOSECOLORW*>(L);
				auto& State = *reinterpret_cast<TColorChooserState*>(Request.lCustData);
				State.Frame->PublishNativeWindow(Window, Cancel, &State);
				try
				{
					if (State.Frame->Result)
						State.Frame->CancelNativeWindow();
					else if (auto Actor = std::exchange(ColorChooserActor, nullptr))
						Actor(Window);
				}
				catch (...)
				{
					State.Error = std::current_exception();
					SendMessageW(Window, WM_COMMAND, IDCANCEL, 0);
				}
				return 0;
			}
		};
	}

	std::optional<TRgbColor> ChooseNativeRgb(TForm& Owner, std::optional<TRgbColor> Initial)
	{
		const auto Frame = Detail::TFormAccess::BeginNativeDialog(Owner);

		struct TLease
		{
			std::shared_ptr<Detail::TModalFrame> Frame;

			~TLease()
			{
				Frame->ClearNativeWindow();
				try
				{
					Detail::TFormAccess::EndNativeDialog(Frame);
				}
				catch (...)
				{
					FatalNativeCleanup();
				}
			}
		} Lease{ Frame };

		Detail::TColorChooserState State{ Frame };
		std::array<COLORREF, 16> Custom{};
		CHOOSECOLORW Choice{ sizeof(Choice) };
		Choice.hwndOwner = Owner.GetHandle();
		Choice.lpCustColors = Custom.data();
		Choice.Flags = CC_FULLOPEN | CC_ENABLEHOOK;
		Choice.lpfnHook = Detail::TColorChooserState::Hook;
		Choice.lCustData = reinterpret_cast<LPARAM>(&State);
		if (const auto Rgb = Initial)
		{
			Choice.rgbResult = RGB(Rgb->Red, Rgb->Green, Rgb->Blue);
			Choice.Flags |= CC_RGBINIT;
		}
		const auto Accepted = [&]
		{
			Detail::TCallbackLoopBarrier Barrier;
			Detail::TNativeCommandDrain::TNativeLoop Drain(Detail::NativeCommandDrain);
			return Detail::CommonDialogApi().Color(&Choice);
		}();
		Frame->ClearNativeWindow();
		if (State.Error)
			std::rethrow_exception(State.Error);
		if (Frame->Result)
			return {};
		if (!Accepted)
		{
			const auto Error = Detail::CommonDialogApi().ExtendedError();
			if (Error)
				throw std::runtime_error("ChooseColorW failed with common-dialog code " + std::to_string(Error) + ".");
			return {};
		}
		return TRgbColor{ GetRValue(Choice.rgbResult), GetGValue(Choice.rgbResult), GetBValue(Choice.rgbResult) };
	}

	void TColorEditorDialogAccess::Opened(void (*Actor)(TColorEditorDialog&))
	{
		ColorDialogActor = Actor;
	}

	bool TColorEditorDialogAccess::ActorArmed()
	{
		return ColorDialogActor != nullptr;
	}

	int TColorEditorDialogAccess::Visibility()
	{
		return ColorDialogVisibility;
	}

	void TColorEditorDialogAccess::Visibility(int Value)
	{
		ColorDialogVisibility = Value;
	}

	void TColorEditorDialogAccess::ChooserCreated(void (*Actor)(HWND))
	{
		ColorChooserActor = Actor;
	}

	void TColorEditorDialogAccess::Refresh(TColorEditorDialog& D)
	{
		D.Changed();
	}
}

TColorEditorDialog::TColorEditorDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Color dialog requires Runtime mode.");
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& F) noexcept
		{
			auto& D = static_cast<TColorEditorDialog&>(F);
			if (D.Executing_ && D.ViewPending_)
				D.Changed();
		},
		nullptr);
	SetGeometry(TFormGeometry{ { 0, 0 }, { 540, 488 } });
	SetMinWidth(500);
	SetMinHeight(468);
	constexpr std::array<std::wstring_view, 5> Names{ L"System r&ole", L"&Hex", L"Re&d (0–255)", L"&Green (0–255)", L"&Blue (0–255)" };
	for (std::size_t I = 0; I < Labels_.size(); ++I)
	{
		Labels_[I] = &Create<TLabel>();
		Labels_[I]->Parent = this;
		Labels_[I]->Caption = Names[I];
	}
	Mode_ = &Create<TRadioGroup>();
	Mode_->Parent = this;
	Mode_->Caption = L"Color &source";
	Mode_->Columns = 3;
	Mode_->SetItems(std::array<std::wstring_view, 3>{ L"&Parent", L"S&ystem", L"&RGB" });
	Role_ = &Create<TComboBox>();
	Role_->Parent = this;
	std::array<std::wstring_view, 12> Roles;
	for (std::size_t I = 0; I < Roles.size(); ++I)
		Roles[I] = Detail::ColorRoleChoices[I].Label;
	Role_->SetItems(Roles);
	Mode_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
				Changed();
		});
	Role_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
				Changed();
		});
	Hex_ = &Create<TTextEdit>();
	Hex_->Parent = this;
	Hex_->SetMaxLength(7);
	Hex_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
				HexChanged();
		});
	for (auto*& Field : Bytes_)
	{
		Field = &Create<TTextEdit>();
		Field->Parent = this;
		Field->SetMaxLength(3);
		Field->GetOnEditChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Populating_)
					BytesChanged();
			});
	}
	Preview_ = &Create<Detail::TColorSample>();
	Preview_->Parent = this;
	Requested_ = &Create<TLabel>();
	Requested_->Parent = this;
	Effective_ = &Create<TLabel>();
	Effective_->Parent = this;
	Hint_ = &Create<TLabel>();
	Hint_->Parent = this;
	Status_ = &Create<TLabel>();
	Status_->Parent = this;
	Choose_ = &Create<TButton>();
	Choose_->Parent = this;
	Choose_->Caption = L"&Choose RGB…";
	Choose_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			ChooseRgb();
		});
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
	const std::array<TWinControl*, 19> Sequence{ Mode_, Labels_[0], Role_, Labels_[1], Hex_, Choose_, Labels_[2], Bytes_[0], Labels_[3], Bytes_[1],
		Labels_[4], Bytes_[2], Preview_, Requested_, Effective_, Hint_, Status_, Ok_, Cancel_ };
	for (std::size_t Index = 0; Index < Sequence.size(); ++Index)
		Sequence[Index]->SetTabOrder(Index);
	std::vector<TComponentRef<TControl>> Order;
	Order.reserve(Sequence.size());
	for (auto I = Sequence.rbegin(); I != Sequence.rend(); ++I)
		Order.emplace_back(**I);
	ReorderControls(Order);
}

void TColorEditorDialog::Resize(TPixelSize Pixels)
{
	Detail::FrameworkCallback(
		[&]
		{
			const TComponentRef<TColorEditorDialog> Self(*this);
			const auto Size = PixelsToLogical(Pixels, *GetWindowDpi());
			const int W = static_cast<int>(Size.Width), H = static_cast<int>(Size.Height);
			for (unsigned I = 0; I < 2; ++I)
			{
				Labels_[I]->SetGeometry(TChildGeometry{ { 12, 98 + static_cast<int>(I) * 36 }, 110, 24 });
				if (!Self)
					return;
			}
			Mode_->SetGeometry(TChildGeometry{ { 12, 10 }, W - 24, 74 });
			if (!Self)
				return;
			Role_->SetGeometry(TChildGeometry{ { 130, 94 }, W - 142, {} });
			if (!Self)
				return;
			Hex_->SetGeometry(TChildGeometry{ { 130, 130 }, W - 274, 26 });
			if (!Self)
				return;
			Choose_->SetGeometry(TChildGeometry{ { W - 132, 128 }, 120, 28 });
			if (!Self)
				return;
			for (unsigned I = 0; I < 3; ++I)
			{
				const int Left = 12 + static_cast<int>(I) * (W - 24) / 3, Width = (W - 36) / 3;
				Labels_[I + 2]->SetGeometry(TChildGeometry{ { Left, 168 }, Width, 22 });
				if (!Self)
					return;
				Bytes_[I]->SetGeometry(TChildGeometry{ { Left, 192 }, Width, 26 });
				if (!Self)
					return;
			}
			Preview_->SetGeometry(TChildGeometry{ { 12, 232 }, 80, 64 });
			if (!Self)
				return;
			Requested_->SetGeometry(TChildGeometry{ { 104, 232 }, W - 116, 28 });
			if (!Self)
				return;
			Effective_->SetGeometry(TChildGeometry{ { 104, 262 }, W - 116, 40 });
			if (!Self)
				return;
			Hint_->SetGeometry(TChildGeometry{ { 12, 308 }, W - 24, std::max(40, H - 402) });
			if (!Self)
				return;
			Status_->SetGeometry(TChildGeometry{ { 12, H - 84 }, W - 24, 36 });
			if (!Self)
				return;
			Ok_->SetGeometry(TChildGeometry{ { W - 204, H - 42 }, 90, 28 });
			if (!Self)
				return;
			Cancel_->SetGeometry(TChildGeometry{ { W - 102, H - 42 }, 90, 28 });
		});
}

bool TColorEditorDialog::Current()
{
	const TComponentRef<TColorEditorDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return static_cast<bool>(Self);
	if (Self && Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
	return false;
}

void TColorEditorDialog::PopulateRgb(TRgbColor Value)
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

	Hex_->SetText(Detail::ColorRgbText(Value));
	const std::array Values{ Value.Red, Value.Green, Value.Blue };
	for (std::size_t I = 0; I < Values.size(); ++I)
		Bytes_[I]->SetText(std::to_wstring(Values[I]));
}

void TColorEditorDialog::HexChanged()
{
	if (Hex_->GetEditStatus() == TTextEditStatus::Ready)
		if (const auto Value = Detail::ColorHexInput(Hex_->GetEditText()))
			PopulateRgb(*Value);
	Changed();
}

void TColorEditorDialog::BytesChanged()
{
	std::array<std::optional<std::uint8_t>, 3> Values;
	for (std::size_t I = 0; I < Values.size(); ++I)
	{
		if (Bytes_[I]->GetEditStatus() != TTextEditStatus::Ready)
		{
			Changed();
			return;
		}
		Values[I] = Detail::ColorByteInput(Bytes_[I]->GetEditText());
	}
	if (Values[0] && Values[1] && Values[2])
		PopulateRgb(TRgbColor{ *Values[0], *Values[1], *Values[2] });
	Changed();
}

void TColorEditorDialog::Changed()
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

void TColorEditorDialog::ChangedCore()
{
	const TComponentRef<TColorEditorDialog> Self(*this);
	Candidate_.reset();
	if (!Current())
		return;
	const auto Mode = Mode_->GetItemIndex();
	Role_->Enabled = Mode == 1;
	if (!Self)
		return;
	Hex_->Enabled = Mode == 2;
	if (!Self)
		return;
	for (auto* Field : Bytes_)
	{
		Field->Enabled = Mode == 2;
		if (!Self)
			return;
	}
	std::wstring Error;
	if (!Mode)
		Error = L"Mixed values. Choose a color mode before accepting.";
	else if (*Mode == 0)
		Candidate_ = TParentColor{};
	else if (*Mode == 1)
	{
		if (const auto Role = Role_->GetSelectedIndex())
			Candidate_ = Detail::ColorRoleChoices.at(*Role).Value;
		else
			Error = L"Choose a named system role.";
	}
	else
	{
		const auto Hex = Detail::ColorHexInput(Hex_->GetEditText());
		std::array<std::optional<std::uint8_t>, 3> Values;
		bool Ready = Hex_->GetEditStatus() == TTextEditStatus::Ready;
		for (std::size_t I = 0; I < Values.size(); ++I)
		{
			Values[I] = Detail::ColorByteInput(Bytes_[I]->GetEditText());
			Ready = Ready && Bytes_[I]->GetEditStatus() == TTextEditStatus::Ready;
		}
		if (!Ready)
			Error = L"Finish valid, untruncated RGB input before accepting.";
		else if (!Hex || !Values[0] || !Values[1] || !Values[2])
			Error = L"Enter #RRGGBB and RGB bytes from 0 to 255.";
		else if (*Hex != TRgbColor{ *Values[0], *Values[1], *Values[2] })
			Error = L"RGB hex and byte values must agree.";
		else
			Candidate_ = *Hex;
	}
	Status_->Caption = Error;
	if (!Self)
		return;
	Ok_->Enabled = Candidate_.has_value();
	if (!Self)
		return;
	Requested_->Caption = Candidate_ ? L"Requested: " + Detail::ColorValueText(*Candidate_) : L"Requested: mixed or incomplete";
	if (!Self)
		return;
	const auto Environment = Detail::ReadNativeColorEnvironment();
	const auto Color =
		Candidate_ ? Detail::ColorEditorPreview(*Candidate_, Options_.ParentColor, Options_.SemanticDefault, Environment) : std::optional<COLORREF>{};
	static_cast<Detail::TColorSample*>(Preview_)->SetSample(Color);
	if (!Self)
		return;
	if (Color)
		Effective_->Caption = L"Effective: " + Detail::ColorRgbText(TRgbColor{ GetRValue(*Color), GetGValue(*Color), GetBValue(*Color) });
	else
		Effective_->Caption = L"Effective preview unavailable: the target basis varies or is unknown.";
	if (!Self)
		return;
	Hint_->Caption = Environment.HighContrast ? L"High contrast uses each target's semantic system default. The requested color is kept."
											  : L"Parent follows the visual parent. RGB and named system roles are explicit choices.";
}

void TColorEditorDialog::ChooseRgb()
{
	const TComponentRef<TColorEditorDialog> Self(*this);
	if (!Current())
		return;
	const auto Value = Detail::ChooseNativeRgb(*this, Detail::ColorHexInput(Hex_->GetEditText()));
	if (!Value || !Self || !Current())
		return;
	{
		struct TPopulate
		{
			bool& Flag;

			~TPopulate()
			{
				Flag = false;
			}
		} Populate{ Populating_ };

		Populating_ = true;
		Mode_->SetItemIndex(2);
		PopulateRgb(*Value);
	}
	Changed();
}

void TColorEditorDialog::PresentationChanged(const TPresentationChange&)
{
	Detail::FrameworkCallback(
		[&]
		{
			if (!Populating_)
				Changed();
		});
}

void TColorEditorDialog::Accept()
{
	if (ViewPending_)
		return;
	const TComponentRef<TColorEditorDialog> Self(*this);
	if (!Current())
		return;
	Changed();
	if (!Self || !Candidate_ || !Ok_->GetEnabled())
		return;
	const auto Value = *Candidate_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Value) : TColorAcceptResult{};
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

TColorEditorDialogResult TColorEditorDialog::Execute(TForm& Owner, const TColorEditorDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("Color dialog execution is already active.");
	if (Options.Value)
		Detail::ValidateColorValue(*Options.Value);
	if (Options.ParentColor)
	{
		Detail::ValidateColorValue(*Options.ParentColor);
		if (std::holds_alternative<TParentColor>(*Options.ParentColor))
			throw std::invalid_argument("Parent preview color must be resolved.");
	}
	if (Options.SemanticDefault)
		(void)Detail::NativeSystemColorIndex(*Options.SemanticDefault);
	const TComponentRef<TColorEditorDialog> Self(*this);
	Options_ = Options;
	Aborted_ = false;
	Candidate_.reset();
	SetWindowOwner(TComponentRef<TForm>(Owner));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	SetCaption(Options.Title);
	Populating_ = true;
	Mode_->SetItemIndex(Options.Value ? std::optional(Options.Value->index()) : std::nullopt);
	Role_->SetSelectedIndex({});
	Hex_->SetText(L"");
	for (auto* Field : Bytes_)
		Field->SetText(L"");
	if (Options.Value)
	{
		if (const auto* Role = std::get_if<TSystemColor>(&*Options.Value))
			Role_->SetSelectedIndex(static_cast<unsigned>(*Role));
		if (const auto* Rgb = std::get_if<TRgbColor>(&*Options.Value))
			PopulateRgb(*Rgb);
	}
	Populating_ = false;
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	Visible = false;
	Realize();
	if (!Self)
		return { TModalResult::Aborted, {} };
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	if (!::Dcl::Detail::SetModalPublicationSubclass<Detail::ColorDialogMessage>(
			GetHandle(), Detail::ColorDialogObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("Color dialog observer");
	if (Detail::ColorDialogActor && !PostMessageW(GetHandle(), Detail::ColorDialogOpened, 0, 0))
		NativeError("Color dialog fixture publication");
	if (Aborted_ || !Current())
		return { TModalResult::Aborted, {} };
	Executing_ = true;

	struct TExecution
	{
		TComponentRef<TColorEditorDialog> Dialog;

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
	return { Result, Result == TModalResult::Accepted ? Candidate_ : std::optional<TColorValue>{} };
}

void TColorEditorDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Aborted_ = true;
	if (Executing_)
		Detail::TFormAccess::AbortModal(*this);
}
