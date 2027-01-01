#define GATE_CHECK(Expression)                                                                                                                       \
	do                                                                                                                                               \
	{                                                                                                                                                \
		CHECK(Expression);                                                                                                                           \
		if (Failures)                                                                                                                                \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)
constexpr UINT OwnedGateMessage = WM_APP + 0xDF0;

struct TOwnedActor
{
	std::function<void()> Call;
	unsigned Calls = 0;
	TComponentRef<TForm> Form;
	std::exception_ptr Error;

	static LRESULT CALLBACK Message(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Actor = *reinterpret_cast<TOwnedActor*>(Data);
		if (M == OwnedGateMessage)
		{
			++Actor.Calls;
			try
			{
				Actor.Call();
			}
			catch (const TScenarioFailure&)
			{
				Actor.Error = std::current_exception();
				if (Actor.Form)
					Actor.Form.Get()->Close();
			}
			catch (const std::exception& E)
			{
				Actor.Error = std::current_exception();
				++Failures;
				std::fprintf(stderr, "OWNED_GATE_ACTOR_FAILURE %s\n", E.what());
				if (Actor.Form)
					Actor.Form.Get()->Close();
			}
			return 0;
		}
		if (M == WM_NCDESTROY)
		{
			const bool Removed = RemoveWindowSubclass(Window, Message, Id) != FALSE;
			CHECK(Removed);
		}
		return DefSubclassProc(Window, M, W, L);
	}

	~TOwnedActor() noexcept
	{
		if (auto* Live = Form.Get(); Live && Live->HandleAllocated())
		{
			DWORD_PTR Data = 0;
			if (GetWindowSubclass(Live->GetHandle(), Message, 701, &Data) && Data == reinterpret_cast<DWORD_PTR>(this))
			{
				const bool Removed = RemoveWindowSubclass(Live->GetHandle(), Message, 701) != FALSE;
				CHECK(Removed);
			}
		}
	}

	void Attach(TForm& Target)
	{
		Form = TComponentRef<TForm>(Target);
		GATE_CHECK(SetWindowSubclass(Target.GetHandle(), Message, 701, reinterpret_cast<DWORD_PTR>(this)));
	}

	void Post(TForm& Target)
	{
		GATE_CHECK(PostMessageW(Target.GetHandle(), OwnedGateMessage, 0, 0));
	}
};

struct TOwnedFixtureTag
{
};

class TOwnedLease
{
public:
	explicit TOwnedLease(std::string_view Expected = {})
		: Lease_(Expected)
	{
	}

	TUiContext& Ui()
	{
		return Lease_.Ui();
	}

	TApplication& App()
	{
		return Lease_.App();
	}

	TComponentPtr<TForm>& Host()
	{
		return Lease_.Host();
	}

	~TOwnedLease() noexcept
	{
		try
		{
			if (auto* Root = Lease_.Host().get())
			{
				Root->ReleaseHandle();
				const auto Counts = Detail::TFormTestAccess::Counts(*Root);
				CHECK(Counts.Endpoints == 0 && Counts.ModalFrames == 0 && Counts.EnableLeases == 0);
			}
		}
		catch (const std::exception& Error)
		{
			++Failures;
			std::fprintf(stderr, "OWNED_GATE_L1_CLEANUP_FAILURE %s", Error.what());
			std::fputc(10, stderr);
		}
	}

private:
	TNativeFixtureLease<TOwnedFixtureTag> Lease_;
};

struct TOwnedDialog
{
	TComponentPtr<TForm> Form;
	TButton *Ok, *Cancel;
	unsigned Accepts = 0, Cancels = 0;

	explicit TOwnedDialog(TUiContext& Ui, TForm& Owner)
	{
		Form = MakeComponent<TForm>(TConstructionContext(Ui));
		Form->Visible = false;
		Form->SetWindowOwner(TComponentRef<TForm>(Owner));
		Form->SetBorderStyle(TFormBorderStyle::Dialog);
		Form->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 320, 220 } });
		Ok = &Form->Create<TButton>();
		Ok->Parent = Form.get();
		Ok->SetControlId(IDOK);
		Ok->Caption = L"OK";
		Ok->SetGeometry(Dcl::TChildGeometry{ { 12, 120 }, 90, 28 });
		Cancel = &Form->Create<TButton>();
		Cancel->Parent = Form.get();
		Cancel->SetControlId(IDCANCEL);
		Cancel->Caption = L"Cancel";
		Cancel->SetGeometry(Dcl::TChildGeometry{ { 112, 120 }, 90, 28 });
		Form->SetDefaultButton(TComponentRef<TButton>(*Ok));
		Form->SetCancelButton(TComponentRef<TButton>(*Cancel));
		Ok->GetOnClick().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Accepts;
				Form->FinishModal(TModalResult::Accepted);
			});
		Cancel->GetOnClick().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Cancels;
				Form->FinishModal(TModalResult::Cancelled);
			});
	}

	void Realize()
	{
		Form->Realize();
	}
};

void OwnedGateStyles()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Realize();
	GATE_CHECK(Root.GetBorderStyle() == TFormBorderStyle::Window && Root.GetPlacement() == TFormPlacement::Manual &&
		!Root.GetWindowOwnerReference().GetIdentity() && !Root.GetUseOwnerCommands());
	GATE_CHECK(
		(GetWindowLongPtrW(Root.GetHandle(), GWL_STYLE) & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW && !GetWindow(Root.GetHandle(), GW_OWNER));
	{
		auto Cascade = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
		Cascade->Visible = false;
		Cascade->SetGeometry(Dcl::TFormGeometry{ { -20000, -20000 }, { 320, 220 } });
		Cascade->SetPlacement(TFormPlacement::DefaultPosition);
		Cascade->Realize();
		RECT Window{}, Client{};
		MONITORINFO Monitor{ sizeof(Monitor) };
		GATE_CHECK(GetWindowRect(Cascade->GetHandle(), &Window) && GetClientRect(Cascade->GetHandle(), &Client));
		GATE_CHECK(GetMonitorInfoW(MonitorFromWindow(Cascade->GetHandle(), MONITOR_DEFAULTTONULL), &Monitor));
		const auto Geometry = std::get<Dcl::TFormGeometry>(Cascade->GetGeometry());
		const auto Size = LogicalToPixels(Geometry.ClientSize, *Cascade->GetWindowDpi());
		GATE_CHECK((Geometry.DesktopPosition == TPixelPoint{ Window.left, Window.top }));
		if (!Window.left && !Window.top)
		{
			// The first window in a cascade may legitimately start at the origin.
			auto Next = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
			Next->Visible = false;
			Next->SetPlacement(TFormPlacement::DefaultPosition);
			Next->Realize();
			GATE_CHECK(std::get<Dcl::TFormGeometry>(Next->GetGeometry()).DesktopPosition != Geometry.DesktopPosition);
		}
		GATE_CHECK(Window.left >= Monitor.rcWork.left && Window.top >= Monitor.rcWork.top && Window.right <= Monitor.rcWork.right &&
			Window.bottom <= Monitor.rcWork.bottom);
		GATE_CHECK((Geometry.ClientSize == TLogicalSize{ 320, 220 }) && Client.right == Size.Width && Client.bottom == Size.Height);
	}
	TOwnedDialog Dialog(Lease.Ui(), Root);
	Dialog.Form->SetPlacement(TFormPlacement::CenterOwner);
	Dialog.Form->SetMinWidth(260);
	Dialog.Form->SetMinHeight(180);
	RECT Owner{};
	GATE_CHECK(GetWindowRect(Root.GetHandle(), &Owner));
	MONITORINFO Info{ sizeof(Info) };
	GATE_CHECK(GetMonitorInfoW(MonitorFromWindow(Root.GetHandle(), MONITOR_DEFAULTTONEAREST), &Info));
	Dialog.Realize();
	RECT Actual{};
	GATE_CHECK(GetWindowRect(Dialog.Form->GetHandle(), &Actual));
	const auto Style = GetWindowLongPtrW(Dialog.Form->GetHandle(), GWL_STYLE);
	const auto Dpi = *Dialog.Form->GetWindowDpi();
	const auto ClientPixels = LogicalToPixels(TLogicalSize{ 320, 220 }, Dpi);
	RECT Frame{ 0, 0, ClientPixels.Width, ClientPixels.Height };
	GATE_CHECK(AdjustWindowRectExForDpi(
		&Frame, static_cast<DWORD>(Style), FALSE, static_cast<DWORD>(GetWindowLongPtrW(Dialog.Form->GetHandle(), GWL_EXSTYLE)), Dpi.Value));
	const auto Width = Frame.right - Frame.left, Height = Frame.bottom - Frame.top;
	const auto Left = std::clamp((static_cast<std::int64_t>(Owner.left) + Owner.right - Width) / 2, static_cast<std::int64_t>(Info.rcWork.left),
		static_cast<std::int64_t>(Info.rcWork.right) - Width);
	const auto Top = std::clamp((static_cast<std::int64_t>(Owner.top) + Owner.bottom - Height) / 2, static_cast<std::int64_t>(Info.rcWork.top),
		static_cast<std::int64_t>(Info.rcWork.bottom) - Height);
	GATE_CHECK(Actual.left == Left && Actual.top == Top && Actual.right - Actual.left == Width && Actual.bottom - Actual.top == Height);
	RECT Client{};
	GATE_CHECK(GetClientRect(Dialog.Form->GetHandle(), &Client));
	GATE_CHECK(Client.right == ClientPixels.Width && Client.bottom == ClientPixels.Height);
	GATE_CHECK(GetWindow(Dialog.Form->GetHandle(), GW_OWNER) == Root.GetHandle() && !(Style & WS_CHILD) &&
		!(Style & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) && (Style & WS_THICKFRAME));
	GATE_CHECK((GetWindowLongPtrW(Dialog.Ok->GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_DEFPUSHBUTTON);
	const auto DialogWindow = Dialog.Form->GetHandle();
	Dialog.Form->SetPlacement(TFormPlacement::Manual);
	GATE_CHECK(Dialog.Form->GetHandle() == DialogWindow && Dialog.Form->GetPlacement() == TFormPlacement::Manual);
	auto Tool = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
	Tool->Visible = false;
	Tool->SetWindowOwner(TComponentRef<TForm>(Root));
	Tool->SetBorderStyle(TFormBorderStyle::ToolWindow);
	Tool->SetGeometry(Dcl::TFormGeometry{ { 120, 120 }, { 240, 180 } });
	Tool->Realize();
	GATE_CHECK(GetWindow(Tool->GetHandle(), GW_OWNER) == Root.GetHandle() && !(GetWindowLongPtrW(Tool->GetHandle(), GWL_STYLE) & WS_CHILD));
	GATE_CHECK((GetWindowLongPtrW(Tool->GetHandle(), GWL_EXSTYLE) & WS_EX_TOOLWINDOW) &&
		!(GetWindowLongPtrW(Tool->GetHandle(), GWL_EXSTYLE) & WS_EX_APPWINDOW));
	const auto OwnedWindow = Dialog.Form->GetHandle(), ToolWindow = Tool->GetHandle();
	Root.ReleaseHandle();
	GATE_CHECK(!Dialog.Form->HandleAllocated() && !Tool->HandleAllocated() && !IsWindow(OwnedWindow) && !IsWindow(ToolWindow));
	const auto Counts = Detail::TFormTestAccess::Counts(Root);
	GATE_CHECK(Counts.Endpoints == 0 && Counts.ModalFrames == 0 && Counts.EnableLeases == 0 && !Lease.App().GetLastException());
	std::printf("OWNED_GATE_STYLES legacy_defaults=1 owner_readback=1 exact_center=%lld,%lld dialog_tool_styles=1 native_retirement=1\n",
		static_cast<long long>(Left), static_cast<long long>(Top));
}

void OwnedGateLeases()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Realize();
	auto Tool = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
	Tool->Visible = false;
	Tool->SetWindowOwner(TComponentRef<TForm>(Root));
	Tool->SetBorderStyle(TFormBorderStyle::ToolWindow);
	Tool->Realize();
	TOwnedDialog Outer(Lease.Ui(), Root);
	Outer.Realize();
	TOwnedActor OuterActor, InnerActor;
	OuterActor.Call = [&]
	{
		GATE_CHECK(!IsWindowEnabled(Root.GetHandle()) && Root.GetEnabled() && !IsWindowEnabled(Tool->GetHandle()) && Tool->GetEnabled() &&
			IsWindowEnabled(Outer.Form->GetHandle()));
		TOwnedDialog Inner(Lease.Ui(), *Outer.Form);
		Inner.Realize();
		InnerActor.Attach(*Inner.Form);
		InnerActor.Call = [&]
		{
			const auto Counts = Detail::TFormTestAccess::Counts(Root);
			GATE_CHECK(Counts.ModalFrames == 2 && !IsWindowEnabled(Outer.Form->GetHandle()) && Outer.Form->GetEnabled() &&
				!IsWindowEnabled(Root.GetHandle()));
			GATE_CHECK(Throws<std::logic_error>(
				[&]
				{
					Lease.App().Run(Root);
				}));
			GATE_CHECK(Throws<std::logic_error>(
				[&]
				{
					Outer.Form->ShowModal(Root, SW_HIDE);
				}));
			NativeSendMessage(Inner.Ok->GetHandle(), BM_CLICK, 0, 0);
		};
		InnerActor.Post(*Inner.Form);
		GATE_CHECK(Inner.Form->ShowModal(*Outer.Form, SW_HIDE) == TModalResult::Accepted);
		GATE_CHECK(Inner.Accepts == 1 && Inner.Cancels == 0 && !Inner.Form->HandleAllocated());
		GATE_CHECK(IsWindowEnabled(Outer.Form->GetHandle()) && !IsWindowEnabled(Root.GetHandle()) && !IsWindowEnabled(Tool->GetHandle()));
		NativeSendMessage(Outer.Cancel->GetHandle(), BM_CLICK, 0, 0);
	};
	OuterActor.Attach(*Outer.Form);
	OuterActor.Post(*Outer.Form);
	const auto Active = GetActiveWindow(), Focus = GetFocus();
	GATE_CHECK(Outer.Form->ShowModal(Root, SW_HIDE) == TModalResult::Cancelled);
	GATE_CHECK(GetActiveWindow() == Active && GetFocus() == Focus);
	GATE_CHECK(Outer.Cancels == 1 && IsWindowEnabled(Root.GetHandle()) && IsWindowEnabled(Tool->GetHandle()) && Root.GetEnabled());
	GATE_CHECK(OuterActor.Calls == 1 && InnerActor.Calls == 1);
	Root.Enabled = false;
	TOwnedDialog Disabled(Lease.Ui(), Root);
	Disabled.Realize();
	TOwnedActor DisabledActor;
	DisabledActor.Call = [&]
	{
		GATE_CHECK(!IsWindowEnabled(Root.GetHandle()) && !Root.GetEnabled());
		Disabled.Form->FinishModal(TModalResult::Cancelled);
	};
	DisabledActor.Attach(*Disabled.Form);
	DisabledActor.Post(*Disabled.Form);
	GATE_CHECK(Disabled.Form->ShowModal(Root, SW_HIDE) == TModalResult::Cancelled && !IsWindowEnabled(Root.GetHandle()) && !Root.GetEnabled());
	Root.Enabled = true;
	TOwnedDialog Changed(Lease.Ui(), Root);
	Changed.Realize();
	TOwnedActor ChangedActor;
	ChangedActor.Call = [&]
	{
		Root.Enabled = false;
		Changed.Form->FinishModal(TModalResult::Cancelled);
	};
	ChangedActor.Attach(*Changed.Form);
	ChangedActor.Post(*Changed.Form);
	GATE_CHECK(Changed.Form->ShowModal(Root, SW_HIDE) == TModalResult::Cancelled && !IsWindowEnabled(Root.GetHandle()) && !Root.GetEnabled());
	Root.Enabled = true;
	std::printf("OWNED_GATE_LEASES nested=2 native_only=1 prior_disabled=1 explicit_logical_change=1 real_completions=2 wake_without_outer=1\n");
}

void OwnedGateDialogKeys()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Realize();
	TOwnedDialog Enter(Lease.Ui(), Root);
	Enter.Realize();
	TOwnedActor EnterActor;
	EnterActor.Call = [&]
	{
		SetFocus(Enter.Ok->GetHandle());
		GATE_CHECK(GetFocus() == Enter.Ok->GetHandle());
		GATE_CHECK(PostMessageW(Enter.Ok->GetHandle(), WM_KEYDOWN, VK_RETURN, 1));
	};
	EnterActor.Attach(*Enter.Form);
	EnterActor.Post(*Enter.Form);
	GATE_CHECK(Enter.Form->ShowModal(Root, SW_HIDE) == TModalResult::Accepted && Enter.Accepts == 1 && Enter.Cancels == 0);
	TOwnedDialog Escape(Lease.Ui(), Root);
	Escape.Realize();
	TOwnedActor EscapeActor;
	unsigned Phase = 0;
	EscapeActor.Call = [&]
	{
		if (!Phase++)
		{
			SetFocus(Escape.Ok->GetHandle());
			GATE_CHECK(GetFocus() == Escape.Ok->GetHandle());
			GATE_CHECK(PostMessageW(Escape.Ok->GetHandle(), WM_KEYDOWN, VK_TAB, 1));
			EscapeActor.Post(*Escape.Form);
		}
		else
		{
			GATE_CHECK(GetFocus() == Escape.Cancel->GetHandle());
			GATE_CHECK(PostMessageW(Escape.Cancel->GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1));
		}
	};
	EscapeActor.Attach(*Escape.Form);
	EscapeActor.Post(*Escape.Form);
	GATE_CHECK(Escape.Form->ShowModal(Root, SW_HIDE) == TModalResult::Cancelled && Escape.Cancels == 1 && Escape.Accepts == 0 && Phase == 2);
	for (const UINT Key : { VK_RETURN, VK_ESCAPE })
	{
		TOwnedDialog Plain(Lease.Ui(), Root);
		auto& Field = Plain.Form->Create<TTextEdit>();
		Field.Parent = Plain.Form.get();
		Field.SetGeometry(Dcl::TChildGeometry{ { 12, 12 }, 180, 24 });
		Field.SetText(L"original");
		Plain.Realize();
		TOwnedActor Actor;
		Actor.Call = [&]
		{
			const auto Window = Field.GetHandle();
			SetFocus(Window);
			GATE_CHECK(GetFocus() == Window);
			NativeSendMessage(Window, EM_SETSEL, 0, -1);
			NativeSendMessage(Window, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"modified"));
			GATE_CHECK(Field.IsEditModified());
			unsigned Handled = 0;
			const auto Press = [&]
			{
				GATE_CHECK(PostMessageW(Window, WM_KEYDOWN, Key, 1));
				Lease.App().ProcessMessages();
			};
			if (Key == VK_RETURN)
			{
				Field.GetOnAccept().BindRuntime(*Plain.Form,
					[&](TComponent&)
					{
						++Handled;
					});
				Press();
				GATE_CHECK(Handled == 1 && Field.IsEditModified() && !Plain.Accepts);
				Field.GetOnAccept().Clear();
			}
			else
			{
				Field.GetOnCancel().BindRuntime(*Plain.Form,
					[&](TComponent&)
					{
						++Handled;
					});
				Press();
				GATE_CHECK(Handled == 1 && !Plain.Cancels);
				GATE_CHECK(Field.GetEditText() == L"original");
				Field.GetOnCancel().Clear();
				NativeSendMessage(Window, EM_SETSEL, 0, -1);
				NativeSendMessage(Window, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"another draft"));
				GATE_CHECK(Field.IsEditModified());
			}
			Press();
			GATE_CHECK(Plain.Accepts + Plain.Cancels == 1);
		};
		Actor.Attach(*Plain.Form);
		Actor.Post(*Plain.Form);
		const auto Expected = Key == VK_RETURN ? TModalResult::Accepted : TModalResult::Cancelled;
		GATE_CHECK(Plain.Form->ShowModal(Root, SW_HIDE) == Expected && Plain.Accepts + Plain.Cancels == 1);
	}
	TOwnedDialog Masked(Lease.Ui(), Root);
	auto& Code = Masked.Form->Create<TMaskEdit>();
	Code.Parent = Masked.Form.get();
	Code.SetEditMask(L"00-00;0;_");
	Code.SetText(L"1234");
	Masked.Realize();
	TOwnedActor MaskActor;
	MaskActor.Call = [&]
	{
		const auto Window = GetDlgItem(Code.GetHandle(), 1);
		SetFocus(Window);
		GATE_CHECK(GetFocus() == Window);
		NativeSendMessage(Window, EM_SETSEL, 0, 0);
		NativeSendMessage(Window, WM_CHAR, '5', 1);
		NativeSendMessage(Window, WM_CHAR, '6', 1);
		GATE_CHECK(Code.GetText() == L"5634");
		GATE_CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, 1));
		Lease.App().ProcessMessages();
		GATE_CHECK(Code.GetEditText() == L"12-34" && Code.GetText() == L"1234" && !Masked.Cancels);
		GATE_CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, (1L << 30) | 1));
		Lease.App().ProcessMessages();
		GATE_CHECK(!Masked.Cancels);
		NativeSendMessage(Window, EM_SETSEL, 0, 0);
		NativeSendMessage(Window, WM_CHAR, '6', 1);
		Code.SetText(L"7890");
		NativeSendMessage(Window, EM_SETSEL, 0, 0);
		NativeSendMessage(Window, WM_CHAR, '1', 1);
		GATE_CHECK(Code.GetText() == L"1890");
		GATE_CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, 1));
		Lease.App().ProcessMessages();
		GATE_CHECK(Code.GetEditText() == L"78-90" && Code.GetText() == L"7890" && !Masked.Cancels);

		GATE_CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, 1));
		Lease.App().ProcessMessages();
		GATE_CHECK(Masked.Cancels == 1);
	};
	MaskActor.Attach(*Masked.Form);
	MaskActor.Post(*Masked.Form);
	GATE_CHECK(Masked.Form->ShowModal(Root, SW_HIDE) == TModalResult::Cancelled && Masked.Cancels == 1);
	TOwnedDialog Multi(Lease.Ui(), Root);
	auto& Edit = Multi.Form->Create<TTextEdit>();
	Edit.Parent = Multi.Form.get();
	Edit.Multiline = true;
	Edit.SetGeometry(Dcl::TChildGeometry{ { 12, 12 }, 180, 80 });
	Multi.Realize();
	TOwnedActor MultiActor;
	MultiActor.Call = [&]
	{
		SetFocus(Edit.GetHandle());
		MSG Key{ Edit.GetHandle(), WM_KEYDOWN, VK_RETURN, 1 };
		const auto Code = NativeSendMessage(Edit.GetHandle(), WM_GETDLGCODE, VK_RETURN, reinterpret_cast<LPARAM>(&Key));
		GATE_CHECK(Code & DLGC_WANTMESSAGE);
		NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'\r', 1);
		GATE_CHECK(Edit.GetEditText() == L"\r\n" && Multi.Accepts == 0);
		NativeSendMessage(Multi.Cancel->GetHandle(), BM_CLICK, 0, 0);
	};
	MultiActor.Attach(*Multi.Form);
	MultiActor.Post(*Multi.Form);
	GATE_CHECK(Multi.Form->ShowModal(Root, SW_HIDE) == TModalResult::Cancelled && Multi.Cancels == 1 && Multi.Accepts == 0);
	TOwnedActor RootActor;
	unsigned ModelessClosures = 0;
	RootActor.Call = [&]
	{
		auto Tool = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
		Tool->Visible = false;
		Tool->SetWindowOwner(TComponentRef<TForm>(Root));
		Tool->SetBorderStyle(TFormBorderStyle::ToolWindow);
		Tool->Realize();
		const auto Handle = Tool->GetHandle();
		Tool->Close();
		GATE_CHECK(!IsWindow(Handle) && Root.HandleAllocated());
		++ModelessClosures;
		GATE_CHECK(Throws<std::logic_error>(
			[&]
			{
				Lease.App().Run(Root);
			}));
		Root.Close();
	};
	RootActor.Attach(Root);
	RootActor.Post(Root);
	GATE_CHECK(Lease.App().Run(Root) == 0 && ModelessClosures == 1 && RootActor.Calls == 1 && !Lease.App().GetLastException());
	std::printf("OWNED_GATE_KEYS default_enter=1 tab=1 escape=1 multiline_newline=1 one_handler=1 modeless_close_keeps_outer=1\n");
}

void OwnedGateQuitAndRetirement()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Realize();
	TOwnedActor RootActor;
	TModalResult OuterResult = TModalResult::Accepted, InnerResult = TModalResult::Accepted;
	unsigned InnerCalls = 0;
	RootActor.Call = [&]
	{
		TOwnedDialog Outer(Lease.Ui(), Root);
		Outer.Realize();
		TOwnedActor OuterActor;
		OuterActor.Call = [&]
		{
			TOwnedDialog Inner(Lease.Ui(), *Outer.Form);
			Inner.Realize();
			TOwnedActor InnerActor;
			InnerActor.Call = [&]
			{
				++InnerCalls;
				PostQuitMessage(73017);
			};
			InnerActor.Attach(*Inner.Form);
			InnerActor.Post(*Inner.Form);
			InnerResult = Inner.Form->ShowModal(*Outer.Form, SW_HIDE);
			GATE_CHECK(InnerResult == TModalResult::Aborted && IsWindowEnabled(Outer.Form->GetHandle()) && !IsWindowEnabled(Root.GetHandle()));
		};
		OuterActor.Attach(*Outer.Form);
		OuterActor.Post(*Outer.Form);
		OuterResult = Outer.Form->ShowModal(Root, SW_HIDE);
		GATE_CHECK(OuterResult == TModalResult::Aborted && IsWindowEnabled(Root.GetHandle()) && Root.GetEnabled());
	};
	RootActor.Attach(Root);
	RootActor.Post(Root);
	GATE_CHECK(Lease.App().Run(Root) == 73017 && InnerCalls == 1);
	MSG Quit{};
	GATE_CHECK(!PeekMessageW(&Quit, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE));
	Root.Realize();
	TOwnedDialog Close(Lease.Ui(), Root);
	Close.Realize();
	TOwnedActor CloseActor;
	CloseActor.Call = [&]
	{
		NativeSendMessage(Close.Form->GetHandle(), WM_CLOSE, 0, 0);
	};
	CloseActor.Attach(*Close.Form);
	CloseActor.Post(*Close.Form);
	GATE_CHECK(Close.Form->ShowModal(Root, SW_HIDE) == TModalResult::Cancelled && IsWindowEnabled(Root.GetHandle()));
	TOwnedDialog Replacement(Lease.Ui(), Root);
	Replacement.Realize();
	TOwnedActor ReplacementActor;
	const auto OldOwner = Root.GetHandle();
	HWND NewOwner = nullptr;
	ReplacementActor.Call = [&]
	{
		Root.RecreateHandle();
		NewOwner = Root.GetHandle();
		Root.Enabled = false;
	};
	ReplacementActor.Attach(*Replacement.Form);
	ReplacementActor.Post(*Replacement.Form);
	GATE_CHECK(Replacement.Form->ShowModal(Root, SW_HIDE) == TModalResult::Aborted && Root.HandleAllocated() && !IsWindowEnabled(NewOwner) &&
		!Root.GetEnabled());
	std::printf("OWNED_GATE_REPLACEMENT old=%p new=%p no_stale_enable=1\n", OldOwner, NewOwner);
	Root.Enabled = true;
	TOwnedDialog Lost(Lease.Ui(), Root);
	Lost.Realize();
	TOwnedActor LostActor;
	LostActor.Call = [&]
	{
		Root.Close();
	};
	LostActor.Attach(*Lost.Form);
	LostActor.Post(*Lost.Form);
	GATE_CHECK(Lost.Form->ShowModal(Root, SW_HIDE) == TModalResult::Aborted && !Root.HandleAllocated() && !Lost.Form->HandleAllocated());
	Root.Realize();
	TOwnedDialog Disposed(Lease.Ui(), Root);
	Disposed.Realize();
	TOwnedActor DisposeActor;
	TForm* Raw = Disposed.Form.get();
	const TComponentRef<TForm> Ref(*Raw);
	DisposeActor.Call = [&]
	{
		Disposed.Form.reset();
	};
	DisposeActor.Attach(*Raw);
	DisposeActor.Post(*Raw);
	GATE_CHECK(Raw->ShowModal(Root, SW_HIDE) == TModalResult::Aborted && !Ref && IsWindowEnabled(Root.GetHandle()));
	const auto Counts = Detail::TFormTestAccess::Counts(Root);
	GATE_CHECK(Counts.ModalFrames == 0 && Counts.EnableLeases == 0 && !Lease.App().GetLastException());
	TOwnedDialog OwnerDisposed(Lease.Ui(), Root);
	OwnerDisposed.Realize();
	TOwnedActor OwnerDisposedActor;
	const auto OwnerWindow = Root.GetHandle();
	const TComponentRef<TForm> OwnerRef(Root);
	OwnerDisposedActor.Call = [&]
	{
		Lease.Host().reset();
	};
	OwnerDisposedActor.Attach(*OwnerDisposed.Form);
	OwnerDisposedActor.Post(*OwnerDisposed.Form);
	GATE_CHECK(OwnerDisposed.Form->ShowModal(Root, SW_HIDE) == TModalResult::Aborted && !OwnerRef && !IsWindow(OwnerWindow) &&
		!OwnerDisposed.Form->HandleAllocated());
	const auto DisposedCounts = Detail::TFormTestAccess::Counts(*OwnerDisposed.Form);
	GATE_CHECK(DisposedCounts.Endpoints == 0 && DisposedCounts.ModalFrames == 0 && DisposedCounts.EnableLeases == 0);
	std::printf(
		"OWNED_GATE_QUIT exact_code=73017 nested_relays=2 outer_receipts=1 duplicate=0 close_cancel=1 owner_close_abort=1 callback_disposal=1 balanced=1\n");
}

inline TForm* OwnedRetireSource = nullptr;

void OwnedRetireRetrieved(HWND Window, UINT M)
{
	if (OwnedRetireSource && M == WM_COMMAND && Window == OwnedRetireSource->GetHandle())
	{
		auto* Source = std::exchange(OwnedRetireSource, nullptr);
		Detail::TBarTestAccess::Retrieved(nullptr);
		Source->RecreateHandle();
	}
}

class TOwnedActions final : public TActionList
{
public:
	TOwnedActions(TConstructionKey Key, unsigned& Requests)
		: TActionList(Key)
		, Requests_(Requests)
	{
	}

protected:
	bool BeforeExecute(TActionId) override
	{
		++Requests_;
		return true;
	}

private:
	unsigned& Requests_;
};

void OwnedGateSharedCommands()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	unsigned Executions = 0, Requests = 0;
	auto& List = Root.Create<TOwnedActions>(Requests);
	auto& Action = List.Add();
	Action.Caption = L"Shared";
	Root.SetActionList(TComponentRef<TActionList>(List));
	Action.GetOnExecute().BindRuntime(Root,
		[&](TComponent&)
		{
			++Executions;
		});
	Root.Realize();
	std::array<TComponentPtr<TForm>, 2> Tools;
	std::array<TToolBar*, 2> Bars{};
	std::array<TToolBarButton*, 2> Items{};
	for (std::size_t I = 0; I < Tools.size(); ++I)
	{
		auto& Tool = Tools[I];
		Tool = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
		Tool->Visible = false;
		Tool->SetWindowOwner(TComponentRef<TForm>(Root));
		Tool->SetBorderStyle(TFormBorderStyle::ToolWindow);
		Tool->SetUseOwnerCommands(true);
		Bars[I] = &Tool->Create<TToolBar>();
		Bars[I]->SetAlign(TAlign::None);
		Bars[I]->Parent = Tool.get();
		Bars[I]->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 200, 28 });
		Items[I] = &Bars[I]->AddItem(TToolBarButtonStyle::Push);
		Items[I]->SetAction(TComponentRef<TAction>(Action));
		Tool->Realize();
		GATE_CHECK(!Tool->GetActionList().GetIdentity() && !Tool->GetMainMenu().GetIdentity() && List.GetForm().Get() == &Root &&
			Items[I]->GetAction().Get() == &Action);
	}
	const auto Send = [&](std::size_t I)
	{
		NativeSendMessage(
			Tools[I]->GetHandle(), WM_COMMAND, MAKEWPARAM(Items[I]->GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Bars[I]->GetHandle()));
	};
	Send(0);
	Send(1);
	GATE_CHECK(Executions == 2 && Requests == 2);
	Bars[0]->SetActionAvailability(
		[](const TAction&)
		{
			return false;
		});
	GATE_CHECK(!NativeSendMessage(Bars[0]->GetHandle(), TB_ISBUTTONENABLED, Items[0]->GetNativeCommandId(), 0));
	Send(0);
	GATE_CHECK(Executions == 2 && Requests == 3);
	Send(1);
	GATE_CHECK(Executions == 3 && Requests == 4);
	GATE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Tools[0]->SetActionList(TComponentRef<TActionList>(List));
		}));
	auto Foreign = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
	Foreign->Visible = false;
	Foreign->Realize();
	NativeSendMessage(Foreign->GetHandle(), WM_COMMAND, MAKEWPARAM(Action.GetActionId(), 1), 0);
	GATE_CHECK(Executions == 3 && Requests == 4);
	OwnedRetireSource = Tools[1].get();
	Detail::TBarTestAccess::Retrieved(OwnedRetireRetrieved);
	GATE_CHECK(PostMessageW(
		Tools[1]->GetHandle(), WM_COMMAND, MAKEWPARAM(Items[1]->GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Bars[1]->GetHandle())));
	TOwnedActor RootActor;
	RootActor.Call = [&]
	{
		GATE_CHECK(!OwnedRetireSource && Executions == 3 && Requests == 4);
		Send(1);
		GATE_CHECK(Executions == 4 && Requests == 5);
		NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(Action.GetActionId(), 1), 0);
		GATE_CHECK(Executions == 5 && Requests == 6);
		Tools[0]->Close();
		GATE_CHECK(List.GetForm().Get() == &Root && Root.GetActionList().Get() == &List);
		Root.Close();
	};
	RootActor.Attach(Root);
	RootActor.Post(Root);
	GATE_CHECK(Lease.App().Run(Root) == 0 && !Lease.App().GetLastException());
	GATE_CHECK(!Tools[0]->HandleAllocated() && !Tools[1]->HandleAllocated() && Executions == 5 && Requests == 6);
	Detail::TBarTestAccess::Retrieved(nullptr);
	OwnedRetireSource = nullptr;
	std::printf(
		"OWNED_GATE_SHARED_ACTIONS tool_endpoints=2 lists=1 same_actions=1 executions=%u before_execute=%u predicate_native_and_dispatch=1 stale_generation=1 foreign_numeric=1 surviving_root=1\n",
		Executions, Requests);
}

void OwnedGateTextCapacity()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Realize();
	const std::array<std::wstring_view, 5> Boundaries{ L"", L"duplicate", L"duplicate", L"\x03a9\xd83d\xde03", L"" };
	const TStringList BoundaryList(Boundaries);
	const auto BoundaryText = SerializeStringListLines(BoundaryList);
	GATE_CHECK(ParseStringListLines(BoundaryText) == BoundaryList && ParseStringListLines(L"").GetCount() == 0);
	GATE_CHECK(ParseStringListLines(L"\r\n").GetCount() == 1 && ParseStringListLines(L"a").GetItem(0) == L"a" &&
		ParseStringListLines(L"a\r\n").GetCount() == 1);
	const auto EmptyLast = ParseStringListLines(L"a\r\n\r\n");
	GATE_CHECK(EmptyLast.GetCount() == 2 && EmptyLast.GetItem(1).empty());
	const auto Bare = ParseStringListLines(L"a\rb\nc\r\n");
	GATE_CHECK(Bare.GetCount() == 3 && Bare.GetItem(2) == L"c");
	GATE_CHECK(Throws<std::invalid_argument>(
		[]
		{
			ParseStringListLines(std::wstring(1, L'\xd800'));
		}));
	std::wstring Item(64, L'x');
	Item[0] = L'\x03a9';
	Item[1] = L'\xd83d';
	Item[2] = L'\xde03';
	const std::vector<std::wstring_view> Labels(4096, Item);
	const TStringList Maximum(Labels);
	const auto Text = SerializeStringListLines(Maximum);
	GATE_CHECK(Text.size() == 270336 && ParseStringListLines(Text) == Maximum);
	GATE_CHECK(ParseStringListLines(Text + L"\r\n").GetCount() == 4097);
	auto& Edit = Root.Create<TTextEdit>();
	Edit.Parent = &Root;
	Edit.Multiline = true;
	Edit.SetMaxLength(270336);
	Edit.SetText(Text);
	Edit.Realize();
	GATE_CHECK(Edit.GetMaxLength() == 270336 && NativeSendMessage(Edit.GetHandle(), EM_GETLIMITTEXT, 0, 0) == 270336);
	const auto NativeLength = GetWindowTextLengthW(Edit.GetHandle());
	GATE_CHECK(NativeLength == 270336);
	std::wstring Actual(static_cast<std::size_t>(NativeLength) + 1, L'\0');
	const auto Copied = GetWindowTextW(Edit.GetHandle(), Actual.data(), static_cast<int>(Actual.size()));
	Actual.resize(Copied);
	GATE_CHECK(Actual == Text && Edit.GetEditText() == Text && Edit.GetEditStatus() == TTextEditStatus::Ready);
	Edit.SetMaxLength(32767);
	GATE_CHECK(Edit.GetMaxLength() == 32767 && Edit.GetText() == Text && Edit.GetEditText() == Text &&
		GetWindowTextLengthW(Edit.GetHandle()) == NativeLength);
	const auto OldHandle = Edit.GetHandle();
	Edit.RecreateHandle();
	GATE_CHECK(Edit.GetEditText() == Text && NativeSendMessage(Edit.GetHandle(), EM_GETLIMITTEXT, 0, 0) == 32767);
	auto& Default = Root.Create<TTextEdit>();
	Default.Parent = &Root;
	Default.Realize();
	GATE_CHECK(Default.GetMaxLength() == 32767 && NativeSendMessage(Default.GetHandle(), EM_GETLIMITTEXT, 0, 0) == 32767);
	Default.SetMaxLength(INT_MAX);
	GATE_CHECK(Default.GetMaxLength() == INT_MAX && NativeSendMessage(Default.GetHandle(), EM_GETLIMITTEXT, 0, 0) == INT_MAX - 1);
	const std::wstring LongItem(32768, L'x');
	Default.SetText(LongItem);
	GATE_CHECK(Default.GetText() == LongItem && Default.GetEditText() == LongItem && GetWindowTextLengthW(Default.GetHandle()) == 32768);
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	auto& Combo = Root.Create<TComboBox>();
	Combo.Parent = &Root;
	const std::array<std::wstring_view, 1> Items{ LongItem };
	List.SetItems(Items);
	Combo.SetItems(Items);
	GATE_CHECK(List.GetItems().GetItem(0) == LongItem && Combo.GetItems().GetItem(0) == LongItem);
	GATE_CHECK(!Lease.App().GetLastException());
	std::printf(
		"OWNED_GATE_CAPACITY items=4096 aggregate=262144 serialized=%zu native_limit=270336 native_length=%d copied=%d exact_readback=1 default=32767 old=%p new=%p empty_duplicate_unicode=1 long_list_items=1 lowered_limit=32767 lowered_preserves_text=1 default_programmatic_32768=1\n",
		Text.size(), NativeLength, Copied, OldHandle, Edit.GetHandle());
}

void OwnedGateFirstFailure()
{
	constexpr std::string_view Expected = "owned modal first callback failure";
	TOwnedLease Lease(Expected);
	auto& Root = *Lease.Host();
	Root.Realize();
	TOwnedDialog Dialog(Lease.Ui(), Root);
	Dialog.Realize();
	unsigned Calls = 0;
	Dialog.Ok->GetOnClick().BindRuntime(*Dialog.Form,
		[&](TComponent&)
		{
			++Calls;
			throw std::runtime_error(std::string(Expected));
		});
	TOwnedActor Actor;
	Actor.Call = [&]
	{
		NativeSendMessage(Dialog.Ok->GetHandle(), BM_CLICK, 0, 0);
	};
	Actor.Attach(*Dialog.Form);
	Actor.Post(*Dialog.Form);
	GATE_CHECK(
		Dialog.Form->ShowModal(Root, SW_HIDE) == TModalResult::Aborted && Calls == 1 && IsWindowEnabled(Root.GetHandle()) && Root.GetEnabled());
	const auto First = Lease.App().GetLastException();
	GATE_CHECK(First &&
		Throws<std::runtime_error>(
			[&]
			{
				std::rethrow_exception(First);
			}));
	try
	{
		std::rethrow_exception(First);
	}
	catch (const std::runtime_error& Error)
	{
		GATE_CHECK(Error.what() == Expected);
	}
	const auto Counts = Detail::TFormTestAccess::Counts(Root);
	GATE_CHECK(Counts.ModalFrames == 0 && Counts.EnableLeases == 0 && !Dialog.Form->HandleAllocated());
	std::printf(
		"OWNED_GATE_CALLBACK_FAILURE calls=1 result=Aborted exact_first_cause=1 restored_native_owner=1 normal_global_errors=0 expected_errors=1\n");
}

void OwnedModalGate()
{
	TQuestionOptions Options;
	const auto Configuration = Detail::TQuestionTestAccess::Configuration(Options);
	GATE_CHECK(Configuration.cButtons == 3 && Configuration.dwCommonButtons == 0 && Configuration.nDefaultButton == 0xD01);
	const std::array<int, 3> Ids{ 0xD01, 0xD02, IDCANCEL };
	const std::array<std::wstring_view, 3> Labels{ L"Save", L"Don't Save", L"Cancel" };
	for (unsigned I = 0; I < 3; ++I)
	{
		GATE_CHECK(Configuration.pButtons[I].nButtonID == Ids[I]);
		GATE_CHECK(Configuration.pButtons[I].pszButtonText == Labels[I]);
	}
	GATE_CHECK((Configuration.dwFlags & TDF_ALLOW_DIALOG_CANCELLATION) != 0 && (Configuration.dwFlags & TDF_POSITION_RELATIVE_TO_WINDOW) != 0);
	Options.Default = TQuestionResult::DontSave;
	GATE_CHECK(Detail::TQuestionTestAccess::Configuration(Options).nDefaultButton == 0xD02);
	Options.Default = TQuestionResult::Cancel;
	GATE_CHECK(Detail::TQuestionTestAccess::Configuration(Options).nDefaultButton == IDCANCEL);

	Run("owned styles and native retirement",
		[]
		{
			OwnedGateStyles();
		});
	Run("nested native owner leases",
		[]
		{
			OwnedGateLeases();
		});
	Run("native dialog keys and shared dispatch",
		[]
		{
			OwnedGateDialogKeys();
		});
	Run("nested quit and callback retirement",
		[]
		{
			OwnedGateQuitAndRetirement();
		});
	Run("shared owned-toolbar command scope",
		[]
		{
			OwnedGateSharedCommands();
		});
	Run("native capacity and canonical lines",
		[]
		{
			OwnedGateTextCapacity();
		});
	Run("first callback failure cleanup",
		[]
		{
			OwnedGateFirstFailure();
		});
}

#undef GATE_CHECK
