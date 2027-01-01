struct TStatusNativeBoundary
{
	const char* Name;
	HWND Target;
	bool Disabling;
	long Operand;
	bool FixtureActivation;
	TDesktopBoundaryState Before;

	TStatusNativeBoundary(const char* Label, HWND Window = nullptr, bool Disable = false, long Value = 0, bool Activate = false)
		: Name(Label)
		, Target(Window)
		, Disabling(Disable)
		, Operand(Value)
		, FixtureActivation(Activate)
	{
	}

	~TStatusNativeBoundary()
	{
		const TDesktopBoundaryState After;
		const bool Local = Before.Focus == After.Focus && Before.Active == After.Active && Before.Capture == After.Capture;
		const bool FocusedTarget = Before.Focus && (Before.Focus == Target || IsChild(Target, Before.Focus));
		const bool DisabledFocus = Disabling && FocusedTarget && !IsWindowEnabled(Target) && After.Focus != Before.Focus && After.Focus != Target &&
			(!After.Focus || !IsChild(Target, After.Focus)) && Before.Capture == After.Capture;
		const bool FixtureExpected = FixtureActivation && After.Active == Target && After.Focus == Target && Before.Capture == After.Capture;

		CHECK(FixtureActivation ? FixtureExpected : (Local || DisabledFocus));
	}
};

template<class F>
void StatusNativeSetter(const char* Label, HWND Window, bool Disabling, F&& Change)
{
	TStatusNativeBoundary Boundary(Label, Window, Disabling);
	Change();
}

void AccessibilityStatusBarPeers()
{
	using Microsoft::WRL::ComPtr;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TStatusAccessibleFixtureTag
		{
		};

		TNativeFixtureLease<TStatusAccessibleFixtureTag> Fixture;
		auto Form = MakeComponent<TForm>(TConstructionContext(Fixture.Ui(), Mode));
		Form->Visible = false;
		Form->SetGeometry(TFormGeometry{ { 0, 0 }, { 640, 400 } });
		auto& Bar = Form->Create<TStatusBar>();
		Bar.Parent = Form.get();
		Bar.Align = TAlign::None;
		Bar.SetGeometry(TChildGeometry{ { 0, 180 }, 580, 24 });
		unsigned DoubleClicks = 0;
		Bar.GetOnPanelDoubleClick().BindRuntime(*Form,
			[&](TComponent&)
			{
				++DoubleClicks;
			});
		auto Peer = Detail::TAccessibilityAccess::Create(Bar);
		const auto Default = Peer->Children(0);
		CHECK(Default.size() == 1 && Default[0].Part);
		CHECK(!Bar.HandleAllocated() && Peer->Read(0).Role == TAccessibleRole::StatusBar &&
			Peer->Read(Default[0].Part).Role == TAccessibleRole::Text && Peer->Read(Default[0].Part).Offscreen);
		Bar.SetPanels(std::array{ TStatusBarPanel{ L"&Literal\tText", 120 }, TStatusBarPanel{ L"", 90, TStatusBarPanelKind::Information },
			TStatusBarPanel{ L"Warning", 100, TStatusBarPanelKind::Warning }, TStatusBarPanel{ L"Error \u03a9", -1, TStatusBarPanelKind::Error } });
		auto Members = Peer->Children(0);
		CHECK(Members.size() == 4 && Members[0].Part == Default[0].Part);
		{
			TStatusNativeBoundary Boundary("native-creation");
			Form->Realize();
		}
		if (Failures)
			throw TScenarioFailure{};
		{
			TStatusNativeBoundary Boundary("fixture-local-activation", Form->GetHandle(), false, 0, true);
			ApplyDesktop(Form->GetHandle(), TDesktopPolicy::Hidden);
		}
		if (Failures)
			throw TScenarioFailure{};
		const auto Panels = Bar.GetPanels();
		const auto Geometry = Bar.GetGeometry();
		ComPtr<IRawElementProviderSimple> Raw;
		{
			TStatusNativeBoundary Boundary("native-discovery");
			Raw = NativeAccessibleRaw(Bar);
		}
		ComPtr<IRawElementProviderFragment> RootFragment;
		ComPtr<IRawElementProviderFragmentRoot> Root;
		CHECK(Raw.As(&RootFragment) == S_OK && Raw.As(&Root) == S_OK);
		if (!Root || !RootFragment)
			throw TScenarioFailure{};
		ComPtr<IAccessible> Legacy;
		CHECK(Raw.As(&Legacy) == S_OK && Legacy);
		long Count = -1;
		CHECK(Legacy->get_accChildCount(&Count) == S_OK && Count == 4);
		std::vector<ComPtr<IRawElementProviderSimple>> Slots;
		std::vector<ComPtr<IRawElementProviderFragment>> Fragments;
		const auto Integer = [&](IRawElementProviderSimple& P, PROPERTYID Id, LONG Expected)
		{
			TStatusNativeBoundary Boundary("property", nullptr, false, Id);
			VARIANT V{};
			CHECK(P.GetPropertyValue(Id, &V) == S_OK && V.vt == VT_I4 && V.lVal == Expected);
			VariantClear(&V);
		};
		const auto Boolean = [&](IRawElementProviderSimple& P, PROPERTYID Id, bool Expected)
		{
			TStatusNativeBoundary Boundary("property", nullptr, false, Id);
			VARIANT V{};
			CHECK(P.GetPropertyValue(Id, &V) == S_OK && V.vt == VT_BOOL && (V.boolVal != VARIANT_FALSE) == Expected);
			VariantClear(&V);
		};
		const auto Text = [&](IRawElementProviderSimple& P, PROPERTYID Id, std::wstring_view Expected)
		{
			TStatusNativeBoundary Boundary("property", nullptr, false, Id);
			VARIANT V{};
			CHECK(P.GetPropertyValue(Id, &V) == S_OK && V.vt == VT_BSTR && SysStringLen(V.bstrVal) == Expected.size());
			if (!Expected.empty())
				CHECK(V.bstrVal && std::wstring_view(V.bstrVal, SysStringLen(V.bstrVal)) == Expected);
			VariantClear(&V);
		};
		const auto Passive = [&](IRawElementProviderSimple& P)
		{
			Boolean(P, UIA_IsKeyboardFocusablePropertyId, false);
			Boolean(P, UIA_HasKeyboardFocusPropertyId, false);
			for (const auto Id : { UIA_InvokePatternId, UIA_ValuePatternId, UIA_RangeValuePatternId, UIA_SelectionPatternId,
					 UIA_SelectionItemPatternId, UIA_ScrollPatternId, UIA_ScrollItemPatternId, UIA_ExpandCollapsePatternId, UIA_TogglePatternId })
			{
				TStatusNativeBoundary Boundary("pattern", nullptr, false, Id);
				ComPtr<IUnknown> Pattern;
				CHECK(P.GetPatternProvider(Id, &Pattern) == S_OK && !Pattern);
			}
		};
		Integer(*Raw.Get(), UIA_ControlTypePropertyId, UIA_StatusBarControlTypeId);
		Passive(*Raw.Get());
		Text(*Raw.Get(), UIA_NamePropertyId, L"");
		ComPtr<IRawElementProviderFragment> Next;
		CHECK(RootFragment->Navigate(NavigateDirection_FirstChild, &Next) == S_OK && Next);
		const std::array<std::wstring_view, 4> Descriptions{ L"", L"Information", L"Warning", L"Error" };
		for (std::size_t I = 0; I < Members.size(); ++I)
		{
			CHECK(Next);
			if (!Next)
				throw TScenarioFailure{};
			ComPtr<IRawElementProviderSimple> Slot;
			CHECK(Next.As(&Slot) == S_OK && Slot);
			Slots.push_back(Slot);
			Fragments.push_back(Next);
			Integer(*Slot.Get(), UIA_ControlTypePropertyId, UIA_TextControlTypeId);
			Integer(*Slot.Get(), UIA_NativeWindowHandlePropertyId, 0);
			Text(*Slot.Get(), UIA_NamePropertyId, Panels.GetPanel(I).Text);
			Text(*Slot.Get(), UIA_FullDescriptionPropertyId, Descriptions[I]);
			Passive(*Slot.Get());
			ComPtr<IRawElementProviderFragmentRoot> NotRoot;
			CHECK(Slot.As(&NotRoot) == E_NOINTERFACE && !NotRoot);
			SAFEARRAY* Runtime = nullptr;
			CHECK(Next->GetRuntimeId(&Runtime) == S_OK && Runtime);
			if (Runtime)
				SafeArrayDestroy(Runtime);
			ComPtr<IRawElementProviderFragment> Parent;
			CHECK(Next->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent);
			ComPtr<IUnknown> ParentIdentity, RootIdentity;
			CHECK(Parent.As(&ParentIdentity) == S_OK && Raw.As(&RootIdentity) == S_OK && ParentIdentity == RootIdentity);
			ComPtr<IRawElementProviderFragmentRoot> Canonical;
			CHECK(Next->get_FragmentRoot(&Canonical) == S_OK && Canonical);
			ComPtr<IRawElementProviderFragment> Sibling;
			CHECK(Next->Navigate(NavigateDirection_NextSibling, &Sibling) == S_OK);
			Next = Sibling;
		}
		CHECK(!Next);
		{
			TStatusNativeBoundary Boundary("MTA-discovery");
			TAccessibilityDiagnosticClient Probe(Bar.GetHandle());
			Probe.DiscoverIdentity(Bar.GetHandle());
			CHECK(Probe.Code == S_OK && Probe.Framework == L"DCL");
		}
		StatusNativeSetter("bar-disable", Bar.GetHandle(), true,
			[&]
			{
				Bar.Enabled = false;
			});
		for (const auto& Slot : Slots)
			Boolean(*Slot.Get(), UIA_IsEnabledPropertyId, false);
		StatusNativeSetter("bar-enable", Bar.GetHandle(), false,
			[&]
			{
				Bar.Enabled = true;
			});
		StatusNativeSetter("form-disable", Form->GetHandle(), true,
			[&]
			{
				Form->Enabled = false;
			});
		Boolean(*Slots[0].Get(), UIA_IsEnabledPropertyId, false);
		StatusNativeSetter("form-enable", Form->GetHandle(), false,
			[&]
			{
				Form->Enabled = true;
			});
		StatusNativeSetter("caption", Bar.GetHandle(), false,
			[&]
			{
				Bar.SetCaption(L"Withheld");
			});
		Text(*Raw.Get(), UIA_NamePropertyId, L"");
		StatusNativeSetter("authored-name", Bar.GetHandle(), false,
			[&]
			{
				Bar.SetAccessibleName(TExplicitAccessibleText{ L"Status" });
			});
		Text(*Raw.Get(), UIA_NamePropertyId, L"Status");
		Text(*Slots[0].Get(), UIA_NamePropertyId, Panels.GetPanel(0).Text);
		StatusNativeSetter("authored-role", Bar.GetHandle(), false,
			[&]
			{
				Bar.SetAccessibleRole(TAccessibleRole::Button);
			});
		Integer(*Raw.Get(), UIA_ControlTypePropertyId, UIA_ButtonControlTypeId);
		Passive(*Raw.Get());
		StatusNativeSetter("automatic-role", Bar.GetHandle(), false,
			[&]
			{
				Bar.SetAccessibleRole(TAccessibleRole::Auto);
			});
		CHECK(Bar.GetPanels() == Panels && Bar.GetGeometry() == Geometry && !DoubleClicks &&
			Detail::TNativeAccessibilityTestAccess::PendingCommands(Bar) == 0);
		if (Failures)
			throw TScenarioFailure{};
		std::vector<TStatusBarPanel> Reordered(Panels.GetValues().begin(), Panels.GetValues().end());
		for (std::size_t I = 0; I < Reordered.size(); ++I)
		{
			Reordered[I].Text = Panels.GetPanel(Reordered.size() - 1 - I).Text;
			Reordered[I].Kind = Panels.GetPanel(Reordered.size() - 1 - I).Kind;
		}
		Bar.SetPanels(Reordered);
		CHECK(Peer->Children(0)[2].Part == Members[2].Part);
		Text(*Slots[0].Get(), UIA_NamePropertyId, Panels.GetPanel(3).Text);
		Bar.SetPanelText(0, L"Changed");
		Text(*Slots[0].Get(), UIA_NamePropertyId, L"Changed");
		Bar.SetPanels(std::array{ TStatusBarPanel{ L"Retained", -1 } });
		VARIANT Retired{};
		CHECK(Slots[3]->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		Bar.SetPanels(Panels.GetValues());
		CHECK(Peer->Children(0)[3].Part != Members[3].Part);
		CHECK(Slots[3]->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		Bar.ReleaseHandle();
		CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		CHECK(Slots[0]->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		Bar.Realize();
		auto Fresh = NativeAccessibleRaw(Bar);
		Integer(*Fresh.Get(), UIA_ControlTypePropertyId, UIA_StatusBarControlTypeId);
		CHECK(!DoubleClicks && !Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
		std::printf(
			"ACCESSIBILITY_STATUSBAR mode=%u slots=4 positional=1 retired_not_revived=1 passive=1 canonical_text=1 native_identity=1 query_quiet=1\n",
			static_cast<unsigned>(Mode.GetCreationMode()));
	}
}
