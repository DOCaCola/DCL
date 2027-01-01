namespace Detail
{
	TImageAsset TImageListDialogAccess::ReadFile(const std::filesystem::path& Path, TBitmapAlphaMode Alpha)
	{
		const auto Input = ParseImageFile(ReadImageFile(Path));
		return DecodeImageFile(Input, RecommendedImageFrames(Input), Alpha);
	}

	void TImageListDialogAccess::IconFramesOpened(void (*Actor)(TForm&))
	{
		IconFramesActor = Actor;
	}

	TComboBox& TImageListDialogAccess::ImportAlpha(TImageListDialog& D)
	{
		return *D.State_->ImportAlpha;
	}

	TImageListDialogState::TImageListDialogState(TImageListDialog& F)
		: Dialog(F)
	{
		F.SetGeometry(TFormGeometry{ { 0, 0 }, { 960, 700 } });
		F.SetMinWidth(900);
		F.SetMinHeight(660);
		Actions = &F.Create<TActionList>();
		Actions->Name = "ImageCommands";
		const auto Panel = [&](const char* Name, TWinControl& Parent, TAlign Align, int Extent, int Order = 0) -> TPanel&
		{
			auto& P = F.Create<TPanel>();
			P.Name = Name;
			P.Parent = &Parent;
			P.SetGeometry(TChildGeometry{ { 0, 0 }, Extent, Extent });
			P.Align = Align;
			P.LayoutOrder = Order;
			return P;
		};
		F.SetPadding({ 12, 8, 12, 80 });
		Content = &Panel("ImageContent", F, TAlign::Client, 0);
		const auto Bar = [&](const char* Name, TWinControl& Parent, int Order) -> TToolBar&
		{
			auto& B = F.Create<TCommandEditorToolBar>();
			B.Name = Name;
			B.Parent = &Parent;
			B.SetAlign(TAlign::Top);
			B.LayoutOrder = Order;
			B.SetShowCaptions(true);
			return B;
		};
		Toolbar = &Bar("ImageTools", *Content, 0);
		HistoryToolbar = &Bar("ImageHistory", *Content, 1);
		ImportPane = &Panel("ImageImportOptions", *Content, TAlign::Top, 32, 3);
		ImportPane->SetMargins({ 0, 6, 0, 0 });
		ImportPane->SetAlignWithMargins(true);
		auto& AlphaLabel = F.Create<TLabel>();
		AlphaLabel.Name = "ImageImportAlphaLabel";
		AlphaLabel.Parent = ImportPane;
		AlphaLabel.Caption = L"Bitmap import alpha";
		AlphaLabel.SetGeometry(TChildGeometry{ { 0, 4 }, 170, 24 });
		ImportAlpha = &F.Create<TComboBox>();
		ImportAlpha->Name = "ImageImportAlpha";
		ImportAlpha->Parent = ImportPane;
		ImportAlpha->SetGeometry(TChildGeometry{ { 176, 0 }, 230, std::nullopt });
		ImportAlpha->SetItems(std::array<std::wstring_view, 3>{ L"Opaque", L"Straight", L"Premultiplied" }, 0);
		Help = &F.Create<TLabel>();
		Help->Name = "ImageHelp";
		Help->Parent = Content;
		Help->SetGeometry(TChildGeometry{ { 0, 0 }, 0, 42 });
		Help->Align = TAlign::Top;
		Help->LayoutOrder = 4;
		Help->SetAlignWithMargins(true);
		auto& Work = Panel("ImageWork", *Content, TAlign::Client, 0, 6);
		AssetPane = &Panel("ImageAssets", Work, TAlign::Left, 230);
		AssetPane->SetMargins({ 0, 0, 8, 0 });
		AssetPane->SetAlignWithMargins(true);
		DetailsPane = &Panel("ImageDetails", Work, TAlign::Client, 0, 2);
		Grid = &F.Create<TListView>(TListViewStyle::Icon);
		Grid->Name = "ImageGrid";
		Grid->Parent = AssetPane;
		Grid->ControlId = 0x701;
		Grid->Align = TAlign::Client;
		VariantToolbar = &Bar("ImageVariantTools", *DetailsPane, 0);
		Variants = &F.Create<TListView>(TListViewStyle::Report);
		Variants->Name = "ImageVariants";
		Variants->Parent = DetailsPane;
		Variants->SetGeometry(TChildGeometry{ { 0, 0 }, 0, 120 });
		Variants->Align = TAlign::Top;
		Variants->LayoutOrder = 1;
		ProfilePane = &Panel("ImageProfile", *DetailsPane, TAlign::Top, 118, 2);
		ProfilePane->SetMinHeight(118);
		ProfileToolbar = &Bar("ImageProfileTools", *ProfilePane, 0);
		constexpr std::array<std::wstring_view, 5> Labels{ L"Source width", L"Source height", L"Display width", L"Display height", L"Color depth" };
		for (std::size_t I = 0; I < 5; ++I)
		{
			ProfileLabels[I] = &F.Create<TLabel>();
			ProfileLabels[I]->Parent = ProfilePane;
			ProfileLabels[I]->Caption = Labels[I];
		}
		for (std::size_t I = 0; I < 4; ++I)
		{
			ProfileFields[I] = &F.Create<TTextEdit>();
			ProfileFields[I]->Parent = ProfilePane;
			ProfileFields[I]->SetMaxLength(0);
		}
		Depth = &F.Create<TComboBox>();
		Depth->SetStyle(TComboBoxStyle::DropDownList);
		Depth->Parent = ProfilePane;
		PreviewPane = &Panel("ImagePreviews", *DetailsPane, TAlign::Client, 0, 3);
		// Let the scrollable variants list shrink before it displaces the labels and image previews.
		PreviewPane->SetMinHeight(74 + 32);
		for (std::size_t I = 0; I < 4; ++I)
		{
			PreviewLabels[I] = &F.Create<TLabel>();
			PreviewLabels[I]->Name = "ImagePreviewLabel" + std::to_string(I);
			PreviewLabels[I]->Parent = PreviewPane;
			PreviewControls[I] = &F.Create<TImageVariantPreview>(I);
			PreviewControls[I]->Name = "ImagePreview" + std::to_string(TImageDialogPreviewState::Dpis[I]);
			PreviewControls[I]->Parent = PreviewPane;
		}
		Status = &F.Create<TLabel>();
		Status->Name = "ImageStatus";
		Status->Parent = &F;
		Ok = &F.Create<TButton>();
		Ok->Name = "ImagesOK";
		Ok->Caption = L"OK";
		Ok->Parent = &F;
		Ok->ControlId = IDOK;
		Cancel = &F.Create<TButton>();
		Cancel->Name = "ImagesCancel";
		Cancel->Caption = L"Cancel";
		Cancel->Parent = &F;
		Cancel->ControlId = IDCANCEL;
		None = &F.Create<TButton>();
		None->Name = "ImageNone";
		None->Caption = L"(none)";
		None->Parent = &F;
		None->ControlId = 3;
		ConfirmIndexes = &F.Create<TCheckBox>();
		ConfirmIndexes->Name = "ConfirmSharedIndexes";
		ConfirmIndexes->Caption = L"I will check the image numbers in other forms and modules.";
		ConfirmIndexes->Visible = false;
		ConfirmIndexes->Parent = &F;
		ConfirmIndexes->GetOnChange().BindRuntime(F,
			[this](TComponent&)
			{
				Ok->Enabled = ConfirmIndexes->GetChecked();
			});
		Grid->GetOnSelectionChange().BindRuntime(F,
			[this](TComponent&)
			{
				SelectAsset();
			});
		Variants->GetOnSelectionChange().BindRuntime(F,
			[this](TComponent&)
			{
				SelectVariant();
			});
		Grid->GetOnActivate().BindRuntime(F,
			[this](TComponent&)
			{
				if (Options.Mode == TImageListDialogMode::Choose)
					Accept();
			});
		None->GetOnClick().BindRuntime(F,
			[this](TComponent&)
			{
				auto Next = std::make_shared<TSnapshot>(*Draft);
				Next->Selected.reset();
				Next->Variant.reset();
				Publish(std::move(Next), TPublication::Selection);
			});
		Ok->GetOnClick().BindRuntime(F,
			[this](TComponent&)
			{
				Accept();
			});
		Cancel->GetOnClick().BindRuntime(F,
			[this](TComponent&)
			{
				Form().FinishModal(TModalResult::Cancelled);
			});
	}

	void TImageListDialogState::Configure()
	{
		if (Configured)
			return;
		auto& F = Form();
		using G = TCommandGlyph;
		CommandImages = &CreateCommandImages(F, "ImageCommandImages", std::array{ G::Import, G::Replace, G::Delete, G::MoveUp, G::MoveDown });
		HistoryImages = &CreateCommandImages(F, "ImageHistoryImages", std::array{ G::Undo, G::Redo });
		ProfileImages = &CreateCommandImages(F, "ImageProfileImages", std::array{ G::Check });
		Toolbar->SetImages(TComponentRef<TImageList>(*CommandImages));
		VariantToolbar->SetImages(TComponentRef<TImageList>(*CommandImages));
		HistoryToolbar->SetImages(TComponentRef<TImageList>(*HistoryImages));
		ProfileToolbar->SetImages(TComponentRef<TImageList>(*ProfileImages));
		F.SetActionList(TComponentRef<TActionList>(*Actions));
		const auto Add = [&](TToolBar& Bar, std::string_view Name, std::wstring_view Caption, int Glyph, auto Handler) -> TAction&
		{
			auto& A = Actions->Add();
			A.SetName(Name);
			A.Caption = Caption;
			A.Hint = Caption;
			A.ImageIndex = Glyph;
			A.GetOnExecute().BindRuntime(F,
				[Handler](TComponent&)
				{
					Handler();
				});
			Bar.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(A));
			return A;
		};
		constexpr std::array<std::wstring_view, 5> Captions{ L"Add from File", L"Replace", L"Remove", L"Move Up", L"Move Down" };
		constexpr std::array<std::string_view, 5> Names{ "AddImage", "ReplaceImage", "RemoveImage", "MoveImageUp", "MoveImageDown" };
		for (unsigned I = 0; I < 5; ++I)
		{
			if (I == 2 || I == 3)
				Toolbar->AddItem(TToolBarButtonStyle::Separator);
			AssetCommands[I] = &Add(*Toolbar, Names[I], Captions[I], I,
				[this, I]
				{
					switch (I)
					{
						case 0:
							ChooseFile(false);
							break;
						case 1:
							ChooseFile(true);
							break;
						case 2:
							Remove();
							break;
						case 3:
							Move(-1);
							break;
						case 4:
							Move(1);
							break;
					}
				});
		}
		VariantCommands[0] = &Add(*VariantToolbar, "AddVariant", L"Add Size", 0,
			[this]
			{
				ChooseFile(false, true);
			});
		VariantCommands[1] = &Add(*VariantToolbar, "ReplaceVariant", L"Replace Size", 1,
			[this]
			{
				ChooseFile(true, true);
			});
		VariantCommands[2] = &Add(*VariantToolbar, "RemoveVariant", L"Remove Size", 2,
			[this]
			{
				RemoveVariant();
			});
		HistoryCommands[0] = &Add(*HistoryToolbar, "UndoImages", L"Undo", 0,
			[this]
			{
				HistoryStep(false);
			});
		HistoryCommands[0]->SetShortcut(TShortcut{ 'Z', true });
		HistoryCommands[1] = &Add(*HistoryToolbar, "RedoImages", L"Redo", 1,
			[this]
			{
				HistoryStep(true);
			});
		HistoryCommands[1]->SetShortcut(TShortcut{ 'Y', true });
		ProfileCommand = &Add(*ProfileToolbar, "ApplyImageProfile", L"Apply Settings", 0,
			[this]
			{
				ApplyProfile();
			});
		Variants->SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Source pixels", 148 }, TListViewColumn{ L"Kind", 110 },
			TListViewColumn{ L"Source bytes", 106 }, TListViewColumn{ L"Pixels using background", -1 } }));
		Depth->SetItems(std::array<std::wstring_view, 3>{ L"16-bit", L"24-bit", L"32-bit" }, 2);
		Configured = true;
	}

	void TImageListDialogState::UpdateProfileFields()
	{
		const std::array Values{ Draft->Source.Width, Draft->Source.Height, Draft->Display.Width, Draft->Display.Height };
		for (std::size_t I = 0; I < 4; ++I)
		{
			ProfileFields[I]->SetText(std::to_wstring(Values[I]));
			if (!Dialog)
				return;
		}
		Depth->SetSelectedIndex(Draft->Depth == TImageColorDepth::Color16 ? 0 : Draft->Depth == TImageColorDepth::Color24 ? 1 : 2);
	}

	void TImageListDialogState::UpdateActions()
	{
		const auto Index = Selected(*Draft);
		const bool Edit = Options.Mode != TImageListDialogMode::Choose;
		const std::array<bool, 5> Enabled{ Edit && (!Options.CanonicalPicture || Draft->Assets.empty()), Edit && Index.has_value(),
			Edit && Index.has_value(), Edit && Index && *Index > 0, Edit && Index && *Index + 1 < Draft->Assets.size() };
		for (std::size_t I = 0; I < 5; ++I)
		{
			AssetCommands[I]->Enabled = Enabled[I];
			if (!Dialog)
				return;
		}
		for (std::size_t I = 0; I < 3; ++I)
		{
			VariantCommands[I]->Enabled = Edit && Index && (I == 0 || Draft->Variant.has_value());
			if (!Dialog)
				return;
		}
		HistoryCommands[0]->Enabled = Edit && HistoryPosition > 0;
		if (!Dialog)
			return;
		HistoryCommands[1]->Enabled = Edit && HistoryPosition + 1 < History.size();
		if (!Dialog)
			return;
		ProfileCommand->Enabled = Edit && Options.ProfileEditable;
		if (!Dialog)
			return;
		for (auto* Field : ProfileFields)
		{
			Field->Enabled = Edit && Options.ProfileEditable;
			if (!Dialog)
				return;
		}
		Depth->Enabled = Edit && Options.ProfileEditable;
		if (!Dialog)
			return;
		std::size_t Bytes = 0;
		for (const auto& A : Draft->Assets)
			for (std::size_t J = 0; J < A->Image.GetVariantCount(); ++J)
				Bytes += A->Image.GetVariant(J).GetSourceBytes();
		std::size_t Affected = 0;
		const auto Map = Candidate(*Draft);
		for (const auto Old : Options.ReferencedIndices)
			if (Old >= 0)
			{
				const auto Next = Map.OriginalToFinal.at(static_cast<std::size_t>(Old));
				if (!Next || *Next != static_cast<std::size_t>(Old))
					++Affected;
			}
		const bool Confirm = ChangesSharedIndexes(Map);
		if (!Confirm)
			ConfirmIndexes->Checked = false;
		ConfirmIndexes->Visible = Confirm;
		if (!Dialog)
			return;
		Ok->Enabled = !Confirm || ConfirmIndexes->GetChecked();
		if (!Dialog)
			return;
		Status->Caption = std::to_wstring(Draft->Assets.size()) + L" images, " + ImageDimensions(Draft->Source) + L" source px, " +
			std::to_wstring(Bytes) + L" bytes" + (Index ? L", selected " + std::to_wstring(*Index) : L", none selected") +
			(Edit ? L". Image references to update in this document: " + std::to_wstring(Affected) : L"");
		if (!Dialog)
			return;
		if (!Edit)
			Help->Caption = L"Choose an image or (none). To change the images, open the image list.";
		else if (Options.Mode == TImageListDialogMode::EditShared)
			Help->Caption = Confirm
				? L"Moving or removing images can make other forms show the wrong picture or no picture.\nOnly this module will be updated. Undo the change or confirm below."
				: L"Each image needs a copy at the source size. Other sizes must keep the same proportions.\nThis list is shared. Other forms keep their image numbers when you move or remove images.";
		else
			Help->Caption = Options.CanonicalPicture
				? L"Add a PNG, ICO or BMP file. The previews show how the picture looks at different display scales."
				: L"Each image needs a copy at the source size. Other sizes must keep the same proportions.\nThe previews show different display scales without changing the display size.";
		if (Dialog)
			Actions->Update();
	}

	void TImageListDialogState::Resize(TPixelSize Client)
	{
		if (!Current())
			return;
		const auto Basis = TLayoutAccess::Basis(Form());
		const auto CurrentView = [&]
		{
			return Dialog && TLayoutAccess::Current(Basis) && Current();
		};
		const auto Size = PixelsToLogical(Client, *Form().GetWindowDpi());
		const int W = Size.Width, H = Size.Height;
		for (auto* Bar : { Toolbar, HistoryToolbar, VariantToolbar, ProfileToolbar })
		{
			Bar->AutoSize();
			if (!CurrentView())
				return;
		}
		Status->SetGeometry(TChildGeometry{ { 12, std::max(0, H - 74) }, std::max(0, W - 24), 28 });
		if (!CurrentView())
			return;
		None->SetGeometry(TChildGeometry{ { 12, std::max(0, H - 40) }, 90, 28 });
		if (!CurrentView())
			return;
		ConfirmIndexes->SetGeometry(TChildGeometry{ { 12, std::max(0, H - 40) }, std::max(0, W - 228), 28 });
		if (!CurrentView())
			return;
		Ok->SetGeometry(TChildGeometry{ { std::max(12, W - 204), std::max(0, H - 40) }, 90, 28 });
		if (!CurrentView())
			return;
		Cancel->SetGeometry(TChildGeometry{ { std::max(12, W - 102), std::max(0, H - 40) }, 90, 28 });
		if (!CurrentView())
			return;
		const int Details = std::max(0, W - 262), Column = Details / 5;
		const int Top = ProfileToolbar->GetNativeBounds()
			? PixelsToLogical(TPixelSize{ 0, ProfileToolbar->GetNativeBounds()->Height }, *Form().GetWindowDpi()).Height + 4
			: 30;
		for (std::size_t I = 0; I < 5; ++I)
		{
			const int X = static_cast<int>(I) * Column;
			ProfileLabels[I]->SetGeometry(TChildGeometry{ { X, Top }, std::max(0, Column - 6), 32 });
			if (!CurrentView())
				return;
			const TChildGeometry FieldGeometry{ { X, Top + 32 }, std::max(0, Column - 6), I < 4 ? std::optional{ 24 } : std::nullopt };
			if (I < 4)
				ProfileFields[I]->SetGeometry(FieldGeometry);
			else
				Depth->SetGeometry(FieldGeometry);
			if (!CurrentView())
				return;
		}
		const auto PreviewSize = PreviewPane->GetNativeBounds();
		const int Available =
			PreviewSize ? PixelsToLogical(TPixelSize{ PreviewSize->Width, PreviewSize->Height }, *Form().GetWindowDpi()).Height : 120;
		for (std::size_t I = 0; I < 4; ++I)
		{
			const int X = static_cast<int>(I) * Details / 4, Right = static_cast<int>(I + 1) * Details / 4;
			PreviewLabels[I]->SetGeometry(TChildGeometry{ { X, 4 }, std::max(0, Right - X - 6), 64 });
			if (!CurrentView())
				return;
			PreviewControls[I]->SetGeometry(TChildGeometry{ { X, 70 }, std::max(0, Right - X - 6), std::max(1, Available - 74) });
			if (!CurrentView())
				return;
		}
	}

	void TImageListDialogState::CloseNativePreviews() noexcept
	{
		if (Dialog)
			for (auto* Control : PreviewControls)
				Control->ClearProjection();
		Preview.reset();
		GridView.reset();
	}

	TImageListDialogResult TImageListDialogState::Execute(TForm& Owner, const TImageListDialogOptions& Input, int ShowCommand)
	{
		if (Executing)
			throw std::logic_error("Image dialog is already active.");
		Error = {};
		Options = Input;
		Accepted.reset();
		Aborted = false;
		ViewPending = false;
		if (Options.CanonicalPicture && Options.Images.GetCount() > 1)
			throw std::invalid_argument("A picture holds a single image.");
		(void)ImageDepth(ImageDepthValue(Options.Depth));
		if (Options.Mode != TImageListDialogMode::Edit && Options.Mode != TImageListDialogMode::Choose &&
			Options.Mode != TImageListDialogMode::EditShared)
			throw std::invalid_argument("Unknown image dialog mode.");
		if (Options.SelectedIndex < -1 ||
			(Options.SelectedIndex >= 0 && static_cast<std::size_t>(Options.SelectedIndex) >= Options.Images.GetCount()))
			throw std::out_of_range("Choose Image index is outside the source.");
		auto& F = Form();
		F.SetWindowOwner(TComponentRef<TForm>(Owner));
		F.SetBorderStyle(TFormBorderStyle::Dialog);
		F.SetPlacement(TFormPlacement::CenterOwner);
		F.SetCaption(Options.Title);
		F.SetDefaultButton(TComponentRef<TButton>(*Ok));
		F.SetCancelButton(TComponentRef<TButton>(*Cancel));
		Configure();
		const bool Edit = Options.Mode != TImageListDialogMode::Choose;
		Help->SetMargins({ 0, Edit ? 0 : 6, 0, 4 });
		ProfilePane->Visible = !Options.CanonicalPicture;
		Toolbar->Visible = Edit;
		HistoryToolbar->Visible = Edit;
		VariantToolbar->Visible = Edit;
		ImportPane->Visible = Edit;
		None->Visible = !Edit;
		ConfirmIndexes->Checked = false;
		Projecting = true;
		try
		{
			Grid->SetLargeImages({});
			Grid->SetItems({});
			Variants->SetItems({});
		}
		catch (...)
		{
			Projecting = false;
			throw;
		}
		Projecting = false;
		CloseNativePreviews();
		GridSource.reset();
		auto Next = std::make_shared<TSnapshot>();
		Next->Source = Options.SourceSize;
		Next->Display = Options.DisplaySize;
		Next->Depth = Options.Depth;
		for (std::size_t I = 0; I < Options.Images.GetCount(); ++I)
		{
			if (NextToken == UINT64_MAX)
				throw std::overflow_error("Image slot identity exhausted.");
			const auto Token = NextToken++;
			Next->Assets.push_back(std::make_shared<const TAsset>(TAsset{ Options.Images.GetAsset(I), I, Token }));
			if (Options.CanonicalPicture || Options.SelectedIndex == static_cast<std::int64_t>(I))
			{
				Next->Selected = Token;
				Next->Variant = Next->Source;
			}
		}

		struct TNativeScope
		{
			TImageListDialogState& S;

			~TNativeScope()
			{
				S.Executing = false;
				if (S.Dialog)
				{
					try
					{
						S.Form().ReleaseHandle();
					}
					catch (...)
					{
						FatalNativeCleanup();
					}
				}
				S.CloseNativePreviews();
			}
		} NativeScope{ *this };

		F.Visible = false;
		F.Realize();
		if (!Current())
			return { TModalResult::Aborted, {} };
		Publish(std::move(Next), TPublication::Reset);
		if (Aborted || !Current())
			return { TModalResult::Aborted, {} };
		RECT Client{};
		ImageResult(GetClientRect(F.GetHandle(), &Client) != FALSE, "GetClientRect image dialog failed.");
		Resize({ Client.right, Client.bottom });
		if (!Current())
			return { TModalResult::Aborted, {} };
		ImageResult(::Dcl::Detail::SetModalPublicationSubclass<ImageDialogMessage>(
						F.GetHandle(), ImageDialogObserver, reinterpret_cast<DWORD_PTR>(&F)) != FALSE,
			"SetWindowSubclass image dialog observer failed.");
		if (ImageDialogActor && !PostMessageW(F.GetHandle(), ImageDialogOpened, 0, 0))
			ImageResult(false, "PostMessageW image dialog fixture publication failed.");
		Executing = true;
		const auto Result = F.ShowModal(Owner, ShowCommand);
		if (!Dialog)
			return { TModalResult::Aborted, {} };
		return { Result, Result == TModalResult::Accepted ? Accepted : std::optional<TPropertyDialogValue>{} };
	}

	TListView& TImageListDialogAccess::Variants(TImageListDialog& D)
	{
		return *D.State_->Variants;
	}

	TToolBar& TImageListDialogAccess::HistoryToolbar(TImageListDialog& D)
	{
		return *D.State_->HistoryToolbar;
	}

	TToolBar& TImageListDialogAccess::VariantToolbar(TImageListDialog& D)
	{
		return *D.State_->VariantToolbar;
	}

	TToolBar& TImageListDialogAccess::ProfileToolbar(TImageListDialog& D)
	{
		return *D.State_->ProfileToolbar;
	}

	TTextEdit& TImageListDialogAccess::ProfileField(TImageListDialog& D, std::size_t I)
	{
		return *D.State_->ProfileFields.at(I);
	}

	TComboBox& TImageListDialogAccess::Depth(TImageListDialog& D)
	{
		return *D.State_->Depth;
	}

	TWinControl& TImageListDialogAccess::PreviewControl(TImageListDialog& D, std::size_t I)
	{
		return *D.State_->PreviewControls.at(I);
	}

	std::optional<TImageProjectionInfo> TImageListDialogAccess::PreviewInfo(TImageListDialog& D, std::size_t I)
	{
		return D.State_->Preview ? std::optional{ D.State_->Preview->Frames.at(I)->Info } : std::nullopt;
	}

	std::optional<TNativeImageView> TImageListDialogAccess::PreviewView(TImageListDialog& D, std::size_t I)
	{
		return D.State_->Preview ? std::optional{ D.State_->Preview->Frames.at(I)->View } : std::nullopt;
	}

	void TImageListDialogAccess::ImportVariant(TImageListDialog& D, const std::filesystem::path& P, bool Replace)
	{
		const auto S = D.State_;
		S->ImportVariant(P, Replace);
	}

	void TImageListDialogAccess::History(TImageListDialog& D, bool Redo)
	{
		const auto S = D.State_;
		S->HistoryStep(Redo);
	}

	std::array<std::size_t, 2> TImageListDialogAccess::HistoryPosition(const TImageListDialog& D)
	{
		return { D.State_->HistoryPosition, D.State_->History.size() };
	}

	std::exception_ptr TImageListDialogAccess::Error(const TImageListDialog& D)
	{
		return D.State_->Error;
	}

	bool TImageListDialogAccess::Pending(const TImageListDialog& D)
	{
		return D.State_->ViewPending;
	}

	void TImageListDialogAccess::Visibility(int V)
	{
		ImageDialogVisibility = V;
	}

	int TImageListDialogAccess::Visibility()
	{
		return ImageDialogVisibility;
	}

	void TImageListDialogAccess::Opened(void (*Actor)(TImageListDialog&))
	{
		ImageDialogActor = Actor;
	}

	TListView& TImageListDialogAccess::Grid(TImageListDialog& D)
	{
		return *D.State_->Grid;
	}

	TToolBar& TImageListDialogAccess::Toolbar(TImageListDialog& D)
	{
		return *D.State_->Toolbar;
	}

	TLabel& TImageListDialogAccess::Help(TImageListDialog& D)
	{
		return *D.State_->Help;
	}

	TLabel& TImageListDialogAccess::StatusControl(TImageListDialog& D)
	{
		return *D.State_->Status;
	}

	TButton& TImageListDialogAccess::Ok(TImageListDialog& D)
	{
		return *D.State_->Ok;
	}

	TButton& TImageListDialogAccess::Cancel(TImageListDialog& D)
	{
		return *D.State_->Cancel;
	}

	TButton& TImageListDialogAccess::None(TImageListDialog& D)
	{
		return *D.State_->None;
	}

	void TImageListDialogAccess::Import(TImageListDialog& D, const std::filesystem::path& P, bool Replace)
	{
		D.Import(P, Replace);
	}

	void TImageListDialogAccess::Remove(TImageListDialog& D)
	{
		D.Remove();
	}

	void TImageListDialogAccess::Move(TImageListDialog& D, int Offset)
	{
		D.Move(Offset);
	}

	std::wstring_view TImageListDialogAccess::Status(TImageListDialog& D)
	{
		return D.State_->Status->GetCaption();
	}

	TImageListEditValue TImageListDialogAccess::Draft(const TImageListDialog& D)
	{
		return D.Candidate();
	}
}

TImageListDialog::TImageListDialog(TConstructionKey Key)
	: TForm(Key)
{
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Image list dialog requires Runtime mode.");
	State_ = std::make_shared<Detail::TImageListDialogState>(*this);
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& F) noexcept
		{
			auto& D = static_cast<TImageListDialog&>(F);
			if (D.State_->Executing && D.State_->ViewPending)
				D.ProjectViewNoThrow();
		},
		nullptr);
}

void TImageListDialog::Resize(TPixelSize Size)
{
	if (State_)
		Detail::FrameworkCallback(
			[&]
			{
				State_->Resize(Size);
			});
}

bool TImageListDialog::Current()
{
	const auto S = State_;
	return S->Current();
}

void TImageListDialog::Abort()
{
	const auto S = State_;
	S->Abort();
}

void TImageListDialog::ProjectViewNoThrow() noexcept
{
	const auto S = State_;
	S->ProjectViewNoThrow();
}

void TImageListDialog::Import(const std::filesystem::path& P, bool Replace)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto S = State_;
	S->Import(P, Replace);
}

void TImageListDialog::Remove()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto S = State_;
	S->Remove();
}

void TImageListDialog::Move(int Offset)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto S = State_;
	S->Move(Offset);
}

void TImageListDialog::AcceptValue(const TPropertyDialogValue& V)
{
	const auto S = State_;
	S->AcceptValue(V);
}

TImageListEditValue TImageListDialog::Candidate() const
{
	return State_->Candidate(*State_->Draft);
}

TImageListDialogResult TImageListDialog::Execute(TForm& Owner, const TImageListDialogOptions& Options, int ShowCommand)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto S = State_;
	return S->Execute(Owner, Options, ShowCommand);
}
