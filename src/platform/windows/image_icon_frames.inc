namespace Detail
{
	namespace
	{
		constexpr std::size_t IconFramePageSize = 4096;
		thread_local void (*IconFramesActor)(TForm&) = nullptr;
		constexpr UINT IconFramesOpened = WM_APP + 0xDF4;
		constexpr UINT_PTR IconFramesObserver = 0xDCF4;

		LRESULT CALLBACK IconFramesMessage(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Form = *reinterpret_cast<TForm*>(Data);
			if (M == IconFramesOpened)
			{
				try
				{
					if (auto Actor = std::exchange(IconFramesActor, nullptr))
						Actor(Form);
				}
				catch (...)
				{
					TCollectionAccess::Report(Form, std::current_exception());
				}
				return 0;
			}
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<IconFramesMessage>(W, Id))
				FatalNativeCleanup();
			return DefSubclassProc(W, M, A, B);
		}

		class TIconFramesDialog final : public TForm
		{
		public:
			explicit TIconFramesDialog(TConstructionKey Key)
				: TForm(Key)
			{
				SetGeometry(TFormGeometry{ { 0, 0 }, { 660, 520 } });
				SetMinWidth(620);
				SetMinHeight(400);
				SetCaption(L"Icon Frames");
				Actions = &Create<TActionList>();
				SetActionList(TComponentRef<TActionList>(*Actions));
				Bar = &Create<TCommandEditorToolBar>();
				Bar->Name = "IconFrameTools";
				Bar->Parent = this;
				Bar->Align = TAlign::Top;
				Bar->SetShowCaptions(true);
				auto& Images = CreateCommandImages(*this, "IconFrameImages",
					std::array{ TCommandGlyph::MoveUp, TCommandGlyph::MoveDown, TCommandGlyph::Check, TCommandGlyph::Delete });
				Bar->SetImages(TComponentRef<TImageList>(Images));
				constexpr std::array<std::wstring_view, 4> Captions{ L"Previous Page", L"Next Page", L"Recommended", L"Clear" };
				constexpr std::array<std::string_view, 4> Names{ "PreviousIconPage", "NextIconPage", "RecommendIconFrames", "ClearIconFrames" };
				for (std::size_t I = 0; I < 4; ++I)
				{
					Commands[I] = &Actions->Add();
					auto& A = *Commands[I];
					A.Name = Names[I];
					A.Caption = Captions[I];
					A.Hint = Captions[I];
					A.ImageIndex = static_cast<int>(I);
					A.GetOnExecute().BindRuntime(*this,
						[this, I](TComponent&)
						{
							Command(I);
						});
					Bar->AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(A));
				}
				Commands[0]->SetShortcut(TShortcut{ VK_PRIOR, true });
				Commands[1]->SetShortcut(TShortcut{ VK_NEXT, true });
				Commands[2]->SetShortcut(TShortcut{ 'R', true });
				Commands[3]->SetShortcut(TShortcut{ 'L', true });
				List = &Create<TListView>();
				List->Name = "IconFrameList";
				List->Parent = this;
				List->SetMultiSelect(true);
				List->SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Size (px)", 140 }, TListViewColumn{ L"Depth (bits)", 130 },
					TListViewColumn{ L"Kind", 140 }, TListViewColumn{ L"Bytes", -1 } }));
				Indicator = &Create<TLabel>();
				Indicator->Name = "IconFramePage";
				Indicator->Parent = this;
				Status = &Create<TLabel>();
				Status->Name = "IconFrameStatus";
				Status->Parent = this;
				Ok = &Create<TButton>();
				Ok->Name = "IconFramesOK";
				Ok->Parent = this;
				Ok->Caption = L"OK";
				Ok->ControlId = IDOK;
				Cancel = &Create<TButton>();
				Cancel->Name = "IconFramesCancel";
				Cancel->Parent = this;
				Cancel->Caption = L"Cancel";
				Cancel->ControlId = IDCANCEL;
				List->GetOnSelectionChange().BindRuntime(*this,
					[this](TComponent&)
					{
						SelectionChanged();
					});
				Ok->GetOnClick().BindRuntime(*this,
					[this](TComponent&)
					{
						if (Current() && ImageFrameSelectionError(*Input, Selected).empty())
							FinishModal(TModalResult::Accepted);
					});
				Cancel->GetOnClick().BindRuntime(*this,
					[this](TComponent&)
					{
						FinishModal(TModalResult::Cancelled);
					});
			}

			std::optional<std::vector<bool>> Execute(TForm& Owner, const TImageFileInput& File, std::function<bool()> Predicate, int Show)
			{
				Input = &File;
				IsCurrent = std::move(Predicate);
				Selected = RecommendedImageFrames(File);
				SetWindowOwner(TComponentRef<TForm>(Owner));
				SetBorderStyle(TFormBorderStyle::Dialog);
				SetPlacement(TFormPlacement::CenterOwner);
				SetDefaultButton(TComponentRef<TButton>(*Ok));
				SetCancelButton(TComponentRef<TButton>(*Cancel));
				Visible = false;
				Realize();
				Ready = true;
				Project();
				RECT Client{};
				ImageResult(GetClientRect(GetHandle(), &Client) != FALSE, "GetClientRect icon frame dialog failed.");
				Resize({ Client.right, Client.bottom });
				ImageResult(::Dcl::Detail::SetModalPublicationSubclass<IconFramesMessage>(
								GetHandle(), IconFramesObserver, reinterpret_cast<DWORD_PTR>(this)) != FALSE,
					"SetWindowSubclass icon frame dialog failed.");
				if (IconFramesActor)
					ImageResult(PostMessageW(GetHandle(), IconFramesOpened, 0, 0) != FALSE, "PostMessageW icon frame dialog failed.");
				const auto Result = ShowModal(Owner, Show);
				return Result == TModalResult::Accepted && Current() ? std::optional{ Selected } : std::nullopt;
			}

		protected:
			void Resize(TPixelSize Pixels) override
			{
				FrameworkCallback(
					[&]
					{
						if (!Ready)
							return;
						const auto Size = PixelsToLogical(Pixels, GetWindowDpi().value());
						Bar->AutoSize();
						const auto Top = PixelsToLogical(TPixelSize{ 0, Bar->GetNativeBounds()->Height }, GetWindowDpi().value()).Height + 8;
						List->SetGeometry(TChildGeometry{ { 12, Top }, std::max(0, Size.Width - 24), std::max(1, Size.Height - Top - 120) });
						Indicator->SetGeometry(TChildGeometry{ { 12, Size.Height - 108 }, std::max(0, Size.Width - 24), 24 });
						Status->SetGeometry(TChildGeometry{ { 12, Size.Height - 82 }, std::max(0, Size.Width - 24), 38 });
						Ok->SetGeometry(TChildGeometry{ { Size.Width - 204, Size.Height - 38 }, 90, 28 });
						Cancel->SetGeometry(TChildGeometry{ { Size.Width - 102, Size.Height - 38 }, 90, 28 });
					});
			}

		private:
			const TImageFileInput* Input = nullptr;
			std::function<bool()> IsCurrent;
			std::vector<bool> Selected;
			std::size_t Page = 0;
			bool Projecting = false, Ready = false;
			TActionList* Actions;
			TToolBar* Bar;
			std::array<TAction*, 4> Commands{};
			TListView* List;
			TLabel *Indicator, *Status;
			TButton *Ok, *Cancel;

			bool Current()
			{
				if (IsCurrent())
					return true;
				if (GetDialogActive())
					FinishModal(TModalResult::Aborted);
				return false;
			}

			void UpdateStatus()
			{
				const auto Error = ImageFrameSelectionError(*Input, Selected);
				Indicator->Caption = L"Page " + std::to_wstring(Page + 1) + L" of " +
					std::to_wstring((Selected.size() + IconFramePageSize - 1) / IconFramePageSize) + L"; " +
					std::to_wstring(std::count(Selected.begin(), Selected.end(), true)) + L" selected out of " + std::to_wstring(Selected.size()) +
					L" frames";
				Status->Caption = Error.empty() ? L"Selected frames will become variants of one asset." : Error;
				Ok->Enabled = Error.empty();
				Commands[0]->Enabled = Page > 0;
				Commands[1]->Enabled = (Page + 1) * IconFramePageSize < Selected.size();
				Actions->Update();
			}

			void Project()
			{
				if (!Current())
					return;
				Projecting = true;

				struct TScope
				{
					bool& Value;

					~TScope()
					{
						Value = false;
					}
				} Scope{ Projecting };

				const auto Start = Page * IconFramePageSize, End = std::min(Start + IconFramePageSize, Input->Frames.size());
				std::vector<TListViewItem> Rows;
				Rows.reserve(End - Start);
				TListViewSelection Selection;
				for (auto I = Start; I < End; ++I)
				{
					const auto& F = Input->Frames[I];
					const auto Key = std::to_string(I);
					Rows.push_back(
						{ Key, ImageDimensions(F.Size), "", {}, { std::to_wstring(F.Depth), F.Png ? L"PNG" : L"DIB", std::to_wstring(F.Bytes) } });
					if (Selected[I])
						Selection.Keys.push_back(Key);
				}
				if (!Selection.Keys.empty())
					Selection.PrimaryKey = Selection.FocusedKey = Selection.Keys.front();
				TListBatch Batch(*List);
				List->SetItems(TListItemCollection(Rows));
				List->SetCurrentSelection(Selection);
				Batch.End();
				UpdateStatus();
			}

			void SelectionChanged()
			{
				if (Projecting || !Current())
					return;
				const auto Start = Page * IconFramePageSize, End = std::min(Start + IconFramePageSize, Selected.size());
				std::fill(Selected.begin() + Start, Selected.begin() + End, false);
				for (const auto& Key : List->GetCurrentSelection().Keys)
				{
					std::size_t I = 0;
					const auto Parsed = std::from_chars(Key.data(), Key.data() + Key.size(), I);
					if (Parsed.ec != std::errc{} || Parsed.ptr != Key.data() + Key.size() || I < Start || I >= End)
						throw std::logic_error("Icon frame selection does not belong to the displayed page.");
					Selected[I] = true;
				}
				UpdateStatus();
			}

			void Command(std::size_t I)
			{
				if (!Current())
					return;
				switch (I)
				{
					case 0:
						if (Page)
							--Page;
						break;
					case 1:
						if ((Page + 1) * IconFramePageSize < Selected.size())
							++Page;
						break;
					case 2:
						Selected = RecommendedImageFrames(*Input);
						break;
					case 3:
						std::fill(Selected.begin(), Selected.end(), false);
						break;
				}
				Project();
			}
		};

		std::optional<TImageAsset> ImportImageFile(
			TForm& Owner, const std::filesystem::path& Path, TBitmapAlphaMode Alpha, std::function<bool()> Current, int Show)
		{
			const auto Input = ParseImageFile(ReadImageFile(Path));
			if (!Current())
				return {};
			auto Selected = RecommendedImageFrames(Input);
			const bool Choose = Input.Kind == TImageFileKind::Icon && std::ranges::find(Selected, false) != Selected.end();
			if (Choose)
			{
				auto Dialog = MakeComponent<TIconFramesDialog>(TConstructionContext(Owner.GetContext()));
				const auto Choice = Dialog->Execute(Owner, Input, Current, Show);
				if (!Choice || !Current())
					return {};
				Selected = *Choice;
			}
			auto Asset = DecodeImageFile(Input, Selected, Alpha);
			if (!Current())
				return {};
			return Asset;
		}
	}
}
