struct TAccessibleEditFixtureTag
{
};

struct TAccessibleEditWrites
{
	HWND Window;
	unsigned Text = 0, Scroll = 0;

	explicit TAccessibleEditWrites(HWND W)
		: Window(W)
	{
		CHECK(SetWindowSubclass(W, Hook, 419, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TAccessibleEditWrites()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Hook, 419));
	}

	static LRESULT CALLBACK Hook(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Self = *reinterpret_cast<TAccessibleEditWrites*>(Data);
		if (M == WM_SETTEXT || M == EM_LINESCROLL)
		{
			CHECK(Detail::TNativeAccessibilityTestAccess::ComDepth() == 0);
			if (M == WM_SETTEXT)
				++Self.Text;
			else
				++Self.Scroll;
		}
		if (M == WM_NCDESTROY)
		{
			Self.Window = nullptr;
			RemoveWindowSubclass(W, Hook, Id);
		}
		return DefSubclassProc(W, M, A, B);
	}
};

struct TAccessibleEditQueryRetirement
{
	TTextEdit& Edit;
	HWND Window;
	bool Called = false;

	explicit TAccessibleEditQueryRetirement(TTextEdit& C)
		: Edit(C)
		, Window(C.GetHandle())
	{
		CHECK(SetWindowSubclass(Window, Hook, 420, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TAccessibleEditQueryRetirement()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Hook, 420));
	}

	static LRESULT CALLBACK Hook(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Self = *reinterpret_cast<TAccessibleEditQueryRetirement*>(Data);
		if (M == EM_GETLINECOUNT && !Self.Called)
		{
			Self.Called = true;
			Self.Edit.ReleaseHandle();
			return 0;
		}
		if (M == WM_NCDESTROY)
		{
			Self.Window = nullptr;
			RemoveWindowSubclass(W, Hook, Id);
		}
		return DefSubclassProc(W, M, A, B);
	}
};

Microsoft::WRL::ComPtr<IRawElementProviderSimple> NativeAccessibleRaw(TWinControl& C)
{
	Microsoft::WRL::ComPtr<IAccessible> Msaa;
	const auto Window = C.GetHandle();
	const auto PriorError = GetLastError();
	const auto Discovery = Detail::TNativeAccessibilityTestAccess::ClientObject(C, Window, OBJID_CLIENT, IID_PPV_ARGS(&Msaa));
	const auto DiscoveryError = GetLastError();
	wchar_t Class[128]{};
	const auto ClassRead = GetClassNameW(Window, Class, 128);
	std::printf(
		"NATIVE_ACCESSIBLE_DISCOVERY path=in-process hwnd=%p object=%ld class=[%ls] class_read=%d hr=%08lx decimal=%ld last_error=%lu prior_error=%lu accessible=%p%c",
		Window, static_cast<long>(OBJID_CLIENT), Class, ClassRead, static_cast<unsigned long>(Discovery), Discovery, DiscoveryError, PriorError,
		Msaa.Get(), 10);
	SetLastError(DiscoveryError);
	CHECK(Discovery == S_OK && Msaa);
	if (Discovery != S_OK || !Msaa)
		throw std::runtime_error("Native accessible discovery failed.");
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Raw;
	const auto Owned = Detail::TNativeAccessibilityTestAccess::Owned(C, IID_PPV_ARGS(&Raw));
	CHECK(Owned == S_OK && Raw);
	if (Owned != S_OK || !Raw)
		throw std::runtime_error("Native accessible provider missing.");
	return Raw;
}

template<class I>
Microsoft::WRL::ComPtr<I> NativeAccessiblePattern(IRawElementProviderSimple& Raw, PATTERNID Id)
{
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	const auto Found = Raw.GetPatternProvider(Id, &Pattern);
	CHECK(Found == S_OK && Pattern);
	if (Found != S_OK || !Pattern)
		throw std::runtime_error("Native accessible pattern missing.");
	Microsoft::WRL::ComPtr<I> Typed;
	const auto Cast = Pattern.As(&Typed);
	CHECK(Cast == S_OK && Typed);
	if (Cast != S_OK || !Typed)
		throw std::runtime_error("Native accessible pattern interface missing.");
	return Typed;
}

template<bool ApplicationFailure>
struct TAccessibleEditFailureFixtureTag
{
};

void AccessibilityNativeEdit()
{
	using Microsoft::WRL::ComPtr;
	using Access = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleEditFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& Edit = Root.Create<TTextEdit>();
	Edit.Parent = &Root;
	Edit.SetGeometry(TChildGeometry{ { 10, 10 }, 200, 80 });
	Edit.SetMaxLength(3);
	Edit.SetText(L"baseline");
	Edit.SetAccessibleName(TExplicitAccessibleText{ L"Input" });
	auto& Shortcut = Root.Create<THotKey>();
	Shortcut.Parent = &Root;
	auto& Address = Root.Create<TIPAddress>();
	Address.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	unsigned Changes = 0;
	Edit.GetOnEditChange().BindRuntime(Root,
		[&](TComponent&)
		{
			CHECK(Access::ComDepth() == 0);
			++Changes;
		});
	const auto Pump = []
	{
		MSG M{};
		while (PeekMessageW(&M, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
			DispatchMessageW(&M);
	};
	{
		auto AddressRaw = NativeAccessibleRaw(Address);
		auto AddressValue = NativeAccessiblePattern<IValueProvider>(*AddressRaw.Get(), UIA_ValuePatternId);
		BOOL Locked = TRUE;
		CHECK(AddressValue->get_IsReadOnly(&Locked) == S_OK && !Locked);
		Address.ReadOnly = true;
		CHECK(AddressValue->get_IsReadOnly(&Locked) == S_OK && Locked && AddressValue->SetValue(L"192.0.2.1") == UIA_E_INVALIDOPERATION);
		Address.ReadOnly = false;
		CHECK(AddressValue->get_IsReadOnly(&Locked) == S_OK && !Locked);
		CHECK(AddressValue->SetValue(L"192.0.2.1") == S_OK);
		Pump();
		CHECK(Address.Address == L"192.0.2.1");
		auto ShortcutRaw = NativeAccessibleRaw(Shortcut);
		auto ShortcutValue = NativeAccessiblePattern<IValueProvider>(*ShortcutRaw.Get(), UIA_ValuePatternId);
		CHECK(ShortcutValue->get_IsReadOnly(&Locked) == S_OK && !Locked);
		Shortcut.ReadOnly = true;
		CHECK(ShortcutValue->get_IsReadOnly(&Locked) == S_OK && Locked && ShortcutValue->SetValue(L"F2") == UIA_E_INVALIDOPERATION);
		Shortcut.ReadOnly = false;
		CHECK(ShortcutValue->get_IsReadOnly(&Locked) == S_OK && !Locked);
	}
	auto Raw = NativeAccessibleRaw(Edit);
	auto Value = NativeAccessiblePattern<IValueProvider>(*Raw.Get(), UIA_ValuePatternId);
	auto Legacy = NativeAccessiblePattern<ILegacyIAccessibleProvider>(*Raw.Get(), UIA_LegacyIAccessiblePatternId);
	ComPtr<IAccessible> Msaa;
	CHECK(Legacy->GetIAccessible(&Msaa) == S_OK && Msaa);
	if (!Msaa)
		return;
	TAccessibleEditWrites Writes(Edit.GetHandle());
	Edit.SelectAll();
	NativeSendMessage(Edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"abc"));
	CHECK(Edit.GetText() == L"baseline" && Edit.GetEditText() == L"abc" && Changes == 1);
	Changes = 0;
	std::wstring Input = L"copied\r\nvalue";
	CHECK(Value->SetValue(Input.c_str()) == S_OK && Changes == 0 && Writes.Text == 0);
	Input = L"caller changed";
	BSTR Text = nullptr;
	CHECK(Value->get_Value(&Text) == S_OK && Text && std::wstring_view(Text) == L"abc");
	SysFreeString(Text);
	Pump();
	CHECK(Edit.GetText() == L"copied\r\nvalue" && Edit.GetEditText() == Edit.GetText() && Changes == 1 && Writes.Text == 1);
	TAccessibilityDiagnosticClient Client(Edit.GetHandle());
	Client.Phase(1);
	CHECK(Client.Code == S_OK && Client.Name == L"Input" && Client.Framework == L"DCL");
	Client.Input = L"real client\r\nvalue";
	Client.Phase(6);
	CHECK(Client.Code == S_OK);
	Pump();
	CHECK(Edit.GetText() == Client.Input && Changes == 2 && Writes.Text == 2);
	Client.Phase(5);
	CHECK(Client.Code == S_OK && Client.TextValue == Client.Input && !Client.ReadOnly);
	const std::wstring Long(32768, L'x');
	CHECK(Value->SetValue(Long.c_str()) == S_OK && Changes == 2);
	Pump();
	CHECK(Edit.GetEditText() == Long && GetWindowTextLengthW(Edit.GetHandle()) == 32768 && Changes == 3 && Writes.Text == 3);
	CHECK(Value->SetValue(nullptr) == E_INVALIDARG && Value->SetValue(L"\xd800") == E_INVALIDARG);
	VARIANT Self{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	const auto Invalid = SysAllocStringLen(L"a\0b", 3);
	CHECK(Invalid);
	CHECK(Msaa->put_accValue(Self, Invalid) == E_INVALIDARG);
	SysFreeString(Invalid);
	Pump();
	CHECK(Changes == 3);
	const auto LegacyText = SysAllocString(L"legacy value");
	CHECK(LegacyText);
	CHECK(Msaa->put_accValue(Self, LegacyText) == S_OK && Changes == 3);
	SysFreeString(LegacyText);
	Pump();
	CHECK(Edit.GetText() == L"legacy value" && Changes == 4 && Writes.Text == 4);
	const auto BeforeEmpty = Changes;
	const auto NativeBeforeEmpty = Writes.Text;
	CHECK(Value->SetValue(L"") == S_OK);
	Pump();
	CHECK(Edit.GetEditText().empty() && Changes == BeforeEmpty + 1);
	CHECK(Value->SetValue(L"") == S_OK);
	Pump();
	CHECK(Changes == BeforeEmpty + 1 && Writes.Text == NativeBeforeEmpty + 2);
	CHECK(Value->SetValue(L"obsolete") == S_OK);
	Edit.SetText(L"new application value");
	const auto Newer = Changes;
	Pump();
	CHECK(Edit.GetText() == L"new application value" && Changes == Newer);
	CHECK(Value->SetValue(L"disabled ABA") == S_OK);
	Edit.SetEnabled(false);
	CHECK(Value->SetValue(L"disabled") == UIA_E_ELEMENTNOTENABLED);
	Edit.SetEnabled(true);
	Pump();
	CHECK(Changes == Newer);
	CHECK(Value->SetValue(L"modal ABA") == S_OK);
	const auto Modal = Detail::TFormAccess::BeginNativeDialog(Root);
	CHECK(FAILED(Value->SetValue(L"modal")));
	Detail::TFormAccess::EndNativeDialog(Modal);
	Pump();
	CHECK(Changes == Newer);
	Edit.SetReadOnly(true);
	// The read-only change keeps the window, so the provider stays available.
	Text = nullptr;
	CHECK(Value->get_Value(&Text) == S_OK && Text && std::wstring_view(Text) == L"new application value");
	SysFreeString(Text);
	Text = nullptr;
	BOOL ReadOnly = FALSE;
	CHECK(Value->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly);
	CHECK(Value->SetValue(L"read only") == UIA_E_INVALIDOPERATION);
	Pump();
	CHECK(Changes == Newer);
	Client.Discover(Edit.GetHandle());
	Client.Phase(5);
	CHECK(Client.Code == S_OK && Client.ReadOnly);
	Edit.SetReadOnly(false);
	Raw = NativeAccessibleRaw(Edit);
	Value = NativeAccessiblePattern<IValueProvider>(*Raw.Get(), UIA_ValuePatternId);
	Edit.SetAccessibleRole(TAccessibleRole::Text);
	auto StillValue = NativeAccessiblePattern<IValueProvider>(*Raw.Get(), UIA_ValuePatternId);
	CHECK(StillValue->get_IsReadOnly(&ReadOnly) == S_OK && !ReadOnly);
	std::wstring Lines;
	for (unsigned I = 0; I < 70000; ++I)
		Lines += L"line\r\n";
	Edit.SetText(Lines);
	Client.Discover(Edit.GetHandle());
	Client.Phase(5);
	CHECK(Client.Code == S_OK && Client.TextValue == Lines);
	Edit.Multiline = true;
	Edit.VerticalScroll = true;
	Client.Phase(2);
	CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
	Client.Discover(Edit.GetHandle());
	Client.Phase(7);
	CHECK(Client.Code == S_OK && !Client.HasValue);
	Client.Phase(5);
	CHECK(Client.Code == UIA_E_NOTSUPPORTED);
	Client.Phase(15);
	CHECK(Client.Code == S_OK && Client.TextValue == Lines && Edit.GetMultiline() && Edit.GetVerticalScroll() &&
		(GetWindowLongPtrW(Edit.GetHandle(), GWL_STYLE) & ES_MULTILINE));
	Raw = NativeAccessibleRaw(Edit);
	ComPtr<IUnknown> Missing;
	CHECK(Raw->GetPatternProvider(UIA_ValuePatternId, &Missing) == S_OK && !Missing);
	Legacy = NativeAccessiblePattern<ILegacyIAccessibleProvider>(*Raw.Get(), UIA_LegacyIAccessiblePatternId);
	ComPtr<IAccessible> MultilineMsaa;
	CHECK(Legacy->GetIAccessible(&MultilineMsaa) == S_OK && MultilineMsaa);
	if (!MultilineMsaa)
		return;
	Text = nullptr;
	CHECK(Legacy->get_Value(&Text) == S_OK && Text && std::wstring_view(Text) == Lines);
	SysFreeString(Text);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	BOOL Horizontal = TRUE, Vertical = FALSE;
	CHECK(Scroll->get_HorizontallyScrollable(&Horizontal) == S_OK && !Horizontal);
	CHECK(Scroll->get_VerticallyScrollable(&Vertical) == S_OK && Vertical);
	double Percent = 0, View = 0;
	CHECK(Scroll->get_HorizontalScrollPercent(&Percent) == S_OK && Percent == UIA_ScrollPatternNoScroll);
	CHECK(Scroll->get_VerticalViewSize(&View) == S_OK && View > 0 && View < 100);

	const auto Focus = GetFocus(), Active = GetActiveWindow(), Capture = GetCapture();
	TAccessibleEditWrites ScrollWrites(Edit.GetHandle());
	const auto BeforeScroll = Changes;
	const auto Selection = Edit.GetSelection();
	CHECK(SendMessageW(Edit.GetHandle(), EM_GETFIRSTVISIBLELINE, 0, 0) == 0);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) == S_OK && ScrollWrites.Scroll == 0);
	Pump();
	CHECK(SendMessageW(Edit.GetHandle(), EM_GETFIRSTVISIBLELINE, 0, 0) == 1 && ScrollWrites.Scroll == 1 && Changes == BeforeScroll);
	Client.Phase(8);
	CHECK(Client.Code == S_OK);
	Pump();
	CHECK(SendMessageW(Edit.GetHandle(), EM_GETFIRSTVISIBLELINE, 0, 0) == 2 && ScrollWrites.Scroll == 2);
	CHECK(Scroll->SetScrollPercent(UIA_ScrollPatternNoScroll, 100) == S_OK);
	Pump();
	CHECK(Scroll->get_VerticalScrollPercent(&Percent) == S_OK && std::abs(Percent - 100) < 0.001);
	CHECK(SendMessageW(Edit.GetHandle(), EM_GETFIRSTVISIBLELINE, 0, 0) > 65535);
	CHECK(Scroll->Scroll(ScrollAmount_SmallIncrement, ScrollAmount_NoAmount) == UIA_E_INVALIDOPERATION);
	CHECK(Scroll->Scroll(static_cast<ScrollAmount>(99), ScrollAmount_NoAmount) == E_INVALIDARG);
	CHECK(Scroll->SetScrollPercent(0, 0) == UIA_E_INVALIDOPERATION);
	CHECK(Scroll->SetScrollPercent(-1, std::numeric_limits<double>::quiet_NaN()) == E_INVALIDARG);
	CHECK(GetFocus() == Focus && GetActiveWindow() == Active && GetCapture() == Capture && Edit.GetSelection() == Selection);
	CHECK(Scroll->SetScrollPercent(-1, 0) == S_OK);
	Edit.SetText(L"fits");
	Pump();
	CHECK(Edit.GetEditText() == L"fits" && SendMessageW(Edit.GetHandle(), EM_GETFIRSTVISIBLELINE, 0, 0) == 0);
	CHECK(Scroll->get_VerticallyScrollable(&Vertical) == S_OK && !Vertical);
	CHECK(Scroll->get_VerticalScrollPercent(&Percent) == S_OK && Percent == UIA_ScrollPatternNoScroll);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) == UIA_E_INVALIDOPERATION);
	const auto RetiredPresentation = Access::Presentation(Edit);
	TAccessibilityDiagnosticScope::WatchDestruction(Edit.GetHandle(), RetiredPresentation);
	{
		TAccessibleEditQueryRetirement Retire(Edit);
		CHECK(Scroll->get_VerticalScrollPercent(&Percent) == UIA_E_ELEMENTNOTAVAILABLE && Retire.Called && !Edit.HandleAllocated());
	}
	Access::Drain();
	CHECK(TAccessibilityDiagnosticScope::DestroyNotifications == 1 && TAccessibilityDiagnosticScope::DestroyNotificationValid &&
		TAccessibilityDiagnosticScope::DestroyedReleases == 1 && TAccessibilityDiagnosticScope::TargetDisconnects == 1);
	Text = nullptr;
	CHECK(MultilineMsaa->get_accValue(Self, &Text) == CO_E_OBJNOTCONNECTED && !Text);
	ComPtr<IRawElementProviderSimple> OldHost;
	const auto BeforeReplacementHostCode = Raw->get_HostRawElementProvider(&OldHost);
	TAccessibilityDiagnosticScope::HostBoundary("before-replacement", BeforeReplacementHostCode, OldHost.Get());
	CHECK(BeforeReplacementHostCode == UIA_E_ELEMENTNOTAVAILABLE && !OldHost);
	Edit.Realize();
	auto FreshRaw = NativeAccessibleRaw(Edit);
	CHECK(Access::Presentation(Edit) > RetiredPresentation);
	auto FreshLegacy = NativeAccessiblePattern<ILegacyIAccessibleProvider>(*FreshRaw.Get(), UIA_LegacyIAccessiblePatternId);
	Text = nullptr;
	CHECK(FreshLegacy->get_Value(&Text) == S_OK && Text && std::wstring_view(Text) == L"fits");
	SysFreeString(Text);
	const auto AfterReplacementHostCode = Raw->get_HostRawElementProvider(&OldHost);
	TAccessibilityDiagnosticScope::HostBoundary("after-replacement", AfterReplacementHostCode, OldHost.Get());
	CHECK(AfterReplacementHostCode == UIA_E_ELEMENTNOTAVAILABLE && !OldHost && TAccessibilityDiagnosticScope::DestroyedHostLookups == 0);
	Client.Discover(Edit.GetHandle());
	CHECK(Client.Code == S_OK && Client.Name == L"Input");
	TAccessibilityDiagnosticScope::WatchDestruction(nullptr, 0);
	auto Design = MakeComponent<TTextEdit>(TConstructionContext(Fixture.Ui(), TConstructionMode::Design()));
	const auto Peer = Detail::TAccessibilityAccess::Create(*Design);
	const auto State = Peer->Read(0);
	CHECK(!State.Patterns.Contains(TAccessiblePattern::Value) && !State.Patterns.Contains(TAccessiblePattern::Scroll));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Peer->Execute({ 0, TAccessibleOperation::SetValue, std::wstring(L"not design input") });
		}));
	CHECK(!Fixture.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_NATIVE_EDIT real_client=1 value_single_line=1 multiline_legacy_scroll=1 mode_retires_client=1 owned_copy=1 full_text=1 changes_once=1 after_com=1 readonly_disabled_modal=1 meaning_fence=1 native_scroll=1 full_width_scroll=1 axes_truthful=1 query_focus_quiet=1 design_inert=1");
	std::puts(
		"ACCESSIBILITY_DESTROYED_ROOT notification_once=1 valid_hwnd=1 disconnect_once=1 release_distinct=1 stale_uia_msaa=1 no_dead_host_lookup=1 fresh_window_unaffected=1");
}
