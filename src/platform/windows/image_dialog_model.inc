namespace Detail
{
	// Keep the full source in the property and draft. A small preview can
	// go through the ordinary list and inspector drawing paths.
	TImageAsset PicturePreview(const TImageAsset& Asset)
	{
		const auto& Largest = Asset.GetVariant(Asset.GetVariantCount() - 1);
		constexpr int Side = 64;
		if (Largest.GetWidth() <= Side && Largest.GetHeight() <= Side)
			return Asset;
		// All copies of the immutable asset share one CPU-side preview, including
		// snapshots from separate inspector refreshes. No native handle is retained.
		const auto& Variants = *Asset.Variants_;
		std::call_once(Variants.PreviewReady,
			[&]
			{
				const auto Fit = PictureDestination({ Largest.GetWidth(), Largest.GetHeight() }, { Side, Side }, false, true, false);
				const TPixelSize Size{ std::max(1, Fit.Width), std::max(1, Fit.Height) };
				const auto Thumbnail = PictureBitmap(SelectImageVariant(Asset, Size), true, Size);
				Variants.Preview = std::make_shared<const TImageAsset>(
					TImageEntry(TBitmapImageView{ Size.Width, Size.Height, TBitmapAlphaMode::Premultiplied, Thumbnail->Pixels, {} }));
			});
		return *Variants.Preview;
	}

	bool TImageListDialogState::Current()
	{
		const auto Self = Dialog;
		const auto Predicate = Options.Current;
		if (!Self)
			return false;
		if (!Predicate || Predicate())
			return static_cast<bool>(Self);
		if (Self)
			Abort();
		return false;
	}

	void TImageListDialogState::Abort()
	{
		Aborted = true;
		if (Dialog && Executing && Form().GetDialogActive())
			TFormAccess::AbortModal(Form());
	}

	bool TImageListDialogState::ImportCurrent(std::uint64_t Epoch)
	{
		const auto Self = Dialog;
		const auto Predicate = Options.Current;
		return Self && Generation == Epoch && (!Predicate || Predicate()) && Dialog && Generation == Epoch;
	}

	bool TImageListDialogState::SameContent(const TSnapshot& A, const TSnapshot& B)
	{
		if (A.Source != B.Source || A.Display != B.Display || A.Depth != B.Depth || A.Assets.size() != B.Assets.size())
			return false;
		for (std::size_t I = 0; I < A.Assets.size(); ++I)
			if (A.Assets[I] != B.Assets[I] &&
				(A.Assets[I]->Token != B.Assets[I]->Token || A.Assets[I]->Original != B.Assets[I]->Original ||
					A.Assets[I]->Image != B.Assets[I]->Image))
				return false;
		return true;
	}

	std::optional<std::size_t> TImageListDialogState::Selected(const TSnapshot& S)
	{
		for (std::size_t I = 0; I < S.Assets.size(); ++I)
			if (S.Selected == S.Assets[I]->Token)
				return I;
		return {};
	}

	std::string TImageListDialogState::VariantKey(TPixelSize S)
	{
		return std::to_string(S.Width) + "x" + std::to_string(S.Height);
	}

	TImageListEditValue TImageListDialogState::Candidate(const TSnapshot& S) const
	{
		const auto Entries = S.Assets |
			std::views::transform(
				[](const auto& A) -> const TImageAsset&
				{
					return A->Image;
				});
		TImageListEditValue Value(S.Source, S.Display, S.Depth, TImageCollection(Entries.begin(), Entries.end()));
		Value.OriginalToFinal.resize(Options.Images.GetCount());
		for (std::size_t I = 0; I < S.Assets.size(); ++I)
			if (S.Assets[I]->Original)
				Value.OriginalToFinal.at(*S.Assets[I]->Original) = I;
		return Value;
	}

	TImageListDialogState::TPreparedView TImageListDialogState::PrepareView(const TSnapshot& S)
	{
		TPreparedView Result;
		const auto Dpi = Form().GetWindowDpi().value();
		const bool Reuse = GridSource && SameContent(S, *Draft);
		if (Reuse)
		{
			Result.GridSource = GridSource;
			if (GridView && GridView->GetDpi() == Dpi)
				Result.GridView = GridView;
			else
				Result.GridView.emplace(GridSource->AcquireNativeView(Dpi));
		}
		else
		{
			auto Value = Candidate(S);
			RequireEditableImageProfile(Value, Options.ProfileEditable, Options.SourceSize, Options.DisplaySize, Options.Depth);
			if (Options.CanonicalPicture)
			{
				Value.SourceSize = { 16, 16 };
				if (Value.Images.GetCount())
				{
					const auto PreviewAsset = PicturePreview(Value.Images.GetAsset(0));
					const auto& Entry = PreviewAsset.GetVariant(0);
					Value.SourceSize = { Entry.GetWidth(), Entry.GetHeight() };
					Value.Images = TImageCollection(std::span(&PreviewAsset, 1));
				}
				Value.DisplaySize = { Value.SourceSize.Width, Value.SourceSize.Height };
			}
			Result.GridSource = MakeComponent<TImageList>(TConstructionContext(Form().GetContext()), Value.SourceSize, S.Depth, Value.DisplaySize);
			Result.GridSource->SetImages(Value.Images);
			Result.GridView.emplace(Result.GridSource->AcquireNativeView(Dpi));
		}
		std::vector<TListViewItem> Rows;
		Rows.reserve(S.Assets.size());
		for (std::size_t I = 0; I < S.Assets.size(); ++I)
			Rows.push_back({ std::to_string(S.Assets[I]->Token), std::to_wstring(I), "", I });
		Result.AssetRows = TListItemCollection(Rows);
		Rows.clear();
		if (!Current())
			return Result;
		if (const auto Index = Selected(S))
		{
			if (Reuse && S.Selected == Draft->Selected)
				Result.Preview = Preview;
			else
				Result.Preview = PrepareImageDialogPreview(Form().GetContext(), Result.GridSource->GetImages().GetAsset(*Index),
					Result.GridSource->GetSourceSize(), Result.GridSource->GetDisplaySize(), S.Depth);
			const auto& Asset = S.Assets[*Index]->Image;
			for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
			{
				const auto& V = Asset.GetVariant(I);
				const TPixelSize Size{ V.GetWidth(), V.GetHeight() };
				Rows.push_back({ VariantKey(Size), ImageDimensions(Size) + (Size == S.Source ? L" (required)" : L""), "", {},
					{ ImageRepresentation(V.GetKind()), std::to_wstring(V.GetSourceBytes()),
						std::to_wstring(V.GetDestinationDependentPixelCount()) } });
			}
		}
		Result.VariantRows = TListItemCollection(Rows);
		return Result;
	}

	void TImageListDialogState::Publish(TSnapshotPtr Next, TPublication Kind, std::optional<std::size_t> Position)
	{
		if (!Current())
			return;
		if (Options.CanonicalPicture && Next->Assets.size() > 1)
			throw std::invalid_argument("A picture holds a single image.");
		if (Options.CanonicalPicture && !Next->Assets.empty())
		{
			auto Canonical = std::make_shared<TSnapshot>(*Next);
			const auto& Entry = Canonical->Assets[0]->Image.GetVariant(0);
			Canonical->Source = { Entry.GetWidth(), Entry.GetHeight() };
			Canonical->Display = { Entry.GetWidth(), Entry.GetHeight() };
			Canonical->Depth = TImageColorDepth::Color32;
			const auto& Asset = Canonical->Assets[0]->Image;
			const auto HasVariant = [&]
			{
				for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
				{
					const auto& V = Asset.GetVariant(I);
					if (Canonical->Variant == TPixelSize{ V.GetWidth(), V.GetHeight() })
						return true;
				}
				return false;
			};
			if (!Canonical->Selected)
				Canonical->Variant.reset();
			else if (!HasVariant())
				Canonical->Variant = Canonical->Source;
			Next = std::move(Canonical);
		}
		const auto Before = Draft;
		const auto Epoch = Generation;
		if (Generation == UINT64_MAX)
			throw std::overflow_error("Image dialog generation exhausted.");
		auto View = PrepareView(*Next);
		View.PopulateProfile = Kind == TPublication::Reset || Kind == TPublication::History || Before->Source != Next->Source ||
			Before->Display != Next->Display || Before->Depth != Next->Depth;
		auto NextHistory = History;
		std::size_t NextPosition = HistoryPosition;
		switch (Kind)
		{
			case TPublication::Reset:
				NextHistory = { Next };
				NextPosition = 0;
				break;
			case TPublication::Selection:
				NextHistory.at(NextPosition) = Next;
				break;
			case TPublication::History:
				NextPosition = Position.value();
				break;
			case TPublication::Edit:
				if (SameContent(*Before, *Next))
				{
					NextHistory.at(NextPosition) = Next;
					break;
				}
				NextHistory.resize(NextPosition + 1);
				NextHistory.push_back(Next);
				++NextPosition;
				break;
		}
		if (!Current() || Generation != Epoch)
			return;
		const auto PreviousGridSource = GridSource;
		++Generation;
		Draft = std::move(Next);
		History.swap(NextHistory);
		HistoryPosition = NextPosition;
		GridSource = View.GridSource;
		GridView = View.GridView;
		Preview = View.Preview;
		ViewPending = true;
		Error = {};
		const auto Boundary = TDeferredAccess::Capture(*Grid, TDeferredFailureSource::EditorPreview);
		TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
		try
		{
			ProjectRows(View);
		}
		catch (...)
		{
			if (!Executing)
				throw;
			TDeferredAccess::Retire(Boundary);
			if (Dialog)
				TFormAccess::ReportDeferred(
					Form(), std::current_exception(), TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
		}
	}

	void TImageListDialogState::ProjectViewNoThrow() noexcept
	{
		const auto Boundary = TDeferredAccess::Capture(*Grid, TDeferredFailureSource::EditorPreview);
		TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
		try
		{
			const auto Before = Draft;
			const auto Epoch = Generation;
			const auto View = PrepareView(*Before);
			if (Current() && Generation == Epoch)
				ProjectRows(View);
		}
		catch (...)
		{
			TDeferredAccess::Retire(Boundary);
			if (Dialog)
				TFormAccess::ReportDeferred(
					Form(), std::current_exception(), TProjectionFailureScope::CurrentSource(TDeferredFailureSource::EditorPreview));
		}
	}

	void TImageListDialogState::ProjectRows(const TPreparedView& View)
	{
		if (!Current())
			return;
		const auto Epoch = Generation;
		const auto CurrentView = [&]
		{
			return Dialog && Generation == Epoch && Current();
		};
		Projecting = true;

		struct TProjection
		{
			TImageListDialogState& S;

			~TProjection()
			{
				S.Projecting = false;
			}
		} Projection{ *this };

		TListBatch Batch(*Grid);
		Grid->SetLargeImages({});
		if (!CurrentView())
			return;
		Grid->SetItems(View.AssetRows);
		if (!CurrentView())
			return;
		Grid->SetLargeImages(TComponentRef<TImageList>(*GridSource));
		if (!CurrentView())
			return;
		Grid->SetSelectedKey(Draft->Selected ? std::to_string(*Draft->Selected) : "");
		if (!CurrentView())
			return;
		Batch.End();
		if (!CurrentView())
			return;
		if (!Grid->HandleAllocated())
			Grid->Realize();
		if (!CurrentView())
			return;
		const auto Dc = GetDC(Grid->GetHandle());
		ImageResult(Dc != nullptr, "GetDC image grid font metrics failed.");
		TEXTMETRICW PixelMetrics{};
		{
			struct TDc
			{
				HWND W;
				HDC D;

				~TDc()
				{
					if (!ReleaseDC(W, D))
						FatalNativeCleanup();
				}
			} Lease{ Grid->GetHandle(), Dc };

			auto Font = TNativeFontAccess::Select(*Grid, Dc);
			ImageResult(GetTextMetricsW(Dc, &PixelMetrics) != FALSE, "GetTextMetricsW image grid failed.");
		}
		const auto Metrics = PixelsToLogical(TPixelSize{ PixelMetrics.tmAveCharWidth, PixelMetrics.tmHeight }, *Grid->GetWindowDpi());
		Grid->SetIconSpacing(TLogicalSize{
			std::max(GridSource->GetDisplaySize().Width + 24, Metrics.Width * 5 + 24), GridSource->GetDisplaySize().Height + Metrics.Height + 24 });
		if (!CurrentView())
			return;
		if (Draft->Selected)
			Grid->EnsureVisible(std::to_string(*Draft->Selected));
		if (!CurrentView())
			return;
		Variants->SetItems(View.VariantRows);
		if (!CurrentView())
			return;
		if (!Variants->HandleAllocated())
			Variants->Realize();
		if (!CurrentView())
			return;
		Variants->SetSelectedKey(Draft->Variant ? VariantKey(*Draft->Variant) : "");
		if (!CurrentView())
			return;
		for (std::size_t I = 0; I < 4; ++I)
		{
			PreviewControls[I]->SetProjection(Preview);
			if (!CurrentView())
				return;
			std::wstring Text = std::to_wstring(TImageDialogPreviewState::Dpis[I]) + L" DPI";
			if (Preview)
			{
				const auto& Info = Preview->Frames[I]->Info;
				Text += L"\n" + ImageDimensions(Info.SourcePixels) + L" " + ImageRepresentation(Info.SourceKind) + L" → " +
					ImageDimensions(Info.TargetPixels) + (Info.Resampled() ? L" resampled" : L" exact") + L"\n" +
					std::to_wstring(Info.DestinationDependentPixels) + L" pixels use the background";
			}
			PreviewLabels[I]->SetCaption(Text);
			if (!CurrentView())
				return;
		}
		if (View.PopulateProfile)
			UpdateProfileFields();
		if (!CurrentView())
			return;
		ProjectionSource(TDeferredFailureSource::Status,
			[&]
			{
				UpdateActions();
			});
		if (CurrentView())
			ViewPending = false;
	}

	void TImageListDialogState::SelectAsset()
	{
		if (Projecting || ViewPending || !Current())
			return;
		auto Next = std::make_shared<TSnapshot>(*Draft);
		Next->Selected.reset();
		Next->Variant.reset();
		const auto Key = Grid->GetSelectedKey();
		for (const auto& A : Next->Assets)
			if (std::to_string(A->Token) == Key)
			{
				Next->Selected = A->Token;
				Next->Variant = Next->Source;
				break;
			}
		Publish(std::move(Next), TPublication::Selection);
	}

	void TImageListDialogState::SelectVariant()
	{
		if (Projecting || ViewPending || !Current())
			return;
		auto Next = std::make_shared<TSnapshot>(*Draft);
		Next->Variant.reset();
		if (const auto At = Selected(*Next))
		{
			const auto Key = Variants->GetSelectedKey();
			const auto& A = Next->Assets[*At]->Image;
			for (std::size_t I = 0; I < A.GetVariantCount(); ++I)
			{
				const auto& V = A.GetVariant(I);
				const TPixelSize Size{ V.GetWidth(), V.GetHeight() };
				if (VariantKey(Size) == Key)
				{
					Next->Variant = Size;
					break;
				}
			}
		}
		Publish(std::move(Next), TPublication::Selection);
	}

	void TImageListDialogState::Refused(std::exception_ptr Failure, const TSnapshotPtr& Before, const std::filesystem::path* Path)
	{
		if (!Dialog)
			return;
		Error = std::move(Failure);
		if (Draft != Before)
			std::rethrow_exception(Error);
		if (Current())
			Status->SetCaption((Path ? Path->filename().wstring() + L": " : L"") + ErrorText(Error));
	}

	void TImageListDialogState::ApplyProfile(TPixelSize Source, TLogicalSize Display, TImageColorDepth Color)
	{
		Edit(
			[&]
			{
				auto Next = std::make_shared<TSnapshot>(*Draft);
				Next->Source = Source;
				Next->Display = Display;
				Next->Depth = Color;
				if (Next->Variant == Draft->Source)
					Next->Variant = Source;
				Publish(std::move(Next));
			});
	}

	void TImageListDialogState::ApplyProfile()
	{
		if (Options.Mode == TImageListDialogMode::Choose || !Options.ProfileEditable || Options.CanonicalPicture)
			return;
		Edit(
			[&]
			{
				std::array<int, 4> Values{};
				for (std::size_t I = 0; I < 4; ++I)
				{
					const auto Text = ProfileFields[I]->GetEditText();
					int Value = 0;
					for (const auto C : Text)
					{
						if (C < L'0' || C > L'9' || Value > (INT_MAX - (C - L'0')) / 10)
							throw std::invalid_argument("Image dimensions must be positive integers.");
						Value = Value * 10 + (C - L'0');
					}
					if (Value == 0)
						throw std::invalid_argument("Image dimensions must be positive integers.");
					Values[I] = Value;
				}
				const auto Index = Depth->GetSelectedIndex();
				if (!Index || *Index > 2)
					throw std::invalid_argument("Select a native color depth.");
				const std::array Colors{ TImageColorDepth::Color16, TImageColorDepth::Color24, TImageColorDepth::Color32 };
				ApplyProfile({ Values[0], Values[1] }, { Values[2], Values[3] }, Colors[*Index]);
			});
	}

	void TImageListDialogState::HistoryStep(bool Redo)
	{
		if (ViewPending || !Current() || Options.Mode == TImageListDialogMode::Choose)
			return;
		if ((Redo && HistoryPosition + 1 >= History.size()) || (!Redo && !HistoryPosition))
			return;
		const auto Position = Redo ? HistoryPosition + 1 : HistoryPosition - 1;
		Edit(
			[&]
			{
				Publish(History.at(Position), TPublication::History, Position);
			});
	}

	void TImageListDialogState::Import(const std::filesystem::path& Path, bool Replace)
	{
		Edit(
			[&]
			{
				if (Options.CanonicalPicture && !Replace && !Draft->Assets.empty())
					throw std::invalid_argument("A picture holds a single image.");
				const auto Epoch = Generation;
				const auto Alpha = static_cast<TBitmapAlphaMode>(ImportAlpha->GetSelectedIndex().value());
				const auto Imported = ImportImageFile(
					Form(), Path, Alpha,
					[&]
					{
						return ImportCurrent(Epoch);
					},
					ImageDialogVisibility);
				if (!Current() || !Imported || Generation != Epoch)
					return;
				const auto& Asset = *Imported;
				auto Next = std::make_shared<TSnapshot>(*Draft);
				if (Replace)
				{
					const auto At = Selected(*Next);
					if (!At)
						throw std::invalid_argument("Select an image before replacing it.");
					const auto& Old = Next->Assets[*At];
					Next->Assets[*At] = std::make_shared<const TAsset>(TAsset{ Asset, Old->Original, Old->Token });
				}
				else
				{
					if (NextToken == UINT64_MAX)
						throw std::overflow_error("Image slot identity exhausted.");
					Next->Assets.push_back(std::make_shared<const TAsset>(TAsset{ Asset, {}, NextToken }));
					Next->Selected = NextToken++;
				}
				Next->Variant = Next->Source;
				Publish(std::move(Next));
			},
			&Path);
	}

	void TImageListDialogState::ImportVariant(const std::filesystem::path& Path, bool Replace)
	{
		Edit(
			[&]
			{
				const auto At = Selected(*Draft);
				if (!At)
					throw std::invalid_argument("Select an image before importing a variant.");
				const auto Epoch = Generation;
				const auto Alpha = static_cast<TBitmapAlphaMode>(ImportAlpha->GetSelectedIndex().value());
				const auto Imported = ImportImageFile(
					Form(), Path, Alpha,
					[&]
					{
						return ImportCurrent(Epoch);
					},
					ImageDialogVisibility);
				if (!Current() || !Imported || Generation != Epoch)
					return;
				const auto& Old = Draft->Assets[*At];
				std::vector<TImageEntry> Sources;
				const auto& First = Imported->GetVariant(0);
				const TPixelSize Size{ First.GetWidth(), First.GetHeight() };
				if (Replace && (Imported->GetVariantCount() != 1 || Draft->Variant != Size))
					throw TImageError(TImageErrorCode::SizeMismatch, "Replacement must contain one frame at the selected variant's dimensions.");
				for (std::size_t I = 0; I < Old->Image.GetVariantCount(); ++I)
				{
					const auto& V = Old->Image.GetVariant(I);
					if (!Replace || TPixelSize{ V.GetWidth(), V.GetHeight() } != *Draft->Variant)
						Sources.push_back(V);
				}
				for (std::size_t I = 0; I < Imported->GetVariantCount(); ++I)
					Sources.push_back(Imported->GetVariant(I));
				auto Next = std::make_shared<TSnapshot>(*Draft);
				Next->Assets[*At] = std::make_shared<const TAsset>(TAsset{ TImageAsset(Sources), Old->Original, Old->Token });
				Next->Variant = Size;
				Publish(std::move(Next));
			},
			&Path);
	}

	void TImageListDialogState::ChooseFile(bool Replace, bool Variant)
	{
		if (ViewPending || !Current() || Options.Mode == TImageListDialogMode::Choose)
			return;
		const auto Epoch = Generation;
		auto Picker = MakeComponent<TFileOpenDialog>(TConstructionContext(Form().GetContext()));
		Picker->SetTitle(Variant ? (Replace ? L"Replace image size" : L"Add image sizes") : (Replace ? L"Replace image" : L"Add image"));
		Picker->SetFilters(TFileDialogFilterCollection(
			std::array{ TFileDialogFilter{ L"Image files (PNG, ICO, BMP)", L"*.png;*.ico;*.bmp" }, TFileDialogFilter{ L"PNG images", L"*.png" },
				TFileDialogFilter{ L"Icon files", L"*.ico" }, TFileDialogFilter{ L"Bitmap files", L"*.bmp" } }));
		Picker->SetAddToRecent(false);
		Picker->SetFileMustExist(true);
		Picker->SetPathMustExist(true);
		const auto Path = Picker->Execute(Form());
		if (Current() && Generation == Epoch && Path)
		{
			if (Variant)
				ImportVariant(*Path, Replace);
			else
				Import(*Path, Replace);
		}
	}

	void TImageListDialogState::Remove()
	{
		Edit(
			[&]
			{
				const auto At = Selected(*Draft);
				if (!At)
					return;
				auto Next = std::make_shared<TSnapshot>(*Draft);
				Next->Assets.erase(Next->Assets.begin() + static_cast<std::ptrdiff_t>(*At));
				Next->Selected = Next->Assets.empty() ? std::optional<std::uint64_t>{} : Next->Assets[std::min(*At, Next->Assets.size() - 1)]->Token;
				Next->Variant = Next->Selected ? std::optional<TPixelSize>{ Next->Source } : std::nullopt;
				Publish(std::move(Next));
			});
	}

	void TImageListDialogState::RemoveVariant()
	{
		Edit(
			[&]
			{
				const auto At = Selected(*Draft);
				if (!At || !Draft->Variant)
					return;
				const auto& Old = Draft->Assets[*At];
				std::vector<TImageEntry> Sources;
				for (std::size_t I = 0; I < Old->Image.GetVariantCount(); ++I)
				{
					const auto& V = Old->Image.GetVariant(I);
					if (TPixelSize{ V.GetWidth(), V.GetHeight() } != *Draft->Variant)
						Sources.push_back(V);
				}
				auto Next = std::make_shared<TSnapshot>(*Draft);
				Next->Assets[*At] = std::make_shared<const TAsset>(TAsset{ TImageAsset(Sources), Old->Original, Old->Token });
				Next->Variant = Next->Source;
				Publish(std::move(Next));
			});
	}

	void TImageListDialogState::Move(int Offset)
	{
		Edit(
			[&]
			{
				const auto At = Selected(*Draft);
				if (!At)
					return;
				const auto Target = static_cast<std::ptrdiff_t>(*At) + Offset;
				if (Target < 0 || Target >= static_cast<std::ptrdiff_t>(Draft->Assets.size()))
					return;
				auto Next = std::make_shared<TSnapshot>(*Draft);
				const auto Asset = Next->Assets[*At];
				Next->Assets.erase(Next->Assets.begin() + static_cast<std::ptrdiff_t>(*At));
				Next->Assets.insert(Next->Assets.begin() + Target, Asset);
				Publish(std::move(Next));
			});
	}

	void TImageListDialogState::Accept()
	{
		if (ViewPending || !Current())
			return;
		if (Options.Mode != TImageListDialogMode::Choose)
		{
			Error = {};
			ApplyProfile();
			if (!Dialog || Error || ViewPending || !Current())
				return;
			AcceptValue(Candidate(*Draft));
		}
		else
			AcceptValue(Selected(*Draft) ? static_cast<std::int64_t>(*Selected(*Draft)) : std::int64_t{ -1 });
	}

	void TImageListDialogState::AcceptValue(const TPropertyDialogValue& Value)
	{
		if (ViewPending || !Current())
			return;
		if (const auto* Image = std::get_if<TImageListEditValue>(&Value))
		{
			if (ChangesSharedIndexes(*Image) && !ConfirmIndexes->GetChecked())
				return;
			if (Options.CanonicalPicture && Image->Images.GetCount() > 1)
			{
				Status->SetCaption(L"A picture holds a single image.");
				return;
			}
			try
			{
				RequireEditableImageProfile(*Image, Options.ProfileEditable, Options.SourceSize, Options.DisplaySize, Options.Depth);
			}
			catch (const TImageError&)
			{
				Error = std::current_exception();
				Status->SetCaption(ErrorText(Error));
				return;
			}
		}
		const auto Validate = Options.Accept;
		const auto Result = Validate ? Validate(Value) : TImageListAcceptResult{};
		if (!Dialog)
			return;
		if (!Result.Accepted)
		{
			Status->SetCaption(Result.Error);
			return;
		}
		Accepted = Value;
		Form().FinishModal(TModalResult::Accepted);
	}
}
