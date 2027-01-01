#define IMAGE_CHECK(E)                                                                                                                               \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool ImageCheckPassed = static_cast<bool>(E);                                                                                          \
		::DclTests::Check(ImageCheckPassed, #E, __LINE__);                                                                                           \
		if (!ImageCheckPassed)                                                                                                                       \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)
#include "image_toolbar_trace.inc"
using ImageDialogAccess = Detail::TImageListDialogAccess;
std::function<void(TImageListDialog&)> ImageDialogActor;
bool ImageContinuation = false;
unsigned ImageActorStep = 0;

void ImageOpened(TImageListDialog& D)
{
	TModalCompletion Complete(D);
	ImageContinuation = false;
	std::fprintf(stderr, "IMAGE_ACTOR_STEP %u\n", ++ImageActorStep);
	const auto Actor = ImageDialogActor;
	Actor(D);
	if (ImageContinuation)
		Complete.Dialog = {};
}

void ImagePointer(TImageListDialog& D, HWND Target, POINT Point, std::function<void(TImageListDialog&)> Next)
{
	std::fprintf(stderr, "IMAGE_INPUT_POST target=%p point=%ld,%ld\n", Target, Point.x, Point.y);
	IMAGE_CHECK(PostMessageW(Target, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Point.x, Point.y)));
	IMAGE_CHECK(PostMessageW(Target, WM_LBUTTONUP, 0, MAKELPARAM(Point.x, Point.y)));
	ImageDialogActor = std::move(Next);
	ImageDialogAccess::Opened(ImageOpened);
	IMAGE_CHECK(PostMessageW(D.GetHandle(), ImageDialogAccess::OpenedMessage, 0, 0));
	ImageContinuation = true;
}

void ImageSelectionReceipt(TImageListDialog& D, int Index)
{
	auto& Grid = ImageDialogAccess::Grid(D);
	IMAGE_CHECK(Grid.GetSelectedKey() == Grid.GetItems().Get(static_cast<std::size_t>(Index)).Key &&
		ImageDialogAccess::Status(D).find(L"selected " + std::to_wstring(Index)) != std::wstring_view::npos);
}

template<class TF>
void ImageEdit(TF& F, std::string_view Property, const std::function<void(TImageListDialog&)>& Actor)
{
	ImageActorStep = 0;
	ImageDialogActor = Actor;
	ImageDialogAccess::Opened(ImageOpened);
	auto& G = F.Grid(Property);
	IMAGE_CHECK(G.SelectRow("property:" + std::string(Property)) && G.BeginEdit());
	ImageDialogAccess::Opened(nullptr);
	ImageDialogActor = {};
	Access::Settle(*F.Shell);
}

void ImageSelect(TImageListDialog& D, int Index, std::function<void(TImageListDialog&)> Next)
{
	auto& Grid = ImageDialogAccess::Grid(D);
	const auto Key = Grid.GetItems().Get(static_cast<std::size_t>(Index)).Key;
	Grid.EnsureVisible(Key);
	RECT Icon{};
	Icon.left = LVIR_ICON;
	IMAGE_CHECK(NativeSendMessage(Grid.GetHandle(), LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Icon)));
	IMAGE_CHECK(Icon.right > Icon.left && Icon.bottom > Icon.top);
	const POINT Point{ (Icon.left + Icon.right) / 2, (Icon.top + Icon.bottom) / 2 };
	LVHITTESTINFO Hit{};
	Hit.pt = Point;
	const auto HitResult = NativeSendMessage(Grid.GetHandle(), LVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
	const std::string HitKey(Grid.HitTest({ Point.x, Point.y }));
	if (!(HitResult == Index && Hit.iItem == Index && (Hit.flags & LVHT_ONITEMICON) && HitKey == Key))
	{
		const auto Window = Grid.GetHandle();
		RECT Bounds{}, Client{};
		Bounds.left = LVIR_BOUNDS;
		const auto BoundsOk = NativeSendMessage(Window, LVM_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Bounds));
		const auto ClientOk = GetClientRect(Window, &Client);
		POINT Position{};
		const auto PositionOk = NativeSendMessage(Window, LVM_GETITEMPOSITION, Index, reinterpret_cast<LPARAM>(&Position));
		const auto Images = reinterpret_cast<HIMAGELIST>(NativeSendMessage(Window, LVM_GETIMAGELIST, LVSIL_NORMAL, 0));
		int Width = 0, Height = 0;
		const auto SizeOk = ImageList_GetIconSize(Images, &Width, &Height);
		const auto Large = NativeSendMessage(Window, LVM_GETITEMSPACING, FALSE, 0), Small = NativeSendMessage(Window, LVM_GETITEMSPACING, TRUE, 0);
		const auto Font = reinterpret_cast<HFONT>(NativeSendMessage(Window, WM_GETFONT, 0, 0));
		TEXTMETRICW Metrics{};
		const auto Dc = GetDC(Window);
		BOOL MetricsOk = FALSE;
		if (Dc)
		{
			const auto Old = SelectObject(Dc, Font);
			MetricsOk = GetTextMetricsW(Dc, &Metrics);
			SelectObject(Dc, Old);
			ReleaseDC(Window, Dc);
		}
		std::fprintf(stderr,
			"IMAGE_HIT_DIAGNOSTIC requested=%d key=%s icon=%ld,%ld,%ld,%ld bounds_ok=%lld bounds=%ld,%ld,%ld,%ld point=%ld,%ld hit=%lld item=%d flags=%x hit_key=%s conditions=%d,%d,%d,%d\n",
			Index, Key.c_str(), Icon.left, Icon.top, Icon.right, Icon.bottom, static_cast<long long>(BoundsOk), Bounds.left, Bounds.top, Bounds.right,
			Bounds.bottom, Point.x, Point.y, static_cast<long long>(HitResult), Hit.iItem, Hit.flags, HitKey.c_str(), HitResult == Index,
			Hit.iItem == Index, (Hit.flags & LVHT_ONITEMICON) != 0, HitKey == Key);
		std::fprintf(stderr,
			"IMAGE_GRID_DIAGNOSTIC window=%p client_ok=%d client=%ld,%ld,%ld,%ld position_ok=%lld position=%ld,%ld style=%llx exstyle=%llx view=%lld dpi=%u images=%p size_ok=%d size=%d,%d count=%d spacing_large=%u,%u spacing_small=%u,%u font=%p metrics_ok=%d font_height=%ld items=%lld visible=%d\n",
			Window, ClientOk, Client.left, Client.top, Client.right, Client.bottom, static_cast<long long>(PositionOk), Position.x, Position.y,
			static_cast<unsigned long long>(GetWindowLongPtrW(Window, GWL_STYLE)),
			static_cast<unsigned long long>(GetWindowLongPtrW(Window, GWL_EXSTYLE)),
			static_cast<long long>(NativeSendMessage(Window, LVM_GETVIEW, 0, 0)), GetDpiForWindow(Window), Images, SizeOk, Width, Height,
			ImageList_GetImageCount(Images), LOWORD(Large), HIWORD(Large), LOWORD(Small), HIWORD(Small), Font, MetricsOk, Metrics.tmHeight,
			static_cast<long long>(NativeSendMessage(Window, LVM_GETITEMCOUNT, 0, 0)), IsWindowVisible(Window));
		for (auto Ancestor = GetParent(Window); Ancestor; Ancestor = GetParent(Ancestor))
			std::fprintf(stderr, "IMAGE_ANCESTOR_DIAGNOSTIC window=%p visible=%d style=%llx\n", Ancestor, IsWindowVisible(Ancestor),
				static_cast<unsigned long long>(GetWindowLongPtrW(Ancestor, GWL_STYLE)));
	}
	IMAGE_CHECK(HitResult == Index && Hit.iItem == Index && (Hit.flags & LVHT_ONITEMICON) && HitKey == Key);
	const auto Window = Grid.GetHandle();
	SetFocus(Window);
	IMAGE_CHECK(GetFocus() == Window);
	const auto KeyPress = [&](unsigned K)
	{
		NativeSendMessage(Window, WM_KEYDOWN, K, 0);
		NativeSendMessage(Window, WM_KEYUP, K, 0);
	};
	KeyPress(VK_HOME);
	if (static_cast<std::size_t>(Index) + 1 == Grid.GetItems().GetCount())
		KeyPress(VK_END);
	else
		for (int I = 0; I < Index; ++I)
			KeyPress(VK_RIGHT);
	IMAGE_CHECK(NativeSendMessage(Window, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED) == Index);
	ImageDialogActor = std::move(Next);
	ImageDialogAccess::Opened(ImageOpened);
	IMAGE_CHECK(PostMessageW(D.GetHandle(), ImageDialogAccess::OpenedMessage, 0, 0));
	ImageContinuation = true;
}

void ImageButton(TButton& Button)
{
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
}

void ImageTool(TImageListDialog& D, std::size_t Index, std::function<void(TImageListDialog&)> Next)
{
	auto& Bar = ImageDialogAccess::Toolbar(D);
	const auto Rect = Dcl::Detail::PixelBoundsToRect(Bar.GetItemRect(Index).value());
	const POINT Point{ (Rect.left + Rect.right) / 2, (Rect.top + Rect.bottom) / 2 };
	ImagePointer(D, Bar.GetHandle(), Point, std::move(Next));
}

void ImageLayoutRect(TImageListDialog& D, TWinControl& Control, const RECT& Expected, const char* Role)
{
	RECT Screen{}, Mapped{}, Client{};
	IMAGE_CHECK(GetWindowRect(Control.GetHandle(), &Screen) && GetClientRect(D.GetHandle(), &Client));
	Mapped = Screen;
	SetLastError(0);
	const auto Map = MapWindowPoints(HWND_DESKTOP, D.GetHandle(), reinterpret_cast<POINT*>(&Mapped), 2);
	IMAGE_CHECK(Map || !GetLastError());
	const bool Matches = EqualRect(&Mapped, &Expected) && Mapped.bottom > Mapped.top;
	if (!Matches)
	{
		const auto Tool = ImageDialogAccess::Toolbar(D).GetHandle();
		const auto Button = NativeSendMessage(Tool, TB_GETBUTTONSIZE, 0, 0);
		const auto Font = reinterpret_cast<HFONT>(NativeSendMessage(Tool, WM_GETFONT, 0, 0));
		TEXTMETRICW Metrics{};
		BOOL MetricOk = FALSE;
		if (auto Dc = GetDC(Tool))
		{
			const auto Old = SelectObject(Dc, Font);
			MetricOk = GetTextMetricsW(Dc, &Metrics);
			SelectObject(Dc, Old);
			ReleaseDC(Tool, Dc);
		}
		std::fprintf(stderr,
			"IMAGE_LAYOUT_FAILURE role=%s screen=%ld,%ld,%ld,%ld mapped=%ld,%ld,%ld,%ld expected=%ld,%ld,%ld,%ld client=%ld,%ld,%ld,%ld button=%u,%u font=%p metrics_ok=%d font_height=%ld\n",
			Role, Screen.left, Screen.top, Screen.right, Screen.bottom, Mapped.left, Mapped.top, Mapped.right, Mapped.bottom, Expected.left,
			Expected.top, Expected.right, Expected.bottom, Client.left, Client.top, Client.right, Client.bottom, LOWORD(Button), HIWORD(Button), Font,
			MetricOk, Metrics.tmHeight);
	}
	IMAGE_CHECK(Matches);
}

void ImageCommandMinimum(TImageListDialog& D)
{
	const auto Geometry = D.GetGeometry();
	const auto Revision = Detail::TLayoutTestAccess::GeometryRevision(D);
	for (auto* Bar : { &ImageDialogAccess::Toolbar(D), &ImageDialogAccess::VariantToolbar(D), &ImageDialogAccess::ProfileToolbar(D),
			 &ImageDialogAccess::HistoryToolbar(D) })
	{
		const auto BarGeometry = Bar->GetGeometry();
		const auto Count = Bar->GetItemCount();
		RECT Initial{}, Client{};
		IMAGE_CHECK(GetClientRect(Bar->GetHandle(), &Initial));
		auto& Extra = Bar->AddItem(TToolBarButtonStyle::Push);
		const auto Measure = [&](std::size_t Length)
		{
			Extra.SetLocalPresentation(TToolBarButtonStyle::Push, std::wstring(Length, L'W'), L"", -1, true, false);
			SIZE Size{};
			IMAGE_CHECK(NativeSendMessage(Bar->GetHandle(), TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Size)));
			return Size.cx;
		};
		// Exceed this bar's initial width by one character, leaving room for the editor to grow.
		const auto Base = Measure(8);
		const auto Advance = Measure(16) - Base;
		IMAGE_CHECK(Advance > 0);
		const auto Width = Measure(9 + std::max(0L, Initial.right - Base) * 8 / Advance);
		Detail::SizeEditorForCommands(D, *Bar);
		SIZE Content{};
		IMAGE_CHECK(GetClientRect(Bar->GetHandle(), &Client));
		IMAGE_CHECK(Width > Initial.right && Client.right >= Width);
		for (std::size_t I = 0; I < Bar->GetItemCount(); ++I)
		{
			const auto Bounds = Bar->GetItemRect(I).value();
			IMAGE_CHECK(Bounds.Left >= 0 && Bounds.Left + Bounds.Width <= Client.right);
		}
		IMAGE_CHECK(D.GetGeometry() == Geometry && Bar->GetGeometry() == BarGeometry && Detail::TLayoutTestAccess::GeometryRevision(D) == Revision);
		Bar->Erase(Extra);
		Detail::SizeEditorForCommands(D, *Bar);
		IMAGE_CHECK(Bar->GetItemCount() == Count);
		const auto Original = reinterpret_cast<HFONT>(NativeSendMessage(Bar->GetHandle(), WM_GETFONT, 0, 0));
		const auto Operand = Detail::ProjectNativeFont(TSystemMessageFont{}, TDpi(192));
		const auto Font = CreateFontIndirectW(&Operand);
		IMAGE_CHECK(Font);
		NativeSendMessage(Bar->GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
		Detail::SizeEditorForCommands(D, *Bar);
		LOGFONTW Realized{};
		IMAGE_CHECK(GetObjectW(reinterpret_cast<HFONT>(NativeSendMessage(Bar->GetHandle(), WM_GETFONT, 0, 0)), sizeof(Realized), &Realized) ==
			sizeof(Realized));
		IMAGE_CHECK(Realized.lfHeight == Operand.lfHeight && GetClientRect(Bar->GetHandle(), &Client));
		IMAGE_CHECK(NativeSendMessage(Bar->GetHandle(), TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Content)) && Client.right >= Content.cx);
		const auto Images = Bar->GetImages();
		const auto Image192 = Images.Get()->AcquireNativeView(TDpi(192));
		IMAGE_CHECK(Image192.GetPixelSize() == LogicalToPixels(Images.Get()->GetDisplaySize(), TDpi(192)));
		IMAGE_CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(Bar->GetHandle(), TB_GETIMAGELIST, 0, 0)) ==
			Images.Get()->AcquireNativeView(*Bar->GetWindowDpi()).GetHandle());
		NativeSendMessage(Bar->GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Original), FALSE);
		Detail::SizeEditorForCommands(D, *Bar);
		IMAGE_CHECK(DeleteObject(Font));
		IMAGE_CHECK(D.GetGeometry() == Geometry && Bar->GetGeometry() == BarGeometry);
	}
	IMAGE_CHECK(D.GetGeometry() == Geometry && Detail::TLayoutTestAccess::GeometryRevision(D) == Revision);
	std::printf(
		"IMAGE_EDITOR_COMMAND_MINIMUM bars=4 measured_width=1 contained=1 canonical_unchanged=1 explicit_font_image_operands=192 hwnd_dpi=%u\n",
		D.GetWindowDpi()->GetValue());
}

void ImageLayout(TImageListDialog& D, bool Edit)
{
	const auto Px = [&](int Value)
	{
		return NativeLength(D, Value);
	};
	RECT Client{}, Bar{};
	IMAGE_CHECK(GetClientRect(D.GetHandle(), &Client));
	auto& Toolbar = ImageDialogAccess::Toolbar(D);
	IMAGE_CHECK(GetWindowRect(Toolbar.GetHandle(), &Bar));
	SetLastError(0);
	const auto Map = MapWindowPoints(HWND_DESKTOP, D.GetHandle(), reinterpret_cast<POINT*>(&Bar), 2);
	IMAGE_CHECK(Map || !GetLastError());
	if (Edit)
		ImageLayoutRect(D, Toolbar, RECT{ Px(12), Px(8), Client.right - Px(12), Px(8) + Bar.bottom - Bar.top }, "toolbar");
	else
		IMAGE_CHECK(!Toolbar.GetVisible());
	RECT History{};
	IMAGE_CHECK(GetWindowRect(ImageDialogAccess::HistoryToolbar(D).GetHandle(), &History));
	SetLastError(0);
	const auto HistoryMap = MapWindowPoints(HWND_DESKTOP, D.GetHandle(), reinterpret_cast<POINT*>(&History), 2);
	IMAGE_CHECK(HistoryMap || !GetLastError());
	if (Edit)
	{
		auto& Import = static_cast<TPanel&>(*D.FindComponent("ImageImportOptions"));
		ImageLayoutRect(D, Import, RECT{ Px(12), History.bottom + Px(6), Client.right - Px(12), History.bottom + Px(38) }, "import alpha row");
		auto& Label = static_cast<TLabel&>(*D.FindComponent("ImageImportAlphaLabel"));
		auto& Alpha = ImageDialogAccess::ImportAlpha(D);
		IMAGE_CHECK(Label.GetCaption() == L"Bitmap import alpha" && Alpha.GetItemCount() == 3);
		IMAGE_CHECK(Alpha.GetItem(0) == L"Opaque" && Alpha.GetItem(1) == L"Straight" && Alpha.GetItem(2) == L"Premultiplied");
		ImageLayoutRect(D, Label, RECT{ Px(12), History.bottom + Px(10), Px(182), History.bottom + Px(34) }, "import alpha label");
		const auto Geometry = std::get<TChildGeometry>(Alpha.GetGeometry());
		IMAGE_CHECK(!Geometry.Height && Geometry.Width == 230 && Geometry.Position == (TLogicalPoint{ 176, 0 }));
		const auto Height = Alpha.GetNativeBounds()->Height;
		ImageLayoutRect(D, Alpha, RECT{ Px(188), History.bottom + Px(6), Px(418), History.bottom + Px(6) + Height }, "import alpha intrinsic combo");
	}
	const LONG HelpTop = Edit ? History.bottom + Px(38) : Px(14), GridTop = HelpTop + Px(46);
	ImageLayoutRect(D, ImageDialogAccess::Help(D), RECT{ Px(12), HelpTop, Client.right - Px(12), HelpTop + Px(42) }, "help");
	ImageLayoutRect(D, ImageDialogAccess::Grid(D), RECT{ Px(12), GridTop, Px(242), Client.bottom - Px(80) }, "asset grid");
	auto& Variants = ImageDialogAccess::Variants(D);
	RECT VariantBounds{}, GridBounds{};
	IMAGE_CHECK(GetWindowRect(Variants.GetHandle(), &VariantBounds) && GetWindowRect(ImageDialogAccess::Grid(D).GetHandle(), &GridBounds));
	IMAGE_CHECK(VariantBounds.left > GridBounds.right && VariantBounds.right > VariantBounds.left && VariantBounds.bottom > VariantBounds.top);
	for (std::size_t I = 0; I < 4; ++I)
	{
		RECT Preview{};
		IMAGE_CHECK(GetWindowRect(ImageDialogAccess::PreviewControl(D, I).GetHandle(), &Preview));
		IMAGE_CHECK(Preview.left >= VariantBounds.left && Preview.right <= VariantBounds.right && Preview.bottom > Preview.top);
	}
	const auto Size = PixelsToLogical(TPixelSize{ Client.right, Client.bottom }, *D.GetWindowDpi());
	const auto Bottom = Px(Size.Height), Right = Px(Size.Width);
	ImageLayoutRect(D, ImageDialogAccess::StatusControl(D), RECT{ Px(12), Bottom - Px(74), Right - Px(12), Bottom - Px(46) }, "status");
	ImageLayoutRect(D, ImageDialogAccess::None(D), RECT{ Px(12), Bottom - Px(40), Px(102), Bottom - Px(12) }, "none");
	ImageLayoutRect(D, ImageDialogAccess::Ok(D), RECT{ Right - Px(204), Bottom - Px(40), Right - Px(114), Bottom - Px(12) }, "ok");
	ImageLayoutRect(D, ImageDialogAccess::Cancel(D), RECT{ Right - Px(102), Bottom - Px(40), Right - Px(12), Bottom - Px(12) }, "cancel");
}

void ImageFontResizeOperands(TImageListDialog& Dialog, TToolBar& Bar, TPixelBounds Before, HFONT Original, HFONT Large)
{
	const auto Now = Bar.GetNativeBounds().value();
	SIZE Maximum{};
	const auto MaxOk = NativeSendMessage(Bar.GetHandle(), TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Maximum));
	const auto Buttons = NativeSendMessage(Bar.GetHandle(), TB_GETBUTTONSIZE, 0, 0);
	const auto Current = reinterpret_cast<HFONT>(NativeSendMessage(Bar.GetHandle(), WM_GETFONT, 0, 0));
	const auto Snapshot = Detail::TFormTestAccess::PresentationSession(Dialog);
	std::printf(
		"IMAGE_FONT_RESIZE root=%llu hwnd=%p toolbar=%p dpi=%u before=%d,%d,%d,%d after=%d,%d,%d,%d max_ok=%lld maximum=%ld,%ld buttons=%u,%u generation=%llu eligible=%d enabled=%d layout_pending=%d session_holds=%u roots=%zu\n",
		static_cast<unsigned long long>(Dialog.GetIdentity()), Dialog.GetHandle(), Bar.GetHandle(), GetDpiForWindow(Bar.GetHandle()), Before.Left,
		Before.Top, Before.Width, Before.Height, Now.Left, Now.Top, Now.Width, Now.Height, static_cast<long long>(MaxOk), Maximum.cx, Maximum.cy,
		LOWORD(Buttons), HIWORD(Buttons), static_cast<unsigned long long>(Detail::TFormTestAccess::PresentationGeneration(Dialog)),
		Detail::TFormAccess::Eligible(Dialog), IsWindowEnabled(Dialog.GetHandle()), Bar.GetLayoutPending(), Snapshot.LayoutHolds,
		Snapshot.Roots.size());
	const auto Font = [&](const char* Name, HFONT Handle)
	{
		LOGFONTW Value{};
		const auto Read = GetObjectW(Handle, sizeof(Value), &Value);
		std::printf("IMAGE_FONT_OPERAND role=%s handle=%p read=%d height=%ld weight=%ld face=%ls\n", Name, Handle, Read, Value.lfHeight,
			Value.lfWeight, Value.lfFaceName);
	};
	Font("original", Original);
	Font("large", Large);
	Font("current", Current);
	const auto Authored = [&](const char* Name, const TFontValue& Value)
	{
		std::printf("IMAGE_AUTHORED_FONT role=%s kind=%zu", Name, Value.index());
		if (const auto* Explicit = std::get_if<TExplicitFont>(&Value))
			std::printf(" family=%ls points64=%d weight=%d", Explicit->Family.c_str(), Explicit->PointSize64, Explicit->Weight);
		std::fputc(10, stdout);
	};
	Authored("toolbar", Bar.GetFont());
	Authored("dialog", Dialog.GetFont());
	for (const auto& Root : Snapshot.Roots)
		std::printf("IMAGE_PRESENTATION_ROOT id=%llu hwnd=%p generation=%llu native_generation=%llu runtime=%d pending=%d held_nodes=%zu self=%d\n",
			static_cast<unsigned long long>(Root.Identity), Root.Window, static_cast<unsigned long long>(Root.Generation),
			static_cast<unsigned long long>(Root.NativeGeneration), Root.Runtime, Root.Pending, Root.HeldNodes,
			Root.Identity == Dialog.GetIdentity());
}

void ImageFontFailureNativeLayout(TToolBar& Bar)
{
	const auto Window = Bar.GetHandle();
	const auto Font = reinterpret_cast<HFONT>(NativeSendMessage(Window, WM_GETFONT, 0, 0));
	const auto Dc = GetDC(Window);
	const auto Saved = Dc ? SaveDC(Dc) : 0;
	TEXTMETRICW Metrics{};
	SIZE Widest{};
	std::wstring_view Caption;
	bool Extents = true;
	const auto Selected = Saved ? SelectObject(Dc, Font) : nullptr;
	const auto Measured = Selected && Selected != HGDI_ERROR ? GetTextMetricsW(Dc, &Metrics) : FALSE;
	if (Measured)
		for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
		{
			const auto Text = Bar.GetItem(I).GetCaption();
			SIZE Size{};
			const auto Read = GetTextExtentPoint32W(Dc, Text.data(), static_cast<int>(Text.size()), &Size);
			Extents = Extents && Read;
			if (Read && Size.cx > Widest.cx)
			{
				Widest = Size;
				Caption = Text;
			}
		}
	const auto Restored = Saved ? RestoreDC(Dc, Saved) : FALSE;
	const auto Released = Dc ? ReleaseDC(Window, Dc) : 0;
	std::printf(
		"IMAGE_FONT_FAILURE_DC hwnd=%p font=%p dc=%p saved=%d selected=%p measured=%d height=%ld ascent=%ld descent=%ld internal=%ld average=%ld maximum=%ld extents=%d widest=%ld,%ld caption=%.*ls restored=%d released=%d\n",
		Window, Font, Dc, Saved, Selected, Measured, Metrics.tmHeight, Metrics.tmAscent, Metrics.tmDescent, Metrics.tmInternalLeading,
		Metrics.tmAveCharWidth, Metrics.tmMaxCharWidth, Extents, Widest.cx, Widest.cy, static_cast<int>(Caption.size()),
		Caption.data() ? Caption.data() : L"", Restored, Released);
	const auto Before = Bar.GetNativeBounds().value();
	const auto Procedure = reinterpret_cast<WNDPROC>(GetClassLongPtrW(Window, GCLP_WNDPROC));
	if (Procedure)
		CallWindowProcW(Procedure, Window, TB_AUTOSIZE, 0, 0);
	SIZE Maximum{};
	const auto MaxOk = NativeSendMessage(Window, TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Maximum));
	const auto Buttons = NativeSendMessage(Window, TB_GETBUTTONSIZE, 0, 0);
	const auto After = Bar.GetNativeBounds().value();
	std::printf(
		"IMAGE_FONT_FAILURE_AUTOSIZE hwnd=%p native_proc=%p noresize=%d maximum_ok=%lld maximum=%ld,%ld buttons=%u,%u before=%d,%d,%d,%d after=%d,%d,%d,%d\n",
		Window, reinterpret_cast<void*>(Procedure), (GetWindowLongPtrW(Window, GWL_STYLE) & CCS_NORESIZE) != 0, static_cast<long long>(MaxOk),
		Maximum.cx, Maximum.cy, LOWORD(Buttons), HIWORD(Buttons), Before.Left, Before.Top, Before.Width, Before.Height, After.Left, After.Top,
		After.Width, After.Height);
	for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
	{
		RECT Rect{};
		const auto Read = NativeSendMessage(Window, TB_GETITEMRECT, I, reinterpret_cast<LPARAM>(&Rect));
		std::printf("IMAGE_FONT_FAILURE_ITEM index=%zu read=%lld rect=%ld,%ld,%ld,%ld\n", I, static_cast<long long>(Read), Rect.left, Rect.top,
			Rect.right, Rect.bottom);
	}
	const auto Padding = NativeSendMessage(Window, TB_GETPADDING, 0, 0);
	const auto BitmapFlags = NativeSendMessage(Window, TB_GETBITMAPFLAGS, 0, 0);
	const auto Extended = NativeSendMessage(Window, TB_GETEXTENDEDSTYLE, 0, 0);
	TBMETRICS BarMetrics{};
	BarMetrics.cbSize = sizeof(BarMetrics);
	BarMetrics.dwMask = TBMF_PAD | TBMF_BARPAD | TBMF_BUTTONSPACING;
	const auto ReadMetrics = NativeSendMessage(Window, TB_GETMETRICS, 0, reinterpret_cast<LPARAM>(&BarMetrics));
	std::printf(
		"IMAGE_FONT_FAILURE_STATE style=%llx exstyle=%llx toolbar_extended=%llx padding=%u,%u bitmap_flags=%llx metrics_ok=%lld mask=%lx pad=%d,%d bar_pad=%d,%d spacing=%d,%d theme=%p visible=%d\n",
		static_cast<unsigned long long>(GetWindowLongPtrW(Window, GWL_STYLE)),
		static_cast<unsigned long long>(GetWindowLongPtrW(Window, GWL_EXSTYLE)), static_cast<unsigned long long>(Extended), LOWORD(Padding),
		HIWORD(Padding), static_cast<unsigned long long>(BitmapFlags), static_cast<long long>(ReadMetrics), BarMetrics.dwMask, BarMetrics.cxPad,
		BarMetrics.cyPad, BarMetrics.cxBarPad, BarMetrics.cyBarPad, BarMetrics.cxButtonSpacing, BarMetrics.cyButtonSpacing, GetWindowTheme(Window),
		IsWindowVisible(Window));
	if (Procedure)
		CallWindowProcW(Procedure, Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
	SIZE ResentMaximum{};
	const auto ResentMaxOk = NativeSendMessage(Window, TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&ResentMaximum));
	const auto ResentButtons = NativeSendMessage(Window, TB_GETBUTTONSIZE, 0, 0);
	std::printf("IMAGE_FONT_FAILURE_RESEND font=%p redraw=0 maximum_ok=%lld maximum=%ld,%ld buttons=%u,%u\n", Font,
		static_cast<long long>(ResentMaxOk), ResentMaximum.cx, ResentMaximum.cy, LOWORD(ResentButtons), HIWORD(ResentButtons));
	for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
	{
		RECT Rect{};
		const auto Read = NativeSendMessage(Window, TB_GETITEMRECT, I, reinterpret_cast<LPARAM>(&Rect));
		std::printf("IMAGE_FONT_FAILURE_RESEND_ITEM index=%zu read=%lld rect=%ld,%ld,%ld,%ld\n", I, static_cast<long long>(Read), Rect.left, Rect.top,
			Rect.right, Rect.bottom);
	}
}

void LargeImageProfile()
{
	TFixture F;
	auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(F.Ui));
	TImageListDialogOptions Options;
	Options.ProfileEditable = true;
	Options.SourceSize = { 1024, 16 };
	Options.DisplaySize = { 64, 1 };
	const std::vector<std::byte> Pixels(1024 * 16 * 3, std::byte{ 117 });
	Options.Images = TImageCollection(std::array{ TImageAsset(TImageEntry(TBitmapImageView{ 1024, 16, TBitmapAlphaMode::Opaque, Pixels, {} })) });
	Options.SelectedIndex = 0;
	ImageDialogActor = [&](TImageListDialog& D)
	{
		IMAGE_CHECK(ImageDialogAccess::ProfileField(D, 0).GetEditText() == L"1024");
		IMAGE_CHECK(SetWindowTextW(ImageDialogAccess::ProfileField(D, 2).GetHandle(), L"320"));
		IMAGE_CHECK(SetWindowTextW(ImageDialogAccess::ProfileField(D, 3).GetHandle(), L"5"));
		ImageDialogAccess::ProfileToolbar(D).GetItem(0).GetAction().Get()->Execute();
		IMAGE_CHECK(!ImageDialogAccess::Error(D) && ImageDialogAccess::Draft(D).DisplaySize == (TLogicalSize{ 320, 5 }));
		const auto Preview = ImageDialogAccess::PreviewView(D, 2);
		IMAGE_CHECK(Preview && Preview->GetPixelSize() == LogicalToPixels(TLogicalSize{ 320, 5 }, TDpi(144)));
		ImageButton(ImageDialogAccess::Ok(D));
	};
	ImageDialogAccess::Opened(ImageOpened);
	const auto Result = Dialog->Execute(*F.Shell, Options, SW_HIDE);
	ImageDialogAccess::Opened(nullptr);
	ImageDialogActor = {};
	IMAGE_CHECK(Result.Value);
	const auto& Value = std::get<TImageListEditValue>(*Result.Value);
	IMAGE_CHECK(Value.Images == Options.Images && Value.DisplaySize == (TLogicalSize{ 320, 5 }));
}

void ImageEditorWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	auto Seed = F.Session().BeginEdit("Image editor fixture");
	const auto NativeSource = ImageFixture::NativeCollection().GetAsset(4);
	const std::array InitialEntries{ ImageFixture::Collection().GetAsset(0), ImageFixture::Collection().GetAsset(1), NativeSource };
	const auto Images = Seed.Insert("TImageList", F.Root(), {}, "Images", false,
		std::array{ TFormProperty{ "Images", TImageCollection(InitialEntries) }, TFormProperty{ "ColorDepth", std::int64_t{ 16 } } });
	const auto List = Seed.Insert("TActionList", F.Root(), {}, "Actions", false, std::array{ TFormProperty{ "Images", TDocumentReference(Images) } });
	const auto First = Seed.Insert("TAction", List, {}, "First", false, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ 2 } } });
	const auto Second = Seed.Insert("TAction", List, {}, "Second", false, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ 0 } } });
	IMAGE_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	F.Select(Images);
	IMAGE_CHECK(F.Control<TListView>("Toolbox").FindItem("TImageList") && F.Control<TListView>("ComponentTray").FindItem(Images));
	IMAGE_CHECK(F.Row("Images").Editor == TPropertyEditorKind::Dialog && !F.Row("Images").ReadOnly && !F.Row("SourceWidth").ReadOnly &&
		!F.Row("SourceHeight").ReadOnly && !F.Row("ColorDepth").ReadOnly);
	IMAGE_CHECK(F.Row("Images").Value == L"3 images, 16×16 source px, 16×16 display units, RGB16");
	const auto Saved = F.Snapshot();
	F.Session().PrepareSavedMarker(Saved).Publish();
	const auto History = F.Session().GetUndoCount();
	const auto Good = Directory / L"image-✓.png", Bad = Directory / L"invalid-image.png";
	{
		std::ofstream File(Good, std::ios::binary);
		const auto Bytes = ImageFixture::Bytes(PngFixtures::Transparent);
		File.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
	}
	{
		std::ofstream File(Bad, std::ios::binary);
		File << "invalid";
	}
	TImageListEditValue BeforeInput({ 16, 16 }, { 16, 16 }, TImageColorDepth::Color16);
	std::string SelectedKey;
	std::function<void(TImageListDialog&, unsigned)> Steps;
	Steps = [&](TImageListDialog& D, unsigned Step)
	{
		const auto Next = [&, NextStep = Step + 1](TImageListDialog& NextDialog)
		{
			Steps(NextDialog, NextStep);
		};
		auto& Grid = ImageDialogAccess::Grid(D);
		switch (Step)
		{
			case 0:
			{
				IMAGE_CHECK(
					!IsWindowVisible(D.GetHandle()) && GetWindow(D.GetHandle(), GW_OWNER) == S.GetHandle() && !IsWindowEnabled(S.GetHandle()));
				auto& Bar = ImageDialogAccess::Toolbar(D);
				IMAGE_CHECK(Grid.GetStyle() == TListViewStyle::Icon && Grid.GetItems().GetCount() == 3 && Bar.GetItemCount() == 7);
				CommandGlyphOracle::CheckToolbar(Bar,
					{ { 0, 0, "command-import.ico" }, { 1, 1, "command-replace.ico" }, { 3, 2, "delete.ico" }, { 5, 3, "menu-move-up.ico" },
						{ 6, 4, "menu-move-down.ico" } });
				ImageCommandMinimum(D);
				ImageLayout(D, true);
				const auto BarGeometry = Bar.GetGeometry(), HelpGeometry = ImageDialogAccess::Help(D).GetGeometry(),
						   GridGeometry = Grid.GetGeometry();
				const auto FormGeometry = std::get<TFormGeometry>(D.GetGeometry());
				auto Larger = FormGeometry;
				Larger.ClientSize.Width += 37;
				Larger.ClientSize.Height += 23;
				D.SetGeometry(Larger);
				ImageLayout(D, true);
				D.SetGeometry(FormGeometry);
				ImageLayout(D, true);
				const auto OriginalFont = reinterpret_cast<HFONT>(NativeSendMessage(Bar.GetHandle(), WM_GETFONT, 0, 0));
				LOGFONTW Font{};
				IMAGE_CHECK(GetObjectW(OriginalFont, sizeof(Font), &Font));
				Font.lfHeight = -NativeLength(Bar, 26);
				const auto LargeFont = CreateFontIndirectW(&Font);
				IMAGE_CHECK(LargeFont);
				const auto BeforeFontBounds = Bar.GetNativeBounds().value();
				const auto OldHeight = BeforeFontBounds.Height;
				bool FontGrew = false;
				{
					TImageToolbarTrace Trace;
					NativeSendMessage(Bar.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(LargeFont), FALSE);
					Bar.AutoSize();
					ImageLayout(D, true);
					ImageFontResizeOperands(D, Bar, BeforeFontBounds, OriginalFont, LargeFont);
					FontGrew = Bar.GetNativeBounds()->Height > OldHeight;
					TImageToolbarTrace::Print(Bar.GetHandle(), FontGrew);
				}
				if (!FontGrew)
					ImageFontFailureNativeLayout(Bar);
				IMAGE_CHECK(FontGrew);
				NativeSendMessage(Bar.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(OriginalFont), FALSE);
				Bar.AutoSize();
				IMAGE_CHECK(DeleteObject(LargeFont));
				ImageLayout(D, true);
				IMAGE_CHECK(Bar.GetGeometry() == BarGeometry && ImageDialogAccess::Help(D).GetGeometry() == HelpGeometry &&
					Grid.GetGeometry() == GridGeometry && D.GetGeometry() == TControlGeometry(FormGeometry));
				std::printf("IMAGE_LAYOUT_CANONICAL resize_and_font=1 unchanged=1 dpi=%u\n", D.GetWindowDpi()->GetValue());
				wchar_t Class[64]{};
				IMAGE_CHECK(GetClassNameW(Bar.GetHandle(), Class, 64) && std::wstring_view(Class) == TOOLBARCLASSNAMEW);
				IMAGE_CHECK(Grid.GetLargeImages().Get()->GetSourceSize() == (TPixelSize{ 16, 16 }) &&
					Grid.GetLargeImages().Get()->GetColorDepth() == TImageColorDepth::Color16 &&
					reinterpret_cast<HIMAGELIST>(NativeSendMessage(Grid.GetHandle(), LVM_GETIMAGELIST, LVSIL_NORMAL, 0)) ==
						Grid.GetLargeImages().Get()->AcquireNativeView(*Grid.GetWindowDpi()).GetHandle());
				const auto Spacing = Grid.GetIconSpacing();
				IMAGE_CHECK(Spacing && Spacing->Width >= 40 && Spacing->Height > 40);

				ImageSelect(D, 2,
					[&, Next](TImageListDialog& Selected)
					{
						ImageSelectionReceipt(Selected, 2);
						auto& Help = ImageDialogAccess::Help(Selected);
						for (std::size_t I = 0; I < 4; ++I)
						{
							const auto Info = ImageDialogAccess::PreviewInfo(Selected, I);
							IMAGE_CHECK(Info && Info->DestinationDependentPixels == 64);
							auto& Label = RequireComponent<TLabel>(Selected, "ImagePreviewLabel" + std::to_string(I));
							wchar_t NativeText[256]{};
							IMAGE_CHECK(GetWindowTextW(Label.GetHandle(), NativeText, 256) > 0 &&
								std::wstring_view(NativeText).find(L"64 pixels use the background") != std::wstring_view::npos);
						}
						const auto CheckPreviews = [&]
						{
							for (const auto I : { 0u, 3u })
							{
								RECT Bounds{};
								IMAGE_CHECK(GetClientRect(ImageDialogAccess::PreviewControl(Selected, I).GetHandle(), &Bounds));
								const auto View = ImageDialogAccess::PreviewView(Selected, I);
								IMAGE_CHECK(View);
								IMAGE_CHECK(Bounds.right >= View->GetPixelSize().Width && Bounds.bottom >= View->GetPixelSize().Height);
							}
						};
						CheckPreviews();
						std::printf("IMAGE_EDITOR_PREVIEW_FIT operands=96,192 native_views=1 hwnd_dpi=%u\n", Selected.GetWindowDpi()->GetValue());
						IMAGE_CHECK(Help.GetCaption().find(L"Each image needs a copy at the source size") != std::wstring_view::npos);
						const auto Fit = [&]
						{
							RECT Client{};
							IMAGE_CHECK(GetClientRect(Help.GetHandle(), &Client));
							auto Text = Client;
							const auto Dc = GetDC(Help.GetHandle());
							IMAGE_CHECK(Dc);
							const auto Font = reinterpret_cast<HFONT>(NativeSendMessage(Help.GetHandle(), WM_GETFONT, 0, 0));
							const auto Saved = SaveDC(Dc);
							IMAGE_CHECK(Saved);
							if (Font)
								IMAGE_CHECK(SelectObject(Dc, Font));
							const auto Caption = Help.GetCaption();
							IMAGE_CHECK(DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Text, DT_CALCRECT | DT_WORDBREAK));
							IMAGE_CHECK(RestoreDC(Dc, Saved));
							IMAGE_CHECK(ReleaseDC(Help.GetHandle(), Dc));
							IMAGE_CHECK(Text.bottom <= Client.bottom && Text.right <= Client.right);
						};
						Fit();
						const auto Before = std::get<TFormGeometry>(Selected.GetGeometry());
						auto Minimum = Before;
						Minimum.ClientSize.Width = Selected.GetMinWidth();
						// Exercise the compact work area even on a large desktop.
						const auto PreferredHeight = Selected.GetMinHeight();
						Minimum.ClientSize.Height = 556;
						Selected.SetMinHeight(0);
						Selected.SetGeometry(Minimum);
						Fit();
						CheckPreviews();
						Selected.SetGeometry(Before);
						Selected.SetMinHeight(PreferredHeight);
						IMAGE_CHECK(ImageDialogAccess::Draft(Selected).Images.GetAsset(2) == NativeSource);
						ImageSelect(Selected, 1, Next);
					});
				break;
			}
			case 1:
				ImageSelectionReceipt(D, 1);
				BeforeInput = ImageDialogAccess::Draft(D);
				SelectedKey = Grid.GetSelectedKey();
				ImageDialogAccess::Import(D, Bad, false);
				IMAGE_CHECK(ImageDialogAccess::Draft(D) == BeforeInput && Grid.GetSelectedKey() == SelectedKey &&
					ImageDialogAccess::Status(D).find(L"invalid-image.png") != std::wstring_view::npos);
				IMAGE_CHECK(ImageDialogAccess::Error(D) != nullptr);
				ImageDialogAccess::Import(D, Good, true);
				IMAGE_CHECK(ImageDialogAccess::Draft(D).OriginalToFinal == BeforeInput.OriginalToFinal && Grid.GetSelectedKey() == SelectedKey &&
					ImageDialogAccess::Draft(D).Images.GetAsset(1).GetVariant(0) ==
						ImageFixture::Entry(ImageFixture::Bytes(PngFixtures::Transparent)));
				ImageTool(D, 3, Next);
				break;
			case 2:
				IMAGE_CHECK(ImageDialogAccess::Draft(D).Images.GetCount() == 2);
				ImageSelect(D, 1, Next);
				break;
			case 3:
				ImageSelectionReceipt(D, 1);
				ImageTool(D, 5, Next);
				break;
			case 4:
			{
				const auto Candidate = ImageDialogAccess::Draft(D);
				IMAGE_CHECK(Candidate.OriginalToFinal == std::vector<std::optional<std::size_t>>({ 1, {}, 0 }));
				IMAGE_CHECK(ImageDialogAccess::Status(D).find(L"Image references to update in this document: 2") != std::wstring_view::npos);
				IMAGE_CHECK(&F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == History);
				ImageButton(ImageDialogAccess::Ok(D));
				break;
			}
			default:
				throw std::logic_error("Unexpected image fixture continuation.");
		}
	};
	{
		ImageEdit(F, "Images",
			[&](TImageListDialog& D)
			{
				IMAGE_CHECK(F.Status() == L"An editor or question is open.");
				StatusHistoryCommands(F, true);
				Steps(D, 0);
			});
	}
	IMAGE_CHECK(F.Session().GetUndoCount() == History + 1 &&
		std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), First), "ImageIndex")) == 0 &&
		std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), Second), "ImageIndex")) == 1);
	const auto Accepted = F.Snapshot();
	IMAGE_CHECK(IsWindowEnabled(S.GetHandle()) && F.Session().IsContentModified());
	IMAGE_CHECK(std::get<TImageCollection>(Value(Node(Accepted.GetDocument(), Images), "Images")).GetAsset(0) == NativeSource);
	F.Click(K::Undo);
	IMAGE_CHECK(F.Snapshot().GetDocument() == Saved.GetDocument() && !F.Session().IsContentModified());
	F.Click(K::Redo);
	IMAGE_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Select(Images);
	const auto Noop = F.Snapshot();
	const auto NoopHistory = F.Session().GetUndoCount();
	ImageEdit(F, "Images",
		[&](TImageListDialog& D)
		{
			ImageButton(ImageDialogAccess::Ok(D));
		});
	IMAGE_CHECK(&F.Snapshot().GetDocument() == &Noop.GetDocument() && F.Session().GetUndoCount() == NoopHistory);
	ImageEdit(F, "Images",
		[&](TImageListDialog& D)
		{
			ImageDialogAccess::Import(D, Good, false);
			ImageButton(ImageDialogAccess::Cancel(D));
		});
	IMAGE_CHECK(&F.Snapshot().GetDocument() == &Noop.GetDocument() && F.Session().GetUndoCount() == NoopHistory);
	F.Select(First);
	IMAGE_CHECK(F.Row("ImageIndex").Editor == TPropertyEditorKind::Dialog);
	ImageEdit(F, "ImageIndex",
		[&](TImageListDialog& D)
		{
			IMAGE_CHECK(!ImageDialogAccess::Toolbar(D).GetVisible() && ImageDialogAccess::None(D).GetVisible());
			IMAGE_CHECK(ImageDialogAccess::Grid(D).GetLargeImages().Get()->GetColorDepth() == TImageColorDepth::Color16);
			ImageLayout(D, false);
			const auto Before = ImageDialogAccess::Draft(D);
			ImageDialogAccess::Import(D, Good, false);
			IMAGE_CHECK(ImageDialogAccess::Draft(D) == Before);
			ImageButton(ImageDialogAccess::None(D));
			ImageButton(ImageDialogAccess::Ok(D));
		});
	IMAGE_CHECK(std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), First), "ImageIndex")) == -1);
	ImageEdit(F, "ImageIndex",
		[&](TImageListDialog& D)
		{
			ImageSelect(D, 1,
				[](TImageListDialog& Next)
				{
					ImageSelectionReceipt(Next, 1);
					ImageButton(ImageDialogAccess::Ok(Next));
				});
		});
	IMAGE_CHECK(std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), First), "ImageIndex")) == 1);
	F.Select(Images);
	const auto BeforeStale = F.Session().GetUndoCount();
	ImageEdit(F, "Images",
		[&](TImageListDialog& D)
		{
			auto Change = F.Session().BeginEdit("Reentrant action index");
			Change.SetProperties(First, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ 0 } } });
			IMAGE_CHECK(F.Session().Commit(std::move(Change)));
			Access::Settle(S);
			ImageDialogAccess::Import(D, Good, false);
		});
	IMAGE_CHECK(F.Session().GetUndoCount() == BeforeStale + 1 && !F.Grid("Images").HasPendingEdit());
	F.Session().Select(std::array<std::string_view, 2>{ Images, List });
	Access::Settle(S);
	IMAGE_CHECK(!F.App.GetLastException() && !F.Questions);
	Fs::remove(Good);
	Fs::remove(Bad);
}

void ImageEditorReadOnlyProfileBoundary()
{
	TFixture F;
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	auto Dialog = MakeComponent<TImageListDialog>(TConstructionContext(F.Ui));
	TImageListDialogOptions Options;
	Options.Images = ImageFixture::Collection();
	Options.ProfileEditable = false;
	ImageDialogActor = [&](TImageListDialog& D)
	{
		const auto Draft = ImageDialogAccess::Draft(D);
		auto Submitted = Draft;
		Submitted.DisplaySize = { 24, 24 };
		ImageDialogAccess::Submit(D, Submitted);
		bool Typed = false;
		try
		{
			if (const auto Error = ImageDialogAccess::Error(D))
				std::rethrow_exception(Error);
		}
		catch (const TImageError& Error)
		{
			Typed = Error.GetCode() == TImageErrorCode::ProfileReadOnly;
		}
		IMAGE_CHECK(Typed && D.GetDialogActive() && ImageDialogAccess::Draft(D) == Draft &&
			ImageDialogAccess::Status(D).find(L"read-only") != std::wstring_view::npos);
		ImageButton(ImageDialogAccess::Cancel(D));
	};
	ImageDialogAccess::Opened(ImageOpened);
	const auto Result = Dialog->Execute(*F.Shell, Options, SW_HIDE);
	ImageDialogAccess::Opened(nullptr);
	ImageDialogActor = {};
	IMAGE_CHECK(Result.Result == TModalResult::Cancelled && !Result.Value && F.Snapshot().GetDocument() == Before.GetDocument() &&
		F.Session().GetUndoCount() == History && !F.App.GetLastException());
	std::puts("IMAGE_PROFILE_ACCEPT_POLICY bypassed_ui=1 typed_refusal=1 draft_unchanged=1 parent_unchanged=1");
}

void ImageEditorRoutes()
{
	TFixture F;
	auto& S = *F.Shell;
	auto Seed = F.Session().BeginEdit("Image route fixture");
	const auto Image =
		Seed.Insert("TImageList", F.Root(), {}, "RouteImages", false, std::array{ TFormProperty{ "Images", ImageFixture::Collection() } });
	const auto Empty = Seed.Insert("TImageList", F.Root(), {}, "EmptyImages");
	IMAGE_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	F.Select(Image);
	unsigned Opened = 0;
	const auto Arm = [&]
	{
		ImageActorStep = 0;
		ImageDialogActor = [&](TImageListDialog& D)
		{
			++Opened;
			IMAGE_CHECK(!S.GetNativePopupActive() && !IsWindowVisible(D.GetHandle()));
			ImageButton(ImageDialogAccess::Cancel(D));
		};
		ImageDialogAccess::Opened(ImageOpened);
	};
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	Arm();
	F.Click(K::ImageEditor);
	IMAGE_CHECK(Opened == 1 && &F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History);
	auto& Tray = F.Control<TListView>("ComponentTray");
	Arm();
	NativeSendMessage(Tray.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	NativeSendMessage(Tray.GetHandle(), WM_KEYUP, VK_RETURN, 0);
	Access::Settle(S);
	IMAGE_CHECK(Opened == 2);
	auto& Projection = F.Control<TComboBox>("BrowserProjection");
	auto& Tree = F.Control<TTreeView>("Components");
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, Mode, 0);
		NativeSendMessage(GetParent(Projection.GetHandle()), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE),
			reinterpret_cast<LPARAM>(Projection.GetHandle()));
		F.Select(Image);
		Arm();
		NativeSendMessage(Tree.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		NativeSendMessage(Tree.GetHandle(), WM_KEYUP, VK_RETURN, 0);
		Access::Settle(S);
		IMAGE_CHECK(Opened == 3 + Mode && &F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History);
	}
	{
		TActionPopupInput Context(S.GetHandle(),
			[&]() -> TActionClients&
			{
				return *Access::ImageContextMenu(S).ActionBar.Get();
			});
		Context.Choose = L"Image List Editor...";
		Arm();
		NativeSendMessage(S.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Tray.GetHandle()), -1);
		Context.Check();
		Access::Settle(S);
		const bool EditorOpened = Opened == 5, PopupOpened = Context.Opened == 1, PopupDestroyed = Context.Destroyed == 1;
		const bool PopupInactive = !S.GetNativePopupActive(), DocumentSame = &F.Snapshot().GetDocument() == &Before.GetDocument();
		if (!(EditorOpened && PopupOpened && PopupDestroyed && PopupInactive && DocumentSame))
		{
			std::fprintf(stderr,
				"IMAGE_CONTEXT_FAILURE editor=%d actual=%u popup_opened=%d actual=%u popup_destroyed=%d actual=%u popup_inactive=%d document_same=%d root=%p source=%p source_valid=%d tray_selected=%s expected=%s selection_count=%zu\n",
				EditorOpened, Opened, PopupOpened, Context.Opened, PopupDestroyed, Context.Destroyed, PopupInactive, DocumentSame, S.GetHandle(),
				Tray.GetHandle(), IsWindow(Tray.GetHandle()), std::string(Tray.GetSelectedKey()).c_str(), Image.c_str(),
				F.Session().GetSelection().size());
			for (const auto& Id : F.Session().GetSelection())
				std::fprintf(stderr, "IMAGE_CONTEXT_SELECTION id=%s\n", Id.c_str());
			Access::PrintListGateState(S);
			Access::ContextGateFailure(S);
		}
		IMAGE_CHECK(EditorOpened && PopupOpened && PopupDestroyed && PopupInactive && DocumentSame);
	}
	F.Type("Name", L"bad name");
	Arm();
	F.Click(K::ImageEditor);
	IMAGE_CHECK(Opened == 5 && F.Grid("Name").HasPendingEdit() && &F.Snapshot().GetDocument() == &Before.GetDocument());
	F.Cancel();
	F.Type("Name", L"RenamedImages");
	Arm();
	F.Click(K::ImageEditor);
	IMAGE_CHECK(Opened == 6 && Node(F.Snapshot().GetDocument(), Image).Name == "RenamedImages" && F.Session().GetUndoCount() == History + 1);
	F.Session().Select(std::array<std::string_view, 2>{ Image, Empty });
	Access::Settle(S);
	IMAGE_CHECK(F.Row("Images").Mixed && F.Row("Images").ReadOnly && F.Row("Images").Value == L"(mixed images)" &&
		F.Row("Images").Description.find(L"Select one Image List") != std::wstring::npos);
	Arm();
	F.Click(K::ImageEditor);
	IMAGE_CHECK(Opened == 6);
	F.Select(Image);
	const auto Obsolete = F.Snapshot();
	const auto ObsoleteHistory = F.Session().GetUndoCount();
	ImageEdit(F, "Images",
		[&](TImageListDialog& D)
		{
			auto Change = F.Session().BeginEdit("Source profile/data supersession");
			Change.SetProperties(Image, std::array{ TFormProperty{ "Images", TImageCollection{} } });
			IMAGE_CHECK(F.Session().Commit(std::move(Change)));
			Access::Settle(S);
			ImageButton(ImageDialogAccess::Ok(D));
		});
	IMAGE_CHECK(F.Session().GetUndoCount() == ObsoleteHistory + 1 &&
		std::get<TImageCollection>(Value(Node(F.Snapshot().GetDocument(), Image), "Images")).GetCount() == 0);
	IMAGE_CHECK(F.Session().Undo());
	Access::Settle(S);
	IMAGE_CHECK(F.Snapshot().GetDocument() == Obsolete.GetDocument());
	ImageDialogAccess::Opened(nullptr);
	ImageDialogActor = {};
	IMAGE_CHECK(!F.App.GetLastException() && !F.Questions);
}

void ImageEditorLifetime()
{
	{
		TFixture F;
		auto& S = *F.Shell;
		auto Seed = F.Session().BeginEdit("Image lifetime fixture");
		const auto Id = Seed.Insert("TImageList", F.Root(), {}, "Images", false, std::array{ TFormProperty{ "Images", ImageFixture::Collection() } });
		IMAGE_CHECK(F.Session().Commit(std::move(Seed)));
		Access::Settle(S);
		F.Select(Id);
		F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
		IMAGE_CHECK(!F.Session().IsContentModified());
		const auto OriginalSession = Access::SessionSerial(S);
		TDocumentSnapshot Replacement;
		HWND DialogWindow = nullptr;
		ImageEdit(F, "Images",
			[&](TImageListDialog& D)
			{
				DialogWindow = D.GetHandle();
				Access::SupersedeNew(S);
				IMAGE_CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1);
				IMAGE_CHECK(Access::SessionSerial(S) != OriginalSession);
				IMAGE_CHECK(!Access::QuestionQueued(S));
				IMAGE_CHECK(Access::QuestionIdle(S));
				auto New = F.Session().BeginEdit("Reused image identity");
				const auto Reused =
					New.Insert("TImageList", F.Root(), {}, "Images", false, std::array{ TFormProperty{ "Images", ImageFixture::Collection() } });
				IMAGE_CHECK(Reused == Id);
				IMAGE_CHECK(F.Session().Commit(std::move(New)));
				Access::Settle(S);
				F.Select(Reused);
				Replacement = F.Snapshot();
			});
		IMAGE_CHECK(!IsWindow(DialogWindow));
		IMAGE_CHECK(&F.Snapshot().GetDocument() == &Replacement.GetDocument());
		IMAGE_CHECK(F.Session().GetUndoCount() == 1);
		IMAGE_CHECK(!F.Grid("Images").HasPendingEdit());
		const auto BeforeQuit = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		const auto QuitOwner = S.GetHandle();
		ImageEdit(F, "Images",
			[&](TImageListDialog& D)
			{
				DialogWindow = D.GetHandle();
				PostQuitMessage(0x7A7);
				ImageContinuation = true;
			});
		IMAGE_CHECK(IsWindow(QuitOwner));
		IMAGE_CHECK(IsWindowEnabled(QuitOwner));
		IMAGE_CHECK(!S.GetDialogActive());
		IMAGE_CHECK(!F.App.GetLastException());
		IMAGE_CHECK(F.App.Run(S) == 0x7A7);
		MSG Quit{};
		IMAGE_CHECK(!PeekMessageW(&Quit, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE));
		IMAGE_CHECK(!IsWindow(DialogWindow));
		IMAGE_CHECK(&F.Snapshot().GetDocument() == &BeforeQuit.GetDocument());
		IMAGE_CHECK(F.Session().GetUndoCount() == History);
		IMAGE_CHECK(!IsWindow(QuitOwner));
		IMAGE_CHECK(!S.HandleAllocated());
		IMAGE_CHECK(!F.App.GetLastException());
	}
	{
		TFixture F;
		auto Seed = F.Session().BeginEdit("Image owner fixture");
		const auto Id = Seed.Insert("TImageList", F.Root(), {}, "Images", false, std::array{ TFormProperty{ "Images", ImageFixture::Collection() } });
		IMAGE_CHECK(F.Session().Commit(std::move(Seed)));
		Access::Settle(*F.Shell);
		F.Select(Id);
		const auto OwnerWindow = F.Shell->GetHandle();
		HWND DialogWindow = nullptr;
		ImageActorStep = 0;
		ImageDialogActor = [&](TImageListDialog& D)
		{
			DialogWindow = D.GetHandle();
			F.Shell.reset();
		};
		ImageDialogAccess::Opened(ImageOpened);
		auto& Grid = F.Grid("Images");
		IMAGE_CHECK(Grid.SelectRow("property:Images"));
		IMAGE_CHECK(Grid.BeginEdit());
		ImageDialogAccess::Opened(nullptr);
		ImageDialogActor = {};
		IMAGE_CHECK(!F.Shell);
		IMAGE_CHECK(!IsWindow(OwnerWindow));
		IMAGE_CHECK(!IsWindow(DialogWindow));
		IMAGE_CHECK(!F.App.GetLastException());
	}
}

void ImageClipboard()
{
	TFixture F;
	auto& Clip = *TTestClipboardScope::Current;
	auto Seed = F.Session().BeginEdit("Image clipboard fixture");
	const auto Native = ImageFixture::NativeCollection();
	std::vector<TImageAsset> Assets;
	for (std::size_t I = 0; I < Native.GetCount(); ++I)
		Assets.push_back(Native.GetAsset(I));
	Assets[0] = ImageFixture::VariantCollection().GetAsset(0);
	const TImageCollection Sources(Assets);
	const std::array Profile{ TFormProperty{ "SourceWidth", std::int64_t{ 16 } }, TFormProperty{ "SourceHeight", std::int64_t{ 16 } },
		TFormProperty{ "DisplayWidth", std::int64_t{ 20 } }, TFormProperty{ "DisplayHeight", std::int64_t{ 20 } },
		TFormProperty{ "ColorDepth", std::int64_t{ 24 } }, TFormProperty{ "Images", Sources } };
	const auto Images = Seed.Insert("TImageList", F.Root(), {}, "Images", false, Profile);
	const auto List = Seed.Insert("TActionList", F.Root(), {}, "Actions", false, std::array{ TFormProperty{ "Images", TDocumentReference(Images) } });
	Seed.Insert("TAction", List, {}, "Action", false, std::array{ TFormProperty{ "ImageIndex", std::int64_t{ 2 } } });
	IMAGE_CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(*F.Shell);
	const auto Before = F.Snapshot();
	F.Session().PrepareSavedMarker(Before).Publish();
	const auto History = F.Session().GetUndoCount();
	Clip.Put("previous");
	F.Select(List);
	const auto Opens = Clip.Opens;
	F.Click(K::Copy);
	IMAGE_CHECK(Clip.Opens == Opens);
	IMAGE_CHECK(Clip.Bytes() == "previous");
	IMAGE_CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument());
	F.Session().Select(std::array<std::string_view, 2>{ Images, List });
	Access::Settle(*F.Shell);
	F.Click(K::Copy);
	Clip.Check();
	IMAGE_CHECK(!Clip.Opened);
	const auto Bytes = Clip.Bytes();
	const auto Fragment = ReadFragment(Bytes, ImageFixture::Catalog());
	IMAGE_CHECK(Fragment.Nodes.size() == 3);
	IMAGE_CHECK(Fragment.OwnershipRoots.size() == 2);
	const auto ImageNode = std::find_if(Fragment.Nodes.begin(), Fragment.Nodes.end(),
		[](const auto& N)
		{
			return N.Class == "TImageList";
		});
	IMAGE_CHECK(ImageNode != Fragment.Nodes.end());
	for (const auto& P : Profile)
		IMAGE_CHECK(Value(*ImageNode, P.Name) == P.Value);
	F.Select(F.Root());
	F.Click(K::Paste);
	IMAGE_CHECK(F.Session().GetUndoCount() == History + 1);
	std::string PastedImage, PastedList;
	for (const auto& Id : F.Session().GetSelection())
	{
		const auto& N = Node(F.Snapshot().GetDocument(), Id);
		if (N.Class == "TImageList")
			PastedImage = Id;
		else if (N.Class == "TActionList")
			PastedList = Id;
	}
	IMAGE_CHECK(!PastedImage.empty());
	IMAGE_CHECK(!PastedList.empty());
	IMAGE_CHECK(PastedImage != Images);
	IMAGE_CHECK(PastedList != List);
	for (const auto& P : Profile)
		IMAGE_CHECK(Value(Node(F.Snapshot().GetDocument(), PastedImage), P.Name) == P.Value);
	const auto& NewList = Node(F.Snapshot().GetDocument(), PastedList);
	IMAGE_CHECK(std::get<TDocumentReference>(Value(NewList, "Images")).Id == PastedImage);
	IMAGE_CHECK(std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), NewList.Components.front()), "ImageIndex")) == 2);
	std::puts("IMAGE_VARIANT_CLIPBOARD all_source_kinds=1 multiple_variants=1 six_field_profile=1 references_remapped=1");
	F.Click(K::Undo);
	IMAGE_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	IMAGE_CHECK(!F.Session().IsContentModified());
	auto Malformed = Bytes;
	const auto Png = Malformed.find("\"png\"");
	IMAGE_CHECK(Png != std::string::npos);
	const auto Start = Malformed.find('"', Malformed.find(':', Png) + 1);
	IMAGE_CHECK(Start != std::string::npos);
	Malformed[Start + 1] = '-';
	Clip.Put(Malformed);
	F.Select(F.Root());
	const auto Selection = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
	F.Click(K::Paste);
	IMAGE_CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument());
	IMAGE_CHECK(F.Session().GetUndoCount() == History);
	IMAGE_CHECK(!F.Session().IsContentModified());
	IMAGE_CHECK(std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end()) == Selection);
	IMAGE_CHECK(!Clip.Opened);
	IMAGE_CHECK(!F.App.GetLastException());
	Clip.Clear();
}

#include "image_variant_dialog_tests.inc"
#include "image_icon_frame_dialog_tests.inc"
#undef IMAGE_CHECK
