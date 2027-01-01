namespace Detail
{
	namespace
	{
		constexpr UINT FileFiltersOpened = WM_APP + 0xDF5;
		constexpr UINT_PTR FileFiltersObserver = 0xDCF5;
		thread_local int FileFiltersVisibility = SW_SHOWNORMAL;
		thread_local void (*FileFiltersActor)(TFileFiltersDialog&) = nullptr;
		constexpr std::wstring_view FileFilterAddedCaption = L"Files", FileFilterAddedPattern = L"*.*";

		bool FilterEditorCanAdd(const TFileDialogFilterEditValue& Value) noexcept
		{
			return Value.Filters.GetCount() < INT_MAX;
		}

		LRESULT CALLBACK FileFiltersMessage(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
		{
			auto& Dialog = *reinterpret_cast<TFileFiltersDialog*>(P);
			if (M == FileFiltersOpened)
			{
				try
				{
					if (auto Actor = std::exchange(FileFiltersActor, nullptr))
						Actor(Dialog);
				}
				catch (...)
				{
					TCollectionAccess::Report(Dialog, std::current_exception());
				}
				return 0;
			}
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<FileFiltersMessage>(W, Id))
				FatalNativeCleanup();
			return DefSubclassProc(W, M, A, B);
		}

		void ValidateFilterEdit(const TFileDialogFilterEditValue& V)
		{
			ValidateFileDialogFilters(V.Filters, true);
			if (V.Filters.GetCount() ? V.FilterIndex >= V.Filters.GetCount() : V.FilterIndex != 0)
				throw std::out_of_range("FilterIndex requires a zero-based filter index, or 0 for empty filters.");
		}

		struct TFilterEditorView
		{
			TListItemCollection Rows;
			TStringList Choices;
		};

		TFilterEditorView FilterEditorView(const TFileDialogFilterEditValue& V, std::span<const std::uint64_t> Tokens)
		{
			std::vector<TListViewItem> Rows;
			Rows.reserve(V.Filters.GetCount());
			std::vector<std::wstring> Labels;
			Labels.reserve(V.Filters.GetCount());
			for (std::size_t I = 0; I < V.Filters.GetCount(); ++I)
			{
				const auto& F = V.Filters.Get(I);
				Rows.push_back({ std::to_string(Tokens[I]), F.Caption, "", {}, { F.Pattern } });
				Labels.push_back(std::to_wstring(I));
			}
			std::vector<std::wstring_view> Views;
			Views.reserve(Labels.size());
			for (const auto& Label : Labels)
				Views.push_back(Label);
			return { TListItemCollection(Rows), TStringList(Views) };
		}
	}

	void TFileFiltersDialogAccess::Visibility(int V)
	{
		FileFiltersVisibility = V;
	}

	int TFileFiltersDialogAccess::Visibility()
	{
		return FileFiltersVisibility;
	}

	void TFileFiltersDialogAccess::Opened(void (*V)(TFileFiltersDialog&))
	{
		FileFiltersActor = V;
	}

	TListView& TFileFiltersDialogAccess::Grid(TFileFiltersDialog& D)
	{
		return *D.Grid_;
	}

	TToolBar& TFileFiltersDialogAccess::Toolbar(TFileFiltersDialog& D)
	{
		return *D.Toolbar_;
	}

	TTextEdit& TFileFiltersDialogAccess::Caption(TFileFiltersDialog& D)
	{
		return *D.CaptionField_;
	}

	TTextEdit& TFileFiltersDialogAccess::Pattern(TFileFiltersDialog& D)
	{
		return *D.Pattern_;
	}

	TComboBox& TFileFiltersDialogAccess::Configured(TFileFiltersDialog& D)
	{
		return *D.Configured_;
	}

	TButton& TFileFiltersDialogAccess::Ok(TFileFiltersDialog& D)
	{
		return *D.Ok_;
	}

	TButton& TFileFiltersDialogAccess::Cancel(TFileFiltersDialog& D)
	{
		return *D.Cancel_;
	}

	TFileDialogFilterEditValue TFileFiltersDialogAccess::Draft(const TFileFiltersDialog& D)
	{
		return D.Draft_;
	}

	std::wstring_view TFileFiltersDialogAccess::Status(const TFileFiltersDialog& D)
	{
		return D.Status_->GetCaption();
	}

	bool TFileFiltersDialogAccess::Pending(const TFileFiltersDialog& D)
	{
		return D.ViewPending_;
	}

	bool TFileFiltersDialogAccess::PinnedCurrent(const TFileFiltersDialog& D)
	{
		return !D.Options_.Current || D.Options_.Current();
	}

	void TFileFiltersDialogAccess::Add(TFileFiltersDialog& D)
	{
		D.Command(0);
	}

	void TFileFiltersDialogAccess::Accept(TFileFiltersDialog& D)
	{
		D.Accept();
	}
}

TFileFiltersDialog::TFileFiltersDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("File filters dialog requires Runtime mode.");
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& F) noexcept
		{
			auto& D = static_cast<TFileFiltersDialog&>(F);
			if (D.Executing_ && D.ViewPending_)
				D.ProjectViewNoThrow();
		},
		nullptr);
	SetGeometry(TFormGeometry{ { 0, 0 }, { 700, 520 } });
	SetMinWidth(560);
	SetMinHeight(420);
	Actions_ = &Create<TActionList>();
	Actions_->Name = "FilterCommands";
	SetActionList(TComponentRef<TActionList>(*Actions_));
	Toolbar_ = &Create<TToolBar>();
	Toolbar_->SetTabStop(true);
	Toolbar_->Name = "FilterTools";
	Toolbar_->Parent = this;
	Toolbar_->SetAlign(TAlign::None);
	Toolbar_->SetShowCaptions(true);
	Grid_ = &Create<TListView>();
	Grid_->Name = "Filters";
	Grid_->Parent = this;
	Grid_->ControlId = 0x741;
	const std::array Columns{ TListViewColumn{ L"Caption", 240 }, TListViewColumn{ L"Pattern", -1 } };
	Grid_->SetColumns(TListColumnCollection(Columns));
	Grid_->SetShowColumnHeaders(true);
	CaptionField_ = &Create<TTextEdit>();
	CaptionField_->Name = "FilterCaption";
	CaptionField_->Parent = this;
	Pattern_ = &Create<TTextEdit>();
	Pattern_->Name = "FilterPattern";
	Pattern_->Parent = this;
	CaptionField_->SetMaxLength(FileDialogDocumentBounds::TextUnits);
	Pattern_->SetMaxLength(FileDialogDocumentBounds::TextUnits);
	Configured_ = &Create<TComboBox>();
	Configured_->Name = "ConfiguredFilter";
	Configured_->Parent = this;
	Configured_->ControlId = 0x742;
	const std::array<std::wstring_view, 3> Labels{ L"Caption", L"Pattern (semicolon-separated filename wildcards)",
		L"Configured filter (zero-based index)" };
	for (std::size_t I = 0; I < Labels.size(); ++I)
	{
		Labels_[I] = &Create<TLabel>();
		Labels_[I]->Parent = this;
		Labels_[I]->Caption = Labels[I];
	}
	Status_ = &Create<TLabel>();
	Status_->Name = "FilterStatus";
	Status_->Parent = this;
	Ok_ = &Create<TButton>();
	Ok_->Name = "FiltersOK";
	Ok_->Parent = this;
	Ok_->Caption = L"OK";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Name = "FiltersCancel";
	Cancel_->Parent = this;
	Cancel_->Caption = L"Cancel";
	Cancel_->ControlId = IDCANCEL;
	const std::array<std::wstring_view, 4> Captions{ L"Add", L"Delete", L"Move Up", L"Move Down" };
	const std::array<std::string_view, 4> Names{ "AddFilter", "DeleteFilter", "MoveFilterUp", "MoveFilterDown" };
	for (unsigned I = 0; I < Commands_.size(); ++I)
	{
		auto& Action = Actions_->Add();
		Action.Name = Names[I];
		Action.Caption = Captions[I];
		Action.Hint = Captions[I];
		Action.ImageIndex = static_cast<int>(I);
		Commands_[I] = &Action;
		Action.GetOnExecute().BindRuntime(*this,
			[this, I](TComponent&)
			{
				Command(I);
			});
		Toolbar_->AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Action));
	}
	Grid_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Selected();
		});
	CaptionField_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Changed();
		});
	Pattern_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Changed();
		});
	Configured_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Configured();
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

bool TFileFiltersDialog::Current()
{
	const TComponentRef<TFileFiltersDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return Self && !Aborted_;
	if (Self && Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
	return false;
}

void TFileFiltersDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Aborted_ = true;
	if (Executing_)
		Detail::TFormAccess::AbortModal(*this);
}

void TFileFiltersDialog::Resize(TPixelSize ClientPixels)
{
	const auto Client = PixelsToLogical(ClientPixels, *GetWindowDpi());
	Detail::FrameworkCallback(
		[&]
		{
			const auto Basis = Detail::TLayoutAccess::Basis(*this);
			const auto Live = [&]
			{
				return Detail::TLayoutAccess::Current(Basis) && Current();
			};
			if (!Live())
				return;
			const int W = std::max(0, static_cast<int>(Client.Width)), H = std::max(0, static_cast<int>(Client.Height));
			Toolbar_->SetGeometry(TChildGeometry{ { 12, 8 }, std::max(0, W - 24), 34 });
			if (!Live())
				return;
			const int Top = 8 + PixelsToLogical(TPixelSize{ 0, Toolbar_->GetNativeBounds()->Height }, *GetWindowDpi()).Height;
			Grid_->SetGeometry(TChildGeometry{ { 12, Top + 8 }, std::max(0, W - 24), std::max(0, H - Top - 228) });
			if (!Live())
				return;
			const int Fields = H - 208;
			Labels_[0]->SetGeometry(TChildGeometry{ { 12, Fields }, std::max(0, W - 24), 18 });
			CaptionField_->SetGeometry(TChildGeometry{ { 12, Fields + 18 }, std::max(0, W - 24), 24 });
			if (!Live())
				return;
			Labels_[1]->SetGeometry(TChildGeometry{ { 12, Fields + 46 }, std::max(0, W - 24), 18 });
			Pattern_->SetGeometry(TChildGeometry{ { 12, Fields + 64 }, std::max(0, W - 24), 24 });
			if (!Live())
				return;
			Labels_[2]->SetGeometry(TChildGeometry{ { 12, Fields + 92 }, std::max(0, W - 24), 18 });
			Configured_->SetGeometry(TChildGeometry{ { 12, Fields + 110 }, 200, std::nullopt });
			if (!Live())
				return;
			Status_->SetGeometry(TChildGeometry{ { 12, H - 64 }, std::max(0, W - 232), 52 });
			Ok_->SetGeometry(TChildGeometry{ { W - 204, H - 40 }, 90, 28 });
			Cancel_->SetGeometry(TChildGeometry{ { W - 102, H - 40 }, 90, 28 });
		});
}

std::optional<std::size_t> TFileFiltersDialog::SelectionIndex() const
{
	if (!Selection_)
		return {};
	const auto P = std::find(Tokens_.begin(), Tokens_.end(), *Selection_);
	return P == Tokens_.end() ? std::optional<std::size_t>{} : static_cast<std::size_t>(P - Tokens_.begin());
}

void TFileFiltersDialog::UpdateActions()
{
	const auto Selection = SelectionIndex();
	const auto Count = Draft_.Filters.GetCount();
	Commands_[0]->Enabled = FieldsValid_ && Detail::FilterEditorCanAdd(Draft_);
	Commands_[1]->Enabled = FieldsValid_ && Selection.has_value();
	Commands_[2]->Enabled = FieldsValid_ && Selection && *Selection > 0;
	Commands_[3]->Enabled = FieldsValid_ && Selection && *Selection + 1 < Count;
	Configured_->Enabled = FieldsValid_ && Count != 0;
	Ok_->Enabled = FieldsValid_;
	Actions_->Update();
}

void TFileFiltersDialog::Populate()
{
	const auto Index = SelectionIndex();
	const TComponentRef<TFileFiltersDialog> Self(*this);
	const auto Generation = Generation_;
	const auto Live = [&]
	{
		return Self && Generation_ == Generation && Current();
	};
	CaptionField_->Enabled = Index.has_value();
	Pattern_->Enabled = Index.has_value();
	CaptionField_->SetText(Index ? Draft_.Filters.Get(*Index).Caption : L"");
	if (!Live())
		return;
	Pattern_->SetText(Index ? Draft_.Filters.Get(*Index).Pattern : L"");
	if (!Live())
		return;
	FieldsValid_ = true;
	Status_->Caption = std::to_wstring(Draft_.Filters.GetCount()) + L" filters";
	if (Live())
		UpdateActions();
}

void TFileFiltersDialog::Publish(TFileDialogFilterEditValue Value, std::vector<std::uint64_t> Tokens, std::optional<std::uint64_t> Selection,
	std::uint64_t NextToken, bool PopulateFields)
{
	Detail::ValidateFilterEdit(Value);
	const auto View = Detail::FilterEditorView(Value, Tokens);
	if (Generation_ == UINT64_MAX)
		throw std::overflow_error("Filters editor generation exhausted.");
	++Generation_;
	Draft_ = std::move(Value);
	Tokens_ = std::move(Tokens);
	Selection_ = Selection;
	NextToken_ = NextToken;
	ViewPending_ = true;
	const auto Captured = Detail::TDeferredAccess::Capture(*Grid_, TDeferredFailureSource::EditorPreview);
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
	try
	{
		ProjectRows(View.Rows, View.Choices, PopulateFields);
	}
	catch (...)
	{
		if (!Executing_)
			throw;
		Detail::TDeferredAccess::Retire(Captured);
		Detail::TFormAccess::ReportDeferred(
			*this, std::current_exception(), Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
	}
}

void TFileFiltersDialog::ProjectView()
{
	const auto View = Detail::FilterEditorView(Draft_, Tokens_);
	ProjectRows(View.Rows, View.Choices, true);
}

void TFileFiltersDialog::ProjectViewNoThrow() noexcept
{
	const auto Captured = Detail::TDeferredAccess::Capture(*Grid_, TDeferredFailureSource::EditorPreview);
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
	try
	{
		ProjectView();
	}
	catch (...)
	{
		Detail::TDeferredAccess::Retire(Captured);
		Detail::TFormAccess::ReportDeferred(
			*this, std::current_exception(), Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
	}
}

void TFileFiltersDialog::ProjectRows(const TListItemCollection& Rows, const TStringList& Choices, bool PopulateFields)
{
	const TComponentRef<TFileFiltersDialog> Self(*this);
	const auto Generation = Generation_;
	const auto Live = [&]
	{
		return Self && Generation_ == Generation && Current();
	};
	Projecting_ = true;

	struct TProjection
	{
		TComponentRef<TFileFiltersDialog> Self;

		~TProjection()
		{
			if (Self)
				Self.Get()->Projecting_ = false;
		}
	} Projection{ Self };

	Detail::TListBatch Batch(*Grid_);
	Grid_->SetItems(Rows);
	if (!Live())
		return;
	Grid_->SetSelectedKey(Selection_ ? std::to_string(*Selection_) : "");
	if (!Live())
		return;
	Batch.End();
	if (!Live())
		return;
	if (!Grid_->HandleAllocated())
		Grid_->Realize();
	if (!Live())
		return;
	Grid_->SetSelectedKey(Selection_ ? std::to_string(*Selection_) : "");
	if (!Live())
		return;
	if (Selection_)
		Grid_->EnsureVisible(std::to_string(*Selection_));
	if (!Live())
		return;
	Detail::ProjectionSource(TDeferredFailureSource::Status,
		[&]
		{
			std::vector<std::wstring_view> Labels;
			Labels.reserve(Choices.GetCount());
			for (const auto& Label : Choices.GetValues())
				Labels.push_back(Label);
			Configured_->SetItems(Labels, Draft_.Filters.GetCount() ? std::optional<std::size_t>{ Draft_.FilterIndex } : std::nullopt);
			if (!Live())
				return;
			if (PopulateFields)
				Populate();
			else
			{
				FieldsValid_ = true;
				Status_->Caption = std::to_wstring(Draft_.Filters.GetCount()) + L" filters";
				if (Live())
					UpdateActions();
			}
		});
	if (Live())
		ViewPending_ = false;
}

void TFileFiltersDialog::Selected()
{
	if (ViewPending_ || !Current())
		return;
	const TComponentRef<TFileFiltersDialog> Self(*this);
	Projecting_ = true;

	struct TProjection
	{
		TComponentRef<TFileFiltersDialog> Self;

		~TProjection()
		{
			if (Self)
				Self.Get()->Projecting_ = false;
		}
	} Projection{ Self };

	if (!FieldsValid_)
	{
		Grid_->SetSelectedKey(Selection_ ? std::to_string(*Selection_) : "");
		return;
	}
	Detail::TProjectionFailureScope Failure(TDeferredFailureSource::Status);
	try
	{
		const auto Key = Grid_->GetSelectedKey();
		Selection_.reset();
		for (const auto Token : Tokens_)
			if (Key == std::to_string(Token))
			{
				Selection_ = Token;
				break;
			}
		Populate();
	}
	catch (...)
	{
		if (!Executing_)
			throw;
		ViewPending_ = true;
		Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), TDeferredFailureSource::Status);
	}
}

void TFileFiltersDialog::Changed()
{
	if (ViewPending_ || !Current())
		return;
	const auto Index = SelectionIndex();
	if (!Index)
		return;
	FieldsValid_ = false;
	if (CaptionField_->GetEditStatus() != TTextEditStatus::Ready || Pattern_->GetEditStatus() != TTextEditStatus::Ready)
	{
		Status_->Caption = L"Finish valid, untruncated field input.";
		UpdateActions();
		return;
	}
	try
	{
		std::vector<TFileDialogFilter> Values(Draft_.Filters.GetValues().begin(), Draft_.Filters.GetValues().end());
		Values[*Index] = { CaptionField_->GetEditText(), Pattern_->GetEditText() };
		Publish({ TFileDialogFilterCollection(Values), Draft_.FilterIndex }, Tokens_, Selection_, NextToken_, false);
	}
	catch (const std::invalid_argument&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"Enter a nonempty caption and filename wildcard pattern. Separate nonempty patterns with semicolons.";
		UpdateActions();
	}
	catch (const std::length_error&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"Filters exceed the document count, field length, or total text limit.";
		UpdateActions();
	}
	catch (const std::out_of_range&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"Choose an existing zero-based configured filter index.";
		UpdateActions();
	}
}

void TFileFiltersDialog::Configured()
{
	if (ViewPending_ || !FieldsValid_ || !Current())
		return;
	const auto Index = Configured_->GetCurrentIndex();
	if (!Index)
		return;
	auto Value = Draft_;
	Value.FilterIndex = *Index;
	Publish(Value, Tokens_, Selection_, NextToken_, false);
}

void TFileFiltersDialog::Command(unsigned Command)
{
	if (ViewPending_ || !FieldsValid_ || !Current())
		return;
	if (Command == 0 && !Detail::FilterEditorCanAdd(Draft_))
		return;
	const auto Selected = SelectionIndex();
	const auto Count = Draft_.Filters.GetCount();
	if (Command != 0 && !Selected)
		return;
	std::vector<TFileDialogFilter> Values(Draft_.Filters.GetValues().begin(), Draft_.Filters.GetValues().end());
	auto Tokens = Tokens_;
	auto Selection = Selection_;
	auto NextToken = NextToken_;
	const auto ConfiguredToken = Count ? std::optional<std::uint64_t>{ Tokens[Draft_.FilterIndex] } : std::nullopt;
	std::optional<std::size_t> Deleted;
	switch (Command)
	{
		case 0:
			if (NextToken == UINT64_MAX)
				throw std::overflow_error("Filters editor row identity exhausted.");
			Selection = NextToken;
			Tokens.push_back(NextToken++);
			Values.push_back({ std::wstring(Detail::FileFilterAddedCaption), std::wstring(Detail::FileFilterAddedPattern) });
			break;
		case 1:
			Deleted = *Selected;
			Values.erase(Values.begin() + *Selected);
			Tokens.erase(Tokens.begin() + *Selected);
			Selection = Tokens.empty() ? std::optional<std::uint64_t>{} : Tokens[std::min(*Selected, Tokens.size() - 1)];
			break;
		case 2:
		case 3:
		{
			const auto At = *Selected;
			if ((Command == 2 && At == 0) || (Command == 3 && At + 1 == Count))
				return;
			const auto Next = Command == 2 ? At - 1 : At + 1;
			std::swap(Values[At], Values[Next]);
			std::swap(Tokens[At], Tokens[Next]);
			break;
		}
		default:
			throw std::logic_error("Unknown filters editor command.");
	}
	std::size_t Index = 0;
	if (ConfiguredToken && !Tokens.empty())
	{
		const auto Found = std::find(Tokens.begin(), Tokens.end(), *ConfiguredToken);
		Index = Found != Tokens.end() ? static_cast<std::size_t>(Found - Tokens.begin()) : std::min(*Deleted, Tokens.size() - 1);
	}
	Publish({ TFileDialogFilterCollection(Values), Index }, std::move(Tokens), Selection, NextToken);
}

void TFileFiltersDialog::Accept()
{
	if (ViewPending_ || !FieldsValid_ || !Current())
		return;
	const TComponentRef<TFileFiltersDialog> Self(*this);
	const auto Candidate = Draft_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Candidate) : TFileFiltersAcceptResult{};
	if (!Self)
		return;
	if (!Result.Accepted)
	{
		Status_->Caption = Result.Error;
		return;
	}
	Accepted_ = Candidate;
	FinishModal(TModalResult::Accepted);
}

TFileFiltersDialogResult TFileFiltersDialog::Execute(TForm& Owner, const TFileFiltersDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("File filters dialog execution is already active.");
	Detail::ValidateFilterEdit(Options.Value);
	const TComponentRef<TFileFiltersDialog> Self(*this);
	OperationError_ = {};
	Options_ = Options;
	Accepted_.reset();
	Aborted_ = false;
	FieldsValid_ = true;
	SetWindowOwner(TComponentRef<TForm>(Owner));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	SetCaption(Options.Title);
	using G = Detail::TCommandGlyph;
	if (!CommandImages_)
		CommandImages_ = &Detail::CreateCommandImages(*this, "FilterCommandImages", std::array{ G::AddItem, G::Delete, G::MoveUp, G::MoveDown });
	Toolbar_->SetImages(TComponentRef<TImageList>(*CommandImages_));
	Visible = false;
	Realize();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	std::vector<std::uint64_t> Tokens;
	Tokens.reserve(Options.Value.Filters.GetCount());
	std::uint64_t Next = 1;
	for (std::size_t I = 0; I < Options.Value.Filters.GetCount(); ++I)
		Tokens.push_back(Next++);
	const auto Selection = Tokens.empty() ? std::optional<std::uint64_t>{} : Tokens[Options.Value.FilterIndex];
	Publish(Options.Value, std::move(Tokens), Selection, Next);
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	if (!::Dcl::Detail::SetModalPublicationSubclass<Detail::FileFiltersMessage>(
			GetHandle(), Detail::FileFiltersObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("File filters dialog observer");
	if (Detail::FileFiltersActor && !PostMessageW(GetHandle(), Detail::FileFiltersOpened, 0, 0))
		NativeError("File filters dialog fixture publication");
	Executing_ = true;

	struct TExecution
	{
		TComponentRef<TFileFiltersDialog> Self;

		~TExecution()
		{
			if (Self)
				Self.Get()->Executing_ = false;
		}
	} Execution{ Self };

	const auto Result = ShowModal(Owner, ShowCommand);
	if (!Self)
		return { TModalResult::Aborted, {} };
	return { Result, Result == TModalResult::Accepted ? Accepted_ : std::optional<TFileDialogFilterEditValue>{} };
}
