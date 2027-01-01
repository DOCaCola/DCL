class TPageContentProbe final : public TCustomControl
{
public:
	using TCustomControl::TCustomControl;
	std::wstring Text;
	std::vector<std::wstring> Painted;

protected:
	void Paint(HDC Dc, const RECT&) override
	{
		Painted.push_back(Text);
		TextOutW(Dc, 0, 0, Text.c_str(), static_cast<int>(Text.size()));
	}
};

struct TPagePaintTrace
{
	HWND Host, Outgoing;
	TTabSheet& Incoming;
	TWinControl& Child;
	int PrematurePaints = 0;
	bool SubtreeReady = false;
};

thread_local TPagePaintTrace* PageTrace = nullptr;

LRESULT CALLBACK ObservePageSwitch(int Code, WPARAM W, LPARAM L)
{
	if (Code == HC_ACTION && PageTrace)
	{
		auto& Trace = *PageTrace;
		const auto& M = *reinterpret_cast<const CWPSTRUCT*>(L);
		if ((M.message == WM_PAINT || M.message == WM_ERASEBKGND) && (M.hwnd == Trace.Host || IsChild(Trace.Host, M.hwnd)))
			++Trace.PrematurePaints;
		if (M.message == WM_WINDOWPOSCHANGING && Trace.Incoming.HandleAllocated() && M.hwnd == Trace.Incoming.GetHandle() &&
			(reinterpret_cast<const WINDOWPOS*>(M.lParam)->flags & SWP_SHOWWINDOW))
		{
			Trace.SubtreeReady = Trace.Child.HandleAllocated() && (GetWindowLongPtrW(Trace.Child.GetHandle(), GWL_STYLE) & WS_VISIBLE) &&
				!IsWindowVisible(M.hwnd) && IsWindowVisible(Trace.Outgoing);
		}
	}
	return CallNextHookEx(nullptr, Code, W, L);
}

int PageHeaderFocus()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Pages = Root.Create<TPageControl>();
	Pages.Parent = &Root;
	Pages.Align = TAlign::Client;
	auto& First = Pages.AddPage(L"First");
	auto& Editor = First.Create<TTextEdit>();
	Editor.Parent = &First;
	auto& Last = Pages.AddPage(L"Last");
	Root.Show(SW_SHOWNORMAL);
	SetActiveWindow(Root.GetHandle());
	SetFocus(Editor.GetHandle());
	auto Raw = NativeAccessibleRaw(Pages);
	auto Headers = AccessiblePageHeaders(*Raw.Get());
	CHECK(Headers.size() == 2 && GetFocus() == Editor.GetHandle());
	unsigned Shows = 0, Hides = 0;
	Last.GetOnShow().BindRuntime(Root,
		[&](TComponent&)
		{
			++Shows;
		});
	First.GetOnHide().BindRuntime(Root,
		[&](TComponent&)
		{
			++Hides;
		});
	unsigned Attempts = 0;
	Pages.GetOnPageChanging().BindRuntime(Root,
		[&](TComponent&, bool& Allow)
		{
			CHECK(GetFocus() == Editor.GetHandle());
			Allow = ++Attempts == 2;
		});
	CHECK(Headers.at(1)->SetFocus() == S_OK);
	PumpAccessiblePageCommands();
	CHECK(!Shows && !Hides);
	CHECK(Attempts == 1 && GetFocus() == Editor.GetHandle() && Pages.GetActivePage().Get() == &First && !Last.HandleAllocated());
	CHECK(Headers.at(1)->SetFocus() == S_OK);
	PumpAccessiblePageCommands();
	CHECK(Shows == 1 && Hides == 1);
	CHECK(Attempts == 2 && GetFocus() == Pages.GetHandle() && Pages.GetActivePage().Get() == &Last && TabCtrl_GetCurFocus(Pages.GetHandle()) == 1);
	return 0;
}

void NotebookPages()
{
	CHECK(OnPrivateDesktop(PageHeaderFocus) == 0);
	OnPrivateDesktop(
		[]
		{
			TOwnedLease Lease;
			auto& Root = *Lease.Host();
			auto& Tabs = Root.Create<TTabControl>();
			Tabs.Parent = &Root;
			Tabs.SetTabs(TStringList(std::array<std::wstring_view, 2>{ L"First", L"Last" }));
			Tabs.Align = TAlign::Top;
			auto& Book = Root.Create<TNotebook>();
			CHECK(!TPage::StaticClass().FindProperty("TabVisible"));
			CHECK(!TNotebook::StaticClass().FindProperty("TabPosition"));
			Book.GetOnPageChanging().BindRuntime(Root,
				[](TComponent&, bool&)
				{
					CHECK(false);
				});
			Book.Align = TAlign::Client;
			Book.Parent = &Root;
			auto& First = Book.AddPage(L"First");
			auto& Last = Book.AddPage(L"Last");
			std::string SheetOrder;
			Last.GetOnShow().BindRuntime(Root,
				[&](TComponent&)
				{
					SheetOrder += 'S';
				});
			First.GetOnHide().BindRuntime(Root,
				[&](TComponent&)
				{
					SheetOrder += 'H';
				});
			auto& Content = Root.Create<TPageContentProbe>();
			Content.Parent = &Last;
			Content.SetGeometry(TChildGeometry{ { 4, 4 }, 120, 24 });
			auto& Reports = Last.Create<TPanel>();
			Reports.Parent = &Last;
			Reports.SetGeometry(TChildGeometry{ { 4, 36 }, 340, 170 });
			const auto Report = [&](const wchar_t* Caption, int Top) -> TLabel&
			{
				auto& Label = Reports.Create<TLabel>();
				Label.Caption = Caption;
				Label.Parent = &Reports;
				Label.SetGeometry(TChildGeometry{ { 4, Top }, 320, 22 });
				auto& List = Reports.Create<TListView>();
				List.SetStyle(TListViewStyle::Report);
				List.Parent = &Reports;
				List.SetGeometry(TChildGeometry{ { 4, Top + 23 }, 320, 50 });
				return Label;
			};
			const std::array Labels{ &Report(L"Grouped documents", 0), &Report(L"Virtual report / 100,000 records", 80) };
			Tabs.GetOnChange().BindRuntime(Root,
				[&](TComponent&)
				{
					Book.PageIndex = Tabs.GetTabIndex();
					Content.Text = L"Populated on change";
				});
			Root.Show(SW_SHOWNOACTIVATE);
			CHECK(!Last.HandleAllocated() && !Content.HandleAllocated());
			CHECK(Book.GetPageIndex() == 0 && First.GetVisible() && !Last.GetVisible());
			TPagePaintTrace Trace{ Book.GetHandle(), First.GetHandle(), Last, Content };
			const auto Hook = SetWindowsHookExW(WH_CALLWNDPROC, ObservePageSwitch, nullptr, GetCurrentThreadId());
			CHECK(Hook);
			struct TObserve
			{
				HHOOK Hook;
				~TObserve()
				{
					PageTrace = nullptr;
					UnhookWindowsHookEx(Hook);
				}
			};
			{
				TObserve Observe{ Hook };
				PageTrace = &Trace;
				const auto Handle = Tabs.GetHandle();
				NativeSendMessage(Handle, TCM_SETCURSEL, 1, 0);
				NMHDR Change{ Handle, static_cast<UINT_PTR>(GetDlgCtrlID(Handle)), TCN_SELCHANGE };
				NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Change.idFrom, reinterpret_cast<LPARAM>(&Change));
			}
			CHECK(Trace.PrematurePaints == 0 && Trace.SubtreeReady && Content.Painted.empty());
			CHECK(GetUpdateRect(Last.GetHandle(), nullptr, FALSE) && GetUpdateRect(Content.GetHandle(), nullptr, FALSE));
			MSG Message{};
			while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&Message);
				DispatchMessageW(&Message);
			}
			CHECK(Content.Painted == std::vector<std::wstring>{ L"Populated on change" });
			CHECK(!GetUpdateRect(Last.GetHandle(), nullptr, FALSE) && !GetUpdateRect(Content.GetHandle(), nullptr, FALSE));
			for (const auto* Label : Labels)
			{
				const auto Window = Label->GetHandle();
				CHECK(IsWindowVisible(Window) && !GetUpdateRect(Window, nullptr, FALSE));
				const HDC Dc = GetDC(Window);
				RECT Bounds{};
				CHECK(Dc && GetClientRect(Window, &Bounds));
				::DclTests::TImageBitmap Image(Bounds.right, Bounds.bottom);
				CHECK(BitBlt(Image.Dc, 0, 0, Bounds.right, Bounds.bottom, Dc, 0, 0, SRCCOPY));
				ReleaseDC(Window, Dc);
				CHECK(GdiFlush());
				const auto End = Image.Pixels + Bounds.right * Bounds.bottom;
				CHECK(std::count_if(Image.Pixels, End,
						  [Background = End[-1]](auto Pixel)
						  {
							  return Pixel != Background;
						  }) > 20);
				CheckPanePixels(Window);
			}
			CHECK(SheetOrder == "SH");
			CHECK(Book.GetActivePage().Get() == &Last && Last.GetVisible() && !First.GetVisible());
			RECT Area{};
			GetClientRect(Book.GetHandle(), &Area);
			const TPixelBounds Expected{ 0, 0, Area.right, Area.bottom };
			CHECK(Last.GetNativeBounds() == Expected);
			wchar_t Class[80]{};
			GetClassNameW(Book.GetHandle(), Class, 80);
			CHECK(std::wstring_view(Class) != WC_TABCONTROLW);
			Book.ErasePage(Last);
			CHECK(Book.GetActivePage().Get() == &First && Book.GetPageIndex() == 0);
			return 0;
		});
}

void NativeTabStrip()
{
	struct TStripFixture
	{
	};

	TNativeFixtureLease<TStripFixture> Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Main";
	Root.BackgroundColor = TRgbColor{ 59, 76, 97 };
	auto& Tabs = Root.Create<TTabControl>();
	Tabs.Name = "Sections";
	Tabs.Parent = &Root;
	Tabs.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 28 });
	Tabs.SetTabs(TStringList(std::array<std::wstring_view, 1>{ L"A" }));
	Root.Realize();
	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	const auto Defaults = Save();
	CHECK(Defaults.find("MinTabWidth") == Defaults.npos && Defaults.find("ShowPaneBorder") == Defaults.npos);
	const auto ItemWidth = [&]
	{
		RECT Item{};
		CHECK(TabCtrl_GetItemRect(Tabs.GetHandle(), 0, &Item));
		return Item.right - Item.left;
	};
	RECT Client{};
	CHECK(GetClientRect(Tabs.GetHandle(), &Client));
	const auto Pixel = [&](int X, int Y)
	{
		TImageBitmap Image(Client.right, Client.bottom);
		NativeSendMessage(Tabs.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
		return GetPixel(Image.Dc, X, Y);
	};
	const auto InitialWidth = ItemWidth();
	const auto BottomPixel = [&]
	{
		return Pixel(Client.right / 2, Client.bottom - 1);
	};
	const auto Border = BottomPixel();
	const auto ExpectedWidth = LogicalToPixels(TLogicalSize{ 100, 0 }, *Tabs.GetWindowDpi()).Width;
	const auto X = (InitialWidth + ExpectedWidth) / 2;
	const auto Y = Client.bottom / 3;
	const auto BesideTab = Pixel(X, Y);
	Tabs.MinTabWidth = 100;
	Tabs.ShowPaneBorder = false;
	CHECK(Pixel(X, Y) != BesideTab);
	const auto Background = Detail::ProjectNativeColor(Root.BackgroundColor, TSystemColor::ControlFace, Detail::ReadNativeColorEnvironment()).Color;
	CHECK(ItemWidth() == ExpectedWidth && BottomPixel() == Background && Border != Background);
	Tabs.RecreateHandle();
	CHECK(ItemWidth() == ExpectedWidth && BottomPixel() == Background);
	const auto Bytes = Save();
	auto Loaded = LoadForm(Lease.Ui(), Bytes);
	auto& Read = dynamic_cast<TTabControl&>(*Loaded.GetRoot().FindComponent("Sections"));
	CHECK(Read.MinTabWidth == 100 && !Read.ShowPaneBorder);
	Tabs.MinTabWidth = -1;
	Tabs.ShowPaneBorder = true;
	CHECK(ItemWidth() == InitialWidth && BottomPixel() == Border && Save() == Defaults);
}

void SharedTabContent()
{
	NativeTabStrip();
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Control = Root.Create<TTabControl>();
	Control.Parent = &Root;
	Control.SetTabs(TStringList(std::array<std::wstring_view, 2>{ L"General", L"Details" }));
	auto& Body = Root.Create<TPanel>();
	Body.Align = TAlign::Client;
	Body.Parent = &Control;
	auto& Images = Root.Create<TImageList>();
	Images.SetImages(ImageFixture::NativeCollection());
	Control.SetImages(TComponentRef<TImageList>(Images));
	int Changes = 0;
	Control.GetOnChanging().BindRuntime(Root,
		[](TComponent&, TTabChangingArgs& A)
		{
			A.Allow = false;
		});
	Control.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	Root.Realize();
	const auto Tab = Control.GetHandle();
	CHECK(NativeSendMessage(Tab, TCM_GETITEMCOUNT, 0, 0) == 2);
	CHECK(NativeSendMessage(Tab, TCM_GETIMAGELIST, 0, 0) != 0);
	TCITEMW Item{};
	Item.mask = TCIF_IMAGE;
	CHECK(NativeSendMessage(Tab, TCM_GETITEMW, 1, reinterpret_cast<LPARAM>(&Item)) && Item.iImage == 1);
	const auto Child = Body.GetHandle();
	CHECK(Body.GetNativeBounds()->Top > 0);
	NMHDR Notice{ Tab, static_cast<UINT_PTR>(GetDlgCtrlID(Tab)), TCN_SELCHANGING };
	CHECK(NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Notice.idFrom, reinterpret_cast<LPARAM>(&Notice)) != 0);
	NativeSendMessage(Tab, TCM_SETCURSEL, 1, 0);
	Notice.code = TCN_SELCHANGE;
	NativeSendMessage(Root.GetHandle(), WM_NOTIFY, Notice.idFrom, reinterpret_cast<LPARAM>(&Notice));
	CHECK(Control.GetTabIndex() == 1 && Changes == 1 && Child == Body.GetHandle() && Body.GetVisible());
	int Rebuilt = 0;
	const auto CountTabs = [](HWND W, UINT M, WPARAM WP, LPARAM LP, UINT_PTR, DWORD_PTR Data) -> LRESULT
	{
		if (M == TCM_DELETEALLITEMS || M == TCM_DELETEITEM || M == TCM_INSERTITEMW)
			++*reinterpret_cast<int*>(Data);
		return DefSubclassProc(W, M, WP, LP);
	};
	CHECK(SetWindowSubclass(Tab, CountTabs, 1, reinterpret_cast<DWORD_PTR>(&Rebuilt)));
	const auto Previous = Images.GetImages();
	Images.ReplaceAsset(0, Previous.GetAsset(1));
	CHECK(Rebuilt == 0 && TabCtrl_GetCurSel(Tab) == 1 && Changes == 1);
	Images.SetImages(TImageCollection(std::array{ Previous.GetAsset(0) }));
	CHECK(TabCtrl_GetItem(Tab, 1, &Item) && Item.iImage == -1);
	Images.SetImages(Previous);
	CHECK(TabCtrl_GetItem(Tab, 1, &Item) && Item.iImage == 1);
	CHECK(Rebuilt == 0 && TabCtrl_GetCurSel(Tab) == 1);
	CHECK(RemoveWindowSubclass(Tab, CountTabs, 1));
	Control.SetAccessibleName(TExplicitAccessibleText{ L"Pages" });
	Control.SetHint(L"Choose a page|Changes the current view");
	auto Raw = NativeAccessibleRaw(Control);
	ToolbarInteger(*Raw.Get(), UIA_ControlTypePropertyId, UIA_TabControlTypeId);
	ToolbarText(*Raw.Get(), UIA_NamePropertyId, L"Pages");
	ToolbarText(*Raw.Get(), UIA_HelpTextPropertyId, L"Choose a page");
	auto Legacy = NativeAccessiblePattern<ILegacyIAccessibleProvider>(*Raw.Get(), UIA_LegacyIAccessiblePatternId);
	BSTR Help = nullptr;
	CHECK(Legacy->get_Help(&Help) == S_OK && Help && std::wstring_view(Help) == L"Choose a page");
	SysFreeString(Help);
	auto First = ToolbarChild(*Raw.Get(), 0);
	ToolbarInteger(*First.Get(), UIA_ControlTypePropertyId, UIA_TabItemControlTypeId);
	ToolbarText(*First.Get(), UIA_NamePropertyId, L"General");
	auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*First.Get(), UIA_SelectionItemPatternId);
	CHECK(Select->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Control.GetTabIndex() == 1 && Changes == 1);
	Control.GetOnChanging().BindRuntime(Root,
		[](TComponent&, TTabChangingArgs& Args)
		{
			Args.Allow = true;
		});
	CHECK(Select->Select() == S_OK);
	DrainAccessibleSourceCommands();
	BOOL Selected = FALSE;
	CHECK(Select->get_IsSelected(&Selected) == S_OK && Selected && Control.GetTabIndex() == 0 && Changes == 2);
	Control.Multiline = true;
	Control.TabPosition = TTabPosition::Right;
	CHECK((GetWindowLongPtrW(Control.GetHandle(), GWL_STYLE) & TCS_VERTICAL) != 0);
	CHECK(Body.GetNativeBounds()->Width < Control.GetNativeBounds()->Width);
	Root.Erase(Images);
	CHECK(!Control.GetImages() && !NativeSendMessage(Control.GetHandle(), TCM_GETIMAGELIST, 0, 0));
}

void OwnerDrawnTabs()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Strip = Root.Create<TDockTabSet>();
	Strip.Parent = &Root;
	Strip.SetTabs(TStringList(std::array<std::wstring_view, 2>{ L"Tools", L"Output" }));
	Strip.SetStyle(TTabSetStyle::SoftTabs);
	Root.Realize();
	CHECK(Strip.GetSoftTop() && (GetWindowLongPtrW(Strip.GetHandle(), GWL_STYLE) & TCS_OWNERDRAWFIXED));
	int Clicks = 0;
	Strip.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++Clicks;
		});
	bool Accept = false;
	Strip.GetOnChange().BindRuntime(Root,
		[&](TComponent&, TTabChangingArgs& A)
		{
			A.Allow = Accept;
		});
	Strip.SetTabIndex(1);
	CHECK(Strip.GetTabIndex() == 0 && Clicks == 0);
	Accept = true;
	Strip.SetTabIndex(1);
	CHECK(Strip.GetTabIndex() == 1 && Clicks == 1);
}
