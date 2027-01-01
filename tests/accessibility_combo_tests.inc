struct TAccessibleComboClosedTag
{
};

Microsoft::WRL::ComPtr<IRawElementProviderSimple> AccessibleComboSelected(ISelectionProvider& Selection)
{
	using Microsoft::WRL::ComPtr;
	SAFEARRAY* Items = nullptr;
	CHECK(Selection.GetSelection(&Items) == S_OK && Items);
	if (!Items)
		throw std::runtime_error("Combo selection array missing.");

	struct TArray
	{
		SAFEARRAY* Value;

		~TArray()
		{
			CHECK(SafeArrayDestroy(Value) == S_OK);
		}
	} Owned{ Items };

	LONG Last = -1;
	CHECK(SafeArrayGetUBound(Items, 1, &Last) == S_OK && Last == 0);
	if (Last != 0)
		throw std::runtime_error("Combo selected item missing.");
	LONG Index = 0;
	IUnknown* Value = nullptr;
	CHECK(SafeArrayGetElement(Items, &Index, &Value) == S_OK && Value);
	ComPtr<IUnknown> Unknown;
	Unknown.Attach(Value);
	ComPtr<IRawElementProviderSimple> Raw;
	CHECK(Unknown.As(&Raw) == S_OK && Raw);
	return Raw;
}

std::wstring AccessibleComboName(IRawElementProviderSimple& Raw)
{
	VARIANT Value{};
	const auto Code = Raw.GetPropertyValue(UIA_NamePropertyId, &Value);
	CHECK(Code == S_OK && Value.vt == VT_BSTR);
	std::wstring Name = Value.vt == VT_BSTR ? std::wstring(Value.bstrVal, SysStringLen(Value.bstrVal)) : L"";
	VariantClear(&Value);
	return Name;
}

template<bool Editable>
void AccessibilityComboClosed()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	using CAccess = Detail::TComboAccessibilityAccess;
	TNativeFixtureLease<TAccessibleComboClosedTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& C = Root.Create<TComboBox>();
	C.Parent = &Root;
	if constexpr (Editable)
		C.SetStyle(TComboBoxStyle::DropDown);
	C.SetGeometry(TChildGeometry{ { 0, 0 }, 180, std::nullopt });
	C.SetAccessibleName(TExplicitAccessibleText{ L"Choice" });
	const std::array<std::wstring_view, 3> Rows{ L"duplicate", L"duplicate", L"tail" };
	C.SetItems(Rows, 1);
	const auto Parts = CAccess::State(C).Parts;
	CHECK(Parts.size() == 6);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Focus = GetFocus();
	auto Raw = NativeAccessibleRaw(C);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	auto Expansion = NativeAccessiblePattern<IExpandCollapseProvider>(*Raw.Get(), UIA_ExpandCollapsePatternId);
	BOOL Required = FALSE, Multiple = TRUE;
	ExpandCollapseState State = ExpandCollapseState_Expanded;
	CHECK(Selection->get_IsSelectionRequired(&Required) == S_OK && Required);
	CHECK(Selection->get_CanSelectMultiple(&Multiple) == S_OK && !Multiple);
	CHECK(Expansion->get_ExpandCollapseState(&State) == S_OK && State == ExpandCollapseState_Collapsed);
	CHECK(Expansion->Collapse() == S_OK && !C.GetDroppedDown());
	ComPtr<IUnknown> ValuePattern;
	CHECK(Raw->GetPatternProvider(UIA_ValuePatternId, &ValuePattern) == S_OK && static_cast<bool>(ValuePattern) == Editable);
	ComPtr<IRawElementProviderFragment> Fragment;
	ComPtr<IRawElementProviderFragmentRoot> FragmentRoot;
	CHECK(Raw.As(&Fragment) == S_OK && Raw.As(&FragmentRoot) == S_OK);
	auto Item = AccessibleComboSelected(*Selection.Get());
	CHECK(AccessibleComboName(*Item.Get()) == L"duplicate");
	VARIANT CanFocus{};
	CHECK(
		Item->GetPropertyValue(UIA_IsKeyboardFocusablePropertyId, &CanFocus) == S_OK && CanFocus.vt == VT_BOOL && CanFocus.boolVal == VARIANT_FALSE);
	VariantClear(&CanFocus);
	auto ItemSelection = NativeAccessiblePattern<ISelectionItemProvider>(*Item.Get(), UIA_SelectionItemPatternId);
	ProviderOptions Options{};
	CHECK(Item->get_ProviderOptions(&Options) == S_OK && (Options & ProviderOptions_ProviderOwnsSetFocus));
	ProviderOptions RootOptions{};
	CHECK(Raw->get_ProviderOptions(&RootOptions) == S_OK && !(RootOptions & ProviderOptions_ProviderOwnsSetFocus));
	{
		TAccessibilityDiagnosticClient Client(C.GetHandle());
		Client.Phase(1);
		CHECK(Client.Code == S_OK && Client.Framework == L"DCL");
		Client.Input = C.GetItem(1);
		Client.Phase(14);
		CHECK(Client.Code == S_OK);
		Client.Phase(20);
		CHECK(Client.Code == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(C.GetCurrentIndex() == 1 && GetFocus() == Focus);
	}
	CHECK(ItemSelection->RemoveFromSelection() == UIA_E_INVALIDOPERATION);
	unsigned Changes = 0;
	C.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	CHECK(ItemSelection->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Changes == 0 && C.GetCurrentIndex() == 1);
	ComPtr<IRawElementProviderFragment> Selected, Parent, Last;
	CHECK(Item.As(&Selected) == S_OK && Selected->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent == Fragment);
	CHECK(Fragment->Navigate(NavigateDirection_LastChild, &Last) == S_OK && Last == Selected);
	ComPtr<IRawElementProviderFragmentRoot> SelectedRoot;
	CHECK(Selected->get_FragmentRoot(&SelectedRoot) == S_OK && SelectedRoot == FragmentRoot);
	const auto Runtime = AccessibleItemRuntime(*Selected.Get());
	CHECK(Runtime.size() == 5 && Runtime[3] == static_cast<LONG>(Parts[4]));
	const auto BeforeIds = Detail::TAccessibilityAccess::NewPartId(C);
	for (unsigned I = 0; I < 4; ++I)
	{
		auto Same = AccessibleComboSelected(*Selection.Get());
		CHECK(Same == Item);
		CHECK(CAccess::State(C).Parts == Parts && C.GetCurrentIndex() == 1);
	}
	CHECK(Detail::TAccessibilityAccess::NewPartId(C) == BeforeIds + 1);
	ComPtr<IRawElementProviderFragment> First;
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
	if (!First)
		throw std::runtime_error("The first Combo child is missing.");
	if constexpr (Editable)
	{
		COMBOBOXINFO Info{ sizeof(Info) };
		CHECK(GetComboBoxInfo(C.GetHandle(), &Info));
		ComPtr<IAccessible> ComboLegacy;
		TAccessiblePublicationTrace Transport(
			C.GetHandle(), nullptr,
			+[](const auto& O) noexcept
			{
				const std::string_view Event = O.Event;
				return Event == "request" || Event == "create" || Event == "return" || Event == "setup-failure";
			});
		const auto ComboTransport = AccessibleObjectFromWindow(C.GetHandle(), static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&ComboLegacy));
		std::printf("ACCESSIBILITY_TRANSPORT_COMBO hwnd=%p hr=%08lx object=%p%c", C.GetHandle(), static_cast<unsigned long>(ComboTransport),
			ComboLegacy.Get(), 10);
		std::printf("ACCESSIBILITY_TRANSPORT_COMBO_STATE valid=%d allocated=%d app_exception=%d deferred_failure=%d",
			IsWindow(C.GetHandle()) != FALSE, C.HandleAllocated(), bool(Fixture.App().GetLastException()),
			bool(Fixture.App().GetLastDeferredFailure()));
		std::fputc(10, stdout);
		for (const auto& O : Transport.Entries())
			std::printf(
				"ACCESSIBILITY_TRANSPORT_COMBO_SERVER event=%s window=%p ready=%d object=%ld result=%lld hr=%08lx canonical=%p accessible=%p domain=%llu thread=%lu depth=%u sync=%lu%c",
				O.Event, O.Window, O.Ready, O.Object, static_cast<long long>(O.Result), static_cast<unsigned long>(O.Code), O.Canonical, O.Accessible,
				static_cast<unsigned long long>(O.Presentation), O.Thread, O.Depth, O.Sync, 10);
		CHECK(ComboTransport == S_OK && ComboLegacy);
		ComPtr<IAccessible> EditLegacy;
		CHECK(AccessibleObjectFromWindow(Info.hwndItem, static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&EditLegacy)) == S_OK && EditLegacy);
		ComPtr<IRawElementProviderSimple> EditRaw;
		CHECK(First.As(&EditRaw) == S_OK && EditRaw);
		if (!EditRaw)
			throw std::runtime_error("The owned Combo edit provider is missing.");
		ComPtr<IRawElementProviderFragment> Edit;
		CHECK(EditRaw.As(&Edit) == S_OK && Edit == First);
		ComPtr<IRawElementProviderSimple> Host;
		CHECK(EditRaw->get_HostRawElementProvider(&Host) == S_OK && Host);
		VARIANT Native{};
		CHECK(EditRaw->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Native) == S_OK && Native.vt == VT_I4 &&
			Native.lVal == HandleToLong(Info.hwndItem));
		VariantClear(&Native);
		ComPtr<IRawElementProviderFragmentRoot> EditRoot;
		CHECK(Edit->get_FragmentRoot(&EditRoot) == S_OK && EditRoot == FragmentRoot);
		auto Value = NativeAccessiblePattern<IValueProvider>(*Raw.Get(), UIA_ValuePatternId);
		C.SetEditSelection({ 0, 9 });
		NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"draft"));
		BSTR Text = nullptr;
		CHECK(Value->get_Value(&Text) == S_OK && std::wstring_view(Text, SysStringLen(Text)) == L"draft");
		SysFreeString(Text);
		CHECK(C.GetText() == L"duplicate" && C.GetSelectedIndex() == 1 && !C.GetCurrentIndex());
		VARIANT Old{};
		CHECK(Item->GetPropertyValue(UIA_NamePropertyId, &Old) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Old);
		CHECK(Value->SetValue(L"committed") == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(C.GetEditText() == L"committed" && !C.GetCurrentIndex());
		C.SetSelectedIndex(2);
		TAccessibleClientShutdown Shutdown;
		{
			TAccessibilityDiagnosticClient Client(C.GetHandle(), &Shutdown);
			Client.Phase(1);
			CHECK(Client.Code == S_OK && Client.Framework == L"DCL");
			Client.Phase(5);
			CHECK(Client.Code == S_OK && Client.TextValue == L"tail");
			Client.Discover(Info.hwndItem);
			CHECK(Client.Code == S_OK && Client.Framework == L"DCL");
			Client.Phase(5);
			CHECK(Client.Code == S_OK && Client.TextValue == L"tail");
			Client.Discover(C.GetHandle());
			CHECK(Client.Code == S_OK && Client.Framework == L"DCL");
			Client.Phase(19);
			CHECK(Client.Code == S_OK && Client.ChildNames == std::vector<std::wstring>({ L"", L"Open", L"tail" }));
			CHECK(Client.ChildRoles == std::vector<LONG>({ UIA_EditControlTypeId, UIA_ButtonControlTypeId, UIA_ListItemControlTypeId }));
			CHECK(Client.ChildWindows == std::vector<LONG>({ HandleToLong(Info.hwndItem), 0, 0 }));
			CHECK(Client.ChildFrameworks == std::vector<std::wstring>({ L"DCL", L"DCL", L"DCL" }));
			Client.Input = L"tail";
			Client.Phase(14);
			CHECK(Client.Code == S_OK && !Client.ItemRuntime.empty());
			C.SetText(L"unmatched");
			Client.Phase(10);
			CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
		}
		CHECK(Shutdown.Joined && Shutdown.ComUninitialized);
		const auto EditorLease = CAccess::State(C).Editor;
		C.ReleaseHandle();
		CHECK(EditorLease->Lifetime->DestroyNotificationCompleted.load());
		VARIANT OldEdit{};
		CHECK(EditRaw->GetPropertyValue(UIA_NamePropertyId, &OldEdit) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&OldEdit);
		CHECK(EditRaw->get_HostRawElementProvider(&Host) == UIA_E_ELEMENTNOTAVAILABLE && !Host);
	}
	else
	{
		C.SetSelectedIndex(2);
		VARIANT Old{};
		CHECK(Item->GetPropertyValue(UIA_NamePropertyId, &Old) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Old);
		auto Current = AccessibleComboSelected(*Selection.Get());
		CHECK(AccessibleComboName(*Current.Get()) == L"tail");
		C.SetItems({});
		SAFEARRAY* Empty = nullptr;
		CHECK(Selection->GetSelection(&Empty) == S_OK && Empty);
		LONG LastIndex = 0;
		CHECK(SafeArrayGetUBound(Empty, 1, &LastIndex) == S_OK && LastIndex == -1);
		SafeArrayDestroy(Empty);
		CHECK(Selection->get_IsSelectionRequired(&Required) == S_OK && Required);
	}
	CHECK(GetFocus() == Focus && !Fixture.App().GetLastException());
	std::printf(
		"ACCESSIBILITY_COMBO_CLOSED editable=%d required=1 current_selection=1 navigation=1 edit_hwnd=1 no_popup=1 quiet_ids=1 retirement=1 mta=%d\n",
		Editable, Editable);
}

struct TAccessibleComboCurrentClaimTag
{
};

struct TComboReadRecreation
{
	TComboBox& Combo;
	HWND Window;
	bool Fired = false;
	std::exception_ptr Error;
	static constexpr UINT_PTR Id = 0x7B10;

	explicit TComboReadRecreation(TComboBox& C)
		: Combo(C)
		, Window(C.GetHandle())
	{
		CHECK(SetWindowSubclass(Window, Procedure, Id, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TComboReadRecreation()
	{
		if (!Fired)
			CHECK(RemoveWindowSubclass(Window, Procedure, Id));
	}

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TComboReadRecreation*>(Data);
		if (Message == CB_GETDROPPEDSTATE)
		{
			CHECK(RemoveWindowSubclass(Window, Procedure, Id));
			S.Fired = true;
			try
			{
				S.Combo.ReleaseHandle();
				S.Combo.Realize();
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
			return FALSE;
		}
		return DefSubclassProc(Window, Message, W, L);
	}
};

struct TAccessibleComboReadRecreationTag
{
};

void AccessibilityComboReadRecreation()
{
	using A = Detail::TComboAccessibilityAccess;
	TNativeFixtureLease<TAccessibleComboReadRecreationTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& C = Root.Create<TComboBox>();
	C.Parent = &Root;
	C.SetItems(std::array<std::wstring_view, 2>{ L"A", L"B" }, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(C);
	const auto Popup = A::State(C).Popup;
	const auto Parts = A::State(C).Parts;
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Focus = GetFocus();
	{
		TComboReadRecreation Actor(C);
		VARIANT Value{};
		CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Value);
		CHECK(Actor.Fired && !Actor.Error);
		if (Actor.Error)
			std::rethrow_exception(Actor.Error);
	}
	CHECK(C.HandleAllocated() && Popup && Popup->Lifetime->DestroyNotificationCompleted.load());
	CHECK(A::State(C).Popup && A::State(C).Popup != Popup && A::State(C).Parts == Parts);
	auto Current = NativeAccessibleRaw(C);
	CHECK(Current && Current != Raw);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Current.Get(), UIA_SelectionPatternId);
	CHECK(AccessibleComboName(*AccessibleComboSelected(*Selection.Get()).Get()) == L"A");
	CHECK(GetFocus() == Focus && !Fixture.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_COMBO_READ_RECREATION query_unavailable=1 old_lifetime_completed=1 new_association=1 stable_item_ids=1 fresh_provider=1 no_popup=1");
}

struct TAccessibleComboRefusalTag
{
};
