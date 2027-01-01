namespace
{
	TForm& PropertyDialogOwner(TWinControl& Control)
	{
		auto* OwnerForm = Detail::TFormAccess::Physical(Control);
		if (!OwnerForm || !OwnerForm->IsApplicationReady() || !OwnerForm->HandleAllocated())
			throw std::logic_error("Dialog requires a realized Runtime form ancestor.");
		return *OwnerForm;
	}

	std::optional<std::wstring> BrowsePath(TForm& OwnerForm, bool Folders, std::wstring_view Title, std::wstring_view Value)
	{
		auto Dialog = MakeComponent<TFileOpenDialog>(TConstructionContext(OwnerForm.GetContext()));
		Dialog->SetTitle(Title);
		Dialog->SetPickFolders(Folders);
		const std::filesystem::path Path(Value);
		std::error_code Error;
		if (Dialog->GetPickFolders() && Path.is_absolute() && std::filesystem::is_directory(Path, Error))
			Dialog->SetInitialFolder(Path);
		else
			Dialog->SetFileName(Value);
		if (auto Selected = Dialog->Execute(OwnerForm))
			return Selected->wstring();
		return {};
	}
}

std::optional<std::wstring> TPropertyGrid::EditPath(TPropertyGridPath Kind, std::wstring_view Title, std::wstring_view Value)
{
	return BrowsePath(PropertyDialogOwner(*this), Kind == TPropertyGridPath::Folder, Title, Value);
}

std::optional<std::wstring> TPathEdit::PickPath()
{
	return BrowsePath(PropertyDialogOwner(*this), Kind_ == TPathKind::Folder, DialogTitle_, GetEditText());
}

void TPropertyGrid::OpenDialog()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto& S = *Grid_;
	if (S.DialogLease || !HasPendingEdit())
		return;
	const auto* Row = FindRow(S.Editing);
	if (!Row || !Row->HasDialogButton())
		return;
	const TComponentRef<TPropertyGrid> Self(*this);
	const auto Original = *Row;
	const auto Generation = S.Generation;
	const auto Window = GetHandle();

	if (Original.Path != TPropertyGridPath::None)
	{
		const auto Draft = S.Text->GetEditText();
		S.DialogLease = true;
		std::optional<std::wstring> Selection;
		try
		{
			Selection = Detail::ApplicationCallback(
				[&]
				{
					return EditPath(Original.Path, Original.Name, Draft);
				});
		}
		catch (...)
		{
			if (Self)
				S.DialogLease = false;
			throw;
		}
		if (!Self)
			return;
		S.DialogLease = false;
		const auto Current = [&]
		{
			return Self && S.Generation == Generation && S.Editing == Original.Key && GetHandle() == Window;
		};
		if (!Current())
			return;
		Detail::TFormAccess::Focus(*this, S.Text->GetHandle());
		if (Selection && Current())
		{
			S.Text->SetText(*Selection);
			if (Current())
			{
				S.Changed = true;
				AcceptEdit(TPropertyAcceptCause::Explicit);
			}
		}
		return;
	}

	struct TAttempt
	{
		bool Accepted = false, Noop = false, Stale = false, ErrorNotified = false;
		std::uint64_t Serial = 0;
		std::optional<TPropertyDialogValue> Value;
	};

	auto Attempt = std::make_shared<TAttempt>();
	Attempt->Serial = S.BindingSerial;
	const auto Bound = S.EditLease;
	TPropertyDialogRequest Request;
	Request.Key = Original.Key;
	Request.Generation = Generation;
	Request.Title = Original.Name;
	if (!Original.Mixed)
		Request.DialogValue = Original.DialogValue;
	if (std::holds_alternative<TStatusBarPanelCollection>(Original.DialogValue))
	{
		Request.PanelsOptions.emplace();
		if (!Original.Mixed)
			Request.PanelsOptions->Value = std::get<TStatusBarPanelCollection>(Original.DialogValue);
	}
	if (std::holds_alternative<TFontValue>(Original.DialogValue))
		Request.FontOptions.emplace();
	if (std::holds_alternative<TColorValue>(Original.DialogValue) || std::holds_alternative<TPenValue>(Original.DialogValue) ||
		std::holds_alternative<TBrushValue>(Original.DialogValue))
		Request.ColorOptions.emplace();
	if (const auto* Civil = std::get_if<TCivilPropertyValue>(&Original.DialogValue))
	{
		TCivilEditorLimits Defaults;
		if (std::holds_alternative<TCivilSameAsStart>(*Civil))
			Defaults.Role = TCivilEditorRole::EndDate;
		else if (!std::holds_alternative<TCivilDateTime>(*Civil))
			Defaults.Role = TCivilEditorRole::Date;
		Request.CivilLimits = Original.CivilLimits.value_or(Defaults);
	}
	if (Bound)
	{
		const auto& Context = Bound->Row->GetContext();
		Request.ImageOptions = Context.ImageOptions;
		Request.FontOptions = Context.FontOptions;
		Request.CivilLimits = Context.CivilLimits;
		Request.ColorOptions = Context.ColorOptions;
		if (Context.ListKind)
		{
			Request.ListOptions.emplace();
			auto& Options = *Request.ListOptions;
			Options.Kind = *Context.ListKind;
			Options.Draft = MakeListDataDraft(std::get<TListDataEditValue>(Original.DialogValue));
			const auto& B = *Bound->Binding;
			Options.TargetName = Detail::Wide(B.Nodes[B.Target].Name);
			for (std::size_t I = 0; I < Options.Images.size(); ++I)
				if (!Context.ListImageSourceTokens[I].empty())
				{
					const auto N = std::find_if(B.Nodes.begin(), B.Nodes.end(),
						[&](const auto& Item)
						{
							return Detail::Wide(Item.Id) == Context.ListImageSourceTokens[I];
						});
					if (N == B.Nodes.end() || !N->Ref)
						throw std::logic_error("List editor image source is unavailable.");
					if (!N->Images)
						throw std::logic_error("List editor requires Image List sources.");
					Options.Images[I] = N->Images;
				}
		}
	}
	Request.Current = [Self, Original, Generation, Window, Attempt, Bound]
	{
		auto* Grid = Self.Get();
		if (!Grid || Grid->GetHandle() != Window || Grid->Grid_->Generation != Generation || Grid->Grid_->BindingSerial != Attempt->Serial ||
			Grid->Grid_->Editing != Original.Key)
			return false;
		if (Attempt->Accepted)
			return true;
		if (Bound && !Bound->Current())
		{
			Attempt->Stale = true;
			return false;
		}
		if (!Self || Grid->Grid_->BindingSerial != Attempt->Serial || Grid->Grid_->Generation != Generation)
			return false;
		const auto* Current = Grid->FindRow(Original.Key);
		return Current && Current->Editor == TPropertyEditorKind::Dialog && !Current->ReadOnly && Current->Mixed == Original.Mixed &&
			Current->DialogValue == Original.DialogValue;
	};
	Request.TryAccept = [Self, Current = Request.Current, Attempt, Original, Bound, Generation](
							const TPropertyDialogValue& Value) -> TPropertyAcceptResult
	{
		if (!Current())
			return { false, L"The property dialog target or value changed." };
		if (Value.index() != Original.DialogValue.index())
			return { false, L"The property dialog returned the wrong value kind." };
		if (Attempt->Accepted)
			return { false, L"This dialog already accepted its candidate." };
		auto* Grid = Self.Get();
		auto& State = *Grid->Grid_;
		bool Noop = !Original.Mixed && Value == Original.DialogValue;
		TPropertyDialogValue Prepared(Value);
		static_assert(std::is_nothrow_move_constructible_v<TPropertyDialogValue>);
		TPropertyAcceptResult Result;
		if (!Noop)
		{
			TPropertyGridEdit Edit;
			Edit.Key = Original.Key;
			Edit.Cause = TPropertyAcceptCause::Explicit;
			Edit.DialogValue = Value;
			State.Accepting = true;
			bool Discarded = false;
			try
			{
				if (Bound)
				{
					bool Changed = false;
					Result = Grid->AcceptBoundValue(Edit, Changed, Attempt->Serial, Discarded);
					Noop = !Changed;
				}
				else
					Result = Detail::ApplicationCallback(
						[&]
						{
							return Grid->AcceptValue(Edit);
						});
			}
			catch (...)
			{
				if (Self)
					Self.Get()->Grid_->Accepting = false;
				throw;
			}
			if (!Self)
				return { false, L"The property grid was disposed." };
			Self.Get()->Grid_->Accepting = false;
			if (State.BindingSerial != Attempt->Serial || State.Generation != Generation + (Discarded ? 1 : 0) ||
				(Discarded ? !State.Editing.empty() : State.Editing != Original.Key))
				return { false, L"The property grid binding or editor was superseded." };
		}
		if (Result.Accepted)
		{
			Attempt->Accepted = true;
			Attempt->Noop = Noop;
			Attempt->Value.emplace(std::move(Prepared));
		}
		else
		{
			Self.Get()->Grid_->Error = Result.Error;
			Attempt->ErrorNotified = true;
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					Self.Get()->OnError_.Invoke();
				});
		}
		return Result;
	};
	S.DialogLease = true;

	struct TLease
	{
		TComponentRef<TPropertyGrid> Grid;

		~TLease()
		{
			if (Grid)
				Grid.Get()->Grid_->DialogLease = false;
		}
	} Lease{ Self };

	const auto Result = Detail::ApplicationCallback(
		[&]
		{
			return EditDialog(Request);
		});
	if (!Self)
		return;
	S.DialogLease = false;
	if (Result.Result == TModalResult::Accepted && (!Attempt->Accepted || !Result.DialogValue || *Result.DialogValue != *Attempt->Value))
		throw std::logic_error("Property dialog accepted without its matching typed transaction.");
	const bool Accepted = Result.Result == TModalResult::Accepted && Attempt->Accepted;
	if (S.BindingSerial != Attempt->Serial)
		return;
	if (S.Generation == Generation && S.Editing == Original.Key)
		CloseEditor();
	if (!Self || S.BindingSerial != Attempt->Serial || !S.Editing.empty())
		return;
	if (Accepted)
		S.Error.clear();
	else if (Attempt->Stale && !Attempt->ErrorNotified)
	{
		S.Error = L"Pending property edit discarded because its Target, property, scope or value changed.";
		Attempt->ErrorNotified = true;
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				OnError_.Invoke();
			});
	}
	else if (!Attempt->ErrorNotified)
		S.Error.clear();
	if (!Self || S.BindingSerial != Attempt->Serial)
		return;
	Invalidate();
	if (Accepted && !Attempt->Noop)
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				OnAccepted_.Invoke();
			});
}

TPropertyDialogResult TPropertyGrid::EditDialog(const TPropertyDialogRequest& Request)
{
	const auto& Lease = Grid_->EditLease;
	return EditPropertyDialog(Request, Lease ? Lease->Row->GetProperty() : nullptr);
}

TPropertyDialogResult TPropertyGrid::EditPropertyDialog(const TPropertyDialogRequest& Request, const TPropertyDescriptor* Property)
{
	static_assert(std::is_nothrow_move_constructible_v<TPropertyDialogResult>);
	return Detail::FrameworkCallback(
		[&]() -> TPropertyDialogResult
		{
			if (!Request.Current())
				return { TModalResult::Aborted, {} };
			const auto* Row = FindRow(Request.Key);
			struct TValidateEditor
			{
				const TPropertyDialogRequest& Request;
				void operator()(const TCivilPropertyValue&) const
				{
					if (!Request.CivilLimits)
						throw std::logic_error("Missing date editor limits.");
					Plain();
				}
				void operator()(const TStringList&) const
				{
					Plain();
				}
				void operator()(const TTrendSeries&) const
				{
					Plain();
				}
				void operator()(const TOptionalTrendReferenceLine&) const
				{
					Plain();
				}
				void operator()(const TTrendScale&) const
				{
					Plain();
				}
				void operator()(const TGestureDefinitions&) const
				{
					Plain();
				}
				void operator()(const TDataGridColumns&) const
				{
					Plain();
				}
				void operator()(const THeaderSections&) const
				{
					Plain();
				}
				void operator()(const TValueItemProps&) const
				{
					Plain();
				}
				void operator()(const TGridTracks&) const
				{
					Plain();
				}
				void operator()(const TButtonEntryEdits&) const
				{
					Plain();
				}
				void operator()(const TCoolBandEdits&) const
				{
					Plain();
				}
				void operator()(const TGridCellsEditValue&) const
				{
					Plain();
				}
				void operator()(const TGridChildEdits&) const
				{
					Plain();
				}
				void operator()(const TComboExEditValue&) const
				{
					Plain();
				}
				void operator()(const TCheckedItemsEditValue&) const
				{
					Plain();
				}
				void operator()(const TAccessibleText&) const
				{
					Plain();
				}
				void operator()(const TFontValue&) const
				{
					if (Request.ColorOptions || !Request.FontOptions || Request.ImageOptions || Request.PanelsOptions || Request.ListOptions)
						throw std::logic_error("Font editor requires font options only.");
				}
				void operator()(const TPenValue&) const
				{
					Color();
				}
				void operator()(const TBrushValue&) const
				{
					Color();
				}
				void operator()(const TColorValue&) const
				{
					Color();
				}
				void Color() const
				{
					if (!Request.ColorOptions || Request.FontOptions || Request.ImageOptions || Request.PanelsOptions || Request.ListOptions)
						throw std::logic_error("Color editor requires color options only.");
				}
				void operator()(const TStatusBarPanelCollection&) const
				{
					if (Request.ColorOptions || Request.FontOptions || Request.ImageOptions || Request.ListOptions || !Request.PanelsOptions)
						throw std::logic_error("Panels editor requires panels options only.");
				}
				void operator()(const TFileDialogFilterEditValue&) const
				{
					Plain();
				}
				void operator()(const TImageListEditValue& V) const
				{
					Image(TImageListDialogMode::Edit);
					if (Request.DialogValue &&
						(Request.ImageOptions->Images != V.Images ||
							!Detail::ImageEditProfileMatches(
								V, Request.ImageOptions->SourceSize, Request.ImageOptions->DisplaySize, Request.ImageOptions->Depth)))
						throw std::logic_error("Image editor source/profile does not match its row.");
				}
				void operator()(std::int64_t V) const
				{
					Image(TImageListDialogMode::Choose);
					if (Request.DialogValue && Request.ImageOptions->SelectedIndex != V)
						throw std::logic_error("Image choice does not match its row.");
				}
				void operator()(const TListDataEditValue& V) const
				{
					if (Request.ColorOptions || Request.FontOptions || Request.ImageOptions || Request.PanelsOptions || !Request.ListOptions ||
						!Request.ListOptions->Draft)
						throw std::logic_error("List editor requires matching typed list options.");
					if (Request.DialogValue && Request.ListOptions->Draft->GetValue() != V)
						throw std::logic_error("List editor source does not match its row.");
				}
				void Plain() const
				{
					if (Request.ColorOptions || Request.FontOptions || Request.ImageOptions || Request.PanelsOptions || Request.ListOptions)
						throw std::logic_error("Dialog options do not match the property row value kind.");
				}
				void Image(TImageListDialogMode Mode) const
				{
					if (Request.ColorOptions || Request.FontOptions || !Request.ImageOptions || Request.PanelsOptions || Request.ListOptions ||
						(Request.ImageOptions->Mode != Mode &&
							!(Mode == TImageListDialogMode::Edit && Request.ImageOptions->Mode == TImageListDialogMode::EditShared)))
						throw std::logic_error("Image editor requires matching application image options.");
				}
			};
			std::visit(TValidateEditor{ Request }, Row->DialogValue);
			auto& OwnerForm = PropertyDialogOwner(*this);
			const TComponentRef<TPropertyGrid> Self(*this);
			Grid_->DialogCurrent = Request.Current;
			struct TActive
			{
				TComponentRef<TPropertyGrid> Grid;
				~TActive()
				{
					if (Grid)
					{
						Grid.Get()->Grid_->ActiveDialog = TComponentRef<TStringListDialog>{};
						Grid.Get()->Grid_->DialogCurrent = {};
					}
				}
			} Active{ Self };
			if (std::holds_alternative<TTrendSeries>(Row->DialogValue) || std::holds_alternative<TTrendScale>(Row->DialogValue) ||
				(std::holds_alternative<TGridCellsEditValue>(Row->DialogValue) &&
					std::get<TGridCellsEditValue>(Row->DialogValue).Headers.GetCount()) ||
				std::holds_alternative<TOptionalTrendReferenceLine>(Row->DialogValue) ||
				std::holds_alternative<TGestureDefinitions>(Row->DialogValue) || std::holds_alternative<TDataGridColumns>(Row->DialogValue) ||
				std::holds_alternative<THeaderSections>(Row->DialogValue) || std::holds_alternative<TValueItemProps>(Row->DialogValue))
			{
				auto Dialog = MakeComponent<Detail::TGridRecordsDialog>(TConstructionContext(GetContext()), Request, Row->DialogValue);
				Grid_->ActiveDialog = TComponentRef<Detail::TGridRecordsDialog>(*Dialog);
				return Dialog->Execute(OwnerForm);
			}
			if (const auto* Value = std::get_if<TGridCellsEditValue>(&Row->DialogValue))
			{
				auto Dialog = MakeComponent<Detail::TGridCellsDialog>(TConstructionContext(GetContext()), Request, *Value);
				Grid_->ActiveDialog = TComponentRef<Detail::TGridCellsDialog>(*Dialog);
				return Dialog->Execute(OwnerForm);
			}
			if (std::holds_alternative<TGridTracks>(Row->DialogValue) || std::holds_alternative<TGridChildEdits>(Row->DialogValue))
			{
				auto Dialog = MakeComponent<Detail::TGridCollectionDialog>(TConstructionContext(GetContext()), Request, Row->DialogValue);
				Grid_->ActiveDialog = TComponentRef<Detail::TGridCollectionDialog>(*Dialog);
				return Dialog->Execute(OwnerForm);
			}
			if (const auto* Value = std::get_if<TComboExEditValue>(&Row->DialogValue))
			{
				auto Dialog = MakeComponent<Detail::TComboExItemsDialog>(TConstructionContext(GetContext()), Request, *Value);
				Grid_->ActiveDialog = TComponentRef<Detail::TComboExItemsDialog>(*Dialog);
				return Dialog->Execute(OwnerForm);
			}
			if (const auto* Value = std::get_if<TCheckedItemsEditValue>(&Row->DialogValue))
			{
				auto Dialog = MakeComponent<Detail::TCheckedItemsDialog>(TConstructionContext(GetContext()), Request, *Value);
				Grid_->ActiveDialog = TComponentRef<Detail::TCheckedItemsDialog>(*Dialog);
				return Dialog->Execute(OwnerForm);
			}
			if (std::holds_alternative<TCivilPropertyValue>(Row->DialogValue))
			{
				auto Dialog = MakeComponent<TCivilDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TCivilDialog>(*Dialog);
				TCivilDialogOptions Options;
				Options.Title = Request.Title;
				Options.Current = Request.Current;
				Options.Limits = *Request.CivilLimits;
				if (Request.DialogValue)
					Options.Value = std::get<TCivilPropertyValue>(*Request.DialogValue);
				Options.Accept = [Accept = Request.TryAccept](const TCivilPropertyValue& Value)
				{
					auto R = Accept(Value);
					return TCivilAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto R = Dialog->Execute(OwnerForm, Options, Detail::TCivilDialogAccess::Visibility());
				return { R.Result, R.Value ? std::optional<TPropertyDialogValue>{ *R.Value } : std::nullopt };
			}
			if (std::holds_alternative<TAccessibleText>(Row->DialogValue))
			{
				auto Dialog = MakeComponent<TAccessibleTextDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TAccessibleTextDialog>(*Dialog);
				TAccessibleTextDialogOptions Options;
				Options.Title = Request.Title;
				Options.Current = Request.Current;
				if (Request.DialogValue)
					Options.Value = std::get<TAccessibleText>(*Request.DialogValue);
				Options.Accept = [Accept = Request.TryAccept](const TAccessibleText& Value)
				{
					auto Result = Accept(TPropertyDialogValue(Value));
					return TAccessibleTextAcceptResult{ Result.Accepted, std::move(Result.Error) };
				};
				auto Result = Dialog->Execute(OwnerForm, Options, Detail::TAccessibleTextDialogAccess::Visibility());
				return { Result.Result,
					Result.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*Result.Value)) }
								 : std::optional<TPropertyDialogValue>{} };
			}
			if (std::holds_alternative<TPenValue>(Row->DialogValue) || std::holds_alternative<TBrushValue>(Row->DialogValue))
			{
				auto Dialog = MakeComponent<TPaintStyleDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TPaintStyleDialog>(*Dialog);
				TPaintStyleDialogOptions Options;
				Options.Title = Request.Title;
				Options.Current = Request.Current;
				Options.Color = *Request.ColorOptions;
				Options.Value = Request.DialogValue                       ? *Request.DialogValue
					: std::holds_alternative<TPenValue>(Row->DialogValue) ? TPropertyDialogValue{ TPenValue{} }
																		  : TPropertyDialogValue{ TBrushValue{} };
				Options.Accept = [Accept = Request.TryAccept](const TPropertyDialogValue& Value)
				{
					auto R = Accept(Value);
					return TPaintStyleAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto R = Dialog->Execute(OwnerForm, Options, Detail::TPaintStyleDialogAccess::Visibility());
				return { R.Result, std::move(R.Value) };
			}
			if (Request.ColorOptions)
			{
				auto Dialog = MakeComponent<TColorEditorDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TColorEditorDialog>(*Dialog);
				auto Options = *Request.ColorOptions;
				Options.Title = Request.Title;
				Options.Current = Request.Current;
				Options.Value = Request.DialogValue ? std::optional<TColorValue>(std::get<TColorValue>(*Request.DialogValue)) : std::nullopt;
				Options.Accept = [Accept = Request.TryAccept](const TColorValue& Value)
				{
					auto R = Accept(TPropertyDialogValue(Value));
					return TColorAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto R = Dialog->Execute(OwnerForm, Options, Detail::TColorEditorDialogAccess::Visibility());
				return { R.Result,
					R.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*R.Value)) }
							: std::optional<TPropertyDialogValue>{} };
			}
			if (Request.FontOptions)
			{
				auto Dialog = MakeComponent<TFontEditorDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TFontEditorDialog>(*Dialog);
				static_cast<Detail::TFontSample&>(*Dialog->Preview_).BoldSystem =
					Property && Property->GetPresentation() == Detail::SystemHeadingFontPresentation().get();
				auto Options = *Request.FontOptions;
				Options.Title = Request.Title;
				Options.Current = Request.Current;
				Options.Value = Request.DialogValue ? std::optional<TFontValue>(std::get<TFontValue>(*Request.DialogValue)) : std::nullopt;
				Options.Accept = [Accept = Request.TryAccept](const TFontValue& Value)
				{
					auto R = Accept(TPropertyDialogValue(Value));
					return TFontAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto R = Dialog->Execute(OwnerForm, Options, Detail::TFontEditorDialogAccess::Visibility());
				return { R.Result,
					R.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*R.Value)) }
							: std::optional<TPropertyDialogValue>{} };
			}
			if (Request.ListOptions)
			{
				auto Options = *Request.ListOptions;
				Options.Title = L"List Data Editor - " + Request.Title;
				Options.Current = Request.Current;
				Options.Accept = [Accept = Request.TryAccept](const TListDataEditValue& Value)
				{
					auto R = Accept(TPropertyDialogValue(Value));
					return TListDataAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto Dialog = MakeComponent<TListDataDialog>(TConstructionContext(GetContext()), Options);
				Grid_->ActiveDialog = TComponentRef<TListDataDialog>(*Dialog);
				auto R = Dialog->Execute(OwnerForm, Detail::TListDataDialogAccess::Visibility());
				return { R.Result,
					R.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*R.Value)) }
							: std::optional<TPropertyDialogValue>{} };
			}
			if (std::holds_alternative<TFileDialogFilterEditValue>(Row->DialogValue))
			{
				auto Dialog = MakeComponent<TFileFiltersDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TFileFiltersDialog>(*Dialog);
				TFileFiltersDialogOptions Options;
				Options.Title = L"File Dialog Filters Editor - " + Request.Title;
				if (Request.DialogValue)
					Options.Value = std::get<TFileDialogFilterEditValue>(*Request.DialogValue);
				Options.Current = Request.Current;
				Options.Accept = [Accept = Request.TryAccept](const TFileDialogFilterEditValue& Value)
				{
					auto R = Accept(TPropertyDialogValue(Value));
					return TFileFiltersAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto R = Dialog->Execute(OwnerForm, Options, Detail::TFileFiltersDialogAccess::Visibility());
				return { R.Result,
					R.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*R.Value)) }
							: std::optional<TPropertyDialogValue>{} };
			}
			if (Request.PanelsOptions)
			{
				auto Dialog = MakeComponent<TStatusBarPanelsDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TStatusBarPanelsDialog>(*Dialog);
				auto Options = *Request.PanelsOptions;
				Options.Title = L"Panels Editor - " + Request.Title;
				Options.Current = Request.Current;
				Options.Accept = [Accept = Request.TryAccept](const TStatusBarPanelCollection& Value)
				{
					auto R = Accept(TPropertyDialogValue(Value));
					return TStatusBarPanelsAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto R = Dialog->Execute(OwnerForm, Options, Detail::TStatusBarPanelsDialogAccess::Visibility());
				return { R.Result,
					R.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*R.Value)) }
							: std::optional<TPropertyDialogValue>{} };
			}
			if (Request.ImageOptions)
			{
				auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(GetContext()));
				Grid_->ActiveDialog = TComponentRef<TImageListDialog>(*Dialog);
				auto Options = *Request.ImageOptions;
				Options.Current = Request.Current;
				Options.Accept = [Accept = Request.TryAccept](const TPropertyDialogValue& Value)
				{
					auto R = Accept(Value);
					return TImageListAcceptResult{ R.Accepted, std::move(R.Error) };
				};
				auto R = Dialog->Execute(OwnerForm, Options, Detail::TImageListDialogAccess::Visibility());
				return { R.Result, std::move(R.Value) };
			}
			auto Dialog = MakeComponent<TStringListDialog>(TConstructionContext(GetContext()));
			Grid_->ActiveDialog = TComponentRef<TStringListDialog>(*Dialog);
			TStringListDialogOptions Options;
			Options.Title = L"String List Editor - " + Request.Title;
			if (Request.DialogValue)
				Options.Value = std::get<TStringList>(*Request.DialogValue);
			Options.Current = Request.Current;
			Options.Accept = [Accept = Request.TryAccept](const TStringList& Value)
			{
				auto R = Accept(TPropertyDialogValue(Value));
				return TStringListAcceptResult{ R.Accepted, std::move(R.Error) };
			};
			auto R = Dialog->Execute(OwnerForm, Options, Detail::TStringListDialogAccess::Visibility());
			return { R.Result,
				R.Value ? std::optional<TPropertyDialogValue>{ TPropertyDialogValue(std::move(*R.Value)) } : std::optional<TPropertyDialogValue>{} };
		});
}
