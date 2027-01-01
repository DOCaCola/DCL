void AccessibilityDeclaredFragmentRootLifetime()
{
	using Microsoft::WRL::ComPtr;

	struct TFragmentRootLifetimeTag
	{
	};

	TNativeFixtureLease<TFragmentRootLifetimeTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Pages = Form.Create<TPageControl>();
	Pages.Parent = &Form;
	auto& Page = Pages.AddPage(L"Content");
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Content = NativeAccessibleRaw(Page);
	auto Strip = NativeAccessibleRaw(Pages);
	const auto MemberReference = Detail::TNativeAccessibilityTestAccess::PrepareObservedReference(Page,
		{ TComponentRef<TComponent>(Page), Detail::TPageAccessibilityAccess::Content(Page) }, true,
		Detail::TNativeAccessiblePreparationPhase::AfterChange);
	auto Member = MemberReference.Reference.Source.lock();
	const auto RootReference = Detail::TNativeAccessibilityTestAccess::PrepareObservedReference(
		Pages, { TComponentRef<TComponent>(Pages), 0 }, true, Detail::TNativeAccessiblePreparationPhase::AfterChange);
	const auto DeclaredRoot = RootReference.Reference.Source;
	CHECK(Member && Member->Kind == Detail::TNativeAccessibleSourceKind::WindowRoot && Member->FragmentRootSource() == DeclaredRoot.lock());
	ComPtr<IRawElementProviderFragment> Fragment;
	ComPtr<IRawElementProviderFragmentRoot> Root;
	CHECK(Content.As(&Fragment) == S_OK && Fragment->get_FragmentRoot(&Root) == S_OK && Root);
	ComPtr<IUnknown> RootIdentity, StripIdentity;
	CHECK(Root.As(&RootIdentity) == S_OK && Strip.As(&StripIdentity) == S_OK && RootIdentity == StripIdentity);
	Form.Erase(Pages);
	CHECK(DeclaredRoot.expired() && !Member->FragmentRootSource());
	VARIANT Value{};
	CHECK(Content->GetPropertyValue(UIA_ControlTypePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Value);
	CHECK(!Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
	std::puts("ACCESSIBILITY_DECLARED_FRAGMENT_ROOT native_window_member=1 canonical_root=1 retired_link_not_self=1");
}

struct TAccessibleSplitterFixtureTag
{
};

void AccessibleSplitContainerCollapse()
{
	TNativeFixtureLease<TAccessibleSplitterFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Split = Form.Create<TSplitContainer>();
	Split.Parent = &Form;
	Split.TabStop = true;
	Split.Panel1Collapsed = true;
	Form.Show();
	SetActiveWindow(Form.GetHandle());
	auto Raw = NativeAccessibleRaw(Split);
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment;
	CHECK(Raw.As(&Fragment) == S_OK);
	const auto Divider = [&](bool Available)
	{
		VARIANT Value{};
		CHECK(Raw->GetPropertyValue(UIA_IsKeyboardFocusablePropertyId, &Value) == S_OK && Value.vt == VT_BOOL &&
			(Value.boolVal != VARIANT_FALSE) == Available);
		VariantClear(&Value);
		CHECK(Split.TabStop && ((GetWindowLongPtrW(Split.GetHandle(), GWL_STYLE) & WS_TABSTOP) != 0) == Available);
		if (!Available)
		{
			CHECK(Fragment->SetFocus() == UIA_E_INVALIDOPERATION);
			CHECK(!(NativeSendMessage(Split.GetHandle(), WM_GETDLGCODE, 0, 0) & DLGC_WANTARROWS));
		}
	};
	Divider(false);
	CHECK(!IsWindowVisible(Split.Panel1.GetHandle()) && IsWindowVisible(Split.Panel2.GetHandle()));
	Split.Panel2Collapsed = true;
	Divider(false);
	CHECK(!IsWindowVisible(Split.Panel2.GetHandle()) && IsWindowVisible(Split.Panel1.GetHandle()));
	Split.Panel2Collapsed = false;
	Divider(true);
	CHECK(!Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
}

void AccessibilitySplitterPeers()
{
	AccessibilityDeclaredFragmentRootLifetime();
	::DclTests::OnPrivateDesktop(
		[]
		{
			AccessibleSplitContainerCollapse();
			return 0;
		});
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TNativeFixtureLease<TAccessibleSplitterFixtureTag> Fixture;
		auto Root = MakeComponent<TForm>(TConstructionContext(Fixture.Ui(), Mode));
		Root->Visible = false;
		Root->SetGeometry(TFormGeometry{ { 0, 0 }, { 480, 320 } });
		for (const auto Align : { TAlign::Left, TAlign::Right, TAlign::Top, TAlign::Bottom })
		{
			auto& Host = Root->Create<TPanel>();
			Host.Parent = Root.get();
			Host.Align = TAlign::Client;
			auto& Edge = Root->Create<TPanel>();
			Edge.Parent = &Host;
			Edge.Align = Align;
			Edge.SetGeometry(TChildGeometry{ { 0, 0 }, 100, 80 });
			auto& Client = Root->Create<TPanel>();
			Client.Parent = &Host;
			Client.Align = TAlign::Client;
			auto& Split = Root->Create<TSplitter>();
			Split.Parent = &Host;
			Split.Align = Align;
			Split.LayoutOrder = 1;
			unsigned Moved = 0;
			Split.GetOnMoved().BindRuntime(*Root,
				[&](TComponent&)
				{
					++Moved;
				});
			auto Unbound = Detail::TAccessibilityAccess::Create(Split);
			const auto Initial = Unbound->Read(0);
			CHECK(!Split.HandleAllocated() && !Initial.Focusable && Initial.Role == TAccessibleRole::Pane &&
				Initial.Patterns == TAccessiblePatternSet{ TAccessiblePattern::Legacy } && Initial.Description == L"Resize adjacent panes.");
			Unbound.reset();
			Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
			RealizeHost(*Root, TDesktopPolicy::Hidden);
			const auto Geometry = std::array{ Edge.GetGeometry(), Client.GetGeometry(), Split.GetGeometry() };
			const ::DclTests::TDesktopBoundaryState DesktopBefore;
			const auto Active = GetActiveWindow(), Focus = GetFocus(), Capture = GetCapture();
			auto Raw = NativeAccessibleRaw(Split);
			ComPtr<IRawElementProviderFragment> Fragment;
			ComPtr<IRawElementProviderFragmentRoot> FragmentRoot;
			CHECK(Raw.As(&Fragment) == S_OK && Raw.As(&FragmentRoot) == S_OK);
			if (!Fragment || !FragmentRoot)
				throw TScenarioFailure{};
			const auto Observed = Detail::TNativeAccessibilityTestAccess::PrepareObservedReference(
				Split, { TComponentRef<TComponent>(Split), 0 }, true, Detail::TNativeAccessiblePreparationPhase::AfterChange);
			const auto Source = Observed.Reference.Source.lock();
			CHECK(Source && Source->FragmentRootSource() == Source);
			ComPtr<IRawElementProviderFragmentRoot> ActualRoot;
			CHECK(Fragment->get_FragmentRoot(&ActualRoot) == S_OK && ActualRoot);
			ComPtr<IUnknown> Identity, RootIdentity;
			CHECK(Raw.As(&Identity) == S_OK && ActualRoot.As(&RootIdentity) == S_OK && Identity == RootIdentity);
			SAFEARRAY* Runtime = nullptr;
			CHECK(Fragment->GetRuntimeId(&Runtime) == S_OK && !Runtime);
			if (Runtime)
				SafeArrayDestroy(Runtime);
			ComPtr<IRawElementProviderSimple> NativeHost;
			CHECK(Raw->get_HostRawElementProvider(&NativeHost) == S_OK && NativeHost);
			ComPtr<IAccessible> Legacy;
			CHECK(Raw.As(&Legacy) == S_OK && Legacy);
			if (!Legacy)
				throw TScenarioFailure{};
			VARIANT Self{};
			Self.vt = VT_I4;
			Self.lVal = CHILDID_SELF;
			VARIANT Role{};
			CHECK(Legacy->get_accRole(Self, &Role) == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_PANE);
			VariantClear(&Role);
			long Children = -1;
			CHECK(Legacy->get_accChildCount(&Children) == S_OK && Children == 0);
			const auto Integer = [&](PROPERTYID Id, LONG Expected)
			{
				VARIANT Value{};
				CHECK(Raw->GetPropertyValue(Id, &Value) == S_OK && Value.vt == VT_I4 && Value.lVal == Expected);
				VariantClear(&Value);
			};
			const auto Boolean = [&](PROPERTYID Id, bool Expected)
			{
				VARIANT Value{};
				CHECK(Raw->GetPropertyValue(Id, &Value) == S_OK && Value.vt == VT_BOOL && (Value.boolVal != VARIANT_FALSE) == Expected);
				VariantClear(&Value);
			};
			const auto Text = [&](PROPERTYID Id, std::wstring_view Expected)
			{
				VARIANT Value{};
				CHECK(Raw->GetPropertyValue(Id, &Value) == S_OK && Value.vt == VT_BSTR && SysStringLen(Value.bstrVal) == Expected.size());
				if (!Expected.empty())
					CHECK(Value.bstrVal && std::wstring_view(Value.bstrVal, SysStringLen(Value.bstrVal)) == Expected);
				VariantClear(&Value);
			};
			const auto Passive = [&]
			{
				for (const auto Id : { UIA_RangeValuePatternId, UIA_ValuePatternId, UIA_InvokePatternId, UIA_TransformPatternId,
						 UIA_SelectionPatternId, UIA_GridPatternId, UIA_TablePatternId })
				{
					ComPtr<IUnknown> Pattern;
					CHECK(Raw->GetPatternProvider(Id, &Pattern) == S_OK && !Pattern);
				}
				Boolean(UIA_IsRangeValuePatternAvailablePropertyId, false);
				Boolean(UIA_IsValuePatternAvailablePropertyId, false);
				ComPtr<IUnknown> Pattern;
				CHECK(Raw->GetPatternProvider(UIA_LegacyIAccessiblePatternId, &Pattern) == S_OK && Pattern);
			};
			Integer(UIA_ControlTypePropertyId, UIA_PaneControlTypeId);
			Integer(UIA_NativeWindowHandlePropertyId, static_cast<LONG>(reinterpret_cast<LONG_PTR>(Split.GetHandle())));
			Text(UIA_NamePropertyId, L"");
			Text(UIA_FullDescriptionPropertyId, L"Resize adjacent panes.");
			Passive();
			TAccessibilityDiagnosticClient ClientProbe(Split.GetHandle());
			ClientProbe.DiscoverIdentity(Split.GetHandle());
			CHECK(ClientProbe.Code == S_OK && ClientProbe.Framework == L"DCL" && !ClientProbe.ElementRuntime.empty());
			for (const bool Enabled : { true, false })
			{
				Split.Enabled = Enabled;
				Boolean(UIA_IsEnabledPropertyId, Enabled);
				Boolean(UIA_IsKeyboardFocusablePropertyId, false);
				Passive();
			}
			Split.Enabled = true;
			Host.Enabled = false;
			Boolean(UIA_IsEnabledPropertyId, false);
			Passive();
			Host.Enabled = true;
			Split.SetPanes({}, {});
			Passive();
			Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
			Split.SetCaption(L"Withheld caption");
			Text(UIA_NamePropertyId, L"");
			Split.SetAccessibleName(TExplicitAccessibleText{ L"Pane size" });
			Text(UIA_NamePropertyId, L"Pane size");
			Split.SetAccessibleDescription(TExplicitAccessibleText{ L"Custom description" });
			Text(UIA_FullDescriptionPropertyId, L"Custom description");
			Split.SetAccessibleDescription(TExplicitAccessibleText{ L"" });
			Text(UIA_FullDescriptionPropertyId, L"");
			Split.SetAccessibleDescription(TAutomaticAccessibleText{});
			Text(UIA_FullDescriptionPropertyId, L"Resize adjacent panes.");
			Split.SetAccessibleRole(TAccessibleRole::Button);
			Integer(UIA_ControlTypePropertyId, UIA_ButtonControlTypeId);
			Passive();
			Split.SetAccessibleRole(TAccessibleRole::Auto);
			Integer(UIA_ControlTypePropertyId, UIA_PaneControlTypeId);
			BSTR Description = nullptr;
			CHECK(Legacy->get_accDescription(Self, &Description) == S_OK && Description &&
				std::wstring_view(Description, SysStringLen(Description)) == L"Resize adjacent panes.");
			SysFreeString(Description);
			CHECK(!Moved && !Split.GetIsResizing() && A::PendingCommands(Split) == 0 && Edge.GetGeometry() == Geometry[0] &&
				Client.GetGeometry() == Geometry[1] && Split.GetGeometry() == Geometry[2]);
			CHECK(GetActiveWindow() == Active && GetFocus() == Focus && GetCapture() == Capture);
			Split.ReleaseHandle();
			VARIANT Retired{};
			CHECK(Raw->GetPropertyValue(UIA_ControlTypePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
			VariantClear(&Retired);
			BSTR Name = nullptr;
			CHECK(Legacy->get_accName(Self, &Name) == CO_E_OBJNOTCONNECTED && !Name);
			SysFreeString(Name);
			Split.Realize();
			auto Fresh = NativeAccessibleRaw(Split);
			ComPtr<IUnknown> FreshIdentity;
			CHECK(Fresh.As(&FreshIdentity) == S_OK && FreshIdentity != Identity);
			VARIANT Type{};
			CHECK(Fresh->GetPropertyValue(UIA_ControlTypePropertyId, &Type) == S_OK && Type.vt == VT_I4 && Type.lVal == UIA_PaneControlTypeId);
			VariantClear(&Type);
			CHECK(!Moved && !Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
			std::printf(
				"ACCESSIBILITY_SPLITTER mode=%u align=%u pane=1 legacy=1 range_absent=1 native_identity=1 description=1 held_retired=1 query_quiet=1\n",
				static_cast<unsigned>(Mode.GetCreationMode()), static_cast<unsigned>(Align));
			Root->ReleaseHandle();
			while (Root->GetComponentCount())
				Root->Erase(Root->GetComponent(Root->GetComponentCount() - 1));
		}
	}
}

void TestAccessibleSplitterInput(TSplitter& Split)
{
	using Microsoft::WRL::ComPtr;
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Active = GetActiveWindow(), Capture = GetCapture();
	const auto Proposed = Split.GetProposedExtent();
	CHECK(GetFocus() == Split.GetHandle() && Capture == Split.GetHandle() && Split.GetIsResizing());
	auto Raw = NativeAccessibleRaw(Split);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Root) == S_OK && Raw.As(&Legacy) == S_OK);
	if (!Root || !Legacy)
		throw TScenarioFailure{};
	VARIANT Focus{};
	CHECK(Raw->GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &Focus) == S_OK && Focus.vt == VT_BOOL && Focus.boolVal == VARIANT_TRUE);
	VariantClear(&Focus);
	ComPtr<IRawElementProviderFragment> Focused;
	CHECK(Root->GetFocus(&Focused) == S_OK && Focused);
	ComPtr<IUnknown> Identity, FocusIdentity;
	CHECK(Raw.As(&Identity) == S_OK && Focused.As(&FocusIdentity) == S_OK && FocusIdentity == Identity);
	RECT Bounds{};
	CHECK(GetWindowRect(Split.GetHandle(), &Bounds));
	const POINT Point{ Bounds.left + (Bounds.right - Bounds.left) / 2, Bounds.top + (Bounds.bottom - Bounds.top) / 2 };
	ComPtr<IRawElementProviderFragment> Hit;
	CHECK(Root->ElementProviderFromPoint(Point.x, Point.y, &Hit) == S_OK && Hit);
	ComPtr<IUnknown> HitIdentity;
	CHECK(Hit.As(&HitIdentity) == S_OK && HitIdentity == Identity);
	VARIANT Target{};
	CHECK(Legacy->get_accFocus(&Target) == S_OK && Target.vt == VT_I4 && Target.lVal == CHILDID_SELF);
	VariantClear(&Target);
	CHECK(Legacy->accHitTest(Point.x, Point.y, &Target) == S_OK && Target.vt == VT_I4 && Target.lVal == CHILDID_SELF);
	VariantClear(&Target);
	for (const auto Id : { UIA_RangeValuePatternId, UIA_ValuePatternId, UIA_InvokePatternId, UIA_TransformPatternId })
	{
		ComPtr<IUnknown> Pattern;
		CHECK(Raw->GetPatternProvider(Id, &Pattern) == S_OK && !Pattern);
	}
	CHECK(GetActiveWindow() == Active && GetFocus() == Split.GetHandle() && GetCapture() == Capture && Split.GetIsResizing() &&
		Split.GetProposedExtent() == Proposed);
	std::puts("ACCESSIBILITY_SPLITTER_INPUT focus=1 root_hit=1 msaa_focus_hit=1 pattern_absence=1 capture_preserved=1");
}
