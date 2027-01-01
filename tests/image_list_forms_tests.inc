void LargeImageForm()
{
	TUiContext Ui;
	auto Photo = DclForm_LargePicture::Load(Ui);
	const auto Picture = GetFormComponent<TImage>(Photo.GetRoot(), "Photo").Get()->GetPicture();
	const auto& Entry = Picture.GetAsset(0).GetVariant(0);
	CHECK(Entry.GetWidth() == 2048 && Entry.GetHeight() == 2048);
	const auto Pixels = std::get<TBitmapImageView>(Entry.GetSource()).Pixels;
	CHECK(Pixels.size() == 2048 * 2048 * 3 && Pixels[1] == std::byte{ 1 } && Pixels.back() == std::byte{ 255 });
	const auto Source = DclForm_LargePicture::GetSource();
	CHECK(Source.Bytes.size() > TFormLimits{}.InputBytes);
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Source, GetBuiltinFormComponents()->GetCatalog());
		}));
	auto Loaded = DclForm_ManyImages::Load(Ui);
	const auto Images = GetFormComponent<TImageList>(Loaded.GetRoot(), "Icons").Get()->GetImages();
	CHECK(Images.GetCount() == 257 && Images.GetAsset(0) != Images.GetAsset(256));
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	const auto Split = PngFixtures::ManyChunks();
	const TImageCollection Chunked(std::array{ TImageAsset(TImageEntry(TPngImageView{ 16, 16, std::as_bytes(std::span(Split)) })) });
	GetFormComponent<TImage>(Photo.GetRoot(), "Photo").Get()->SetPicture(Chunked);
	auto Reopened = LoadForm(Ui, ReadForm(WriteForm(CaptureForm(Photo).GetDocument(), Catalog), Catalog));
	CHECK(GetFormComponent<TImage>(Reopened.GetRoot(), "Photo").Get()->GetPicture() == Chunked);
	const auto Saved = WriteForm(CaptureForm(Loaded).GetDocument(), Catalog);
	auto Copy = LoadForm(Ui, ReadForm(Saved, Catalog));
	CHECK(GetFormComponent<TImageList>(Copy.GetRoot(), "Icons").Get()->GetImages() == Images);
	const std::vector<TImageAsset> More(4097, Images.GetAsset(0));
	GetFormComponent<TImageList>(Loaded.GetRoot(), "Icons").Get()->SetImages(TImageCollection(More));
	const auto Large = CaptureForm(Loaded).GetDocument();
	CHECK(ReadForm(WriteForm(Large, Catalog), Catalog) == Large);

	auto& Icons = *GetFormComponent<TImageList>(Loaded.GetRoot(), "Icons").Get();
	Icons.SetImages({});
	Icons.SetSourceSize({ 320, 320 });
	Icons.SetDisplaySize({ 320, 320 });
	const std::vector<std::byte> Gray(320 * 320 * 3, std::byte{ 117 });
	Icons.AddAsset(TImageAsset(TImageEntry(TBitmapImageView{ 320, 320, TBitmapAlphaMode::Opaque, Gray, {} })));
	const auto Stored = CaptureForm(Loaded).GetDocument();
	auto Restored = LoadForm(Ui, ReadForm(WriteForm(Stored, Catalog), Catalog));
	auto& List = *GetFormComponent<TImageList>(Restored.GetRoot(), "Icons").Get();
	CHECK(List.GetImages() == Icons.GetImages() && List.GetSourceSize() == Icons.GetSourceSize() && List.GetDisplaySize() == Icons.GetDisplaySize());
	TPaintedMemoryDc Dc(480, 480);
	for (const auto Dpi : { TDpi(96), TDpi(144) })
	{
		const auto View = List.AcquireNativeView(Dpi);
		const auto Size = LogicalToPixels(List.GetDisplaySize(), Dpi);
		CHECK(View.GetPixelSize() == Size);
		Dc.Fill(0);
		CHECK(ImageList_Draw(View.GetHandle(), 0, Dc.Get(), 0, 0, ILD_NORMAL));
		CHECK(Dc.Pixel(Size.Width - 1, Size.Height - 1) == RGB(117, 117, 117));
	}
}

void FormIcon()
{
	TUiContext Ui;
	const TImageCollection Icon(std::array{ ImageFixture::Collection().GetAsset(0) });
	auto Source = ImageFixture::Document();
	auto& RootNode = Source.GetData().Nodes.front();
	RootNode.Properties.emplace_back("Icon", Icon);
	RootNode.Properties.emplace_back("Visible", false);
	auto Loaded = LoadForm(Ui, Source);
	auto& Form = Loaded.GetRoot();
	CHECK(Form.GetIcon() == Icon);
	const auto Captured = CaptureForm(Loaded).GetDocument();
	bool Written = false;
	for (const auto& P : Captured.GetData().Nodes.front().Properties)
		if (P.Name == "Icon")
			Written = std::get<TImageCollection>(P.Value) == Icon;
	CHECK(Written);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Form.SetIcon(ImageFixture::Collection());
		}));
	Form.Realize();
	const auto Window = Form.GetHandle();
	const auto Big = reinterpret_cast<HICON>(SendMessageW(Window, WM_GETICON, ICON_BIG, 0));
	const auto Small = reinterpret_cast<HICON>(SendMessageW(Window, WM_GETICON, ICON_SMALL, 0));
	CHECK(Big && Small && Big != Small);
	ICONINFO Info{};
	BITMAP Mask{};
	CHECK(GetIconInfo(Small, &Info) && GetObjectW(Info.hbmMask, sizeof(Mask), &Mask));
	if (Info.hbmMask)
		DeleteObject(Info.hbmMask);
	if (Info.hbmColor)
		DeleteObject(Info.hbmColor);
	CHECK(Mask.bmWidth == GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(Window)));
	Form.SetIcon({});
	const auto Fallback = reinterpret_cast<HICON>(SendMessageW(Window, WM_GETICON, ICON_BIG, 0));
	CHECK(Fallback && Fallback != Big && Form.GetIcon().GetCount() == 0);

	auto Dialog = MakeComponent<TForm>(TConstructionContext(Ui));
	Dialog->Name = "Dialog";
	Dialog->Visible = false;
	Dialog->SetBorderStyle(TFormBorderStyle::Dialog);
	Dialog->SetIcon(Icon);
	auto& Label = Dialog->Create<TLabel>();
	Label.Name = "Message";
	Label.Parent = Dialog.get();
	Label.SetGeometry(TChildGeometry{ { 0, 0 }, 120, 32 });
	CHECK(Label.BorderStyle == TStaticBorderStyle::None);
	Dialog->Realize();
	const auto Handle = Dialog->GetHandle();
	CHECK(GetWindowLongPtrW(Handle, GWL_EXSTYLE) & WS_EX_DLGMODALFRAME);
	CHECK(Dialog->GetIcon() == Icon && !SendMessageW(Handle, WM_GETICON, ICON_SMALL, 0));
	CHECK(!SendMessageW(Handle, WM_GETICON, ICON_SMALL2, 0) && !SendMessageW(Handle, WM_GETICON, ICON_BIG, 0));
	const auto Static = Label.GetHandle();
	RECT Plain{}, Single{}, Sunken{};
	CHECK(GetClientRect(Static, &Plain));
	Label.BorderStyle = TStaticBorderStyle::Single;
	CHECK((GetWindowLongPtrW(Static, GWL_STYLE) & WS_BORDER) && GetClientRect(Static, &Single) && Single.right < Plain.right);
	Label.BorderStyle = TStaticBorderStyle::Sunken;
	CHECK((GetWindowLongPtrW(Static, GWL_STYLE) & (WS_BORDER | SS_SUNKEN)) == SS_SUNKEN);
	CHECK((GetWindowLongPtrW(Static, GWL_EXSTYLE) & WS_EX_STATICEDGE) && GetClientRect(Static, &Sunken) && Sunken.right < Plain.right);
	const TFormClassCatalog Catalog(std::array{ &TForm::StaticClass(), &TLabel::StaticClass() });
	const auto Bytes = WriteForm(CaptureForm(*Dialog).GetDocument(), Catalog);
	auto Copy = LoadForm(Ui, ReadForm(Bytes, Catalog));
	Copy.GetRoot().Realize();
	auto& Copied = dynamic_cast<TLabel&>(Copy.GetRoot().GetComponent(0));
	CHECK(Copied.BorderStyle == TStaticBorderStyle::Sunken && (GetWindowLongPtrW(Copied.GetHandle(), GWL_EXSTYLE) & WS_EX_STATICEDGE));
	Label.BorderStyle = TStaticBorderStyle::None;
	RECT Cleared{};
	CHECK(Label.GetHandle() == Static && GetClientRect(Static, &Cleared) && EqualRect(&Plain, &Cleared));
}

void ImageLoading()
{
	const auto Before = Detail::TImageTestAccess::Counts();
	{
		TUiContext Ui;
		const auto Source = ImageFixture::Document();
		{
			auto Bank = MakeComponent<TImageList>(TConstructionContext(Ui));
			const auto Values = ImageFixture::Collection();
			Bank->SetImages(Values);
			const auto& Type = Bank->StaticClass();
			const auto NativeView = Bank->AcquireNativeView(TDpi(96));
			const auto Native = NativeView.GetHandle();
			const auto Factories = []
			{
				return Detail::TImageTestAccess::Counts().Resources[1].Created;
			};
			const auto ReadStart = Factories();
			const auto Read = std::get<TImageCollection>(Type.FindProperty("Images")->Get(*Bank));
			const auto ReadDecodes = Factories() - ReadStart;
			CHECK(ReadDecodes == 0 && Read == Values);
			const std::array Patch{ TPropertyAssignment{ "ColorDepth", std::int64_t{ 32 } } };
			const auto RuntimeStart = Factories();
			const auto Runtime = Type.PrepareEdit(*Bank, Patch);
			const auto RuntimeDecodes = Factories() - RuntimeStart;
			if (RuntimeDecodes > 6)
				std::printf("METADATA_BEFORE_DUPLICATE actual=%llu maximum=6\n", static_cast<unsigned long long>(RuntimeDecodes));
			CHECK(RuntimeDecodes <= 6 && !Runtime.HasChanges());
			const auto Prepared = Type.PreparePersistentValues(std::array{ TPropertyAssignment{ "Images", Values } });
			const auto PublicStart = Factories();
			const auto Public = Type.PreparePersistentPatch(Prepared.GetValues(), Patch);
			const auto PublicDecodes = Factories() - PublicStart;
			CHECK(PublicDecodes == 6 && std::get<TImageCollection>(Public.Get("Images")) == Values);
			std::vector<TPropertyAssignment> Invalid(Prepared.GetValues().begin(), Prepared.GetValues().end());
			const std::array<std::byte, 1> Bad{ std::byte{ 0 } };
			const TImageAsset InvalidAsset(TImageEntry(TPngImageView{ 16, 16, Bad }));
			for (auto& P : Invalid)
				if (P.Name == "Images")
					P.Value = TImageCollection(std::span(&InvalidAsset, 1));
			CHECK(Throws<TImageError>(
				[&]
				{
					Type.PreparePersistentPatch(Invalid, Patch);
				}));
			CHECK(Bank->GetImages() == Values && Bank->AcquireNativeView(TDpi(96)).GetHandle() == Native);
			std::printf(
				"METADATA_IMAGE_BEFORE read_decodes=%llu runtime_decodes=%llu runtime_bound=6 public_raw_decodes=%llu invalid_raw_refused=1 native_unchanged=1\n",
				static_cast<unsigned long long>(ReadDecodes), static_cast<unsigned long long>(RuntimeDecodes),
				static_cast<unsigned long long>(PublicDecodes));
		}
		{
			auto Bank = MakeComponent<TImageList>(TConstructionContext(Ui));
			const auto Existing = ImageFixture::Collection(), Variants = ImageFixture::VariantCollection();
			Bank->SetImages(Existing);
			const auto DirectBefore = Detail::TImageTestAccess::Counts().Resources[1].Created;
			CHECK(Bank->AddAsset(Variants.GetAsset(0)) == 3);
			const auto Direct = Detail::TImageTestAccess::Counts().Resources[1].Created - DirectBefore;
			CHECK(Direct <= 1);
			const TImageCollection Reordered(std::array{ Variants.GetAsset(0), Existing.GetAsset(0), Existing.GetAsset(1), Existing.GetAsset(2) });
			const auto WholeBefore = Detail::TImageTestAccess::Counts().Resources[1].Created;
			Bank->SetImages(Reordered);
			const auto Whole = Detail::TImageTestAccess::Counts().Resources[1].Created - WholeBefore;
			CHECK(Whole <= 4 && Bank->GetImages() == Reordered);
			std::printf("IMAGE_PREPARATION_REUSE direct_decodes=%llu whole_decodes=%llu direct_bound=1 whole_bound=4 prior_sources_preserved=1\n",
				static_cast<unsigned long long>(Direct), static_cast<unsigned long long>(Whole));
		}
		{
			const auto Assets = ImageFixture::VariantCollection();
			auto VariantSource = Source;
			for (auto& N : VariantSource.GetData().Nodes)
				if (N.Id == ImageFixture::Images)
					for (auto& P : N.Properties)
						if (P.Name == "Images")
							P.Value = Assets;
			auto VariantLoaded = LoadForm(Ui, VariantSource);
			auto Bank = VariantLoaded.GetReference<TImageList>(ImageFixture::Images);
			CHECK(Bank.Get()->GetImages() == Assets && Bank.Get()->GetCount() == 3);
			CHECK(CaptureForm(VariantLoaded).GetDocument() == VariantLoaded.GetSource());
			const auto PriorView = Bank.Get()->AcquireNativeView(TDpi(96));
			const auto Prior = PriorView.GetHandle();
			const auto& Multi = Assets.GetAsset(0);
			const std::array MissingNominal{ Multi.GetVariant(0), Multi.GetVariant(2) };
			CHECK(Throws<TImageError>(
				[&]
				{
					Bank.Get()->ReplaceAsset(0, TImageAsset(MissingNominal));
				}));
			CHECK(Bank.Get()->GetImages() == Assets && Bank.Get()->AcquireNativeView(TDpi(96)).GetHandle() == Prior);
			const std::array InvalidUnused{ Multi.GetVariant(1), TImageEntry(TPngImageView{ 32, 32, {} }) };
			CHECK(Throws<TImageError>(
				[&]
				{
					Bank.Get()->ReplaceAsset(0, TImageAsset(InvalidUnused));
				}));
			CHECK(Bank.Get()->GetImages() == Assets && Bank.Get()->AcquireNativeView(TDpi(96)).GetHandle() == Prior);
			Bank.Get()->ReplacePng(0, ImageFixture::Bytes(PngFixtures::Rgba));
			CHECK(Bank.Get()->GetImages().GetAsset(0).GetVariantCount() == 1);
			Bank.Get()->ReplaceAsset(0, Multi);
			CHECK(Bank.Get()->GetImages() == Assets);
			auto Empty = MakeComponent<TImageList>(TConstructionContext(Ui));
			CHECK(Empty->AddAsset(Multi) == 0 && Empty->GetImages().GetAsset(0) == Multi);
			std::puts(
				"IMAGE_VARIANT_RUNTIME load_capture=exact nominal_required=1 unselected_sources_validated=1 whole_asset_replacement=1 typed_asset_api=1");
		}
		{
			auto Empty = MakeComponent<TImageList>(TConstructionContext(Ui));
			const auto NativeView = Empty->AcquireNativeView(TDpi(96));
			const auto Native = NativeView.GetHandle();
			auto Profile = Empty->StaticClass().PrepareEdit(*Empty,
				std::array{ TPropertyAssignment{ "SourceWidth", std::int64_t{ 17 } }, TPropertyAssignment{ "SourceHeight", std::int64_t{ 19 } },
					TPropertyAssignment{ "DisplayWidth", std::int64_t{ 17 } }, TPropertyAssignment{ "DisplayHeight", std::int64_t{ 19 } },
					TPropertyAssignment{ "ColorDepth", std::int64_t{ 16 } } });
			CHECK(Empty->AcquireNativeView(TDpi(96)).GetHandle() == Native && Empty->GetSourceSize() == (TPixelSize{ 16, 16 }));
			Profile.Apply();
			CHECK(Profile.WasPublished() && Empty->GetSourceSize() == (TPixelSize{ 17, 19 }) && Empty->GetColorDepth() == TImageColorDepth::Color16);
			int Width = 0, Height = 0;
			CHECK(ImageList_GetIconSize(Empty->AcquireNativeView(TDpi(96)).GetHandle(), &Width, &Height) && Width == 17 && Height == 19);
			auto Noop = Empty->StaticClass().PrepareEdit(*Empty, std::array{ TPropertyAssignment{ "ColorDepth", std::int64_t{ 16 } } });
			CHECK(!Noop.HasChanges());
			Noop.Apply();
			CHECK(!Noop.WasPublished());
		}
		auto Loaded = LoadForm(Ui, Source);
		auto Images = Loaded.GetReference<TImageList>(ImageFixture::Images);
		auto Actions = Loaded.GetReference<TActionList>(ImageFixture::Actions);
		auto First = Loaded.GetReference<TAction>(ImageFixture::First);
		CHECK(Images && Images.Get()->GetCount() == 3 && Images.Get()->GetImages() == ImageFixture::Collection());
		CHECK(Actions.Get()->GetImages().GetIdentity() == Images.GetIdentity() && First.Get()->GetImageIndex() == 2);
		TCapturedForm Captured;
		try
		{
			Captured = CaptureForm(Loaded);
		}
		catch (const TFormCaptureError& Error)
		{
			const auto& D = Error.GetDiagnostic();
			std::fprintf(stderr, "IMAGE_CAPTURE_FAILURE code=%d phase=%d path=%s id=%s cause=%d", static_cast<int>(D.Code), static_cast<int>(D.Phase),
				D.Path.c_str(), D.ComponentId.c_str(), D.Cause != nullptr);
			std::fputc(10, stderr);
			if (D.Cause)
				try
				{
					std::rethrow_exception(D.Cause);
				}
				catch (const std::exception& Cause)
				{
					std::fprintf(stderr, "IMAGE_CAPTURE_CAUSE %s", Cause.what());
					std::fputc(10, stderr);
				}
			throw;
		}
		CHECK(Captured.GetDocument() == Loaded.GetSource());
		const auto HandleView = Images.Get()->AcquireNativeView(TDpi(96));
		const auto Handle = HandleView.GetHandle();
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				Images.Get()->Remove(0);
			}));
		CHECK(Images.Get()->AcquireNativeView(TDpi(96)).GetHandle() == Handle && Images.Get()->GetCount() == 3 && First.Get()->GetImageIndex() == 2);
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				First.Get()->SetImageIndex(3);
			}));
		CHECK(First.Get()->GetImageIndex() == 2);
		Actions.Get()->SetImages({});
		Images.Get()->Remove(0);
		CHECK(Images.Get()->GetCount() == 2 && First.Get()->GetImageIndex() == 2);
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				Actions.Get()->SetImages(Images);
			}));
		First.Get()->SetImageIndex(1);
		Actions.Get()->SetImages(Images);
		Loaded.GetRoot().Erase(*Images.Get());
		CHECK(!Images && !Actions.Get()->GetImages() && First.Get()->GetImageIndex() == 1);
		TFormLoadOptions Options;
		Options.Components = Dcl::GetBuiltinFormComponents();
		Options.Mode = TConstructionMode::Design();
		auto Design = LoadForm(Ui, Source, Options);
		auto DImages = Design.GetReference<TImageList>(ImageFixture::Images);
		auto DAction = Design.GetReference<TAction>(ImageFixture::First);
		unsigned Calls = 0;
		DAction.Get()->GetOnExecute().BindRuntime(Design.GetRoot(),
			[&](TComponent&)
			{
				++Calls;
			});
		CHECK(DImages.Get()->GetImages() == ImageFixture::Collection() && !DAction.Get()->Execute() && !Calls && !Design.GetRoot().HandleAllocated());
		CHECK(Throws<TFormCaptureError>(
			[&]
			{
				CaptureForm(Design);
			}));
		auto& Native = Loaded.GetRoot().Create<TImageList>();
		Native.SetName("NativeOnly");
		Native.AddBitmapResource(GetModuleHandleW(nullptr), L"BAR_TEST_BITMAP", TBitmapAlphaMode::Opaque);
		const auto NativeSource = Native.GetImages();
		CHECK(NativeSource.GetCount() == 1 && NativeSource.GetAsset(0).GetVariant(0).GetKind() == TImageKind::Bitmap);
		const auto NativeCapture = CaptureForm(Loaded);
		bool FoundNative = false;
		for (const auto& Node : NativeCapture.GetDocument().GetData().Nodes)
			if (Node.Name == "NativeOnly")
			{
				for (const auto& Property : Node.Properties)
					if (Property.Name == "Images")
					{
						CHECK(std::get<TImageCollection>(Property.Value) == NativeSource);
						FoundNative = true;
					}
			}
		CHECK(FoundNative);
		Loaded.GetRoot().Erase(Native);
		auto& Raw = Loaded.GetRoot().Create<TImageList>();
		Raw.SetImages(ImageFixture::Collection());
		const auto RawView = Raw.AcquireNativeView(TDpi(96));
		CHECK(ImageList_Remove(RawView.GetHandle(), 0));
		try
		{
			CaptureForm(Loaded);
			CHECK(false);
		}
		catch (const TFormCaptureError& Error)
		{
			CHECK(Error.GetDiagnostic().Path.ends_with("/Images") && Error.GetDiagnostic().Cause);
			try
			{
				std::rethrow_exception(Error.GetDiagnostic().Cause);
			}
			catch (const TImageError& Cause)
			{
				CHECK(Cause.GetCode() == TImageErrorCode::NativeProjectionFailed);
			}
		}
		Loaded.GetRoot().Erase(Raw);
		for (const auto Depth : { 16, 24, 32 })
		{
			auto NativeDocument = ImageFixture::Document();
			for (auto& Node : NativeDocument.GetData().Nodes)
				if (Node.Id == ImageFixture::Images)
				{
					Node.Properties.front().Value = ImageFixture::NativeCollection();
					Node.Properties.emplace_back("ColorDepth", std::int64_t{ Depth });
				}
			auto NativeLoaded = LoadForm(Ui, NativeDocument);
			const auto NativeRoundtrip = CaptureForm(NativeLoaded);
			CHECK(NativeRoundtrip.GetDocument() == NativeLoaded.GetSource());
			const auto Text = WriteForm(NativeRoundtrip.GetDocument(), ImageFixture::Catalog());
			auto Reopened = LoadForm(Ui, ReadForm(Text, ImageFixture::Catalog()));
			CHECK(Reopened.GetReference<TImageList>(ImageFixture::Images).Get()->GetImages() == ImageFixture::NativeCollection());
		}
		TLoadCoordinator Load(Ui);
		auto Pending = MakeComponent<TImageList>(Load.GetConstructionContext());
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Pending->AddPng(ImageFixture::Bytes(PngFixtures::Rgba));
			}));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Pending->ReplacePng(0, ImageFixture::Bytes(PngFixtures::Rgba));
			}));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Pending->Remove(0);
			}));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Pending->Move(0, 0);
			}));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Pending->SetImages({});
			}));
		Load.Commit();
		Pending->SetImages(ImageFixture::Collection());
		CHECK(Pending->GetCount() == 3);
	}
	const auto After = Detail::TImageTestAccess::Counts();
	for (std::size_t I = 0; I < Before.Resources.size(); ++I)
		CHECK(After.Resources[I].Created - Before.Resources[I].Created == After.Resources[I].Released - Before.Resources[I].Released);
}
