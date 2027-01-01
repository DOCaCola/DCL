// Consolidated Stage 1 native feasibility cases; no designer admission.
void ToolbarGateCheck(bool Value, const char* Expression, int Line)
{
	DclTests::Check(Value, Expression, Line);
	if (!Value)
		throw TScenarioFailure{};
}

#define H_CHECK(X) ToolbarGateCheck(static_cast<bool>(X), #X, __LINE__)

std::vector<DWORD> ToolbarGatePixels(HIMAGELIST Images, int Index)
{
	const auto Icon = ImageList_GetIcon(Images, Index, ILD_TRANSPARENT);
	H_CHECK(Icon);

	struct TIcon
	{
		HICON Handle;

		~TIcon()
		{
			if (Handle && !DestroyIcon(Handle))
				std::terminate();
		}
	} IconLease{ Icon };

	ICONINFO Info{};
	H_CHECK(GetIconInfo(Icon, &Info));

	struct TBitmaps
	{
		ICONINFO Info;

		~TBitmaps()
		{
			if (Info.hbmColor && !DeleteObject(Info.hbmColor))
				std::terminate();
			if (Info.hbmMask && !DeleteObject(Info.hbmMask))
				std::terminate();
		}
	} BitmapLease{ Info };

	BITMAP Bitmap{};
	H_CHECK(Info.hbmColor && GetObjectW(Info.hbmColor, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap));
	BITMAPINFO Format{};
	Format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	Format.bmiHeader.biWidth = Bitmap.bmWidth;
	Format.bmiHeader.biHeight = -Bitmap.bmHeight;
	Format.bmiHeader.biPlanes = 1;
	Format.bmiHeader.biBitCount = 32;
	Format.bmiHeader.biCompression = BI_RGB;
	std::vector<DWORD> Pixels(static_cast<std::size_t>(Bitmap.bmWidth) * Bitmap.bmHeight);
	const auto Dc = GetDC(nullptr);
	H_CHECK(Dc);
	const auto Lines = GetDIBits(Dc, Info.hbmColor, 0, Bitmap.bmHeight, Pixels.data(), &Format, DIB_RGB_COLORS);
	H_CHECK(ReleaseDC(nullptr, Dc));
	H_CHECK(Lines == Bitmap.bmHeight);
	return Pixels;
}

TPixelBounds ToolbarGateNativeBounds(TWinControl& Control)
{
	RECT Bounds{};
	H_CHECK(GetWindowRect(Control.GetHandle(), &Bounds));
	if (auto* Parent = Control.GetParent())
	{
		SetLastError(0);
		const auto Mapped = MapWindowPoints(nullptr, Parent->GetHandle(), reinterpret_cast<POINT*>(&Bounds), 2);
		H_CHECK(Mapped || !GetLastError());
	}
	return { Bounds.left, Bounds.top, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top };
}

TBBUTTON ToolbarGateButton(TToolBar& Bar, std::size_t Index)
{
	TBBUTTON Button{};
	H_CHECK(NativeSendMessage(Bar.GetHandle(), TB_GETBUTTON, Index, reinterpret_cast<LPARAM>(&Button)));
	return Button;
}

void ToolbarGateText(TButton& Button, std::wstring_view Expected)
{
	std::array<wchar_t, 128> Text{};
	H_CHECK(GetWindowTextW(Button.GetHandle(), Text.data(), static_cast<int>(Text.size())) == static_cast<int>(Expected.size()));
	H_CHECK(std::wstring_view(Text.data()) == Expected);
}
enum class TEmptyButtonImage
{
	Unassigned,
	Detached
};

void ToolbarGateImage(TButton& Button, TImageList* Source, int Index, TEmptyButtonImage Empty = TEmptyButtonImage::Detached,
	std::source_location Site = std::source_location::current())
{
	BUTTON_IMAGELIST Native{};
	const auto Result = NativeSendMessage(Button.GetHandle(), BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Native));
	const auto Binding = Button.GetAction();
	const auto Live = Binding.Get();
	const auto ExpectedEmpty = Empty == TEmptyButtonImage::Unassigned ? HIMAGELIST{} : BCCL_NOGLYPH;
	std::printf(
		"BUTTON_IMAGE_OPERANDS file=%s line=%lu mode=%u hwnd=%p result=%lld actual=%p sentinel=%p expected_empty=%p source=%p index=%d binding=%llu live=%d binding_image_index=%d%c",
		Site.file_name(), static_cast<unsigned long>(Site.line()), static_cast<unsigned>(Button.GetMode()), Button.GetHandle(),
		static_cast<long long>(Result), Native.himl, BCCL_NOGLYPH, ExpectedEmpty, Source, Index,
		static_cast<unsigned long long>(Binding.GetIdentity()), Live != nullptr, Live ? Live->GetImageIndex() : -1, 10);
	H_CHECK(Result);
	if (!Source || Index < 0)
	{
		H_CHECK(Native.himl == ExpectedEmpty);
		if (Empty == TEmptyButtonImage::Unassigned)
			std::printf("BUTTON_IMAGE_UNASSIGNED mode=%u native_null=1 no_detach=1%c", static_cast<unsigned>(Button.GetMode()), 10);
		return;
	}
	const auto SourceView = Source->AcquireNativeView(*Button.GetWindowDpi());
	H_CHECK(Native.himl && (Source->GetCount() == 1 || Native.himl != SourceView.GetHandle()));
	H_CHECK(ImageList_GetImageCount(Native.himl) == 1);
	H_CHECK(ToolbarGatePixels(Native.himl, 0) == ToolbarGatePixels(SourceView.GetHandle(), Index));
}

LRESULT CALLBACK ToolbarGateLifetime(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
{
	if (Message == WM_NCDESTROY)
	{
		++*reinterpret_cast<unsigned*>(Data);
		if (!RemoveWindowSubclass(Window, &ToolbarGateLifetime, Id))
			std::terminate();
	}
	return DefSubclassProc(Window, Message, W, L);
}

inline TButton* ToolbarGateRetrievedSource = nullptr;
inline TAction* ToolbarGateRetrievedAction = nullptr;
inline unsigned ToolbarGateRetrievedCount = 0;

void ToolbarGateRetrieved()
{
	H_CHECK(ToolbarGateRetrievedSource && ToolbarGateRetrievedAction);
	++ToolbarGateRetrievedCount;
	ToolbarGateRetrievedSource->SetAction(TComponentRef<TAction>(*ToolbarGateRetrievedAction));
}

int ToolbarGateRequiredHeight(TToolBar& Bar)
{
	const auto Window = Bar.GetHandle();
	const auto Count = Bar.GetItemCount();
	RECT OuterBefore{}, ClientBefore{}, OuterAfter{}, ClientAfter{};
	H_CHECK(GetWindowRect(Window, &OuterBefore) && GetClientRect(Window, &ClientBefore));
	std::vector<TBBUTTON> Before(Count);
	std::vector<RECT> Rectangles(Count);
	LONG ContentTop = 0, ContentBottom = 0;
	bool First = true;
	for (std::size_t I = 0; I < Count; ++I)
	{
		Before[I] = ToolbarGateButton(Bar, I);
		H_CHECK(!(Before[I].fsState & TBSTATE_WRAP));
		H_CHECK(NativeSendMessage(Window, TB_GETITEMRECT, I, reinterpret_cast<LPARAM>(&Rectangles[I])));
		const auto& R = Rectangles[I];
		H_CHECK(R.top >= 0 && R.bottom <= ClientBefore.bottom && R.bottom >= R.top);
		if (First)
		{
			ContentTop = R.top;
			First = false;
		}
		else
			H_CHECK(R.top == ContentTop);
		ContentBottom = std::max(ContentBottom, R.bottom);
	}
	SIZE Content{};
	H_CHECK(NativeSendMessage(Window, TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Content)));
	H_CHECK(GetWindowRect(Window, &OuterAfter) && GetClientRect(Window, &ClientAfter));
	H_CHECK(EqualRect(&OuterBefore, &OuterAfter) && EqualRect(&ClientBefore, &ClientAfter));
	H_CHECK(Content.cy >= 0 && (!Count || Content.cy == ContentBottom - ContentTop));
	for (std::size_t I = 0; I < Count; ++I)
	{
		const auto After = ToolbarGateButton(Bar, I);
		RECT R{};
		H_CHECK(After.fsState == Before[I].fsState && After.fsStyle == Before[I].fsStyle && After.iBitmap == Before[I].iBitmap);
		H_CHECK(NativeSendMessage(Window, TB_GETITEMRECT, I, reinterpret_cast<LPARAM>(&R)) && EqualRect(&R, &Rectangles[I]));
	}
	const auto Insets = OuterAfter.bottom - OuterAfter.top - ClientAfter.bottom;
	H_CHECK(Insets >= 0);
	const auto Required = Content.cy + Insets;
	std::printf(
		"7H_CONTENT items=%zu content=%ld,%ld rect_extent=%ld client=%ld inset=%ld required_outer=%ld query_unchanged=1 one_row=1 contained=1\n",
		Count, Content.cx, Content.cy, ContentBottom - ContentTop, ClientAfter.bottom, Insets, Required);
	return Required;
}

std::array<std::pair<TPixelBounds, TPixelBounds>, 3> ToolbarGateRuntimeLayouts{};
std::array<bool, 3> ToolbarGateRuntimeLayoutsReady{};

void ToolbarGateLayout(TToolBar& Top, TToolBar& Bottom, TPanel& Parent, const char* Mode, const char* Step)
{
	Parent.Realign();
	RECT Client{};
	H_CHECK(GetClientRect(Parent.GetHandle(), &Client));
	const auto RequestedTop = Detail::ProjectControlGeometry(Top, Top.GetGeometry(), *Top.GetWindowDpi());
	const auto RequestedBottom = Detail::ProjectControlGeometry(Bottom, Bottom.GetGeometry(), *Bottom.GetWindowDpi());
	const auto NativeTop = ToolbarGateNativeBounds(Top), NativeBottom = ToolbarGateNativeBounds(Bottom);
	const auto Images = Top.GetImages().Get();
	const auto Source = Images ? Images->GetSourceSize() : TPixelSize{};
	const auto Display = Images ? Images->GetDisplaySize() : TLogicalSize{};
	const auto NativeImages = reinterpret_cast<HIMAGELIST>(NativeSendMessage(Top.GetHandle(), TB_GETIMAGELIST, 0, 0));
	int ImageWidth = 0, ImageHeight = 0;
	if (NativeImages)
		H_CHECK(ImageList_GetIconSize(NativeImages, &ImageWidth, &ImageHeight));
	const auto Font = reinterpret_cast<HFONT>(NativeSendMessage(Top.GetHandle(), WM_GETFONT, 0, 0));
	LOGFONTW FontDefinition{};
	if (Font)
		H_CHECK(GetObjectW(Font, sizeof(FontDefinition), &FontDefinition) == sizeof(FontDefinition));
	std::printf("7H_LAYOUT_PROFILE mode=%s step=%s source=%d,%d display=%d,%d projected=%d,%d dpi=%u font_height=%ld\n", Mode, Step, Source.Width,
		Source.Height, Display.Width, Display.Height, ImageWidth, ImageHeight, Top.GetWindowDpi()->GetValue(), FontDefinition.lfHeight);
	const auto RequiredTop = ToolbarGateRequiredHeight(Top), RequiredBottom = ToolbarGateRequiredHeight(Bottom);
	const auto TopHeight = std::max(RequestedTop.Height, RequiredTop), BottomHeight = std::max(RequestedBottom.Height, RequiredBottom);
	std::printf(
		"7H_LAYOUT mode=%s step=%s client=%ld,%ld top_required=%d bottom_required=%d top_requested=%d bottom_requested=%d top_native=%d,%d,%d,%d bottom_native=%d,%d,%d,%d\n",
		Mode, Step, Client.right, Client.bottom, RequiredTop, RequiredBottom, RequestedTop.Height, RequestedBottom.Height, NativeTop.Left,
		NativeTop.Top, NativeTop.Width, NativeTop.Height, NativeBottom.Left, NativeBottom.Top, NativeBottom.Width, NativeBottom.Height);
	H_CHECK((NativeTop == TPixelBounds{ 0, 0, Client.right, TopHeight }));
	H_CHECK((NativeBottom == TPixelBounds{ 0, Client.bottom - BottomHeight, Client.right, BottomHeight }));
	H_CHECK(Top.GetNativeBounds().value() == NativeTop && Bottom.GetNativeBounds().value() == NativeBottom);
	constexpr std::array<std::string_view, 3> Compared{ "larger-images", "larger-borrowed-font", "large-images-captions-hidden" };
	for (std::size_t I = 0; I < Compared.size(); ++I)
		if (Compared[I] == Step)
		{
			if (std::string_view(Mode) == "Runtime")
			{
				ToolbarGateRuntimeLayouts[I] = { NativeTop, NativeBottom };
				ToolbarGateRuntimeLayoutsReady[I] = true;
			}
			else
			{
				const auto& [ExpectedTop, ExpectedBottom] = ToolbarGateRuntimeLayouts[I];
				std::printf(
					"7H_LAYOUT_COMPARE step=%s ready=%u top_equal=%u bottom_equal=%u expected_top=%d,%d,%d,%d actual_top=%d,%d,%d,%d expected_bottom=%d,%d,%d,%d actual_bottom=%d,%d,%d,%d\n",
					Step, unsigned(ToolbarGateRuntimeLayoutsReady[I]), unsigned(ExpectedTop == NativeTop), unsigned(ExpectedBottom == NativeBottom),
					ExpectedTop.Left, ExpectedTop.Top, ExpectedTop.Width, ExpectedTop.Height, NativeTop.Left, NativeTop.Top, NativeTop.Width,
					NativeTop.Height, ExpectedBottom.Left, ExpectedBottom.Top, ExpectedBottom.Width, ExpectedBottom.Height, NativeBottom.Left,
					NativeBottom.Top, NativeBottom.Width, NativeBottom.Height);
				H_CHECK(ToolbarGateRuntimeLayoutsReady[I] && ExpectedTop == NativeTop && ExpectedBottom == NativeBottom);
			}
		}
}

struct TToolbarAvailabilityFailure : std::runtime_error
{
	std::shared_ptr<const unsigned> Token;

	explicit TToolbarAvailabilityFailure(std::shared_ptr<const unsigned> Value)
		: std::runtime_error("availability callback failed")
		, Token(std::move(Value))
	{
	}
};

void ToolbarActionRuntimeGate()
{
	TFixture F;
	auto& Root = *F.Form;
	auto& Top = F.Toolbar;
	auto& Parent = Root.Create<TPanel>();
	Parent.Parent = &Root;
	Parent.SetGeometry(Dcl::TChildGeometry{ { 40, 40 }, 500, 300 });
	Parent.SetBevelOuter(TPanelBevel::None);
	Top.Parent = &Parent;
	Top.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 200, 34 });
	Top.SetAlign(TAlign::Top);
	auto& Bottom = Root.Create<TToolBar>();
	H_CHECK((Bottom.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 200, 34 })) && Bottom.GetAlign() == TAlign::Top);
	Bottom.Parent = &Parent;
	Bottom.SetAlign(TAlign::Bottom);
	Bottom.ControlId = 0x402;
	auto& Images = Root.Create<TImageList>();
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Transparent)));
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	auto& BarImages = Root.Create<TImageList>();
	BarImages.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	BarImages.AddPng(std::as_bytes(std::span(PngFixtures::Transparent)));
	F.Actions.SetImages(TComponentRef<TImageList>(Images));
	Top.SetImages(TComponentRef<TImageList>(BarImages));
	F.Action.SetImageIndex(1);
	auto& Button = Root.Create<TButton>();
	Button.Parent = &Parent;
	Button.ControlId = 0x403;
	Button.SetGeometry(Dcl::TChildGeometry{ { 12, 90 }, 180, 34 });
	TControl& Base = Button;
	Base.SetCaption(L"Local button");
	Base.SetEnabled(false);
	Button.SetHint(L"Local hint");
	unsigned LocalClicks = 0, CancelClicks = 0;
	Button.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++LocalClicks;
		});
	Button.SetAction(TComponentRef<TAction>(F.Action));
	auto& Cancel = Root.Create<TButton>();
	Cancel.Parent = &Parent;
	Cancel.ControlId = 0x404;
	Cancel.SetGeometry(Dcl::TChildGeometry{ { 210, 90 }, 100, 34 });
	Cancel.Caption = L"Cancel";
	Cancel.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++CancelClicks;
		});
	Root.SetDefaultButton(TComponentRef<TButton>(Button));
	Root.SetCancelButton(TComponentRef<TButton>(Cancel));
	H_CHECK(Base.GetCaption() == F.Action.GetCaption() && Base.GetEnabled() && Base.GetLocalCaption() == L"Local button" && !Base.GetLocalEnabled());
	H_CHECK(Button.GetHint() == F.Action.GetHint() && Button.GetLocalHint() == L"Local hint");
	H_CHECK(Throws<std::logic_error>(
				[&]
				{
					Base.SetCaption(L"Refused");
				}) &&
		Throws<std::logic_error>(
			[&]
			{
				Base.SetEnabled(false);
			}) &&
		Throws<std::logic_error>(
			[&]
			{
				Button.SetHint(L"Refused");
			}));
	auto& Local = Top.AddItem(TToolBarButtonStyle::Push);
	unsigned ToolbarClicks = 0;
	Local.SetLocalPresentation(TToolBarButtonStyle::Push, L"Local", L"Local tool hint", 0, true, false);
	Local.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++ToolbarClicks;
		});
	Top.AddItem(TToolBarButtonStyle::Separator);
	auto& Check = Top.AddItem(TToolBarButtonStyle::Check);
	Check.SetLocalPresentation(TToolBarButtonStyle::Check, L"Check", L"Check hint", 1, true, false);
	Check.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++ToolbarClicks;
		});
	auto& Bound = Top.AddItem(TToolBarButtonStyle::Push);
	Bound.SetLocalPresentation(TToolBarButtonStyle::Push, L"Dormant", L"Dormant hint", 0, false, false);
	Bound.SetAction(TComponentRef<TAction>(F.Action));
	F.Realize();
	H_CHECK(!IsWindowVisible(Root.GetHandle()));
	{
		const auto A = Images.GetImages(), B = BarImages.GetImages();
		const std::array ReversedA{ A.GetAsset(1), A.GetAsset(0) }, ReversedB{ B.GetAsset(1), B.GetAsset(0) };
		const std::array Requests{
			TImageListEditRequest{ TComponentRef<TImageList>(Images),
				{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), TImageCollection(ReversedA), { 1, 0 } } },
			TImageListEditRequest{ TComponentRef<TImageList>(BarImages),
				{ BarImages.GetSourceSize(), BarImages.GetDisplaySize(), BarImages.GetColorDepth(), TImageCollection(ReversedB), { 1, 0 } } }
		};
		const auto NativeAView = Images.AcquireNativeView(TDpi(96));
		const auto NativeBView = BarImages.AcquireNativeView(TDpi(96));
		const auto NativeA = NativeAView.GetHandle(), NativeB = NativeBView.GetHandle();
		const auto ButtonWindow = Button.GetHandle();
		H_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				PrepareImageListEdit(std::span(Requests.data(), 1));
			}));
		H_CHECK(Images.AcquireNativeView(TDpi(96)).GetHandle() == NativeA && BarImages.AcquireNativeView(TDpi(96)).GetHandle() == NativeB &&
			F.Action.GetImageIndex() == 1);

		{
			auto Edit = PrepareImageListEdit(Requests);
			Edit.Apply();
			H_CHECK(Edit.WasPublished());
		}

		H_CHECK(F.Action.GetImageIndex() == 0 && Local.GetLocalImageIndex() == 1 && Button.GetHandle() == ButtonWindow);
		ToolbarGateImage(Button, &Images, 0);
		TBBUTTON BoundNative{}, LocalNative{};
		const auto BoundIndex = NativeSendMessage(Top.GetHandle(), TB_COMMANDTOINDEX, Bound.GetNativeCommandId(), 0);
		const auto LocalIndex = NativeSendMessage(Top.GetHandle(), TB_COMMANDTOINDEX, Local.GetNativeCommandId(), 0);
		H_CHECK(BoundIndex >= 0 && LocalIndex >= 0);
		H_CHECK(NativeSendMessage(Top.GetHandle(), TB_GETBUTTON, BoundIndex, reinterpret_cast<LPARAM>(&BoundNative)) &&
			NativeSendMessage(Top.GetHandle(), TB_GETBUTTON, LocalIndex, reinterpret_cast<LPARAM>(&LocalNative)));
		H_CHECK(BoundNative.iBitmap == 0 && LocalNative.iBitmap == 1);
		auto Restore =
			PrepareImageListEdit(std::array{ TImageListEditRequest{ TComponentRef<TImageList>(Images),
												 { Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), A, { 1, 0 } } },
				TImageListEditRequest{ TComponentRef<TImageList>(BarImages),
					{ BarImages.GetSourceSize(), BarImages.GetDisplaySize(), BarImages.GetColorDepth(), B, { 1, 0 } } } });
		Restore.Apply();
		H_CHECK(Restore.WasPublished() && F.Action.GetImageIndex() == 1 && Local.GetLocalImageIndex() == 0);
		ToolbarGateImage(Button, &Images, 1);
		H_CHECK(!LocalClicks && !F.Calls && !F.App.GetLastException());
	}
	for (unsigned Family = 0; Family < 2; ++Family)
	{
		const auto Window = Button.GetHandle();
		const auto OldHint = std::wstring(Button.GetLocalHint());
		const auto Kind = Family == 0 ? "Action" : "Hint";
		const TPropertyAssignment Patch =
			Family == 0 ? TPropertyAssignment{ Kind, TComponentRef<TComponent>{} } : TPropertyAssignment{ Kind, std::wstring(64, L'h') };

		{
			auto Write = Button.StaticClass().PrepareEdit(Button, std::span(&Patch, 1));
			H_CHECK(Button.GetAction().Get() == &F.Action && Button.GetLocalHint() == OldHint);
			Write.Apply();
			H_CHECK(Write.WasPublished());
		}

		if (!Family)
		{
			H_CHECK(!Button.GetAction() && !Button.GetEnabled() && Button.GetCaption() == L"Local button");
			ToolbarGateImage(Button, nullptr, -1);
			auto Relink =
				Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(F.Action) } });
			Relink.Apply();
			H_CHECK(Relink.WasPublished() && Button.GetAction().Get() == &F.Action);
			ToolbarGateImage(Button, &Images, 1);
		}
		else
		{
			H_CHECK(Button.GetLocalHint() == std::wstring(64, L'h') && Button.GetHint() == F.Action.GetHint());
			Button.SetLocalHint(OldHint);
		}
		H_CHECK(Button.GetHandle() == Window && !LocalClicks && !F.Calls && !F.App.GetLastException());
	}
	auto SourcePlan = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>{} } });
	Base.SetLocalCaption(L"new local caption");
	H_CHECK(!SourcePlan.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				SourcePlan.Apply();
			}) &&
		Button.GetAction().Get() == &F.Action);
	Base.SetLocalCaption(L"Local button");
	auto NewConsumer = F.Action.StaticClass().PrepareEdit(F.Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"pending") } });
	Cancel.SetAction(TComponentRef<TAction>(F.Action));
	H_CHECK(!NewConsumer.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				NewConsumer.Apply();
			}));
	Cancel.SetAction({});
	for (unsigned Family = 0; Family < 4; ++Family)
	{
		const auto Snapshot = [&]
		{
			return std::tuple{ Local.GetStyle(), std::wstring(Local.GetLocalCaption()), std::wstring(Local.GetLocalHint()),
				Local.GetLocalImageIndex(), Local.GetLocalEnabled(), Local.GetLocalChecked(), Bound.GetAction().GetIdentity(), Top.GetShowCaptions(),
				Top.GetImages().GetIdentity(), Top.GetHandle(), ToolbarClicks, LocalClicks, F.Calls };
		};
		const auto Before = Snapshot();
		const auto Borrowed = NativeSendMessage(Top.GetHandle(), TB_GETIMAGELIST, 0, 0);
		std::vector<TPropertyAssignment> Patch;
		TComponent* Target = &Top;
		if (Family == 0)
		{
			Target = &Local;
			Patch = { { "Style", std::int64_t{ 2 } }, { "Caption", std::wstring(L"&Prepared tool") }, { "Hint", std::wstring(L"Prepared tooltip") },
				{ "ImageIndex", std::int64_t{ 1 } }, { "Enabled", false }, { "Checked", true } };
		}
		if (Family == 1)
		{
			Target = &Bound;
			Patch.emplace_back("Action", TComponentRef<TComponent>{});
		}
		if (Family == 2)
			Patch.emplace_back("ShowCaptions", false);
		if (Family == 3)
			Patch.emplace_back("Images", TComponentRef<TComponent>(Images));

		{
			auto Write = GetBuiltinFormComponents()->Describe(*Target).PrepareEdit(*Target, Patch);
			H_CHECK(Snapshot() == Before && NativeSendMessage(Top.GetHandle(), TB_GETIMAGELIST, 0, 0) == Borrowed);
			Write.Apply();
			H_CHECK(Write.WasPublished());
		}

		if (!Family)
		{
			const auto Native = ToolbarGateButton(Top, 0);
			H_CHECK(
				(Native.fsStyle & BTNS_CHECK) && (Native.fsState & TBSTATE_CHECKED) && !(Native.fsState & TBSTATE_ENABLED) && Native.iBitmap == 1);
			std::array<wchar_t, 64> Text{};
			H_CHECK(NativeSendMessage(Top.GetHandle(), TB_GETBUTTONTEXTW, Local.GetNativeCommandId(), reinterpret_cast<LPARAM>(Text.data())) == 13 &&
				std::wstring_view(Text.data()) == L"Prepared tool");
			Local.SetLocalPresentation(TToolBarButtonStyle::Push, L"Local", L"Local tool hint", 0, true, false);
		}
		if (Family == 1)
		{
			H_CHECK(!Bound.GetAction() && !(ToolbarGateButton(Top, 3).fsState & TBSTATE_ENABLED));
			Bound.SetAction(TComponentRef<TAction>(F.Action));
		}
		if (Family == 2)
		{
			H_CHECK(!Top.GetShowCaptions() && !(ToolbarGateButton(Top, 0).fsStyle & BTNS_SHOWTEXT));
			Top.SetShowCaptions(true);
		}
		if (Family == 3)
		{
			H_CHECK(Top.GetImages().Get() == &Images &&
				NativeSendMessage(Top.GetHandle(), TB_GETIMAGELIST, 0, 0) ==
					reinterpret_cast<LRESULT>(Images.AcquireNativeView(TDpi(96)).GetHandle()));
			Top.SetImages(TComponentRef<TImageList>(BarImages));
		}
		H_CHECK(Snapshot() == Before && !F.App.GetLastException());
	}
	auto PendingImages = Top.StaticClass().PrepareEdit(Top, std::array{ TPropertyAssignment{ "Images", TComponentRef<TComponent>(Images) } });
	Images.ReplacePng(0, std::as_bytes(std::span(PngFixtures::Rgba)));
	H_CHECK(!PendingImages.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				PendingImages.Apply();
			}) &&
		Top.GetImages().Get() == &BarImages);
	{
		bool Armed = false;
		unsigned Calls = 0;
		const auto Token = std::make_shared<const unsigned>(39);
		const auto Original = std::make_exception_ptr(TToolbarAvailabilityFailure(Token));
		Top.SetActionAvailability(
			[&](const TAction&) -> bool
			{
				if (Armed)
				{
					++Calls;
					std::rethrow_exception(Original);
				}
				return true;
			});
		auto Edit = Top.StaticClass().PrepareEdit(Top, std::array{ TPropertyAssignment{ "ShowCaptions", false } });
		const auto Diagnostic = F.App.GetLastDeferredFailure();
		Armed = true;
		std::exception_ptr Error;
		try
		{
			Edit.Apply();
		}
		catch (...)
		{
			Error = std::current_exception();
		}
		Armed = false;
		bool OriginalReceived = false;
		const char* ErrorType = "none";
		const void* ErrorToken = nullptr;
		if (Error)
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const TToolbarAvailabilityFailure& E)
			{
				OriginalReceived = E.Token == Token;
				ErrorType = typeid(E).name();
				ErrorToken = E.Token.get();
			}
			catch (const std::exception& E)
			{
				ErrorType = typeid(E).name();
				std::fprintf(stderr, "PREPARED_TOOLBAR_CALLBACK_ERROR type=%s what=%s\n", typeid(E).name(), E.what());
			}
		TBBUTTON Installed{};
		const auto Window = Top.GetHandle();
		const bool InstalledAvailable = Window && SendMessageW(Window, TB_GETBUTTON, 0, reinterpret_cast<LPARAM>(&Installed));
		const auto AppError = F.App.GetLastException();
		const auto ObservedDeferred = F.App.GetLastDeferredFailure();
		std::printf(
			"PREPARED_TOOLBAR_CALLBACK_OPERANDS error=%d error_type=%s error_token=%p expected_token=%p original_received=%d calls=%u published=%d canonical_show_captions=%d installed_available=%d installed_show_captions=%d app_error=%d app_original=%d deferred_before=%d source_before=%d deferred_after=%d source_after=%d deferred_same=%d%c",
			static_cast<bool>(Error), ErrorType, ErrorToken, Token.get(), OriginalReceived, Calls, Edit.WasPublished(), Top.GetShowCaptions(),
			InstalledAvailable, InstalledAvailable && (Installed.fsStyle & BTNS_SHOWTEXT), static_cast<bool>(AppError), AppError == Original,
			Diagnostic.has_value(), Diagnostic ? static_cast<int>(Diagnostic->Source) : -1, ObservedDeferred.has_value(),
			ObservedDeferred ? static_cast<int>(ObservedDeferred->Source) : -1,
			Diagnostic ? (ObservedDeferred && ObservedDeferred->Exception == Diagnostic->Exception && ObservedDeferred->Source == Diagnostic->Source)
					   : !ObservedDeferred,
			10);
		H_CHECK(OriginalReceived && Calls == 1 && Edit.WasPublished() && !Top.GetShowCaptions() && !F.App.GetLastException());
		const auto After = F.App.GetLastDeferredFailure();
		H_CHECK(Diagnostic ? (After && After->Exception == Diagnostic->Exception) : !After);
		Top.SetActionAvailability({});
		Top.SetShowCaptions(true);
		Top.Rebuild();
		F.Actions.Update();
		H_CHECK(Top.HandleAllocated() && Button.HandleAllocated() && !F.App.GetLastException());
		std::printf("PREPARED_TOOLBAR_CALLBACK original_error=1 published=1 one_call=1 no_fatal=1 no_deferred_conversion=1\n");
	}
	wchar_t NativeClass[64]{};
	H_CHECK(GetClassNameW(Top.GetHandle(), NativeClass, 64) && std::wstring_view(NativeClass) == TOOLBARCLASSNAMEW);
	ToolbarGateLayout(Top, Bottom, Parent, "Runtime", "populated-top-empty-bottom");
	auto& BottomItem = Bottom.AddItem(TToolBarButtonStyle::Push);
	BottomItem.SetLocalPresentation(TToolBarButtonStyle::Push, L"Bottom", L"", -1, true, false);
	ToolbarGateLayout(Top, Bottom, Parent, "Runtime", "populated-bottom");
	Bottom.Erase(BottomItem);
	H_CHECK(std::get<Dcl::TChildGeometry>(Top.GetGeometry()).Height.value() == 34 &&
		std::get<Dcl::TChildGeometry>(Bottom.GetGeometry()).Height.value() == 34);
	H_CHECK(NativeSendMessage(Top.GetHandle(), TB_BUTTONCOUNT, 0, 0) == 4);
	H_CHECK((ToolbarGateButton(Top, 0).fsStyle & BTNS_SHOWTEXT) && (ToolbarGateButton(Top, 1).fsStyle & BTNS_SEP));
	H_CHECK(ToolbarGateButton(Top, 0).iBitmap == 0 && ToolbarGateButton(Top, 3).iBitmap == 1);
	H_CHECK(
		NativeSendMessage(Top.GetHandle(), TB_GETIMAGELIST, 0, 0) == reinterpret_cast<LRESULT>(BarImages.AcquireNativeView(TDpi(96)).GetHandle()));
	H_CHECK(ToolbarGatePixels(BarImages.AcquireNativeView(TDpi(96)).GetHandle(), 1) !=
		ToolbarGatePixels(Images.AcquireNativeView(TDpi(96)).GetHandle(), 1));
	ToolbarGateText(Button, F.Action.GetCaption());
	ToolbarGateImage(Button, &Images, 1);
	const auto PixelsBefore = ToolbarGatePixels(Images.AcquireNativeView(TDpi(96)).GetHandle(), 1);
	NativeSendMessage(Button.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
	H_CHECK(F.App.Hint == F.Action.GetHint());
	NativeSendMessage(Button.GetHandle(), WM_MOUSELEAVE, 0, 0);
	NativeSendMessage(Button.GetHandle(), BM_SETSTATE, TRUE, 0);
	H_CHECK(NativeSendMessage(Button.GetHandle(), BM_GETSTATE, 0, 0) & BST_PUSHED);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	H_CHECK(F.Calls == 1 && F.Attempts == 1 && LocalClicks == 0 && !(NativeSendMessage(Button.GetHandle(), BM_GETSTATE, 0, 0) & BST_PUSHED));
	F.Action.Checked = true;
	H_CHECK(!(NativeSendMessage(Button.GetHandle(), BM_GETSTATE, 0, 0) & (BST_CHECKED | BST_PUSHED)));
	H_CHECK((GetWindowLongPtrW(Button.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_DEFPUSHBUTTON);
	NativeSendMessage(Root.GetHandle(), WM_COMMAND, IDOK, 0);
	NativeSendMessage(Root.GetHandle(), WM_COMMAND, IDCANCEL, 0);
	H_CHECK(
		F.Calls == 2 && F.Attempts == 2 && CancelClicks == 1 && Root.GetDefaultButton().Get() == &Button && Root.GetCancelButton().Get() == &Cancel);
	NativeSendMessage(Parent.GetHandle(), WM_COMMAND, MAKEWPARAM(Local.GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Top.GetHandle()));
	H_CHECK(ToolbarClicks == 1);
	const auto OldKindId = Local.GetNativeCommandId();
	const auto KindWindow = Top.GetHandle(), KindParent = Parent.GetHandle();
	const auto KindMeaningBefore = Detail::TBarTestAccess::Counters(Top).Meaning;
	const auto KindBefore = Detail::TCommandTestAccess::ObservePending(Root);
	const auto KindAttempts = F.Attempts, KindCalls = F.Calls;
	H_CHECK(PostMessageW(KindParent, WM_COMMAND, MAKEWPARAM(OldKindId, 0), reinterpret_cast<LPARAM>(KindWindow)));
	H_CHECK(PostMessageW(KindWindow, WM_KEYDOWN, VK_SPACE, 1));
	MSG KindSourceBefore{};
	const bool KindSourceQueued = PeekMessageW(&KindSourceBefore, KindWindow, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE) != FALSE;
	H_CHECK(KindSourceQueued && KindSourceBefore.hwnd == KindWindow && KindSourceBefore.message == WM_KEYDOWN &&
		KindSourceBefore.wParam == VK_SPACE && KindSourceBefore.lParam == 1);
	Local.SetStyle(TToolBarButtonStyle::Check);
	const auto NewKindId = Local.GetNativeCommandId();
	const auto KindAfter = Detail::TCommandTestAccess::ObservePending(Root);
	MSG RetiredKindCommand{};
	const bool KindQueued = PeekMessageW(&RetiredKindCommand, KindParent, WM_COMMAND, WM_COMMAND, PM_NOREMOVE) != FALSE;
	const auto KindMeaningAfter = Detail::TBarTestAccess::Counters(Top).Meaning;
	MSG KindSourceAfter{};
	const bool KindSourceRetired = !PeekMessageW(&KindSourceAfter, KindWindow, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE);
	std::printf(
		"TOOLBAR_KIND_ID_RETIREMENT id=%u/%u epoch=%llu/%llu meaning=%llu/%llu hwnd=%p/%p raw_queued=%d source_before=%d source_retired=%d raw_hwnd=%p raw_message=%u raw_wparam=%llu raw_lparam=%lld clicks=%u attempts=%u/%u calls=%u/%u%c",
		OldKindId, NewKindId, KindBefore.Epoch, KindAfter.Epoch, KindMeaningBefore, KindMeaningAfter, KindWindow, Top.GetHandle(), KindQueued,
		KindSourceQueued, KindSourceRetired, RetiredKindCommand.hwnd, RetiredKindCommand.message,
		static_cast<unsigned long long>(RetiredKindCommand.wParam), static_cast<long long>(RetiredKindCommand.lParam), ToolbarClicks, KindAttempts,
		F.Attempts, KindCalls, F.Calls, 10);
	H_CHECK(OldKindId && NewKindId == OldKindId && KindAfter.Epoch == KindBefore.Epoch && KindMeaningAfter > KindMeaningBefore &&
		Top.GetHandle() == KindWindow && Parent.GetHandle() == KindParent);
	H_CHECK(KindSourceRetired && KindQueued && RetiredKindCommand.hwnd == KindParent && RetiredKindCommand.message == WM_COMMAND &&
		RetiredKindCommand.wParam == MAKEWPARAM(OldKindId, 0) && RetiredKindCommand.lParam == reinterpret_cast<LPARAM>(KindWindow));
	H_CHECK(ToolbarClicks == 1 && F.Attempts == KindAttempts && F.Calls == KindCalls && (ToolbarGateButton(Top, 0).fsStyle & BTNS_CHECK));
	MSG KindCleanup{};
	H_CHECK(PeekMessageW(&KindCleanup, KindParent, WM_COMMAND, WM_COMMAND, PM_REMOVE) && KindCleanup.hwnd == RetiredKindCommand.hwnd &&
		KindCleanup.message == RetiredKindCommand.message && KindCleanup.wParam == RetiredKindCommand.wParam &&
		KindCleanup.lParam == RetiredKindCommand.lParam);
	NativeSendMessage(KindParent, WM_COMMAND, MAKEWPARAM(NewKindId, 0), reinterpret_cast<LPARAM>(KindWindow));
	H_CHECK(ToolbarClicks == 2);
	if (!Failures)
		std::puts("TOOLBAR_KIND_ID stable=1 source_input_retired=1 raw_notification_retained=1 fresh_execution=1");
	NativeSendMessage(Top.GetHandle(), TB_CHECKBUTTON, Check.GetNativeCommandId(), TRUE);
	NativeSendMessage(Parent.GetHandle(), WM_COMMAND, MAKEWPARAM(Check.GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Top.GetHandle()));
	H_CHECK(!Check.GetChecked() && !(ToolbarGateButton(Top, 2).fsState & TBSTATE_CHECKED));
	F.Action.Enabled = false;
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	H_CHECK(F.Calls == 2 && !IsWindowEnabled(Button.GetHandle()));
	F.Action.Enabled = true;
	F.Action.Caption = L"Updated action";
	F.Action.Hint = L"Updated hint";
	ToolbarGateText(Button, L"Updated action");
	H_CHECK(Base.GetLocalCaption() == L"Local button" && !Base.GetLocalEnabled() && Button.GetLocalHint() == L"Local hint" &&
		Bound.GetLocalCaption() == L"Dormant" && !Bound.GetLocalEnabled());
	H_CHECK(ToolbarGatePixels(Images.AcquireNativeView(TDpi(96)).GetHandle(), 1) == PixelsBefore && Images.GetCount() == 2);
	ToolbarGateImage(Button, &Images, 1);
	Root.SetActionList({});
	H_CHECK(!IsWindowEnabled(Button.GetHandle()) && Button.GetAction().Get() == &F.Action);
	Root.SetActionList(TComponentRef<TActionList>(F.Actions));
	H_CHECK(IsWindowEnabled(Button.GetHandle()));
	Button.SetAction({});
	H_CHECK(!Base.GetEnabled() && Base.GetCaption() == L"Local button" && Button.GetHint() == L"Local hint");
	ToolbarGateImage(Button, nullptr, -1);
	auto LocalHint = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Hint", std::wstring(L"Prepared local hint") } });
	LocalHint.Apply();
	H_CHECK(LocalHint.WasPublished() && Button.GetLocalHint() == L"Prepared local hint");
	Button.SetLocalHint(L"Local hint");
	Base.SetEnabled(true);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	H_CHECK(LocalClicks == 1 && F.Calls == 2);
	Button.RecreateHandle();
	NativeSendMessage(Button.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
	H_CHECK(F.App.Hint == L"Local hint");
	NativeSendMessage(Button.GetHandle(), WM_MOUSELEAVE, 0, 0);
	Button.SetAction(TComponentRef<TAction>(F.Action));
	Button.SetAction(TComponentRef<TAction>(F.Action));
	F.Action.Checked = false;
	auto& Group = Top.AddItem(TToolBarButtonStyle::CheckGroup);
	Group.SetAction(TComponentRef<TAction>(F.Action));
	auto& OtherGroup = Top.AddItem(TToolBarButtonStyle::CheckGroup);
	OtherGroup.SetLocalPresentation(TToolBarButtonStyle::CheckGroup, L"Group", L"", -1, true, true);
	H_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Action.Checked = true;
				}) &&
		!F.Action.Checked && OtherGroup.GetChecked());
	auto Pending = MakeComponent<TToolBarButton>(TConstructionContext(F.Ui), TToolBarButtonStyle::CheckGroup);
	Pending->SetLocalPresentation(TToolBarButtonStyle::CheckGroup, L"Adopt", L"", -1, true, true);
	const auto Count = Top.GetItemCount();
	H_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Top.Adopt(std::move(Pending));
				}) &&
		Pending && !Pending->GetOwner() && Top.GetItemCount() == Count);
	OtherGroup.SetLocalPresentation(TToolBarButtonStyle::CheckGroup, L"Group", L"", -1, true, false);
	Top.SetShowCaptions(false);
	ToolbarGateLayout(Top, Bottom, Parent, "Runtime", "captions-hidden");
	H_CHECK(!(ToolbarGateButton(Top, 0).fsStyle & BTNS_SHOWTEXT));
	Top.SetShowCaptions(true);
	Top.SetAlign(TAlign::None);
	Top.SetGeometry(Dcl::TChildGeometry{ { 17, 19 }, 220, 34 });
	const auto NoneRequired = ToolbarGateRequiredHeight(Top);
	const auto NoneBounds = ToolbarGateNativeBounds(Top);
	std::printf("7H_NONE requested=17,19,220,34 required=%d native=%d,%d,%d,%d\n", NoneRequired, NoneBounds.Left, NoneBounds.Top, NoneBounds.Width,
		NoneBounds.Height);
	H_CHECK((NoneBounds == TPixelBounds{ 17, 19, 220, std::max(34, NoneRequired) }));
	H_CHECK((Top.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 17, 19 }, 220, 34 })));
	Top.SetAlign(TAlign::Top);
	auto& Large = Root.Create<TImageList>(TPixelSize{ 32, 32 });
	const auto LargePng = std::as_bytes(std::span(ToolbarGatePng32));
	Large.AddPng(LargePng);
	Large.AddPng(LargePng);
	Large.SetDisplaySize({ 32, 32 });
	H_CHECK((Large.GetSourceSize() == TPixelSize{ 32, 32 }) && (Large.GetDisplaySize() == TLogicalSize{ 32, 32 }));
	Top.SetImages(TComponentRef<TImageList>(Large));
	ToolbarGateLayout(Top, Bottom, Parent, "Runtime", "larger-images");
	ToolbarGateImage(Button, &Images, 1);
	LOGFONTW Definition{};
	Definition.lfHeight = -40;
	wcscpy_s(Definition.lfFaceName, L"Segoe UI");
	const auto Font = CreateFontIndirectW(&Definition);
	H_CHECK(Font);

	struct TFontCleanup
	{
		HFONT Font;

		~TFontCleanup()
		{
			if (Font && !DeleteObject(Font))
				std::terminate();
		}
	} FontCleanup{ Font };

	const auto OriginalFont = NativeSendMessage(Top.GetHandle(), WM_GETFONT, 0, 0);
	NativeSendMessage(Top.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
	H_CHECK(NativeSendMessage(Top.GetHandle(), WM_GETFONT, 0, 0) == reinterpret_cast<LRESULT>(Font));
	ToolbarGateLayout(Top, Bottom, Parent, "Runtime", "larger-borrowed-font");
	NativeSendMessage(Top.GetHandle(), WM_SETFONT, OriginalFont, FALSE);
	ToolbarGateLayout(Top, Bottom, Parent, "Runtime", "restored-font");
	H_CHECK(DeleteObject(Font));
	FontCleanup.Font = nullptr;
	Top.SetShowCaptions(false);
	ToolbarGateLayout(Top, Bottom, Parent, "Runtime", "large-images-captions-hidden");
	Top.SetShowCaptions(true);
	const auto SourceBeforeView = Images.AcquireNativeView(TDpi(96));
	const auto SourceBefore = SourceBeforeView.GetHandle();
	Images.ReplacePng(1, std::as_bytes(std::span(PngFixtures::Transparent)));
	H_CHECK(Images.AcquireNativeView(TDpi(96)).GetHandle() != SourceBefore);
	ToolbarGateImage(Button, &Images, 1);
	F.Actions.SetImages({});
	ToolbarGateImage(Button, nullptr, -1);
	F.Actions.SetImages(TComponentRef<TImageList>(Images));
	ToolbarGateImage(Button, &Images, 1);
	const auto ImageRef = TComponentRef<TImageList>(Images);
	Root.Erase(Images);
	H_CHECK(!ImageRef && !F.Actions.GetImages());
	ToolbarGateImage(Button, nullptr, -1);
	auto& Replacement = F.Actions.Add();
	Replacement.Caption = L"Replacement";
	unsigned ReplacementClicks = 0;
	Replacement.GetOnExecute().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			H_CHECK(&Sender == &Replacement);
			++ReplacementClicks;
		});
	bool RebindOnce = true;
	F.Actions.Before = [&]
	{
		if (RebindOnce)
		{
			RebindOnce = false;
			Button.SetAction(TComponentRef<TAction>(Replacement));
		}
	};
	const auto BeforeCalls = F.Calls;
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	H_CHECK(Button.GetAction().Get() == &Replacement && F.Calls == BeforeCalls && ReplacementClicks == 0);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	H_CHECK(ReplacementClicks == 1);
	const auto DeadBefore = std::array{ LocalClicks, F.Calls, ReplacementClicks, F.Attempts };
	F.Actions.Erase(Replacement);
	F.Actions.Update();
	H_CHECK(!Button.GetAction() && Button.GetAction().GetIdentity() && !IsWindowEnabled(Button.GetHandle()));
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	H_CHECK(LocalClicks == 1);
	H_CHECK((std::array{ LocalClicks, F.Calls, ReplacementClicks, F.Attempts } == DeadBefore) && !F.App.GetLastException() &&
		!F.App.GetLastDeferredFailure());
	H_CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Action.SetImageIndex(2);
				}) &&
		F.Action.GetImageIndex() == 1);
	F.Action.SetImageIndex(-1);
	Button.SetAction(TComponentRef<TAction>(F.Action));
	F.Actions.Before = {};
	auto& NewSource = Root.Create<TImageList>();
	NewSource.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	F.Actions.SetImages(TComponentRef<TImageList>(NewSource));
	F.Action.SetImageIndex(0);
	bool ReplaceOnce = true;
	F.Action.GetOnUpdate().BindRuntime(Root,
		[&](TComponent&)
		{
			if (ReplaceOnce)
			{
				ReplaceOnce = false;
				NewSource.ReplacePng(0, std::as_bytes(std::span(PngFixtures::Transparent)));
			}
		});
	const auto BeforeSourceCalls = F.Calls;
	const auto BeforeSourceMeaning = Detail::TFormTestAccess::NativeInputGeneration(Button);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	const auto AfterSourceMeaning = Detail::TFormTestAccess::NativeInputGeneration(Button);
	std::printf("BUTTON_IMAGE_UPDATE_REQUEST changed=%d calls=%u/%u meaning=%llu/%llu image_installed=1%c", !ReplaceOnce, BeforeSourceCalls, F.Calls,
		BeforeSourceMeaning, AfterSourceMeaning, 10);
	H_CHECK(!ReplaceOnce && F.Calls == BeforeSourceCalls + 1 && AfterSourceMeaning == BeforeSourceMeaning);
	ToolbarGateImage(Button, &NewSource, 0);
	F.Action.GetOnUpdate().Clear();
	bool RecreateOnce = true;
	F.Actions.Before = [&]
	{
		if (RecreateOnce)
		{
			RecreateOnce = false;
			Button.RecreateHandle();
		}
	};
	const auto BeforeHandleCalls = F.Calls;
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	H_CHECK(!RecreateOnce && F.Calls == BeforeHandleCalls && Button.HandleAllocated());
	ToolbarGateImage(Button, &NewSource, 0);
	F.Actions.Before = {};
	auto& QueueAction = F.Actions.Add();
	QueueAction.Caption = L"Queued replacement";
	unsigned QueueCalls = 0;
	QueueAction.GetOnExecute().BindRuntime(Root,
		[&](TComponent&)
		{
			++QueueCalls;
		});
	const auto SourceWindow = Button.GetHandle(), SiblingWindow = Cancel.GetHandle();
	H_CHECK(PostMessageW(SourceWindow, BM_CLICK, 0, 0));
	H_CHECK(PostMessageW(SiblingWindow, BM_CLICK, 0, 0));
	PostQuitMessage(73018);
	Button.SetAction(TComponentRef<TAction>(QueueAction));
	MSG PendingMessage{};
	const bool SourceFound = PeekMessageW(&PendingMessage, SourceWindow, BM_CLICK, BM_CLICK, PM_NOREMOVE) != FALSE;
	H_CHECK(!SourceFound);
	const bool SiblingPresent = PeekMessageW(&PendingMessage, SiblingWindow, BM_CLICK, BM_CLICK, PM_NOREMOVE) != FALSE;
	H_CHECK(SiblingPresent);
	H_CHECK(PendingMessage.message == BM_CLICK);
	H_CHECK(PendingMessage.hwnd == SiblingWindow);
	const bool SiblingRemoved = PeekMessageW(&PendingMessage, SiblingWindow, BM_CLICK, BM_CLICK, PM_REMOVE) != FALSE;
	H_CHECK(SiblingRemoved);
	H_CHECK(PendingMessage.message == BM_CLICK);
	H_CHECK(PendingMessage.hwnd == SiblingWindow);
	DispatchMessageW(&PendingMessage);
	H_CHECK(CancelClicks == 2);
	H_CHECK(QueueCalls == 0);
	const auto QuitResult = F.App.Run(Root);
	H_CHECK(QuitResult == 73018);
	H_CHECK(!Root.HandleAllocated());
	H_CHECK(!Button.HandleAllocated());
	H_CHECK(!Cancel.HandleAllocated());
	const bool DuplicateQuit = PeekMessageW(&PendingMessage, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE) != FALSE;
	H_CHECK(!DuplicateQuit);
	Button.SetAction(TComponentRef<TAction>(F.Action));
	F.Realize();
	const auto CurrentSourceWindow = Button.GetHandle(), CurrentSiblingWindow = Cancel.GetHandle();
	H_CHECK(CurrentSourceWindow);
	H_CHECK(CurrentSiblingWindow);
	H_CHECK(GetParent(CurrentSourceWindow) == Parent.GetHandle());
	H_CHECK(GetParent(CurrentSiblingWindow) == Parent.GetHandle());
	H_CHECK(Button.GetAction().Get() == &F.Action);
	ToolbarGateText(Button, F.Action.GetCaption());
	ToolbarGateImage(Button, &NewSource, 0);
	ToolbarGateRetrievedSource = &Button;
	ToolbarGateRetrievedAction = &QueueAction;
	ToolbarGateRetrievedCount = 0;
	Detail::TWidgetTestAccess::AfterRetrieve(&ToolbarGateRetrieved);
	const auto CallsBefore = F.Calls;
	H_CHECK(PostMessageW(CurrentSourceWindow, BM_CLICK, 0, 0));
	H_CHECK(PostMessageW(CurrentSiblingWindow, BM_CLICK, 0, 0));
	PostQuitMessage(73019);
	const auto RetrievedQuit = F.App.Run(Root);
	ToolbarGateRetrievedSource = nullptr;
	ToolbarGateRetrievedAction = nullptr;
	H_CHECK(RetrievedQuit == 73019);
	H_CHECK(ToolbarGateRetrievedCount == 1);
	H_CHECK(F.Calls == CallsBefore);
	H_CHECK(QueueCalls == 0);
	H_CHECK(CancelClicks == 3);
	const bool RetrievedDuplicateQuit = PeekMessageW(&PendingMessage, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE) != FALSE;
	H_CHECK(!RetrievedDuplicateQuit);
	std::printf(
		"7H_RUNTIME local_values=1 native_sources=1 exact_alpha=1 kind_receipts=1 groups=1 none_top_bottom=1 image_font_measurement=1 no_local_fallback=1 source_disposal=1\n");
	Root.ReleaseHandle();
	H_CHECK(!Root.HandleAllocated() && !Button.HandleAllocated() && !Top.HandleAllocated() && !Bottom.HandleAllocated());
}

void ToolbarActionDesignGate()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
	Form->Visible = false;
	Form->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 640, 480 } });
	auto& Parent = Form->Create<TPanel>();
	Parent.Parent = Form.get();
	Parent.SetGeometry(Dcl::TChildGeometry{ { 40, 40 }, 500, 300 });
	Parent.SetBevelOuter(TPanelBevel::None);
	auto& Top = Form->Create<TToolBar>();
	auto& Bottom = Form->Create<TToolBar>();
	H_CHECK((Top.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 200, 34 })) &&
		(Bottom.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 200, 34 })));
	H_CHECK(Top.GetAlign() == TAlign::Top && Bottom.GetAlign() == TAlign::Top);
	Top.Parent = &Parent;
	Bottom.Parent = &Parent;
	Bottom.SetAlign(TAlign::Bottom);
	Top.SetShowCaptions(true);
	auto& Actions = Form->Create<TActionList>();
	auto& Action = Actions.Add();
	Action.Caption = L"Design action";
	Action.Hint = L"Design hint";
	unsigned Executions = 0, Updates = 0, Clicks = 0, Hot = 0;
	Action.GetOnExecute().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Executions;
		});
	Action.GetOnUpdate().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Updates;
		});
	auto& Item = Top.AddItem(TToolBarButtonStyle::Check);
	Item.SetLocalPresentation(TToolBarButtonStyle::Check, L"Local", L"Local hint", -1, true, false);

	Top.GetOnHotItemChange().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Hot;
		});
	Top.AddItem(TToolBarButtonStyle::Separator);
	auto& Button = Form->Create<TButton>();
	Button.Parent = &Parent;
	Button.SetGeometry(Dcl::TChildGeometry{ { 12, 90 }, 180, 34 });
	Button.SetLocalCaption(L"Local button");
	Button.SetLocalEnabled(false);
	Button.SetLocalHint(L"Local button hint");
	Form->Realize();
	const auto OldItem = ToolbarGateButton(Top, 0);
	const auto RefusalButton = Button.GetHandle();
	const auto OldBar = Top.GetHandle();
	const auto OldStyle = GetWindowLongPtrW(RefusalButton, GWL_STYLE);
	const auto OldBounds = Button.GetNativeBounds().value();
	H_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Item.SetAction(TComponentRef<TAction>(Action));
		}));
	H_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Button.SetAction(TComponentRef<TAction>(Action));
		}));
	H_CHECK(!Item.GetAction().GetIdentity() && !Button.GetAction().GetIdentity() && !Form->GetActionList().GetIdentity());
	H_CHECK(Item.GetLocalCaption() == L"Local" && Item.GetLocalHint() == L"Local hint" && Item.GetLocalEnabled() && !Item.GetLocalChecked() &&
		Item.GetLocalImageIndex() == -1);
	H_CHECK(Button.GetLocalCaption() == L"Local button" && Button.GetLocalHint() == L"Local button hint" && !Button.GetLocalEnabled() &&
		Button.GetNativeBounds().value() == OldBounds);
	const auto UnchangedItem = ToolbarGateButton(Top, 0);
	H_CHECK(Button.GetHandle() == RefusalButton && Top.GetHandle() == OldBar && GetWindowLongPtrW(RefusalButton, GWL_STYLE) == OldStyle &&
		UnchangedItem.fsStyle == OldItem.fsStyle && UnchangedItem.fsState == OldItem.fsState && UnchangedItem.iBitmap == OldItem.iBitmap);
	Form->SetActionList(TComponentRef<TActionList>(Actions));
	Item.SetAction(TComponentRef<TAction>(Action));
	Item.GetOnClick().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Clicks;
		});
	Button.SetAction(TComponentRef<TAction>(Action));
	Button.GetOnClick().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Clicks;
		});
	Form->Realize();
	H_CHECK(!IsWindowVisible(Form->GetHandle()));
	ToolbarGateLayout(Top, Bottom, Parent, "Design", "empty-bottom");
	H_CHECK(Action.GetActionId() == 0 && !Actions.GetAcceleratorHandle());
	ToolbarGateText(Button, Action.GetCaption());
	NativeSendMessage(Button.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
	H_CHECK(App.Hint.empty());
	ToolbarGateImage(Button, nullptr, -1, TEmptyButtonImage::Unassigned);
	const auto Before = ToolbarGateButton(Top, 0);
	const auto ButtonState = NativeSendMessage(Button.GetHandle(), BM_GETSTATE, 0, 0);
	NativeSendMessage(Top.GetHandle(), TB_CHECKBUTTON, Item.GetNativeCommandId(), TRUE);
	NativeSendMessage(Top.GetHandle(), TB_PRESSBUTTON, Item.GetNativeCommandId(), TRUE);
	NativeSendMessage(Top.GetHandle(), TB_ENABLEBUTTON, Item.GetNativeCommandId(), FALSE);
	NativeSendMessage(Top.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(6, 6));
	NativeSendMessage(Top.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(6, 6));
	NativeSendMessage(Top.GetHandle(), WM_KEYDOWN, VK_SPACE, 0);
	NativeSendMessage(Top.GetHandle(), WM_KEYUP, VK_SPACE, 0);
	NativeSendMessage(Parent.GetHandle(), WM_COMMAND, MAKEWPARAM(Item.GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Top.GetHandle()));
	NMTBHOTITEM NativeHot{};
	NativeHot.hdr = { Top.GetHandle(), 0, TBN_HOTITEMCHANGE };
	NativeHot.idNew = Item.GetNativeCommandId();
	NativeSendMessage(Parent.GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&NativeHot));
	NativeSendMessage(Button.GetHandle(), BM_SETSTATE, TRUE, 0);
	NativeSendMessage(Button.GetHandle(), BM_SETCHECK, BST_CHECKED, 0);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	NativeSendMessage(Button.GetHandle(), WM_KEYDOWN, VK_SPACE, 0);
	NativeSendMessage(Button.GetHandle(), WM_KEYUP, VK_SPACE, 0);
	H_CHECK(ToolbarGateButton(Top, 0).fsState == Before.fsState && NativeSendMessage(Button.GetHandle(), BM_GETSTATE, 0, 0) == ButtonState);
	H_CHECK(Executions == 0 && Updates == 0 && Clicks == 0 && Hot == 0 && !Item.GetChecked());
	Action.Caption = L"Updated design";
	Action.Hint = L"Updated design hint";
	Action.Checked = true;
	ToolbarGateText(Button, L"Updated design");
	H_CHECK((ToolbarGateButton(Top, 0).fsState & TBSTATE_CHECKED) &&
		!(NativeSendMessage(Button.GetHandle(), BM_GETSTATE, 0, 0) & (BST_CHECKED | BST_PUSHED)));
	H_CHECK(Button.GetLocalCaption() == L"Local button" && !Button.GetLocalEnabled() && Button.GetLocalHint() == L"Local button hint" &&
		Item.GetLocalCaption() == L"Local");
	auto& Images = Form->Create<TImageList>(TPixelSize{ 32, 32 });
	const TPngImageView Resolution{ 32, 32, std::as_bytes(std::span(ToolbarGatePng32)) };
	const TImageEntry Entry(Resolution);
	const std::array Entries{ Entry };
	const std::array<TPropertyAssignment, 6> ImagePatch{ { { "DisplayWidth", std::int64_t{ 32 } }, { "DisplayHeight", std::int64_t{ 32 } },
		{ "SourceWidth", std::int64_t{ 32 } }, { "SourceHeight", std::int64_t{ 32 } }, { "ColorDepth", std::int64_t{ 32 } },
		{ "Images", SingleVariantImages(Entries) } } };
	TImageList::StaticClass().PreparePersistentValues(ImagePatch).Apply(Images);
	H_CHECK((Images.GetSourceSize() == TPixelSize{ 32, 32 }) && (Images.GetDisplaySize() == TLogicalSize{ 32, 32 }));
	Actions.SetImages(TComponentRef<TImageList>(Images));
	Top.SetImages(TComponentRef<TImageList>(Images));
	Action.SetImageIndex(0);
	ToolbarGateLayout(Top, Bottom, Parent, "Design", "larger-images");
	ToolbarGateImage(Button, &Images, 0);
	LOGFONTW Definition{};
	Definition.lfHeight = -40;
	wcscpy_s(Definition.lfFaceName, L"Segoe UI");
	const auto Font = CreateFontIndirectW(&Definition);
	H_CHECK(Font);

	struct TFontCleanup
	{
		HFONT Font;

		~TFontCleanup()
		{
			if (Font && !DeleteObject(Font))
				std::terminate();
		}
	} Cleanup{ Font };

	const auto OriginalFont = NativeSendMessage(Top.GetHandle(), WM_GETFONT, 0, 0);
	NativeSendMessage(Top.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
	ToolbarGateLayout(Top, Bottom, Parent, "Design", "larger-borrowed-font");
	NativeSendMessage(Top.GetHandle(), WM_SETFONT, OriginalFont, FALSE);
	H_CHECK(DeleteObject(Font));
	Cleanup.Font = nullptr;
	Top.SetShowCaptions(false);
	ToolbarGateLayout(Top, Bottom, Parent, "Design", "large-images-captions-hidden");
	Top.SetShowCaptions(true);
	Top.SetAlign(TAlign::None);
	Top.SetGeometry(Dcl::TChildGeometry{ { 17, 19 }, 220, 34 });
	const auto Required = ToolbarGateRequiredHeight(Top);
	H_CHECK((ToolbarGateNativeBounds(Top) == TPixelBounds{ 17, 19, 220, std::max(34, Required) }));
	H_CHECK((Top.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 17, 19 }, 220, 34 })));
	Top.SetAlign(TAlign::Top);
	Top.SetVisible(false);
	Parent.Realign();
	H_CHECK(Parent.GetLayoutStatus() == TLayoutStatus::Ready);
	Top.SetVisible(true);
	const auto OldButton = Button.GetHandle();
	unsigned Destroyed = 0;
	H_CHECK(SetWindowSubclass(OldButton, &ToolbarGateLifetime, 0x7A12, reinterpret_cast<DWORD_PTR>(&Destroyed)));
	Button.RecreateHandle();
	DWORD_PTR OldAssociation = 0;
	H_CHECK(Destroyed == 1 && Button.GetHandle() && !GetWindowSubclass(Button.GetHandle(), &ToolbarGateLifetime, 0x7A12, &OldAssociation));
	ToolbarGateText(Button, L"Updated design");
	ToolbarGateImage(Button, &Images, 0);
	H_CHECK(Executions == 0 && Updates == 0 && Clicks == 0 && Hot == 0 && !App.GetLastException());
	Form->ReleaseHandle();
	H_CHECK(!Button.HandleAllocated() && !Top.HandleAllocated() && !Bottom.HandleAllocated());
	std::printf(
		"7H_DESIGN native_toolbar=1 private_ids=1 zero_handlers_updates=1 raw_inert=1 local_values=1 images=1 measured_layout=1 recreation=1\n");
}

void ToolbarActionGate()
{
	const auto Before = Access::Counts();
	const auto ImageBefore = Detail::TImageTestAccess::Counts();

	const auto GdiBefore = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS), UserBefore = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
	Run("7H Runtime toolbar and Button hidden native gate", ToolbarActionRuntimeGate);
	Run("7H Design toolbar and Button hidden native gate", ToolbarActionDesignGate);
	const auto After = Access::Counts();
	const auto ImageAfter = Detail::TImageTestAccess::Counts();
	H_CHECK(After.ImagesCreated - Before.ImagesCreated == After.ImagesDestroyed - Before.ImagesDestroyed);
	for (std::size_t I = 0; I < ImageBefore.Resources.size(); ++I)
		H_CHECK(ImageAfter.Resources[I].Created - ImageBefore.Resources[I].Created ==
			ImageAfter.Resources[I].Released - ImageBefore.Resources[I].Released);

	std::printf(
		"7H_RESOURCES images_created=%llu images_destroyed=%llu detaches=%llu borrowed_fonts_deleted=2 native_views_released=1 gdi_before=%lu gdi_after=%lu user_before=%lu user_after=%lu shows=0 popups=0 takes=0\n",
		static_cast<unsigned long long>(After.ImagesCreated - Before.ImagesCreated),
		static_cast<unsigned long long>(After.ImagesDestroyed - Before.ImagesDestroyed),
		static_cast<unsigned long long>(After.ImageDetaches - Before.ImageDetaches), GdiBefore, GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS),
		UserBefore, GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS));
}

#undef H_CHECK
