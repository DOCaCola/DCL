constexpr UINT SentDestructionMessage = WM_APP + 0x6D1;

struct TSentDestructionTrace
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TEntry
	{
		const void* Provider;
		HWND Window;
		HRESULT Code;
		DWORD Sync;
		bool Valid;
	};

	inline static TSentDestructionTrace* Current = nullptr;

	struct TNotification
	{
		HWND Window;
		const void* Lifetime;
	};

	A::TObserver Previous;
	std::array<TEntry, 128> Calls{};
	std::array<TNotification, 64> Notifications{};
	unsigned Count = 0, NotificationCount = 0, ReadyExposureRequests = 0;
	bool Overflow = false, ExposureReturned = false;

	TSentDestructionTrace()
		: Previous(A::Observe(Write))
	{
		Current = this;
	}

	~TSentDestructionTrace()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	static void Write(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		if (S.Previous)
			S.Previous(O);
		if (std::string_view(O.Event) == "identity-host" || std::string_view(O.Event) == "identity-runtime")
		{
			std::printf("SENT_DISCONNECTION_IDENTITY event=%s provider=%p code=%08lx", O.Event, O.Canonical, static_cast<unsigned long>(O.Code));
			std::fputc(10, stdout);
		}
		if (std::string_view(O.Event) == "request" && O.Ready && InSendMessageEx(nullptr) != ISMEX_NOSEND)
			++S.ReadyExposureRequests;
		if (std::string_view(O.Event) == "disconnect")
		{
			if (S.Count < S.Calls.size())
				S.Calls[S.Count++] = { O.Canonical, O.Window, O.Code, InSendMessageEx(nullptr), IsWindow(O.Window) != FALSE };
			else
				S.Overflow = true;
		}
		if (std::string_view(O.Event) == "destroy-notify")
		{
			if (S.NotificationCount < S.Notifications.size())
				S.Notifications[S.NotificationCount++] = { O.Window, O.WindowLifetime };
			else
				S.Overflow = true;
			if (O.Result != 0 || !IsWindow(O.Window))
				S.Overflow = true;
			if (SendMessageW(O.Window, WM_GETOBJECT, 0, static_cast<LPARAM>(UiaRootObjectId)) != 0)
				S.ExposureReturned = true;
		}
	}

	unsigned For(const void* P) const
	{
		unsigned N = 0;
		for (unsigned I = 0; I < Count; ++I)
			if (Calls[I].Provider == P)
				++N;
		return N;
	}

	void Verify() const
	{
		CHECK(!Overflow && !ExposureReturned);
		for (unsigned I = 0; I < Count; ++I)
		{
			CHECK(Calls[I].Sync == ISMEX_NOSEND && For(Calls[I].Provider) == 1);
		}
		for (unsigned I = 0; I < NotificationCount; ++I)
		{
			unsigned N = 0;
			for (unsigned J = 0; J < NotificationCount; ++J)
				N += Notifications[J].Lifetime == Notifications[I].Lifetime;
			CHECK(N == 1 && Notifications[I].Lifetime);
		}
	}
};

struct TSentDestructionOperation
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TForm& Root;
	TPanel& Target;
	std::span<const Microsoft::WRL::ComPtr<IRawElementProviderSimple>> Held;
	TSentDestructionTrace& Trace;
	unsigned Operation = 0, Entered = 0;
	DWORD Sync = 0;
	bool Unavailable = false, Pending = false, Refused = false, Unrealized = false;
	std::exception_ptr Error;
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Fresh;

	static LRESULT CALLBACK Message(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TSentDestructionOperation*>(Data);
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Message, Id);
		if (M != SentDestructionMessage && M != WM_ENDSESSION && M != WM_CLOSE)
			return DefSubclassProc(Window, M, W, L);
		try
		{
			++S.Entered;
			S.Sync = InSendMessageEx(nullptr);
			CHECK((S.Sync & ISMEX_SEND) != 0);
			const auto Before = S.Trace.Count;
			LRESULT Result = 0;
			if (M == WM_CLOSE)
				Result = DefSubclassProc(Window, M, W, L);
			else if (S.Operation == 4)
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
				try
				{
					App.Run(*Other);
				}
				catch (const std::logic_error& E)
				{
					S.Refused = std::string_view(E.what()) == "Run requires an execution boundary outside sent messages.";
				}
				S.Unrealized = !Other->HandleAllocated();
			}
			else
			{
				if (S.Operation == 2)
					S.Root.Erase(S.Target);
				else
					S.Target.ReleaseHandle();
				if (S.Operation == 5)
					A::FailDisconnection(E_FAIL);
			}
			if (S.Operation != 4)
			{
				S.Pending = A::ProviderResidue()[1] > 0;
				S.Unavailable = true;
				for (const auto& P : S.Held)
				{
					VARIANT Value{};
					S.Unavailable = S.Unavailable && P->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE;
					VariantClear(&Value);
				}
				if (S.Operation == 6)
				{
					S.Target.Realize();
					S.Fresh = NativeAccessibleRaw(S.Target);
				}
			}
			CHECK(S.Trace.Count == Before);
			return Result;
		}
		catch (...)
		{
			S.Error = std::current_exception();
			return 0;
		}
	}
};

template<unsigned Operation>
void AccessibilitySentDestructionCase()
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TSentTag
	{
	};

	TNativeFixtureLease<TSentTag> F;
	auto& Root = *F.Host();
	auto& Target = Root.Create<TPanel>();
	Target.Parent = &Root;
	Target.SetGeometry(TChildGeometry{ { 10, 10 }, 400, 300 });
	auto& List = Target.Create<TListBox>();
	List.Parent = &Target;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 120, 70 });
	List.SetItems(std::array<std::wstring_view, 2>{ L"one", L"two" }, 0);
	auto& Combo = Target.Create<TComboBox>();
	Combo.Parent = &Target;
	Combo.SetGeometry(TChildGeometry{ { 140, 0 }, 150, std::nullopt });
	Combo.SetStyle(TComboBoxStyle::DropDown);
	Combo.SetItems(std::array<std::wstring_view, 2>{ L"A", L"B" }, 0);
	auto& Group = Target.Create<TRadioGroup>();
	Group.Parent = &Target;
	Group.SetGeometry(TChildGeometry{ { 0, 100 }, 180, 100 });
	Group.SetItems(std::array<std::wstring_view, 2>{ L"first", L"second" }, 0);
	auto& Radio = Target.Create<TRadioButton>();
	Radio.Parent = &Target;
	Radio.SetGeometry(TChildGeometry{ { 210, 100 }, 140, 24 });
	Radio.Checked = true;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	std::vector<Microsoft::WRL::ComPtr<IRawElementProviderSimple>> Held;
	const auto Keep = [&](TWinControl& C)
	{
		auto P = NativeAccessibleRaw(C);
		Held.push_back(P);
		return P;
	};
	const auto Parts = [&](IRawElementProviderSimple& Raw)
	{
		Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fg, Child;
		CHECK(Raw.QueryInterface(IID_PPV_ARGS(&Fg)) == S_OK);
		CHECK(Fg->Navigate(NavigateDirection_FirstChild, &Child) == S_OK);
		while (Child)
		{
			Microsoft::WRL::ComPtr<IRawElementProviderSimple> P;
			CHECK(Child.As(&P) == S_OK);
			Held.push_back(P);
			Microsoft::WRL::ComPtr<IRawElementProviderFragment> Next;
			CHECK(Child->Navigate(NavigateDirection_NextSibling, &Next) == S_OK);
			Child = std::move(Next);
		}
	};
	if constexpr (Operation == 0)
		Keep(Root);
	const auto PanelRaw = Keep(Target);
	Parts(*Keep(List).Get());
	Parts(*Keep(Combo).Get());
	Parts(*Keep(Group).Get());
	Keep(Radio);
	const auto Residue = A::ProviderResidue()[1];
	CHECK(Residue == 0);
	TSentDestructionTrace Trace;
	TSentDestructionOperation State{ Root, Target, Held, Trace, Operation };
	unsigned Reports = 0;
	std::exception_ptr Reported;
	bool Typed = false;
	F.App().GetOnDeferredFailure().BindRuntime(Root,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++Reports;
			Reported = Error;
			CHECK(Source == TDeferredFailureSource::ControlViews);
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::system_error& E)
			{
				Typed = E.code().value() == static_cast<int>(E_FAIL);
				std::printf("SENT_DISCONNECTION_REPORT index=%u source=%d code=%08lx what=[%s]", Reports, static_cast<int>(Source),
					static_cast<unsigned long>(E.code().value()), E.what());
				std::fputc(10, stdout);
			}
		});
	const auto Window = Root.GetHandle();
	CHECK(SetWindowSubclass(Window, TSentDestructionOperation::Message, 0x6D1, reinterpret_cast<DWORD_PTR>(&State)));
	const auto Message = Operation == 0 ? WM_CLOSE : Operation == 3 ? WM_ENDSESSION : SentDestructionMessage;
	auto Arguments = L"--accessibility-sent-sender " + std::to_wstring(reinterpret_cast<std::uintptr_t>(Window)) + L" " +
		std::to_wstring(GetCurrentProcessId()) + L" " + std::to_wstring(Message) + L" " + std::to_wstring(Operation) + L" " +
		std::to_wstring(WM_QUIT);
	TPumpNoop Noop;
	if constexpr (Operation == 6)
	{
		CHECK(SetWindowSubclass(Window, TPumpNoop::Message, 0x7E3, reinterpret_cast<DWORD_PTR>(&Noop)));
		const auto At = Arguments.find_last_of(L' ');
		Arguments.replace(At + 1, std::wstring::npos, std::to_wstring(TPumpNoop::MessageId));
	}
	int Result = -1;
	const auto Output = AccessibilityExternalProcess(Arguments,
		[&]
		{
			if constexpr (Operation == 6)
			{
				TPumpAccess::WithPump(
					Root,
					+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
					{
						auto& N = *static_cast<TPumpNoop*>(Data);
						int Quit = 0;
						while (!N.Calls)
						{
							const auto More = TPumpAccess::PumpStep(F, Pump, Quit);
							CHECK(More);
							if (!More)
								throw TScenarioFailure{};
						}
					},
					&Noop);
				Result = 0;
			}
			else
				Result = F.App().Run(Root);
		});
	CHECK(Output.Exit == 0 && Output.Output.find("SENT_DESTRUCTION_SENDER distinct_process=1 sent_completed=1") != std::string::npos);
	CHECK(State.Entered == 1 && !State.Error && (State.Sync & ISMEX_SEND) != 0);
	if (State.Error)
		std::rethrow_exception(State.Error);
	CHECK(Result == ((Operation == 0 || Operation == 6) ? 0 : 73) && !F.App().GetLastException());
	if constexpr (Operation == 6)
	{
		CHECK(Root.HandleAllocated() && State.Fresh && Trace.For(State.Fresh.Get()) == 0);
		VARIANT Value{};
		CHECK(State.Fresh->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK);
		VariantClear(&Value);
		Microsoft::WRL::ComPtr<IRawElementProviderSimple> Host;
		CHECK(State.Fresh->get_HostRawElementProvider(&Host) == S_OK && Host);
		CHECK(RemoveWindowSubclass(Window, TPumpNoop::Message, 0x7E3));
	}
	else
		CHECK(!Root.HandleAllocated());
	if constexpr (Operation == 4)
		CHECK(State.Refused && State.Unrealized);
	else
	{
		CHECK(State.Unavailable && State.Pending);
		if constexpr (Operation == 0)
			CHECK(Trace.ReadyExposureRequests > 0);
		for (const auto& P : Held)
			CHECK(Trace.For(P.Get()) == 1);
	}
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> RetiredHost;
	CHECK(PanelRaw->get_HostRawElementProvider(&RetiredHost) == UIA_E_ELEMENTNOTAVAILABLE && !RetiredHost);
	CHECK(A::ProviderResidue()[1] == Residue);
	if constexpr (Operation == 5)
	{
		CHECK(Reports == 1 && Typed && Reported && F.App().GetLastDeferredFailure() && F.App().GetLastDeferredFailure()->Exception == Reported);
	}
	else
		CHECK(Reports == 0);
	for (unsigned I = 0; I < Trace.Count; ++I)
	{
		const auto& C = Trace.Calls[I];
		std::printf("SENT_DISCONNECTION_CALL index=%u provider=%p hwnd=%p code=%08lx sync=%lu window_valid=%d", I, C.Provider, C.Window,
			static_cast<unsigned long>(C.Code), C.Sync, C.Valid);
		std::fputc(10, stdout);
	}
	Trace.Verify();
	const auto Completed = Trace.Count;
	A::Drain();
	CHECK(Trace.Count == Completed);
	Trace.Verify();
	std::printf(
		"SENT_DESTRUCTION_CASE operation=%u server_pid=%lu entered=%u sync=%lu calls=%u notifications=%u reports=%u result=%d pending_cleared=1 unavailable=%d run_refused=%d",
		Operation, GetCurrentProcessId(), State.Entered, State.Sync, Trace.Count, Trace.NotificationCount, Reports, Result, State.Unavailable,
		State.Refused);
	std::fputc(10, stdout);
	if constexpr (Operation == 6)
	{
		Root.ReleaseHandle();
		CHECK(Trace.For(State.Fresh.Get()) == 1);
		Trace.Verify();
	}
	F.App().GetOnDeferredFailure().Clear();
}

void AccessibilitySentDestruction()
{
	const auto Case = [](const char* Name, auto Work)
	{
		Run(Name, Work);
		if (Failures)
			throw TScenarioFailure{};
	};
	Case("sent root close",
		[]
		{
			AccessibilitySentDestructionCase<0>();
		});
	Case("sent child release with quit",
		[]
		{
			AccessibilitySentDestructionCase<1>();
		});
	Case("sent child component erase",
		[]
		{
			AccessibilitySentDestructionCase<2>();
		});
	Case("sent session-end context",
		[]
		{
			AccessibilitySentDestructionCase<3>();
		});
	Case("sent Run entry refusal",
		[]
		{
			AccessibilitySentDestructionCase<4>();
		});
	Case("sent deferred disconnect failure",
		[]
		{
			AccessibilitySentDestructionCase<5>();
		});
	Case("sent replacement lifetime remains live",
		[]
		{
			AccessibilitySentDestructionCase<6>();
		});
}
