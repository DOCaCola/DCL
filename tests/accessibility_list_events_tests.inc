struct TAccessibleGetObjectForwardingTrace
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleGetObjectForwardingTrace* Active = nullptr;
	A::TObserver Previous = nullptr;
	HWND Window = nullptr, Root = nullptr;
	unsigned Requests = 0, Forwarded = 0, NonRootRequests = 0, NonRootForwarded = 0, SystemDefaults = 0;

	TAccessibleGetObjectForwardingTrace(HWND W, HWND R)
		: Window(W)
		, Root(R)
	{
		Active = this;
		Previous = A::Observe(Observe);
	}

	~TAccessibleGetObjectForwardingTrace()
	{
		A::Observe(Previous);
		Active = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Active;
		if (O.Window == S.Window || O.Window == S.Root)
		{
			const auto Object = static_cast<DWORD>(O.Object);
			if (Object != static_cast<DWORD>(OBJID_CLIENT))
			{
				const bool NonRoot = Object != static_cast<DWORD>(UiaRootObjectId);
				if (std::string_view(O.Event) == "request" && O.Ready)
				{
					++S.Requests;
					if (NonRoot)
						++S.NonRootRequests;
				}
				if (std::string_view(O.Event) == "return")
				{
					++S.Forwarded;
					if (NonRoot)
						++S.NonRootForwarded;
					if (!O.Result &&
						(Object == static_cast<DWORD>(OBJID_WINDOW) || Object == static_cast<DWORD>(OBJID_TITLEBAR) ||
							Object == static_cast<DWORD>(OBJID_VSCROLL)))
						++S.SystemDefaults;
				}
			}
		}
		if (S.Previous)
			S.Previous(O);
	}
};

struct TAccessibleListEventsTag
{
};

void AccessibilityListSubscribedEvents()
{
	using Emitted = TAccessibleMultipleEventTrace;
	TNativeFixtureLease<TAccessibleListEventsTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 40 });
	const std::array<std::wstring_view, 8> Rows{ L"event 0", L"event 1", L"event 2", L"event 3", L"event 4", L"event 5", L"event 6", L"event 7" };
	List.SetItems(Rows, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);

	const auto Focus = GetFocus();
	TAccessibleGetObjectForwardingTrace Forwarding(List.GetHandle(), Root.GetHandle());
	Emitted Trace(List.GetHandle());
	auto Raw = NativeAccessibleRaw(List);
	TAccessibilityEventClient Client(List.GetHandle());
	CHECK(Client.Code == S_OK);
	if (Client.Code != S_OK)
		throw std::runtime_error("Subscribed native List client missing.");
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.size() == 1);
	CHECK(Emitted::Added == 0 && Emitted::Removed == 0 && Emitted::Selected == 0 && Emitted::Structure == 0 && Emitted::Properties == 0);
	unsigned Changes = 0;
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	const auto Has = [](const auto& Events, TAccessibleClientEvent::TKind Kind, int Id)
	{
		return std::any_of(Events.begin(), Events.end(),
			[&](const auto& E)
			{
				return E.Kind == Kind && E.Id == Id;
			});
	};
	List.SetSelectedIndex(1);
	Client.Wait(
		[&](const auto& E)
		{
			return Has(E, TAccessibleClientEvent::TKind::Automation, UIA_SelectionItem_ElementSelectedEventId);
		});
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.size() == 1);
	if (Client.SelectedIds.size() != 1)
		throw std::runtime_error("Selected event identity missing.");
	const auto OldSelected = Client.SelectedIds.front();
	CHECK(Emitted::Selected == 1 && Emitted::Added == 0 && Emitted::Removed == 0 && Emitted::Structure == 0 && Changes == 0);
	List.SetItems({});
	const std::vector<TAccessibleClientExpectedEvent> ClearStructure{ { StructureChangeType_ChildrenInvalidated, Client.RootRuntime } };
	Client.Wait(
		[&](const auto& E)
		{
			return AccessibleClientSequenceMatches(E, UIA_StructureChangedEventId, ClearStructure);
		});
	CHECK(Emitted::Removed == 0 && Emitted::Structure == 1 && Emitted::Selected == 1 && Changes == 0);
	auto Events = Client.Events();
	CHECK(std::all_of(Events.begin(), Events.end(),
		[&](const auto& E)
		{
			return E.Code == S_OK &&
				(E.Kind != TAccessibleClientEvent::TKind::Automation ||
					(E.Id == UIA_SelectionItem_ElementSelectedEventId && E.Runtime == OldSelected));
		}));
	Client.Trace("list-clear");
	const auto PropertiesAfterClear = Emitted::Properties;
	List.SetItems({});
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.empty() && Emitted::Removed == 0 && Emitted::Selected == 1 && Emitted::Structure == 1 &&
		Emitted::Properties == PropertiesAfterClear);
	const std::array<std::wstring_view, 3> Replacement{ L"alpha", L"beta", L"gamma" };
	const std::array Patch{ TPropertyAssignment{ "Items", TStringList(Replacement) }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 1 } } };
	auto Write = TListBox::StaticClass().PrepareEdit(List, Patch);
	Write.Apply();
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedNames == std::vector<std::wstring>{ L"beta" });
	CHECK(Emitted::Structure == 2 && Emitted::Selected == 2 && Emitted::Removed == 0 && Changes == 0);
	List.SetAccessibleName(TExplicitAccessibleText{ L"published list" });
	Client.Wait(
		[&](const auto& E)
		{
			return std::any_of(E.begin(), E.end(),
				[](const auto& V)
				{
					return V.Kind == TAccessibleClientEvent::TKind::Property && V.Id == UIA_NamePropertyId && V.Text == L"published list";
				});
		});
	const auto CheckSystemObject = [&](HWND Window, LONG Object, LONG ExpectedRole)
	{
		Microsoft::WRL::ComPtr<IAccessible> Accessible;
		const auto Code = AccessibleObjectFromWindow(Window, static_cast<DWORD>(Object), IID_PPV_ARGS(&Accessible));
		CHECK(Code == S_OK && Accessible);
		if (!Accessible)
			throw std::runtime_error("Default system accessibility object missing.");
		VARIANT Self{}, Role{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		const auto Read = Accessible->get_accRole(Self, &Role);
		std::printf("ACCESSIBILITY_SYSTEM_OBJECT object=%ld hr=%08lx role_hr=%08lx type=%u role=%ld expected=%ld\n", Object,
			static_cast<unsigned long>(Code), static_cast<unsigned long>(Read), static_cast<unsigned>(Role.vt), Role.lVal, ExpectedRole);
		CHECK(Read == S_OK && Role.vt == VT_I4 && Role.lVal == ExpectedRole);
		VariantClear(&Role);
	};
	CheckSystemObject(Root.GetHandle(), OBJID_WINDOW, ROLE_SYSTEM_WINDOW);
	CheckSystemObject(Root.GetHandle(), OBJID_TITLEBAR, ROLE_SYSTEM_TITLEBAR);
	CheckSystemObject(List.GetHandle(), OBJID_VSCROLL, ROLE_SYSTEM_SCROLLBAR);
	CHECK(Forwarding.Requests == Forwarding.Forwarded && Forwarding.NonRootRequests > 0 &&
		Forwarding.NonRootRequests == Forwarding.NonRootForwarded && Forwarding.SystemDefaults >= 3);
	std::printf("ACCESSIBILITY_GETOBJECT_FORWARDING requests=%u forwarded=%u non_root=%u system_defaults=%u\n", Forwarding.Requests,
		Forwarding.Forwarded, Forwarding.NonRootForwarded, Forwarding.SystemDefaults);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	CHECK(Scroll->SetScrollPercent(-1, 100) == S_OK);
	MSG M{};
	while (PeekMessageW(&M, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
		DispatchMessageW(&M);
	Client.Wait(
		[&](const auto& E)
		{
			return std::any_of(E.begin(), E.end(),
				[](const auto& V)
				{
					return V.Kind == TAccessibleClientEvent::TKind::Property && V.Id == UIA_ScrollVerticalScrollPercentPropertyId &&
						V.Type == VT_R8 && V.Number == 100;
				});
		});
	CHECK(Emitted::Structure == 2 && Emitted::Selected == 2 && Emitted::Removed == 0 && Changes == 0);
	const auto BeforeSize = Emitted::Properties;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 160 });
	Client.Wait(
		[&](const auto& E)
		{
			return std::any_of(E.begin(), E.end(),
				[](const auto& V)
				{
					return V.Kind == TAccessibleClientEvent::TKind::Property && V.Id == UIA_ScrollVerticallyScrollablePropertyId &&
						V.Type == VT_BOOL && V.Number == 0;
				});
		});
	CHECK(Emitted::Properties > BeforeSize && Emitted::Structure == 2 && Emitted::Selected == 2);
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.size() == 1);
	const auto BeforeReorder = Client.SelectedIds;
	const std::array<std::wstring_view, 3> Reordered{ L"gamma", L"beta", L"alpha" };
	List.SetItems(Reordered, 1);
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedNames == std::vector<std::wstring>{ L"beta" } && Client.SelectedIds.size() == 1 &&
		Client.SelectedIds != BeforeReorder);
	CHECK(Emitted::Structure == 3 && Emitted::Selected == 3 && Emitted::Removed == 0 && Changes == 0);
	const std::vector<TAccessibleClientExpectedEvent> Structure(3, ClearStructure.front());
	Client.Wait(
		[&](const auto& E)
		{
			return AccessibleClientSequenceMatches(E, UIA_StructureChangedEventId, Structure);
		});
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(Client.Events(), UIA_StructureChangedEventId, Structure, true) &&
		AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementRemovedFromSelectionEventId, {}, true));
	Events = Client.Events();
	CHECK(std::all_of(Events.begin(), Events.end(),
		[](const auto& E)
		{
			return E.Code == S_OK;
		}));
	const auto ActualFocus = GetFocus();
	const auto Exception = Fixture.App().GetLastException();

	if (Exception)
		try
		{
			std::rethrow_exception(Exception);
		}
		catch (const std::exception& E)
		{
			std::printf("ACCESSIBILITY_LIST_EVENT_EXCEPTION what=[%s]\n", E.what());
		}
		catch (...)
		{
			std::puts("ACCESSIBILITY_LIST_EVENT_EXCEPTION unknown=1");
		}
	CHECK(ActualFocus == Focus && !Exception && Changes == 0);
	std::puts(
		"ACCESSIBILITY_LIST_EVENTS subscribed=1 initial_quiet=1 selected=1 clear_container_structure=1 deleted_member_quiet=1 children_invalidated=1 noop_quiet=1 grouped_edit=1 scroll=1 geometry=1 app_quiet=1 focus_quiet=1");
}
