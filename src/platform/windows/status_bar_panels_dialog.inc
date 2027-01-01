namespace Detail
{
	namespace
	{
		constexpr UINT StatusBarPanelsOpened = WM_APP + 0xDF4;
		constexpr UINT_PTR StatusBarPanelsObserver = 0xDCF4;
		thread_local int StatusBarPanelsVisibility = SW_SHOWNORMAL;
		thread_local void (*StatusBarPanelsActor)(TStatusBarPanelsDialog&) = nullptr;

		LRESULT CALLBACK StatusBarPanelsMessage(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
		{
			auto& Dialog = *reinterpret_cast<TStatusBarPanelsDialog*>(P);
			if (M == StatusBarPanelsOpened)
			{
				try
				{
					if (auto Actor = std::exchange(StatusBarPanelsActor, nullptr))
						Actor(Dialog);
				}
				catch (...)
				{
					TCollectionAccess::Report(Dialog, std::current_exception());
				}
				return 0;
			}
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<StatusBarPanelsMessage>(W, Id))
				FatalNativeCleanup();
			return DefSubclassProc(W, M, A, B);
		}

		constexpr std::array<std::wstring_view, 3> StatusBevelNames{ L"Lowered", L"None", L"Raised" };
		constexpr std::array<std::wstring_view, 4> StatusKindNames{ L"Normal", L"Information", L"Warning", L"Error" };
	}

	bool TStatusBarPanelsDialogAccess::Pending(const TStatusBarPanelsDialog& D)
	{
		return D.ViewPending_;
	}

	void TStatusBarPanelsDialogAccess::Visibility(int V)
	{
		StatusBarPanelsVisibility = V;
	}

	int TStatusBarPanelsDialogAccess::Visibility()
	{
		return StatusBarPanelsVisibility;
	}

	void TStatusBarPanelsDialogAccess::Opened(void (*A)(TStatusBarPanelsDialog&))
	{
		StatusBarPanelsActor = A;
	}

	TListView& TStatusBarPanelsDialogAccess::Grid(TStatusBarPanelsDialog& D)
	{
		return *D.Grid_;
	}

	TToolBar& TStatusBarPanelsDialogAccess::Toolbar(TStatusBarPanelsDialog& D)
	{
		return *D.Toolbar_;
	}

	TTextEdit& TStatusBarPanelsDialogAccess::Text(TStatusBarPanelsDialog& D)
	{
		return *D.Text_;
	}

	TTextEdit& TStatusBarPanelsDialogAccess::Width(TStatusBarPanelsDialog& D)
	{
		return *D.Width_;
	}

	TComboBox& TStatusBarPanelsDialogAccess::Kind(TStatusBarPanelsDialog& D)
	{
		return *D.Kind_;
	}

	TComboBox& TStatusBarPanelsDialogAccess::Stretch(TStatusBarPanelsDialog& D)
	{
		return *D.Stretch_;
	}

	TButton& TStatusBarPanelsDialogAccess::Ok(TStatusBarPanelsDialog& D)
	{
		return *D.Ok_;
	}

	TButton& TStatusBarPanelsDialogAccess::Cancel(TStatusBarPanelsDialog& D)
	{
		return *D.Cancel_;
	}

	void TStatusBarPanelsDialogAccess::Add(TStatusBarPanelsDialog& D)
	{
		D.Add();
	}

	void TStatusBarPanelsDialogAccess::Remove(TStatusBarPanelsDialog& D)
	{
		D.Remove();
	}

	void TStatusBarPanelsDialogAccess::Move(TStatusBarPanelsDialog& D, int V)
	{
		D.Move(V);
	}

	std::wstring_view TStatusBarPanelsDialogAccess::Status(TStatusBarPanelsDialog& D)
	{
		return D.Status_->GetCaption();
	}

	TStatusBarPanelCollection TStatusBarPanelsDialogAccess::Draft(TStatusBarPanelsDialog& D)
	{
		return D.Draft_;
	}

	bool TStatusBarPanelsDialogAccess::Aborted(const TStatusBarPanelsDialog& D)
	{
		return D.Aborted_;
	}

	bool TStatusBarPanelsDialogAccess::PinnedCurrent(const TStatusBarPanelsDialog& D)
	{
		return !D.Options_.Current || D.Options_.Current();
	}
}

TStatusBarPanelsDialog::TStatusBarPanelsDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Status panels dialog requires Runtime mode.");
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& F) noexcept
		{
			auto& E = static_cast<TStatusBarPanelsDialog&>(F);
			if (E.Executing_ && E.ViewPending_)
				E.ProjectViewNoThrow();
		},
		nullptr);

	SetGeometry(TFormGeometry{ { 0, 0 }, { 680, 500 } });
	SetMinWidth(600);
	SetMinHeight(420);
	Actions_ = &Create<TActionList>();
	Actions_->Name = "PanelCommands";
	Toolbar_ = &Create<TToolBar>();
	Toolbar_->SetTabStop(true);
	Toolbar_->Name = "PanelTools";
	Toolbar_->Parent = this;
	Toolbar_->SetAlign(TAlign::None);
	Toolbar_->SetShowCaptions(true);
	Grid_ = &Create<TListView>();
	Grid_->Name = "Panels";
	Grid_->Parent = this;
	Grid_->ControlId = 0x721;
	Grid_->SetShowColumnHeaders(false);
	Text_ = &Create<TTextEdit>();
	Text_->Name = "PanelText";
	Text_->Parent = this;
	Text_->SetMaxLength(0);
	Width_ = &Create<TTextEdit>();
	Width_->Name = "PanelWidth";
	Width_->Parent = this;
	Width_->SetMaxLength(10);
	Kind_ = &Create<TComboBox>();
	Kind_->Name = "PanelKind";
	Kind_->Parent = this;
	Kind_->ControlId = 0x722;
	Stretch_ = &Create<TComboBox>();
	Stretch_->Name = "PanelStretch";
	Stretch_->Parent = this;
	Stretch_->ControlId = 0x723;
	Bevel_ = &Create<TComboBox>();
	Bevel_->Name = "PanelBevel";
	Bevel_->Parent = this;
	Bevel_->SetItems(Detail::StatusBevelNames, 0);
	Control_ = &Create<TComboBox>();
	Control_->Name = "PanelControl";
	Control_->Parent = this;
	Kind_->SetItems(Detail::StatusKindNames, 0);
	const std::array<std::wstring_view, 2> Modes{ L"Fixed width", L"Stretch (last panel)" };
	Stretch_->SetItems(Modes, 0);
	Status_ = &Create<TLabel>();
	Status_->Name = "PanelsStatus";
	Status_->Parent = this;
	const std::array<std::wstring_view, 6> Captions{ L"Text", L"Width", L"Kind", L"Sizing", L"Bevel", L"Control" };
	for (std::size_t I = 0; I < Labels_.size(); ++I)
	{
		Labels_[I] = &Create<TLabel>();
		Labels_[I]->Parent = this;
		Labels_[I]->Caption = Captions[I];
	}
	Ok_ = &Create<TButton>();
	Ok_->Name = "PanelsOK";
	Ok_->Parent = this;
	Ok_->Caption = L"OK";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Name = "PanelsCancel";
	Cancel_->Parent = this;
	Cancel_->Caption = L"Cancel";
	Cancel_->ControlId = IDCANCEL;
	Grid_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Selected();
		});
	Text_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Changed();
		});
	Width_->GetOnEditChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Changed();
		});
	Kind_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Changed();
		});
	Bevel_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Changed();
		});
	Control_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
				Changed();
		});
	Stretch_->GetOnSelectionChange().BindRuntime(*this,
		[this](TComponent&)
		{
			if (!Projecting_)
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

bool TStatusBarPanelsDialog::Current()
{
	const TComponentRef<TStatusBarPanelsDialog> Self(*this);
	const auto Predicate = Options_.Current;
	if (!Predicate || Predicate())
		return Self && !Aborted_;
	if (Self && Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
	return false;
}

void TStatusBarPanelsDialog::Abort()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Aborted_ = true;
	if (Executing_)
		Detail::TFormAccess::AbortModal(*this);
}

void TStatusBarPanelsDialog::Resize(TPixelSize ClientPixels)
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
			const int ToolsBottom = 8 + PixelsToLogical(TPixelSize{ 0, Toolbar_->GetNativeBounds()->Height }, *GetWindowDpi()).Height;
			const int Fields = std::max(ToolsBottom + 80, H - 152);
			Grid_->SetGeometry(TChildGeometry{ { 12, ToolsBottom + 4 }, std::max(0, W - 24), std::max(0, Fields - ToolsBottom - 12) });
			if (!Live())
				return;
			Labels_[0]->SetGeometry(TChildGeometry{ { 12, Fields }, std::max(0, W - 24), 20 });
			Text_->SetGeometry(TChildGeometry{ { 12, Fields + 20 }, std::max(0, W - 24), 24 });
			if (!Live())
				return;
			const std::array<int, 5> FieldLeft{ 12, 84, 191, 332, 421 }, Widths{ 64, 99, 133, 81, std::max(0, W - 433) };
			for (std::size_t I = 1; I < Labels_.size(); ++I)
			{
				Labels_[I]->SetGeometry(TChildGeometry{ { FieldLeft[I - 1], Fields + 48 }, Widths[I - 1], 20 });
				if (!Live())
					return;
			}
			const std::array<TWinControl*, 5> Editors{ Width_, Kind_, Stretch_, Bevel_, Control_ };
			for (std::size_t I = 0; I < Editors.size(); ++I)
			{
				Editors[I]->SetGeometry(TChildGeometry{ { FieldLeft[I], Fields + 68 }, Widths[I], I == 0 ? std::optional<int>{ 24 } : std::nullopt });
				if (!Live())
					return;
			}
			Status_->SetGeometry(TChildGeometry{ { 12, H - 52 }, std::max(0, W - 224), 40 });
			Ok_->SetGeometry(TChildGeometry{ { W - 204, H - 40 }, 90, 28 });
			Cancel_->SetGeometry(TChildGeometry{ { W - 102, H - 40 }, 90, 28 });
		});
}

void TStatusBarPanelsDialog::UpdateActions()
{
	const auto Count = Draft_.GetCount();
	const bool Selected = Selection_.has_value();
	Commands_[0]->Enabled = FieldsValid_ && Count < StatusBarPanelHardBounds::Count;
	Commands_[1]->Enabled = FieldsValid_ && Selected && Count > 1;
	Commands_[2]->Enabled = FieldsValid_ && Selected && *Selection_ > 0 && Draft_.GetPanel(*Selection_).Width != -1;
	Commands_[3]->Enabled = FieldsValid_ && Selected && *Selection_ + 1 < Count && Draft_.GetPanel(*Selection_ + 1).Width != -1;
	Ok_->Enabled = Specified_ && FieldsValid_;
	Actions_->Update();
}

void TStatusBarPanelsDialog::Populate()
{
	if (!Selection_)
		return;
	const TComponentRef<TStatusBarPanelsDialog> Self(*this);
	const auto Generation = Generation_;
	const auto Live = [&]
	{
		return Self && Generation_ == Generation && Current();
	};
	Projecting_ = true;

	struct TProjection
	{
		TComponentRef<TStatusBarPanelsDialog> Self;

		~TProjection()
		{
			if (Self)
				Self.Get()->Projecting_ = false;
		}
	} Projection{ Self };

	const auto Panel = Draft_.GetPanel(*Selection_);
	Text_->Enabled = true;
	Kind_->Enabled = true;
	Stretch_->Enabled = true;
	Bevel_->Enabled = true;
	Text_->SetText(Panel.Text);
	if (!Live())
		return;
	Width_->SetText(Panel.Width == -1 ? L"" : std::to_wstring(Panel.Width));
	if (!Live())
		return;
	Kind_->SetSelectedIndex(static_cast<std::size_t>(Panel.Kind));
	if (!Live())
		return;
	Bevel_->SetSelectedIndex(static_cast<std::size_t>(Panel.Bevel));
	if (!Live())
		return;
	const auto Found = std::ranges::find_if(Options_.Controls,
		[&](const auto& Entry)
		{
			return Entry.second.GetIdentity() == Panel.Control.GetIdentity();
		});
	Control_->Enabled = !Options_.Controls.empty();
	Control_->SetSelectedIndex(Found == Options_.Controls.end() ? 0 : 1 + (Found - Options_.Controls.begin()));
	if (!Live())
		return;
	Stretch_->SetSelectedIndex(Panel.Width == -1 ? 1 : 0);
	if (!Live())
		return;
	Width_->Enabled = Panel.Width != -1;
	FieldsValid_ = true;
	Status_->Caption = Specified_ ? std::to_wstring(Draft_.GetCount()) + L" panels" : L"Mixed panels; edit to specify a replacement.";
	if (Live())
		UpdateActions();
}

void TStatusBarPanelsDialog::Selected()
{
	if (ViewPending_)
		return;
	if (!Current())
		return;
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::Status);
	try
	{
		const auto Key = Grid_->GetSelectedKey();
		std::optional<std::size_t> Next;
		for (std::size_t I = 0; I < Draft_.GetCount(); ++I)
			if (Key == std::to_string(I))
			{
				Next = I;
				break;
			}
		Selection_ = Next;
		if (Selection_)
			Populate();
		else
		{
			Text_->Enabled = false;
			Width_->Enabled = false;
			Kind_->Enabled = false;
			Stretch_->Enabled = false;
			Bevel_->Enabled = false;
			FieldsValid_ = true;
			UpdateActions();
		}
	}
	catch (...)
	{
		if (!Executing_)
			throw;
		ViewPending_ = true;
		Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), TDeferredFailureSource::Status);
	}
}

void TStatusBarPanelsDialog::Publish(const TStatusBarPanelCollection& Value, std::size_t Selection, bool Specified, bool PopulateFields)
{
	const TComponentRef<TStatusBarPanelsDialog> Self(*this);
	std::vector<TListViewItem> Rows(0);
	Rows.reserve(Value.GetCount());
	for (std::size_t I = 0; I < Value.GetCount(); ++I)
	{
		const auto& P = Value.GetPanel(I);
		Rows.push_back({ std::to_string(I), std::to_wstring(I + 1), "", {},
			{ P.Text, P.Width == -1 ? L"Stretch" : std::to_wstring(P.Width), std::wstring(Detail::StatusKindNames[static_cast<std::size_t>(P.Kind)]),
				std::wstring(Detail::StatusBevelNames[static_cast<std::size_t>(P.Bevel)]) } });
	}
	const TListItemCollection PublishedRows(Rows);
	if (Generation_ == UINT64_MAX)
		throw std::overflow_error("Panels editor generation exhausted.");
	++Generation_;
	Draft_ = Value;
	Selection_ = Selection;
	Specified_ = Specified;
	ViewPending_ = true;
	const auto View = Detail::TDeferredAccess::Capture(*Grid_, TDeferredFailureSource::EditorPreview);
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
	try
	{
		ProjectRows(PublishedRows, PopulateFields);
	}
	catch (...)
	{
		if (!Executing_)
			throw;
		Detail::TDeferredAccess::Retire(View);
		Detail::TFormAccess::ReportDeferred(
			*this, std::current_exception(), Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
	}
}

void TStatusBarPanelsDialog::ProjectView()
{
	std::vector<TListViewItem> Rows;
	Rows.reserve(Draft_.GetCount());
	for (std::size_t I = 0; I < Draft_.GetCount(); ++I)
	{
		const auto& P = Draft_.GetPanel(I);
		Rows.push_back({ std::to_string(I), std::to_wstring(I + 1), "", {},
			{ P.Text, P.Width == -1 ? L"Stretch" : std::to_wstring(P.Width), std::wstring(Detail::StatusKindNames[static_cast<std::size_t>(P.Kind)]),
				std::wstring(Detail::StatusBevelNames[static_cast<std::size_t>(P.Bevel)]) } });
	}
	ProjectRows(TListItemCollection(Rows), true);
}

void TStatusBarPanelsDialog::ProjectViewNoThrow() noexcept
{
	const auto View = Detail::TDeferredAccess::Capture(*Grid_, TDeferredFailureSource::EditorPreview);
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
	try
	{
		ProjectView();
	}
	catch (...)
	{
		Detail::TDeferredAccess::Retire(View);
		Detail::TFormAccess::ReportDeferred(
			*this, std::current_exception(), Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
	}
}

void TStatusBarPanelsDialog::ProjectRows(const TListItemCollection& Rows, bool PopulateFields)
{
	const TComponentRef<TStatusBarPanelsDialog> Self(*this);
	const auto Generation = Generation_;
	const auto Live = [&]
	{
		return Self && Generation_ == Generation && Current();
	};
	Projecting_ = true;

	struct TProjection
	{
		TComponentRef<TStatusBarPanelsDialog> Self;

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
			if (PopulateFields)
				Populate();
			else
			{
				FieldsValid_ = true;
				Status_->Caption = std::to_wstring(Draft_.GetCount()) + L" panels";
				if (Live())
					UpdateActions();
			}
		});
	if (Live())
		ViewPending_ = false;
}

void TStatusBarPanelsDialog::Changed()
{
	if (ViewPending_)
		return;
	if (!Current() || !Selection_)
		return;
	Width_->Enabled = Stretch_->GetCurrentIndex() != 1;
	FieldsValid_ = false;
	try
	{
		if (Text_->GetEditStatus() != TTextEditStatus::Ready || Width_->GetEditStatus() != TTextEditStatus::Ready)
			throw std::invalid_argument("Finish valid, untruncated field input.");
		const auto Kind = Kind_->GetCurrentIndex(), Stretch = Stretch_->GetCurrentIndex();
		const auto Bevel = Bevel_->GetCurrentIndex();
		if (!Bevel || *Bevel > 2 || !Kind || *Kind > 3 || !Stretch || *Stretch > 1)
			throw std::invalid_argument("Choose Kind and sizing.");
		int PanelWidth = -1;
		if (*Stretch == 0)
		{
			const auto Text = Width_->GetEditText();
			if (Text.empty())
				throw std::invalid_argument("Enter a fixed width explicitly.");
			std::int64_t Value = 0;
			for (const auto C : Text)
			{
				if (C < L'0' || C > L'9')
					throw std::invalid_argument("Width requires a nonnegative integer.");
				Value = Value * 10 + C - L'0';
				if (Value > INT_MAX)
					throw std::out_of_range("Width exceeds the native integer range.");
			}
			PanelWidth = static_cast<int>(Value);
		}
		std::vector<TStatusBarPanel> Values(Draft_.GetValues().begin(), Draft_.GetValues().end());
		Values[*Selection_] = { Text_->GetEditText(), PanelWidth, static_cast<TStatusBarPanelKind>(*Kind), static_cast<TStatusBarPanelBevel>(*Bevel),
			Draft_.GetPanel(*Selection_).Control };
		if (!Options_.Controls.empty())
		{
			const auto Choice = Control_->GetCurrentIndex().value_or(0);
			Values[*Selection_].Control = Choice ? Options_.Controls.at(Choice - 1).second : TComponentRef<TWinControl>{};
		}
		const TStatusBarPanelCollection Candidate(Values);
		Publish(Candidate, *Selection_, true, false);
	}
	catch (const std::out_of_range&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"Only the final panel may stretch; fixed widths must fit the native range.";
		UpdateActions();
	}
	catch (const std::invalid_argument&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"Enter valid single-line text, an explicit fixed width, and Kind. Only the final panel may stretch.";
		UpdateActions();
	}
}

void TStatusBarPanelsDialog::Add()
{
	if (ViewPending_)
		return;
	if (!Current() || !FieldsValid_)
		return;
	if (Draft_.GetCount() == StatusBarPanelHardBounds::Count)
	{
		Status_->Caption = L"A status bar supports at most 255 panels.";
		return;
	}
	std::vector<TStatusBarPanel> Values(Draft_.GetValues().begin(), Draft_.GetValues().end());
	const auto At = Values.back().Width == -1 ? Values.size() - 1 : Values.size();
	Values.insert(Values.begin() + At, TStatusBarPanel{ L"", 0, TStatusBarPanelKind::Normal });
	Publish(TStatusBarPanelCollection(Values), At, true);
}

void TStatusBarPanelsDialog::Remove()
{
	if (ViewPending_)
		return;
	if (!Current() || !FieldsValid_ || !Selection_)
		return;
	if (Draft_.GetCount() == 1)
	{
		Status_->Caption = L"The only panel cannot be removed.";
		return;
	}
	std::vector<TStatusBarPanel> Values(Draft_.GetValues().begin(), Draft_.GetValues().end());
	const auto At = *Selection_;
	Values.erase(Values.begin() + At);
	Publish(TStatusBarPanelCollection(Values), std::min(At, Values.size() - 1), true);
}

void TStatusBarPanelsDialog::Move(int Offset)
{
	if (ViewPending_)
		return;
	if (!Current() || !FieldsValid_ || !Selection_)
		return;
	const auto At = static_cast<std::int64_t>(*Selection_), Next = At + Offset;
	if (Next < 0 || Next >= static_cast<std::int64_t>(Draft_.GetCount()))
		return;
	std::vector<TStatusBarPanel> Values(Draft_.GetValues().begin(), Draft_.GetValues().end());
	std::swap(Values[At], Values[Next]);
	try
	{
		const TStatusBarPanelCollection Candidate(Values);
		Publish(Candidate, static_cast<std::size_t>(Next), true);
	}
	catch (const std::out_of_range&)
	{
		OperationError_ = std::current_exception();
		Status_->Caption = L"Change the stretch panel to an explicit fixed width before moving it.";
	}
}

void TStatusBarPanelsDialog::Accept()
{
	if (ViewPending_)
		return;
	const TComponentRef<TStatusBarPanelsDialog> Self(*this);
	if (!Current() || !Specified_ || !FieldsValid_)
		return;
	const auto Candidate = Draft_;
	const auto Validate = Options_.Accept;
	const auto Result = Validate ? Validate(Candidate) : TStatusBarPanelsAcceptResult{};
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

TStatusBarPanelsDialogResult TStatusBarPanelsDialog::Execute(TForm& Owner, const TStatusBarPanelsDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Executing_)
		throw std::logic_error("Panels dialog execution is already active.");
	const TComponentRef<TStatusBarPanelsDialog> Self(*this);
	OperationError_ = {};
	Options_ = Options;
	std::vector<std::wstring_view> ControlNames{ L"(none)" };
	for (const auto& Entry : Options_.Controls)
		ControlNames.push_back(Entry.first);
	Control_->SetItems(ControlNames, 0);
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
		CommandImages_ = &Detail::CreateCommandImages(*this, "PanelCommandImages", std::array{ G::AddItem, G::Delete, G::MoveUp, G::MoveDown });
	Toolbar_->SetImages(TComponentRef<TImageList>(*CommandImages_));
	if (!Configured_)
	{
		SetActionList(TComponentRef<TActionList>(*Actions_));
		const std::array<std::wstring_view, 4> Captions{ L"Add", L"Remove", L"Move Up", L"Move Down" };
		const std::array<std::string_view, 4> Names{ "AddPanel", "RemovePanel", "MovePanelUp", "MovePanelDown" };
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
					switch (I)
					{
						case 0:
							Add();
							break;
						case 1:
							Remove();
							break;
						case 2:
							Move(-1);
							break;
						case 3:
							Move(1);
							break;
					}
				});
			Toolbar_->AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Action));
		}
		Grid_->SetShowColumnHeaders(true);
		const std::array Columns{ TListViewColumn{ L"Panel", 56 }, TListViewColumn{ L"Text", 280 }, TListViewColumn{ L"Width", 96 },
			TListViewColumn{ L"Kind", 100 }, TListViewColumn{ L"Bevel", 84 } };
		Grid_->SetColumns(TListColumnCollection(Columns));
		Configured_ = true;
	}
	Visible = false;
	Realize();
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	Publish(Options.Value ? *Options.Value : TStatusBarPanelCollection{}, 0, Options.Value.has_value());
	if (!Self || !Current())
		return { TModalResult::Aborted, {} };
	if (!::Dcl::Detail::SetModalPublicationSubclass<Detail::StatusBarPanelsMessage>(
			GetHandle(), Detail::StatusBarPanelsObserver, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("Panels dialog observer");
	if (Detail::StatusBarPanelsActor && !PostMessageW(GetHandle(), Detail::StatusBarPanelsOpened, 0, 0))
		NativeError("Panels dialog fixture publication");
	Executing_ = true;

	struct TExecution
	{
		TComponentRef<TStatusBarPanelsDialog> Dialog;

		~TExecution()
		{
			if (Dialog)
				Dialog.Get()->Executing_ = false;
		}
	} Execution{ Self };

	const auto Result = ShowModal(Owner, ShowCommand);
	if (!Self)
		return { TModalResult::Aborted, {} };
	return { Result, Result == TModalResult::Accepted ? Accepted_ : std::optional<TStatusBarPanelCollection>{} };
}
