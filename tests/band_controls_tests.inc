class TMessageCoolBar final : public TCoolBar
{
public:
	using TCoolBar::TCoolBar;
	static constexpr UINT ReadBandCount = WM_APP + 0x37;

protected:
	bool NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result) override
	{
		if (Message == ReadBandCount)
		{
			Result = static_cast<LRESULT>(GetBandCount());
			return true;
		}
		return TCoolBar::NativeMessage(Message, W, L, Result);
	}
};

int BandChevron()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Cool = Root.Create<TCoolBar>();
	Cool.Parent = &Root;
	Cool.Align = TAlign::None;
	Cool.SetGeometry(TChildGeometry{ { 0, 0 }, 125, 40 });
	CHECK(!Cool.GetShowChevron());
	Cool.ShowChevron = true;
	auto& Toolbar = Cool.Create<TToolBar>();
	Toolbar.SetShowCaptions(true);
	Toolbar.TabStop = true;
	for (const auto* Text : { L"First command", L"Second command", L"Third command" })
		Toolbar.AddItem(TToolBarButtonStyle::Push).SetLocalPresentation(TToolBarButtonStyle::Push, Text, L"", -1, true, false);
	auto& Band = Cool.AddBand();
	Band.MinWidth = 25;
	Band.MinHeight = 32;
	Band.Control = TComponentRef<TWinControl>(Toolbar);
	Root.Show();
	const auto Window = Toolbar.GetHandle();
	const auto Check = [&](bool Clipped)
	{
		REBARBANDINFOW B{ sizeof(B), RBBIM_CHILD | RBBIM_STYLE | RBBIM_IDEALSIZE | RBBIM_CHEVRONLOCATION | RBBIM_CHEVRONSTATE };
		CHECK(NativeSendMessage(Cool.GetHandle(), RB_GETBANDINFOW, 0, reinterpret_cast<LPARAM>(&B)));
		RECT R{};
		GetClientRect(Window, &R);
		CHECK(B.hwndChild == Window && (B.fStyle & RBBS_USECHEVRON));
		CHECK((R.right < static_cast<LONG>(B.cxIdeal)) == Clipped);
		auto Peer = Detail::TAccessibilityAccess::Create(Cool);
		const auto Parts = Peer->Children(0);
		CHECK(Parts.size() == (Clipped ? 2u : 1u));
		if (Clipped && Parts.size() == 2)
		{
			const auto Part = Parts.back().Part;
			const auto S = Peer->Read(Part);
			CHECK(Part == Band.GetIdentity() && S.Role == TAccessibleRole::Button && S.Bounds.Width > 0 &&
				S.Patterns.Contains(TAccessiblePattern::Invoke));
		}
	};
	Check(true);
	using Microsoft::WRL::ComPtr;
	auto Raw = NativeAccessibleRaw(Cool);
	ComPtr<IRawElementProviderFragment> Host, Button;
	CHECK(SUCCEEDED(Raw.As(&Host)) && Host->Navigate(NavigateDirection_LastChild, &Button) == S_OK && Button);
	ComPtr<IRawElementProviderSimple> ButtonProvider;
	ComPtr<IUnknown> Pattern;
	CHECK(SUCCEEDED(Button.As(&ButtonProvider)) && ButtonProvider->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && Pattern);
	unsigned Menus = 0;
	const SUBCLASSPROC Dismiss = [](HWND W, UINT M, WPARAM WP, LPARAM LP, UINT_PTR, DWORD_PTR Data) -> LRESULT
	{
		if (M == WM_INITMENUPOPUP)
		{
			++*reinterpret_cast<unsigned*>(Data);
			CHECK(PostMessageW(W, WM_KEYDOWN, VK_ESCAPE, 0));
		}
		return DefSubclassProc(W, M, WP, LP);
	};
	CHECK(SetWindowSubclass(Window, Dismiss, 1, reinterpret_cast<DWORD_PTR>(&Menus)));
	ComPtr<IInvokeProvider> Invoke;
	CHECK(SUCCEEDED(Pattern.As(&Invoke)) && Invoke->Invoke() == S_OK);
	Lease.App().ProcessMessages();
	CHECK(Menus == 1 && !Root.GetNativePopupActive());
	CHECK(RemoveWindowSubclass(Window, Dismiss, 1));
	Cool.SetGeometry(TChildGeometry{ { 0, 0 }, 560, 40 });
	Check(false);
	CHECK(ButtonProvider->GetPatternProvider(UIA_InvokePatternId, Pattern.ReleaseAndGetAddressOf()) == UIA_E_ELEMENTNOTAVAILABLE);
	Toolbar.GetItem(0).SetLocalCaption(std::wstring(120, L'W'));
	Check(true);
	Toolbar.GetItem(0).SetLocalCaption(L"First command");
	Check(false);
	Cool.SetGeometry(TChildGeometry{ { 0, 0 }, 115, 40 });
	Check(true);
	const auto Original = Lease.App().GetColorMode();
	Lease.App().SetColorMode(TColorMode::Dark);
	Check(true);
	Lease.App().SetColorMode(Original);
	Cool.AddBand().Visible = false;
	CHECK(Toolbar.GetHandle() == Window);
	SetFocus(Window);
	CHECK(GetFocus() == Window);
	Cool.MoveBand(0, 1);
	CHECK(&Cool.GetBand(1) == &Band);
	CHECK(Toolbar.GetHandle() == Window);
	CHECK(GetFocus() == Window);
	return 0;
}

void BandControls()
{
	OnPrivateDesktop(BandChevron);
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	const auto Mode = Lease.App().GetColorMode();
	Lease.App().SetColorMode(TColorMode::Dark);
	auto& Cool = Root.Create<TMessageCoolBar>();
	Cool.Parent = &Root;
	auto& A = Cool.AddBand();
	A.Text = L"First";
	auto& Button = Root.Create<TButton>();
	A.Control = TComponentRef<TWinControl>(Button);
	A.MinWidth = 35;
	auto& Toolbar = Cool.Create<TToolBar>();
	auto& B = Cool.AddBand();
	B.Control = TComponentRef<TWinControl>(Toolbar);
	CHECK(Cool.GetBandCount() == 2 && &Cool.GetBand(1) == &B);
	B.Text = L"Second";
	B.Break = false;
	auto& Control = Root.Create<TControlBar>();
	Control.Parent = &Root;
	Control.SetGeometry(TChildGeometry{ { 0, 100 }, 260, 100 });
	Control.AutoDrag = false;
	auto& Panel = Root.Create<TPanel>();
	Panel.Parent = &Control;
	Panel.SetGeometry(TChildGeometry{ { 0, 0 }, 64, 20 });
	RECT PaintGrip{};
	int Moves = 0, Infos = 0, Changes = 0, Paints = 0;
	Control.GetOnBandPaint().BindRuntime(Root,
		[&](TComponent&, TBandPaintArgs& Args)
		{
			CHECK(&Args.Control == &Panel && Args.Grip.right > Args.Grip.left);
			PaintGrip = Args.Grip;
			++Paints;
		});
	Control.GetOnBandInfo().BindRuntime(Root,
		[&](TComponent&, TBandInfoArgs& V)
		{
			++Infos;
			V.PreferredWidth = 70;
		});
	Control.GetOnBandMove().BindRuntime(Root,
		[&](TComponent&, TBandMoveArgs& V)
		{
			CHECK(&V.Control == &Panel);
			++Moves;
		});
	Cool.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	Root.Realize();
	CHECK(NativeSendMessage(Cool.GetHandle(), TMessageCoolBar::ReadBandCount, 0, 0) == 2);
	wchar_t Class[64]{};
	GetClassNameW(Cool.GetHandle(), Class, 64);
	CHECK(std::wstring_view(Class) == REBARCLASSNAMEW);
	REBARBANDINFOW Info{};
	Info.cbSize = sizeof(Info);
	Info.fMask = RBBIM_CHILD | RBBIM_CHILDSIZE;
	CHECK(NativeSendMessage(Cool.GetHandle(), RB_GETBANDINFOW, 0, reinterpret_cast<LPARAM>(&Info)));
	CHECK(Info.hwndChild == Button.GetHandle() && Info.cxMinChild > 0);
	const auto CoolDpi = *Cool.GetWindowDpi();
	Info.fMask = RBBIM_SIZE;
	Info.cx = LogicalToPixels(TLogicalSize{ 120, 0 }, CoolDpi).Width;
	CHECK(NativeSendMessage(Cool.GetHandle(), RB_SETBANDINFOW, 0, reinterpret_cast<LPARAM>(&Info)));
	NMHDR Layout{ Cool.GetHandle(), 0, RBN_LAYOUTCHANGED };
	NativeSendMessage(Root.GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&Layout));
	CHECK(NativeSendMessage(Cool.GetHandle(), RB_GETBANDINFOW, 0, reinterpret_cast<LPARAM>(&Info)));
	CHECK(A.Width == PixelsToLogical(TPixelSize{ static_cast<int>(Info.cx), 0 }, CoolDpi).Width && Changes > 0);
	CHECK(NativeSendMessage(Cool.GetHandle(), RB_MOVEBAND, 1, 0));
	NMHDR End{ Cool.GetHandle(), 0, RBN_ENDDRAG };
	NativeSendMessage(Root.GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&End));
	CHECK(&Cool.GetBand(0) == &B && Changes > 0);
	B.Visible = false;
	Info.fMask = RBBIM_STYLE;
	NativeSendMessage(Cool.GetHandle(), RB_GETBANDINFOW, 0, reinterpret_cast<LPARAM>(&Info));
	CHECK((Info.fStyle & RBBS_HIDDEN) != 0);
	Cool.MoveBand(0, 1);
	Info.fMask = RBBIM_CHILD;
	CHECK(NativeSendMessage(Cool.GetHandle(), RB_GETBANDINFOW, 1, reinterpret_cast<LPARAM>(&Info)));
	CHECK(&Cool.GetBand(1) == &B && Info.hwndChild == Toolbar.GetHandle() && Info.hwndChild);
	const auto Dc = CreateCompatibleDC(nullptr);
	NativeSendMessage(Control.GetHandle(), WM_ERASEBKGND, reinterpret_cast<WPARAM>(Dc), 0);
	DeleteDC(Dc);
	CHECK(Paints > 0);
	const auto CheckGrip = [](HWND Window, RECT Grip, UINT Message)
	{
		RECT Client{};
		GetClientRect(Window, &Client);
		TPaintedMemoryDc Image(Client.right, Client.bottom);
		Image.Fill(SystemColor(COLOR_BTNFACE));
		NativeSendMessage(Window, Message, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT | PRF_ERASEBKGND);
		int Stripes = 0;
		bool Previous = false;
		for (int Y = Grip.top; Y < Grip.bottom; ++Y)
		{
			bool Dot = false;
			for (int X = Grip.left; X < Grip.right; ++X)
			{
				const auto Ink = GetRValue(Image.Pixel(X, Y));
				Dot |= Ink > 120;
			}
			if (Dot && !Previous)
				++Stripes;
			Previous = Dot;
		}
		CHECK(Stripes >= 2);
	};
	RECT First{};
	CHECK(NativeSendMessage(Cool.GetHandle(), RB_GETRECT, 0, reinterpret_cast<LPARAM>(&First)));
	First.right = First.left + LogicalToPixels(TLogicalSize{ 6, 0 }, CoolDpi).Width;
	CheckGrip(Cool.GetHandle(), First, WM_PRINT);
	CheckGrip(Control.GetHandle(), PaintGrip, WM_ERASEBKGND);
	Control.DrawingStyle = TBarDrawingStyle::Flat;
	CheckGrip(Control.GetHandle(), PaintGrip, WM_ERASEBKGND);
	Control.DrawingStyle = TBarDrawingStyle::Normal;
	Lease.App().SetColorMode(Mode);
	const auto Bounds = *Panel.GetNativeBounds();
	const auto Dpi = *Control.GetWindowDpi();
	// WM_SETCURSOR has no coordinates. Put each hidden grip at the last message position.
	const auto CursorAt = [&](TWinControl& Bar, POINT Point)
	{
		const auto Window = Bar.GetHandle();
		const auto Position = GetMessagePos();
		POINT Pointer{ static_cast<short>(LOWORD(Position)), static_cast<short>(HIWORD(Position)) };
		MapWindowPoints(nullptr, Root.GetHandle(), &Pointer, 1);
		CHECK(SetWindowPos(Window, nullptr, Pointer.x - Point.x, Pointer.y - Point.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
		const auto SavedCursor = SetCursor(LoadCursorW(nullptr, IDC_ARROW));
		NativeSendMessage(Window, WM_SETCURSOR, reinterpret_cast<WPARAM>(Window), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
		return SetCursor(SavedCursor);
	};
	const auto Move = LoadCursorW(nullptr, IDC_SIZEALL);
	const POINT Grip{ Bounds.Left - 2, Bounds.Top + 2 };
	CHECK(CursorAt(Control, Grip) == Move);
	CHECK(CursorAt(Control, { Bounds.Left, Grip.y }) != Move);
	Control.Cursor = TCursor::Hand;
	CHECK(CursorAt(Control, Grip) == LoadCursorW(nullptr, IDC_HAND));
	Control.Cursor = TCursor::Default;
	B.Visible = true;
	Cool.Align = TAlign::None;
	RECT Band{};
	CHECK(NativeSendMessage(Cool.GetHandle(), RB_GETRECT, 1, reinterpret_cast<LPARAM>(&Band)));
	RBHITTESTINFO Hit{ { Band.left, (Band.top + Band.bottom) / 2 } };
	for (; Hit.pt.x < Band.right; ++Hit.pt.x)
	{
		NativeSendMessage(Cool.GetHandle(), RB_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
		if (Hit.flags & RBHT_GRABBER)
			break;
	}
	CHECK(Hit.pt.x < Band.right && CursorAt(Cool, Hit.pt) == Move);
	Cool.Cursor = TCursor::Hand;
	CHECK(CursorAt(Cool, Hit.pt) == LoadCursorW(nullptr, IDC_HAND));
	Cool.Cursor = TCursor::Default;
	const auto Y = LogicalToPixels(TLogicalPoint{ 0, 52 }, Dpi).Y;
	NativeSendMessage(Control.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Bounds.Left - 2, Bounds.Top + 2));
	NativeSendMessage(Control.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(30, Y + Bounds.Top + 2));
	NativeSendMessage(Control.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(30, Y + Bounds.Top + 2));
	CHECK(Moves > 0 && Infos > 0 && Control.GetBandPosition(Panel).Y == 52);
	CHECK(Panel.GetNativeBounds()->Top == Y + Bounds.Top);
}
