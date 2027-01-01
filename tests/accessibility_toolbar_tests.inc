struct TToolbarAccessibleBoundary
{
	const char* Name;
	TDesktopBoundaryState Before;

	explicit TToolbarAccessibleBoundary(const char* Label)
		: Name(Label)
	{
	}

	~TToolbarAccessibleBoundary()
	{
		const TDesktopBoundaryState After;
		const bool Equal = RunnerDesktopPreserved(Before, After);

		CHECK(Equal);
	}
};

Microsoft::WRL::ComPtr<IRawElementProviderSimple> ToolbarChild(IRawElementProviderSimple& Raw, std::size_t Index)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IRawElementProviderFragment> Root, Child;
	CHECK(Raw.QueryInterface(IID_PPV_ARGS(&Root)) == S_OK && Root);
	CHECK(Root->Navigate(NavigateDirection_FirstChild, &Child) == S_OK && Child);
	for (std::size_t I = 0; I < Index && Child; ++I)
	{
		ComPtr<IRawElementProviderFragment> Next;
		CHECK(Child->Navigate(NavigateDirection_NextSibling, &Next) == S_OK);
		Child = Next;
	}
	ComPtr<IRawElementProviderSimple> Result;
	CHECK(Child && Child.As(&Result) == S_OK && Result);
	if (!Result)
		throw TScenarioFailure{};
	return Result;
}

void ToolbarText(IRawElementProviderSimple& Raw, PROPERTYID Id, std::wstring_view Expected)
{
	VARIANT V{};
	CHECK(Raw.GetPropertyValue(Id, &V) == S_OK && V.vt == VT_BSTR && SysStringLen(V.bstrVal) == Expected.size());
	if (V.vt == VT_BSTR)
		CHECK(std::wstring_view(V.bstrVal ? V.bstrVal : L"", SysStringLen(V.bstrVal)) == Expected);
	VariantClear(&V);
}

void ToolbarInteger(IRawElementProviderSimple& Raw, PROPERTYID Id, LONG Expected)
{
	VARIANT V{};
	CHECK(Raw.GetPropertyValue(Id, &V) == S_OK && V.vt == VT_I4 && V.lVal == Expected);
	VariantClear(&V);
}

void AccessibilityToolbarPeers()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TAccessibilityAccess;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TToolbarAccessibleTag
		{
		};

		TNativeFixtureLease<TToolbarAccessibleTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		Form->SetGeometry(TFormGeometry{ { 0, 0 }, { 640, 400 } });
		auto& Bar = Form->Create<TToolBar>();
		Bar.Parent = Form.get();
		Bar.Align = TAlign::None;
		Bar.SetGeometry(TChildGeometry{ { 0, 0 }, 560, 40 });
		Bar.SetShowCaptions(true);
		auto& Push = Bar.AddItem(TToolBarButtonStyle::Push);
		Push.SetLocalCaption(L"&Push && \u03a9");
		Bar.AddItem(TToolBarButtonStyle::Separator);
		auto& Check = Bar.AddItem(TToolBarButtonStyle::Check);
		Check.SetLocalCaption(L"&Check");
		auto& RadioA = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
		RadioA.SetLocalCaption(L"A");
		auto& RadioB = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
		RadioB.SetLocalCaption(L"B");
		auto& Drop = Bar.AddItem(TToolBarButtonStyle::DropDown);
		Drop.SetLocalCaption(L"Drop");
		auto& Popup = Form->Create<TContextMenu>();
		Popup.AddItem(TMenuItemKind::Command).Caption = L"Item";
		Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
		Bar.AddItem(TToolBarButtonStyle::CheckGroup).SetLocalCaption(L"C");
		auto Semantic = A::Create(Bar);
		auto Members = Semantic->Children(0);
		CHECK(Members.size() == 6 && Members[3].Part && Members[5].Part && Members[3].Part != Members[5].Part);
		CHECK(Semantic->Children(Members[3].Part).size() == 2 && !Bar.HandleAllocated());
		CHECK(Semantic->Read(Members[3].Part).SelectionPolicy == TAccessibleSelectionPolicy{});
		const auto Initial = Detail::TToolbarAccessibilityAccess::Capture(Bar).Members;
		Check.SetLocalChecked(true);
		CHECK(Detail::TToolbarAccessibilityAccess::Capture(Bar).Members == Initial);
		{
			TToolbarAccessibleBoundary Boundary("native-creation");
			Form->Realize();
		}
		if (Failures)
			throw TScenarioFailure{};
		ApplyDesktop(Form->GetHandle(), TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(Bar);
		auto P = ToolbarChild(*Raw.Get(), 0), S = ToolbarChild(*Raw.Get(), 1), C = ToolbarChild(*Raw.Get(), 2);
		auto G = ToolbarChild(*Raw.Get(), 3), D = ToolbarChild(*Raw.Get(), 4), G2 = ToolbarChild(*Raw.Get(), 5);
		auto RA = ToolbarChild(*G.Get(), 0), RB = ToolbarChild(*G.Get(), 1);
		{
			TToolbarAccessibleBoundary Boundary("native-queries");
			ToolbarInteger(*Raw.Get(), UIA_ControlTypePropertyId, UIA_ToolBarControlTypeId);
			ToolbarText(*Raw.Get(), UIA_NamePropertyId, L"");
			ToolbarText(*P.Get(), UIA_NamePropertyId, L"Push & \u03a9");
			ToolbarText(*P.Get(), UIA_AccessKeyPropertyId, Mode.GetCreationMode() == TCreationMode::Runtime ? L"Alt+P" : L"");
			ToolbarText(*P.Get(), UIA_FullDescriptionPropertyId, L"");
			ToolbarInteger(*S.Get(), UIA_ControlTypePropertyId, UIA_SeparatorControlTypeId);
			ToolbarInteger(*RA.Get(), UIA_ControlTypePropertyId, UIA_RadioButtonControlTypeId);
			for (const auto& Item : { P, S, C, G, RA, RB, D, G2 })
			{
				ToolbarInteger(*Item.Get(), UIA_NativeWindowHandlePropertyId, 0);
				ComPtr<IRawElementProviderFragmentRoot> NotRoot;
				CHECK(Item.As(&NotRoot) == E_NOINTERFACE && !NotRoot);
				ComPtr<IRawElementProviderFragment> Fragment;
				CHECK(Item.As(&Fragment) == S_OK && Fragment);
				ComPtr<IRawElementProviderFragmentRoot> Canonical;
				CHECK(Fragment->get_FragmentRoot(&Canonical) == S_OK && Canonical);
				ComPtr<IUnknown> Actual, Expected;
				CHECK(Canonical.As(&Actual) == S_OK && Raw.As(&Expected) == S_OK && Actual == Expected);
				UiaRect Bounds{};
				CHECK(Fragment->get_BoundingRectangle(&Bounds) == S_OK && !Bounds.width && !Bounds.height);
			}
			const bool Runtime = Mode.GetCreationMode() == TCreationMode::Runtime;
			const auto Pattern = [&](IRawElementProviderSimple& Item, PATTERNID Id, bool Present)
			{
				ComPtr<IUnknown> Value;
				const auto Code = Item.GetPatternProvider(Id, &Value);
				std::printf("ACCESSIBILITY_TOOLBAR_PATTERN id=%ld hr=%08lx expected=%d present=%d mode=%u\n", Id, static_cast<unsigned long>(Code),
					Present, bool(Value), static_cast<unsigned>(Mode.GetCreationMode()));
				CHECK(Code == S_OK && bool(Value) == Present);
			};
			Pattern(*P.Get(), UIA_InvokePatternId, Runtime);
			Pattern(*C.Get(), UIA_TogglePatternId, Runtime);
			Pattern(*RA.Get(), UIA_SelectionItemPatternId, Runtime);
			Pattern(*RA.Get(), UIA_TogglePatternId, false);
			Pattern(*G.Get(), UIA_SelectionPatternId, Runtime);
			Pattern(*D.Get(), UIA_InvokePatternId, Runtime);
			Pattern(*D.Get(), UIA_ExpandCollapsePatternId, Runtime);
			for (const auto Id : { UIA_InvokePatternId, UIA_TogglePatternId, UIA_SelectionItemPatternId, UIA_ExpandCollapsePatternId })
				Pattern(*S.Get(), Id, false);
			ComPtr<IAccessible> Legacy;
			CHECK(D.As(&Legacy) == S_OK && Legacy);
			VARIANT Self{}, State{};
			Self.vt = VT_I4;
			Self.lVal = CHILDID_SELF;
			CHECK(Legacy->get_accState(Self, &State) == S_OK && State.vt == VT_I4 && (State.lVal & STATE_SYSTEM_HASPOPUP));
			VariantClear(&State);
			ComPtr<IRawElementProviderFragment> RadioFragment;
			CHECK(RA.As(&RadioFragment) == S_OK);
			ComPtr<IRawElementProviderFragment> Parent;
			CHECK(RadioFragment->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent);
			ComPtr<IUnknown> Actual, Expected;
			CHECK(Parent.As(&Actual) == S_OK && G.As(&Expected) == S_OK && Actual == Expected);
			if (Runtime)
			{
				auto Selection = NativeAccessiblePattern<ISelectionProvider>(*G.Get(), UIA_SelectionPatternId);
				BOOL Multiple = TRUE, Required = TRUE;
				CHECK(Selection->get_CanSelectMultiple(&Multiple) == S_OK && !Multiple);
				CHECK(Selection->get_IsSelectionRequired(&Required) == S_OK && !Required);
				SAFEARRAY* Selected = nullptr;
				CHECK(Selection->GetSelection(&Selected) == S_OK && Selected);
				LONG Lower = 0, Upper = 0;
				CHECK(SafeArrayGetLBound(Selected, 1, &Lower) == S_OK && SafeArrayGetUBound(Selected, 1, &Upper) == S_OK && Upper < Lower);
				SafeArrayDestroy(Selected);
			}
			TAccessibilityDiagnosticClient Client(Bar.GetHandle());
			Client.DiscoverIdentity(Bar.GetHandle());
			std::printf("ACCESSIBILITY_TOOLBAR_MTA_IDENTITY code=%08lx framework=[%ls] exception=%d deferred=%d%c",
				static_cast<unsigned long>(Client.Code), Client.Framework.c_str(), bool(F.App().GetLastException()),
				bool(F.App().GetLastDeferredFailure()), 10);
			CHECK(Client.Code == S_OK && Client.Framework == L"DCL");
		}
		Push.SetAccessibleName(TExplicitAccessibleText{ L"&Literal" });
		ToolbarText(*P.Get(), UIA_NamePropertyId, L"&Literal");
		Push.SetAccessibleName(TExplicitAccessibleText{ L"" });
		ToolbarText(*P.Get(), UIA_NamePropertyId, L"");
		Push.SetAccessibleDescription(TExplicitAccessibleText{ L"Description" });
		ToolbarText(*P.Get(), UIA_FullDescriptionPropertyId, L"Description");
		Push.SetAccessibleName(TAutomaticAccessibleText{});
		ToolbarText(*P.Get(), UIA_NamePropertyId, L"Push & \u03a9");
		Push.SetAccessibleRole(TAccessibleRole::Text);
		ToolbarInteger(*P.Get(), UIA_ControlTypePropertyId, UIA_TextControlTypeId);
		const auto Old = Detail::TToolbarAccessibilityAccess::Capture(Bar).Members;
		RadioB.SetStyle(TToolBarButtonStyle::Push);
		const auto Split = Detail::TToolbarAccessibilityAccess::Capture(Bar).Members;
		CHECK(Split->Groups.front().Part == Old->Groups.front().Part);
		VARIANT Retired{};
		CHECK(RB->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		RadioB.SetStyle(TToolBarButtonStyle::CheckGroup);
		CHECK(RB->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		RadioA.SetStyle(TToolBarButtonStyle::Push);
		CHECK(G->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		RadioA.SetStyle(TToolBarButtonStyle::CheckGroup);
		CHECK(Detail::TToolbarAccessibilityAccess::Capture(Bar).Members->Groups.front().Part != Old->Groups.front().Part);
		CHECK(G->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		Bar.ReleaseHandle();
		CHECK(P->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Retired);
		Bar.Realize();
		auto Fresh = NativeAccessibleRaw(Bar);
		ToolbarText(*ToolbarChild(*Fresh.Get(), 0).Get(), UIA_NamePropertyId, L"Push & \u03a9");
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		std::printf("ACCESSIBILITY_TOOLBAR mode=%u kinds=5 group_policy=0/0 overlay=1 native_members=1 group_anchor=1 kind_aba_retired=1 dpi=%u\n",
			static_cast<unsigned>(Mode.GetCreationMode()), Bar.GetWindowDpi()->Value);
		if (Failures)
			throw TScenarioFailure{};
	}
}
