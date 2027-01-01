struct TAccessibleListSourceFixtureTag
{
};

auto ObtainListFragments(const Microsoft::WRL::ComPtr<IRawElementProviderSimple>& Root)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IRawElementProviderFragment> Parent, Item;
	CHECK(Root.As(&Parent) == S_OK);
	CHECK(Parent->Navigate(NavigateDirection_FirstChild, &Item) == S_OK);
	std::vector<ComPtr<IRawElementProviderFragment>> Result;
	while (Item)
	{
		Result.push_back(std::move(Item));
		CHECK(Result.back()->Navigate(NavigateDirection_NextSibling, &Item) == S_OK);
	}
	return Result;
}

std::vector<LONG> AccessibleItemRuntime(IRawElementProviderFragment& Item)
{
	SAFEARRAY* Array = nullptr;
	const auto Code = Item.GetRuntimeId(&Array);
	if (Code != S_OK || !Array)
		std::printf("ACCESSIBILITY_ITEM_RUNTIME_FAILURE hr=%08lx array=%p%c", static_cast<unsigned long>(Code), static_cast<void*>(Array), 10);
	CHECK(Code == S_OK && Array);
	if (Code != S_OK || !Array)
		throw std::runtime_error("Accessible item runtime ID missing.");

	struct TArray
	{
		SAFEARRAY* Value;

		~TArray()
		{
			CHECK(SafeArrayDestroy(Value) == S_OK);
		}
	} Owned{ Array };

	LONG Low = 0, High = 0;
	CHECK(SafeArrayGetLBound(Array, 1, &Low) == S_OK && SafeArrayGetUBound(Array, 1, &High) == S_OK);
	std::vector<LONG> Result;
	for (LONG I = Low; I <= High; ++I)
	{
		LONG Value = 0;
		CHECK(SafeArrayGetElement(Array, &I, &Value) == S_OK);
		Result.push_back(Value);
	}
	return Result;
}

struct TAccessibleListFragmentFixtureTag
{
};

struct TAccessibleListLifecycle
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static HWND Window = nullptr;
	inline static std::uint64_t Presentation = 0;
	inline static unsigned RealItems = 0, RealRoots = 0, ReleasedItems = 0, ReleasedRoots = 0, Notifications = 0, WindowEnds = 0, WindowDepth = 0;
	inline static bool Valid = true, Completed = false;

	TAccessibleListLifecycle()
	{
		Previous = A::Observe(Write);
	}

	~TAccessibleListLifecycle()
	{
		A::Observe(Previous);
		Window = nullptr;
	}

	static void Watch(TListBox& C)
	{
		Window = C.GetHandle();
		Presentation = A::Presentation(C);
		RealItems = RealRoots = ReleasedItems = ReleasedRoots = Notifications = WindowEnds = WindowDepth = 0;
		Valid = true;
		Completed = false;
	}

	static void Term(bool Value, const char* Rule, const A::TObservation& O) noexcept
	{
		if (!Value)
			std::printf(
				"ACCESSIBILITY_LIST_LIFETIME_TERM rule=%s event=%s part=%llu notifications=%u window_depth=%u window_ends=%u completed=%d hr=%08lx valid_window=%d result=%lld\n",
				Rule, O.Event, static_cast<unsigned long long>(O.Part), Notifications, WindowDepth, WindowEnds, Completed,
				static_cast<unsigned long>(O.Code), O.WindowValid, static_cast<long long>(O.Result));
		Valid = Valid && Value;
	}

	static void Write(const A::TObservation& O) noexcept
	{
		const std::string_view Event(O.Event);
		if (O.Window == Window)
		{
			if (Event == "window-disconnect-begin")
			{
				++WindowDepth;
			}
			if (Event == "destroy-notify")
			{
				++Notifications;
				Term(WindowDepth && !WindowEnds && !Completed && Notifications == 1 && O.WindowValid && O.Result == 0, "notification-phase", O);
			}
			if (Event == "window-disconnect-end")
			{
				Term(WindowDepth != 0, "balanced-window-scope", O);
				if (WindowDepth && !--WindowDepth)
					++WindowEnds;
			}
			if (O.Presentation == Presentation)
			{
				if (Event == "disconnect-begin")
					Term(!WindowEnds && !Completed, "no-outbound-after-window-end", O);
				if (Event == "disconnect")
				{
					Term(!WindowEnds && !Completed && O.Code == S_OK, "real-call-result", O);
					if (O.Part)
					{
						++RealItems;
						Term(Notifications == 0, "fragment-before-null", O);
					}
					else
					{
						++RealRoots;
						if (WindowDepth)
							Term(Notifications == 1, "root-after-null", O);
					}
				}
				if (Event == "destroyed-fragment-release")
				{
					++ReleasedItems;
					Term(Notifications == 1 && WindowEnds >= 1 && O.Part != 0, "completed-fragment-release", O);
					Completed = true;
				}
				if (Event == "destroyed-root-release")
				{
					++ReleasedRoots;
					Term(Notifications == 1 && WindowEnds >= 1 && O.Part == 0, "completed-root-release", O);
					Completed = true;
				}
			}
		}
		if (Previous)
			Previous(O);
	}
};

struct TAccessibleListDestroyQuery
{
	TListBox& List;
	HWND Window;
	bool Fired = false;

	explicit TAccessibleListDestroyQuery(TListBox& C)
		: List(C)
		, Window(C.GetHandle())
	{
		CHECK(SetWindowSubclass(Window, Callback, 0x7D2, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TAccessibleListDestroyQuery()
	{
		if (List.GetHandle() == Window)
			CHECK(RemoveWindowSubclass(Window, Callback, 0x7D2));
	}

	static LRESULT CALLBACK Callback(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR, DWORD_PTR Data)
	{
		auto& Self = *reinterpret_cast<TAccessibleListDestroyQuery*>(Data);
		if (M == LB_GETITEMRECT && !Self.Fired)
		{
			Self.Fired = true;
			Self.List.ReleaseHandle();
			return LB_ERR;
		}
		return DefSubclassProc(W, M, A, B);
	}
};

void AccessibilityListFragments()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleListFragmentFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	const std::array<std::wstring_view, 3> Labels{ L"duplicate", L"duplicate", L"&literal" };
	List.SetItems(Labels, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	ComPtr<IRawElementProviderFragment> Tree;
	CHECK(Raw.As(&Tree) == S_OK && Tree);
	if (!Tree)
		return;
	const auto First = [&](IRawElementProviderFragment& Parent)
	{
		ComPtr<IRawElementProviderFragment> Item;
		const auto Code = Parent.Navigate(NavigateDirection_FirstChild, &Item);
		CHECK(Code == S_OK && Item);
		if (Code != S_OK || !Item)
			throw std::runtime_error("Accessible first list item missing.");
		return Item;
	};
	auto Item = First(*Tree.Get());
	const auto Runtime = AccessibleItemRuntime(*Item.Get());
	CHECK(Item->SetFocus() == UIA_E_INVALIDOPERATION);
	TAccessibleListLifecycle Lifecycle;
	TAccessibleListLifecycle::Watch(List);
	CHECK(Runtime.size() == 5 && Runtime[0] == UiaAppendRuntimeId);
	auto Same = First(*Tree.Get());
	CHECK(Same.Get() == Item.Get());
	ComPtr<IRawElementProviderFragment> Next, Back, Parent;
	CHECK(Item->Navigate(NavigateDirection_NextSibling, &Next) == S_OK && Next && Next.Get() != Item.Get());
	if (!Next)
		throw std::runtime_error("Accessible next list item missing.");
	CHECK(Next->Navigate(NavigateDirection_PreviousSibling, &Back) == S_OK && Back.Get() == Item.Get());
	CHECK(Item->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent.Get() == Tree.Get());
	ComPtr<IRawElementProviderFragmentRoot> RootTree, ItemRoot;
	CHECK(Raw.As(&RootTree) == S_OK && RootTree);
	CHECK(Item.As(&ItemRoot) == E_NOINTERFACE && !ItemRoot);
	CHECK(Item->get_FragmentRoot(&ItemRoot) == S_OK && ItemRoot.Get() == RootTree.Get());
	ComPtr<IRawElementProviderSimple> ItemRaw;
	CHECK(Item.As(&ItemRaw) == S_OK && ItemRaw);
	if (!ItemRaw)
		return;
	ComPtr<IRawElementProviderSimple> Host;
	CHECK(ItemRaw->get_HostRawElementProvider(&Host) == S_OK && !Host);
	VARIANT Value{};
	CHECK(ItemRaw->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Value) == S_OK && Value.vt == VT_I4 && Value.lVal == 0);
	VariantClear(&Value);
	CHECK(ItemRaw->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK && Value.vt == VT_BSTR &&
		std::wstring_view(Value.bstrVal, SysStringLen(Value.bstrVal)) == L"duplicate");
	VariantClear(&Value);
	UiaRect Bounds{};
	CHECK(Item->get_BoundingRectangle(&Bounds) == S_OK && Bounds.left == 0 && Bounds.top == 0 && Bounds.width == 0 && Bounds.height == 0);
	const auto Focus = GetFocus();
	const TDesktopBoundary Desktop("native-list-query");
	List.SetSelectedIndex(1);
	List.SetItems(Labels, 2);
	CHECK(First(*Tree.Get()).Get() == Item.Get() && AccessibleItemRuntime(*Item.Get()) == Runtime);
	TAccessibilityDiagnosticClient Client(List.GetHandle());
	Client.Phase(1);
	CHECK(Client.Code == S_OK);
	Client.Phase(9);
	CHECK(Client.Code == S_OK && Client.Name == L"duplicate");
	const std::array<std::wstring_view, 2> Replacement{ L"replacement", L"&literal" };
	List.SetItems(Replacement);
	A::Drain();
	CHECK(TAccessibleListLifecycle::RealItems >= 2 && TAccessibleListLifecycle::Valid && TAccessibleListLifecycle::ReleasedItems == 0 &&
		TAccessibleListLifecycle::Notifications == 0);
	CHECK(ItemRaw->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Value);
	CHECK(Item->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent.Get() == Tree.Get());
	CHECK(ItemRaw->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Value) == S_OK && Value.vt == VT_I4 && Value.lVal == 0);
	VariantClear(&Value);
	CHECK(Item->Navigate(NavigateDirection_NextSibling, &Parent) == UIA_E_ELEMENTNOTAVAILABLE && !Parent);
	ComPtr<IRawElementProviderFragmentRoot> RetiredRoot;
	CHECK(Item->get_FragmentRoot(&RetiredRoot) == S_OK && RetiredRoot.Get() == RootTree.Get());
	CHECK(Item->get_BoundingRectangle(&Bounds) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(AccessibleItemRuntime(*Item.Get()) == Runtime);
	Client.Phase(10);
	CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
	auto Fresh = First(*Tree.Get());
	CHECK(AccessibleItemRuntime(*Fresh.Get()) != Runtime);
	const auto FreshRuntime = AccessibleItemRuntime(*Fresh.Get());
	const auto SameWindow = List.GetHandle();
	Detail::TAccessibilityAccess::Retire(List);
	auto SameRaw = NativeAccessibleRaw(List);
	ComPtr<IRawElementProviderFragment> SameTree;
	CHECK(SameRaw.As(&SameTree) == S_OK && SameTree);
	if (!SameTree)
		throw std::runtime_error("Accessible replacement tree missing.");
	auto SameItem = First(*SameTree.Get());
	CHECK(List.GetHandle() == SameWindow && AccessibleItemRuntime(*SameItem.Get()) != FreshRuntime);
	CHECK(Fresh->get_BoundingRectangle(&Bounds) == UIA_E_ELEMENTNOTAVAILABLE);
	List.ReleaseHandle();
	A::Drain();
	ComPtr<IRawElementProviderSimple> FreshRaw;
	CHECK(Fresh.As(&FreshRaw) == S_OK);
	CHECK(FreshRaw->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Value);
	CHECK(AccessibleItemRuntime(*Fresh.Get()) == FreshRuntime);
	List.Realize();
	auto NewRaw = NativeAccessibleRaw(List);
	ComPtr<IRawElementProviderFragment> NewTree;
	CHECK(NewRaw.As(&NewTree) == S_OK);
	auto NewItem = First(*NewTree.Get());
	CHECK(AccessibleItemRuntime(*NewItem.Get()) != FreshRuntime);
	TAccessibleListLifecycle::Watch(List);
	const auto Obtained = ObtainListFragments(NewRaw);
	const auto CapturedParts = Obtained.size();
	CHECK(CapturedParts == List.GetItemCount());
	{
		TAccessibleListDestroyQuery Destroy(List);
		ComPtr<IRawElementProviderSimple> Query;
		CHECK(NewItem.As(&Query) == S_OK && Query);
		if (!Query)
			throw std::runtime_error("Accessible query item missing.");
		CHECK(Query->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Value);
		CHECK(Destroy.Fired && !List.HandleAllocated());
	}
	A::Drain();
	const bool LifetimeValid = TAccessibleListLifecycle::Valid && TAccessibleListLifecycle::Notifications == 1 &&
		TAccessibleListLifecycle::WindowEnds >= 1 && TAccessibleListLifecycle::Completed &&
		TAccessibleListLifecycle::ReleasedItems == CapturedParts && TAccessibleListLifecycle::ReleasedRoots == 1 &&
		TAccessibleListLifecycle::RealItems == CapturedParts && TAccessibleListLifecycle::RealRoots == 1;
	if (!LifetimeValid)
		std::printf(
			"ACCESSIBILITY_LIST_LIFETIME_FAILURE valid=%d notifications=%u released_items=%u captured_parts=%zu released_roots=%u real_items=%u real_roots=%u\n",
			TAccessibleListLifecycle::Valid, TAccessibleListLifecycle::Notifications, TAccessibleListLifecycle::ReleasedItems, CapturedParts,
			TAccessibleListLifecycle::ReleasedRoots, TAccessibleListLifecycle::RealItems, TAccessibleListLifecycle::RealRoots);
	CHECK(LifetimeValid);
	CHECK(GetFocus() == Focus);
	CHECK(!Fixture.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_FRAGMENT_LIFETIME live_real_disconnect=1 captured_root=1 destroyed_root_fact=1 distinct_fragment_release=1 fragments_before_null=1 root_after_null=1 no_outbound_after_window_end=1 same_hwnd_replacement=1");
	std::puts(
		"ACCESSIBILITY_LIST_FRAGMENTS real_client=1 source_ids=1 duplicate_identity=1 immutable_runtime=1 windowless_host=1 native_handle_zero=1 navigation=1 selection_stable=1 replacement_stale=1 recreate_stale=1 hidden_bounds=1 queries_focus_quiet=1");
}

struct TAccessibleListSelectionFixtureTag
{
};

struct TAccessibleListScrollTag
{
};

void AccessibilityListScroll()
{
	using Microsoft::WRL::ComPtr;
	TNativeFixtureLease<TAccessibleListScrollTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 80 });
	std::vector<std::wstring> Labels;
	for (unsigned I = 0; I < 50; ++I)
		Labels.push_back(L"item " + std::to_wstring(I));
	std::vector<std::wstring_view> Views;
	for (const auto& S : Labels)
		Views.push_back(S);
	List.SetItems(Views, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const auto Window = List.GetHandle();
	const TDesktopBoundary Desktop("native-list-selection");
	const auto Caret = NativeSendMessage(Window, LB_GETCARETINDEX, 0, 0);
	const auto Pump = []
	{
		MSG M{};
		while (PeekMessageW(&M, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
			DispatchMessageW(&M);
	};
	unsigned Changes = 0;
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	auto Raw = NativeAccessibleRaw(List);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	BOOL Flag = FALSE;
	double Percent = 0, Size = 0;
	CHECK(Scroll->get_VerticallyScrollable(&Flag) == S_OK && Flag);
	CHECK(Scroll->get_HorizontallyScrollable(&Flag) == S_OK && !Flag);
	CHECK(Scroll->get_HorizontalScrollPercent(&Percent) == S_OK && Percent == -1);
	CHECK(Scroll->get_VerticalScrollPercent(&Percent) == S_OK && Percent == 0);
	CHECK(Scroll->get_VerticalViewSize(&Size) == S_OK && Size > 0 && Size < 100);
	CHECK(Scroll->SetScrollPercent(0, 0) == UIA_E_INVALIDOPERATION);
	CHECK(Scroll->SetScrollPercent(-1, std::numeric_limits<double>::quiet_NaN()) == E_INVALIDARG);
	CHECK(Scroll->Scroll(ScrollAmount_SmallIncrement, ScrollAmount_NoAmount) == UIA_E_INVALIDOPERATION);
	CHECK(Scroll->SetScrollPercent(-1, 100) == S_OK && NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == 0);
	Pump();
	const auto Last = NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0);
	CHECK(Last > 0 && Scroll->get_VerticalScrollPercent(&Percent) == S_OK && Percent == 100);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) == S_OK);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == Last);
	ComPtr<IRawElementProviderFragment> Tree, First, End;
	CHECK(Raw.As(&Tree) == S_OK);
	CHECK(Tree->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
	CHECK(Tree->Navigate(NavigateDirection_LastChild, &End) == S_OK && End);
	ComPtr<IRawElementProviderSimple> FirstRaw, EndRaw;
	CHECK(First.As(&FirstRaw) == S_OK && End.As(&EndRaw) == S_OK);
	auto FirstScroll = NativeAccessiblePattern<IScrollItemProvider>(*FirstRaw.Get(), UIA_ScrollItemPatternId);
	auto EndScroll = NativeAccessiblePattern<IScrollItemProvider>(*EndRaw.Get(), UIA_ScrollItemPatternId);
	CHECK(FirstScroll->ScrollIntoView() == S_OK);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == 0);
	CHECK(EndScroll->ScrollIntoView() == S_OK);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == Last);
	CHECK(Scroll->SetScrollPercent(-1, 0) == S_OK);
	Pump();
	TAccessibilityDiagnosticClient Client(Window);
	Client.Phase(1);
	Client.Phase(9);
	CHECK(Client.Code == S_OK);
	std::wprintf(L"ACCESSIBILITY_LIST_SCROLL_CLIENT_FIRST name=%ls\n", Client.Name.c_str());
	Client.Input = L"item 0";
	Client.Phase(14);
	CHECK(Client.Code == S_OK);
	if (Client.Code != S_OK)
		throw std::runtime_error("Named accessible scroll item missing.");
	Client.Phase(8);
	CHECK(Client.Code == S_OK);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == 1);
	Client.Input = L"item 49";
	Client.Phase(14);
	CHECK(Client.Code == S_OK);
	if (Client.Code != S_OK)
		throw std::runtime_error("Named final accessible scroll item missing.");
	Client.Phase(13);
	CHECK(Client.Code == S_OK);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == Last);
	Client.Input = L"item 0";
	Client.Phase(14);
	CHECK(Client.Code == S_OK);
	if (Client.Code != S_OK)
		throw std::runtime_error("Named first accessible scroll item missing.");
	Client.Phase(13);
	CHECK(Client.Code == S_OK);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == 0);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_LargeIncrement) == S_OK);
	Pump();
	const auto Page = NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0);
	CHECK(Page > 1 && Page < Last);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_LargeDecrement) == S_OK);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == 0);
	CHECK(EndScroll->ScrollIntoView() == S_OK);
	List.SetEnabled(false);
	List.SetEnabled(true);
	Pump();
	CHECK(NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == 0);
	List.SetEnabled(false);
	CHECK(EndScroll->ScrollIntoView() == UIA_E_ELEMENTNOTENABLED);
	List.SetEnabled(true);
	CHECK(Changes == 0 && List.GetCurrentIndex() == 0 && List.GetSelectedIndex() == 0 && NativeSendMessage(Window, LB_GETCARETINDEX, 0, 0) == Caret &&
		Desktop.UnchangedFocus());
	CHECK(EndScroll->ScrollIntoView() == S_OK);
	const std::array<std::wstring_view, 1> Small{ L"small" };
	List.SetItems(Small, 0);
	Pump();
	CHECK(EndScroll->ScrollIntoView() == UIA_E_ELEMENTNOTAVAILABLE && NativeSendMessage(Window, LB_GETTOPINDEX, 0, 0) == 0);
	CHECK(Scroll->get_VerticallyScrollable(&Flag) == S_OK && !Flag);
	CHECK(Scroll->get_VerticalScrollPercent(&Percent) == S_OK && Percent == -1);
	CHECK(Scroll->get_VerticalViewSize(&Size) == S_OK && Size == 100);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) == UIA_E_INVALIDOPERATION);
	CHECK(Scroll->SetScrollPercent(-1, -1) == S_OK);
	List.SetItems({});
	CHECK(Scroll->get_VerticallyScrollable(&Flag) == S_OK && !Flag);
	CHECK(Desktop.UnchangedFocus() && !Fixture.App().GetLastException() && Changes == 0);
	std::puts(
		"ACCESSIBILITY_LIST_SCROLL client=1 native_top=1 endpoints=1 page=1 scroll_item=1 no_selection_or_caret=1 all_fit=1 empty=1 invalid_axis=1 stale_drop=1 enabled_aba=1 focus_quiet=1");
}

struct TAccessibleListScrollFailureTag
{
};

template<bool ApplicationFailure>
struct TAccessibleListFailureTag
{
};
