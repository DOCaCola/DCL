std::function<void(TForm&)> IconFrameActor;

void IconFrameOpened(TForm& Form)
{
	TModalCompletion Completion(Form);
	const auto Actor = IconFrameActor;
	Actor(Form);
}

void IconFrameTool(TForm& Form, std::size_t Index)
{
	auto& Bar = static_cast<TToolBar&>(*Form.FindComponent("IconFrameTools"));
	const auto R = Bar.GetItemRect(Index).value();
	const auto Point = MAKELPARAM(R.Left + R.Width / 2, R.Top + R.Height / 2);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, Point);
}

void IconFrameSelect(TForm& Form, std::span<const int> Rows)
{
	auto& List = static_cast<TListView&>(*Form.FindComponent("IconFrameList"));
	bool Control = false;
	for (const auto Row : Rows)
	{
		TScopedKeyboardState Keyboard;
		auto Keys = ReadKeyboardTable();
		Keys[VK_CONTROL] = Control ? 0x80 : 0;
		Keys[VK_SHIFT] = 0;
		Keyboard.Set(Keys);
		const auto Key = List.GetItems().Get(static_cast<std::size_t>(Row)).Key;
		List.EnsureVisible(Key);
		const auto R = List.GetItemRect(Key).value();
		const auto Point = MAKELPARAM(R.Left + 20, R.Top + R.Height / 2);
		const WPARAM Modifiers = Control ? MK_CONTROL : 0;
		IMAGE_CHECK(PostMessageW(List.GetHandle(), WM_LBUTTONUP, Modifiers, Point));
		NativeSendMessage(List.GetHandle(), WM_LBUTTONDOWN, Modifiers | MK_LBUTTON, Point);
		MSG Up{};
		if (PeekMessageW(&Up, List.GetHandle(), WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE))
			DispatchMessageW(&Up);
		IMAGE_CHECK(!GetCapture());
		Control = true;
	}
}

void ImageIconFrameSelection()
{
	namespace I = ImageFileFixtures;
	TFixture F;
	const auto Path = Directory / L"image-frame-choice.ico";
	const auto Write = [&](const I::TBytes& Bytes)
	{
		std::ofstream File(Path, std::ios::binary);
		File.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
	};
	const auto Before = Detail::TImageTestAccess::Counts();
	auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(F.Ui));
	TImageListDialogOptions Options;
	Options.ProfileEditable = true;
	const auto Inspect = [&](TForm& Form, std::wstring_view Text)
	{
		IMAGE_CHECK(!IsWindowVisible(Form.GetHandle()));
		auto& Status = static_cast<TLabel&>(*Form.FindComponent("IconFrameStatus"));
		auto& Indicator = static_cast<TLabel&>(*Form.FindComponent("IconFramePage"));
		IMAGE_CHECK(Indicator.GetCaption().find(Text) != std::wstring_view::npos);
		return std::wstring(Status.GetCaption());
	};
	const auto Import = [&](const std::function<void(TForm&)>& Actor)
	{
		IconFrameActor = Actor;
		ImageDialogAccess::IconFramesOpened(IconFrameOpened);
		ImageDialogAccess::Import(*Dialog, Path);
		ImageDialogAccess::IconFramesOpened(nullptr);
		IconFrameActor = {};
	};
	ImageDialogActor = [&](TImageListDialog& D)
	{
		const std::array Frames{ I::TFrame{ 16, 16, 24, I::Dib(16, 16, 24, true) }, I::TFrame{ 16, 16, 32, I::Dib(16, 16, 32, true) },
			I::TFrame{ 32, 32, 24, I::Dib(32, 32, 24, true) } };
		Write(I::Icon(Frames));
		Import(
			[&](TForm& Form)
			{
				Inspect(Form, L"2 selected out of 3");
				auto& List = static_cast<TListView&>(*Form.FindComponent("IconFrameList"));
				IMAGE_CHECK(List.GetCurrentSelection().Keys == std::vector<std::string>({ "1", "2" }));
				IconFrameSelect(Form, std::array{ 0, 1 });
				IMAGE_CHECK(Inspect(Form, L"2 selected out of 3").find(L"Duplicate size 16") != std::wstring::npos);
				IMAGE_CHECK(!static_cast<TButton&>(*Form.FindComponent("IconFramesOK")).GetEnabled());
				IconFrameSelect(Form, std::array{ 0, 2 });
				IMAGE_CHECK(static_cast<TButton&>(*Form.FindComponent("IconFramesOK")).GetEnabled());
				ImageButton(static_cast<TButton&>(*Form.FindComponent("IconFramesOK")));
			});
		IMAGE_CHECK(!ImageDialogAccess::Error(D));
		const auto Imported = ImageDialogAccess::Draft(D);
		IMAGE_CHECK(Imported.Images.GetCount() == 1 && Imported.Images.GetAsset(0).GetVariantCount() == 2);
		IMAGE_CHECK(std::get<TColorIconView>(Imported.Images.GetAsset(0).GetVariant(0).GetSource()).Format == TImagePixelFormat::Bgr24);
		const auto History = ImageDialogAccess::HistoryPosition(D);
		Import(
			[&](TForm& Form)
			{
				Inspect(Form, L"2 selected");
				ImageButton(static_cast<TButton&>(*Form.FindComponent("IconFramesCancel")));
			});
		IMAGE_CHECK(ImageDialogAccess::Draft(D) == Imported && ImageDialogAccess::HistoryPosition(D) == History);
		Write(I::RepeatedIcon(4097));
		Import(
			[&](TForm& Form)
			{
				Inspect(Form, L"Page 1 of 2; 1 selected out of 4097");
				IconFrameTool(Form, 1);
				Inspect(Form, L"Page 2 of 2");
				auto& List = static_cast<TListView&>(*Form.FindComponent("IconFrameList"));
				IMAGE_CHECK(List.GetItems().GetCount() == 1);
				IconFrameSelect(Form, std::array{ 0 });
				IMAGE_CHECK(Inspect(Form, L"2 selected").find(L"Duplicate") != std::wstring::npos);
				IconFrameTool(Form, 0);
				IMAGE_CHECK(List.GetCurrentSelection().Keys == std::vector<std::string>({ "0" }));
				IconFrameTool(Form, 1);
				IconFrameTool(Form, 2);
				Inspect(Form, L"1 selected");
				IMAGE_CHECK(List.GetCurrentSelection().Keys.empty());
				IconFrameTool(Form, 3);
				Inspect(Form, L"0 selected");
				IconFrameSelect(Form, std::array{ 0 });
				IMAGE_CHECK(List.GetCurrentSelection().Keys == std::vector<std::string>({ "4096" }));
				ImageButton(static_cast<TButton&>(*Form.FindComponent("IconFramesOK")));
			});
		IMAGE_CHECK(!ImageDialogAccess::Error(D) && ImageDialogAccess::Draft(D).Images.GetCount() == 2);
		const auto BadPng = std::span(reinterpret_cast<const std::byte*>(PngFixtures::BadStream.data()), PngFixtures::BadStream.size());
		const std::array SelectedOnly{ I::TFrame{ 16, 16, 24, I::Dib(16, 16, 24, true) }, I::TFrame{ 16, 16, 32, { BadPng.begin(), BadPng.end() } } };
		Write(I::Icon(SelectedOnly));
		Import(
			[&](TForm& Form)
			{
				Inspect(Form, L"1 selected out of 2");
				IconFrameSelect(Form, std::array{ 0 });
				ImageButton(static_cast<TButton&>(*Form.FindComponent("IconFramesOK")));
			});
		IMAGE_CHECK(!ImageDialogAccess::Error(D) && ImageDialogAccess::Draft(D).Images.GetCount() == 3);
		const std::array Mixed{ Frames[0], Frames[1], I::TFrame{ 32, 16, 24, I::Dib(32, 16, 24, true) } };
		Write(I::Icon(Mixed));
		Import(
			[&](TForm& Form)
			{
				IMAGE_CHECK(Inspect(Form, L"2 selected out of 3").find(L"Different aspects") != std::wstring::npos);
				IMAGE_CHECK(!static_cast<TButton&>(*Form.FindComponent("IconFramesOK")).GetEnabled());
				ImageButton(static_cast<TButton&>(*Form.FindComponent("IconFramesCancel")));
			});
		Write(I::Bitmap(16, 16, 32));
		ImageDialogAccess::ImportAlpha(D).SetSelectedIndex(1);
		ImageDialogAccess::Import(D, Path, true);
		IMAGE_CHECK(!ImageDialogAccess::Error(D));
		IMAGE_CHECK(
			std::get<TBitmapImageView>(ImageDialogAccess::Draft(D).Images.GetAsset(2).GetVariant(0).GetSource()).Alpha == TBitmapAlphaMode::Straight);
		ImageDialogAccess::ImportAlpha(D).SetSelectedIndex(0);
		std::vector<I::TFrame> Many;
		for (int Size = 1; Size <= 17; ++Size)
			Many.push_back({ Size, Size, 24, I::Dib(Size, Size, 24, true) });
		Write(I::Icon(Many));
		ImageDialogAccess::Import(D, Path);
		const auto BeforeFailure = ImageDialogAccess::Draft(D);
		IMAGE_CHECK(!ImageDialogAccess::Error(D) && BeforeFailure.Images.GetCount() == 4 && BeforeFailure.Images.GetAsset(3).GetVariantCount() == 17);
		const auto StableHistory = ImageDialogAccess::HistoryPosition(D);
		std::array<HIMAGELIST, 4> StableViews{};
		for (std::size_t I = 0; I < 4; ++I)
			StableViews[I] = ImageDialogAccess::PreviewView(D, I)->GetHandle();
		auto Late = I::Icon(Frames);
		Late.pop_back();
		Write(Late);
		ImageDialogAccess::Import(D, Path);
		IMAGE_CHECK(
			ImageDialogAccess::Error(D) && ImageDialogAccess::Draft(D) == BeforeFailure && ImageDialogAccess::HistoryPosition(D) == StableHistory);
		Write(I::Bitmap(16, 16, 24));
		{
			struct TReset
			{
				~TReset()
				{
					Detail::TBarTestAccess::Fail(Detail::TBarFault::None);
				}
			} Reset;
			Detail::TBarTestAccess::FailAfter(Detail::TBarFault::ImageCreate, 0);
			ImageDialogAccess::Import(D, Path);
		}
		bool Native = false;
		try
		{
			if (const auto Error = ImageDialogAccess::Error(D))
				std::rethrow_exception(Error);
		}
		catch (const TImageError& E)
		{
			Native = E.GetCode() == TImageErrorCode::NativeProjectionFailed;
		}
		IMAGE_CHECK(Native && ImageDialogAccess::Draft(D) == BeforeFailure && ImageDialogAccess::HistoryPosition(D) == StableHistory);
		for (std::size_t I = 0; I < 4; ++I)
			IMAGE_CHECK(ImageDialogAccess::PreviewView(D, I)->GetHandle() == StableViews[I]);
		Write(I::RepeatedIcon(65535));
		const auto Start = std::chrono::steady_clock::now();
		Import(
			[&](TForm& Form)
			{
				const auto Seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
				std::printf("ICON_DIRECTORY_MAX entries=65535 first_page=4096 seconds=%.6f bound=10.000\n", Seconds);
				if (Seconds > 10.0)
				{
					std::puts("TIMING_STOP icon_directory_max");
					IMAGE_CHECK(false);
				}
				Inspect(Form, L"Page 1 of 16; 1 selected out of 65535");
				IMAGE_CHECK(static_cast<TListView&>(*Form.FindComponent("IconFrameList")).GetItems().GetCount() == 4096);
				ImageButton(static_cast<TButton&>(*Form.FindComponent("IconFramesCancel")));
			});
		IMAGE_CHECK(ImageDialogAccess::Draft(D) == BeforeFailure);
		ImageButton(ImageDialogAccess::Cancel(D));
	};
	ImageDialogAccess::Opened(ImageOpened);
	const auto Result = Dialog->Execute(*F.Shell, Options, SW_HIDE);
	ImageDialogAccess::Opened(nullptr);
	ImageDialogActor = {};
	ImageDialogAccess::IconFramesOpened(nullptr);
	IconFrameActor = {};
	IMAGE_CHECK(Result.Result == TModalResult::Cancelled && !F.App.GetLastException());
	Dialog.reset();
	const auto After = Detail::TImageTestAccess::Counts();
	for (std::size_t I = 0; I < Before.Resources.size(); ++I)
		IMAGE_CHECK(After.Resources[I].Created - Before.Resources[I].Created == After.Resources[I].Released - Before.Resources[I].Released);
	std::puts(
		"ICON_FRAME_SELECTION defaults=1 duplicate_refusal=1 changed=1 cancel=1 paging_4097=1 global_recommended=1 distinct_sizes_17=1 maximum_65535=1 selected_decode_only=1 alpha_explicit=1 atomic_refusal=1");
}

void ImageIconFrameStaleParent()
{
	for (const bool Variant : { false, true })
	{
		namespace I = ImageFileFixtures;
		TFixture F;
		bool Valid = true;
		const auto Path = Directory / L"stale-parent-icon.ico";
		const auto Bytes = I::RepeatedIcon(2);
		{
			std::ofstream File(Path, std::ios::binary);
			File.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
		}
		auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(F.Ui));
		TImageListDialogOptions Options;
		Options.Current = [&]
		{
			return Valid;
		};
		Options.Images = ImageFixture::Collection();
		Options.SelectedIndex = 0;
		ImageDialogActor = [&](TImageListDialog& D)
		{
			const auto Before = ImageDialogAccess::Draft(D);
			const auto History = ImageDialogAccess::HistoryPosition(D);
			IconFrameActor = [&](TForm& Form)
			{
				Valid = false;
				IconFrameTool(Form, 3);
			};
			ImageDialogAccess::IconFramesOpened(IconFrameOpened);
			if (Variant)
				ImageDialogAccess::ImportVariant(D, Path);
			else
				ImageDialogAccess::Import(D, Path);
			ImageDialogAccess::IconFramesOpened(nullptr);
			IconFrameActor = {};
			IMAGE_CHECK(ImageDialogAccess::Draft(D) == Before && ImageDialogAccess::HistoryPosition(D) == History);
		};
		ImageDialogAccess::Opened(ImageOpened);
		const auto Result = Dialog->Execute(*F.Shell, Options, SW_HIDE);
		ImageDialogAccess::Opened(nullptr);
		ImageDialogActor = {};
		ImageDialogAccess::IconFramesOpened(nullptr);
		IconFrameActor = {};
		IMAGE_CHECK(Result.Result == TModalResult::Aborted && !F.App.GetLastException());
		std::filesystem::remove(Path);
		std::printf(
			"ICON_FRAME_STALE_PARENT child_then_parent_abort=1 draft_history_unchanged=1 application_error=0 variant_route=%u\n", Variant ? 1u : 0u);
	}
}
