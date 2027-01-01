bool MatchesCallbackError(const std::exception_ptr& Error, std::string_view Message)
{
	if (!Error)
		return false;
	try
	{
		std::rethrow_exception(Error);
	}
	catch (const std::runtime_error& E)
	{
		return E.what() == Message;
	}
}

void ApplicationContinue()
{
	TUiContext Ui;
	TApplication App(Ui);
	App.StopOnException = false;
	CHECK(!TApplication(Ui).StopOnException);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Events = Root->Create<TApplicationEvents>();
	auto& Button = Root->Create<TButton>();
	Button.Parent = Root.get();
	auto& List = Root->Create<TActionList>();
	auto& Action = List.Add();
	Root->SetActionList(TComponentRef<TActionList>(List));
	auto& Timer = Root->Create<TTimer>();
	Timer.Interval = USER_TIMER_MINIMUM;
	Timer.Enabled = false;
	int Clicks = 0, Calls = 0, Keys = 0, Ticks = 0, Resizes = 0, Actions = 0, Messages = 0;
	constexpr UINT FailMessage = WM_APP + 0x381;
	Events.GetOnMessage().BindRuntime(Events,
		[&](TComponent&, const MSG& Message, bool&)
		{
			if (Message.message == FailMessage)
			{
				++Messages;
				throw std::runtime_error("handler");
			}
		});
	bool InClick = false, Valid = true, Continued = false;
	Button.GetOnClick().BindRuntime(Button,
		[&](TComponent&)
		{
			++Clicks;
			InClick = true;
			if (Clicks == 1)
				SetCapture(Button.GetHandle());
			struct TLeave
			{
				bool& In;
				~TLeave()
				{
					In = false;
				}
			} Leave{ InClick };
			throw std::runtime_error("handler");
		});
	Button.GetOnKeyDown().BindRuntime(Button,
		[&](TComponent&, TKeyEventArgs&)
		{
			++Keys;
			throw std::runtime_error("handler");
		});
	Action.GetOnExecute().BindRuntime(Action,
		[&](TComponent&)
		{
			++Actions;
			throw std::runtime_error("handler");
		});
	Events.GetOnException().BindRuntime(Events,
		[&](TComponent&, const std::exception_ptr& E)
		{
			Valid &= MatchesCallbackError(E, "handler") && !InClick && !App.GetLastException() && !GetCapture() && Root->HandleAllocated();
			if (++Calls == 1)
				SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
		});
	Timer.GetOnTimer().BindRuntime(Timer,
		[&](TComponent&)
		{
			if (++Ticks == 1)
				throw std::runtime_error("handler");
			Timer.Enabled = false;
			App.Terminate();
		});
	Root->Show(SW_SHOWNORMAL);
	Root->GetOnResize().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Resizes;
			throw std::runtime_error("handler");
		});
	CHECK(PostMessageW(Button.GetHandle(), BM_CLICK, 0, 0));
	CHECK(PostMessageW(Button.GetHandle(), WM_KEYDOWN, VK_F4, 1));
	CHECK(PostMessageW(Root->GetHandle(), FailMessage, 0, 0));
	auto Dispatch = Ui.GetDispatcher();
	CHECK(Dispatch.Queue(
		[&]
		{
			Action.Execute();
		}));
	CHECK(Dispatch.Queue(
		[&]
		{
			throw std::runtime_error("handler");
		}));
	CHECK(Dispatch.Queue(
		[&]
		{
			Continued = true;
			Timer.Enabled = true;
			SetWindowPos(Root->GetHandle(), nullptr, 0, 0, 441, 310, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		}));
	CHECK(App.Run(*Root) == 0 && !App.GetLastException());
	CHECK(Valid && Continued);
	CHECK(Calls == 7 && Messages == 1);
	CHECK(Clicks == 2 && Keys == 1);
	CHECK(Actions == 1 && Resizes == 1 && Ticks == 2);
}

void ApplicationExceptionModal()
{
	TUiContext Ui;
	TApplication App(Ui);
	App.StopOnException = false;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto Dialog = RetirementDialog(Ui, *Root);
	auto& Events = Root->Create<TApplicationEvents>();
	auto& Button = Dialog->Create<TButton>();
	Button.Parent = Dialog.get();
	int Reports = 0;
	Button.GetOnClick().BindRuntime(Button,
		[](TComponent&)
		{
			throw std::runtime_error("modal");
		});
	Events.GetOnModalBegin().BindRuntime(Events,
		[&](TComponent&)
		{
			CHECK(PostMessageW(Button.GetHandle(), BM_CLICK, 0, 0));
			CHECK(PostMessageW(Dialog->GetHandle(), WM_CLOSE, 0, 0));
		});
	Events.GetOnException().BindRuntime(Events,
		[&](TComponent&, const std::exception_ptr&)
		{
			if (++Reports == 1)
			{
				CHECK(Dialog->HandleAllocated() && !IsWindowEnabled(Root->GetHandle()));
				Dialog->FinishModal(TModalResult::Accepted);
			}
			else
				CHECK(!Dialog->HandleAllocated() && IsWindowEnabled(Root->GetHandle()));
		});
	Events.GetOnModalEnd().BindRuntime(Events,
		[](TComponent&)
		{
			throw std::runtime_error("modal exit");
		});
	CHECK(Dialog->ShowModal(*Root, SW_HIDE) == TModalResult::Accepted);
	CHECK(Reports == 2 && !App.GetLastException());
}

void ApplicationExceptionPainting()
{
	TUiContext Ui;
	TApplication App(Ui);
	App.StopOnException = false;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Events = Root->Create<TApplicationEvents>();
	auto& Grid = Root->Create<TStringGrid>();
	Grid.Parent = Root.get();
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 180, 90 });
	auto& Paint = Root->Create<TPaintBox>();
	Paint.Parent = Root.get();
	Paint.SetGeometry(TChildGeometry{ { 0, 95 }, 180, 60 });
	auto& Outline = Root->Create<TOutline>();
	Outline.Parent = Root.get();
	Outline.Lines = TStringList(std::array<std::wstring_view, 1>{ L"Node" });
	Outline.SetGeometry(TChildGeometry{ { 200, 0 }, 140, 90 });
	auto& List = Root->Create<TListView>();
	List.Parent = Root.get();
	List.OwnerData = true;
	List.SetItemCount(4);
	List.SetGeometry(TChildGeometry{ { 350, 0 }, 180, 90 });
	Root->Show(SW_SHOWNORMAL);
	int Draws = 0, Paints = 0, Reports = 0, Items = 0, Reads = 0;
	Outline.GetOnDrawItem().BindRuntime(Outline,
		[&](TComponent&, const TOutlineDrawArgs&)
		{
			++Items;
			throw std::runtime_error("outline");
		});
	List.GetOnData().BindRuntime(List,
		[&](TComponent&, TListDataArgs&)
		{
			++Reads;
			throw std::runtime_error("list");
		});
	Events.GetOnException().BindRuntime(Events,
		[&](TComponent&, const std::exception_ptr&)
		{
			++Reports;
		});
	Grid.GetOnDrawCell().BindRuntime(Grid,
		[&](TComponent&, TGridDrawArgs&)
		{
			++Draws;
			throw std::runtime_error("custom");
		});
	Paint.GetOnPaint().BindRuntime(Paint,
		[&](TComponent&, TPaintEventArgs&)
		{
			++Paints;
			throw std::runtime_error("graphic");
		});
	const auto Redraw = [&]
	{
		RedrawWindow(Root->GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
	};
	bool Mark = false;
	CHECK(Ui.GetDispatcher().Queue(
		[&]
		{
			for (int I = 0; I < 3; ++I)
				Redraw();
			const auto W = Grid.GetHandle();
			const auto Dc = GetDC(W);
			Mark = GetPixel(Dc, 0, 0) == RGB(210, 0, 0);
			ReleaseDC(W, Dc);
			Grid.RecreateHandle();
			Redraw();
			CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
		}));
	CHECK(App.Run(*Root) == 0 && !App.GetLastException());
	CHECK(Items == 1 && Reads == 1);
	CHECK(Draws == 2 && Paints == 1 && Reports == 5 && Mark);
}

struct TExceptionDialog
{
	static inline int Answer;
	static inline int Calls;
	static inline bool Valid;
	static inline HWND Button;

	static int Show(const TASKDIALOGCONFIG& Config)
	{
		++Calls;
		Valid &= Config.hwndParent == GetParent(Button) && std::wstring_view(Config.pszWindowTitle) == L"Errors" &&
			(Answer == IDCONTINUE ? std::wstring_view(Config.pszContent).starts_with(L"EnumServicesStatusEx; system error 14. ")
								  : std::wstring_view(Config.pszContent) == L"failure") &&
			Config.nDefaultButton == IDCONTINUE && Config.cButtons == 2 && (Config.dwFlags & TDF_ALLOW_DIALOG_CANCELLATION) &&
			std::wstring_view(Config.pButtons[0].pszButtonText) == L"Continue" &&
			std::wstring_view(Config.pButtons[1].pszButtonText) == L"Close program";
		SendMessageW(Button, BM_CLICK, 0, 0);
		return Answer;
	}
};

void ApplicationExceptionDialog()
{
	for (int Answer : { IDCONTINUE, IDCANCEL, IDCLOSE, 0 })
	{
		TUiContext Ui;
		TApplication App(Ui);
		App.Title = L"Errors";
		App.StopOnException = false;
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& Button = Root->Create<TButton>();
		Button.Parent = Root.get();
		auto& Settings = Root->Create<TApplicationProperties>();
		Settings.StopOnException = Answer == 0;
		unsigned Clicks = 0;
		Button.GetOnClick().BindRuntime(Button,
			[&](TComponent&)
			{
				++Clicks;
				if (Answer == IDCONTINUE)
					throw std::system_error(ERROR_OUTOFMEMORY, std::system_category(), "EnumServicesStatusEx");
				throw std::runtime_error("failure");
			});
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		TExceptionDialog::Button = Button.GetHandle();
		TExceptionDialog::Answer = Answer;
		TExceptionDialog::Calls = 0;
		TExceptionDialog::Valid = true;
		Detail::TFormTestAccess::SubstituteErrorDialog(TExceptionDialog::Show);
		CHECK(PostMessageW(Button.GetHandle(), BM_CLICK, 0, 0));
		CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
		const bool Failed = Answer == IDCLOSE || !Answer;
		CHECK(App.Run(*Root) == (Failed ? 1 : 0));
		CHECK(TExceptionDialog::Valid && TExceptionDialog::Calls == (Answer ? 1 : 0) && Clicks == (Answer ? 2u : 1u));
		CHECK(Failed ? MatchesCallbackError(App.GetLastException(), "failure") : !App.GetLastException());
		Detail::TFormTestAccess::SubstituteErrorDialog(nullptr);
	}
}

void ApplicationExceptionStartup()
{
	for (bool FailHandler : { false, true })
	{
		TUiContext Ui;
		TApplication App(Ui);
		App.StopOnException = false;
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->Visible = true;
		auto& Events = Root->Create<TApplicationEvents>();
		Root->GetOnShow().BindRuntime(*Root,
			[&](TComponent&)
			{
				throw std::runtime_error("show");
			});
		int Reports = 0;
		Events.GetOnException().BindRuntime(Events,
			[&](TComponent&, const std::exception_ptr& Error)
			{
				++Reports;
				CHECK(MatchesCallbackError(Error, "show") && Root->HandleAllocated());
				if (FailHandler)
					throw std::runtime_error("observer");
				App.Terminate();
			});
		CHECK(Ui.GetDispatcher().Queue(
			[&]
			{
				App.Terminate();
			}));
		CHECK(App.Run(*Root) == (FailHandler ? 1 : 0) && Reports == 1);
		CHECK(FailHandler ? MatchesCallbackError(App.GetLastException(), "show") : !App.GetLastException());
	}
	TUiContext Ui;
	TApplication App(Ui);
	App.StopOnException = false;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Button = Root->Create<TButton>();
	Button.Parent = Root.get();
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	Button.GetOnClick().BindRuntime(Button,
		[](TComponent&)
		{
			throw std::runtime_error("startup");
		});
	CHECK(PostMessageW(Button.GetHandle(), BM_CLICK, 0, 0));
	App.ProcessMessages();
	CHECK(App.GetLastException());
}

void ApplicationCloseErrors()
{
	TUiContext Ui;
	TApplication App(Ui);
	App.StopOnException = false;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Events = Root->Create<TApplicationEvents>();
	Root->Show(SW_SHOWNORMAL);
	int Queries = 0, Closes = 0, Hides = 0, Reports = 0;
	Root->GetOnCloseQuery().BindRuntime(*Root,
		[&](TComponent&, bool&)
		{
			if (++Queries == 1)
				throw std::runtime_error("query");
		});
	Root->GetOnClose().BindRuntime(*Root,
		[&](TComponent&)
		{
			if (++Closes == 1)
				throw std::runtime_error("close");
		});
	Root->GetOnHide().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Hides;
			throw std::runtime_error("hide");
		});
	Events.GetOnException().BindRuntime(Events,
		[&](TComponent&, const std::exception_ptr& Error)
		{
			const std::array Expected{ "query", "close", "hide" };
			CHECK(Reports < 3 && MatchesCallbackError(Error, Expected[Reports]));
			if (++Reports < 3)
				CHECK(Root->HandleAllocated() && IsWindowVisible(Root->GetHandle()));
		});
	for (int I = 0; I < 3; ++I)
		CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
	CHECK(App.Run(*Root) == 0 && !App.GetLastException());
	CHECK(Queries == 3 && Closes == 2 && Hides == 1 && Reports == 3 && !Root->HandleAllocated());
}

class TFinalReleaseForm final : public TForm
{
public:
	explicit TFinalReleaseForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	HWND Receiver = nullptr;

	void NativeHandleReleasing() override
	{
		if (const auto Button = std::exchange(Receiver, nullptr))
			SendMessageW(Button, BM_CLICK, 0, 0);
		TForm::NativeHandleReleasing();
	}
};

void ApplicationReleaseErrors()
{
	for (int Answer : { 0, IDCONTINUE, IDCLOSE, -1 })
	{
		TUiContext Ui;
		TApplication App(Ui);
		App.StopOnException = Answer == -1;
		auto Root = MakeComponent<TFinalReleaseForm>(TConstructionContext(Ui));
		auto& Events = Root->Create<TApplicationEvents>();
		auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& Button = Other->Create<TButton>();
		Button.Parent = Other.get();
		RealizeHost(*Other, TDesktopPolicy::Hidden);
		Root->Receiver = Button.GetHandle();
		Button.GetOnClick().BindRuntime(Button,
			[](TComponent&)
			{
				throw std::runtime_error("release");
			});
		int Reports = 0;
		static int Response, Dialogs;
		Response = Answer;
		Dialogs = 0;
		Detail::TFormTestAccess::SubstituteErrorDialog(
			[](const TASKDIALOGCONFIG& Config)
			{
				++Dialogs;
				CHECK(!Config.hwndParent && std::wstring_view(Config.pszContent) == L"release");
				return Response;
			});
		if (!Answer)
			Events.GetOnException().BindRuntime(Events,
				[&](TComponent&, const std::exception_ptr& Error)
				{
					++Reports;
					CHECK(!Root->HandleAllocated() && MatchesCallbackError(Error, "release"));
				});
		CHECK(Ui.GetDispatcher().Queue(
			[&]
			{
				App.Terminate();
			}));
		const bool Failed = Answer == IDCLOSE || Answer == -1;
		CHECK(App.Run(*Root) == (Failed ? 1 : 0));
		CHECK(Reports == (Answer == 0) && Dialogs == (Answer > 0));
		CHECK(Failed ? MatchesCallbackError(App.GetLastException(), "release") : !App.GetLastException());
		Detail::TFormTestAccess::SubstituteErrorDialog(nullptr);
	}
}

void ApplicationModalCloseErrors()
{
	TUiContext Ui;
	TApplication App(Ui);
	App.StopOnException = false;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto& Events = Root->Create<TApplicationEvents>();
	auto Dialog = RetirementDialog(Ui, *Root);
	int Reports = 0, Closes = 0;
	Events.GetOnException().BindRuntime(Events,
		[&](TComponent&, const std::exception_ptr& Error)
		{
			++Reports;
			CHECK(Dialog->HandleAllocated() && !Detail::TFormTestAccess::ModalResult(*Dialog));
			CHECK(MatchesCallbackError(Error, Reports == 1 ? "close" : "quit"));
		});
	Events.GetOnModalBegin().BindRuntime(Events,
		[&](TComponent&)
		{
			CHECK(PostMessageW(Dialog->GetHandle(), WM_CLOSE, 0, 0));
			CHECK(PostMessageW(Dialog->GetHandle(), WM_CLOSE, 0, 0));
		});
	Dialog->GetOnClose().BindRuntime(*Dialog,
		[&](TComponent&)
		{
			if (++Closes == 1)
				throw std::runtime_error("close");
		});
	CHECK(Dialog->ShowModal(*Root, SW_HIDE) == TModalResult::Cancelled);
	CHECK(Reports == 1 && Closes == 2);
	auto& Button = Dialog->Create<TButton>();
	Button.Parent = Dialog.get();
	Button.GetOnClick().BindRuntime(Button,
		[](TComponent&)
		{
			throw std::runtime_error("quit");
		});
	static thread_local HWND Receiver;
	Events.GetOnModalBegin().BindRuntime(Events,
		[&](TComponent&)
		{
			Receiver = Button.GetHandle();
			PostQuitMessage(37);
		});
	const auto Hook = SetWindowsHookExW(
		WH_GETMESSAGE,
		[](int Code, WPARAM Removed, LPARAM Data) -> LRESULT
		{
			if (Code >= 0 && Removed == PM_REMOVE && reinterpret_cast<MSG*>(Data)->message == WM_QUIT && Receiver)
				SendMessageW(std::exchange(Receiver, nullptr), BM_CLICK, 0, 0);
			return CallNextHookEx(nullptr, Code, Removed, Data);
		},
		nullptr, GetCurrentThreadId());
	CHECK(Hook);
	CHECK(Dialog->ShowModal(*Root, SW_HIDE) == TModalResult::Aborted);
	CHECK(UnhookWindowsHookEx(Hook));
	MSG Quit{};
	// A posted exception wake can precede the synthesized quit message.
	while (PeekMessageW(&Quit, nullptr, 0, 0, PM_REMOVE) && Quit.message != WM_QUIT)
		DispatchMessageW(&Quit);
	CHECK(Quit.message == WM_QUIT && Quit.wParam == 37);
	CHECK(Reports == 2 && !Receiver && !App.GetLastException());
}

int ApplicationExceptions()
{
	ApplicationCloseErrors();
	ApplicationReleaseErrors();
	ApplicationModalCloseErrors();
	ApplicationContinue();
	ApplicationExceptionModal();
	ApplicationExceptionPainting();
	ApplicationExceptionDialog();
	ApplicationExceptionStartup();
	return 0;
}
