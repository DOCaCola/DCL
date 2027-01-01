HRESULT AccessibilityReadPhysicalChild(IUIAutomation& Automation, HWND RootWindow, HWND ChildWindow)
{
	using Microsoft::WRL::ComPtr;
	const char* Phase = "uia-root";
	long Index = 0;

	struct TBoundary
	{
		const char*& Phase;
		long& Index;

		~TBoundary()
		{
			std::printf("ACCESSIBILITY_PHYSICAL_CHILD_BOUNDARY phase=%s index=%ld\n", Phase, Index);
		}
	} Boundary{ Phase, Index };

	ComPtr<IUIAutomationElement> Root, Current;
	ComPtr<IUIAutomationTreeWalker> Walker;
	auto Code = Automation.ElementFromHandle(RootWindow, &Root);
	if (FAILED(Code))
		return Code;
	Phase = "uia-walker";
	Code = Automation.get_RawViewWalker(&Walker);
	if (FAILED(Code))
		return Code;
	const auto TraceNode = [&](IUIAutomationElement& Node, const char* Route, long Depth)
	{
		UIA_HWND Window = nullptr;
		CONTROLTYPEID Type = 0;
		BSTR Name = nullptr, Framework = nullptr;
		VARIANT Provider{};
		const auto WindowCode = Node.get_CurrentNativeWindowHandle(&Window);
		const auto TypeCode = Node.get_CurrentControlType(&Type), NameCode = Node.get_CurrentName(&Name);
		const auto FrameworkCode = Node.get_CurrentFrameworkId(&Framework);
		const auto ProviderCode = Node.GetCurrentPropertyValue(UIA_ProviderDescriptionPropertyId, &Provider);
		BOOL Same = FALSE;
		const auto CompareCode = Automation.CompareElements(&Node, Root.Get(), &Same);
		std::printf(
			"ACCESSIBILITY_PHYSICAL_CHILD_NODE route=%s depth=%ld hwnd_hr=%08lx hwnd=%p type_hr=%08lx type=%ld name_hr=%08lx name=[%ls] framework_hr=%08lx framework=[%ls] provider_hr=%08lx provider_type=%u provider=[%ls] compare_hr=%08lx is_root=%d\n",
			Route, Depth, static_cast<unsigned long>(WindowCode), Window, static_cast<unsigned long>(TypeCode), static_cast<long>(Type),
			static_cast<unsigned long>(NameCode), Name ? Name : L"", static_cast<unsigned long>(FrameworkCode), Framework ? Framework : L"",
			static_cast<unsigned long>(ProviderCode), static_cast<unsigned>(Provider.vt), Provider.vt == VT_BSTR ? Provider.bstrVal : L"",
			static_cast<unsigned long>(CompareCode), Same);
		SysFreeString(Name);
		SysFreeString(Framework);
		VariantClear(&Provider);
		return Same != FALSE;
	};
	ComPtr<IUIAutomationElement> Direct;
	const auto DirectCode = Automation.ElementFromHandle(ChildWindow, &Direct);
	std::printf("ACCESSIBILITY_PHYSICAL_CHILD_DIRECT hr=%08lx expected=%p present=%d\n", static_cast<unsigned long>(DirectCode), ChildWindow,
		Direct != nullptr);
	Phase = "uia-direct-system-owner";
	if (DirectCode != S_OK || !Direct)
		return E_UNEXPECTED;
	BSTR DirectFramework = nullptr;
	VARIANT DirectProvider{};
	const auto FrameworkCode = Direct->get_CurrentFrameworkId(&DirectFramework);
	const auto ProviderCode = Direct->GetCurrentPropertyValue(UIA_ProviderDescriptionPropertyId, &DirectProvider);
	const bool SystemOwned = FrameworkCode == S_OK && DirectFramework && std::wstring_view(DirectFramework) == L"Win32" && ProviderCode == S_OK &&
		DirectProvider.vt == VT_BSTR &&
		std::wstring_view(DirectProvider.bstrVal, SysStringLen(DirectProvider.bstrVal)).find(L"Microsoft: MSAA Proxy") != std::wstring_view::npos;
	SysFreeString(DirectFramework);
	VariantClear(&DirectProvider);
	if (!SystemOwned)
		return E_UNEXPECTED;
	Phase = "uia-direct-parent";
	ComPtr<IUIAutomationElement> DirectParent;
	const auto ParentCode = Walker->GetParentElement(Direct.Get(), &DirectParent);
	BOOL SameParent = FALSE;
	const auto ParentCompare = DirectParent ? Automation.CompareElements(DirectParent.Get(), Root.Get(), &SameParent) : E_UNEXPECTED;
	BSTR RootFramework = nullptr;
	const auto RootFrameworkCode = Root->get_CurrentFrameworkId(&RootFramework);
	const bool DclRoot = RootFrameworkCode == S_OK && RootFramework && std::wstring_view(RootFramework) == L"DCL";
	SysFreeString(RootFramework);
	std::printf("ACCESSIBILITY_PHYSICAL_CHILD_DISCOVERY parent_hr=%08lx compare_hr=%08lx same_parent=%d system_owner=%d dcl_parent=%d\n",
		static_cast<unsigned long>(ParentCode), static_cast<unsigned long>(ParentCompare), SameParent, SystemOwned, DclRoot);
	if (ParentCode != S_OK || ParentCompare != S_OK || !SameParent || !DclRoot)
		return E_UNEXPECTED;
	auto Ancestor = Direct;
	for (long Depth = 0; Ancestor && Depth < 16; ++Depth)
	{
		if (TraceNode(*Ancestor.Get(), "direct-parent-chain", Depth))
			break;
		ComPtr<IUIAutomationElement> Parent;
		const auto ChainParentCode = Walker->GetParentElement(Ancestor.Get(), &Parent);
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_PARENT depth=%ld hr=%08lx present=%d\n", Depth, static_cast<unsigned long>(ChainParentCode),
			Parent != nullptr);
		if (FAILED(ChainParentCode))
			break;
		Ancestor = std::move(Parent);
	}
	Phase = "uia-first";
	Code = Walker->GetFirstChildElement(Root.Get(), &Current);
	if (FAILED(Code))
		return Code;
	bool Found = false;
	while (Current)
	{
		Phase = "uia-child";
		++Index;
		UIA_HWND Window = nullptr;
		Code = Current->get_CurrentNativeWindowHandle(&Window);
		if (FAILED(Code))
			return Code;
		TraceNode(*Current.Get(), "root-child", Index);
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_UIA index=%ld hr=%08lx hwnd=%p expected=%p\n", Index, static_cast<unsigned long>(Code), Window,
			ChildWindow);
		if (Window == ChildWindow)
			Found = true;
		ComPtr<IUIAutomationElement> Next;
		Phase = "uia-next";
		Code = Walker->GetNextSiblingElement(Current.Get(), &Next);
		if (FAILED(Code))
			return Code;
		Current = std::move(Next);
	}
	// The system host omits invisible physical children from raw enumeration.
	std::printf("ACCESSIBILITY_PHYSICAL_CHILD_HIDDEN_ENUM found=%d count=%ld direct_parent_proved=1\n", Found, Index);
	ComPtr<IAccessible> Legacy;
	Phase = "msaa-root";
	Code = AccessibleObjectFromWindow(RootWindow, static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&Legacy));
	if (FAILED(Code))
		return Code;
	VARIANT Self{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	Phase = "msaa-count";
	long Count = 0;
	Code = Legacy->get_accChildCount(&Count);
	if (FAILED(Code))
		return Code;
	std::printf("ACCESSIBILITY_PHYSICAL_CHILD_COUNT hr=%08lx count=%ld\n", static_cast<unsigned long>(Code), Count);
	Found = false;
	for (long I = 1; I <= Count; ++I)
	{
		Index = I;
		Phase = "msaa-child";
		VARIANT Child = Self;
		Child.lVal = I;
		ComPtr<IDispatch> Dispatch;
		Code = Legacy->get_accChild(Child, &Dispatch);
		if (FAILED(Code))
			return Code;
		ComPtr<IAccessible> Accessible;
		Code = Dispatch.As(&Accessible);
		if (FAILED(Code))
			return Code;
		VARIANT Role{};
		Code = Accessible->get_accRole(Self, &Role);
		const bool WindowRole = Code == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_WINDOW;
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_WINDOW index=%ld hr=%08lx type=%u role=%ld expected=%ld compare=%d\n", I,
			static_cast<unsigned long>(Code), static_cast<unsigned>(Role.vt), Role.lVal, ROLE_SYSTEM_WINDOW, WindowRole);
		VariantClear(&Role);
		if (!WindowRole)
			return E_UNEXPECTED;
		Phase = "msaa-window-hwnd";
		HWND Window = nullptr;
		Code = WindowFromAccessibleObject(Accessible.Get(), &Window);
		if (FAILED(Code))
			return Code;
		std::printf(
			"ACCESSIBILITY_PHYSICAL_CHILD_HWND index=%ld hr=%08lx hwnd=%p expected=%p\n", I, static_cast<unsigned long>(Code), Window, ChildWindow);
		if (Window != ChildWindow)
			continue;
		Found = true;
		Phase = "msaa-child-id-role";
		Code = Legacy->get_accRole(Child, &Role);
		const bool DelegatedRole = Code == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_WINDOW;
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_DELEGATED_ROLE index=%ld hr=%08lx type=%u role=%ld compare=%d\n", I,
			static_cast<unsigned long>(Code), static_cast<unsigned>(Role.vt), Role.lVal, DelegatedRole);
		VariantClear(&Role);
		if (!DelegatedRole)
			return E_UNEXPECTED;
		const std::array TextReads{ &IAccessible::get_accName, &IAccessible::get_accValue, &IAccessible::get_accDescription,
			&IAccessible::get_accHelp, &IAccessible::get_accKeyboardShortcut, &IAccessible::get_accDefaultAction };
		unsigned TextIndex = 0;
		for (const auto Read : TextReads)
		{
			Phase = "msaa-text";
			BSTR A = nullptr, B = nullptr;
			const auto Outer = (Legacy.Get()->*Read)(Child, &A), Inner = (Accessible.Get()->*Read)(Self, &B);
			const bool Same = Outer == Inner && std::wstring_view(A ? A : L"", SysStringLen(A)) == std::wstring_view(B ? B : L"", SysStringLen(B));
			std::printf("ACCESSIBILITY_PHYSICAL_CHILD_TEXT index=%ld field=%u outer=%08lx inner=%08lx outer_length=%u inner_length=%u compare=%d\n",
				I, TextIndex++, static_cast<unsigned long>(Outer), static_cast<unsigned long>(Inner), SysStringLen(A), SysStringLen(B), Same);
			SysFreeString(A);
			SysFreeString(B);
			if (!Same)
				return E_UNEXPECTED;
		}
		Phase = "msaa-state";
		VARIANT A{}, B{};
		const auto OuterState = Legacy->get_accState(Child, &A), InnerState = Accessible->get_accState(Self, &B);
		const bool SameState = OuterState == InnerState && A.vt == B.vt && (A.vt != VT_I4 || A.lVal == B.lVal);
		std::printf(
			"ACCESSIBILITY_PHYSICAL_CHILD_STATE index=%ld outer=%08lx inner=%08lx outer_type=%u inner_type=%u outer_state=%ld inner_state=%ld compare=%d\n",
			I, static_cast<unsigned long>(OuterState), static_cast<unsigned long>(InnerState), static_cast<unsigned>(A.vt),
			static_cast<unsigned>(B.vt), A.lVal, B.lVal, SameState);
		VariantClear(&A);
		VariantClear(&B);
		if (!SameState)
			return E_UNEXPECTED;
		Phase = "msaa-location";
		long Ax = 0, Ay = 0, Aw = 0, Ah = 0, Bx = 0, By = 0, Bw = 0, Bh = 0;
		const auto OuterLocation = Legacy->accLocation(&Ax, &Ay, &Aw, &Ah, Child);
		const auto InnerLocation = Accessible->accLocation(&Bx, &By, &Bw, &Bh, Self);
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_LOCATION index=%ld outer=%08lx inner=%08lx outer_rect=%ld,%ld,%ld,%ld inner_rect=%ld,%ld,%ld,%ld\n",
			I, static_cast<unsigned long>(OuterLocation), static_cast<unsigned long>(InnerLocation), Ax, Ay, Aw, Ah, Bx, By, Bw, Bh);
		if (OuterLocation != InnerLocation || Ax != Bx || Ay != By || Aw != Bw || Ah != Bh)
			return E_UNEXPECTED;
		Phase = "msaa-help-topic";
		BSTR AFile = nullptr, BFile = nullptr;
		long ATopic = 0, BTopic = 0;
		const auto OuterHelp = Legacy->get_accHelpTopic(&AFile, Child, &ATopic);
		const auto InnerHelp = Accessible->get_accHelpTopic(&BFile, Self, &BTopic);
		const bool SameHelp = OuterHelp == InnerHelp && ATopic == BTopic &&
			std::wstring_view(AFile ? AFile : L"", SysStringLen(AFile)) == std::wstring_view(BFile ? BFile : L"", SysStringLen(BFile));
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_HELP index=%ld outer=%08lx inner=%08lx outer_topic=%ld inner_topic=%ld compare=%d\n", I,
			static_cast<unsigned long>(OuterHelp), static_cast<unsigned long>(InnerHelp), ATopic, BTopic, SameHelp);
		SysFreeString(AFile);
		SysFreeString(BFile);
		if (!SameHelp)
			return E_UNEXPECTED;
		Phase = "msaa-invalid-actions";
		const auto OuterSelect = Legacy->accSelect(0, Child), InnerSelect = Accessible->accSelect(0, Self);
		const auto OuterName = Legacy->put_accName(Child, nullptr), InnerName = Accessible->put_accName(Self, nullptr);
		const auto OuterValue = Legacy->put_accValue(Child, nullptr), InnerValue = Accessible->put_accValue(Self, nullptr);
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_ACTIONS index=%ld select=%08lx/%08lx name=%08lx/%08lx value=%08lx/%08lx\n", I,
			static_cast<unsigned long>(OuterSelect), static_cast<unsigned long>(InnerSelect), static_cast<unsigned long>(OuterName),
			static_cast<unsigned long>(InnerName), static_cast<unsigned long>(OuterValue), static_cast<unsigned long>(InnerValue));
		if (OuterSelect != InnerSelect || OuterName != InnerName || OuterValue != InnerValue)
			return E_UNEXPECTED;
		Phase = "msaa-window-count";
		long Children = 0;
		Code = Accessible->get_accChildCount(&Children);
		if (FAILED(Code))
			return Code;
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_WINDOW_COUNT index=%ld hr=%08lx count=%ld\n", I, static_cast<unsigned long>(Code), Children);
		std::array<VARIANT, 32> Values{};
		long Obtained = 0;
		if (Children < 1 || Children > static_cast<long>(Values.size()))
			return E_UNEXPECTED;
		Phase = "msaa-window-children";
		Code = AccessibleChildren(Accessible.Get(), 0, Children, Values.data(), &Obtained);
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_WINDOW_ENUM index=%ld hr=%08lx requested=%ld obtained=%ld\n", I, static_cast<unsigned long>(Code),
			Children, Obtained);
		bool Client = false;
		if (SUCCEEDED(Code))
			for (long J = 0; J < Obtained; ++J)
			{
				Phase = "msaa-window-client";
				VARIANT ChildRole{};
				if (Values[J].vt == VT_DISPATCH)
				{
					ComPtr<IAccessible> Object;
					if (SUCCEEDED(Values[J].pdispVal->QueryInterface(IID_PPV_ARGS(&Object))))
						Code = Object->get_accRole(Self, &ChildRole);
				}
				else if (Values[J].vt == VT_I4)
					Code = Accessible->get_accRole(Values[J], &ChildRole);
				if (Code == S_OK && ChildRole.vt == VT_I4 && ChildRole.lVal == ROLE_SYSTEM_CLIENT)
					Client = true;
				std::printf("ACCESSIBILITY_PHYSICAL_CHILD_CLIENT index=%ld child=%ld hr=%08lx child_type=%u role_type=%u role=%ld client=%d\n", I, J,
					static_cast<unsigned long>(Code), static_cast<unsigned>(Values[J].vt), static_cast<unsigned>(ChildRole.vt), ChildRole.lVal,
					Client);
				VariantClear(&ChildRole);
			}
		for (auto& Value : Values)
			VariantClear(&Value);
		Phase = "msaa-client-found";
		if (FAILED(Code) || !Client)
			return E_UNEXPECTED;
	}
	Phase = "msaa-found";
	if (!Found)
		return E_UNEXPECTED;
	for (const auto Direction : { NAVDIR_FIRSTCHILD, NAVDIR_LASTCHILD })
	{
		Phase = "msaa-navigate";
		Index = Direction;
		VARIANT Child{}, Role{};
		Code = Legacy->accNavigate(Direction, Self, &Child);
		if (FAILED(Code))
			return Code;
		ComPtr<IAccessible> Accessible;
		if (Child.vt == VT_DISPATCH)
			Code = Child.pdispVal->QueryInterface(IID_PPV_ARGS(&Accessible));
		else
			Code = E_UNEXPECTED;
		VariantClear(&Child);
		if (FAILED(Code))
			return Code;
		Code = Accessible->get_accRole(Self, &Role);
		const bool WindowRole = Code == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_WINDOW;
		std::printf("ACCESSIBILITY_PHYSICAL_CHILD_NAV direction=%ld hr=%08lx type=%u role=%ld compare=%d\n", static_cast<long>(Direction),
			static_cast<unsigned long>(Code), static_cast<unsigned>(Role.vt), Role.lVal, WindowRole);
		VariantClear(&Role);
		if (!WindowRole)
			return E_UNEXPECTED;
	}
	Phase = "complete";
	return S_OK;
}

bool AccessibilityMsaaMemberMatches(VARIANT& Value, IUnknown& Expected, const char* Phase)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IUnknown> Actual, Identity;
	const auto ActualCode = Value.vt == VT_DISPATCH ? Value.pdispVal->QueryInterface(IID_PPV_ARGS(&Actual)) : E_UNEXPECTED;
	const auto ExpectedCode = Expected.QueryInterface(IID_PPV_ARGS(&Identity));
	const bool Same = ActualCode == S_OK && ExpectedCode == S_OK && Actual == Identity;
	std::printf("ACCESSIBILITY_DECLARED_HWND_MEMBER phase=%s type=%u actual_hr=%08lx expected_hr=%08lx actual=%p expected=%p same=%d\n", Phase,
		static_cast<unsigned>(Value.vt), static_cast<unsigned long>(ActualCode), static_cast<unsigned long>(ExpectedCode), Actual.Get(),
		Identity.Get(), Same);
	return Same;
}
