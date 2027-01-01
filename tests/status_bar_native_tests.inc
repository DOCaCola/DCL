#define S3_CHECK(E)                                                                                                                                  \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		Check(Passed, #E, __LINE__);                                                                                                                 \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TStatusNotifyReceipt
{
	HWND Source = nullptr;
	unsigned Notifications = 0;
	DWORD_PTR LastIndex = 0;

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Receipt = *reinterpret_cast<TStatusNotifyReceipt*>(Data);
		if (Message == WM_NOTIFY && L)
		{
			const auto& Header = *reinterpret_cast<NMHDR*>(L);
			if (Header.hwndFrom == Receipt.Source && Header.code == NM_DBLCLK)
			{
				++Receipt.Notifications;
				Receipt.LastIndex = reinterpret_cast<NMMOUSE*>(L)->dwItemSpec;
			}
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

void StatusNativeClick(TStatusBar& Bar, std::size_t Index)
{
	const auto Rect = Dcl::Detail::PixelBoundsToRect(Bar.GetPanelRect(Index).value());
	S3_CHECK(Rect.right > Rect.left && Rect.bottom > Rect.top);
	const auto Point = MAKELPARAM((Rect.left + Rect.right) / 2, (Rect.top + Rect.bottom) / 2);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDBLCLK, MK_LBUTTON, Point);
	if (Bar.HandleAllocated())
		NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, Point);
}

void StatusTextPaint()
{
	OnPrivateDesktop(
		[]
		{
			TUiContext Ui;
			TApplication App(Ui);
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->SetGeometry(TFormGeometry{ { 20, 20 }, { 560, 250 } });
			auto& Bar = Form->Create<TStatusBar>();
			Bar.Parent = Form.get();
			Bar.SetPanels(std::array{ TStatusBarPanel{ L"", 120 }, TStatusBarPanel{ L"Middle", 120 }, TStatusBarPanel{ L"", 180 } });
			auto& Action = Form->Create<TActionList>().Add();
			Action.GetOnExecute().BindRuntime(*Form,
				[&](TComponent&)
				{
					Bar.SetPanelText(0, L"Processor");
					Bar.SetPanelText(2, L"Memory");
				});
			Form->Show(SW_SHOWNOACTIVATE);
			const auto Window = Bar.GetHandle();
			struct TPaintCount
			{
				unsigned Paints = 0, Erases = 0;
			} Count;
			const SUBCLASSPROC Observe = [](HWND Wnd, UINT Msg, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data) -> LRESULT
			{
				auto& Observed = *reinterpret_cast<TPaintCount*>(Data);
				if (Msg == WM_PAINT)
					++Observed.Paints;
				if (Msg == WM_ERASEBKGND)
					++Observed.Erases;
				return DefSubclassProc(Wnd, Msg, W, L);
			};
			const auto PumpPaint = [&]
			{
				MSG Event{};
				S3_CHECK(Count.Erases == 0 && PeekMessageW(&Event, Window, WM_PAINT, WM_PAINT, PM_REMOVE));
				const auto Before = Count.Paints;
				DispatchMessageW(&Event);
				S3_CHECK(Count.Paints == Before + 1 && !GetUpdateRect(Window, nullptr, FALSE));
			};
			const auto Pixels = [&](int Part)
			{
				RECT R{};
				S3_CHECK(SendMessageW(Window, SB_GETRECT, Part, reinterpret_cast<LPARAM>(&R)));
				TImageBitmap Image(R.right - R.left, R.bottom - R.top);
				const auto Dc = GetDC(Window);
				const auto Copied = BitBlt(Image.Dc, 0, 0, Image.Width, Image.Height, Dc, R.left, R.top, SRCCOPY);
				ReleaseDC(Window, Dc);
				S3_CHECK(Copied && GdiFlush());
				return std::vector<std::uint32_t>(Image.Pixels, Image.Pixels + Image.Width * Image.Height);
			};
			auto Peer = Detail::TAccessibilityAccess::Create(Bar);
			const auto Parts = Peer->Children(0);
			for (const auto Mode : { TColorMode::Light, TColorMode::Dark })
			{
				App.SetColorMode(Mode);
				S3_CHECK(SetWindowSubclass(Window, Observe, 1, reinterpret_cast<DWORD_PTR>(&Count)));
				Bar.SetSimplePanel(false);
				PaintPendingScene(Form->GetHandle());
				const auto First = Pixels(0), Last = Pixels(2);
				Count = {};
				S3_CHECK(Action.Execute());
				const auto Text = [&](unsigned Part)
				{
					wchar_t Buffer[64]{};
					SendMessageW(Window, SB_GETTEXTW, Part, reinterpret_cast<LPARAM>(Buffer));
					return std::wstring(Buffer);
				};
				S3_CHECK(Text(0) == L"Processor" && Text(2) == L"Memory");
				S3_CHECK(Peer->Read(Parts.at(0).Part).Name == L"Processor" && Peer->Read(Parts.at(2).Part).Name == L"Memory");
				S3_CHECK(Pixels(0) == First && Pixels(2) == Last);
				PumpPaint();
				S3_CHECK(Pixels(0) != First && Pixels(2) != Last);
				auto Panels = std::array{ Bar.GetPanel(0), Bar.GetPanel(1), Bar.GetPanel(2) };
				Panels[0].Text.clear();
				Panels[2].Text.clear();
				Count = {};
				Bar.SetPanels(Panels);
				PumpPaint();
				S3_CHECK(Pixels(0) == First && Pixels(2) == Last);
				Bar.SetSimplePanel(true);
				PaintPendingScene(Form->GetHandle());
				Count = {};
				Bar.SetSimpleText(Mode == TColorMode::Light ? L"Ready" : L"Done");
				S3_CHECK(Text(0) == Bar.GetSimpleText() && Peer->Read(0).Name == Bar.GetSimpleText());
				PumpPaint();
				S3_CHECK(RemoveWindowSubclass(Window, Observe, 1));
			}
			return 0;
		});
}

void StatusNativeRoutes()
{
	StatusTextPaint();
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Form->Visible = false;
		Form->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 640, 480 } });
		auto Foreign = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Foreign->Visible = false;
		auto& Bar = Form->Create<TStatusBar>();
		Bar.Parent = Form.get();
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			Bar.ControlId = 0x731;
		Bar.SetPanels(std::array{ TStatusBarPanel{ L"First", 120 }, TStatusBarPanel{ L"Second", 90 } });
		unsigned Calls = 0;
		std::optional<std::size_t> Clicked;
		Bar.GetOnPanelDoubleClick().BindRuntime(*Form,
			[&](TComponent& Sender)
			{
				S3_CHECK(&Sender == &Bar);
				Clicked = Bar.GetClickedPanel();
				S3_CHECK(Clicked);
				++Calls;
			});
		Form->Realize();
		Foreign->Realize();
		const auto Window = Bar.GetHandle();
		TStatusNotifyReceipt Receipt{ Window };
		S3_CHECK(SetWindowSubclass(Form->GetHandle(), TStatusNotifyReceipt::Procedure, 0x7A31, reinterpret_cast<DWORD_PTR>(&Receipt)));
		StatusNativeClick(Bar, 0);
		StatusNativeClick(Bar, 1);
		const auto Expected = Mode.GetCreationMode() == TCreationMode::Runtime ? 2u : 0u;
		S3_CHECK(Calls == Expected);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			S3_CHECK(Receipt.Notifications == 2 && Receipt.LastIndex == 1 && Clicked == 1 && Bar.GetClickedPanel() == 1);
		RECT Client{};
		S3_CHECK(GetClientRect(Window, &Client));
		NativeSendMessage(Window, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(Client.right - 8, Client.bottom / 2));
		NativeSendMessage(Window, WM_LBUTTONUP, 0, MAKELPARAM(Client.right - 8, Client.bottom / 2));
		const auto Notify = [&](HWND Parent, HWND Source, UINT_PTR Id, DWORD_PTR Index)
		{
			NMMOUSE Mouse{};
			Mouse.hdr = { Source, Id, NM_DBLCLK };
			Mouse.dwItemSpec = Index;
			NativeSendMessage(Parent, WM_NOTIFY, Id, reinterpret_cast<LPARAM>(&Mouse));
		};
		Notify(Form->GetHandle(), Window, Bar.GetControlId(), static_cast<DWORD_PTR>(-1));
		Notify(Form->GetHandle(), Window, Bar.GetControlId(), Bar.GetPanelCount());
		S3_CHECK(Calls == Expected && !Bar.GetClickedPanel());
		Notify(Form->GetHandle(), Window, Bar.GetControlId() + 1, 0);
		Notify(Foreign->GetHandle(), Window, Bar.GetControlId(), 0);
		S3_CHECK(Calls == Expected && !Bar.GetClickedPanel());
		Bar.Enabled = false;
		Notify(Form->GetHandle(), Window, Bar.GetControlId(), 0);
		S3_CHECK(Calls == Expected && !Bar.GetClickedPanel());
		Bar.Enabled = true;
		const auto Generation = Access::View(Bar).Generation;
		Bar.RecreateHandle();
		S3_CHECK(Access::View(Bar).Generation > Generation && !Bar.GetClickedPanel());
		S3_CHECK(Window != Bar.GetHandle() && !IsWindow(Window));
		Notify(Form->GetHandle(), Window, Bar.GetControlId(), 0);
		S3_CHECK(Calls == Expected && !App.GetLastException());
		std::printf(
			"7J_NATIVE_ROUTE mode=%s native_valid=%u background_refused=1 out_of_range_refused=1 wrong_id_parent_source_refused=1 disabled_refused=1 recreation_generation=1\n",
			Mode.GetCreationMode() == TCreationMode::Runtime ? "Runtime" : "Design", Calls);
		{
			auto& Tool = Form->Create<TToolBar>();
			Tool.Parent = &Bar;
			auto Hosted = Bar.GetPanel(0);
			Hosted.Control = TComponentRef<TWinControl>(Tool);
			Bar.SetPanel(0, Hosted);
			TStatusMessages Messages(*Form, Bar);
			Bar.SetPanelText(0, L"Updated");
			Messages.Expect(1, 0, 0, "Text only");
			S3_CHECK(Messages.GeometryReads == 0);
			Messages.Reset();
			auto Panels = std::array{ Bar.GetPanel(0), Bar.GetPanel(1) };
			Panels[0].Text = L"Updated first";
			Panels[1].Text = L"Updated second";
			Bar.SetPanels(Panels);
			Messages.Expect(2, 0, 0, "Text batch");
			S3_CHECK(Messages.GeometryReads == 0);
		}
	}
	StatusGateRetirement();
	for (unsigned Case = 0; Case < 3; ++Case)
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
		Form->Visible = false;
		auto& Bar = Form->Create<TStatusBar>();
		Bar.Parent = Form.get();
		Bar.SetPanels(std::array{ TStatusBarPanel{ L"Ready", -1 } });
		const TComponentRef<TStatusBar> Source(Bar);
		const TComponentRef<TForm> Owner(*Form);
		unsigned Calls = 0;
		Bar.GetOnPanelDoubleClick().BindRuntime(*Form,
			[&](TComponent& Sender)
			{
				S3_CHECK(&Sender == Source.Get() && Source.Get()->GetClickedPanel() == 0);
				++Calls;
				if (Case == 0)
				{
					Source.Get()->SetPanelText(0, L"Mutated in handler");
					S3_CHECK(!Source.Get()->GetClickedPanel());
				}
				else if (Case == 1)
					Form->Erase(*Source.Get());
				else
					Form.reset();
			});
		Form->Realize();
		const auto Window = Bar.GetHandle();
		const auto R = Dcl::Detail::PixelBoundsToRect(Bar.GetPanelRect(0).value());
		NativeSendMessage(Window, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2));
		S3_CHECK(Calls == 1 && !App.GetLastException());
		if (Case == 0)
			S3_CHECK(Source && Source.Get()->GetPanel(0).Text == L"Mutated in handler" && !Source.Get()->GetClickedPanel());
		else
			S3_CHECK(!Source && !IsWindow(Window) && (Case == 1 ? static_cast<bool>(Owner) : !Owner));
		std::printf("7J_NATIVE_HANDLER case=%u called_once=1 clicked_before_handler=1 no_stale_access=1\n", Case);
	}
}

struct TStatusProjectionActor
{
	std::function<void()> Call;
	bool Armed = true;
	unsigned Entries = 0;
	std::exception_ptr Error;

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
	{
		auto& Actor = *reinterpret_cast<TStatusProjectionActor*>(Data);
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == SB_SETICON && L && Actor.Armed)
		{
			Actor.Armed = false;
			++Actor.Entries;
			try
			{
				Actor.Call();
			}
			catch (...)
			{
				Actor.Error = std::current_exception();
			}
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		return Result;
	}
};

#undef S3_CHECK
