struct TMenuLifetimeInventory
{
	struct TWindow
	{
		HWND Window, Parent, Owner;
		DWORD Style, Extended;
		bool Visible;
		std::wstring Class;
		bool operator==(const TWindow&) const = default;
	};

	std::vector<TWindow> Windows;
	DWORD Process = GetCurrentProcessId(), Thread = GetCurrentThreadId();
	DWORD Gdi = 0, User = 0;

	static BOOL CALLBACK Record(HWND Window, LPARAM Parameter)
	{
		auto& Data = *reinterpret_cast<TMenuLifetimeInventory*>(Parameter);
		DWORD Process = 0;
		if (GetWindowThreadProcessId(Window, &Process) != Data.Thread || Process != Data.Process)
			return TRUE;
		if (std::any_of(Data.Windows.begin(), Data.Windows.end(),
				[&](const auto& W)
				{
					return W.Window == Window;
				}))
			return TRUE;
		wchar_t Class[256]{};
		CHECK(GetClassNameW(Window, Class, 256));
		Data.Windows.push_back({ Window, GetParent(Window), GetWindow(Window, GW_OWNER), static_cast<DWORD>(GetWindowLongPtrW(Window, GWL_STYLE)),
			static_cast<DWORD>(GetWindowLongPtrW(Window, GWL_EXSTYLE)), IsWindowVisible(Window) != FALSE, Class });
		return TRUE;
	}

	static BOOL CALLBACK Top(HWND Window, LPARAM Parameter)
	{
		Record(Window, Parameter);
		EnumChildWindows(Window, Record, Parameter);
		return TRUE;
	}

	static TMenuLifetimeInventory Take()
	{
		TMenuLifetimeInventory Data;
		Data.Gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
		Data.User = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
		CHECK(EnumThreadWindows(Data.Thread, Top, reinterpret_cast<LPARAM>(&Data)));
		for (HWND W = FindWindowExW(HWND_MESSAGE, nullptr, nullptr, nullptr); W; W = FindWindowExW(HWND_MESSAGE, W, nullptr, nullptr))
			Record(W, reinterpret_cast<LPARAM>(&Data));
		std::sort(Data.Windows.begin(), Data.Windows.end(),
			[](const auto& A, const auto& B)
			{
				return std::less<HWND>{}(A.Window, B.Window);
			});
		return Data;
	}
};

void MenuGeometryCycle(unsigned Cycle)
{
	TFixture F({}, true);
	F.Attach();
	const auto NativeBefore = Detail::TCommandTestAccess::Counts();
	const auto ResourcesBefore = Detail::TDesignTestAccess::MenuCounts();
	const auto Stored = std::get<Dcl::TFormGeometry>(F.Root->GetGeometry());
	const auto Baseline = F.Surface->GetFormClientPixelSize().value();
	POINT OriginBefore{};
	CHECK(ClientToScreen(F.Root->GetHandle(), &OriginBefore));
	const auto PanelBounds = F.Panel->GetNativeBounds().value(), ButtonBounds = F.Button->GetNativeBounds().value();
	F.Surface->SuspendView();
	const auto GdiBefore = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS), UserBefore = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
	unsigned MenuCalls = 0;
	auto& Menu = F.Root->Create<TMainMenu>();
	auto& File = Menu.AddItem(TMenuItemKind::Submenu);
	File.Caption = L"&File actions";
	auto& Checked = File.AddItem(TMenuItemKind::Command);
	Checked.Caption = L"Checked command";
	Checked.Checked = true;
	auto& Separator = File.AddItem(TMenuItemKind::Separator);
	auto& Nested = File.AddItem(TMenuItemKind::Submenu);
	Nested.Caption = L"Nested submenu";
	auto& Disabled = Nested.AddItem(TMenuItemKind::Command);
	Disabled.Caption = L"Disabled but selectable";
	Disabled.Enabled = false;
	for (unsigned I = 0; I < 60; ++I)
	{
		auto& Item = Nested.AddItem(TMenuItemKind::Command);
		Item.Caption = L"Row " + std::to_wstring(I);
	}
	auto& Edit = Menu.AddItem(TMenuItemKind::Submenu);
	Edit.Caption = L"&Edit actions";
	Edit.AddItem(TMenuItemKind::Command).Caption = L"";
	auto& Empty = Menu.AddItem(TMenuItemKind::Command);
	Empty.Caption = L"";
	Menu.GetOnOpening().BindRuntime(*F.Root,
		[&](TComponent&)
		{
			++MenuCalls;
		});
	Checked.GetOnClick().BindRuntime(*F.Root,
		[&](TComponent&)
		{
			++MenuCalls;
		});
	F.Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
	CHECK(!Menu.GetHandle() && !Checked.GetNativeCommandId());
	Menu.Rebuild();
	Menu.ReleaseHandle();
	Menu.GetOnOpening().Invoke();
	Checked.GetOnClick().Invoke();
	CHECK(MenuCalls == 0);
	F.Surface->RefreshView();
	const auto Single = Detail::TDesignTestAccess::MenuGeometry(*F.Surface);
	const auto Current = F.Surface->GetFormClientPixelSize().value();
	POINT OriginAfter{};
	CHECK(ClientToScreen(F.Root->GetHandle(), &OriginAfter));
	CHECK(Single.BarCells == 3 && Single.StripHeight == Single.RowHeight && Single.RowHeight > 0);
	CHECK(Current.Width == Baseline.Width && Current.Height == Baseline.Height && OriginAfter.x == OriginBefore.x &&
		OriginAfter.y == OriginBefore.y + Single.StripHeight);
	CHECK(F.Root->GetGeometry() == Dcl::TControlGeometry(Stored) && F.Panel->GetNativeBounds().value() == PanelBounds &&
		F.Button->GetNativeBounds().value() == ButtonBounds && GetMenu(F.Root->GetHandle()) == nullptr);
	POINT Child{ 0, 0 };
	CHECK(MapWindowPoints(F.Panel->GetHandle(), F.Root->GetHandle(), &Child, 1));
	CHECK(Child.x == PanelBounds.Left && Child.y == PanelBounds.Top);
	const Dcl::TLogicalPoint FormPoint{ 150, 110 };
	const auto SurfacePoint = F.Surface->FormToSurface(FormPoint);
	const auto Roundtrip = F.Surface->SurfaceToForm(SurfacePoint);
	CHECK(Roundtrip == FormPoint);
	std::printf("MENU_GEOMETRY single row=%d strip=%d client_before=%d,%d client_after=%d,%d origin_delta=%ld,%ld themed=%d\n", Single.RowHeight,
		Single.StripHeight, Baseline.Width, Baseline.Height, Current.Width, Current.Height, OriginAfter.x - OriginBefore.x,
		OriginAfter.y - OriginBefore.y, Single.Themed);
	int Sum = 0, Widest = 0;
	for (auto* Item : std::array<TMenuItem*, 3>{ &File, &Edit, &Empty })
	{
		const auto R = Detail::TDesignTestAccess::MenuCell(*F.Surface, *Item);
		const int Width = R.right - R.left;
		Sum += Width;
		Widest = std::max(Widest, Width);
	}
	CHECK(Widest <= Current.Width && Sum <= Current.Width);
	std::printf("MENU_WRAP_PRECONDITION cycle=%u phase=single widest=%d sum=%d client=%d\n", Cycle, Widest, Sum, Current.Width);
	const auto StripPoint = [&](TMenuItem& Item)
	{
		const auto R = Detail::TDesignTestAccess::MenuCell(*F.Surface, Item);
		POINT P{ (R.left + R.right) / 2, (R.top + R.bottom) / 2 };
		CHECK(ClientToScreen(F.Surface->GetHandle(), &P));
		CHECK(NativeSendMessage(F.Root->GetHandle(), WM_NCHITTEST, 0, MAKELPARAM(P.x, P.y)) == HTCLIENT);
		CHECK(ScreenToClient(F.Root->GetHandle(), &P));
		CHECK(P.y < 0);
		return P;
	};
	const auto Click = [&](TMenuItem& Item, bool Bar)
	{
		const auto R = Detail::TDesignTestAccess::MenuCell(*F.Surface, Item);
		POINT P{ (R.left + R.right) / 2, (R.top + R.bottom) / 2 };
		const auto Before = F.Surface->MenuSelections;
		if (Bar)
		{
			P = StripPoint(Item);
			NativeSendMessage(F.Root->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.x, P.y));
		}
		else
			NativeSendMessage(Detail::TDesignTestAccess::Plane(*F.Surface), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.x, P.y));
		CHECK(F.Surface->MenuSelections == Before + 1 && F.Surface->Last.Kind == TDesignInputKind::MenuSelect &&
			F.Surface->Last.MenuItem.Get() == &Item);
	};
	const auto Frames = [&]
	{
		for (std::size_t I = 0; I < Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels; ++I)
		{
			const auto G = Detail::TDesignTestAccess::MenuPanel(*F.Surface, I);
			CHECK(G.Content.left > G.Bounds.left && G.Content.top > G.Bounds.top && G.Content.right < G.Bounds.right &&
				G.Content.bottom < G.Bounds.bottom && G.HitCells > 0 && G.HitsInside);
		}
	};
	NativeSendMessage(F.Root->GetHandle(), WM_NCPAINT, 1, 0);
	Click(File, true);
	CHECK(Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels == 1);
	Frames();
	const auto Plane = Detail::TDesignTestAccess::Plane(*F.Surface);
	CHECK(Plane && !GetMenu(F.Root->GetHandle()));
	CHECK(RedrawWindow(Plane, nullptr, nullptr, RDW_INVALIDATE));
	NativeSendMessage(Plane, WM_PAINT, 0, 0);
	Click(Nested, false);
	CHECK(Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels == 2);
	CHECK(InvalidateRect(Detail::TDesignTestAccess::Plane(*F.Surface), nullptr, FALSE));
	NativeSendMessage(Detail::TDesignTestAccess::Plane(*F.Surface), WM_PAINT, 0, 0);
	Click(Disabled, false);
	CHECK(MenuCalls == 0);
	Frames();
	Click(File, true);
	Click(Nested, false);
	const auto BeforeScroll = Detail::TDesignTestAccess::MenuScroll(*F.Surface);
	const auto ScrollCell = Detail::TDesignTestAccess::MenuCell(*F.Surface, Disabled);
	POINT Wheel{ ScrollCell.left + 2, ScrollCell.top + 2 };
	CHECK(ClientToScreen(F.Surface->GetHandle(), &Wheel));
	NativeSendMessage(
		Detail::TDesignTestAccess::Plane(*F.Surface), WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-WHEEL_DELTA)), MAKELPARAM(Wheel.x, Wheel.y));
	CHECK(Detail::TDesignTestAccess::MenuScroll(*F.Surface) > BeforeScroll);
	CHECK(RedrawWindow(Detail::TDesignTestAccess::Plane(*F.Surface), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW));

	F.Surface->MenuAllowed = false;
	const auto OldSelection = F.Surface->MenuSelections;
	const auto Block = StripPoint(File);
	NativeSendMessage(F.Root->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Block.x, Block.y));
	CHECK(F.Surface->MenuSelections == OldSelection && Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels == 2);
	F.Surface->MenuAllowed = true;
	const auto OrdinaryBefore = F.Surface->Inputs;
	const auto Outside = F.Surface->GetFormClientPixelSize().value();
	NativeSendMessage(F.Root->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Outside.Width - 2, Outside.Height - 2));
	CHECK(Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels == 0 && F.Surface->Inputs == OrdinaryBefore + 1 &&
		F.Surface->Last.Kind == TDesignInputKind::PointerDown && F.Surface->Last.Generation == F.Surface->GetViewGeneration());
	F.Root->SetGeometry(Dcl::TFormGeometry{ Stored.DesktopPosition, { 130, Stored.ClientSize.Height } });
	F.Surface->RefreshView();
	const auto Wrapped = Detail::TDesignTestAccess::MenuGeometry(*F.Surface);
	const auto Narrow = F.Surface->GetFormClientPixelSize().value();
	CHECK(Widest <= Narrow.Width && Sum > Narrow.Width);
	std::printf("MENU_WRAP_PRECONDITION cycle=%u phase=wrapped widest=%d sum=%d client=%d\n", Cycle, Widest, Sum, Narrow.Width);
	CHECK(Wrapped.BarCells == 3 && Wrapped.StripHeight > Wrapped.RowHeight && Wrapped.StripHeight % Wrapped.RowHeight == 0 &&
		F.Surface->GetFormClientPixelSize().value().Width == LogicalToPixels(Dcl::TLogicalSize{ 130, 0 }, *F.Surface->GetWindowDpi()).Width &&
		F.Panel->GetNativeBounds().value() == PanelBounds);
	std::printf("MENU_GEOMETRY wrapped rows=%d strip=%d outer_width=%d client=%d,%d\n", Wrapped.StripHeight / Wrapped.RowHeight, Wrapped.StripHeight,
		F.Root->GetNativeBounds().value().Width, F.Surface->GetFormClientPixelSize().value().Width,
		F.Surface->GetFormClientPixelSize().value().Height);
	NativeSendMessage(F.Root->GetHandle(), WM_NCPAINT, 1, 0);
	const auto Painted = Detail::TDesignTestAccess::MenuCounts();
	if (Single.Themed)
	{
		const auto Parts = (std::uint64_t{ 1 } << MENU_POPUPBORDERS) | (std::uint64_t{ 1 } << MENU_POPUPGUTTER) | (std::uint64_t{ 1 } << 7) |
			(std::uint64_t{ 1 } << 8) | (std::uint64_t{ 1 } << 9) | (std::uint64_t{ 1 } << 11) | (std::uint64_t{ 1 } << 14) |
			(std::uint64_t{ 1 } << 15) | (std::uint64_t{ 1 } << 16);
		CHECK((Painted.ThemeParts & Parts) == Parts && Painted.ThemedPaints > ResourcesBefore.ThemedPaints);
	}
	CHECK(SUCCEEDED(SetWindowTheme(F.Surface->GetHandle(), L" ", L" ")));
	F.Surface->RefreshView();
	const auto Classic = Detail::TDesignTestAccess::MenuGeometry(*F.Surface);
	CHECK(!Classic.Themed);
	NativeSendMessage(F.Root->GetHandle(), WM_NCPAINT, 1, 0);
	CHECK(Detail::TDesignTestAccess::MenuCounts().ClassicPaints > ResourcesBefore.ClassicPaints);
	const auto ClassicBefore = Detail::TDesignTestAccess::MenuCounts().ClassicPaints;
	const auto FramesBefore = Detail::TDesignTestAccess::MenuCounts().ClassicFrames;
	Click(File, true);
	CHECK(InvalidateRect(Detail::TDesignTestAccess::Plane(*F.Surface), nullptr, FALSE));
	NativeSendMessage(Detail::TDesignTestAccess::Plane(*F.Surface), WM_PAINT, 0, 0);
	Click(Nested, false);
	CHECK(InvalidateRect(Detail::TDesignTestAccess::Plane(*F.Surface), nullptr, FALSE));
	NativeSendMessage(Detail::TDesignTestAccess::Plane(*F.Surface), WM_PAINT, 0, 0);
	Frames();
	CHECK(Detail::TDesignTestAccess::MenuCounts().ClassicFrames > FramesBefore);
	CHECK(Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels == 2 && Checked.GetChecked() &&
		Separator.GetKind() == TMenuItemKind::Separator && Nested.GetKind() == TMenuItemKind::Submenu && !Disabled.GetEnabled());
	std::printf("MENU_CLASSIC cycle=%u panels=2 background_item_separator_check_arrow=1 paints=%llu\n", Cycle,
		Detail::TDesignTestAccess::MenuCounts().ClassicPaints - ClassicBefore);
	{
		F.Root->SetGeometry(Stored);
		auto& Images = F.Root->Create<TImageList>(TPixelSize{ 64, 64 });
		std::vector<std::byte> Pixels(64 * 64 * 3);
		for (std::size_t I = 2; I < Pixels.size(); I += 3)
			Pixels[I] = std::byte{ 255 };
		const std::array Entries{ TImageEntry(TBitmapImageView{ 64, 64, TBitmapAlphaMode::Opaque, Pixels, std::nullopt }) };
		const std::array ImageValues{ TPropertyAssignment{ "DisplayWidth", std::int64_t{ 64 } },
			TPropertyAssignment{ "DisplayHeight", std::int64_t{ 64 } }, TPropertyAssignment{ "SourceWidth", std::int64_t{ 64 } },
			TPropertyAssignment{ "SourceHeight", std::int64_t{ 64 } }, TPropertyAssignment{ "ColorDepth", std::int64_t{ 32 } },
			TPropertyAssignment{ "Images", SingleVariantImages(Entries) } };
		TImageList::StaticClass().PreparePersistentValues(ImageValues).Apply(Images);
		auto& Actions = F.Root->Create<TActionList>();
		Actions.SetImages(TComponentRef<TImageList>(Images));
		auto& Action = Actions.Add();
		Action.SetCaption(L"Image command");
		Action.SetImageIndex(0);
		F.Root->SetActionList(TComponentRef<TActionList>(Actions));
		Checked.SetAction(TComponentRef<TAction>(Action));
		for (const bool Themed : { true, false })
		{
			CHECK(SUCCEEDED(SetWindowTheme(F.Surface->GetHandle(), Themed ? nullptr : L" ", Themed ? nullptr : L" ")));
			F.Surface->RefreshView();
			Click(File, true);
			const auto Cell = Detail::TDesignTestAccess::MenuCell(*F.Surface, Checked);
			CHECK(Cell.bottom - Cell.top >= 64);
			RECT Bounds{};
			CHECK(GetClientRect(Detail::TDesignTestAccess::Plane(*F.Surface), &Bounds));
			TImageBitmap Memory(Bounds.right, Bounds.bottom);
			const auto Paint = [&]
			{
				CHECK(FillRect(Memory.Dc, &Bounds, GetSysColorBrush(COLOR_WINDOW)));
				NativeSendMessage(Detail::TDesignTestAccess::Plane(*F.Surface), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
				CHECK(GdiFlush());
				const auto CurrentCell = Detail::TDesignTestAccess::MenuCell(*F.Surface, Checked);
				return GetPixel(Memory.Dc, CurrentCell.left + GetSystemMetrics(SM_CXEDGE) * 2 + GetSystemMetrics(SM_CXMENUCHECK) + 32,
					(CurrentCell.top + CurrentCell.bottom) / 2);
			};
			CHECK(Paint() == RGB(255, 0, 0));
			Action.SetEnabled(false);
			Action.SetChecked(true);
			F.Surface->RefreshView();
			Click(File, true);
			const auto DisabledPixel = Paint();
			std::printf("7T_DESIGN_MENU_IMAGE themed=%d image=64x64 row=%ld normal_red=1 disabled_checked_pixel=%06lx callbacks=%u\n",
				Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Themed, Cell.bottom - Cell.top, DisabledPixel, MenuCalls);
			CHECK(!MenuCalls && !F.Application.GetLastException());
			Action.SetEnabled(true);
			Action.SetChecked(false);
		}
		Checked.SetAction({});
		F.Root->SetActionList({});
		F.Surface->RefreshView();
		F.Root->Erase(Actions);
		F.Root->Erase(Images);
	}
	F.Root->SetGeometry(Stored);
	F.Root->SetMainMenu({});
	F.Surface->RefreshView();
	const auto Restored = F.Surface->GetFormClientPixelSize().value();
	CHECK(Restored.Width == Baseline.Width && Restored.Height == Baseline.Height &&
		Detail::TDesignTestAccess::MenuGeometry(*F.Surface).StripHeight == 0);

	F.Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
	F.Surface->RefreshView();
	const auto OldWindow = F.Root->GetHandle();
	const auto OldGeneration = F.Surface->GetViewGeneration();
	const auto Queued = StripPoint(File);
	CHECK(PostMessageW(OldWindow, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Queued.x, Queued.y)));
	F.Surface->SuspendView();
	CHECK(!F.Surface->IsViewActive() && !IsWindow(OldWindow) && F.Surface->GetViewGeneration() > OldGeneration &&
		!Detail::TDesignTestAccess::Plane(*F.Surface));

	F.Surface->RefreshView();
	CHECK(F.Surface->IsViewActive() && !Menu.GetHandle() && !Checked.GetNativeCommandId());
	Menu.GetOnOpening().Invoke();
	Checked.GetOnClick().Invoke();
	CHECK(MenuCalls == 0);
	F.Surface->Detach();
	CHECK(!F.Surface->GetAttachedForm() && !F.Root->HandleAllocated() && !Detail::TDesignTestAccess::Plane(*F.Surface));
	const auto After = Detail::TDesignTestAccess::MenuCounts();
	const auto NativeAfter = Detail::TCommandTestAccess::Counts();
	const auto GdiAfter = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS), UserAfter = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
	CHECK(After.ThemesOpened - ResourcesBefore.ThemesOpened == After.ThemesClosed - ResourcesBefore.ThemesClosed &&
		After.FontsCreated - ResourcesBefore.FontsCreated == After.FontsDestroyed - ResourcesBefore.FontsDestroyed);
	CHECK(NativeAfter.MenusCreated == NativeBefore.MenusCreated && NativeAfter.TablesCreated == NativeBefore.TablesCreated);
	std::printf("MENU_CLEANUP themes=%llu/%llu fonts=%llu/%llu gdi=%lu/%lu user=%lu/%lu menus=%llu/%llu tables=%llu/%llu callbacks=%u\n",
		After.ThemesOpened - ResourcesBefore.ThemesOpened, After.ThemesClosed - ResourcesBefore.ThemesClosed,
		After.FontsCreated - ResourcesBefore.FontsCreated, After.FontsDestroyed - ResourcesBefore.FontsDestroyed, GdiBefore, GdiAfter, UserBefore,
		UserAfter, NativeBefore.MenusCreated, NativeAfter.MenusCreated, NativeBefore.TablesCreated, NativeAfter.TablesCreated, MenuCalls);
	std::printf(
		"MENU_CYCLE_DELTA cycle=%u gdi=%ld user=%ld\n", Cycle, static_cast<long>(GdiAfter) - GdiBefore, static_cast<long>(UserAfter) - UserBefore);
	CHECK(!F.Application.GetLastException());
}

void MenuGeometryCoverage()
{
	for (unsigned Cycle = 1; Cycle <= 2; ++Cycle)
	{
		const auto Before = TMenuLifetimeInventory::Take();
		MenuGeometryCycle(Cycle);
		const auto After = TMenuLifetimeInventory::Take();
		const bool Equal = After.Windows == Before.Windows;
		if (Cycle == 2)
		{
			CHECK(Before.Gdi == After.Gdi && Before.User == After.User);
			CHECK(Equal);
		}
		std::printf("MENU_FIXTURE_LIFETIME cycle=%u gdi=%lu/%lu user=%lu/%lu windows=%zu/%zu inventory_equal=%d", Cycle, Before.Gdi, After.Gdi,
			Before.User, After.User, Before.Windows.size(), After.Windows.size(), Equal);
		std::putchar(10);
	}
}
