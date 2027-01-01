template<bool ContentFirst>
struct TAccessiblePageRoutingFixtureTag
{
};

void PumpAccessiblePageCommands()
{
	MSG Message{};
	while (PeekMessageW(&Message, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
		DispatchMessageW(&Message);
}

std::vector<Microsoft::WRL::ComPtr<IRawElementProviderFragment>> AccessiblePageHeaders(IRawElementProviderSimple& Raw)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IRawElementProviderFragment> Root, Pane, Header;
	CHECK(Raw.QueryInterface(IID_PPV_ARGS(&Root)) == S_OK && Root);
	if (!Root)
		throw TScenarioFailure{};
	CHECK(Root->Navigate(NavigateDirection_FirstChild, &Pane) == S_OK && Pane);
	if (!Pane)
		throw TScenarioFailure{};
	CHECK(Pane->Navigate(NavigateDirection_NextSibling, &Header) == S_OK);
	std::vector<ComPtr<IRawElementProviderFragment>> Result;
	while (Header)
	{
		Result.push_back(Header);
		ComPtr<IRawElementProviderFragment> Next;
		CHECK(Header->Navigate(NavigateDirection_NextSibling, &Next) == S_OK);
		Header = std::move(Next);
	}
	return Result;
}

struct TAccessiblePageCommandsFixtureTag
{
};

void AccessibilityPageCommands()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessiblePageCommandsFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Panel = Form.Create<TPanel>();
	Panel.SetParent(&Form);
	auto& Pages = Panel.Create<TPageControl>();
	Pages.SetParent(&Panel);
	Pages.SetGeometry(TChildGeometry{ { 0, 0 }, 250, 180 });
	auto& First = Pages.AddPage(L"First");
	auto& Disabled = Pages.AddPage(L"Disabled");
	auto& Third = Pages.AddPage(L"Third");
	Disabled.SetEnabled(false);
	Pages.SetActivePage(TComponentRef<TTabSheet>(First));
	unsigned Attempts = 0;
	bool Permit = true;
	Pages.GetOnPageChanging().BindRuntime(Form,
		[&](TComponent& Sender, bool& Allow)
		{
			CHECK(A::ComDepth() == 0 && &Sender == &Pages && Allow);
			++Attempts;
			Allow = Permit;
		});
	unsigned Changes = 0;
	Pages.GetOnPageChange().BindRuntime(Form,
		[&](TComponent&)
		{
			CHECK(A::ComDepth() == 0);
			++Changes;
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Window = Pages.GetHandle();
	auto Raw = NativeAccessibleRaw(Pages);
	auto Headers = AccessiblePageHeaders(*Raw.Get());
	CHECK(Headers.size() == 3);
	if (Headers.size() != 3)
		throw TScenarioFailure{};
	const auto Pattern = [](IRawElementProviderFragment& Header)
	{
		ComPtr<IRawElementProviderSimple> Value;
		CHECK(Header.QueryInterface(IID_PPV_ARGS(&Value)) == S_OK);
		if (!Value)
			throw TScenarioFailure{};
		return NativeAccessiblePattern<ISelectionItemProvider>(*Value.Get(), UIA_SelectionItemPatternId);
	};
	auto One = Pattern(*Headers[0].Get()), Two = Pattern(*Headers[1].Get()), Three = Pattern(*Headers[2].Get());
	ComPtr<IRawElementProviderSimple> DisabledRaw;
	CHECK(Headers[1].As(&DisabledRaw) == S_OK);
	VARIANT Enabled{};
	CHECK(DisabledRaw->GetPropertyValue(UIA_IsEnabledPropertyId, &Enabled) == S_OK && Enabled.vt == VT_BOOL && Enabled.boolVal == VARIANT_TRUE);
	VariantClear(&Enabled);
	ComPtr<IUnknown> Invoke;
	CHECK(DisabledRaw->GetPatternProvider(UIA_InvokePatternId, &Invoke) == S_OK && !Invoke);
	BOOL Required = FALSE;
	auto Container = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	CHECK(Container->get_IsSelectionRequired(&Required) == S_OK && Required);
	Permit = false;
	CHECK(Two->Select() == S_OK && A::PendingCommands(Pages) == 1);
	PumpAccessiblePageCommands();
	CHECK(Attempts == 1 && Changes == 0 && Pages.GetActivePage().Get() == &First);
	Permit = true;
	{
		TAccessibilityDiagnosticClient Client(Pages.GetHandle());
		Client.DiscoverIdentity(Pages.GetHandle());
		CHECK(Client.Code == S_OK && Client.Framework == L"DCL");
		Client.Input = L"Disabled";
		Client.Phase(14);
		CHECK(Client.Code == S_OK);
		Client.Phase(20);
		CHECK(Client.Code == S_OK);
		PumpAccessiblePageCommands();
	}
	CHECK(Attempts == 2 && Changes == 1 && Pages.GetActivePage().Get() == &Disabled && Pages.GetConfiguredActivePage().Get() == &First);
	CHECK(Two->Select() == S_OK && Two->AddToSelection() == S_OK && Two->RemoveFromSelection() == UIA_E_INVALIDOPERATION);
	PumpAccessiblePageCommands();
	CHECK(Changes == 1 && Attempts == 2 && A::PendingCommands(Pages) == 0);
	auto Content = NativeAccessibleRaw(Disabled);
	CHECK(Content->GetPropertyValue(UIA_IsEnabledPropertyId, &Enabled) == S_OK && Enabled.vt == VT_BOOL && Enabled.boolVal == VARIANT_FALSE);
	VariantClear(&Enabled);
	Pages.SetActivePage(TComponentRef<TTabSheet>(First));
	CHECK(Changes == 1);
	ComPtr<IAccessible> Legacy;
	CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(Pages, IID_PPV_ARGS(&Legacy)) == S_OK);
	VARIANT Id{};
	Id.vt = VT_I4;
	Id.lVal = 3;
	ComPtr<IDispatch> Item;
	CHECK(Legacy->get_accChild(Id, &Item) == S_OK && Item);
	ComPtr<IAccessible> LegacyHeader;
	CHECK(Item.As(&LegacyHeader) == S_OK);
	if (!LegacyHeader)
		throw TScenarioFailure{};
	VARIANT Self{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	CHECK(LegacyHeader->accDoDefaultAction(Self) == S_OK);
	PumpAccessiblePageCommands();
	CHECK(Attempts == 3 && Changes == 2 && Pages.GetActivePage().Get() == &Disabled && Pages.GetConfiguredActivePage().Get() == &First);
	Pages.SetEnabled(false);
	CHECK(One->Select() == UIA_E_ELEMENTNOTENABLED && LegacyHeader->accDoDefaultAction(Self) == UIA_E_ELEMENTNOTENABLED &&
		A::PendingCommands(Pages) == 0);
	Pages.SetEnabled(true);
	Panel.SetEnabled(false);
	CHECK(One->Select() == UIA_E_ELEMENTNOTENABLED && LegacyHeader->accDoDefaultAction(Self) == UIA_E_ELEMENTNOTENABLED &&
		A::PendingCommands(Pages) == 0);
	Panel.SetEnabled(true);
	CHECK(Changes == 2 && Attempts == 3);
	CHECK(Three->Select() == S_OK && A::PendingCommands(Pages) == 1);
	Pages.ReorderControls(std::array{ TComponentRef<TControl>(Third), TComponentRef<TControl>(First), TComponentRef<TControl>(Disabled) });
	PumpAccessiblePageCommands();
	CHECK(Changes == 2 && Attempts == 3 && Pages.GetActivePage().Get() == &Disabled);
	CHECK(Three->Select() == S_OK && A::PendingCommands(Pages) == 1);
	Pages.ErasePage(Third);
	PumpAccessiblePageCommands();
	CHECK(Changes == 2 && Attempts == 3 && Pages.GetHandle() == Window && A::PendingCommands(Pages) == 0);
	CHECK(Three->Select() == UIA_E_ELEMENTNOTAVAILABLE);
	First.TabVisible = false;
	CHECK(AccessiblePageHeaders(*Raw.Get()).size() == 1 && One->Select() == UIA_E_ELEMENTNOTAVAILABLE);
	First.TabVisible = true;
	CHECK(AccessiblePageHeaders(*Raw.Get()).size() == 2 && One->Select() == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(!Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_PAGES_COMMANDS disabled_sheet_header=1 content_disabled=1 uia_mta_select=1 msaa_default=1 veto_once=1 callback_once=1 configured_unchanged=1 selection_required=1 disabled_strip_ancestor=1 queued_reorder_delete_quiet=1 no_invoke=1");
}

struct TAccessiblePageScrollFixtureTag
{
};

struct TAccessiblePageScrollWrites
{
	unsigned Count = 0;

	explicit TAccessiblePageScrollWrites(HWND Window)
		: Window_(Window)
	{
		CHECK(SetWindowSubclass(Window_, Hook, 476, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TAccessiblePageScrollWrites()
	{
		CHECK(RemoveWindowSubclass(Window_, Hook, 476));
	}

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		if (Message == WM_HSCROLL)
			++reinterpret_cast<TAccessiblePageScrollWrites*>(Data)->Count;
		return DefSubclassProc(Window, Message, W, L);
	}

	HWND Window_;
};

template<unsigned Case>
struct TAccessiblePageClaimTag
{
};

struct TAccessiblePageGetterTag
{
};

struct TAccessiblePageAcceptedEditTag
{
};

struct TAccessiblePageGetterHook
{
	HWND Window;
	UINT Message;
	std::function<void()> After;
	bool Installed = true;

	TAccessiblePageGetterHook(HWND Value, UINT Watched, std::function<void()> Action)
		: Window(Value)
		, Message(Watched)
		, After(std::move(Action))
	{
		CHECK(SetWindowSubclass(Window, Hook, 477, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TAccessiblePageGetterHook()
	{
		if (Installed)
			CHECK(RemoveWindowSubclass(Window, Hook, 477));
	}

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& State = *reinterpret_cast<TAccessiblePageGetterHook*>(Data);
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_NCDESTROY)
		{
			RemoveWindowSubclass(Window, Hook, Id);
			State.Installed = false;
		}
		if (Message == State.Message && State.After)
		{
			auto Action = std::exchange(State.After, {});
			Action();
		}
		return Result;
	}
};

struct TAccessiblePageQueuedClaimsTag
{
};
