class TModalRetirementProbe final : public TComponent
{
public:
	TModalRetirementProbe(TConstructionKey Key, unsigned& Count)
		: TComponent(Key)
		, Event(*this)
		, Count_(Count)
	{
	}

	TEvent<> Event;
	std::function<void()> OnDestroy;

protected:
	~TModalRetirementProbe() noexcept override
	{
		++Count_;
		if (OnDestroy)
			OnDestroy();
	}

private:
	unsigned& Count_;
};

struct TModalRetirementActor
{
	static constexpr UINT MessageId = WM_APP + 0x7E8;
	TComponentRef<TForm> Form;
	std::function<void()> Call;
	std::exception_ptr Error;
	unsigned Calls = 0;

	static LRESULT CALLBACK Message(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& A = *reinterpret_cast<TModalRetirementActor*>(Data);
		if (M == MessageId)
		{
			++A.Calls;
			try
			{
				A.Call();
			}
			catch (...)
			{
				A.Error = std::current_exception();
				if (A.Form && A.Form.Get()->GetDialogActive())
					Detail::TFormAccess::AbortModal(*A.Form.Get());
			}
			return 0;
		}
		if (M == WM_NCDESTROY)
			CHECK(RemoveWindowSubclass(H, Message, Id));
		return DefSubclassProc(H, M, W, L);
	}

	void Attach(TForm& F)
	{
		Form = TComponentRef<TForm>(F);
		F.Realize();
		CHECK(SetWindowSubclass(F.GetHandle(), Message, 0x7E8, reinterpret_cast<DWORD_PTR>(this)));
	}

	void Post()
	{
		CHECK(PostMessageW(Form.Get()->GetHandle(), MessageId, 0, 0));
	}

	void CheckError()
	{
		if (Error)
			std::rethrow_exception(Error);
	}
};

TComponentPtr<TForm> RetirementDialog(TUiContext& Ui, TForm& Owner)
{
	auto F = MakeComponent<TForm>(TConstructionContext(Ui));
	F->Visible = false;
	F->SetWindowOwner(TComponentRef<TForm>(Owner));
	return F;
}

void ModalRetirementGenerations()
{
	TUiContext Ui, OtherUi;
	TApplication App(Ui), OtherApp(OtherUi);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	auto Outer = RetirementDialog(Ui, *Owner), Middle = RetirementDialog(Ui, *Outer), Inner = RetirementDialog(Ui, *Middle);
	TModalRetirementActor A, B, C;
	A.Attach(*Outer);
	unsigned Old = 0, OuterNew = 0, MiddleNew = 0, InnerNew = 0, RootOld = 0, ChildOld = 0, ChildNew = 0, Other = 0;
	auto Sender = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), Old);
	auto Receiver = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), Old);
	auto OldChild = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), ChildOld);
	auto OtherObject = MakeComponent<TModalRetirementProbe>(TConstructionContext(OtherUi), Other);
	const TComponentRef<TModalRetirementProbe> SenderRef(*Sender), ReceiverRef(*Receiver), OtherRef(*OtherObject);
	TComponentPtr<TModalRetirementProbe> NewSender, NewReceiver, Young, NewRoot;
	TComponentRef<TModalRetirementProbe> NewSenderRef, YoungRef, RootRef;
	std::array<unsigned, 3> Order{};
	unsigned At = 0;
	OldChild->OnDestroy = [&]
	{
		Order[At++] = 1;
	};
	C.Call = [&]
	{
		if (C.Calls == 1)
		{
			Sender.reset();
			Receiver.reset();
			NewSender.reset();
			NewReceiver.reset();
			Young.reset();
			NewRoot.reset();
			OtherObject.reset();
			auto Local = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), InnerNew);
			Local.reset();
			CHECK(!SenderRef && !ReceiverRef && !NewSenderRef && !YoungRef && !RootRef && !OtherRef);
			CHECK(Old == 0 && OuterNew == 0 && MiddleNew == 0 && InnerNew == 0 && RootOld == 0 && ChildOld == 0 && ChildNew == 0 && Other == 0);
			C.Post();
		}
		else
		{
			CHECK(C.Calls == 2 && InnerNew == 1 && MiddleNew == 0 && OuterNew == 0 && Old == 0 && RootOld == 0 && ChildOld == 0 && Other == 0);
			Inner->FinishModal(TModalResult::Accepted);
		}
	};
	B.Call = [&]
	{
		if (B.Calls == 1)
		{
			Young = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), MiddleNew);
			YoungRef = TComponentRef<TModalRetirementProbe>(*Young);
			C.Attach(*Inner);
			C.Post();
			CHECK(Inner->ShowModal(*Middle, SW_HIDE) == TModalResult::Accepted);
			C.CheckError();
			CHECK(MiddleNew == 0 && OuterNew == 0 && Old == 0);
			B.Post();
		}
		else
		{
			CHECK(B.Calls == 2 && MiddleNew == 1 && OuterNew == 0 && Old == 0 && RootOld == 0 && ChildOld == 0);
			Middle->FinishModal(TModalResult::Cancelled);
		}
	};
	A.Call = [&]
	{
		if (A.Calls == 1)
		{
			NewSender = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), OuterNew);
			NewReceiver = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), OuterNew);
			NewSenderRef = TComponentRef<TModalRetirementProbe>(*NewSender);
			NewRoot = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), RootOld);
			RootRef = TComponentRef<TModalRetirementProbe>(*NewRoot);
			NewRoot->OnDestroy = [&]
			{
				Order[At++] = 3;
			};
			NewRoot->Adopt(std::move(OldChild));
			NewRoot->Create<TModalRetirementProbe>(ChildNew).OnDestroy = [&]
			{
				Order[At++] = 2;
			};
			NewSender->Event.BindRuntime(*NewReceiver,
				[&](TComponent&)
				{
					B.Attach(*Middle);
					B.Post();
					CHECK(Middle->ShowModal(*Outer, SW_HIDE) == TModalResult::Cancelled);
					B.CheckError();
					CHECK(OuterNew == 0 && Old == 0 && RootOld == 0 && ChildOld == 0);
				});
			NewSender->Event.Invoke();
			CHECK(OuterNew == 0);
			A.Post();
		}
		else
		{
			CHECK(A.Calls == 2 && OuterNew == 2 && MiddleNew == 1 && InnerNew == 1 && Old == 0 && RootOld == 0 && ChildOld == 0 && ChildNew == 0 &&
				Other == 0);
			Outer->FinishModal(TModalResult::Cancelled);
		}
	};
	Sender->Event.BindRuntime(*Receiver,
		[&](TComponent&)
		{
			A.Post();
			CHECK(Outer->ShowModal(*Owner, SW_HIDE) == TModalResult::Cancelled);
			A.CheckError();
			CHECK(Old == 0 && RootOld == 0 && ChildOld == 0 && ChildNew == 0 && Other == 0);
		});
	{
		TDispatchScope OtherHold(OtherUi);
		{
			TDispatchScope Hold(Ui);
			Sender->Event.Invoke();
			CHECK(Old == 0 && Other == 0);
		}
		CHECK(Old == 2 && RootOld == 1 && ChildOld == 1 && ChildNew == 1 && Other == 0 && (Order == std::array<unsigned, 3>{ 3, 2, 1 }));
	}
	CHECK(Other == 1 && !App.GetLastException() && !OtherApp.GetLastException());
	const auto Counts = Detail::TFormTestAccess::Counts(*Owner);
	CHECK(Counts.ModalFrames == 0 && Counts.EnableLeases == 0 && IsWindowEnabled(Owner->GetHandle()));
	std::puts(
		"MODAL_RETIREMENT_GENERATIONS three_frames=1 lower_sender_receiver=1 new_sender_child_loop=1 old_child_new_root=1 reverse_owned_cleanup=1 other_context=1 weak_immediate=1");
}

void ModalRetirementNoBoundary()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	TModalRetirementActor A;
	A.Attach(*Owner);
	unsigned Destroyed = 0;
	A.Call = [&]
	{
		if (A.Calls == 1)
		{
			auto P = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), Destroyed);
			P.reset();
			CHECK(Destroyed == 0);
			A.Post();
		}
		else
			CHECK(A.Calls == 2 && Destroyed == 0);
	};
	{
		TDispatchScope Hold(Ui);
		{
			TNativeDialogLease Native(*Owner);
			A.Post();
			Detail::TFormTestAccess::WithPump(
				*Owner,
				+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
				{
					auto& Actor = *static_cast<TModalRetirementActor*>(Data);
					int Quit = 0;
					while (Actor.Calls < 2)
						CHECK(Detail::TFormTestAccess::PumpStep(F, Pump, Quit));
				},
				&A);
			CHECK(Destroyed == 0);
		}
		CHECK(Destroyed == 0);
	}
	CHECK(Destroyed == 1 && !App.GetLastException());
	A.CheckError();
	Owner->ReleaseHandle();
	std::puts("MODAL_RETIREMENT_NO_BOUNDARY public_scope=1 native_lease=1 pumpstep=1 no_selective_drain=1");
}

struct TModalRetirementSetup
{
	inline static TModalRetirementSetup* Active = nullptr;
	unsigned Destroyed = 0;

	static void Enter(TForm& F)
	{
		auto P = MakeComponent<TModalRetirementProbe>(TConstructionContext(F.GetContext()), Active->Destroyed);
		P.reset();
		CHECK(Active->Destroyed == 0);
		throw std::runtime_error("retirement setup failure");
	}
};

void ModalRetirementUnwind()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	auto Dialog = RetirementDialog(Ui, *Owner);
	TModalRetirementSetup Setup;
	TModalRetirementSetup::Active = &Setup;
	{
		TDispatchScope Hold(Ui);
		Detail::TFormTestAccess::BeforeModalLoop(TModalRetirementSetup::Enter);
		bool Refused = false;
		try
		{
			Dialog->ShowModal(*Owner, SW_HIDE);
		}
		catch (const std::runtime_error& E)
		{
			Refused = std::string_view(E.what()) == "retirement setup failure";
		}
		CHECK(Refused && Setup.Destroyed == 0 && !Dialog->HandleAllocated() && !App.GetLastException());
	}
	CHECK(Setup.Destroyed == 1);
	TModalRetirementSetup::Active = nullptr;
	for (bool Quit : { false, true })
	{
		TModalRetirementActor A;
		A.Attach(*Dialog);
		unsigned Destroyed = 0;
		A.Call = [&]
		{
			auto P = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), Destroyed);
			P.reset();
			CHECK(Destroyed == 0);
			if (Quit)
				PostQuitMessage(0x7E8);
			else
				Detail::TFormAccess::AbortModal(*Dialog);
		};
		A.Post();
		CHECK(Dialog->ShowModal(*Owner, SW_HIDE) == TModalResult::Aborted);
		A.CheckError();
		CHECK(Destroyed == 1 && !Dialog->HandleAllocated() && IsWindowEnabled(Owner->GetHandle()) && !App.GetLastException());
		if (Quit)
		{
			MSG M{};
			const auto Found = PeekMessageW(&M, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE);
			std::printf("MODAL_RETIREMENT_QUIT found=%d message=%u wparam=%llu lparam=%lld expected=%u\n", Found, M.message,
				static_cast<unsigned long long>(M.wParam), static_cast<long long>(M.lParam), 0x7E8);
			CHECK(Found && M.wParam == 0x7E8);
		}
	}
	std::puts("MODAL_RETIREMENT_UNWIND setup_exception=1 abort=1 quit=1 queues_transferred=1 leases_restored=1");
}

void ModalRetirementDestructorReentry()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	auto Outer = RetirementDialog(Ui, *Owner), Inner = RetirementDialog(Ui, *Outer);
	TModalRetirementActor A, B;
	A.Attach(*Outer);
	unsigned First = 0, Nested = 0;
	bool Returned = false;
	B.Call = [&]
	{
		if (B.Calls == 1)
		{
			auto P = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), Nested);
			P.reset();
			B.Post();
		}
		else
		{
			CHECK(B.Calls == 2 && First == 1 && Nested == 0);
			Inner->FinishModal(TModalResult::Accepted);
		}
	};
	A.Call = [&]
	{
		if (A.Calls == 1)
		{
			auto P = MakeComponent<TModalRetirementProbe>(TConstructionContext(Ui), First);
			P->OnDestroy = [&]
			{
				B.Attach(*Inner);
				B.Post();
				CHECK(Inner->ShowModal(*Outer, SW_HIDE) == TModalResult::Accepted);
				CHECK(Nested == 0);
				Returned = true;
				A.Post();
			};
			P.reset();
			CHECK(First == 0);
		}
		else
		{
			CHECK(A.Calls == 2 && Returned && First == 1 && Nested == 1);
			Outer->FinishModal(TModalResult::Cancelled);
		}
	};
	A.Post();
	CHECK(Outer->ShowModal(*Owner, SW_HIDE) == TModalResult::Cancelled);
	A.CheckError();
	B.CheckError();
	CHECK(!App.GetLastException() && First == 1 && Nested == 1);
	std::puts("MODAL_RETIREMENT_DESTRUCTOR nested_loop=1 recursive_drain_suppressed=1 pending_transferred=1 once_only=1");
}

void ModalRetirement()
{
	ModalRetirementGenerations();
	ModalRetirementNoBoundary();
	ModalRetirementUnwind();
	ModalRetirementDestructorReentry();
}
