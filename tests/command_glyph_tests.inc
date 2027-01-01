using namespace CommandGlyphOracle;

void CommandGlyphs()
{
	const auto Before = Access::Counts();
	{
		TUiContext Ui;
		auto Images = MakeComponent<TImageList>(TConstructionContext(Ui));
		std::size_t SourceBytes = 0, Frames = 0;
		for (const auto& Expected : ExpectedGlyphs)
		{
			const auto Count = Images->GetCount();
			const auto Index = Detail::AddCommandGlyph(*Images, Expected.Glyph);
			CHECK(Index == static_cast<int>(Count) && Images->GetCount() == Count + 1 &&
				ImageList_GetImageCount(Images->AcquireNativeView(TDpi(96)).GetHandle()) == static_cast<int>(Count + 1));
			CheckCommandGlyph(*Images, Index, Expected.File);
			const auto Sources = Images->GetImages();
			const auto& Asset = Sources.GetAsset(Index);
			SourceBytes += CheckCommandSources(Asset, Expected.File);
			Frames += Asset.GetVariantCount();
			CheckCommandGlyph(*Images, Index, Expected.File, TDpi(144));
			CheckCommandGlyph(*Images, Index, Expected.File, TDpi(192));
		}
		CheckScaledCommandGlyph(*Images, 0);
		std::printf(
			"STOCK_COMMAND_FRAMES roles=%zu frames=%zu source_plane_bytes=%zu source_planes_exact=1 dpi_96_144_192_exact=1 dpi_120_selected_24_rational=1\n",
			ExpectedGlyphs.size(), Frames, SourceBytes);
		const auto Count = Images->GetCount();
		const auto NativeView = Images->AcquireNativeView(TDpi(96));
		const auto Native = NativeView.GetHandle();
		CHECK(Images->GetImages().GetCount() == Count);
		const auto User = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS), Gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
		Access::Fail(Detail::TBarFault::ImageAdd);
		CHECK(NativeImageRefused(
			[&]
			{
				Detail::AddCommandGlyph(*Images, Detail::TCommandGlyph::Retry);
			}));
		CHECK(Images->GetCount() == Count && Images->AcquireNativeView(TDpi(96)).GetHandle() == Native &&
			ImageList_GetImageCount(Native) == static_cast<int>(Count));
		CHECK(GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS) == User && GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == Gdi);
		bool Done = false;
		{
			Detail::AddCommandGlyph(*Images, Detail::TCommandGlyph::Retry);
			Done = true;
		}
		CHECK(Done && Images->GetCount() == Count + 1);
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Detail::AddCommandGlyph(*Images, Detail::TCommandGlyph::Count);
			}));
		auto Wrong = MakeComponent<TImageList>(TConstructionContext(Ui), TPixelSize{ 8, 8 });
		CHECK(Throws<TImageError>(
			[&]
			{
				Detail::AddCommandGlyph(*Wrong, Detail::TCommandGlyph::New);
			}));
		CHECK(Wrong->GetCount() == 0);
		auto Profiled = MakeComponent<TImageList>(TConstructionContext(Ui), TPixelSize{ 32, 32 });
		CHECK(Detail::AddCommandGlyph(*Profiled, Detail::TCommandGlyph::New) == 0 && Profiled->GetSourceSize() == (TPixelSize{ 32, 32 }));
		CheckCommandGlyph(*Profiled, 0, "new.ico");
		auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
		Owner->Visible = false;
		constexpr std::array Roles{ Detail::TCommandGlyph::New, Detail::TCommandGlyph::Open, Detail::TCommandGlyph::Save };
		const auto Owned = Owner->GetComponentCount();
		const auto FactoryUser = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
		const auto FactoryGdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
		const auto Unchanged = [&]
		{
			CHECK(Owner->GetComponentCount() == Owned && !Owner->FindComponent("AtomicCommandImages"));
			CHECK(GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS) == FactoryUser &&
				GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == FactoryGdi);
		};
		const auto NativeBefore = Access::Counts();
		auto& Deferred = Detail::CreateCommandImages(*Owner, "DeferredCommandImages", Roles);
		CHECK(Deferred.GetCount() == Roles.size() && Access::Counts().ImagesCreated == NativeBefore.ImagesCreated);
		Access::FailAfter(Detail::TBarFault::ImageAdd, 2);
		CHECK(NativeImageRefused(
			[&]
			{
				Deferred.AcquireNativeView(TDpi(96));
			}));
		CHECK(Deferred.GetCount() == Roles.size() && Owner->FindComponent("DeferredCommandImages") == &Deferred);
		Owner->Erase(Deferred);
		Unchanged();
		bool FactoryDone = false;
		{
			TImageList* Created = nullptr;
			Created = &Detail::CreateCommandImages(*Owner, "AtomicCommandImages", Roles);
			CHECK(Created && Owner->FindComponent("AtomicCommandImages") == Created && Owner->GetComponentCount() == Owned + 1 &&
				Created->GetCount() == Roles.size());
			CheckCommandGlyph(*Created, 0, "new.ico");
			CheckCommandGlyph(*Created, 1, "open.ico");
			CheckCommandGlyph(*Created, 2, "save.ico");
			FactoryDone = true;
		}
		CHECK(FactoryDone);
	}
	const auto After = Access::Counts();
	CHECK(After.ImagesCreated - Before.ImagesCreated == After.ImagesDestroyed - Before.ImagesDestroyed);
	std::printf("7S_COMMAND_GLYPHS roles=%zu stored_pixels=exact alpha_mask=exact render_endpoints=exact retained_native_sources=1 failures=strong\n",
		ExpectedGlyphs.size());
}
