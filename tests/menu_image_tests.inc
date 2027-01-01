void MenuImages(TFixture& F)
{
	std::vector<std::byte> Bgr(256 * 3), ZeroAlpha(256 * 4), Straight(256 * 4), Premul(256 * 4);
	const std::array<DWORD, 4> Colors{ 0x00173565, 0x00d19f47, 0, 0x004335ad };
	const std::array<DWORD, 4> Alphas{ 0xff653515, 0x80ad255b, 0x005b3511, 0x404785c9 };
	const std::array<DWORD, 4> Premultiplied{ 0xff653515, 0xfe7f7f7f, 0, 0x40122132 };
	std::array<std::byte, 32> And, Xor, AlphaMask;
	And.fill(std::byte{ 0x33 });
	Xor.fill(std::byte{ 0x55 });
	AlphaMask.fill(std::byte{ 0x11 });
	for (unsigned I = 0; I < 256; ++I)
		for (unsigned C = 0; C < 4; ++C)
		{
			if (C < 3)
				Bgr[I * 3 + C] = static_cast<std::byte>(Colors[I % 4] >> (C * 8));
			ZeroAlpha[I * 4 + C] = static_cast<std::byte>(Colors[I % 4] >> (C * 8));
			Straight[I * 4 + C] = static_cast<std::byte>(Alphas[I % 4] >> (C * 8));
			Premul[I * 4 + C] = static_cast<std::byte>(Premultiplied[I % 4] >> (C * 8));
		}
	using TFour = std::array<DWORD, 4>;
	constexpr TFour Mono{ 0xff000000, 0xffffffff, 0, 0 }, Color16{ 0xff103163, 0xffd69c42, 0, 0 }, ColorFull{ 0xff173565, 0xffd19f47, 0, 0 };
	constexpr TFour Alpha16{ 0xff633110, 0xffad215a, 0, 0 }, Alpha24{ 0xff653515, 0xffad255b, 0, 0 }, Alpha32{ 0xff653515, 0x8057132e, 0, 0 };

	struct TCase
	{
		TImageEntry Source;
		TFour Bits16, Bits24, Bits32;
	};

	const std::array Cases{ TCase{ TImageEntry(TMonochromeIconView{ 16, 16, And, Xor }), Mono, Mono, Mono },
		TCase{ TImageEntry(TColorIconView{ 16, 16, TImagePixelFormat::Bgr24, Bgr, And }), Color16, ColorFull, ColorFull },
		TCase{ TImageEntry(TColorIconView{ 16, 16, TImagePixelFormat::Bgra32, ZeroAlpha, And }), Color16, ColorFull, ColorFull },
		TCase{ TImageEntry(TColorIconView{ 16, 16, TImagePixelFormat::Bgra32, Straight, AlphaMask }), Alpha16, Alpha24, Alpha32 },
		TCase{
			TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Bgr, std::span<const std::byte>(And) }), Color16, ColorFull, ColorFull },
		TCase{ TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, Straight, std::span<const std::byte>(AlphaMask) }), Alpha16, Alpha24,
			Alpha32 },
		TCase{ TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Premultiplied, Premul, std::span<const std::byte>(AlphaMask) }),
			{ 0xff633110, 0xff7b7b7b, 0, 0 }, { 0xff653515, 0xff7f7f7f, 0, 0 }, { 0xff653515, 0xfe7f7f7f, 0, 0 } },
		TCase{ ImageFixture::Entry(ImageFixture::Bytes(PngFixtures::Rgba)), { 0, 0xff316b73, 0xff5a73ad, 0 }, { 0, 0xff366872, 0xff5b75af, 0 },
			{ 0, 0x801b3439, 0xff5b75af, 0x4020213b } },
		TCase{ TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Bgr, std::nullopt }),
			{ 0xff103163, 0xffd69c42, 0xff000000, 0xff4231ad }, { 0xff173565, 0xffd19f47, 0xff000000, 0xff4335ad },
			{ 0xff173565, 0xffd19f47, 0xff000000, 0xff4335ad } } };
	const auto Refresh = [&]
	{
		SendMessageW(F.Form->GetHandle(), WM_INITMENU, reinterpret_cast<WPARAM>(F.Menu.GetHandle()), 0);
	};
	const auto Bitmap = [&]
	{
		MENUITEMINFOW Info{};
		Info.cbSize = sizeof(Info);
		Info.fMask = MIIM_BITMAP | MIIM_FTYPE | MIIM_STATE | MIIM_CHECKMARKS;
		CHECK(GetMenuItemInfoW(GetSubMenu(F.Menu.GetHandle(), 0), 0, TRUE, &Info));
		CHECK(!(Info.fType & MFT_OWNERDRAW));
		return Info;
	};
	const auto Size = LogicalToPixels(TLogicalSize{ 16, 16 }, *F.Form->GetWindowDpi());
	const auto ExpectedRow = [&](const TCase& Case, TImageColorDepth Depth)
	{
		if (Size.Width == 16)
			return Depth == TImageColorDepth::Color16 ? Case.Bits16 : Depth == TImageColorDepth::Color24 ? Case.Bits24 : Case.Bits32;
		const auto Raster = Detail::TImageTestAccess::Project(Case.Source, Size, TImageColorDepth::Color32);
		TFour Result{};
		for (unsigned X = 0; X < Result.size(); ++X)
		{
			const auto* Pixel = Raster.Pixels.data() + X * 4;
			const auto Alpha = std::to_integer<unsigned>(Pixel[3]);
			if (Depth != TImageColorDepth::Color32 && Alpha < 128)
				continue;
			Result[X] = (Depth == TImageColorDepth::Color32 ? Alpha : 255u) << 24;
			for (unsigned C = 0; C < 3; ++C)
			{
				auto Value = std::to_integer<unsigned>(Pixel[C]);
				if (Depth == TImageColorDepth::Color16)
					Value = (Value & 0xf8u) | (Value >> 5);
				if (Depth == TImageColorDepth::Color32)
					Value = (Value * Alpha + 128) / 255;
				Result[X] |= Value << (8 * C);
			}
		}
		return Result;
	};
	const auto Pixels = [&](const TFour& Expected)
	{
		const auto Info = Bitmap();
		CHECK(Info.hbmpItem && Info.hbmpItem != HBMMENU_CALLBACK);
		DIBSECTION Data{};
		CHECK(GetObjectW(Info.hbmpItem, sizeof(Data), &Data) == sizeof(Data));
		CHECK(Data.dsBm.bmWidth == Size.Width && Data.dsBm.bmHeight == Size.Height && Data.dsBm.bmBitsPixel == 32 &&
			Data.dsBmih.biCompression == BI_RGB);
		// GetObject reports a positive height here; compare every row with native top-down readback.
		struct TReadDc
		{
			HDC Handle;
			~TReadDc()
			{
				if (Handle)
					CHECK(DeleteDC(Handle));
			}
		} Dc{ CreateCompatibleDC(nullptr) };
		CHECK(Dc.Handle);
		BITMAPINFO Format{};
		Format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		Format.bmiHeader.biWidth = Size.Width;
		Format.bmiHeader.biHeight = -Size.Height;
		Format.bmiHeader.biPlanes = 1;
		Format.bmiHeader.biBitCount = 32;
		std::vector<DWORD> TopDown(static_cast<std::size_t>(Size.Width) * Size.Height);
		CHECK(GetDIBits(Dc.Handle, Info.hbmpItem, 0, Size.Height, TopDown.data(), &Format, DIB_RGB_COLORS) == Size.Height);
		CHECK(std::equal(TopDown.begin(), TopDown.end(), static_cast<const DWORD*>(Data.dsBm.bmBits)));
		for (unsigned X = 0; X < 4; ++X)
		{
			const auto Actual = static_cast<const DWORD*>(Data.dsBm.bmBits)[X];
			if (Actual != Expected[X])
				std::fprintf(stderr, "MENU_IMAGE_PIXEL x=%u actual=%08lx expected=%08lx\n", X, Actual, Expected[X]);
			CHECK(Actual == Expected[X]);
		}
		return Info.hbmpItem;
	};
	for (const auto Depth : { TImageColorDepth::Color16, TImageColorDepth::Color24, TImageColorDepth::Color32 })
	{
		auto& Images = F.Form->Create<TImageList>((TPixelSize{ 16, 16 }), Depth);
		Images.SetImages(SingleVariantImages(std::span(&Cases.front().Source, 1)));
		const auto BeforeMenu = F.Menu.GetHandle();
		{
			auto W = F.List.StaticClass().PrepareEdit(F.List, std::array{ TPropertyAssignment{ "Images", TComponentRef<TComponent>(Images) } });
			CHECK(!F.List.GetImages() && F.Menu.GetHandle() == BeforeMenu);
			W.Apply();
			CHECK(W.WasPublished());
		}
		CHECK(F.List.GetImages().Get() == &Images);

		F.Action.SetImageIndex(0);
		{
			const auto Original = Images.GetImages();
			const auto NativeView = Images.AcquireNativeView(TDpi(96));
			const auto Native = NativeView.GetHandle();
			const TPropertyAssignment Patch{ "Images", SingleVariantImages(std::span(&Cases[1].Source, 1)) };

			{
				auto W = Images.StaticClass().PrepareEdit(Images, std::span(&Patch, 1));
				CHECK(Images.AcquireNativeView(TDpi(96)).GetHandle() == Native && Images.GetImages() == Original);
				W.Apply();
				CHECK(W.WasPublished() && Images.GetImages() == std::get<TImageCollection>(Patch.Value));
			}

			Images.SetImages(Original);
			const auto RestoredNativeView = Images.AcquireNativeView(TDpi(96));
			const auto RestoredNative = RestoredNativeView.GetHandle();
			const auto RestoredMenu = F.Menu.GetHandle();
			for (const auto Fault : { Detail::TBarFault::ImageCreate, Detail::TBarFault::ImageAdd })
			{
				Detail::TBarTestAccess::Fail(Fault);
				CHECK(NativeImageRefused(
					[&]
					{
						Images.StaticClass().PrepareEdit(Images, std::span(&Patch, 1));
					}));
				CHECK(Images.GetImages() == Original && Images.AcquireNativeView(TDpi(96)).GetHandle() == RestoredNative &&
					F.Menu.GetHandle() == RestoredMenu);
			}
			auto Stale = Images.StaticClass().PrepareEdit(Images, std::span(&Patch, 1));
			F.Action.SetImageIndex(-1);
			CHECK(Throws<std::logic_error>(
					  [&]
					  {
						  Stale.Apply();
					  }) &&
				!Stale.WasPublished() && Images.GetImages() == Original);
			F.Action.SetImageIndex(0);
			auto SourceStale = Images.StaticClass().PrepareEdit(Images, std::span(&Patch, 1));
			Images.ReplaceImage(0, Cases[2].Source);
			const auto NewSource = Images.GetImages();
			CHECK(Throws<std::logic_error>(
					  [&]
					  {
						  SourceStale.Apply();
					  }) &&
				!SourceStale.WasPublished() && Images.GetImages() == NewSource);
			Images.SetImages(Original);
		}
		HBITMAP Previous = nullptr;
		for (const auto& Case : Cases)
		{
			const auto Before = Images.GetImages();
			const auto BeforeUpdates = F.Updates, BeforeCalls = F.Calls;
			auto W = Images.StaticClass().PrepareEdit(
				Images, std::array{ TPropertyAssignment{ "Images", SingleVariantImages(std::span(&Case.Source, 1)) } });
			CHECK(Images.GetImages() == Before);
			W.Apply();
			CHECK(W.WasPublished() == (Before.GetAsset(0).GetVariant(0) != Case.Source));
			const auto Completed = Detail::TCommandTestAccess::ObservePending(*F.Form);
			const auto Menu = F.Menu.GetHandle();
			const auto Expected = ExpectedRow(Case, Depth);
			const bool Canonical = Images.GetImages().GetAsset(0).GetVariant(0) == Case.Source;
			std::printf(
				"MENU_IMAGE_APPLY depth=%u case=%zu published=%d canonical=%d revision=%llu epoch=%llu pending=%d failed=%d menu=%p bitmap=%p updates_before=%u updates_after=%u calls_before=%u calls_after=%u%c",
				static_cast<unsigned>(Depth), static_cast<std::size_t>(&Case - Cases.data()), W.WasPublished(), Canonical,
				static_cast<unsigned long long>(Completed.Revision), static_cast<unsigned long long>(Completed.Epoch), Completed.Pending,
				Completed.Failed, Menu, Bitmap().hbmpItem, BeforeUpdates, F.Updates, BeforeCalls, F.Calls, 10);
			CHECK(Canonical && !Completed.Pending && !Completed.Failed);
			CHECK(F.Updates == BeforeUpdates && F.Calls == BeforeCalls);
			const auto Current = Pixels(Expected);
			if (Previous && Previous != Current)
			{
				BITMAP Old{};
				CHECK(!GetObjectW(Previous, sizeof(Old), &Old));
			}
			Previous = Current;
			const auto QuietBefore = Detail::TCommandTestAccess::MenuPresentations();
			Refresh();
			const auto QuietAfter = Detail::TCommandTestAccess::MenuPresentations();
			const auto Refreshed = Detail::TCommandTestAccess::ObservePending(*F.Form);
			const auto RefreshedBitmap = Pixels(Expected);
			std::printf(
				"MENU_IMAGE_REFRESH depth=%u case=%zu menu_before=%p menu_after=%p bitmap_before=%p bitmap_after=%p pending=%d failed=%d writes=%llu frames=%llu draws=%llu%c",
				static_cast<unsigned>(Depth), static_cast<std::size_t>(&Case - Cases.data()), Menu, F.Menu.GetHandle(), Current, RefreshedBitmap,
				Refreshed.Pending, Refreshed.Failed, static_cast<unsigned long long>(QuietAfter.Writes - QuietBefore.Writes),
				static_cast<unsigned long long>(QuietAfter.Frames - QuietBefore.Frames),
				static_cast<unsigned long long>(QuietAfter.Draws - QuietBefore.Draws), 10);
			CHECK(!Refreshed.Pending && !Refreshed.Failed && F.Menu.GetHandle() == Menu && RefreshedBitmap == Current);
			CHECK(QuietAfter.Writes == QuietBefore.Writes && QuietAfter.Frames == QuietBefore.Frames && QuietAfter.Draws == QuietBefore.Draws);
			F.Action.Enabled = false;
			F.Action.Checked = true;
			Refresh();
			CHECK(Bitmap().fState & MFS_DISABLED);
			CHECK(Bitmap().fState & MFS_CHECKED);
			const auto Disabled = Bitmap();
			CHECK(Disabled.hbmpItem && Disabled.hbmpChecked == Disabled.hbmpItem);
			DIBSECTION Data{};
			CHECK(GetObjectW(Disabled.hbmpItem, sizeof(Data), &Data) == sizeof(Data));
			const auto* Bits = static_cast<const DWORD*>(Data.dsBm.bmBits);
			CHECK((Bits[0] >> 24) == 255);
			const auto Center = Bits[Data.dsBm.bmWidth + 2];
			CHECK(GetRValue(Center) == GetGValue(Center) && GetGValue(Center) == GetBValue(Center));
			CHECK((Center >> 24) == (Expected[1] >> 24) * 7 / 10);
			F.Action.Enabled = true;
			F.Action.Checked = false;
			Refresh();
		}
		std::printf(
			"PREPARED_MENU_IMAGE_IMMEDIATE depth=%u cases=9 no_pending=1 pre_refresh_pixels=1 refresh_quiet=1%c", static_cast<unsigned>(Depth), 10);
		{
			const std::array Duplicates{ Cases[0].Source, Cases[0].Source };
			Images.SetImages(SingleVariantImages(Duplicates));
			F.Action.SetImageIndex(1);
			Refresh();
			const TImageListEditRequest Request{ TComponentRef<TImageList>(Images),
				{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), SingleVariantImages(std::span(&Cases[0].Source, 1)),
					{ std::nullopt, 0 } } };

			{
				auto Edit = PrepareImageListEdit(std::span(&Request, 1));
				Edit.Apply();
				CHECK(Edit.WasPublished());
			}

			CHECK(Images.GetCount() == 1 && F.Action.GetImageIndex() == 0);
			Refresh();
			Pixels(ExpectedRow(Cases.front(), Depth));
		}
		const auto PreviousMenu = GetMenu(F.Form->GetHandle()), PreviousParent = GetSubMenu(PreviousMenu, 0);
		const auto PreviousId = F.Item.GetNativeCommandId();
		const auto PreviousCounts = Detail::TCommandTestAccess::Counts();
		const auto PreviousBitmap = Bitmap().hbmpItem;
		F.Item.SetAction({});
		std::printf("MENU_IMAGE_BINDING_DETACH depth=%u root=%p/%p parent=%p/%p id=%u/%u%c", static_cast<unsigned>(Depth), PreviousMenu,
			GetMenu(F.Form->GetHandle()), PreviousParent, GetSubMenu(GetMenu(F.Form->GetHandle()), 0), PreviousId, F.Item.GetNativeCommandId(), 10);
		CHECK(GetMenu(F.Form->GetHandle()) == PreviousMenu && GetSubMenu(PreviousMenu, 0) == PreviousParent &&
			F.Item.GetNativeCommandId() == PreviousId);
		MENUITEMINFOW Detached{};
		Detached.cbSize = sizeof(Detached);
		Detached.fMask = MIIM_BITMAP;
		CHECK(GetMenuItemInfoW(GetSubMenu(GetMenu(F.Form->GetHandle()), 0), 0, TRUE, &Detached));
		CHECK(!Detached.hbmpItem);
		const auto DetachedBitmap = Detached.hbmpItem;
		F.Item.SetAction(TComponentRef<TAction>(F.Action));
		CHECK(GetMenuItemInfoW(GetSubMenu(GetMenu(F.Form->GetHandle()), 0), 0, TRUE, &Detached));
		CHECK(Detached.hbmpItem);
		const auto AfterCounts = Detail::TCommandTestAccess::Counts();
		std::printf("MENU_IMAGE_BINDING_REATTACH depth=%u root=%p/%p parent=%p/%p id=%u/%u bitmap=%p/%p/%p created=%llu/%llu destroyed=%llu/%llu%c",
			static_cast<unsigned>(Depth), PreviousMenu, GetMenu(F.Form->GetHandle()), PreviousParent, GetSubMenu(GetMenu(F.Form->GetHandle()), 0),
			PreviousId, F.Item.GetNativeCommandId(), PreviousBitmap, DetachedBitmap, Detached.hbmpItem, PreviousCounts.MenusCreated,
			AfterCounts.MenusCreated, PreviousCounts.MenusDestroyed, AfterCounts.MenusDestroyed, 10);
		CHECK(GetMenu(F.Form->GetHandle()) == PreviousMenu && GetSubMenu(PreviousMenu, 0) == PreviousParent &&
			F.Item.GetNativeCommandId() == PreviousId);
		CHECK(PreviousCounts.MenusCreated == AfterCounts.MenusCreated && PreviousCounts.MenusDestroyed == AfterCounts.MenusDestroyed);
		F.Action.SetImageIndex(-1);
		Refresh();
		CHECK(!Bitmap().hbmpItem);
		F.List.SetImages({});
		Refresh();
		F.Form->Erase(Images);
	}
	std::printf("7T_MENU_IMAGES variants=9 depths=3 pargb32_exact=1 native_state_flags=1 old_bitmaps_retired=1 callbacks=0\n");
}
