namespace Detail
{
	namespace
	{
		constexpr UINT FontDialogOpened = WM_APP + 0xDF3;
		constexpr UINT_PTR FontDialogObserver = 0xDCF3;
		thread_local void (*FontDialogActor)(TFontEditorDialog&) = nullptr;
		thread_local int FontDialogVisibility = SW_SHOWNORMAL;

		LRESULT CALLBACK FontDialogMessage(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Dialog = *reinterpret_cast<TFontEditorDialog*>(Data);
			if (M == FontDialogOpened)
			{
				try
				{
					if (auto Actor = std::exchange(FontDialogActor, nullptr))
						Actor(Dialog);
				}
				catch (...)
				{
					TCollectionAccess::Report(Dialog, std::current_exception());
				}
				return 0;
			}
			const TComponentRef<TFontEditorDialog> Self(Dialog);
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<FontDialogMessage>(Window, Id))
				FatalNativeCleanup();
			const auto Result = DefSubclassProc(Window, M, W, L);
			if (M == WM_FONTCHANGE && Self)
				TFontEditorDialogAccess::FontChange(Dialog);
			if (M == WM_COMMAND && HIWORD(W) == CBN_KILLFOCUS && Self)
				TFontEditorDialogAccess::Normalize(Dialog, reinterpret_cast<HWND>(L));
			return Result;
		}

		// The sample retains its presentation role independently of the authored candidate.
		struct TFontSample final : TLabel
		{
			using TLabel::TLabel;
			bool BoldSystem = false;

			void Display(const TFontValue& Value)
			{
				if (!BoldSystem || !std::holds_alternative<TSystemMessageFont>(Value) || !HandleAllocated())
				{
					SetFont(Value);
					return;
				}
				const TDpi Dpi(GetDpiForWindow(GetHandle()));
				const auto Native = ProjectNativeFont(Value, Dpi);
				const int Points64 = MulDiv(std::abs(Native.lfHeight), 72 * 64, static_cast<int>(Dpi.GetValue()));
				SetFont(
					TExplicitFont{ Native.lfFaceName, Points64, FW_BOLD, Native.lfItalic != 0, Native.lfUnderline != 0, Native.lfStrikeOut != 0 });
			}
		};

		struct TFontCatalog
		{
			std::vector<std::wstring> Families;
			std::exception_ptr Error;
		};

		int CALLBACK CollectFontFamily(const LOGFONTW* Font, const TEXTMETRICW*, DWORD, LPARAM Data) noexcept
		{
			auto& Catalog = *reinterpret_cast<TFontCatalog*>(Data);
			try
			{
				if (Font->lfFaceName[0] != L'@')
					Catalog.Families.emplace_back(Font->lfFaceName);
				return 1;
			}
			catch (...)
			{
				Catalog.Error = std::current_exception();
				return 0;
			}
		}

		bool FontFamilyLess(std::wstring_view A, std::wstring_view B)
		{
			const auto Result = CompareStringOrdinal(A.data(), static_cast<int>(A.size()), B.data(), static_cast<int>(B.size()), TRUE);
			if (!Result)
				NativeError("Font family ordinal comparison");
			return Result == CSTR_LESS_THAN;
		}

		bool FontFamilyEqual(std::wstring_view A, std::wstring_view B)
		{
			return !FontFamilyLess(A, B) && !FontFamilyLess(B, A);
		}

		bool FontFamilyContains(std::wstring_view Family, std::wstring_view Search)
		{
			if (Search.empty())
				return true;
			for (std::size_t I = 0; I + Search.size() <= Family.size(); ++I)
				if (FontFamilyEqual(Family.substr(I, Search.size()), Search))
					return true;
			return false;
		}
	}

	void TFontEditorDialogAccess::Opened(void (*Actor)(TFontEditorDialog&))
	{
		FontDialogActor = Actor;
	}

	bool TFontEditorDialogAccess::ActorArmed()
	{
		return FontDialogActor != nullptr;
	}

	int TFontEditorDialogAccess::Visibility()
	{
		return FontDialogVisibility;
	}

	void TFontEditorDialogAccess::Visibility(int Show)
	{
		FontDialogVisibility = Show;
	}

	void TFontEditorDialogAccess::Refresh(TFontEditorDialog& D)
	{
		D.Changed();
	}

	void TFontEditorDialogAccess::FontChange(TFontEditorDialog& D)
	{
		D.CatalogPending_ = true;
	}

	void TFontEditorDialogAccess::Normalize(TFontEditorDialog& D, HWND Field)
	{
		if (Field == D.Size_->GetHandle() || Field == D.Weight_->GetHandle())
		{
			D.NormalizePending_ = true;
			if (!D.Populating_ && TFormAccess::Input(D))
				D.Changed();
		}
	}
}

TFontEditorDialog::TFontEditorDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Font dialog requires Runtime mode.");
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& F) noexcept
		{
			auto& D = static_cast<TFontEditorDialog&>(F);
			if (D.Executing_ && D.ViewPending_)
				D.Changed();
		},
		nullptr);
	SetGeometry(TFormGeometry{ { 0, 0 }, { 640, 520 } });
	SetMinWidth(520);
	SetMinHeight(500);
	Mode_ = &Create<TRadioGroup>();
	Mode_->Parent = this;
	Mode_->Caption = L"Font &source";
	Mode_->Columns = 3;
	Mode_->SetItems(std::array<std::wstring_view, 3>{ L"&Parent", L"S&ystem message", L"&Explicit" });
	Mode_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Populating_)
				Changed();
		});
	constexpr std::array<std::wstring_view, 3> Names{ L"&Family", L"Point si&ze (pt)", L"&Weight" };
	const auto Field = [&](TComboBox*& Target, std::size_t I)
	{
		Labels_[I] = &Create<TLabel>();
		Labels_[I]->Parent = this;
		Labels_[I]->Caption = Names[I];
		Target = &Create<TComboBox>();
		Target->Parent = this;
		Target->Style = TComboBoxStyle::DropDown;
		Target->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Populating_)
					Changed();
			});
		Target->GetOnEditChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Populating_)
					Changed();
			});
	};
	Field(Family_, 0);
	Field(Size_, 1);
	Field(Weight_, 2);
	Size_->SetItems(std::array<std::wstring_view, 17>{
		L"8", L"9", L"10", L"10.5", L"11", L"12", L"14", L"16", L"18", L"20", L"22", L"24", L"26", L"28", L"36", L"48", L"72" });
	std::array<std::wstring_view, 9> Weights;
	for (std::size_t I = 0; I < Weights.size(); ++I)
		Weights[I] = Detail::FontWeightChoices[I].Label;
	Weight_->SetItems(Weights);
	const auto Style = [&](TCheckBox*& Target, std::wstring_view Caption)
	{
		Target = &Create<TCheckBox>();
		Target->Parent = this;
		Target->Caption = std::wstring(Caption);
	};
	Style(Bold_, L"&Bold");
	Style(Italic_, L"&Italic");
	Style(Underline_, L"&Underline");
	Style(StrikeOut_, L"Stri&keout");
	Bold_->GetOnChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (Populating_)
				return;
			if (Bold_->GetState() != TCheckBoxState::Grayed)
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
				Weight_->SetText(Detail::FontWeightText(Bold_->GetState() == TCheckBoxState::Checked ? 700 : 400));
			}
			Changed();
		});
	for (auto* Check : std::array{ Italic_, Underline_, StrikeOut_ })
		Check->GetOnChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Populating_)
					Changed();
			});
	Preview_ = &Create<Detail::TFontSample>();
	Preview_->Parent = this;
	Preview_->Caption = L"Aa Bb Cc 012345 — Sample text";
	Realized_ = &Create<TLabel>();
	Realized_->Parent = this;
	Catalog_ = &Create<TLabel>();
	Catalog_->Parent = this;
	Status_ = &Create<TLabel>();
	Status_->Parent = this;
	Ok_ = &Create<TButton>();
	Ok_->Parent = this;
	Ok_->Caption = L"&OK";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Parent = this;
	Cancel_->Caption = L"&Cancel";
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
	const std::array<TWinControl*, 17> Sequence{ Mode_, Labels_[0], Family_, Labels_[1], Size_, Labels_[2], Weight_, Bold_, Italic_, Underline_,
		StrikeOut_, Catalog_, Preview_, Realized_, Status_, Ok_, Cancel_ };
	for (std::size_t Index = 0; Index < Sequence.size(); ++Index)
		Sequence[Index]->SetTabOrder(Index);
	std::vector<TComponentRef<TControl>> Order;
	Order.reserve(Sequence.size());
	for (auto I = Sequence.rbegin(); I != Sequence.rend(); ++I)
		Order.emplace_back(**I);
	ReorderControls(Order);
}

void TFontEditorDialog::Resize(TPixelSize Pixels)
{
	Detail::FrameworkCallback(
		[&]
		{
			const TComponentRef<TFontEditorDialog> Self(*this);
			const auto Size = PixelsToLogical(Pixels, *GetWindowDpi());
			const auto Width = static_cast<int>(Size.Width), Height = static_cast<int>(Size.Height);
			Mode_->SetGeometry(TChildGeometry{ { 12, 10 }, Width - 24, 74 });
			if (!Self)
				return;
			const std::array Fields{ Family_, Size_, Weight_ };
			for (std::size_t I = 0; I < Fields.size(); ++I)
			{
				Labels_[I]->SetGeometry(TChildGeometry{ { 12, 98 + static_cast<int>(I) * 36 }, 122, 24 });
				if (!Self)
					return;
				Fields[I]->SetGeometry(TChildGeometry{ { 140, 94 + static_cast<int>(I) * 36 }, Width - 152, {} });
				if (!Self)
					return;
			}
			const std::array Styles{ Bold_, Italic_, Underline_, StrikeOut_ };
			for (std::size_t I = 0; I < Styles.size(); ++I)
			{
				const auto Left = 12 + static_cast<int>(I) * (Width - 24) / 4;
				Styles[I]->SetGeometry(TChildGeometry{ { Left, 210 }, (Width - 36) / 4, 28 });
				if (!Self)
					return;
			}
			Catalog_->SetGeometry(TChildGeometry{ { 12, 250 }, Width - 24, 48 });
			if (!Self)
				return;
			Preview_->SetGeometry(TChildGeometry{ { 12, 306 }, Width - 24, std::max(40, Height - 440) });
			if (!Self)
				return;
			Realized_->SetGeometry(TChildGeometry{ { 12, Height - 124 }, Width - 24, 36 });
			if (!Self)
				return;
			Status_->SetGeometry(TChildGeometry{ { 12, Height - 84 }, Width - 224, 66 });
			if (!Self)
				return;
			Ok_->SetGeometry(TChildGeometry{ { Width - 204, Height - 42 }, 90, 28 });
			if (!Self)
				return;
			Cancel_->SetGeometry(TChildGeometry{ { Width - 102, Height - 42 }, 90, 28 });
		});
}

bool TFontEditorDialog::Current()
{
	const TComponentRef<TFontEditorDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return static_cast<bool>(Self);
	if (Self && Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
	return false;
}

void TFontEditorDialog::RefreshCatalog()
{
	const auto Window = Preview_->GetHandle();
	const auto Dc = GetDC(Window);
	if (!Dc)
		NativeError("Font catalog preview DC");

	struct TDc
	{
		HWND Window;
		HDC Value;

		~TDc()
		{
			if (!ReleaseDC(Window, Value))
				FatalNativeCleanup();
		}
	} Release{ Window, Dc };

	LOGFONTW Request{};
	Request.lfCharSet = DEFAULT_CHARSET;
	Detail::TFontCatalog Catalog;
	EnumFontFamiliesExW(Dc, &Request, Detail::CollectFontFamily, reinterpret_cast<LPARAM>(&Catalog), 0);
	if (Catalog.Error)
		std::rethrow_exception(Catalog.Error);
	std::sort(Catalog.Families.begin(), Catalog.Families.end(), Detail::FontFamilyLess);
	Catalog.Families.erase(std::unique(Catalog.Families.begin(), Catalog.Families.end(), Detail::FontFamilyEqual), Catalog.Families.end());
	Families_.swap(Catalog.Families);
	++CatalogGeneration_;
	CatalogPending_ = false;
}

void TFontEditorDialog::FilterCatalog()
{
	if (Family_->GetEditStatus() != TTextEditStatus::Ready)
	{
		Catalog_->Caption = L"Finish valid font family input to search the installed catalog.";
		return;
	}
	const auto Text = Family_->GetEditText();
	std::vector<std::wstring_view> Matches;
	for (const auto& Family : Families_)
		if (Detail::FontFamilyContains(Family, Text))
			Matches.push_back(Family);
	const auto Selection = Family_->HandleAllocated() ? std::optional(Family_->GetEditSelection()) : std::optional<TTextSelection>{};

	struct TPopulate
	{
		bool& Value;
		bool Old;

		~TPopulate()
		{
			Value = Old;
		}
	} Populate{ Populating_, std::exchange(Populating_, true) };

	Family_->SetItems(Matches);
	Catalog_->Caption =
		std::to_wstring(Matches.size()) + L" matching installed families. Vertical @ names are omitted from the list; they can be typed.";
	Family_->SetText(Text);
	if (Selection)
		Family_->SetEditSelection(*Selection);
}

void TFontEditorDialog::Changed()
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

void TFontEditorDialog::ChangedCore()
{
	const TComponentRef<TFontEditorDialog> Self(*this);
	Candidate_.reset();
	if (!Current())
		return;
	if (CatalogPending_ && Preview_->HandleAllocated())
		RefreshCatalog();
	FilterCatalog();
	if (!Self)
		return;
	const auto Mode = Mode_->GetItemIndex();
	if (std::exchange(NormalizePending_, false) && Mode == 2)
	{
		struct TPopulate
		{
			bool& Value;
			bool Old;

			~TPopulate()
			{
				Value = Old;
			}
		} Populate{ Populating_, std::exchange(Populating_, true) };

		if (Size_->GetEditStatus() == TTextEditStatus::Ready)
		{
			const auto Size = Detail::FontPointInput(Size_->GetEditText());
			if (Size.Value)
				Size_->SetText(Detail::FontPointText(*Size.Value));
		}
		if (!Self)
			return;
		if (Weight_->GetEditStatus() == TTextEditStatus::Ready)
		{
			const auto Weight = Detail::FontWeightInput(Weight_->GetEditText());
			if (Weight.Value)
				Weight_->SetText(Detail::FontWeightText(*Weight.Value));
		}
		if (!Self)
			return;
	}
	for (auto* Field : std::array{ Family_, Size_, Weight_ })
	{
		Field->Enabled = Mode == 2;
		if (!Self)
			return;
	}
	for (auto* Check : std::array{ Bold_, Italic_, Underline_, StrikeOut_ })
	{
		Check->Enabled = Mode == 2;
		if (!Self)
			return;
	}
	if (Mode == 2)
	{
		const auto Weight =
			Weight_->GetEditStatus() == TTextEditStatus::Ready ? Detail::FontWeightInput(Weight_->GetEditText()).Value : std::optional<int>{};

		struct TPopulate
		{
			bool& Value;
			bool Old;

			~TPopulate()
			{
				Value = Old;
			}
		} Populate{ Populating_, std::exchange(Populating_, true) };

		Bold_->SetState(Detail::FontStyleState(Weight ? std::optional(*Weight >= 700) : std::nullopt));
		if (!Self)
			return;
	}
	std::wstring Error;
	if (!Mode)
		Error = L"Mixed values. Choose a font mode before accepting.";
	else if (*Mode == 0)
		Candidate_ = TParentFont{};
	else if (*Mode == 1)
		Candidate_ = TSystemMessageFont{};
	else
	{
		for (auto* Field : std::array{ Family_, Size_, Weight_ })
			if (Field->GetEditStatus() != TTextEditStatus::Ready)
				Error = L"Finish valid, untruncated input before accepting.";
		const auto Size = Detail::FontPointInput(Size_->GetEditText());
		const auto Weight = Detail::FontWeightInput(Weight_->GetEditText());
		if (Error.empty() && !Size.Value)
			Error = Size.Error;
		if (Error.empty() && !Weight.Value)
			Error = Weight.Error;
		for (auto* Check : std::array{ Bold_, Italic_, Underline_, StrikeOut_ })
			if (Error.empty() && Check->GetState() == TCheckBoxState::Grayed)
				Error = L"Choose each unresolved font style before accepting.";
		if (Error.empty())
		{
			const TExplicitFont Value{ Family_->GetEditText(), *Size.Value, *Weight.Value, Italic_->GetState() == TCheckBoxState::Checked,
				Underline_->GetState() == TCheckBoxState::Checked, StrikeOut_->GetState() == TCheckBoxState::Checked };
			try
			{
				Detail::ValidateFontValue(Value);
				Candidate_ = Value;
			}
			catch (const std::invalid_argument&)
			{
				Error = L"Enter a valid family name of 1 to 31 UTF-16 text units.";
			}
		}
	}
	Status_->Caption = Error;
	if (!Self)
		return;
	Ok_->Enabled = Candidate_.has_value();
	if (!Self)
		return;
	auto Preview = Candidate_;
	if (Preview && std::holds_alternative<TParentFont>(*Preview))
		Preview = Options_.InheritedFont;
	Preview_->Visible = Preview.has_value();
	if (!Self)
		return;
	if (!Preview)
	{
		Realized_->Caption =
			Candidate_ ? L"Parent preview unavailable: the inherited font varies or is unknown." : L"Choose a complete font value to preview.";
		return;
	}
	static_cast<Detail::TFontSample&>(*Preview_).Display(*Preview);
	if (!Self)
		return;
	if (!Preview_->HandleAllocated())
	{
		Realized_->Caption = L"Preview appears when the editor opens.";
		return;
	}
	const auto Window = Preview_->GetHandle();
	const auto Dc = GetDC(Window);
	if (!Dc)
		NativeError("Realized font preview DC");

	struct TDc
	{
		HWND Window;
		HDC Value;

		~TDc()
		{
			if (!ReleaseDC(Window, Value))
				FatalNativeCleanup();
		}
	} Release{ Window, Dc };

	auto Selected = Detail::TNativeFontAccess::Select(*Preview_, Dc);
	const auto Count = GetTextFaceW(Dc, 0, nullptr);
	if (!Count)
		NativeError("Realized font family length");
	std::wstring Family(static_cast<std::size_t>(Count), L'\0');
	if (!GetTextFaceW(Dc, Count, Family.data()))
		NativeError("Realized font family");
	Family.resize(std::char_traits<wchar_t>::length(Family.c_str()));
	Realized_->Caption = L"Realized family: " + Family + L" — " + std::to_wstring(Preview_->GetWindowDpi()->Value) + L" DPI";
	if (!Self)
		return;
	if (const auto* Explicit = std::get_if<TExplicitFont>(&*Candidate_); Explicit &&
		std::none_of(Families_.begin(), Families_.end(),
			[&](const auto& F)
			{
				return Detail::FontFamilyEqual(F, Explicit->Family);
			}))
		Status_->Caption = L"The requested family is not in the installed catalog. Windows may map it; the requested name is kept.";
}

void TFontEditorDialog::PresentationChanged(const TPresentationChange& Change)
{
	Detail::FrameworkCallback(
		[&]
		{
			if ((Change.Flags & (TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Font)) != TPresentationChangeFlags::None)
			{
				CatalogPending_ = true;
				if (!Populating_)
					Changed();
			}
		});
}

void TFontEditorDialog::Accept()
{
	if (ViewPending_)
		return;
	const TComponentRef<TFontEditorDialog> Self(*this);
	if (!Current())
		return;
	NormalizePending_ = true;
	Changed();
	if (!Self || !Candidate_ || !Ok_->GetEnabled())
		return;
	const auto Value = *Candidate_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Value) : TFontAcceptResult{};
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

TFontEditorDialogResult TFontEditorDialog::Execute(TForm& Owner, const TFontEditorDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("Font dialog execution is already active.");
	if (Options.Value)
		Detail::ValidateFontValue(*Options.Value);
	if (Options.InheritedFont)
	{
		Detail::ValidateFontValue(*Options.InheritedFont);
		if (std::holds_alternative<TParentFont>(*Options.InheritedFont))
			throw std::invalid_argument("Inherited preview font must be resolved.");
	}
	const TComponentRef<TFontEditorDialog> Self(*this);
	Options_ = Options;
	Aborted_ = false;
	NormalizePending_ = false;
	Candidate_.reset();
	SetWindowOwner(TComponentRef<TForm>(Owner));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	SetCaption(Options.Title);
	Populating_ = true;
	Mode_->SetItemIndex(Options.Value ? std::optional(Options.Value->index()) : std::nullopt);
	for (auto* Field : std::array{ Family_, Size_, Weight_ })
		Field->SetText(L"");
	const auto Styles = Options.Value ? Detail::FontStyleSummary(*Options.Value) : Options.Styles;
	Bold_->SetState(Detail::FontStyleState(Styles.Bold));
	Italic_->SetState(Detail::FontStyleState(Styles.Italic));
	Underline_->SetState(Detail::FontStyleState(Styles.Underline));
	StrikeOut_->SetState(Detail::FontStyleState(Styles.StrikeOut));
	if (Options.Value)
		if (const auto* Value = std::get_if<TExplicitFont>(&*Options.Value))
		{
			Family_->SetText(Value->Family);
			Size_->SetText(Detail::FontPointText(Value->PointSize64));
			Weight_->SetText(Detail::FontWeightText(Value->Weight));
		}
	Populating_ = false;
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	Visible = false;
	Realize();
	if (!Self)
		return { TModalResult::Aborted, {} };
	CatalogPending_ = true;
	Changed();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	if (!::Dcl::Detail::SetModalPublicationSubclass<Detail::FontDialogMessage>(
			GetHandle(), Detail::FontDialogObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("Font dialog observer");
	if (Detail::FontDialogActor && !PostMessageW(GetHandle(), Detail::FontDialogOpened, 0, 0))
		NativeError("Font dialog fixture publication");
	if (Aborted_ || !Current())
		return { TModalResult::Aborted, {} };
	Executing_ = true;

	struct TExecution
	{
		TComponentRef<TFontEditorDialog> Dialog;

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
	return { Result, Result == TModalResult::Accepted ? Candidate_ : std::optional<TFontValue>{} };
}

void TFontEditorDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Aborted_ = true;
	if (Executing_)
		Detail::TFormAccess::AbortModal(*this);
}
