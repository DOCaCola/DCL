namespace
{
	TListDataEditValue ListEditValue(const TFormNode& N)
	{
		const auto& Type = TListView::StaticClass();
		TListDataEditValue V;
		V.Style = static_cast<TListViewStyle>(std::get<std::int64_t>(Value(N, Type, "Style")));
		V.ShowColumnHeaders = std::get<bool>(Value(N, Type, "ShowColumnHeaders"));
		V.Columns = std::get<TListColumnCollection>(Detail::ConvertFormValue(Value(N, Type, "Columns"), *Type.FindProperty("Columns")));
		V.Items = std::get<TListItemCollection>(Detail::ConvertFormValue(Value(N, Type, "Items"), *Type.FindProperty("Items")));
		V.Groups = std::get<TListGroupCollection>(Detail::ConvertFormValue(Value(N, Type, "Groups"), *Type.FindProperty("Groups")));
		V.SelectedKey = std::get<std::string>(Value(N, Type, "SelectedKey"));
		V.FocusedKey = std::get<std::string>(Value(N, Type, "FocusedKey"));
		const auto W = std::get<std::int64_t>(Value(N, Type, "IconSpacingWidth")), H = std::get<std::int64_t>(Value(N, Type, "IconSpacingHeight"));
		if (W < 0)
			V.IconSpacing = {};
		else
			V.IconSpacing = TLogicalSize{ static_cast<int>(W), static_cast<int>(H) };
		return V;
	}

	void ApplyListEditValue(TDocumentEdit& E, std::string_view Target, const TListDataEditValue& V)
	{
		E.SetProperties(Target,
			std::array{ TFormProperty("Style", std::int64_t{ static_cast<int>(V.Style) }), TFormProperty("ShowColumnHeaders", V.ShowColumnHeaders),
				TFormProperty("Columns", Detail::ConvertPropertyValue(TPropertyValue(V.Columns))),
				TFormProperty("Items", Detail::ConvertPropertyValue(TPropertyValue(V.Items))),
				TFormProperty("Groups", Detail::ConvertPropertyValue(TPropertyValue(V.Groups))), TFormProperty("SelectedKey", V.SelectedKey),
				TFormProperty("FocusedKey", V.FocusedKey),
				TFormProperty("IconSpacingWidth", std::int64_t{ V.IconSpacing ? V.IconSpacing->Width : -1 }),
				TFormProperty("IconSpacingHeight", std::int64_t{ V.IconSpacing ? V.IconSpacing->Height : -1 }) });
	}
}

TDocumentListDraft::TDocumentListDraft(TDocumentEdit Edit, std::string Target)
	: Edit_(std::move(Edit))
	, Target_(std::move(Target))
{
	const auto Validated = Edit_.Validate();
	Value_ = ListEditValue(Node(Validated, Target_));
}

TListDataDraftPreparation TDocumentListDraft::DoPrepare(const TListDataEditValue& V) const
{
	return Detail::FrameworkCallback(
		[&]() -> TListDataDraftPreparation
		{
			try
			{
				auto Candidate = Edit_.Fork();
				ApplyListEditValue(Candidate, Target_, V);
				return { std::make_shared<const TDocumentListDraft>(std::move(Candidate), Target_), {} };
			}
			catch (const TFormError& E)
			{
				return { {}, Diagnostic(E) };
			}
			catch (const std::invalid_argument&)
			{
				return { {}, ErrorText(std::current_exception()) };
			}
			catch (const std::out_of_range&)
			{
				return { {}, ErrorText(std::current_exception()) };
			}
		});
}

std::string TDesignerShell::ListTarget() const
{
	if (!Session_ || Session_->GetSelection().size() != 1)
		return {};
	const auto& Id = Session_->GetSelection().front();
	return Node(Session_->GetSnapshot().GetDocument(), Id).Class == "TListView" ? Id : std::string{};
}

TPropertyDialogResult TDesignerShell::OpenListEditor(
	TListDataEditorKind Kind, std::function<bool()> Current, std::function<TPropertyAcceptResult(const TListDataEditValue&)> Accept)
{
	const bool Inspector = static_cast<bool>(Accept);
	if ((!Inspector && !AcceptPendingProperty()) || GetDialogActive() || ActiveListEditor_)
		return { TModalResult::Aborted, {} };
	const auto Target = ListTarget();
	if (Target.empty() || !Canvas_->IsViewActive())
		return { TModalResult::Aborted, {} };
	if (!HasAvailableImageSources(Target))
	{
		Status(L"List collection editors require an actual preview and available image sources.", TStatusKind::Error);
		return { TModalResult::Aborted, {} };
	}
	const TComponentRef<TDesignerShell> Self(*this);
	const auto Snapshot = Session_->GetSnapshot();
	const auto Serial = SessionSerial_;
	const auto Selection = std::vector<std::string>(Session_->GetSelection().begin(), Session_->GetSelection().end());
	const auto View = Preview_.GetReference<TListView>(Target);
	TListDataDialogOptions Options;
	Options.Kind = Kind;
	Options.TargetName = Wide(Node(Snapshot.GetDocument(), Target).Name);
	Options.Draft = std::make_shared<const TDocumentListDraft>(Session_->BeginEdit("Edit list data"), Target);
	Options.Images[0] = View.Get()->GetSmallImages();
	Options.Images[1] = View.Get()->GetLargeImages();
	Options.Current = [Self, Snapshot, Serial, Selection, View, Images = Options.Images, Current = std::move(Current)]
	{
		if (!Self)
			return false;
		auto& S = *Self.Get();
		return S.Session_ && S.SessionSerial_ == Serial && View && &S.Session_->GetSnapshot().GetDocument() == &Snapshot.GetDocument() &&
			std::equal(S.Session_->GetSelection().begin(), S.Session_->GetSelection().end(), Selection.begin(), Selection.end()) &&
			View.Get()->GetSmallImages().Get() == Images[0].Get() && View.Get()->GetLargeImages().Get() == Images[1].Get() && (!Current || Current());
	};
	if (!Accept)
		Accept = [Self, Target](const TListDataEditValue& V) -> TPropertyAcceptResult
		{
			if (!Self)
				return { false, L"The list editor owner was disposed." };
			auto& S = *Self.Get();
			try
			{
				auto Candidate = S.Session_->BeginEdit("Edit list data");
				ApplyListEditValue(Candidate, Target, V);
				Candidate.SetResultSelection(std::array<std::string_view, 1>{ Target });
				(void)Candidate.Validate();
				TWork Work(S);
				S.Session_->Commit(std::move(Candidate));
				return {};
			}
			catch (const TFormError& Error)
			{
				S.OperationError_ = std::current_exception();
				return { false, Diagnostic(Error) };
			}
			catch (const std::exception&)
			{
				S.OperationError_ = std::current_exception();
				return { false, ErrorText(S.OperationError_) };
			}
		};
	Options.Accept = [Accept = std::move(Accept)](const TListDataEditValue& V)
	{
		return Detail::FrameworkCallback(
			[&]
			{
				auto R = Accept(V);
				return TListDataAcceptResult{ R.Accepted, std::move(R.Error) };
			});
	};
	auto Editor = MakeComponent<TListDataDialog>(TConstructionContext(GetContext()), Options);
	Detail::TListDataDialogAccess::Hooks(
		*Editor,
		[Self](TForm& F)
		{
			if (Self)
				if (auto Hook = std::exchange(Self.Get()->InitialEditorProjectionHook_, nullptr))
					Hook(F);
		},
		[Self](TListDataDialog& E)
		{
			if (Self)
				if (auto Actor = std::exchange(Self.Get()->ListEditorOpened_, nullptr))
					Actor(E);
		},
		[Self](TForm& F)
		{
			if (Self)
				if (auto Actor = std::exchange(Self.Get()->ListRefusalOpened_, nullptr))
					Actor(F);
		},
		[Self](std::exception_ptr Error)
		{
			if (Self)
			{
				auto& S = *Self.Get();
				S.ModelError_ = Error;
				if (S.GetHandle())
					PostMessageW(S.GetHandle(), ModelErrorMessage, 0, 0);
			}
		});
	ActiveListEditor_ = TComponentRef<TListDataDialog>(*Editor);

	struct TEnd
	{
		TComponentRef<TDesignerShell> Self;

		~TEnd()
		{
			if (Self)
				Self.Get()->ActiveListEditor_ = {};
		}
	} End{ Self };

	TModalCommandScope Modal(*this);
	auto R = Editor->Execute(*this, ListEditorShow_);
	return { R.Result,
		R.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*R.Value)) } : std::optional<TPropertyDialogValue>{} };
}

void TDesignerShell::ApplyImageCandidates(TDocumentEdit& Edit, std::span<const TImageEditCandidate> Candidates) const
{
	std::vector<TImageDocumentEdit> Values;
	Values.reserve(Candidates.size());
	for (const auto& C : Candidates)
		Values.push_back({ C.Id, &C.Value });
	ApplyImageEditCandidates(Edit, Session_->GetSnapshot().GetDocument(), ComponentCatalog_, Values);
}
