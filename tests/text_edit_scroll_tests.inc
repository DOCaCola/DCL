class TScrollEdit : public TTextEdit
{
public:
	explicit TScrollEdit(TConstructionKey Key)
		: TTextEdit(Key)
	{
	}

	std::function<void(Dcl::TPixelSize)> OnSize;

protected:
	void Resize(Dcl::TPixelSize Size) override
	{
		if (OnSize)
			OnSize(Size);
	}
};

bool EditScrollVisible(const TTextEdit& Edit)
{
	return (GetWindowLongPtrW(Edit.GetHandle(), GWL_STYLE) & WS_VSCROLL) != 0;
}

void OrdinaryEditResize(TFixture& F)
{
	auto& Edit = F.Shell->Create<TScrollEdit>();
	Edit.Parent = F.Shell.get();
	Edit.SetGeometry(Dcl::TChildGeometry{ { 10, 240 }, 220, 100 });
	Edit.Multiline = true;
	Edit.VerticalScroll = true;
	Edit.SetText(L"ordinary\r\nscrolling");
	Edit.Realize();
	const auto Window = Edit.GetHandle();
	RECT Before{}, During{}, After{};
	Dcl::TPixelSize Delivered{};
	unsigned Calls = 0;
	NativeSendMessage(Window, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&Before));
	Edit.OnSize = [&](Dcl::TPixelSize Size)
	{
		++Calls;
		Delivered = Size;
		NativeSendMessage(Window, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&During));
	};
	Edit.SetGeometry(Dcl::TChildGeometry{ { 10, 240 }, 220, 140 });
	NativeSendMessage(Window, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&After));
	RECT Client{};
	CHECK(GetClientRect(Window, &Client));
	CHECK(!Edit.GetAutoHideVerticalScroll() && EditScrollVisible(Edit) && Edit.GetHandle() == Window);
	CHECK(Calls == 1 && EqualRect(&Before, &During) && After.bottom != Before.bottom);
	CHECK(Delivered.Width == Client.right && Delivered.Height == Client.bottom);
	std::printf("EDIT_SCROLL_ORDINARY calls=%u format_before=%ld during=%ld after=%ld delivered=%d,%d\n", Calls, Before.bottom, During.bottom,
		After.bottom, Delivered.Width, Delivered.Height);
	Edit.OnSize = {};
	Edit.Parent = nullptr;
}

void OverflowScroll(TFixture& F)
{
	auto& Edit = F.Shell->Create<TScrollEdit>();
	Edit.Parent = F.Shell.get();
	Edit.AutoHideVerticalScroll = true;
	Edit.AutoHideVerticalScroll = false;
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 220, 96 });
	Edit.Multiline = true;
	Edit.VerticalScroll = true;
	Edit.Border = false;
	Edit.SetText(L"one\r\ntwo");
	Edit.Realize();
	const auto Window = Edit.GetHandle();
	CHECK(EditScrollVisible(Edit) && !Edit.GetAutoHideVerticalScroll());
	const auto Font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		DEFAULT_QUALITY, FIXED_PITCH, L"Consolas");
	CHECK(Font);

	struct TFont
	{
		HFONT Value;

		~TFont()
		{
			CHECK(DeleteObject(Value));
		}
	} OwnedFont{ Font };

	NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
	const auto Dc = GetDC(Window);
	CHECK(Dc);
	const auto Old = SelectObject(Dc, Font);
	TEXTMETRICW Metrics{};
	CHECK(GetTextMetricsW(Dc, &Metrics));
	SelectObject(Dc, Old);
	ReleaseDC(Window, Dc);
	const auto Height = Metrics.tmHeight;
	CHECK(Height > 0);
	unsigned Changes = 0;
	Edit.GetOnEditChange().BindRuntime(*F.Shell,
		[&](TComponent&)
		{
			++Changes;
		});
	Edit.AutoHideVerticalScroll = true;
	CHECK(Edit.GetHandle() == Window && !EditScrollVisible(Edit) && Changes == 0);
	CHECK(PostMessageW(Window, WM_CHAR, L'z', 0));
	Edit.AutoHideVerticalScroll = false;
	Edit.AutoHideVerticalScroll = true;
	MSG Pending{};
	CHECK(PeekMessageW(&Pending, Window, WM_CHAR, WM_CHAR, PM_REMOVE) && Pending.wParam == L'z');
	// Use the first logical height that can hold two complete device text rows.
	int TwoLines = Dcl::PixelsToLogical(Dcl::TPixelSize{ 0, 2 * Height }, *Edit.GetWindowDpi()).Height;
	const auto Projected = [&](int Value)
	{
		return NativeBounds(Edit, { 300, 250, 220, Value }).Height;
	};
	while (Projected(TwoLines) < 2 * Height)
		++TwoLines;
	while (Projected(TwoLines - 1) >= 2 * Height)
		--TwoLines;
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 220, TwoLines });
	RECT Format{};
	NativeSendMessage(Window, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&Format));
	std::printf("EDIT_SCROLL_BOUNDARY font=%ld format=%ld lines=%lld\n", Height, Format.bottom - Format.top,
		static_cast<long long>(NativeSendMessage(Window, EM_GETLINECOUNT, 0, 0)));
	CHECK(Format.bottom - Format.top >= 2 * Height && Format.bottom - Format.top <= Projected(TwoLines) && !EditScrollVisible(Edit));
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 220, TwoLines - 1 });
	CHECK(EditScrollVisible(Edit) && Edit.GetHandle() == Window);
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 220, TwoLines });
	CHECK(!EditScrollVisible(Edit));
	Edit.SetText(L"one\r\ntwo\r\nthree");
	CHECK(EditScrollVisible(Edit) && Changes == 1);
	Edit.SetText(L"");
	CHECK(!EditScrollVisible(Edit));
	Edit.SetText(L"short");
	CHECK(!EditScrollVisible(Edit) && !Edit.GetLayoutPending());
	Edit.SetText(L"another short description");
	CHECK(!EditScrollVisible(Edit) && !Edit.GetLayoutPending());
	Edit.SetText(L"one\r\ntwo\r\nthree");
	CHECK(EditScrollVisible(Edit) && !Edit.GetLayoutPending());
	Edit.SetText(L"one\r\ntwo\r\nthree\r\nfour");
	CHECK(EditScrollVisible(Edit) && !Edit.GetLayoutPending());
	Edit.SetText(L"configured");
	Replace(Edit, L"draft\r\nsecond\r\nthird");
	std::printf("EDIT_SCROLL_DRAFT visible=%d changes=%u configured=%d draft=%d\n", EditScrollVisible(Edit), Changes, Edit.GetText() == L"configured",
		Edit.GetEditText() == L"draft\r\nsecond\r\nthird");
	CHECK(EditScrollVisible(Edit) && Edit.GetText() == L"configured" && Changes > 0);
	const auto DraftChanges = Changes;
	Edit.SetSelection({ 1, 8 });
	const auto Range = Edit.GetSelection();
	NativeSendMessage(Window, EM_LINESCROLL, 0, 1);
	const auto First = NativeSendMessage(Window, EM_GETFIRSTVISIBLELINE, 0, 0);
	Edit.AutoHideVerticalScroll = false;
	CHECK(EditScrollVisible(Edit) && Edit.GetSelection() == Range && Edit.GetEditText() == L"draft\r\nsecond\r\nthird" &&
		NativeSendMessage(Window, EM_GETFIRSTVISIBLELINE, 0, 0) == First && Changes == DraftChanges);
	Edit.AutoHideVerticalScroll = true;
	CHECK(EditScrollVisible(Edit) && Edit.GetHandle() == Window && Edit.GetSelection() == Range &&
		NativeSendMessage(Window, EM_GETFIRSTVISIBLELINE, 0, 0) == First);
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 220, 4 * TwoLines });
	CHECK(!EditScrollVisible(Edit) && NativeSendMessage(Window, EM_GETFIRSTVISIBLELINE, 0, 0) == 0 && Edit.GetSelection() == Range &&
		Edit.GetEditText() == L"draft\r\nsecond\r\nthird" && Changes == DraftChanges);
	Edit.SetText(L"A sentence with enough words to wrap across several lines at a narrow width.");
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 60, TwoLines });
	CHECK(EditScrollVisible(Edit));
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 1200, TwoLines });
	CHECK(!EditScrollVisible(Edit));
	Edit.SetText(std::wstring(100, L'W'));
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 60, TwoLines });
	CHECK(EditScrollVisible(Edit));
	Edit.SetText(L"✓ 😀");
	CHECK(!EditScrollVisible(Edit));
	Edit.SetText(L"one\r\ntwo");
	Edit.SetGeometry(Dcl::TChildGeometry{ { 300, 250 }, 220, TwoLines });
	const auto BigFont = CreateFontW(-40, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		DEFAULT_QUALITY, FIXED_PITCH, L"Consolas");
	CHECK(BigFont);
	NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(BigFont), FALSE);
	CHECK(EditScrollVisible(Edit));
	NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
	CHECK(!EditScrollVisible(Edit));
	CHECK(DeleteObject(BigFont));
	NativeSendMessage(Window, WM_DPICHANGED_AFTERPARENT, 0, 0);
	CHECK(!EditScrollVisible(Edit));
	unsigned Sizes = 0;
	Edit.OnSize = [&](Dcl::TPixelSize Size)
	{
		RECT Client{};
		CHECK(GetClientRect(Edit.GetHandle(), &Client));
		CHECK(Size.Width == Client.right && Size.Height == Client.bottom);
		++Sizes;
		if (Edit.GetText() == L"outer\r\nsecond\r\nthird")
			Edit.SetText(L"newer");
	};
	Edit.SetText(L"outer\r\nsecond\r\nthird");
	CHECK(Sizes == 2 && Edit.GetText() == L"newer" && NativeText(Window) == L"newer" && !EditScrollVisible(Edit));
	Edit.OnSize = {};
	Replace(Edit, L"retained\r\npending\r\ntext");
	Edit.SetSelection({ 2, 10 });
	Edit.RecreateHandle();
	CHECK(Edit.GetAutoHideVerticalScroll() && EditScrollVisible(Edit) && Edit.GetText() == L"newer" &&
		Edit.GetEditText() == L"retained\r\npending\r\ntext" && (Edit.GetSelection() == TTextSelection{ 2, 10 }));
	Edit.VerticalScroll = false;
	CHECK(Edit.GetAutoHideVerticalScroll() && !EditScrollVisible(Edit));
	Edit.VerticalScroll = true;
	CHECK(EditScrollVisible(Edit));
	Edit.VerticalScroll = false;
	Edit.SetText(L"short");
	Edit.Multiline = false;
	CHECK(Edit.GetAutoHideVerticalScroll() && !EditScrollVisible(Edit));
	NativeSendMessage(Edit.GetHandle(), WM_SETFONT, 0, FALSE);
	Edit.Multiline = true;
	Edit.VerticalScroll = true;
	Edit.AutoHideVerticalScroll = false;
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ApplyText);
	CHECK(Throws<std::system_error>(
		[&]
		{
			EditValues(Edit, { { "Caption", std::wstring(L"unpublished\r\ntext") }, { "AutoHideVerticalScroll", true } }).Apply(Edit);
		}));
	CHECK(!Edit.HandleAllocated() && !Edit.GetAutoHideVerticalScroll() && Edit.GetText() == L"short" && Edit.GetEditText() == L"short");
	Edit.Realize();
	CHECK(EditScrollVisible(Edit) && !Edit.GetAutoHideVerticalScroll());
	CHECK(!F.App.GetLastException());
	Edit.Parent = nullptr;
}
