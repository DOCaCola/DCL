using TModalRetrieval = Detail::TModalPublicationRetrieval;
using TModalCallback = Detail::TModalPublicationCallback;
using TModalAccess = Detail::TAccessibilityAccess;

struct TModalPublicationBinding final : Detail::TAccessibleBinding
{
	TComponentRef<TComponent> Owner;
	std::wstring Last;
	std::vector<std::pair<std::wstring, std::wstring>> Changes;
	std::function<void()> Published;
	unsigned Comparisons = 0, Failures = 0;

	explicit TModalPublicationBinding(TComponent& C)
		: Owner(C)
	{
	}

	void Compare(std::span<const TAccessibleChange>) noexcept override
	{
		if (!Owner)
			return;
		try
		{
			++Comparisons;
			auto& C = *Owner.Get();
			auto Next = TModalAccess::Resolve(C, 0, TModalAccess::Peer(C)->Read(0)).Name;
			if (Next != Last)
			{
				Changes.emplace_back(Last, Next);
				Last = std::move(Next);
			}
			if (Published)
				Published();
		}
		catch (...)
		{
			++Failures;
		}
	}

	void NotificationFailed(std::exception_ptr) noexcept override
	{
		++Failures;
	}

	void Disconnect() noexcept override
	{
		Owner = {};
	}
};

struct TModalPublicationFixtureTag
{
};

struct TModalPublicationFixture
{
	TNativeFixtureLease<TModalPublicationFixtureTag> Lease;
	TForm& Root = *Lease.Host();
	TPanel& Model = Root.Create<TPanel>();
	std::shared_ptr<TModalPublicationBinding> Binding;

	explicit TModalPublicationFixture(std::string_view Expected = {})
		: Lease(Expected)
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
		Model.SetAccessibleName(TExplicitAccessibleText{ L"A" });
		Binding = std::make_shared<TModalPublicationBinding>(Model);
		TModalAccess::Attach(Model, TModalAccess::Create(Model), Binding);
		TModalAccess::Changed(Model, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		CHECK(Binding->Last == L"A" && Binding->Comparisons == 1 && !Binding->Failures);
		Binding->Changes.clear();
	}

	void Set(std::wstring_view Value)
	{
		Model.SetAccessibleName(TExplicitAccessibleText{ std::wstring(Value) });
	}

	void Expect(std::initializer_list<std::pair<std::wstring, std::wstring>> Expected)
	{
		CHECK((Binding->Changes == std::vector<std::pair<std::wstring, std::wstring>>(Expected)));
		CHECK(!Binding->Failures);
	}
};

struct TModalCompletionProbe
{
	inline static TUiContext* Context = nullptr;
	inline static unsigned Calls = 0;

	static void Complete() noexcept
	{
		CHECK(Context && !TModalAccess::PublicationActive(*Context));
		++Calls;
	}
};

struct TModalPublicationActor
{
	static constexpr UINT MessageId = WM_APP + 0x7D1;
	static constexpr UINT NestedId = WM_APP + 0x7D2;
	static constexpr UINT TailId = WM_APP + 0x7D4;
	static constexpr UINT_PTR SubclassId = 0x7D1;
	TComponentRef<TForm> Form;
	HWND Associated = nullptr;
	std::function<void()> Call, Nested, Destroyed, Tail;
	std::exception_ptr Error;
	unsigned Calls = 0;
	bool BodyComplete = false;

	~TModalPublicationActor()
	{
		if (Associated)
			CHECK(Detail::RemoveModalPublicationSubclass<Message>(Associated, SubclassId));
	}

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TModalPublicationActor*>(Data);
		if (M == MessageId || M == NestedId)
		{
			const auto Before = Failures;
			try
			{
				if (M == MessageId)
				{
					++S.Calls;
					S.BodyComplete = false;
					S.Call();
					S.BodyComplete = true;
				}
				else if (S.Nested)
					S.Nested();
			}
			catch (...)
			{
				S.Error = std::current_exception();
				if (S.Form && S.Form.Get()->GetDialogActive())
					Detail::TFormAccess::AbortModal(*S.Form.Get());
			}
			if (Failures != Before && S.Form && S.Form.Get()->GetDialogActive())
				Detail::TFormAccess::AbortModal(*S.Form.Get());
			return 0;
		}
		if (M == TailId)
		{
			const auto Result = DefSubclassProc(W, M, A, B);
			if (S.Tail)
				S.Tail();
			return Result;
		}
		if (M == WM_DESTROY && S.Destroyed)
		{
			try
			{
				S.Destroyed();
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
		if (M == WM_NCDESTROY)
		{
			CHECK(Detail::RemoveModalPublicationSubclass<Message>(W, Id));
			S.Associated = nullptr;
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Attach(TForm& F)
	{
		Form = TComponentRef<TForm>(F);
		F.Realize();
		CHECK(Detail::SetModalPublicationSubclass<Message>(F.GetHandle(), SubclassId, reinterpret_cast<DWORD_PTR>(this)));
		Associated = F.GetHandle();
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

void ModalPublicationEntryAndTurns()
{
	TModalPublicationFixture F;
	auto Dialog = RetirementDialog(F.Lease.Ui(), F.Root);
	TModalPublicationActor Actor;
	Actor.Attach(*Dialog);
	TModalCompletionProbe::Context = &F.Lease.Ui();
	TModalCompletionProbe::Calls = 0;
	Actor.Call = [&]
	{
		CHECK(!TModalCompletionProbe::Calls && TModalAccess::PublicationActive(F.Lease.Ui()));
		if (Actor.Calls == 1)
		{
			F.Expect({ { L"A", L"B" } });
			F.Set(L"C");
			F.Set(L"D");
			F.Expect({ { L"A", L"B" } });
			Actor.Post();
		}
		else if (Actor.Calls == 2)
		{
			F.Expect({ { L"A", L"B" }, { L"B", L"D" } });
			F.Set(L"D");
			F.Set(L"E");
			Actor.Post();
		}
		else
		{
			CHECK(Actor.Calls == 3);
			F.Expect({ { L"A", L"B" }, { L"B", L"D" }, { L"D", L"E" } });
			Dialog->FinishModal(TModalResult::Accepted);
		}
	};
	{
		Detail::TAccessiblePublicationBatch Outer(F.Lease.Ui());
		TModalAccess::AfterPublication(F.Lease.Ui(), TModalCompletionProbe::Complete);
		F.Set(L"B");
		F.Expect({});
		Actor.Post();
		CHECK(Dialog->ShowModal(F.Root, SW_HIDE) == TModalResult::Accepted);
		Actor.CheckError();
		CHECK(!TModalCompletionProbe::Calls && !Dialog->HandleAllocated());
		F.Expect({ { L"A", L"B" }, { L"B", L"D" }, { L"D", L"E" } });
	}
	CHECK(TModalCompletionProbe::Calls == 1);
	TModalCompletionProbe::Context = nullptr;
}

void ModalPublicationScopeOwnership()
{
	TModalPublicationFixture F;
	const auto Initial = F.Binding->Comparisons;
	TModalAccess::Checkpoint(F.Lease.Ui());
	CHECK(F.Binding->Comparisons == Initial);
	{
		TModalCallback NoRetrieval(WM_APP);
		F.Set(L"B");
		F.Expect({ { L"A", L"B" } });
	}
	F.Set(L"A");
	F.Binding->Changes.clear();
	{
		Detail::TAccessiblePublicationBatch Outer(F.Lease.Ui());
		TModalRetrieval Retrieval(&F.Lease.Ui(), TModalRetrieval::TKind::Get);
		{
			Detail::TAccessiblePublicationBatch Setter(F.Lease.Ui());
			F.Set(L"B");
			{
				TModalCallback Notification(WM_APP);
				CHECK(!TModalRetrieval::Observe().Active);
			}
			F.Expect({});
			F.Set(L"C");
		}
		F.Expect({});
		{
			TModalCallback Callback(WM_APP);
			CHECK(!TModalRetrieval::Observe().Active);
			{
				TModalCallback Nested(WM_APP);
				F.Set(L"D");
			}
			F.Expect({});
		}
		F.Expect({ { L"A", L"D" } });
		CHECK(TModalRetrieval::Observe().Active);
		F.Set(L"E");
		{
			TModalCallback Query(WM_GETOBJECT);
			CHECK(!TModalRetrieval::Observe().Active);
			{
				TModalCallback NativeGetter(WM_GETTEXT);
			}
		}
		F.Expect({ { L"A", L"D" } });
		try
		{
			TModalCallback Failed(WM_APP);
			throw std::runtime_error("callback unwind");
		}
		catch (const std::runtime_error&)
		{
		}
		F.Expect({ { L"A", L"D" } });
		CHECK(TModalRetrieval::Observe().Active);
		{
			TModalCallback Completed(WM_APP);
		}
		F.Expect({ { L"A", L"D" }, { L"D", L"E" } });
	}
	CHECK(TModalRetrieval::Observe().Kind == TModalRetrieval::TKind::None);
}

struct TModalNativePublicationProbe
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TChange
	{
		wchar_t Old = 0, New = 0;
		DWORD Sync = 0;
		TModalRetrieval::TKind Kind = TModalRetrieval::TKind::None;
		bool Active = false, BodyComplete = false;
		std::uint64_t Domain = 0;
	};

	inline static TModalNativePublicationProbe* Current = nullptr;
	TModalNativePublicationProbe* Previous = Current;
	A::TObserver PreviousObserver;
	HWND Window;
	const bool* Body = nullptr;
	HANDLE Raised = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	std::array<TChange, 32> Changes{};
	unsigned Count = 0, Delivered = 0, Comparisons = 0;
	std::array<std::uint64_t, 32> DeliveredDomains{};
	std::uint64_t OldDomain = 0;
	unsigned RetiredReads = 0;
	bool Retired = false;
	std::function<void()> AfterRaised;
	std::exception_ptr Error;
	const void* Baseline = nullptr;
	bool Overflow = false;

	explicit TModalNativePublicationProbe(HWND W, const bool* Complete = nullptr)
		: Window(W)
		, Body(Complete)
	{
		CHECK(Raised);
		Current = this;
		PreviousObserver = A::Observe(Observe);
	}

	~TModalNativePublicationProbe()
	{
		A::Observe(PreviousObserver);
		Current = Previous;
		CloseHandle(Raised);
		CHECK(!Overflow);
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		if (S.OldDomain && O.Presentation == S.OldDomain)
		{
			if (std::string_view(O.Event) == "retire")
				S.Retired = true;
			if (S.Retired && std::string_view(O.Event) == "source-read")
				++S.RetiredReads;
		}
		if (O.Window == S.Window)
		{
			const std::string_view Event = O.Event;
			if (Event == "comparison-begin")
				++S.Comparisons;
			if (Event == "snapshot-complete" || Event == "initial-baseline")
				S.Baseline = O.BaselineAfter;
			if (O.Result == UIA_NamePropertyId && Event == "property-raise")
			{
				if (S.Count == S.Changes.size())
					S.Overflow = true;
				else
				{
					const auto State = TModalRetrieval::Observe();
					auto& V = S.Changes[S.Count++];
					V.Old =
						O.PreviousValue && O.PreviousValue->vt == VT_BSTR && SysStringLen(O.PreviousValue->bstrVal) ? O.PreviousValue->bstrVal[0] : 0;
					V.New = O.NextValue && O.NextValue->vt == VT_BSTR && SysStringLen(O.NextValue->bstrVal) ? O.NextValue->bstrVal[0] : 0;
					V.Sync = InSendMessageEx(nullptr);
					V.Kind = State.Kind;
					V.Active = State.Active;
					V.BodyComplete = S.Body && *S.Body;
					V.Domain = O.Presentation;
				}
			}
			if (O.Result == UIA_NamePropertyId && Event == "property-raised" && O.Code == S_OK)
			{
				if (S.Delivered < S.DeliveredDomains.size())
					S.DeliveredDomains[S.Delivered++] = O.Presentation;
				else
					S.Overflow = true;
				SetEvent(S.Raised);
				if (S.AfterRaised)
					try
					{
						S.AfterRaised();
					}
					catch (...)
					{
						S.Error = std::current_exception();
					}
			}
		}
		if (S.PreviousObserver)
			S.PreviousObserver(O);
	}
};

struct TModalNativeFixtureTag
{
};

template<unsigned Family>
void ModalPublicationPendingQueries()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TModalNativeFixtureTag> F;
	auto& Root = *F.Host();
	TWinControl* Target = nullptr;
	if constexpr (Family == 0)
	{
		auto& E = Root.Create<TTextEdit>();
		E.SetMultiline(true);
		E.SetText(L"one\r\ntwo");
		Target = &E;
	}
	if constexpr (Family == 1)
	{
		auto& C = Root.Create<TComboBox>();
		C.SetStyle(TComboBoxStyle::DropDown);
		C.SetItems(std::array<std::wstring_view, 2>{ L"one", L"two" }, 0);
		Target = &C;
	}
	if constexpr (Family == 2)
	{
		auto& L = Root.Create<TListView>();
		L.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Column", 100 } }), TListItemCollection{}, TListGroupCollection{});
		Target = &L;
	}
	Target->SetParent(&Root);
	Target->SetAccessibleName(TExplicitAccessibleText{ L"A" });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(*Target);
	HWND QueryWindow = Target->GetHandle();
	if constexpr (Family == 1)
	{
		COMBOBOXINFO Info{ sizeof(Info) };
		CHECK(GetComboBoxInfo(QueryWindow, &Info));
		QueryWindow = Info.hwndItem;
	}
	if constexpr (Family == 2)
		QueryWindow = ListView_GetHeader(QueryWindow);
	CHECK(QueryWindow);
	ComPtr<IAccessible> Msaa;
	CHECK(A::ClientObject(*Target, QueryWindow, OBJID_CLIENT, IID_PPV_ARGS(&Msaa)) == S_OK && Msaa);
	TAccessibilityEventClient Client(Target->GetHandle());
	CHECK(Client.Code == S_OK);
	TModalPublicationActor Observer;
	Observer.Attach(Root);
	TModalNativePublicationProbe Trace(Target->GetHandle());
	TModalAccess::Changed(*Target, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
	const auto Initial = Trace.Comparisons;
	const auto Baseline = Trace.Baseline;
	CHECK(Baseline && !Trace.Count);
	const auto Generation = A::InputGeneration(*Target), Pending = A::PendingCommands(*Target);

	const auto LocalFocus = GetFocus(), LocalActive = GetActiveWindow(), Capture = GetCapture();
	{
		Detail::TAccessiblePublicationBatch Outer(F.Ui());
		Target->SetAccessibleName(TExplicitAccessibleText{ L"B" });
		TModalRetrieval Retrieval(&F.Ui(), TModalRetrieval::TKind::Get);
		const TDesktopBoundary Desktop("modal-pending-accessibility-query");
		const auto Result = SendMessageW(QueryWindow, WM_GETOBJECT, 0, static_cast<LPARAM>(OBJID_CLIENT));
		ComPtr<IAccessible> Fresh;
		CHECK(Result && ObjectFromLresult(Result, IID_IAccessible, 0, reinterpret_cast<void**>(Fresh.GetAddressOf())) == S_OK);
		CHECK(AccessibleComboName(*Raw.Get()) == L"B");
		ComPtr<IUnknown> Pattern;
		CHECK(Raw->GetPatternProvider(Family == 0 ? UIA_ScrollPatternId : Family == 1 ? UIA_ValuePatternId : UIA_GridPatternId, &Pattern) == S_OK);
		VARIANT Self{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		BSTR Name = nullptr;
		CHECK(Msaa->get_accName(Self, &Name) == S_OK);
		SysFreeString(Name);
		{
			TModalCallback Query(WM_GETOBJECT);
			(void)TModalAccess::Peer(*Target)->Read(0);
			(void)TModalAccess::Peer(*Target)->Children(0);
			(void)TModalAccess::Peer(*Target)->Parent(0);
			(void)TModalAccess::Peer(*Target)->Selection(0);
			{
				TModalCallback Forwarded(WM_GETOBJECT);
				(void)NativeAccessibleRaw(*Target);
			}
		}
		CHECK(Trace.Comparisons == Initial && Trace.Count == 0 && Trace.Delivered == 0 && Trace.Baseline == Baseline);
		CHECK(A::PendingCommands(*Target) == Pending && A::InputGeneration(*Target) == Generation);
		CHECK(GetFocus() == LocalFocus && GetActiveWindow() == LocalActive && GetCapture() == Capture);
		CHECK(Client.Events().empty() && Desktop.Unchanged());
		{
			TModalCallback Completion(WM_APP);
		}
		CHECK(Trace.Count == 1 && Trace.Delivered == 1 && Trace.Changes[0].Old == L'A' && Trace.Changes[0].New == L'B');
		TModalAccess::Checkpoint(F.Ui());
		CHECK(Trace.Count == 1);
	}
	Client.Wait(
		[&](const auto& E)
		{
			return std::any_of(E.begin(), E.end(),
				[&](const auto& V)
				{
					return V.Id == UIA_NamePropertyId && V.Runtime == Client.RootRuntime;
				});
		});
	Client.Close();
	// The provider raised one name change. UIA can relay that same
	// change on multiple callback threads for one subscription.
	auto Names = Client.Events();
	std::erase_if(Names,
		[&](const auto& E)
		{
			return E.Id != UIA_NamePropertyId || E.Runtime != Client.RootRuntime;
		});
	for (const auto& E : Names)
		CHECK(E.Text == L"B");
	CHECK(AccessibleClientSequenceMatches(
		Names, UIA_AutomationPropertyChangedEventId, { { UIA_NamePropertyId, Client.RootRuntime } }, true, TAccessibleClientEvent::TKind::Property));
	CHECK(Trace.Count == 1 && Trace.Delivered == 1 && !F.App().GetLastException());
	std::printf("ACCESSIBILITY_MODAL_QUERY family=%u pending_before_query=1 baseline_retained=1 no_flush=1 later_once=1\n", Family);
}

void ModalPublicationNativeRetirement()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using Microsoft::WRL::ComPtr;
	TNativeFixtureLease<TModalNativeFixtureTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetItems(std::array<std::wstring_view, 2>{ L"old one", L"old two" }, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	ComPtr<IRawElementProviderFragment> Fragment, Item;
	CHECK(Raw.As(&Fragment) == S_OK);
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Item) == S_OK && Item);
	ComPtr<IRawElementProviderSimple> ItemRaw;
	CHECK(Item.As(&ItemRaw) == S_OK);
	const auto Obtained = ObtainListFragments(Raw);
	const auto PartSpan = Detail::TListBoxAccessibilityAccess::Parts(List);
	const std::vector<TAccessiblePartId> Parts(PartSpan.begin(), PartSpan.end());
	TAccessibilityEventClient Client(List.GetHandle());
	CHECK(Client.Code == S_OK);
	auto Dialog = RetirementDialog(F.Ui(), Root);
	TModalPublicationActor Actor;
	Actor.Attach(*Dialog);
	TAccessiblePublicationTrace Trace(List.GetHandle());
	const auto Count = [&](std::string_view Name, TAccessiblePartId Part = 0)
	{
		return std::count_if(Trace.Entries().begin(), Trace.Entries().end(),
			[&](const auto& O)
			{
				return std::string_view(O.Event) == Name && O.Part == Part;
			});
	};
	Actor.Call = [&]
	{
		if (Actor.Calls == 1)
		{
			List.SetItems({});
			VARIANT V{};
			CHECK(ItemRaw->GetPropertyValue(UIA_NamePropertyId, &V) == UIA_E_ELEMENTNOTAVAILABLE);
			VariantClear(&V);
			for (auto P : Parts)
				CHECK(Count("disconnect", P) == 0);
			Actor.Post();
		}
		else
		{
			CHECK(Actor.Calls == 2 && Count("structure-raise") == 1);
			A::Drain();
			for (auto P : Parts)
				CHECK(Count("disconnect", P) == 0);
			Dialog->FinishModal(TModalResult::Accepted);
		}
	};
	{
		Detail::TAccessiblePublicationBatch Outer(F.Ui());
		Actor.Post();
		CHECK(Dialog->ShowModal(Root, SW_HIDE) == TModalResult::Accepted);
		Actor.CheckError();
		for (auto P : Parts)
			CHECK(Count("disconnect", P) == 0);
	}
	for (auto P : Parts)
		CHECK(Count("disconnect", P) == 1);
	CHECK(Count("structure-raise") == 1 && !F.App().GetLastException());
}

void ModalPublicationExceptionalPaths()
{
	for (unsigned Kind = 0; Kind < 7; ++Kind)
	{
		TModalPublicationFixture F(Kind == 6 ? "modal publication loop failure" : "");
		auto Dialog = RetirementDialog(F.Lease.Ui(), F.Root);
		const TComponentRef<TForm> Owner(F.Root), Self(*Dialog);
		auto& Button = Dialog->Create<TButton>();
		Button.Parent = Dialog.get();
		Button.Caption = L"Fail";
		if (Kind == 6)
			Button.GetOnClick().BindRuntime(*Dialog,
				[&](TComponent&)
				{
					throw std::runtime_error("modal publication loop failure");
				});
		TModalPublicationActor Actor;
		Actor.Attach(*Dialog);
		Actor.Call = [&]
		{
			F.Set(L"B");
			if (Kind == 0)
				Detail::TFormAccess::AbortModal(*Dialog);
			else if (Kind == 1)
				PostQuitMessage(0x7D3);
			else if (Kind == 2)
				F.Root.RecreateHandle();
			else if (Kind == 3)
				Dialog->ReleaseHandle();
			else if (Kind == 4)
				F.Lease.Host().reset();
			else if (Kind == 5)
				Dialog.reset();
			else
				NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
		};
		{
			Detail::TAccessiblePublicationBatch Outer(F.Lease.Ui());
			Actor.Post();
			CHECK(Dialog->ShowModal(F.Root, SW_HIDE) == TModalResult::Aborted);
			Actor.CheckError();
			if (Kind != 4)
				F.Expect({ { L"A", L"B" } });
		}
		if (Kind == 1)
		{
			MSG Quit{};
			const auto Found = PeekMessageW(&Quit, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE);
			std::printf("ACCESSIBILITY_MODAL_QUIT kind=%u found=%d message=%u wparam=%llu lparam=%lld expected=%u\n", Kind, Found, Quit.message,
				static_cast<unsigned long long>(Quit.wParam), static_cast<long long>(Quit.lParam), 0x7D3);
			CHECK(Found && Quit.wParam == 0x7D3);
		}
		CHECK((Kind == 4) == !Owner && (Kind == 5) == !Self);
		if (Self)
			CHECK(!Self.Get()->HandleAllocated());
		if (Owner)
			CHECK(Detail::TFormTestAccess::Counts(*Owner.Get()).ModalFrames == 0);
		if (Kind == 6)
			CHECK(F.Lease.App().GetLastException());
		else
			CHECK(!F.Lease.App().GetLastException());
	}
}

void AccessibilityModalPublication()
{
	const auto Case = [](const char* Name, auto Function)
	{
		Run(Name, Function);
		if (Failures)
			throw TScenarioFailure{};
	};
	Case("modal entry and completion", ModalPublicationEntryAndTurns);
	Case("modal reentrant scope ownership", ModalPublicationScopeOwnership);
	Case("modal native edit query",
		[]
		{
			ModalPublicationPendingQueries<0>();
		});
	Case("modal callback failure and recovery", ModalPublicationExceptionalPaths);
	Case("modal native retirement", ModalPublicationNativeRetirement);
}
