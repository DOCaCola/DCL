#define TRAY_CHECK(E)                                                                                                                                \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TTrayShellCapture
{
	inline static TTrayShellCapture* Active = nullptr;

	struct TCall
	{
		DWORD Operation;
		NOTIFYICONDATAW Data;
	};

	struct TStall
	{
		HANDLE Entered = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		HANDLE Release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		std::atomic<bool> TimedOut = false;
		DWORD Thread = 0;

		~TStall()
		{
			CloseHandle(Release);
			CloseHandle(Entered);
		}
	};

	TStall* Stall = nullptr;
	std::vector<TCall> Received;
	std::atomic<unsigned> Deletes{};

	std::vector<TCall> Calls() const
	{
		Detail::TTrayIconTestAccess::Drain();
		return Received;
	}

	std::optional<DWORD> Fail;
	unsigned BoundsRequests = 0, MatchesBeforeFailure = 0;

	static BOOL WINAPI Notify(DWORD Op, PNOTIFYICONDATAW Data)
	{
		auto& F = *Active;
		F.Received.push_back({ Op, *Data });
		if (Op == NIM_DELETE)
			++F.Deletes;
		if (F.Stall && Op == NIM_MODIFY)
		{
			F.Stall->Thread = GetCurrentThreadId();
			SetEvent(F.Stall->Entered);
			if (WaitForSingleObject(F.Stall->Release, 3000) != WAIT_OBJECT_0)
				F.Stall->TimedOut = true;
		}
		if (F.Fail == Op)
		{
			if (!F.MatchesBeforeFailure)
			{
				F.Fail.reset();
				return FALSE;
			}
			--F.MatchesBeforeFailure;
		}
		return TRUE;
	}

	static HRESULT WINAPI Bounds(const NOTIFYICONIDENTIFIER* Key, RECT* Result)
	{
		auto& F = *Active;
		++F.BoundsRequests;
		CHECK(Key->cbSize == sizeof(*Key) && Key->hWnd == F.Calls().front().Data.hWnd && Key->uID != 0);
		*Result = { -100, 20, -80, 40 };
		return S_OK;
	}

	TTrayShellCapture()
	{
		Active = this;
		Detail::TTrayIconTestAccess::SetShellCalls(Notify, Bounds);
	}

	~TTrayShellCapture()
	{
		Detail::TTrayIconTestAccess::Drain();
		Detail::TTrayIconTestAccess::SetShellCalls(nullptr, nullptr);
		Active = nullptr;
	}

	NOTIFYICONDATAW Registered(std::size_t At) const
	{
		TRAY_CHECK(Calls().size() >= At + 2);
		const auto Add = Received[At];
		const auto Version = Received[At + 1];
		TRAY_CHECK(
			Add.Operation == NIM_ADD && Add.Data.cbSize == sizeof(Add.Data) && Add.Data.uFlags == (NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP));
		TRAY_CHECK(Version.Operation == NIM_SETVERSION && Version.Data.uVersion == NOTIFYICON_VERSION_4 && Add.Data.uID == Version.Data.uID &&
			Add.Data.hWnd == Version.Data.hWnd);
		TRAY_CHECK(Add.Data.hIcon && Add.Data.uCallbackMessage && Add.Data.uID && IsWindow(Add.Data.hWnd));
		TRAY_CHECK(!IsWindowVisible(Add.Data.hWnd) && GetAncestor(Add.Data.hWnd, GA_ROOT) == Add.Data.hWnd && !GetWindow(Add.Data.hWnd, GW_OWNER));
		TRAY_CHECK(GetWindowLongPtrW(Add.Data.hWnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW);
		return Add.Data;
	}

	static void Send(const NOTIFYICONDATAW& D, UINT Message, POINT P = { 0, 0 })
	{
		SendMessageW(D.hWnd, D.uCallbackMessage, MAKEWPARAM(P.x, P.y), MAKELPARAM(Message, D.uID));
	}
};

bool TrayIconAlive(HICON Icon)
{
	ICONINFO Info{};
	if (!GetIconInfo(Icon, &Info))
		return false;
	if (Info.hbmColor)
		DeleteObject(Info.hbmColor);
	if (Info.hbmMask)
		DeleteObject(Info.hbmMask);
	return true;
}

void CheckShellMessageFilter(HWND Window, UINT Message)
{
	// An in-process SendMessage succeeds even if Explorer cannot reach an elevated window.
	CHANGEFILTERSTRUCT Filter{ sizeof(Filter) };
	CHECK(ChangeWindowMessageFilterEx(Window, Message, MSGFLT_ALLOW, &Filter));
	CHECK(Filter.ExtStatus == MSGFLTINFO_ALREADYALLOWED_FORWND);
}

int TraySessionEnd()
{
	TTrayShellCapture Shell;
	HWND Receiver{};
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& Tray = Form->Create<TTrayIcon>();
		Form->Show();
		const auto Main = Form->GetHandle();
		Tray.Visible = true;
		const auto Add = Shell.Registered(0);
		Receiver = Add.hWnd;
		constexpr LPARAM Reason = ENDSESSION_CLOSEAPP;
		for (const auto Window : { Receiver, Main })
			TRAY_CHECK(SendMessageW(Window, WM_QUERYENDSESSION, 0, Reason));
		for (const auto Window : { Receiver, Main })
			SendMessageW(Window, WM_ENDSESSION, FALSE, Reason);
		TRAY_CHECK(Shell.Calls().size() == 2 && !Shell.Deletes);
		for (const auto Window : { Receiver, Main })
		{
			TRAY_CHECK(SendMessageW(Window, WM_QUERYENDSESSION, 0, Reason));
			SendMessageW(Window, WM_ENDSESSION, TRUE, Reason);
			CHECK(Shell.Deletes == 1);
			SendMessageW(Window, WM_CLOSE, 0, 0);
		}
		CHECK(IsWindow(Receiver) && !IsWindow(Main) && !App.GetLastException());
	}
	TRAY_CHECK(!IsWindow(Receiver) && Shell.Calls().size() == 3 && Shell.Deletes == 1);
	return 0;
}

void TrayIconRuntime()
{
	TTrayShellCapture F;
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	auto& Tray = Form->Create<TTrayIcon>();
	TRAY_CHECK(!Tray.Visible && !Tray.ContextMenu && Tray.Icon.GetCount() == 0 && F.Calls().empty());
	unsigned Clicks = 0, Double = 0, Balloons = 0;
	Tray.GetOnClick().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Tray);
			++Clicks;
		});
	Tray.GetOnDblClick().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Tray);
			++Double;
		});
	Tray.GetOnBalloonClick().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Tray);
			++Balloons;
		});
	Tray.Hint = L"Ready";
	Tray.Visible = true;
	const auto First = F.Registered(0);
	TRAY_CHECK(std::wstring_view(First.szTip) == L"Ready" && TrayIconAlive(First.hIcon));
	const auto Restart = RegisterWindowMessageW(L"TaskbarCreated");
	TRAY_CHECK(Restart);
	CheckShellMessageFilter(First.hWnd, Restart);
	const TImageCollection Icon(std::array{ ImageFixture::VariantCollection().GetAsset(0) });
	Tray.Icon = Icon;
	TRAY_CHECK(F.Calls().size() == 3 && F.Calls().back().Operation == NIM_MODIFY && F.Calls().back().Data.uFlags == NIF_ICON);
	const auto Replacement = F.Calls().back().Data.hIcon;
	TRAY_CHECK(TrayIconAlive(Replacement) && !TrayIconAlive(First.hIcon));
	const std::wstring Mark = L"\U0001F600";
	const auto LongTip = std::wstring(126, L't') + Mark + L"|More details";
	Tray.Hint = LongTip;
	TRAY_CHECK(Tray.Hint == LongTip && std::wstring_view(F.Calls().back().Data.szTip) == std::wstring(126, L't'));
	Tray.BalloonTitle = std::wstring(62, L'y') + Mark;
	Tray.BalloonHint = std::wstring(254, L'z') + Mark;
	Tray.ShowBalloonHint();
	const auto Last = F.Calls().back().Data;
	TRAY_CHECK(std::wstring_view(Last.szInfoTitle) == std::wstring(62, L'y') && std::wstring_view(Last.szInfo) == std::wstring(254, L'z'));
	Tray.BalloonHint = L"";
	Tray.BalloonTitle = L"";
	Tray.Hint = L"Working|Work is in progress";
	TRAY_CHECK(F.Calls().back().Data.uFlags == (NIF_TIP | NIF_SHOWTIP) && F.Calls().back().Data.uID == First.uID);
	const auto AfterHint = F.Calls().size();
	Tray.Hint = L"Working|New detail";
	TRAY_CHECK(F.Calls().size() == AfterHint);
	Tray.ShowBalloonHint();
	Tray.BalloonHint = L"Finished";
	Tray.BalloonTitle = L"Report";
	Tray.BalloonTimeout = 21000;
	Tray.BalloonFlags = TBalloonFlags::Warning;
	TRAY_CHECK(F.Calls().size() == AfterHint);
	Tray.ShowBalloonHint();
	const auto Balloon = F.Calls().back();
	TRAY_CHECK(Balloon.Operation == NIM_MODIFY && Balloon.Data.uFlags == NIF_INFO && Balloon.Data.uTimeout == 21000 &&
		Balloon.Data.dwInfoFlags == NIIF_WARNING && std::wstring_view(Balloon.Data.szInfo) == L"Finished" &&
		std::wstring_view(Balloon.Data.szInfoTitle) == L"Report");
	for (const auto Message : { UINT(WM_LBUTTONUP), UINT(NIN_SELECT), UINT(NIN_KEYSELECT), UINT(WM_LBUTTONDBLCLK), UINT(NIN_BALLOONTIMEOUT),
			 UINT(NIN_BALLOONHIDE), UINT(NIN_BALLOONUSERCLICK) })
		F.Send(First, Message);
	TRAY_CHECK(Clicks == 2 && Double == 1 && Balloons == 1);
	unsigned Down = 0, Move = 0, Up = 0;
	Tray.GetOnMouseDown().BindRuntime(Tray,
		[&](TComponent&, const TTrayMouseArgs& V)
		{
			if (V.Button == TMouseButton::Left)
				++Down;
		});
	Tray.GetOnMouseMove().BindRuntime(Tray,
		[&](TComponent&, const TTrayMouseArgs& V)
		{
			if (V.ScreenPosition.X == 23)
				++Move;
		});
	Tray.GetOnMouseUp().BindRuntime(Tray,
		[&](TComponent&, const TTrayMouseArgs& V)
		{
			if (V.Button == TMouseButton::Left)
				++Up;
		});
	for (UINT Msg : { WM_LBUTTONDOWN, WM_MOUSEMOVE, WM_LBUTTONUP })
		F.Send(First, Msg, { 23, 15 });
	auto& Frames = Form->Create<TImageList>();
	Frames.SetImages(ImageFixture::NativeCollection());
	Tray.Icons = TComponentRef<TImageList>(Frames);
	const auto FirstFrame = F.Calls().back().Data.hIcon;
	const DWORD Thread = GetCurrentThreadId();
	unsigned FramesSeen = 0;
	Tray.GetOnAnimate().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			TRAY_CHECK(&Sender == &Tray && GetCurrentThreadId() == Thread && Tray.IconIndex == FramesSeen);
			if (++FramesSeen == 2)
				Tray.Animate = false;
		});
	Tray.AnimateInterval = USER_TIMER_MINIMUM;
	Tray.Animate = true;
	SendMessageW(First.hWnd, WM_CLOSE, 0, 0);
	TRAY_CHECK(IsWindow(First.hWnd) && !F.Deletes);
	F.Send(First, WM_MOUSEMOVE, { 23, 15 });
	MSG Tick{};
	TRAY_CHECK(GetMessageW(&Tick, First.hWnd, WM_TIMER, WM_TIMER) > 0);
	DispatchMessageW(&Tick);
	TRAY_CHECK(Down == 1 && Move == 2 && Up == 1 && Tray.IconIndex == 1 && FramesSeen == 1);
	TRAY_CHECK(GetMessageW(&Tick, First.hWnd, WM_TIMER, WM_TIMER) > 0);
	DispatchMessageW(&Tick);
	TRAY_CHECK(!Tray.Animate && FramesSeen == 2 && Tray.IconIndex == 1);
	DispatchMessageW(&Tick);
	TRAY_CHECK(FramesSeen == 2 && Tray.IconIndex == 1);
	const auto SecondFrame = F.Calls().back().Data.hIcon;
	Tray.IconIndex = 0;
	TRAY_CHECK(F.Calls().back().Data.hIcon == FirstFrame);
	Tray.IconIndex = 1;
	TRAY_CHECK(F.Calls().back().Data.hIcon == SecondFrame);
	Frames.ReplaceAsset(1, Frames.GetImages().GetAsset(0));
	TRAY_CHECK(TrayIconAlive(F.Calls().back().Data.hIcon) && !TrayIconAlive(SecondFrame));
	{
		TTrayShellCapture::TStall Stall;
		const auto Start = F.Calls().size();
		F.Stall = &Stall;
		Tray.Hint = L"Collecting";
		const auto Entered = WaitForSingleObject(Stall.Entered, 3000);
		Tray.Hint = L"Intermediate";
		Tray.IconIndex = 0;
		Tray.Hint = L"Working|Latest";
		const bool Updated = Tray.Hint == L"Working|Latest" && Tray.IconIndex == 0;
		SetEvent(Stall.Release);
		const auto Calls = F.Calls();
		F.Stall = nullptr;
		TRAY_CHECK(Entered == WAIT_OBJECT_0 && Updated && !Stall.TimedOut && Stall.Thread != GetCurrentThreadId());
		TRAY_CHECK(Calls.size() == Start + 2 && Calls[Start].Data.uFlags == (NIF_TIP | NIF_SHOWTIP) && !Calls[Start].Data.hIcon &&
			std::wstring_view(Calls[Start].Data.szTip) == L"Collecting");
		TRAY_CHECK(Calls.back().Data.uFlags == (NIF_TIP | NIF_SHOWTIP | NIF_ICON) && TrayIconAlive(Calls.back().Data.hIcon) &&
			std::wstring_view(Calls.back().Data.szTip) == L"Working");
	}
	auto Other = MakeComponent<TTrayIcon>(TConstructionContext(Ui));
	const auto Next = F.Calls().size();
	Other->Visible = true;
	const auto Second = F.Registered(Next);
	TRAY_CHECK(Second.hWnd == First.hWnd && Second.uID != First.uID);
	auto At = F.Calls().size();
	SendMessageW(First.hWnd, Restart, 0, 0);
	TRAY_CHECK(F.Calls().size() == At + 4);
	auto Live = F.Registered(At);
	const auto OtherLive = F.Registered(At + 2);
	TRAY_CHECK(Live.uID == First.uID && OtherLive.uID == Second.uID && std::wstring_view(Live.szTip) == L"Working" && Live.szInfo[0] == 0);
	F.Send(First, NIN_SELECT);
	F.Send(Live, NIN_SELECT);
	TRAY_CHECK(Clicks == 4);
	for (unsigned Cycle = 0; Cycle < 3; ++Cycle)
	{
		Tray.Visible = false;
		F.Send(First, NIN_SELECT);
		TRAY_CHECK(Clicks == 4 + Cycle);
		const auto Position = F.Calls().size();
		Tray.Visible = true;
		TRAY_CHECK(F.Registered(Position).uID == First.uID);
		F.Send(First, NIN_SELECT);
		TRAY_CHECK(Clicks == 5 + Cycle);
	}
	Other->Visible = false;
	TRAY_CHECK(F.Calls().back().Operation == NIM_DELETE && F.Calls().back().Data.uID == OtherLive.uID);
	Other.reset();
	At = F.Calls().size();
	SendMessageW(Live.hWnd, Restart, 0, 0);
	TRAY_CHECK(F.Calls().size() == At + 2);
	Live = F.Registered(At);
	TRAY_CHECK(Live.uID == First.uID);
	{
		auto ReplacementIcon = MakeComponent<TTrayIcon>(TConstructionContext(Ui));
		unsigned Calls = 0;
		ReplacementIcon->GetOnClick().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Calls;
			});
		const auto Position = F.Calls().size();
		ReplacementIcon->Visible = true;
		const auto Current = F.Registered(Position);
		TRAY_CHECK(Current.uID != First.uID && Current.uID != Second.uID);
		F.Send(Second, NIN_SELECT);
		TRAY_CHECK(!Calls && Clicks == 7);
		F.Send(Current, NIN_SELECT);
		TRAY_CHECK(Calls == 1);
	}
	auto& Actions = Form->Create<TActionList>();
	auto& Action = Actions.Add();
	Form->SetActionList(TComponentRef<TActionList>(Actions));
	unsigned Executions = 0, Openings = 0;
	Action.GetOnExecute().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Executions;
		});
	auto& Menu = Form->Create<TContextMenu>();
	auto& Item = Menu.AddItem(TMenuItemKind::Command);
	Item.SetAction(TComponentRef<TAction>(Action));
	Menu.GetOnOpening().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Menu);
			++Openings;
			CHECK(Item.GetAction().Get()->Execute());
			Tray.SetContextMenu({});
		});
	for (POINT Point : { POINT{ -30, 15 }, POINT{ -1, -1 } })
	{
		Tray.SetContextMenu(TComponentRef<TContextMenu>(Menu));
		F.Send(Live, WM_CONTEXTMENU, Point);
		TRAY_CHECK(F.Calls().back().Operation == NIM_SETFOCUS && F.Calls().back().Data.uID == Live.uID);
	}
	TRAY_CHECK(Executions == 2 && Openings == 2 && F.BoundsRequests == 1);
	Tray.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	Form->Erase(Menu);
	TRAY_CHECK(!Tray.GetContextMenu().GetIdentity());
	At = F.Calls().size();
	F.Send(Live, WM_CONTEXTMENU);
	TRAY_CHECK(F.Calls().size() == At);
	Tray.GetOnClick().BindRuntime(*Form,
		[&](TComponent&)
		{
			Form->Erase(Tray);
		});
	F.Send(Live, NIN_SELECT);
	TRAY_CHECK(F.Calls().back().Operation == NIM_DELETE && F.Calls().back().Data.uID == Live.uID && !TrayIconAlive(Live.hIcon));
	At = F.Calls().size();
	F.Send(Live, NIN_SELECT);
	SendMessageW(Live.hWnd, Restart, 0, 0);
	TRAY_CHECK(F.Calls().size() == At && !App.GetLastException());
}

void TrayIconFailures()
{
	TTrayShellCapture F;
	TUiContext Ui;
	TApplication App(Ui);
	auto Tray = MakeComponent<TTrayIcon>(TConstructionContext(Ui));
	F.Fail = NIM_ADD;
	Tray->Visible = true;
	TRAY_CHECK(Tray->Visible && F.Calls().size() == 1);
	TUiContext Foreign;
	auto Menu = MakeComponent<TContextMenu>(TConstructionContext(Foreign));
	TRAY_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Tray->SetContextMenu(TComponentRef<TContextMenu>(*Menu));
		}));
	auto DesignMenu = MakeComponent<TContextMenu>(TConstructionContext(Ui, TConstructionMode::Design()));
	TRAY_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Tray->SetContextMenu(TComponentRef<TContextMenu>(*DesignMenu));
		}));
	TRAY_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Tray->BalloonTitle = std::wstring_view(L"a\0b", 3);
		}));
	TRAY_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Tray->BalloonFlags = static_cast<TBalloonFlags>(4);
		}));
	unsigned Clicks = 0;
	Tray->GetOnClick().BindRuntime(*Tray,
		[&](TComponent&)
		{
			++Clicks;
		});
	F.Send(F.Calls().front().Data, NIN_SELECT);
	auto Other = MakeComponent<TComponent>(TConstructionContext(Ui));
	Other.reset();
	TRAY_CHECK(F.Calls().size() == 1 && Clicks == 0);
	F.Fail = NIM_SETVERSION;
	Tray->Hint = L"Preparing";
	TRAY_CHECK(F.Calls().size() == 4 && F.Calls()[1].Operation == NIM_ADD && F.Calls()[2].Operation == NIM_SETVERSION &&
		F.Calls()[3].Operation == NIM_DELETE);
	F.Send(F.Calls()[1].Data, NIN_SELECT);
	TRAY_CHECK(Clicks == 0 && Tray->Visible);
	const auto Restart = RegisterWindowMessageW(L"TaskbarCreated");
	SendMessageW(F.Calls().front().Data.hWnd, Restart, 0, 0);
	const auto Live = F.Registered(4);
	F.Send(Live, NIN_SELECT);
	TRAY_CHECK(Clicks == 1);
	F.Fail = NIM_MODIFY;
	Tray->Icon = DclShapeImageTests::Pixels();
	const auto Rejected = F.Calls().back().Data;
	TRAY_CHECK(Tray->Icon.GetCount() && TrayIconAlive(Rejected.hIcon));
	Tray->Hint = L"Ready";
	const auto Recovery = F.Calls().back();
	TRAY_CHECK(Recovery.Operation == NIM_MODIFY && Recovery.Data.uFlags == (NIF_ICON | NIF_TIP | NIF_SHOWTIP) &&
		Recovery.Data.hIcon == Rejected.hIcon && std::wstring_view(Recovery.Data.szTip) == L"Ready");
	Tray->BalloonHint = L"Notice";
	F.Fail = NIM_MODIFY;
	Tray->ShowBalloonHint();
	Detail::TTrayIconTestAccess::Drain();
	F.Fail = NIM_ADD;
	SendMessageW(Live.hWnd, Restart, 0, 0);
	const auto Before = F.Calls().size();
	Tray->ShowBalloonHint();
	F.Send(Live, NIN_SELECT);
	TRAY_CHECK(F.Calls().size() == Before && Clicks == 1 && Tray->Visible);
	SendMessageW(Live.hWnd, Restart, 0, 0);
	const auto Restored = F.Registered(Before);
	TRAY_CHECK(Restored.uID == Live.uID && std::wstring_view(Restored.szTip) == L"Ready");
	F.Fail = NIM_DELETE;
	Tray.reset();
	Detail::TTrayIconTestAccess::Drain();
	TRAY_CHECK(!F.Fail && !App.GetLastException());
}

class TTrayTestForm final : public TForm
{
public:
	explicit TTrayTestForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Calls = 0;

	void ActivateIcon(TComponent& Sender)
	{
		TRAY_CHECK(Sender.GetOwner() == this && dynamic_cast<TTrayIcon*>(&Sender));
		++Calls;
	}
};

void TrayIconDocument()
{
	TTrayShellCapture F;
	TUiContext Ui;
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	TFormDocument D;
	auto& Data = D.GetData();
	TFormNode Root, Tray;
	Root.Id = "00000000000000000000000000000001";
	Root.Class = "TForm";
	Root.HasParent = true;
	Root.Name = "TrayForm";
	Root.Properties.emplace_back("Visible", false);
	Tray.Id = "00000000000000000000000000000002";
	Tray.Class = "TTrayIcon";
	Tray.Name = "Tray";
	Data.Root = Root.Id;
	Root.Components.push_back(Tray.Id);
	Data.ZOrder.emplace_back(Root.Id);
	Data.Nodes = { Root, Tray };
	const auto Defaults = ReadForm(WriteForm(D, Catalog), Catalog);
	TRAY_CHECK(Defaults.GetData().Nodes.back().Events.empty());
	const TImageCollection Asset(std::array{ ImageFixture::VariantCollection().GetAsset(0) });
	for (const auto& [Name, Limit] : std::array{ std::pair{ "Hint", 127 }, std::pair{ "BalloonTitle", 63 }, std::pair{ "BalloonHint", 255 } })
	{
		auto Bad = D;
		Bad.GetData().Nodes.back().Properties.emplace_back(Name, std::string(1, char{}));
		TRAY_CHECK(Throws<TFormError>(
			[&]
			{
				(void)NormalizeForm(Bad, Catalog);
			}));
		Data.Nodes.back().Properties.emplace_back(Name, std::string(Limit + 1, 'x'));
	}
	for (auto Value : { -1, 4 })
	{
		auto Bad = D;
		Bad.GetData().Nodes.back().Properties.emplace_back("BalloonFlags", std::int64_t{ Value });
		TRAY_CHECK(Throws<TFormError>(
			[&]
			{
				(void)NormalizeForm(Bad, Catalog);
			}));
	}
	auto Bad = D;
	Bad.GetData().Nodes.back().Properties.emplace_back("Icon", ImageFixture::Collection());
	TRAY_CHECK(Throws<TFormError>(
		[&]
		{
			(void)NormalizeForm(Bad, Catalog);
		}));
	Bad = D;
	Bad.GetData().Nodes.back().Properties.emplace_back("ContextMenu", TDocumentReference(Root.Id));
	TRAY_CHECK(Throws<TFormError>(
		[&]
		{
			(void)NormalizeForm(Bad, Catalog);
		}));
	Data.Nodes.back().Properties.emplace_back("Visible", true);
	Data.Nodes.back().Properties.emplace_back("Icon", Asset);
	TFormLoadOptions Options;
	Options.Components = Components;
	const auto Bytes = WriteForm(D, Catalog);
	for (auto Mode : { TConstructionMode::Design(), TConstructionMode::Runtime() })
	{
		Options.Mode = Mode;
		auto Loaded = LoadForm(Ui, Bytes, Options);
		auto Icon = Loaded.GetReference<TTrayIcon>(Tray.Id);
		TRAY_CHECK(
			Icon.Get()->Visible && Icon.Get()->Icon == Asset && F.Calls().size() == (Mode.GetCreationMode() == TCreationMode::Runtime ? 2u : 0u));
		Loaded.GetRoot().Realize();
		TRAY_CHECK(WriteForm(Loaded.GetSource(), Catalog) == Bytes);
		TRAY_CHECK(Icon.Get()->Hint == std::wstring(128, L'x') && Icon.Get()->BalloonTitle == std::wstring(64, L'x') &&
			Icon.Get()->BalloonHint == std::wstring(256, L'x') && Icon.Get()->BalloonFlags == TBalloonFlags::None && !Icon.Get()->ContextMenu);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			TRAY_CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
			TRAY_CHECK(F.Calls().size() == 2);
			F.Registered(0);
		}
		else
			TRAY_CHECK(F.Calls().empty());
	}
	TRAY_CHECK(F.Calls().size() == 3 && F.Calls().back().Operation == NIM_DELETE);
	TLoadCoordinator Abort(Ui);
	auto Candidate = MakeComponent<TTrayIcon>(Abort.GetConstructionContext());
	Candidate->Visible = true;
	Abort.Abort();
	TRAY_CHECK(F.Calls().size() == 3);
	for (const auto* Event : { "OnClick", "OnDblClick", "OnBalloonClick" })
		Data.Nodes.back().Events.emplace_back(Event, "ActivateIcon");
	const TTypedFormRuntimeAdapter<TTrayTestForm> Adapter(+[](TTrayTestForm&, THandlerTable<TTrayTestForm>& H)
		{
			H.Register<&TTrayTestForm::ActivateIcon>("ActivateIcon");
		});
	Options.Mode = TConstructionMode::Runtime();
	Options.RuntimeAdapter = &Adapter;
	auto Missing = D;
	Missing.GetData().Nodes.back().Events.front().Symbol = "AbsentHandler";
	TRAY_CHECK(Throws<TFormLoadError>(
				   [&]
				   {
					   (void)LoadForm(Ui, Missing, Options);
				   }) &&
		F.Calls().size() == 3);
	auto Named = LoadForm(Ui, D, Options);
	auto& LoadedForm = static_cast<TTrayTestForm&>(Named.GetRoot());
	LoadedForm.Realize();
	const auto Live = F.Registered(3);
	for (const auto Event : { UINT(NIN_SELECT), UINT(WM_LBUTTONDBLCLK), UINT(NIN_BALLOONUSERCLICK) })
		F.Send(Live, Event);
	TRAY_CHECK(LoadedForm.Calls == 3);
}

class TConstructingTrayOwner final : public TComponent
{
public:
	explicit TConstructingTrayOwner(TConstructionKey Key)
		: TComponent(Key)
	{
		Create<TTrayIcon>().Visible = true;
		TRAY_CHECK(!IsApplicationReady() && TTrayShellCapture::Active->Calls().empty());
	}
};

void TrayIconReadiness()
{
	TTrayShellCapture Capture;
	TUiContext Ui;
	TApplication App(Ui);
	{
		auto Owner = MakeComponent<TConstructingTrayOwner>(TConstructionContext(Ui));
		Capture.Registered(0);
	}
	TRAY_CHECK(Capture.Calls().size() == 3 && Capture.Calls().back().Operation == NIM_DELETE);
	TLoadCoordinator Load(Ui);
	// A frame document is never realized as a form; its icons register when the load commits.
	auto Root = MakeComponent<TFrame>(Load.GetConstructionContext());
	auto& First = Root->Create<TTrayIcon>();
	auto& Second = Root->Create<TTrayIcon>();
	unsigned Clicks = 0;
	First.GetOnClick().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Clicks;
		});
	First.Visible = true;
	Second.Visible = true;
	TRAY_CHECK(Capture.Calls().size() == 3);
	Capture.Fail = NIM_ADD;
	Capture.MatchesBeforeFailure = 1;
	Load.Commit();
	const auto Live = Capture.Registered(3);
	TRAY_CHECK(Capture.Calls().size() == 6 && Capture.Calls().back().Operation == NIM_ADD);
	const auto MissingId = Capture.Calls().back().Data.uID;
	TRAY_CHECK(First.Visible && Second.Visible);
	Capture.Send(Live, NIN_SELECT);
	TRAY_CHECK(Clicks == 1);
	Second.Hint = L"Retry";
	const auto Recovered = Capture.Registered(6);
	TRAY_CHECK(Recovered.uID == MissingId && std::wstring_view(Recovered.szTip) == L"Retry" && !App.GetLastException());
}

#undef TRAY_CHECK
