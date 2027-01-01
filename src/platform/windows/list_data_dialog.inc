namespace
{
	using Detail::Wide;
	using Detail::Utf8;
	constexpr UINT ListEditorOpened = WM_APP + 0xDF8, ListRefusalOpened = WM_APP + 0xDF9;
	constexpr UINT_PTR ListEditorObserver = 0xDCF8;
	thread_local void (*ListDialogActor)(TListDataDialog&) = nullptr;
	thread_local int ListDialogShow = SW_SHOWNORMAL;

	struct TListDraftRefusal : std::exception
	{
		std::wstring Text;

		explicit TListDraftRefusal(std::wstring V)
			: Text(std::move(V))
		{
		}

		const char* what() const noexcept override
		{
			return "List data validation refused.";
		}
	};

	std::wstring ListEditorError(const std::exception_ptr& Failure)
	{
		try
		{
			std::rethrow_exception(Failure);
		}
		catch (const TListDraftRefusal& Refusal)
		{
			return Refusal.Text;
		}
		catch (const std::exception&)
		{
			return Detail::ErrorText(Failure);
		}
	}

	void ValidateListDraftValue(const TListDataEditValue& V)
	{
		const std::array Values{ TPropertyAssignment{ "Style", std::int64_t{ static_cast<int>(V.Style) } },
			TPropertyAssignment{ "ShowColumnHeaders", V.ShowColumnHeaders }, TPropertyAssignment{ "Columns", V.Columns },
			TPropertyAssignment{ "Items", V.Items }, TPropertyAssignment{ "Groups", V.Groups }, TPropertyAssignment{ "SelectedKey", V.SelectedKey },
			TPropertyAssignment{ "FocusedKey", V.FocusedKey },
			TPropertyAssignment{ "IconSpacingWidth", std::int64_t{ V.IconSpacing ? V.IconSpacing->Width : -1 } },
			TPropertyAssignment{ "IconSpacingHeight", std::int64_t{ V.IconSpacing ? V.IconSpacing->Height : -1 } } };
		(void)TListView::StaticClass().PreparePersistentValues(Values);
	}

	class TValueListDraft final : public TListDataDraft
	{
	public:
		TListDataEditValue Value;

		explicit TValueListDraft(const TListDataEditValue& V)
			: Value(V)
		{
			ValidateListDraftValue(Value);
		}

		const TListDataEditValue& GetValue() const noexcept override
		{
			return Value;
		}

		TListDataDraftPreparation DoPrepare(const TListDataEditValue& V) const override
		{
			return Detail::FrameworkCallback(
				[&]() -> TListDataDraftPreparation
				{
					try
					{
						return { std::make_shared<const TValueListDraft>(V), {} };
					}
					catch (const std::invalid_argument&)
					{
						return { {}, Detail::ErrorText(std::current_exception()) };
					}
					catch (const std::out_of_range&)
					{
						return { {}, Detail::ErrorText(std::current_exception()) };
					}
				});
		}
	};

	const wchar_t* ListEditorTitle(TListDataEditorKind Kind)
	{
		switch (Kind)
		{
			case TListDataEditorKind::Columns:
				return L"List Columns Editor";
			case TListDataEditorKind::Items:
				return L"List Items Editor";
			case TListDataEditorKind::Groups:
				return L"List Groups Editor";
			case TListDataEditorKind::Spacing:
				return L"List Icon Spacing";
		}
		throw std::invalid_argument("Unknown list editor.");
	}

	std::int64_t ListEditorNumber(TTextEdit& Edit)
	{
		const auto Text = Utf8(Edit.GetEditText());
		std::int64_t N = 0;
		const auto Read = std::from_chars(Text.data(), Text.data() + Text.size(), N);
		if (Read.ec != std::errc{} || Read.ptr != Text.data() + Text.size() || N < -1 || N > INT_MAX)
			throw std::invalid_argument("Enter -1 or an integer in 0..2147483647.");
		return N;
	}

	void ListRemapCells(TListDataEditValue& V, std::span<const std::optional<std::size_t>> Mapping, std::vector<std::vector<unsigned char>>& Declared)
	{
		std::vector<TListViewItem> Rows(V.Items.GetValues().begin(), V.Items.GetValues().end());
		std::vector<std::vector<unsigned char>> Next;
		Next.reserve(Rows.size());
		for (std::size_t R = 0; R < Rows.size(); ++R)
		{
			auto& Row = Rows[R];
			std::vector<unsigned char> Flags(Mapping.empty() ? 0 : Mapping.size() - 1, 0);
			std::size_t Count = 0;
			for (std::size_t I = 1; I < Mapping.size(); ++I)
				if (Mapping[I] && *Mapping[I] > 0 && Declared.at(R).at(*Mapping[I] - 1))
				{
					Flags[I - 1] = 1;
					Count = I;
				}
			std::vector<std::wstring> Cells(Count, L"");
			for (std::size_t I = 1; I <= Count; ++I)
				if (Flags[I - 1])
					Cells[I - 1] = Row.SubItems.at(*Mapping[I] - 1);
			Row.SubItems = std::move(Cells);
			Next.push_back(std::move(Flags));
		}
		V.Items = TListItemCollection(Rows);
		Declared = std::move(Next);
	}

	struct TListRefusalActor
	{
		TForm& Dialog;
		std::function<void(TForm&)> Actor;
		std::exception_ptr Error;
	};

	LRESULT CALLBACK ListRefusalMessage(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
	{
		auto& S = *reinterpret_cast<TListRefusalActor*>(P);
		if (M == ListRefusalOpened)
		{
			try
			{
				if (S.Actor)
					S.Actor(S.Dialog);
			}
			catch (...)
			{
				S.Error = std::current_exception();
				S.Dialog.FinishModal(TModalResult::Aborted);
			}
			return 0;
		}
		if (M == WM_NCDESTROY)
			::Dcl::Detail::RemoveModalPublicationSubclass<ListRefusalMessage>(W, Id);
		return DefSubclassProc(W, M, A, B);
	}
}

TListDataDraft::~TListDataDraft() = default;

TListDataDraftPreparation TListDataDraft::Prepare(const TListDataEditValue& V) const
{
	try
	{
		return PrepareForDialog(V);
	}
	catch (const Detail::TFrameworkCallbackFailure& Failure)
	{
		std::rethrow_exception(Failure.Error);
	}
}

std::shared_ptr<const TListDataDraft> MakeListDataDraft(const TListDataEditValue& V)
{
	return std::make_shared<const TValueListDraft>(V);
}

void Detail::TListDataDialogAccess::Hooks(TListDataDialog& E, std::function<void(TForm&)> Initial, std::function<void(TListDataDialog&)> Opened,
	std::function<void(TForm&)> Refusal, std::function<void(std::exception_ptr)> Error)
{
	E.InitialHook_ = std::move(Initial);
	E.OpenedHook_ = std::move(Opened);
	E.RefusalHook_ = std::move(Refusal);
	E.ActorError_ = std::move(Error);
}

void Detail::TListDataDialogAccess::Opened(void (*Actor)(TListDataDialog&))
{
	ListDialogActor = Actor;
}

void Detail::TListDataDialogAccess::Visibility(int Show)
{
	ListDialogShow = Show;
}

int Detail::TListDataDialogAccess::Visibility()
{
	return ListDialogShow;
}

std::shared_ptr<const TListDataDraft> TListDataDialog::Prepare(const TListDataEditValue& V) const
{
	ValidateListDraftValue(V);
	const auto CheckImages = [&](const TListDataEditValue& Value)
	{
		for (unsigned I = 0; I < 2; ++I)
			if (Sources_[I].Ref)
				for (const auto& Row : Value.Items.GetValues())
					if (Row.ImageIndex && *Row.ImageIndex >= Sources_[I].Data.GetCount())
						throw std::out_of_range(
							I == 0 ? "List image index exceeds SmallImages source count." : "List image index exceeds LargeImages source count.");
	};
	CheckImages(V);
	const TComponentRef<TListDataDialog> Self(*const_cast<TListDataDialog*>(this));
	const auto Before = Draft_;
	auto Candidate = Detail::ApplicationCallback(
		[&]
		{
			return Before->PrepareForDialog(V);
		});
	if (!Self || !Self.Get()->Current())
		throw std::logic_error("List draft preparation was superseded.");
	if (!Candidate.Draft)
		throw TListDraftRefusal(std::move(Candidate.Error));
	ValidateListDraftValue(Candidate.Draft->GetValue());
	CheckImages(Candidate.Draft->GetValue());
	return std::move(Candidate.Draft);
}

TListDataDialog::TListDataDialog(TConstructionKey Key, const TListDataDialogOptions& Options)
	: TForm(Key)
	, Options_(Options)
	, Kind_(Options.Kind)
	, Draft_(Options.Draft)
{
	if (GetMode() != TCreationMode::Runtime || !Draft_)
		throw std::invalid_argument("List Data dialog requires Runtime mode and an explicit draft.");
	const auto& Initial = Draft_->GetValue();
	ValidateListDraftValue(Initial);
	(void)ListEditorTitle(Kind_);
	if (Kind_ == TListDataEditorKind::Columns)
		for (const auto& R : Initial.Items.GetValues())
		{
			std::vector<unsigned char> Flags(Initial.Columns.GetCount() ? Initial.Columns.GetCount() - 1 : 0, 0);
			for (std::size_t I = 0; I < R.SubItems.size(); ++I)
				Flags.at(I) = 1;
			DeclaredCells_.push_back(std::move(Flags));
		}
	for (unsigned I = 0; I < 2; ++I)
		if (const auto Ref = Options_.Images[I]; Ref.GetIdentity())
		{
			if (!Ref || &Ref.Get()->GetContext() != &GetContext())
				throw std::invalid_argument("List editor image source is unavailable.");
			auto& P = Sources_[I];
			P.Ref = Ref;
			P.Revision = Detail::ImageRevision(*Ref.Get());
			P.Data = Ref.Get()->GetImages();
			P.SourceSize = Ref.Get()->GetSourceSize();
			P.DisplaySize = Ref.Get()->GetDisplaySize();
			P.Depth = Ref.Get()->GetColorDepth();
		}
	const auto Kind = Kind_;
	SetGeometry(TFormGeometry{ { 0, 0 }, { 940, 620 } });
	SetMinWidth(800);
	SetMinHeight(560);
	SetCaption(Options_.Title.empty()
			? std::wstring(ListEditorTitle(Kind)) + (Options_.TargetName.empty() ? std::wstring{} : L" - " + Options_.TargetName)
			: Options_.Title);
	if (Kind != TListDataEditorKind::Spacing)
	{
		Actions_ = &Create<TActionList>();
		Actions_->Name = "ListCommands";
		SetActionList(TComponentRef<TActionList>(*Actions_));
		Tools_ = &Create<Detail::TCommandEditorToolBar>();
		Tools_->Name = "ListTools";
		Tools_->Parent = this;
		Tools_->Align = TAlign::Top;
		Tools_->SetShowCaptions(true);
		const std::array<const wchar_t*, 7> Captions{ L"Add", L"Delete", L"Move Up", L"Move Down", L"Choose Small", L"Choose Large", L"Retry View" };
		const unsigned Count = Kind == TListDataEditorKind::Items ? 7 : 5;
		for (unsigned I = 0; I < Count; ++I)
		{
			auto& A = Actions_->Add();
			A.Name = "ListCommand" + std::to_string(I);
			A.Caption = Captions[I == 4 && Count == 5 ? 6 : I];
			A.Hint = A.GetCaption();
			A.ImageIndex = static_cast<int>(I);
			Commands_.push_back(&A);
			A.GetOnExecute().BindRuntime(*this,
				[this, I](TComponent&)
				{
					Command(I);
				});
			Tools_->AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(A));
		}
		Rows_ = &Create<TListView>();
		Rows_->StoredOwnerData_ = true;
		Rows_->Name = "ListDraft";
		Rows_->Parent = this;
		Rows_->SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Entry", 130 }, TListViewColumn{ L"Details", -1 } }));
		if (Kind == TListDataEditorKind::Items)
			for (unsigned I = 0; I < 2; ++I)
				if (Sources_[I].Ref)
				{
					if (I == 1 && Sources_[1].Ref.GetIdentity() == Sources_[0].Ref.GetIdentity())
						PreviewImages_[1] = PreviewImages_[0];
					else
						PreviewImages_[I] = &Create<TImageList>(Sources_[I].SourceSize, Sources_[I].Depth, Sources_[I].DisplaySize);
					if (I == 0)
						Rows_->SetSmallImages(TComponentRef<TImageList>(*PreviewImages_[I]));
					else
						Rows_->SetLargeImages(TComponentRef<TImageList>(*PreviewImages_[I]));
				}
		Rows_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					Selected();
			});
	}
	else
	{
		SetGeometry(TFormGeometry{ { 0, 0 }, { 520, 340 } });
		SetMinWidth(480);
		SetMinHeight(320);
	}
	const auto Field = [&](TWinControl& C, std::string_view Name, std::wstring_view Label)
	{
		C.Name = Name;
		C.Parent = this;
		Fields_.push_back(&C);
		auto& L = Create<TLabel>();
		L.Parent = this;
		L.Caption = Label;
		Labels_.push_back(&L);
	};
	const auto TextField = [&](const char* Name, const wchar_t* Label, int Max)
	{
		auto& C = Create<TTextEdit>();
		C.SetMaxLength(Max);
		Field(C, Name, Label);
		C.GetOnEditChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					FieldsChanged();
			});
		C.GetOnAccept().BindRuntime(*this,
			[this](TComponent&)
			{
				this->Accept();
			});
		C.GetOnCancel().BindRuntime(*this,
			[this](TComponent&)
			{
				FinishModal(TModalResult::Cancelled);
			});
		return &C;
	};
	const auto Choice = [&](const char* Name, const wchar_t* Label)
	{
		auto& C = Create<TComboBox>();
		Field(C, Name, Label);
		C.GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					FieldsChanged();
			});
		return &C;
	};
	if (Kind == TListDataEditorKind::Columns)
	{
		Text_ = TextField("ColumnText", L"Text", INT_MAX);
		Number_ = TextField("ColumnWidth", L"Width (-1 fills)", 11);
		Alignment_ = Choice("ColumnAlignment", L"Alignment");
		Sort_ = Choice("ColumnSortIndicator", L"Sort indicator");
	}
	if (Kind == TListDataEditorKind::Items)
	{
		Key_ = TextField("ItemKey", L"Key", 256);
		Text_ = TextField("ItemText", L"Text", INT_MAX);
		Group_ = Choice("ItemGroup", L"Group");
		ItemEnabled_ = Choice("ItemEnabled", L"Enabled");
		Number_ = TextField("ItemImage", L"Shared image index (-1 none)", 11);
		SubItems_ = &Create<TButton>();
		SubItems_->Caption = L"Edit SubItems…";
		Field(*SubItems_, "ItemSubItems", L"Declared subitem cells");
		SubItems_->GetOnClick().BindRuntime(*this,
			[this](TComponent&)
			{
				EditSubItems();
			});
		Selected_ = Choice("ConfiguredSelected", L"Configured selected key");
		Focused_ = Choice("ConfiguredFocused", L"Configured focused key");
		Selected_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					ConfiguredChanged(false);
			});
		Focused_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					ConfiguredChanged(true);
			});
	}
	if (Kind == TListDataEditorKind::Groups)
	{
		Key_ = TextField("GroupKey", L"Key", 256);
		Text_ = TextField("GroupText", L"Text", INT_MAX);
		Collapsible_ = Choice("GroupCollapsible", L"Collapsible");
		Collapsed_ = Choice("GroupCollapsed", L"Configured collapsed");
		Reassign_ = Choice("AffectedItems", L"Explicit policy for affected items");
		Reassign_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					UpdateCommands();
			});
	}
	if (Kind == TListDataEditorKind::Spacing)
	{
		Automatic_ = Choice("AutomaticSpacing", L"Spacing policy");
		Number_ = TextField("SpacingWidth", L"Width", 5);
		Height_ = TextField("SpacingHeight", L"Height", 5);
	}
	Status_ = &Create<TLabel>();
	Status_->Name = "ListStatus";
	Status_->Parent = this;
	Ok_ = &Create<TButton>();
	Ok_->Name = "ListOK";
	Ok_->Parent = this;
	Ok_->Caption = L"OK";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Name = "ListCancel";
	Cancel_->Parent = this;
	Cancel_->Caption = L"Cancel";
	Cancel_->ControlId = IDCANCEL;
	Ok_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			this->Accept();
		});
	Cancel_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			FinishModal(TModalResult::Cancelled);
		});
}

bool TListDataDialog::ContextCurrent()
{
	const TComponentRef<TListDataDialog> Self(*this);
	if (Accepting_ || Accepted_)
		return !Executing_ || static_cast<bool>(Owner_);
	bool Valid = (!Executing_ || Owner_) &&
		(!Options_.Current ||
			Detail::ApplicationCallback(
				[&]
				{
					return Options_.Current();
				}));
	if (!Self)
		return false;
	Valid = Valid && (!Executing_ || Owner_);
	if (Valid)
		for (const auto& Source : Sources_)
			if (Source.Ref.GetIdentity() && (!Source.Ref || Detail::ImageRevision(*Source.Ref.Get()) != Source.Revision))
			{
				Valid = false;
				break;
			}
	return Valid;
}

bool TListDataDialog::Current()
{
	const TComponentRef<TListDataDialog> Self(*this);
	const bool Valid = ContextCurrent();
	if (Self && !Valid && Executing_)
		Abort();
	return Valid;
}

void TListDataDialog::Abort()
{
	if (Executing_ && GetDialogActive())
		Detail::TFormAccess::AbortModal(*this);
}

void TListDataDialog::Resize(TPixelSize ClientPixels)
{
	Detail::FrameworkCallback(
		[&]
		{
			const auto Dpi = *GetWindowDpi();
			const auto Client = PixelsToLogical(ClientPixels, Dpi);
			const int W = Client.Width, H = Client.Height,
					  FieldTop = Tools_ ? PixelsToLogical(TPixelSize{ 0, Tools_->GetNativeBounds()->Height }, Dpi).Height + 12 : 12,
					  Split = Rows_ ? std::max(220, W * 2 / 5) : 0, FieldLeft = Rows_ ? Split + 28 : 16;
			if (Rows_)
				Rows_->SetGeometry(TChildGeometry{ { 12, FieldTop }, Split, std::max(0, H - FieldTop - 70) });
			for (std::size_t I = 0; I < Fields_.size(); ++I)
			{
				Labels_[I]->SetGeometry(TChildGeometry{ { FieldLeft, FieldTop + static_cast<int>(I) * 66 }, std::max(0, W - FieldLeft - 16), 20 });
				auto Geometry = std::get<TChildGeometry>(Fields_[I]->GetGeometry());
				Geometry.Position = { FieldLeft, FieldTop + 20 + static_cast<int>(I) * 66 };
				Geometry.Width = std::max(0, W - FieldLeft - 16);
				if (Geometry.Height)
					Geometry.Height = 24;
				Fields_[I]->SetGeometry(Geometry);
			}
			Status_->SetGeometry(TChildGeometry{ { 12, H - 56 }, std::max(0, W - 230), 44 });
			Ok_->SetGeometry(TChildGeometry{ { W - 208, H - 40 }, 92, 28 });
			Cancel_->SetGeometry(TChildGeometry{ { W - 104, H - 40 }, 92, 28 });
		});
}

void TListDataDialog::Project()
{
	Detail::TApplicationFailureScope Applications;
	try
	{
		ProjectCore();
	}
	catch (...)
	{
		if (auto App = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(App);
		const auto Error = std::current_exception();
		if (Rows_)
			Rows_->ReleaseHandle();
		Ready_ = false;
		Detail::TFormAccess::ReportDeferred(*this, Error, TDeferredFailureSource::EditorPreview);
		try
		{
			Status_->Caption = L"List view unavailable. Use Retry View.";
		}
		catch (...)
		{
			Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), TDeferredFailureSource::Status);
		}
		UpdateCommands();
	}
}

void TListDataDialog::ProjectCore()
{
	if (!Current())
		return;
	Ready_ = false;
	Projecting_ = true;
	const TComponentRef<TListDataDialog> Self(*this);

	struct TEnd
	{
		TComponentRef<TListDataDialog> Self;

		~TEnd()
		{
			if (Self)
				Self.Get()->Projecting_ = false;
		}
	} End{ Self };

	const auto V = Draft_->GetValue();
	if (Rows_)
	{
		std::vector<TListViewItem> Items;
		const auto Count = Kind_ == TListDataEditorKind::Columns ? V.Columns.GetCount()
			: Kind_ == TListDataEditorKind::Items                ? V.Items.GetCount()
																 : V.Groups.GetCount();
		Items.reserve(Count);
		for (std::size_t I = 0; I < Count; ++I)
		{
			TListViewItem R{ std::to_string(I), L"", "", {} };
			if (Kind_ == TListDataEditorKind::Columns)
			{
				const auto& C = V.Columns.Get(I);
				R.Text = I == 0 ? L"Primary" : L"Column " + std::to_wstring(I);
				R.SubItems = { C.Text + L"; width=" + std::to_wstring(C.Width) };
			}
			else if (Kind_ == TListDataEditorKind::Items)
			{
				const auto& Row = V.Items.Get(I);
				R.Text = Wide(Row.Key);
				R.ImageIndex = Row.ImageIndex;
				R.SubItems = { Row.Text + L"; group=" + Wide(Row.GroupKey) };
			}
			else
			{
				const auto& G = V.Groups.Get(I);
				R.Text = Wide(G.Key);
				R.SubItems = { G.Text + (G.Collapsed ? L"; collapsed" : L"; expanded") };
			}
			Items.push_back(std::move(R));
		}
		if (Selection_ && *Selection_ >= Count)
			Selection_ = {};
		Rows_->BeginUpdate();
		try
		{
			Rows_->SetItems(TListItemCollection(Items));
			Rows_->SetSelectedKey(Selection_ ? std::to_string(*Selection_) : "");
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			try
			{
				Rows_->EndUpdate();
			}
			catch (...)
			{
			}
			std::rethrow_exception(Error);
		}
		Rows_->EndUpdate();
		if (!Rows_->GetHandle())
			Rows_->Realize();
	}
	Ready_ = true;
	FieldsValid_ = true;
	Populate();
	UpdateCommands(Detail::TProjectionContext::Throwing);
}

void TListDataDialog::Populate()
{
	const bool Old = std::exchange(Projecting_, true);

	struct TEnd
	{
		bool& Flag;
		bool Old;

		~TEnd()
		{
			Flag = Old;
		}
	} End{ Projecting_, Old };

	const auto V = Draft_->GetValue();
	const bool Has = Selection_.has_value();
	for (auto* F : Fields_)
		F->Enabled = Has || Kind_ == TListDataEditorKind::Spacing;
	if (Kind_ == TListDataEditorKind::Columns)
	{
		Text_->SetText(Has ? V.Columns.Get(*Selection_).Text : L"");
		Number_->SetText(Has ? std::to_wstring(V.Columns.Get(*Selection_).Width) : L"");
		const std::array<std::wstring_view, 3> Alignments{ L"Left", L"Right", L"Center" };
		const std::array<std::wstring_view, 3> Indicators{ L"None", L"Ascending", L"Descending" };
		Alignment_->SetItems(Alignments, Has ? static_cast<int>(V.Columns.Get(*Selection_).Alignment) : 0);
		Sort_->SetItems(Indicators, Has ? static_cast<int>(V.Columns.Get(*Selection_).SortIndicator) : 0);
	}
	if (Kind_ == TListDataEditorKind::Items)
	{
		Key_->SetText(Has ? Wide(V.Items.Get(*Selection_).Key) : L"");
		Text_->SetText(Has ? V.Items.Get(*Selection_).Text : L"");
		Number_->SetText(Has && V.Items.Get(*Selection_).ImageIndex ? std::to_wstring(*V.Items.Get(*Selection_).ImageIndex) : L"-1");
		const std::array<std::wstring_view, 2> Booleans{ L"false", L"true" };
		ItemEnabled_->SetItems(Booleans, Has && V.Items.Get(*Selection_).Enabled ? 1 : 0);
		const auto RefreshChoices = [](auto Records, std::vector<std::string>& Keys, std::wstring_view EmptyLabel, bool AlwaysEmpty, auto Controls)
		{
			const bool IncludeEmpty = AlwaysEmpty || std::ranges::empty(Records);
			const auto Offset = static_cast<std::size_t>(IncludeEmpty);
			if ((!IncludeEmpty || (!Keys.empty() && Keys.front().empty())) &&
				std::ranges::equal(Records, std::span(Keys).subspan(Offset), {},
					[](const auto& R)
					{
						return std::string_view(R.Key);
					}))
				return;
			std::vector<std::wstring> Labels;
			Keys.clear();
			if (IncludeEmpty)
			{
				Keys.emplace_back();
				Labels.emplace_back(EmptyLabel);
			}
			for (const auto& R : Records)
			{
				Keys.push_back(R.Key);
				Labels.push_back(Wide(R.Key));
			}
			std::vector<std::wstring_view> Views(Labels.begin(), Labels.end());
			for (auto* Control : Controls)
				Control->SetItems(Views);
		};
		RefreshChoices(V.Groups.GetValues(), GroupsChoices_, L"(ungrouped)", false, std::array{ Group_ });
		RefreshChoices(
			V.Items.GetValues() | std::views::filter(&TListViewItem::Enabled), KeyChoices_, L"(none)", true, std::array{ Selected_, Focused_ });
		const auto SelectChoice = [](TComboBox& Control, const auto& Choices, const auto& Key)
		{
			const auto At = std::find(Choices.begin(), Choices.end(), Key);
			const auto Index = At == Choices.end() ? std::nullopt : std::optional<std::size_t>(At - Choices.begin());
			if (Control.GetCurrentIndex() != Index)
				Control.SetSelectedIndex(Index);
		};
		SelectChoice(*Group_, GroupsChoices_, Has ? V.Items.Get(*Selection_).GroupKey : GroupsChoices_.front());
		SelectChoice(*Selected_, KeyChoices_, V.SelectedKey);
		SelectChoice(*Focused_, KeyChoices_, V.FocusedKey);
		Selected_->Enabled = Ready_;
		Focused_->Enabled = Ready_;
		SubItems_->Enabled = Has;
	}
	if (Kind_ == TListDataEditorKind::Groups)
	{
		Key_->SetText(Has ? Wide(V.Groups.Get(*Selection_).Key) : L"");
		Text_->SetText(Has ? V.Groups.Get(*Selection_).Text : L"");
		const std::array<std::wstring_view, 2> Booleans{ L"false", L"true" };
		Collapsible_->SetItems(Booleans, Has && V.Groups.Get(*Selection_).Collapsible ? 1 : 0);
		Collapsed_->SetItems(Booleans, Has && V.Groups.Get(*Selection_).Collapsed ? 1 : 0);
		ReassignChoices_.clear();
		ReassignChoices_.push_back({ TReassign::Unchosen, {} });
		std::vector<std::wstring> Choices{ L"(choose explicitly)" };
		for (std::size_t I = 0; I < V.Groups.GetCount(); ++I)
			if (!Selection_ || I != *Selection_)
			{
				ReassignChoices_.push_back({ TReassign::Group, V.Groups.Get(I).Key });
				Choices.push_back(L"Reassign to " + Wide(V.Groups.Get(I).Key));
			}
		ReassignChoices_.push_back({ TReassign::DeleteItems, {} });
		Choices.push_back(L"Delete affected items");
		if (V.Groups.GetCount() == 1)
		{
			ReassignChoices_.push_back({ TReassign::ClearGroups, {} });
			Choices.push_back(L"Clear item groups (remove last group)");
		}
		if (!V.Groups.GetCount())
		{
			ReassignChoices_.push_back({ TReassign::AssignNew, {} });
			Choices.push_back(L"Assign existing items to the new group");
		}
		std::vector<std::wstring_view> Views;
		for (const auto& C : Choices)
			Views.push_back(C);
		Reassign_->SetItems(Views, 0);
		Reassign_->Enabled = Ready_;
	}
	if (Kind_ == TListDataEditorKind::Spacing)
	{
		const std::array<std::wstring_view, 2> Policies{ L"Automatic", L"Explicit" };
		Automatic_->SetItems(Policies, V.IconSpacing ? 1 : 0);
		Number_->SetText(V.IconSpacing ? std::to_wstring(V.IconSpacing->Width) : L"");
		Height_->SetText(V.IconSpacing ? std::to_wstring(V.IconSpacing->Height) : L"");
		Number_->Enabled = V.IconSpacing.has_value();
		Height_->Enabled = V.IconSpacing.has_value();
	}
}

void TListDataDialog::Selected()
{
	if (!Current() || !Rows_)
		return;
	const auto Key = Rows_->GetSelectedKey();
	Selection_ = {};
	if (!Key.empty())
	{
		std::size_t I = 0;
		const auto R = std::from_chars(Key.data(), Key.data() + Key.size(), I);
		if (R.ec == std::errc{} && R.ptr == Key.data() + Key.size())
			Selection_ = I;
	}
	FieldsValid_ = true;
	Populate();
	UpdateCommands();
}

void TListDataDialog::Publish(
	std::shared_ptr<const TListDataDraft> Candidate, std::optional<std::size_t> Next, std::optional<TCellDeclarations> Cells)
{
	if (!Current())
		return;
	Draft_ = std::move(Candidate);
	if (Cells)
		DeclaredCells_.swap(*Cells);
	Selection_ = Next;
	FieldsValid_ = true;
	Project();
}

void TListDataDialog::FieldsChanged()
{
	Detail::TApplicationFailureScope Applications;
	if (!Current() || !Ready_ || Projecting_ || (!Selection_ && Kind_ != TListDataEditorKind::Spacing))
		return;
	try
	{
		auto V = Draft_->GetValue();
		if (Kind_ == TListDataEditorKind::Columns)
		{
			auto C = std::vector<TListViewColumn>(V.Columns.GetValues().begin(), V.Columns.GetValues().end());
			C.at(*Selection_) = { std::wstring(Text_->GetEditText()), static_cast<int>(ListEditorNumber(*Number_)),
				static_cast<THeaderAlignment>(Alignment_->GetCurrentIndex().value()),
				static_cast<TListSortIndicator>(Sort_->GetCurrentIndex().value()) };
			V.Columns = TListColumnCollection(C);
		}
		if (Kind_ == TListDataEditorKind::Items)
		{
			auto Rows = std::vector<TListViewItem>(V.Items.GetValues().begin(), V.Items.GetValues().end());
			auto& R = Rows.at(*Selection_);
			const auto Old = R.Key;
			R.Key = Utf8(Key_->GetEditText());
			R.Text = Text_->GetEditText();
			const auto G = Group_->GetCurrentIndex();
			if (!G)
				throw std::invalid_argument("Choose an item group.");
			R.GroupKey = GroupsChoices_.at(*G);
			const auto N = ListEditorNumber(*Number_);
			R.ImageIndex = N < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(N);
			R.Enabled = ItemEnabled_->GetCurrentIndex() == 1;
			if (V.SelectedKey == Old)
				V.SelectedKey = R.Enabled ? R.Key : "";
			if (V.FocusedKey == Old)
				V.FocusedKey = R.Enabled ? R.Key : "";
			V.Items = TListItemCollection(Rows);
		}
		if (Kind_ == TListDataEditorKind::Groups)
		{
			auto Groups = std::vector<TListViewGroup>(V.Groups.GetValues().begin(), V.Groups.GetValues().end());
			auto& G = Groups.at(*Selection_);
			const auto Old = G.Key;
			G.Key = Utf8(Key_->GetEditText());
			G.Text = Text_->GetEditText();
			G.Collapsible = Collapsible_->GetCurrentIndex() == 1;
			G.Collapsed = Collapsed_->GetCurrentIndex() == 1;
			auto Rows = std::vector<TListViewItem>(V.Items.GetValues().begin(), V.Items.GetValues().end());
			for (auto& R : Rows)
				if (R.GroupKey == Old)
					R.GroupKey = G.Key;
			V.Groups = TListGroupCollection(Groups);
			V.Items = TListItemCollection(Rows);
		}
		if (Kind_ == TListDataEditorKind::Spacing)
		{
			const bool Explicit = Automatic_->GetCurrentIndex() == 1;
			Number_->Enabled = Explicit;
			Height_->Enabled = Explicit;
			if (Explicit)
				V.IconSpacing = TLogicalSize{ static_cast<int>(ListEditorNumber(*Number_)), static_cast<int>(ListEditorNumber(*Height_)) };
			else
				V.IconSpacing = {};
		}
		auto Candidate = Prepare(V);
		Draft_ = std::move(Candidate);
		FieldsValid_ = true;
		Status_->Caption = L"Validated draft. Changes apply only on OK.";
		if (Rows_)
		{
			const auto Index = Selection_;
			const bool Old = std::exchange(Projecting_, true);

			struct TEnd
			{
				bool& Flag;
				bool Old;

				~TEnd()
				{
					Flag = Old;
				}
			} End{ Projecting_, Old };

			auto Values = std::vector<TListViewItem>(Rows_->GetItems().GetValues().begin(), Rows_->GetItems().GetValues().end());
			auto& R = Values.at(*Index);
			if (Kind_ == TListDataEditorKind::Columns)
				R.SubItems = { V.Columns.Get(*Index).Text + L"; width=" + std::to_wstring(V.Columns.Get(*Index).Width) };
			if (Kind_ == TListDataEditorKind::Items)
			{
				R.Text = Wide(V.Items.Get(*Index).Key);
				R.ImageIndex = V.Items.Get(*Index).ImageIndex;
				R.SubItems = { V.Items.Get(*Index).Text + L"; group=" + Wide(V.Items.Get(*Index).GroupKey) };
			}
			if (Kind_ == TListDataEditorKind::Groups)
			{
				R.Text = Wide(V.Groups.Get(*Index).Key);
				R.SubItems = { V.Groups.Get(*Index).Text };
			}
			Rows_->BeginUpdate();
			try
			{
				Rows_->SetItems(TListItemCollection(Values));
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				try
				{
					Rows_->EndUpdate();
				}
				catch (...)
				{
				}
				std::rethrow_exception(Error);
			}
			Rows_->EndUpdate();
		}
		if (Rows_)
			Populate();
		UpdateCommands();
	}
	catch (const std::exception&)
	{
		if (auto Error = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Error);
		OperationError_ = std::current_exception();
		FieldsValid_ = false;
		Status_->Caption = ListEditorError(OperationError_);
		if (Rows_ && !Rows_->GetHandle())
			Ready_ = false;
		UpdateCommands();
	}
}

void TListDataDialog::ConfiguredChanged(bool Focus)
{
	Detail::TApplicationFailureScope Applications;
	if (!Current() || !Ready_ || !FieldsValid_)
		return;
	const auto At = (Focus ? Focused_ : Selected_)->GetCurrentIndex();
	if (!At)
		return;
	try
	{
		auto V = Draft_->GetValue();
		(Focus ? V.FocusedKey : V.SelectedKey) = KeyChoices_.at(*At);
		auto Candidate = Prepare(V);
		Draft_ = std::move(Candidate);
		Status_->Caption = L"Configured key changed in the draft.";
	}
	catch (const std::exception&)
	{
		if (auto Error = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Error);
		OperationError_ = std::current_exception();
		Refuse(ListEditorError(OperationError_));
	}
}

void TListDataDialog::UpdateCommands()
{
	UpdateCommands(Detail::TProjectionContext::Reporting);
}

void TListDataDialog::UpdateCommands(Detail::TProjectionContext Context)
{
	const bool Live = Current(), Valid = Live && Ready_ && FieldsValid_, Has = Selection_.has_value();
	const auto V = Draft_->GetValue();
	const auto Count = Kind_ == TListDataEditorKind::Columns ? V.Columns.GetCount()
		: Kind_ == TListDataEditorKind::Items                ? V.Items.GetCount()
															 : V.Groups.GetCount();
	if (Tools_)
		for (unsigned I = 0; I < Commands_.size(); ++I)
		{
			bool Available = Valid;
			if (I == 0)
				Available = Available && Count < INT_MAX;
			if (I == 1)
				Available = Available && Has && (Kind_ != TListDataEditorKind::Columns || *Selection_ != 0);
			if (I == 2)
				Available = Available && Has && *Selection_ > (Kind_ == TListDataEditorKind::Columns ? 1U : 0U);
			if (I == 3)
				Available = Available && Has && *Selection_ + 1 < Count && (Kind_ != TListDataEditorKind::Columns || *Selection_ != 0);
			if (Kind_ == TListDataEditorKind::Items && (I == 4 || I == 5))
				Available = Available && Has && static_cast<bool>(Sources_[I - 4].Ref);
			if (I == Commands_.size() - 1)
				Available = Live && !Ready_;
			Commands_[I]->Enabled = Available;
		}
	if (!Ready_)
		for (auto* Field : Fields_)
			Field->Enabled = false;
	Ok_->Enabled = Valid;
	if (Actions_)
		Detail::TFormAccess::UpdateCommands(*this, Context);
}

void TListDataDialog::Command(unsigned C)
{
	Detail::TApplicationFailureScope Applications;
	const auto Retry = Kind_ == TListDataEditorKind::Items ? 6U : 4U;
	if (C == Retry)
	{
		if (Current())
			Project();
		return;
	}
	if (!Current() || !Ready_ || !FieldsValid_)
		return;
	if (Kind_ == TListDataEditorKind::Items && (C == 4 || C == 5))
	{
		ChooseImage(C - 4);
		return;
	}
	try
	{
		auto V = Draft_->GetValue();
		auto Next = Selection_;
		std::optional<TCellDeclarations> Cells;
		const auto Unique = [](std::string_view Prefix, const auto& Values)
		{
			std::unordered_set<std::string_view> Keys;
			Keys.reserve(Values.size());
			for (const auto& Row : Values)
				Keys.insert(Row.Key);
			for (std::size_t I = 1;; ++I)
			{
				auto Candidate = std::string(Prefix) + std::to_string(I);
				if (!Keys.contains(Candidate))
					return Candidate;
			}
		};
		if (Kind_ == TListDataEditorKind::Columns)
		{
			auto Columns = std::vector<TListViewColumn>(V.Columns.GetValues().begin(), V.Columns.GetValues().end());
			std::vector<std::optional<std::size_t>> Mapping;
			for (std::size_t I = 0; I < Columns.size(); ++I)
				Mapping.emplace_back(I);
			if (C == 0)
			{
				Columns.push_back({ L"Column", 100 });
				Mapping.emplace_back();
				Next = Columns.size() - 1;
			}
			else if (C == 1)
			{
				if (!Selection_ || !*Selection_)
					throw std::invalid_argument("The primary column cannot be removed.");
				Columns.erase(Columns.begin() + *Selection_);
				Mapping.erase(Mapping.begin() + *Selection_);
				Next = std::min(*Selection_, Columns.size() - 1);
			}
			else if (C == 2 || C == 3)
			{
				if (!Selection_ || !*Selection_ || (C == 2 && *Selection_ == 1) || (C == 3 && *Selection_ + 1 >= Columns.size()))
					throw std::invalid_argument("The primary column cannot be moved.");
				const auto To = C == 2 ? *Selection_ - 1 : *Selection_ + 1;
				std::swap(Columns[*Selection_], Columns[To]);
				std::swap(Mapping[*Selection_], Mapping[To]);
				Next = To;
			}
			Cells = DeclaredCells_;
			ListRemapCells(V, Mapping, *Cells);
			V.Columns = TListColumnCollection(Columns);
		}
		if (Kind_ == TListDataEditorKind::Items)
		{
			auto Rows = std::vector<TListViewItem>(V.Items.GetValues().begin(), V.Items.GetValues().end());
			if (C == 0)
			{
				const auto Key = Unique("Item", Rows);
				const auto Group = V.Groups.GetCount() ? V.Groups.Get(0).Key : std::string{};
				Rows.push_back({ Key, L"Item", Group, {} });
				Next = Rows.size() - 1;
			}
			else if (C == 1)
			{
				const auto Key = Rows.at(*Selection_).Key;
				Rows.erase(Rows.begin() + *Selection_);
				if (V.SelectedKey == Key)
					V.SelectedKey.clear();
				if (V.FocusedKey == Key)
					V.FocusedKey.clear();
				Next = Rows.empty() ? std::optional<std::size_t>{} : std::min(*Selection_, Rows.size() - 1);
			}
			else if (C == 2 || C == 3)
			{
				const auto To = C == 2 ? *Selection_ - 1 : *Selection_ + 1;
				std::swap(Rows.at(*Selection_), Rows.at(To));
				Next = To;
			}
			V.Items = TListItemCollection(Rows);
		}
		if (Kind_ == TListDataEditorKind::Groups)
		{
			auto Groups = std::vector<TListViewGroup>(V.Groups.GetValues().begin(), V.Groups.GetValues().end());
			auto Rows = std::vector<TListViewItem>(V.Items.GetValues().begin(), V.Items.GetValues().end());
			const auto Choice = ReassignChoices_.at(Reassign_->GetCurrentIndex().value_or(0));
			if (C == 0)
			{
				const auto Key = Unique("Group", Groups);
				if (Groups.empty() && !Rows.empty())
				{
					if (Choice.Kind != TReassign::AssignNew)
						throw std::invalid_argument("Choose assigning existing items to the new group before adding the first group.");
					for (auto& R : Rows)
						R.GroupKey = Key;
				}
				Groups.push_back({ Key, L"Group", true, false });
				Next = Groups.size() - 1;
			}
			else if (C == 1)
			{
				const auto Key = Groups.at(*Selection_).Key;
				const bool Used = std::any_of(Rows.begin(), Rows.end(),
					[&](const auto& R)
					{
						return R.GroupKey == Key;
					});
				if (Used)
				{
					if (Choice.Kind == TReassign::Group)
					{
						for (auto& R : Rows)
							if (R.GroupKey == Key)
								R.GroupKey = Choice.Key;
					}
					else if (Choice.Kind == TReassign::DeleteItems)
					{
						std::erase_if(Rows,
							[&](const auto& R)
							{
								if (R.GroupKey != Key)
									return false;
								if (V.SelectedKey == R.Key)
									V.SelectedKey.clear();
								if (V.FocusedKey == R.Key)
									V.FocusedKey.clear();
								return true;
							});
					}
					else if (Choice.Kind == TReassign::ClearGroups && Groups.size() == 1)
						for (auto& R : Rows)
							R.GroupKey.clear();
					else
						throw std::invalid_argument(
							"Explicitly reassign or delete affected items before removing this group. Removing the last group can explicitly clear item groups.");
				}
				Groups.erase(Groups.begin() + *Selection_);
				Next = Groups.empty() ? std::optional<std::size_t>{} : std::min(*Selection_, Groups.size() - 1);
			}
			else if (C == 2 || C == 3)
			{
				const auto To = C == 2 ? *Selection_ - 1 : *Selection_ + 1;
				std::swap(Groups.at(*Selection_), Groups.at(To));
				Next = To;
			}
			V.Groups = TListGroupCollection(Groups);
			V.Items = TListItemCollection(Rows);
		}
		auto Candidate = Prepare(V);
		Publish(std::move(Candidate), Next, std::move(Cells));
	}
	catch (const std::exception&)
	{
		if (auto Error = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Error);
		OperationError_ = std::current_exception();
		Refuse(ListEditorError(OperationError_));
	}
}

void TListDataDialog::ChooseImage(unsigned Slot)
{
	Detail::TApplicationFailureScope Applications;
	if (!Current() || !Ready_ || !FieldsValid_ || !Selection_ || !Sources_[Slot].Ref)
		return;
	auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(GetContext()));
	TImageListDialogOptions O;
	O.Title = Slot == 0 ? L"Choose Small Image" : L"Choose Large Image";
	O.Mode = TImageListDialogMode::Choose;
	O.Images = Sources_[Slot].Data;
	O.SourceSize = Sources_[Slot].SourceSize;
	O.DisplaySize = Sources_[Slot].DisplaySize;
	O.Depth = Sources_[Slot].Depth;
	const auto V = Draft_->GetValue();
	O.SelectedIndex = V.Items.Get(*Selection_).ImageIndex ? static_cast<std::int64_t>(*V.Items.Get(*Selection_).ImageIndex) : -1;
	const TComponentRef<TListDataDialog> Self(*this);
	O.Current = [Self]
	{
		return Self && Self.Get()->ContextCurrent();
	};
	O.Accept = [Self](const TPropertyDialogValue& Chosen) -> TImageListAcceptResult
	{
		if (!Self || !Self.Get()->ContextCurrent())
			return { false, L"The list editing source or either image source changed." };
		auto& E = *Self.Get();
		try
		{
			auto V = E.Draft_->GetValue();
			auto Rows = std::vector<TListViewItem>(V.Items.GetValues().begin(), V.Items.GetValues().end());
			const auto I = std::get<std::int64_t>(Chosen);
			Rows.at(*E.Selection_).ImageIndex = I < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(I);
			V.Items = TListItemCollection(Rows);
			auto Candidate = E.Prepare(V);
			E.Publish(std::move(Candidate), E.Selection_);
			return {};
		}
		catch (const std::exception&)
		{
			if (auto App = Detail::TApplicationFailureScope::CurrentError())
				std::rethrow_exception(App);
			E.OperationError_ = std::current_exception();
			return { false, ListEditorError(E.OperationError_) };
		}
	};
	Dialog->Execute(*this, O, ShowCommand_);
	if (Self)
		Current();
}

void TListDataDialog::EditSubItems()
{
	Detail::TApplicationFailureScope Applications;
	if (!Current() || !Ready_ || !FieldsValid_ || !Selection_)
		return;
	const auto V = Draft_->GetValue();
	auto Dialog = MakeComponent<TStringListDialog>(TConstructionContext(GetContext()));
	TStringListDialogOptions O;
	O.Title = L"String List Editor - SubItems";
	std::vector<std::wstring_view> Cells;
	for (const auto& Cell : V.Items.Get(*Selection_).SubItems)
		Cells.push_back(Cell);
	O.Value = TStringList(Cells);
	const TComponentRef<TListDataDialog> Self(*this);
	O.Current = [Self]
	{
		return Self && Self.Get()->ContextCurrent();
	};
	O.Accept = [Self](const TStringList& Cells) -> TStringListAcceptResult
	{
		if (!Self || !Self.Get()->ContextCurrent())
			return { false, L"The list editing source changed." };
		auto& E = *Self.Get();
		try
		{
			auto V = E.Draft_->GetValue();
			auto Rows = std::vector<TListViewItem>(V.Items.GetValues().begin(), V.Items.GetValues().end());
			auto& SubItems = Rows.at(*E.Selection_).SubItems;
			SubItems.clear();
			for (std::size_t I = 0; I < Cells.GetCount(); ++I)
				SubItems.emplace_back(Cells.GetItem(I));
			V.Items = TListItemCollection(Rows);
			auto Candidate = E.Prepare(V);
			E.Publish(std::move(Candidate), E.Selection_);
			return {};
		}
		catch (const std::exception&)
		{
			if (auto App = Detail::TApplicationFailureScope::CurrentError())
				std::rethrow_exception(App);
			E.OperationError_ = std::current_exception();
			return { false, ListEditorError(E.OperationError_) };
		}
	};
	Dialog->Execute(*this, O, ShowCommand_);
	if (Self)
		Current();
}

void TListDataDialog::Refuse(std::wstring_view Text)
{
	if (!Current())
		return;
	auto Dialog = MakeComponent<TForm>(TConstructionContext(GetContext()));
	Dialog->Name = "ListRefusal";
	Dialog->Caption = L"Cannot edit list";
	Dialog->SetGeometry(TFormGeometry{ { 0, 0 }, { 560, 240 } });
	Dialog->SetBorderStyle(TFormBorderStyle::Dialog);
	Dialog->SetPlacement(TFormPlacement::CenterOwner);
	auto& Label = Dialog->Create<TLabel>();
	Label.Parent = Dialog.get();
	Label.SetGeometry(TChildGeometry{ { 16, 16 }, 520, 128 });
	Label.Caption = Text;
	auto& Ok = Dialog->Create<TButton>();
	Ok.Parent = Dialog.get();
	Ok.Name = "RefusalOK";
	Ok.Caption = L"OK";
	Ok.SetGeometry(TChildGeometry{ { 448, 166 }, 90, 28 });
	Ok.GetOnClick().BindRuntime(*Dialog,
		[Ref = TComponentRef<TForm>(*Dialog)](TComponent&)
		{
			if (Ref)
				Ref.Get()->FinishModal(TModalResult::Accepted);
		});
	Dialog->SetDefaultButton(TComponentRef<TButton>(Ok));
	Dialog->SetCancelButton(TComponentRef<TButton>(Ok));
	Dialog->SetWindowOwner(TComponentRef<TForm>(*this));
	Dialog->Visible = false;
	Dialog->Realize();
	TListRefusalActor Actor{ *Dialog, RefusalHook_, {} };
	if (Actor.Actor)
	{
		if (!::Dcl::Detail::SetModalPublicationSubclass<ListRefusalMessage>(
				Dialog->GetHandle(), ListEditorObserver, reinterpret_cast<DWORD_PTR>(&Actor)))
			throw std::system_error(GetLastError(), std::system_category(), "List refusal association");
		if (!PostMessageW(Dialog->GetHandle(), ListRefusalOpened, 0, 0))
			throw std::system_error(GetLastError(), std::system_category(), "List refusal delivery");
	}
	Dialog->ShowModal(*this, ShowCommand_);
	if (Actor.Error)
		std::rethrow_exception(Actor.Error);
}

void TListDataDialog::Accept()
{
	Detail::TApplicationFailureScope Applications;
	if (Accepting_ || Accepted_ || !Current() || !Ready_ || !FieldsValid_)
		return;
	const TComponentRef<TListDataDialog> Self(*this);
	try
	{
		auto V = Draft_->GetValue();
		if (!Current())
			return;
		Accepting_ = true;

		struct TEnd
		{
			bool& Flag;

			~TEnd()
			{
				Flag = false;
			}
		} End{ Accepting_ };

		const auto Result = Options_.Accept ? Detail::ApplicationCallback(
												  [&]
												  {
													  return Options_.Accept(V);
												  })
											: TListDataAcceptResult{};
		if (!Self || !Current())
			return;
		if (!Result.Accepted)
		{
			Accepting_ = false;
			Refuse(Result.Error);
			return;
		}
		static_assert(std::is_nothrow_move_constructible_v<TListDataEditValue>);
		Accepted_.emplace(std::move(V));
		FinishModal(TModalResult::Accepted);
	}
	catch (const std::exception&)
	{
		if (auto Error = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Error);
		OperationError_ = std::current_exception();
		Refuse(ListEditorError(OperationError_));
	}
}

LRESULT CALLBACK TListDataDialog::Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P) noexcept
{
	auto& E = *reinterpret_cast<TListDataDialog*>(P);
	const TComponentRef<TListDataDialog> Self(E);
	TDispatchScope Scope(E.GetContext());
	try
	{
		if (M == ListEditorOpened)
		{
			if (auto Actor = std::exchange(E.OpenedHook_, {}))
				Actor(E);
			return 0;
		}
		if (M == WM_CLOSE)
		{
			if (!Detail::TFormAccess::PrepareInput(E, W, M, A, B) || !Detail::TFormAccess::Input(E))
				return 0;
			E.FinishModal(TModalResult::Cancelled);
			return 0;
		}
		if (M == WM_NCDESTROY)
			::Dcl::Detail::RemoveModalPublicationSubclass<Message>(W, Id);
		return DefSubclassProc(W, M, A, B);
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		if (Self && E.GetDialogActive())
			E.FinishModal(TModalResult::Aborted);
		if (Self && E.ActorError_)
			E.ActorError_(Error);
		else
			Detail::TCollectionAccess::Report(E, Error);
		return 0;
	}
}

TListDataDialogResult TListDataDialog::Execute(TForm& Owner, int Show)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Attempted_)
		throw std::logic_error("List dialog is single-use.");
	if (!Owner.IsApplicationReady() || !Owner.GetHandle() || &Owner.GetContext() != &GetContext())
		throw std::logic_error("List dialog requires a realized Runtime owner.");
	Owner_ = TComponentRef<TForm>(Owner);
	Attempted_ = true;
	if (!Current())
		return { TModalResult::Aborted, {} };
	ShowCommand_ = Show;
	SetWindowOwner(Owner_);
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	if (Tools_)
	{
		using G = Detail::TCommandGlyph;
		if (!CommandImages_)
		{
			const auto Add = Kind_ == TListDataEditorKind::Groups ? G::AddGroup : G::AddItem;
			if (Kind_ == TListDataEditorKind::Items)
				CommandImages_ = &Detail::CreateCommandImages(
					*this, "ListCommandImages", std::array{ Add, G::Delete, G::MoveUp, G::MoveDown, G::Images, G::Images, G::Retry });
			else
				CommandImages_ =
					&Detail::CreateCommandImages(*this, "ListCommandImages", std::array{ Add, G::Delete, G::MoveUp, G::MoveDown, G::Retry });
		}
		Tools_->SetImages(TComponentRef<TImageList>(*CommandImages_));
		for (unsigned I = 0; I < 2; ++I)
			if (PreviewImages_[I] && (I == 0 || PreviewImages_[I] != PreviewImages_[0]))
				PreviewImages_[I]->SetImages(Sources_[I].Data);
	}
	Visible = false;
	Realize();
	if (auto Hook = std::exchange(InitialHook_, {}))
		Hook(*this);
	ProjectCore();
	if (Tools_)
		Detail::SizeEditorForCommands(*this, *Tools_);
	RECT Client{}, Outer{};
	if (!GetClientRect(GetHandle(), &Client) || !GetWindowRect(GetHandle(), &Outer))
		throw std::system_error(GetLastError(), std::system_category(), "List editor minimum measurement");
	const auto Dpi = *GetWindowDpi();
	const int RequiredClient = (Tools_ ? PixelsToLogical(TPixelSize{ 0, Tools_->GetNativeBounds()->Height }, Dpi).Height : 0) + 12 +
		static_cast<int>(Fields_.size()) * 66 + 70;
	const int Frame = static_cast<int>((static_cast<std::int64_t>(Outer.bottom - Outer.top - Client.bottom) * 96 + Dpi.Value - 1) / Dpi.Value);
	SetMinHeight(RequiredClient + Frame);
	auto Geometry = std::get<TFormGeometry>(GetGeometry());
	if (Geometry.ClientSize.Height < RequiredClient)
	{
		Geometry.ClientSize.Height = RequiredClient;
		SetGeometry(Geometry);
	}
	Detail::PlaceEditorInOwnerWorkArea(*this);
	if (!::Dcl::Detail::SetModalPublicationSubclass<Message>(GetHandle(), ListEditorObserver, reinterpret_cast<DWORD_PTR>(this)))
		throw std::system_error(GetLastError(), std::system_category(), "List editor association");
	if (!OpenedHook_ && ListDialogActor)
		OpenedHook_ = std::exchange(ListDialogActor, nullptr);
	if (OpenedHook_ && !PostMessageW(GetHandle(), ListEditorOpened, 0, 0))
		throw std::system_error(GetLastError(), std::system_category(), "List editor actor delivery");
	Executing_ = true;

	struct TEnd
	{
		bool& Flag;

		~TEnd()
		{
			Flag = false;
		}
	} End{ Executing_ };

	const auto R = ShowModal(Owner, Show);
	return { R,
		R == TModalResult::Accepted && Accepted_ ? std::optional<TListDataEditValue>{ std::move(*Accepted_) } : std::optional<TListDataEditValue>{} };
}
