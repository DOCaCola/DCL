void ImageVariantProfileHistory()
{
	TFixture F;
	const auto Source = [](int Size, unsigned Byte)
	{
		const std::vector<std::byte> Pixels(static_cast<std::size_t>(Size) * Size * 3, static_cast<std::byte>(Byte));
		return TImageEntry(TBitmapImageView{ Size, Size, TBitmapAlphaMode::Opaque, Pixels, {} });
	};
	const TImageAsset Original(std::array{ Source(16, 31), Source(24, 71), Source(32, 137) });
	TImageListDialogOptions Options;
	Options.Images = TImageCollection(std::span(&Original, 1));
	Options.SelectedIndex = 0;
	Options.ProfileEditable = true;
	const auto Path = Directory / L"variant-replacement.png";
	{
		std::ofstream File(Path, std::ios::binary);
		const auto Bytes = ImageFixture::Bytes(PngFixtures::Transparent);
		File.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
	}
	const auto BeforeDialog = Detail::TImageTestAccess::Counts();
	const auto BeforeDialogBars = Detail::TBarTestAccess::Counts();
	auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(F.Ui));
	const auto SamePreview = [&](TImageListDialog& D)
	{
		const auto Value = ImageDialogAccess::Draft(D);
		auto Consumer = MakeComponent<TImageList>(TConstructionContext(F.Ui), Value.SourceSize, Value.Depth, Value.DisplaySize);
		Consumer->SetImages(Value.Images);
		for (std::size_t I = 0; I < 4; ++I)
		{
			const auto Dpi = TDpi(std::array<unsigned, 4>{ 96, 120, 144, 192 }[I]);
			const auto Native = Consumer->AcquireNativeView(Dpi);
			const auto Expected = Detail::TImageTestAccess::Describe(Native, 0);
			const auto Info = ImageDialogAccess::PreviewInfo(D, I);
			const auto View = ImageDialogAccess::PreviewView(D, I);
			IMAGE_CHECK(Info && View && Info->SourcePixels == Expected.SourcePixels && Info->TargetPixels == Expected.TargetPixels &&
				Info->SourceKind == Expected.SourceKind && Info->Resampled() == Expected.Resampled() &&
				Info->DestinationDependentPixels == Expected.DestinationDependentPixels);
			IMAGE_CHECK(View->GetPixelSize() == Native.GetPixelSize());
			IMAGEINFO Left{}, Right{};
			IMAGE_CHECK(ImageList_GetImageInfo(View->GetHandle(), 0, &Left) && ImageList_GetImageInfo(Native.GetHandle(), 0, &Right));
			const auto Dc = CreateCompatibleDC(nullptr);
			IMAGE_CHECK(Dc);
			const auto L = CommandGlyphOracle::GlyphStoredBitmap(Left.hbmImage, Dc), R = CommandGlyphOracle::GlyphStoredBitmap(Right.hbmImage, Dc);
			IMAGE_CHECK(DeleteDC(Dc));
			for (int Y = 0; Y < Info->TargetPixels.Height; ++Y)
				for (int X = 0; X < Info->TargetPixels.Width; ++X)
					IMAGE_CHECK(L.Pixels[(Left.rcImage.top + Y) * L.Width + Left.rcImage.left + X] ==
						R.Pixels[(Right.rcImage.top + Y) * R.Width + Right.rcImage.left + X]);
		}
	};
	const auto Tool = [&](TImageListDialog& D, TToolBar& Bar, std::size_t Item, std::function<void(TImageListDialog&)> Next)
	{
		const auto R = Bar.GetItemRect(Item).value();
		ImagePointer(D, Bar.GetHandle(), { R.Left + R.Width / 2, R.Top + R.Height / 2 }, std::move(Next));
	};
	const auto Fields = [](TImageListDialog& D, int Source, int Display, std::size_t Depth)
	{
		for (std::size_t I = 0; I < 4; ++I)
			IMAGE_CHECK(SetWindowTextW(ImageDialogAccess::ProfileField(D, I).GetHandle(), std::to_wstring(I < 2 ? Source : Display).c_str()));
		ImageDialogAccess::Depth(D).SetSelectedIndex(Depth);
	};
	std::optional<Detail::TImageResourceCounts> FaultCounts;
	std::optional<Detail::TBarCounts> FaultBars;
	std::function<void(TImageListDialog&, unsigned)> Steps;
	Steps = [&](TImageListDialog& D, unsigned Step)
	{
		const auto Next = [&, N = Step + 1](TImageListDialog& E)
		{
			Steps(E, N);
		};
		const auto Draft = ImageDialogAccess::Draft(D);
		switch (Step)
		{
			case 0:
			{
				SamePreview(D);
				IMAGE_CHECK(ImageDialogAccess::Variants(D).GetItems().GetCount() == 3);
				Fields(D, 24, 20, 1);
				ImageDialogAccess::ImportVariant(D, Path);
				IMAGE_CHECK(ImageDialogAccess::Error(D) && ImageDialogAccess::Draft(D) == Draft);
				ImageDialogAccess::ImportVariant(D, Path, true);
				IMAGE_CHECK(ImageDialogAccess::Draft(D).Images.GetAsset(0).GetVariant(0).GetKind() == TImageKind::Png);
				IMAGE_CHECK(ImageDialogAccess::ProfileField(D, 0).GetEditText() == L"24");
				Tool(D, ImageDialogAccess::HistoryToolbar(D), 0, Next);
				break;
			}
			case 1:
				IMAGE_CHECK(Draft.Images.GetAsset(0) == Original);
				SamePreview(D);
				Tool(D, ImageDialogAccess::HistoryToolbar(D), 1, Next);
				break;
			case 2:
				IMAGE_CHECK(Draft.Images.GetAsset(0).GetVariant(0).GetKind() == TImageKind::Png);
				Fields(D, 24, 20, 1);
				Tool(D, ImageDialogAccess::ProfileToolbar(D), 0, Next);
				break;
			case 3:
			{
				IMAGE_CHECK(Draft.SourceSize == (TPixelSize{ 24, 24 }) && Draft.DisplaySize == (TLogicalSize{ 20, 20 }) &&
					Draft.Depth == TImageColorDepth::Color24);
				FaultCounts = Detail::TImageTestAccess::Counts();
				FaultBars = Detail::TBarTestAccess::Counts();
				SamePreview(D);
				const auto History = ImageDialogAccess::HistoryPosition(D);
				std::array<HIMAGELIST, 4> Handles{};
				for (std::size_t I = 0; I < 4; ++I)
					Handles[I] = ImageDialogAccess::PreviewView(D, I)->GetHandle();
				{
					struct TReset
					{
						~TReset()
						{
							Detail::TBarTestAccess::Fail(Detail::TBarFault::None);
						}
					} Reset;
					Detail::TBarTestAccess::FailAfter(Detail::TBarFault::ImageCreate, 1);
					ImageDialogAccess::History(D);
				}
				bool Typed = false;
				try
				{
					if (const auto Error = ImageDialogAccess::Error(D))
						std::rethrow_exception(Error);
				}
				catch (const TImageError& Error)
				{
					Typed = Error.GetCode() == TImageErrorCode::NativeProjectionFailed;
				}
				IMAGE_CHECK(Typed && ImageDialogAccess::Status(D).find(L"ImageList_Create") != std::wstring_view::npos &&
					ImageDialogAccess::Draft(D) == Draft && ImageDialogAccess::HistoryPosition(D) == History);
				for (std::size_t I = 0; I < 4; ++I)
					IMAGE_CHECK(ImageDialogAccess::PreviewView(D, I)->GetHandle() == Handles[I]);
				SamePreview(D);
				ImageDialogActor = Next;
				ImageDialogAccess::Opened(ImageOpened);
				IMAGE_CHECK(PostMessageW(D.GetHandle(), ImageDialogAccess::OpenedMessage, 0, 0));
				ImageContinuation = true;
				break;
			}
			case 4:
			{
				const auto After = Detail::TImageTestAccess::Counts();
				for (std::size_t I = 0; I < After.Resources.size(); ++I)
				{
					if (I == 7)
						continue; // Pure component retirement has its own completed-turn assertion.
					const auto Created = After.Resources[I].Created - FaultCounts->Resources[I].Created,
							   Released = After.Resources[I].Released - FaultCounts->Resources[I].Released;
					if (Created != Released)
						std::fprintf(stderr, "IMAGE_UNDO_RESOURCES index=%zu created=%llu released=%llu\n", I,
							static_cast<unsigned long long>(Created), static_cast<unsigned long long>(Released));
					IMAGE_CHECK(Created == Released);
				}
				const auto Bars = Detail::TBarTestAccess::Counts();
				IMAGE_CHECK(Bars.ImagesCreated - FaultBars->ImagesCreated == Bars.ImagesDestroyed - FaultBars->ImagesDestroyed);
				IMAGE_CHECK(Draft.SourceSize == (TPixelSize{ 24, 24 }));
				{
					auto Retired = MakeComponent<TImageList>(TConstructionContext(D.GetContext()));
					const TComponentRef<TImageList> Weak(*Retired);
					{
						Retired.reset();
						IMAGE_CHECK(!Weak);
					}
				}
				Tool(D, ImageDialogAccess::HistoryToolbar(D), 0, Next);
				break;
			}
			case 5:
				IMAGE_CHECK(Draft.SourceSize == (TPixelSize{ 16, 16 }));
				Tool(D, ImageDialogAccess::HistoryToolbar(D), 1, Next);
				break;
			case 6:
			{
				IMAGE_CHECK(Draft.SourceSize == (TPixelSize{ 24, 24 }));
				const auto History = ImageDialogAccess::HistoryPosition(D);
				const auto States = Detail::TImageTestAccess::Counts();
				const auto Bars = Detail::TBarTestAccess::Counts();
#ifdef _DEBUG
				_CrtMemState HeapBefore{}, HeapAfter{};
				_CrtMemCheckpoint(&HeapBefore);
#endif
				for (unsigned I = 0; I < 50; ++I)
					ImageDialogAccess::History(D, (I & 1) != 0);
#ifdef _DEBUG
				_CrtMemCheckpoint(&HeapAfter);
				const auto Retained = static_cast<std::int64_t>(HeapAfter.lSizes[_NORMAL_BLOCK] + HeapAfter.lSizes[_CLIENT_BLOCK]) -
					static_cast<std::int64_t>(HeapBefore.lSizes[_NORMAL_BLOCK] + HeapBefore.lSizes[_CLIENT_BLOCK]);
				std::printf(
					"IMAGE_MODAL_RETENTION steps=50 debug_crt_live_bytes=%lld bytes_per_step=%.2f source_payloads=shared framework_finding=%d\n",
					static_cast<long long>(Retained), static_cast<double>(Retained) / 50, Retained > 50 * 300);
#else
				std::puts("IMAGE_MODAL_RETENTION steps=50 byte_measurement=Debug_only source_payloads=shared");
#endif
				const auto After = Detail::TImageTestAccess::Counts();
				const auto AfterBars = Detail::TBarTestAccess::Counts();
				std::printf("IMAGE_MODAL_RETIRED_SOURCE_STATES steps=50 created=%llu released=%llu expected_components_per_step=2\n",
					static_cast<unsigned long long>(After.Resources[7].Created - States.Resources[7].Created),
					static_cast<unsigned long long>(After.Resources[7].Released - States.Resources[7].Released));
				IMAGE_CHECK(
					After.Resources[7].Created - States.Resources[7].Created == 100 && After.Resources[7].Released == States.Resources[7].Released);
				for (std::size_t I = 0; I < After.Resources.size(); ++I)
					if (I != 7)
						IMAGE_CHECK(
							After.Resources[I].Created - States.Resources[I].Created == After.Resources[I].Released - States.Resources[I].Released);
				IMAGE_CHECK(AfterBars.ImagesCreated - Bars.ImagesCreated == AfterBars.ImagesDestroyed - Bars.ImagesDestroyed);
				IMAGE_CHECK(ImageDialogAccess::Draft(D) == Draft && ImageDialogAccess::HistoryPosition(D) == History);
				ImageDialogActor = [&, States, Draft, History, Next](TImageListDialog& E)
				{
					const auto Completed = Detail::TImageTestAccess::Counts();
					const auto Created = Completed.Resources[7].Created - States.Resources[7].Created;
					const auto Released = Completed.Resources[7].Released - States.Resources[7].Released;
					std::printf("IMAGE_MODAL_COMPLETED_TURN steps=50 created=%llu released=%llu modal_active=%d\n",
						static_cast<unsigned long long>(Created), static_cast<unsigned long long>(Released), E.GetDialogActive());
					IMAGE_CHECK(E.GetDialogActive() && Created == 100 && Released == 100);
					auto& Grid = ImageDialogAccess::Grid(E);
					auto& Variants = ImageDialogAccess::Variants(E);
					Grid.ReleaseHandle();
					Variants.ReleaseHandle();
					IMAGE_CHECK(!Grid.HandleAllocated() && !Variants.HandleAllocated());
					ImageDialogAccess::History(E, false);
					IMAGE_CHECK(Grid.HandleAllocated() && Variants.HandleAllocated());
					IMAGE_CHECK(Grid.GetWindowDpi() == E.GetWindowDpi() &&
						reinterpret_cast<HIMAGELIST>(NativeSendMessage(Grid.GetHandle(), LVM_GETIMAGELIST, LVSIL_NORMAL, 0)) ==
							Grid.GetLargeImages().Get()->AcquireNativeView(*E.GetWindowDpi()).GetHandle());
					IMAGE_CHECK(NativeSendMessage(Variants.GetHandle(), LVM_GETITEMCOUNT, 0, 0) == 3);
					ImageDialogAccess::History(E, true);
					IMAGE_CHECK(ImageDialogAccess::Draft(E) == Draft && ImageDialogAccess::HistoryPosition(E) == History);
					std::puts("IMAGE_EDITOR_VIEW_RECOVERY grid_and_variants=1 actual_form_dpi=1 native_binding=1 draft_history_preserved=1");
					Tool(E, ImageDialogAccess::HistoryToolbar(E), 0, Next);
				};
				ImageDialogAccess::Opened(ImageOpened);
				IMAGE_CHECK(PostMessageW(D.GetHandle(), ImageDialogAccess::OpenedMessage, 0, 0));
				ImageContinuation = true;
				break;
			}
			case 7:
				IMAGE_CHECK(Draft.SourceSize == (TPixelSize{ 16, 16 }));
				Fields(D, 32, 24, 2);
				Tool(D, ImageDialogAccess::ProfileToolbar(D), 0, Next);
				break;
			case 8:
			{
				IMAGE_CHECK(Draft.SourceSize == (TPixelSize{ 32, 32 }));
				const auto History = ImageDialogAccess::HistoryPosition(D);
				IMAGE_CHECK(History[0] + 1 == History[1] && !ImageDialogAccess::HistoryToolbar(D).GetItem(1).GetAction().Get()->GetEnabled());
				SamePreview(D);
				Fields(D, 48, 24, 2);
				ImageDialogAccess::ProfileToolbar(D).GetItem(0).GetAction().Get()->Execute();
				IMAGE_CHECK(ImageDialogAccess::Error(D) && ImageDialogAccess::Draft(D) == Draft &&
					ImageDialogAccess::Status(D).find(L"0") != std::wstring_view::npos);
				Fields(D, 32, 24, 2);
				Tool(D, ImageDialogAccess::VariantToolbar(D), 2, Next);
				break;
			}
			case 9:
			{
				IMAGE_CHECK(ImageDialogAccess::Error(D) && Draft.Images.GetAsset(0).GetVariantCount() == 3);
				auto& Rows = ImageDialogAccess::Variants(D);
				const auto Window = Rows.GetHandle();
				SetFocus(Window);
				NativeSendMessage(Window, WM_KEYDOWN, VK_HOME, 0);
				NativeSendMessage(Window, WM_KEYUP, VK_HOME, 0);
				ImageDialogActor = Next;
				ImageDialogAccess::Opened(ImageOpened);
				IMAGE_CHECK(PostMessageW(D.GetHandle(), ImageDialogAccess::OpenedMessage, 0, 0));
				ImageContinuation = true;
				break;
			}
			case 10:
				IMAGE_CHECK(ImageDialogAccess::Variants(D).GetSelectedKey() == "16x16");
				Tool(D, ImageDialogAccess::VariantToolbar(D), 2, Next);
				break;
			case 11:
				IMAGE_CHECK(Draft.Images.GetAsset(0).GetVariantCount() == 2);
				ImageDialogAccess::ImportVariant(D, Path);
				IMAGE_CHECK(ImageDialogAccess::Draft(D).Images.GetAsset(0).GetVariantCount() == 3);
				SamePreview(D);
				ImageButton(ImageDialogAccess::Cancel(D));
				break;
			default:
				throw std::logic_error("Unexpected variant editor continuation.");
		}
	};
	ImageActorStep = 0;
	ImageDialogActor = [&](TImageListDialog& D)
	{
		Steps(D, 0);
	};
	ImageDialogAccess::Opened(ImageOpened);
	const auto Result = Dialog->Execute(*F.Shell, Options, SW_HIDE);
	ImageDialogAccess::Opened(nullptr);
	ImageDialogActor = {};
	IMAGE_CHECK(
		Result.Result == TModalResult::Cancelled && !Result.Value && !Dialog->HandleAllocated() && !ImageDialogAccess::PreviewView(*Dialog, 0));
	Dialog.reset();
	const auto AfterDialog = Detail::TImageTestAccess::Counts();
	const auto AfterDialogBars = Detail::TBarTestAccess::Counts();
	for (std::size_t I = 0; I < BeforeDialog.Resources.size(); ++I)
		IMAGE_CHECK(AfterDialog.Resources[I].Created - BeforeDialog.Resources[I].Created ==
			AfterDialog.Resources[I].Released - BeforeDialog.Resources[I].Released);
	IMAGE_CHECK(AfterDialogBars.ImagesCreated - BeforeDialogBars.ImagesCreated == AfterDialogBars.ImagesDestroyed - BeforeDialogBars.ImagesDestroyed);
	IMAGE_CHECK(Options.Images.GetAsset(0) == Original && !F.App.GetLastException());
	Fs::remove(Path);
	std::puts(
		"IMAGE_VARIANT_DIALOG profile_populated=1 sources_exact=1 native_history=1 redo_tail=1 undo_preparation_strong=1 four_native_operands=1 cancel_discard=1 leases_closed=1");
}

void ImageVariantDesignerTransaction()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto Source = [](int Size, unsigned Value)
	{
		const std::vector<std::byte> Pixels(static_cast<std::size_t>(Size) * Size * 3, static_cast<std::byte>(Value));
		return TImageEntry(TBitmapImageView{ Size, Size, TBitmapAlphaMode::Opaque, Pixels, {} });
	};
	const TImageAsset Asset(std::array{ Source(16, 41), Source(24, 83), Source(32, 167) });
	auto Seed = F.Session().BeginEdit("Variant editor transaction fixture");
	const auto Id = Seed.Insert(
		"TImageList", F.Root(), {}, "Images", false, std::array{ TFormProperty{ "Images", TImageCollection(std::array{ Asset, Asset }) } });
	const auto Actions = Seed.Insert("TActionList", F.Root(), {}, "Actions", false, std::array{ TFormProperty{ "Images", TDocumentReference(Id) } });
	const auto Action = Seed.Insert("TAction", Actions, {}, "ImageAction", false, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ 1 } } });
	IMAGE_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	F.Select(Id);
	const auto Saved = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto Fields = [](TImageListDialog& D, int Source, int Display, std::size_t Depth)
	{
		for (std::size_t I = 0; I < 4; ++I)
			IMAGE_CHECK(SetWindowTextW(ImageDialogAccess::ProfileField(D, I).GetHandle(), std::to_wstring(I < 2 ? Source : Display).c_str()));
		ImageDialogAccess::Depth(D).SetSelectedIndex(Depth);
	};
	std::function<void(TImageListDialog&, unsigned)> Steps;
	Steps = [&](TImageListDialog& D, unsigned Step)
	{
		const auto Next = [&, N = Step + 1](TImageListDialog& E)
		{
			Steps(E, N);
		};
		IMAGE_CHECK(&F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == History);
		switch (Step)
		{
			case 0:
				ImageSelect(D, 1, Next);
				break;
			case 1:
			{
				Fields(D, 24, 20, 1);
				auto& Bar = ImageDialogAccess::ProfileToolbar(D);
				const auto R = Bar.GetItemRect(0).value();
				ImagePointer(D, Bar.GetHandle(), { R.Left + R.Width / 2, R.Top + R.Height / 2 }, Next);
				break;
			}
			case 2:
				IMAGE_CHECK(ImageDialogAccess::Draft(D).SourceSize == (TPixelSize{ 24, 24 }));
				ImageTool(D, 3, Next);
				break;
			case 3:
				IMAGE_CHECK(ImageDialogAccess::Draft(D).Images.GetCount() == 1);
				ImageTool(D, 3, Next);
				break;
			case 4:
				IMAGE_CHECK(!ImageDialogAccess::Draft(D).Images.GetCount());
				Fields(D, 32, 20, 0);
				ImageButton(ImageDialogAccess::Ok(D));
				IMAGE_CHECK(Detail::TFormTestAccess::ModalResult(D) == TModalResult::Accepted);
				break;
			default:
				throw std::logic_error("Unexpected image transaction continuation.");
		}
	};
	ImageEdit(F, "Images",
		[&](TImageListDialog& D)
		{
			Steps(D, 0);
		});
	const auto Accepted = F.Snapshot();
	const auto& N = Node(Accepted.GetDocument(), Id);
	IMAGE_CHECK(F.Session().GetUndoCount() == History + 1 && Access::PreviewMatchesSource(S));
	IMAGE_CHECK(std::get<std::int64_t>(Value(N, "SourceWidth")) == 32 && std::get<std::int64_t>(Value(N, "SourceHeight")) == 32 &&
		std::get<std::int64_t>(Value(N, "DisplayWidth")) == 20 && std::get<std::int64_t>(Value(N, "DisplayHeight")) == 20 &&
		std::get<std::int64_t>(Value(N, "ColorDepth")) == 16);
	IMAGE_CHECK(!std::get<TImageCollection>(Value(N, "Images")).GetCount() &&
		std::get<std::int64_t>(Value(Node(Accepted.GetDocument(), Action), "ImageIndex")) == -1);
	F.Click(K::Undo);
	IMAGE_CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
	F.Click(K::Redo);
	IMAGE_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	IMAGE_CHECK(!F.App.GetLastException() && !F.Questions);
	std::puts(
		"IMAGE_VARIANT_DESIGNER populated_nominal=1 clear_reprofile=1 six_fields_and_references=1 parent_private_until_OK=1 one_transaction=1 exact_undo_redo=1");
}
