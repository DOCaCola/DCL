struct TStatusAccessibleReadChange
{
	TComponentRef<TStatusBar> Bar;
	TComponentRef<TForm> Form;
	unsigned Operation;
	bool Armed = true, Called = false;
};

LRESULT CALLBACK StatusAccessibleReadChange(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
{
	const auto Result = DefSubclassProc(Window, Message, W, L);
	auto& Change = *reinterpret_cast<TStatusAccessibleReadChange*>(Data);
	if (Message == SB_GETRECT && Change.Armed)
	{
		Change.Armed = false;
		Change.Called = true;
		auto& Bar = *Change.Bar.Get();
		switch (Change.Operation)
		{
			case 0:
				Bar.SetPanelText(0, L"replacement");
				break;
			case 1:
				Bar.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 24 });
				break;
			case 2:
				Bar.SetPanels(std::array{ TStatusBarPanel{ L"new", 100 }, TStatusBarPanel{ L"second", -1 } });
				break;
			case 3:
				Bar.ReleaseHandle();
				break;
			case 4:
				Change.Form.Get()->Erase(Bar);
				break;
		}
	}
	if (Message == WM_NCDESTROY)
		RemoveWindowSubclass(Window, StatusAccessibleReadChange, Id);
	return Result;
}

void AccessibilityStatusBarCurrentness()
{
	using Microsoft::WRL::ComPtr;
	for (unsigned Operation = 0; Operation < 5; ++Operation)
	{
		struct TStatusReadChangeTag
		{
		};

		TNativeFixtureLease<TStatusReadChangeTag> Fixture;
		auto& Form = *Fixture.Host();
		auto& Bar = Form.Create<TStatusBar>();
		Bar.Parent = &Form;
		Bar.Align = TAlign::None;
		Bar.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 24 });
		Bar.SetPanelText(0, L"original");
		RealizeHost(Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(Bar);
		ComPtr<IRawElementProviderFragment> Root, Slot;
		CHECK(Raw.As(&Root) == S_OK && Root->Navigate(NavigateDirection_FirstChild, &Slot) == S_OK && Slot);
		ComPtr<IRawElementProviderSimple> Simple;
		CHECK(Slot.As(&Simple) == S_OK && Simple);
		TStatusAccessibleReadChange Change{ TComponentRef<TStatusBar>(Bar), TComponentRef<TForm>(Form), Operation };
		const auto Window = Bar.GetHandle();
		CHECK(SetWindowSubclass(Window, StatusAccessibleReadChange, 9142, reinterpret_cast<DWORD_PTR>(&Change)));
		VARIANT Value{};
		const auto Code = Simple->GetPropertyValue(UIA_NamePropertyId, &Value);
		VariantClear(&Value);
		RemoveWindowSubclass(Window, StatusAccessibleReadChange, 9142);
		CHECK(Change.Called && Code == UIA_E_ELEMENTNOTAVAILABLE);
		if (Change.Bar && Operation < 3)
		{
			CHECK(Simple->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK && Value.vt == VT_BSTR);
			const auto Expected = Operation == 0 ? L"replacement" : Operation == 2 ? L"new" : L"original";
			CHECK(Value.bstrVal && std::wstring_view(Value.bstrVal, SysStringLen(Value.bstrVal)) == Expected);
			VariantClear(&Value);
		}
		CHECK(!Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
		if (Failures)
			throw TScenarioFailure{};
	}
	std::puts("ACCESSIBILITY_STATUSBAR_CURRENTNESS text=1 resize=1 panels=1 release=1 dispose=1 no_superseded_answer=1");
}

LRESULT CALLBACK StatusAccessibleRectFailure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR)
{
	if (Message == SB_GETRECT)
		return FALSE;
	return DefSubclassProc(Window, Message, W, L);
}

void AccessibilityStatusBarNativeModes()
{
	using Microsoft::WRL::ComPtr;

	struct TStatusModesTag
	{
	};

	TNativeFixtureLease<TStatusModesTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Bar = Form.Create<TStatusBar>();
	Bar.Parent = &Form;
	unsigned Callbacks = 0;
	Bar.GetOnPanelDoubleClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++Callbacks;
		});
	std::vector<TStatusBarPanel> Panels(3, TStatusBarPanel{ L"", 0 });
	Panels.back().Width = -1;
	for (std::size_t I = 0; I < Panels.size(); ++I)
		Panels[I].Text = L"slot " + std::to_wstring(I);
	Bar.SetPanels(Panels);
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Bar);
	const auto* Peer = Detail::TAccessibilityAccess::Peer(Bar);
	const auto Members = Peer->Children(0);
	CHECK(Members.size() == 3);
	CHECK(Peer->Read(Members.front().Part).Offscreen && Peer->Read(Members[1].Part).Offscreen && Peer->Read(Members.back().Part).Offscreen);
	CHECK(Bar.GetPanelRect(0) == TPixelBounds{} && Bar.GetPanelRect(1) == TPixelBounds{});
	ComPtr<IRawElementProviderFragment> Root, Slot;
	CHECK(Raw.As(&Root) == S_OK && Root->Navigate(NavigateDirection_FirstChild, &Slot) == S_OK && Slot);
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Legacy) == S_OK && Legacy);
	long Count = 0;
	CHECK(Legacy->get_accChildCount(&Count) == S_OK && Count == 3);
	for (std::size_t I = 0; I < Panels.size(); ++I)
	{
		CHECK(Slot);
		if (!Slot)
			throw TScenarioFailure{};
		ComPtr<IRawElementProviderSimple> Simple;
		CHECK(Slot.As(&Simple) == S_OK && Simple);
		VARIANT Text{};
		CHECK(Simple->GetPropertyValue(UIA_NamePropertyId, &Text) == S_OK && Text.vt == VT_BSTR &&
			std::wstring_view(Text.bstrVal, SysStringLen(Text.bstrVal)) == Panels[I].Text);
		VariantClear(&Text);
		VARIANT Child{};
		Child.vt = VT_I4;
		Child.lVal = static_cast<LONG>(I + 1);
		ComPtr<IDispatch> Dispatch;
		CHECK(Legacy->get_accChild(Child, &Dispatch) == S_OK && Dispatch);
		ComPtr<IAccessible> Accessible;
		CHECK(Dispatch.As(&Accessible) == S_OK && Accessible);
		VARIANT Self{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		BSTR Name = nullptr;
		CHECK(Accessible->get_accName(Self, &Name) == S_OK && Name && std::wstring_view(Name, SysStringLen(Name)) == Panels[I].Text);
		SysFreeString(Name);
		ComPtr<IRawElementProviderFragment> Next;
		CHECK(Slot->Navigate(NavigateDirection_NextSibling, &Next) == S_OK);
		Slot = Next;
	}
	CHECK(!Slot);
	const auto Before = Bar.GetPanels();
	const auto Window = Bar.GetHandle();
	std::vector<TStatusBarPanel> Oversize(256, TStatusBarPanel{ L"rejected", 0 });
	Oversize.back().Width = -1;
	{
		TAccessiblePublicationTrace Trace(
			Window, nullptr,
			+[](const Detail::TNativeAccessibilityTestAccess::TObservation& O) noexcept
			{
				return std::string_view(O.Event) == "comparison-begin" || std::string_view(O.Event) == "property-raise" ||
					std::string_view(O.Event) == "structure-raise";
			});
		TStatusNativeBoundary Boundary("refuse-256");
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				Bar.SetPanels(Oversize);
			}));
		CHECK(Trace.Entries().empty());
	}
	CHECK(Bar.GetPanels() == Before && Bar.GetHandle() == Window && Peer->Children(0).size() == Members.size() && !Callbacks);
	for (std::size_t I = 0; I < Members.size(); ++I)
		CHECK(Peer->Children(0)[I].Part == Members[I].Part);
	CHECK(SetWindowSubclass(Window, StatusAccessibleRectFailure, 9143, 0));
	CHECK(Bar.GetPanelRect(0) == TPixelBounds{} && Bar.GetPanelRect(1) == TPixelBounds{});
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			(void)Bar.GetPanelRect(2);
		}));
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			(void)Peer->Read(Members[2].Part);
		}));
	CHECK(RemoveWindowSubclass(Window, StatusAccessibleRectFailure, 9143));
	CHECK(Bar.GetPanelRect(2)->Width > 0);
	CHECK(Root->Navigate(NavigateDirection_FirstChild, &Slot) == S_OK && Slot);
	ComPtr<IRawElementProviderSimple> Simple;
	CHECK(Slot.As(&Simple) == S_OK && Simple);
	CHECK(NativeSendMessage(Window, SB_ISSIMPLE, 0, 0) == FALSE);
	NativeSendMessage(Window, SB_SIMPLE, TRUE, 0);
	ComPtr<IUnknown> Pattern;
	CHECK(Simple->GetPatternProvider(UIA_LegacyIAccessiblePatternId, &Pattern) == UIA_E_ELEMENTNOTAVAILABLE && !Pattern);
	VARIANT Value{};
	CHECK(Simple->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Value);
	NativeSendMessage(Window, SB_SIMPLE, FALSE, 0);
	NativeSendMessage(Window, SB_SETTEXTW, SBT_OWNERDRAW, reinterpret_cast<LPARAM>(&Bar));
	CHECK(Simple->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Value);
	NativeSendMessage(Window, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(Panels[0].Text.c_str()));
	CHECK(Simple->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK && Value.vt == VT_BSTR);
	VariantClear(&Value);
	CHECK(Bar.GetPanelCount() == 3 && Bar.GetPanel(0) == Panels[0] && !Callbacks && !Fixture.App().GetLastException() &&
		!Fixture.App().GetLastDeferredFailure());
}
