struct TPackagePresentation
{
	using MAccess = TPackageManagerTestAccess;
	inline static TPackagePresentation* Current = nullptr;
	TDesignerShell& Shell;
	std::unique_ptr<TWindowImage> Image;

	static void Opened(TPackageManager& Manager)
	{
		TModalCompletion Completion(Manager);
		Current->Inspect(Manager);
	}

	void Inspect(TPackageManager& Manager)
	{
		ApplyDesktop(Manager.GetHandle(), TDesktopPolicy::VisibleNoActivate);
		CHECK(Manager.GetDialogActive() && IsWindowVisible(Manager.GetHandle()));
		CHECK(GetWindow(Manager.GetHandle(), GW_OWNER) == Shell.GetHandle() && !IsWindowEnabled(Shell.GetHandle()));
		RequireCaptureContainment(Manager.GetHandle());
		auto& Rows = MAccess::Rows(Manager);
		auto& Tools = MAccess::Tools(Manager);
		CHECK(Rows.GetItems().GetCount() == 1 && Rows.GetColumns().GetCount() == 5);
		CHECK(MAccess::Draft(Manager).Packages.at(0).Id == "dcl.example.meter");
		CHECK(MAccess::Draft(Manager).Packages.at(0).Enabled);
		SetFocus(Rows.GetHandle());
		CHECK(GetFocus() == Rows.GetHandle());
		NativeSendMessage(Rows.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
		NativeSendMessage(Rows.GetHandle(), WM_KEYUP, VK_HOME, 0);
		CHECK(Rows.GetSelectedKey() == "dcl.example.meter");
		const auto Command = Tools.GetItem(1).GetNativeCommandId();
		CHECK(NativeSendMessage(Tools.GetHandle(), TB_ISBUTTONENABLED, Command, 0));
		CHECK(NativeSendMessage(Tools.GetHandle(), TB_ISBUTTONCHECKED, Command, 0));
		const auto R = Dcl::Detail::PixelBoundsToRect(Tools.GetItemRect(1).value());
		const POINT Point{ (R.left + R.right) / 2, (R.top + R.bottom) / 2 };
		auto Screen = Point;
		CHECK(ClientToScreen(Tools.GetHandle(), &Screen));
		CHECK(RootScopedHit(Manager.GetHandle(), Screen) == Tools.GetHandle());
		const auto Packed = MAKELPARAM(Point.x, Point.y);
		NativeSendMessage(Tools.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Packed);
		NativeSendMessage(Tools.GetHandle(), WM_LBUTTONUP, 0, Packed);
		CHECK(!MAccess::Draft(Manager).Packages.at(0).Enabled);
		CHECK(!NativeSendMessage(Tools.GetHandle(), TB_ISBUTTONCHECKED, Command, 0));
		CHECK(Rows.GetItems().Get(0).SubItems.at(0) == L"No");
		const std::array Subjects{ Rows.GetHandle(), Tools.GetHandle() };
		Image = std::make_unique<TWindowImage>(Manager.GetHandle(), Subjects);
		const auto B = Dcl::Detail::PixelBoundsToRect(Rows.GetItemRect("dcl.example.meter").value());
		CHECK(B.right > B.left && B.bottom > B.top);
		std::printf("7U_MANAGER_PRESENTATION owner=%p manager=%p modal=1 rows=1 columns=5 pending_enabled=0 toolbar_native=1 root_hit=1\n",
			Shell.GetHandle(), Manager.GetHandle());
		NativeSendMessage(RequireComponent<TButton>(Manager, "CancelPackages").GetHandle(), BM_CLICK, 0, 0);
	}
};

std::unique_ptr<TWindowImage> PackageManagerPresentation(TDesignerShell& Shell)
{
	auto& Session = Access::Session(Shell);
	const auto Before = Session.GetSnapshot();
	const auto Undo = Session.GetUndoCount(), Redo = Session.GetRedoCount();
	const auto Selection = std::string(Access::Selected(Shell));
	TPackagePresentation State{ Shell, {} };
	TPackagePresentation::Current = &State;

	struct TReset
	{
		~TReset()
		{
			TPackagePresentation::Current = nullptr;
		}
	} Reset;

	TPackageManagerTestAccess::Opened(Shell, TPackagePresentation::Opened);
	CHECK(Access::MenuItem(Shell, K::Packages).Execute());
	Access::Settle(Shell);
	CHECK(State.Image && IsWindowEnabled(Shell.GetHandle()));
	CHECK(Session.GetSnapshot().GetDocument() == Before.GetDocument());
	CHECK(Session.GetUndoCount() == Undo && Session.GetRedoCount() == Redo && Access::Selected(Shell) == Selection);

	std::puts("7U_MANAGER_ENVELOPE show_delta=1 host_delta=1 document_history_selection_exact=1");
	return std::move(State.Image);
}

std::vector<COLORREF> PackageNativeIconReference(
	HWND Actual, const TPackageIconBytes& Source, RECT Area, const Fs::path& Path, HINSTANCE Module, unsigned Resource)
{
	struct TNativeReference
	{
		HWND Window = nullptr;
		HIMAGELIST Images = nullptr;
		HBITMAP Color = nullptr, Mask = nullptr;

		~TNativeReference()
		{
			if (Window)
				CHECK(DestroyWindow(Window));
			if (Images)
				CHECK(ImageList_Destroy(Images));
			if (Color)
				CHECK(DeleteObject(Color));
			if (Mask)
				CHECK(DeleteObject(Mask));
		}
	} Ref;

	BITMAPINFO Format{};
	Format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	Format.bmiHeader.biWidth = 16;
	Format.bmiHeader.biHeight = -16;
	Format.bmiHeader.biPlanes = 1;
	Format.bmiHeader.biBitCount = 32;
	void* Address = nullptr;
	Ref.Color = CreateDIBSection(nullptr, &Format, DIB_RGB_COLORS, &Address, nullptr, 0);
	CHECK(Ref.Color);
	if (!Ref.Color)
		throw TScenarioFailure{};
	std::copy(Source.Pixels.begin(), Source.Pixels.end(), static_cast<std::uint32_t*>(Address));
	std::array<unsigned char, 32> Mask{};
	for (unsigned Y = 0; Y < 16; ++Y)
		for (unsigned X = 0; X < 16; ++X)
		{
			if (Source.Mask[Y * 16 + X])
				Mask[Y * 2 + X / 8] |= static_cast<unsigned char>(0x80u >> (X % 8));
		}
	Ref.Mask = CreateBitmap(16, 16, 1, 1, Mask.data());
	CHECK(Ref.Mask);
	Ref.Images = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 1, 1);
	CHECK(Ref.Images);
	CHECK(ImageList_Add(Ref.Images, Ref.Color, Ref.Mask) == 0);
	const auto Before = Failures;
	const auto Direct = PackageResourcePixels(Module, Resource);
	const auto Drawn = PackageResourcePixels(nullptr, 0, Ref.Images, 0);
	CheckPackageIconPixels(Path, Ref.Images, 0, Direct, Drawn);
	if (Failures != Before)
		throw TScenarioFailure{};
	unsigned CrossApiDifferent = 0;
	for (std::size_t I = 0; I < Direct.size(); ++I)
		CrossApiDifferent += Direct[I] != Drawn[I];
	std::printf("PACKAGE_ICON_REFERENCE_STORAGE straight_source=1 independent_color_mask=1 cross_api_different=%u\n", CrossApiDifferent);
	RECT Client{};
	CHECK(GetClientRect(Actual, &Client));
	const auto Style = static_cast<DWORD>(GetWindowLongPtrW(Actual, GWL_STYLE)) & ~WS_VISIBLE;
	Ref.Window = CreateWindowExW(static_cast<DWORD>(GetWindowLongPtrW(Actual, GWL_EXSTYLE)), WC_LISTVIEWW, L"", Style, 0, 0, Client.right,
		Client.bottom, GetParent(Actual), nullptr, GetModuleHandleW(nullptr), nullptr);
	CHECK(Ref.Window);
	if (!Ref.Window)
		throw TScenarioFailure{};
	CHECK(GetDpiForWindow(Ref.Window) == GetDpiForWindow(Actual));
	CHECK(SUCCEEDED(SetWindowTheme(Ref.Window, L"Explorer", nullptr)));
	NativeSendMessage(Ref.Window, WM_SETFONT, NativeSendMessage(Actual, WM_GETFONT, 0, 0), FALSE);
	NativeSendMessage(Ref.Window, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, NativeSendMessage(Actual, LVM_GETEXTENDEDLISTVIEWSTYLE, 0, 0));
	NativeSendMessage(Ref.Window, LVM_SETBKCOLOR, 0, NativeSendMessage(Actual, LVM_GETBKCOLOR, 0, 0));
	NativeSendMessage(Ref.Window, LVM_SETTEXTBKCOLOR, 0, NativeSendMessage(Actual, LVM_GETTEXTBKCOLOR, 0, 0));
	NativeSendMessage(Ref.Window, LVM_SETTEXTCOLOR, 0, NativeSendMessage(Actual, LVM_GETTEXTCOLOR, 0, 0));
	NativeSendMessage(Ref.Window, LVM_SETIMAGELIST, LVSIL_SMALL, reinterpret_cast<LPARAM>(Ref.Images));
	LVCOLUMNW Column{};
	Column.mask = LVCF_WIDTH;
	Column.cx = Client.right;
	CHECK(NativeSendMessage(Ref.Window, LVM_INSERTCOLUMNW, 0, reinterpret_cast<LPARAM>(&Column)) == 0);
	LVITEMW Item{};
	Item.mask = LVIF_TEXT | LVIF_IMAGE;
	Item.pszText = const_cast<wchar_t*>(L"Source icon");
	Item.iImage = 0;
	CHECK(NativeSendMessage(Ref.Window, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&Item)) == 0);
	RECT Icon{};
	Icon.left = LVIR_ICON;
	CHECK(NativeSendMessage(Ref.Window, LVM_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&Icon)));
	CHECK(Icon.right - Icon.left == Area.right - Area.left && Icon.bottom - Icon.top == Area.bottom - Area.top);
	// ListClientRenderGate independently compares this native client route
	// against the root PrintWindow(0) client pixels.
	TImageBitmap Rendered(Client.right, Client.bottom);
	const auto Background = static_cast<COLORREF>(NativeSendMessage(Actual, LVM_GETBKCOLOR, 0, 0));
	CHECK(FillRect(Rendered.Dc, &Client, GetSysColorBrush(COLOR_APPWORKSPACE)));
	NativeSendMessage(Ref.Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Rendered.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	CHECK(GdiFlush());
	std::vector<COLORREF> Result;
	for (LONG Y = Icon.top; Y < Icon.bottom; ++Y)
		for (LONG X = Icon.left; X < Icon.right; ++X)
			Result.push_back(Rendered.Pixel(X, Y));
	const auto Ink = std::count_if(Result.begin(), Result.end(),
		[&](const auto Pixel)
		{
			return Pixel != Background;
		});
	const auto SourceInk = std::count_if(Source.Pixels.begin(), Source.Pixels.end(),
		[](const auto Pixel)
		{
			return Pixel >> 24;
		});
	CHECK(Ink == SourceInk && Ink > 0 && Ink < static_cast<std::ptrdiff_t>(Result.size()));
	std::printf("PACKAGE_ICON_NATIVE_REFERENCE dpi=%u style=%lx rect=%ld,%ld,%ld,%ld source_pixels=256 full_area=%zu ink=%td/%td\n",
		GetDpiForWindow(Ref.Window), Style, Icon.left, Icon.top, Icon.right, Icon.bottom, Result.size(), Ink, SourceInk);
	return Result;
}

void PackagePresentationIcon(TDesignerShell& Shell)
{
	const auto& Profile = TPackageMeterDesignerTag::Profile();
	const auto& Entry = Access::Catalog(Shell).Find("TExampleMeter");
	CHECK(Entry.ResourceModule == Profile.GetPackages()[0].Module);
	auto& Toolbox = RequireComponent<TListView>(Shell, "Toolbox");
	Toolbox.EnsureVisible("TExampleMeter");
	const auto* Item = Toolbox.FindItem("TExampleMeter");
	CHECK(Item && Item->ImageIndex == Entry.ImageIndex);
	if (!Item)
		throw TScenarioFailure{};
	CHECK(Item->Text == L"Application Meter" && !Item->GroupKey.empty());
	unsigned Index = 0;
	while (Toolbox.GetItems().Get(Index).Key != "TExampleMeter")
		++Index;
	RECT Icon{}, Bounds{}, Label{};
	Icon.left = LVIR_ICON;
	Bounds.left = LVIR_BOUNDS;
	Label.left = LVIR_LABEL;
	CHECK(NativeSendMessage(Toolbox.GetHandle(), LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Icon)));
	CHECK(NativeSendMessage(Toolbox.GetHandle(), LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Bounds)));
	CHECK(NativeSendMessage(Toolbox.GetHandle(), LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Label)));
	const auto Images = reinterpret_cast<HIMAGELIST>(NativeSendMessage(Toolbox.GetHandle(), LVM_GETIMAGELIST, LVSIL_SMALL, 0));
	CHECK(Images == RequireComponent<TImageList>(Shell, "ClassImages").AcquireNativeView(TDpi(96)).GetHandle());
	int Width = 0, Height = 0;
	CHECK(ImageList_GetIconSize(Images, &Width, &Height));
	std::printf(
		"7U_PACKAGE_ICON_RECT icon=[%ld,%ld,%ld,%ld] bounds=[%ld,%ld,%ld,%ld] label=[%ld,%ld,%ld,%ld] image=%dx%d view=%lld dpi=%u index=%u\n",
		Icon.left, Icon.top, Icon.right, Icon.bottom, Bounds.left, Bounds.top, Bounds.right, Bounds.bottom, Label.left, Label.top, Label.right,
		Label.bottom, Width, Height, static_cast<long long>(NativeSendMessage(Toolbox.GetHandle(), LVM_GETVIEW, 0, 0)),
		GetDpiForWindow(Toolbox.GetHandle()), Index);
	CHECK(Width == 16 && Height == 16);
	CHECK(Icon.right - Icon.left >= 16 && Icon.bottom - Icon.top >= 16);
	CHECK(Icon.left >= Bounds.left && Icon.top >= Bounds.top && Icon.right <= Bounds.right && Icon.bottom <= Bounds.bottom);
	CHECK(Label.left >= Icon.left + 16);
	auto Origin = POINT{ Icon.left, Icon.top };
	CHECK(ClientToScreen(Toolbox.GetHandle(), &Origin));
	CHECK(RootScopedHit(Shell.GetHandle(), { Origin.x + 8, Origin.y + 8 }) == Toolbox.GetHandle());
	const auto Source = PackageIconFileBytes(Profile.GetPackages()[0].Path);
	const TWindowImage Image(Shell.GetHandle(), Toolbox.GetHandle());
	RECT Client{};
	CHECK(GetClientRect(Toolbox.GetHandle(), &Client));
	TImageBitmap NativeClient(Client.right, Client.bottom);
	CHECK(FillRect(NativeClient.Dc, &Client, GetSysColorBrush(COLOR_APPWORKSPACE)));
	NativeSendMessage(Toolbox.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(NativeClient.Dc), PRF_CLIENT | PRF_ERASEBKGND);
	CHECK(GdiFlush());
	const POINT Reference{ Bounds.right - 2, Icon.top + 8 };
	CHECK(PtInRect(&Bounds, Reference) && Reference.x >= Icon.right);
	auto ScreenReference = Reference;
	CHECK(ClientToScreen(Toolbox.GetHandle(), &ScreenReference));
	const auto Background = Image.PixelAtScreen(ScreenReference);
	CHECK(Background != CLR_INVALID);
	const auto ExpectedIcon =
		PackageNativeIconReference(Toolbox.GetHandle(), Source, Icon, Profile.GetPackages()[0].Path, Entry.ResourceModule, Entry.IconResource);
	unsigned Padding = 0, PaddingDifferent = 0, BackgroundDifferent = 0, Samples = 0;
	for (LONG Y = Icon.top; Y < Icon.bottom; ++Y)
	{
		const auto RowBackground = Image.PixelAtScreen({ ScreenReference.x, Origin.y + Y - Icon.top });
		if (RowBackground != Background)
		{
			++BackgroundDifferent;
			if (Samples++ < 16)
				std::printf("7U_PACKAGE_ICON_BACKGROUND y=%ld actual=%06lx reference=%06lx\n", Y, RowBackground, Background);
		}
		for (LONG X = Icon.left; X < Icon.right; ++X)
		{
			const auto Offset = static_cast<std::size_t>((Y - Icon.top) * (Icon.right - Icon.left) + X - Icon.left);
			if (ExpectedIcon.at(Offset) != Background)
				continue;
			++Padding;
			const auto Actual = Image.PixelAtScreen({ Origin.x + X - Icon.left, Origin.y + Y - Icon.top });
			if (Actual != Background)
			{
				++PaddingDifferent;
				if (Samples++ < 16)
					std::printf("7U_PACKAGE_ICON_PADDING x=%ld y=%ld actual=%06lx reference=%06lx\n", X, Y, Actual, Background);
			}
		}
	}
	std::printf("7U_PACKAGE_ICON_PADDING_CHECK pixels=%u different=%u background_different=%u reference=%ld,%ld color=%06lx\n", Padding,
		PaddingDifferent, BackgroundDifferent, Reference.x, Reference.y, Background);
	CHECK(BackgroundDifferent == 0 && PaddingDifferent == 0);
	if (BackgroundDifferent || PaddingDifferent)
	{
		Image.Report(Toolbox.GetHandle(), "Package icon rectangle padding");
		throw TScenarioFailure{};
	}
	unsigned Compared = 0, Different = 0, RootDifferent = 0;
	for (LONG Y = 0; Y < Icon.bottom - Icon.top; ++Y)
		for (LONG X = 0; X < Icon.right - Icon.left; ++X)
		{
			const auto Expected = ExpectedIcon.at(static_cast<std::size_t>(Y * (Icon.right - Icon.left) + X));
			const auto Actual = NativeClient.Pixel(Icon.left + X, Icon.top + Y);
			if (Actual != Expected && Different < 12)
				std::printf("PACKAGE_NATIVE_MISMATCH x=%ld y=%ld actual_colorref=%06lx expected_colorref=%06lx\n", X, Y, Actual, Expected);
			Different += Actual != Expected;
			RootDifferent += Image.PixelAtScreen({ Origin.x + X, Origin.y + Y }) != Actual;
			++Compared;
		}
	std::printf(
		"7U_PACKAGE_ICON_PRESENTATION module=%p index=%zu origin=%ld,%ld native_area_compared=%u different=%u root_route_different=%u root_hit=1\n",
		Entry.ResourceModule, Entry.ImageIndex, Origin.x, Origin.y, Compared, Different, RootDifferent);
	if (Different)
	{
		const auto Dpi = GetDpiForWindow(Toolbox.GetHandle());
		const auto Font = reinterpret_cast<HFONT>(NativeSendMessage(Toolbox.GetHandle(), WM_GETFONT, 0, 0));
		LOGFONTW ActualFont{};
		CHECK(GetObjectW(Font, sizeof(ActualFont), &ActualFont) == sizeof(ActualFont));
		NONCLIENTMETRICSW Metrics{};
		Metrics.cbSize = sizeof(Metrics);
		CHECK(SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi));
		const auto PrintFont = [&](const char* Kind, const LOGFONTW& F)
		{
			std::printf(
				"PACKAGE_ICON_FONT kind=%s dpi=%u face=[%ls] height=%ld width=%ld escapement=%ld orientation=%ld weight=%ld italic=%u underline=%u strikeout=%u charset=%u out=%u clip=%u quality=%u pitch=%u\n",
				Kind, Dpi, F.lfFaceName, F.lfHeight, F.lfWidth, F.lfEscapement, F.lfOrientation, F.lfWeight, F.lfItalic, F.lfUnderline, F.lfStrikeOut,
				F.lfCharSet, F.lfOutPrecision, F.lfClipPrecision, F.lfQuality, F.lfPitchAndFamily);
		};
		PrintFont("actual", ActualFont);
		PrintFont("system_message", Metrics.lfMessageFont);
		unsigned Printed = 0;
		for (unsigned Y = 0; Y < 16; ++Y)
			for (unsigned X = 0; X < 16; ++X)
			{
				const auto Pixel = Source.Pixels[Y * 16 + X];
				if ((Pixel >> 24) != 255)
					continue;
				const auto Expected = RGB((Pixel >> 16) & 255u, (Pixel >> 8) & 255u, Pixel & 255u);
				const auto Actual = Image.PixelAtScreen({ Origin.x + static_cast<LONG>(X), Origin.y + static_cast<LONG>(Y) });
				if (Actual != Expected && Printed++ < 12)
					std::printf("PACKAGE_ICON_MISMATCH x=%u y=%u source_argb=%08x expected_colorref=%06lx actual_colorref=%06lx\n", X, Y, Pixel,
						Expected, Actual);
			}
		for (LONG Y = 0; Y < Icon.bottom - Icon.top; ++Y)
		{
			std::printf("PACKAGE_ICON_AREA row=%ld actual_colorref=", Y);
			for (LONG X = 0; X < Icon.right - Icon.left; ++X)
				std::printf("%06lx,", Image.PixelAtScreen({ Origin.x + X, Origin.y + Y }));
			std::printf("\n");
			std::printf("PACKAGE_ICON_REFERENCE row=%ld expected_colorref=", Y);
			for (LONG X = 0; X < Icon.right - Icon.left; ++X)
				std::printf("%06lx,", ExpectedIcon.at(static_cast<std::size_t>(Y * (Icon.right - Icon.left) + X)));
			std::printf("\n");
		}
		for (unsigned Y = 0; Y < 16; ++Y)
		{
			std::printf("PACKAGE_ICON_SOURCE row=%u argb=", Y);
			for (unsigned X = 0; X < 16; ++X)
				std::printf("%08x,", Source.Pixels[Y * 16 + X]);
			std::printf("\n");
		}
	}
	CHECK(Compared > 0 && Different == 0 && RootDifferent == 0);
	if (Different || RootDifferent)
		throw TScenarioFailure{};
}
