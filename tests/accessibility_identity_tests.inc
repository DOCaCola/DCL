void ReadProxyText(HWND Window, IUIAutomation& Automation, IUIAutomationElement& Element)
{
	for (const auto Id : { UIA_NamePropertyId, UIA_FullDescriptionPropertyId, UIA_HelpTextPropertyId, UIA_FrameworkIdPropertyId })
	{
		VARIANT Value{};
		const auto Result = Element.GetCurrentPropertyValue(Id, &Value);
		if (FAILED(Result))
			throw std::system_error(Result, std::system_category(), "Read UIA proxy text");
		std::printf("UIA %d=[%ls]\n", Id, Value.vt == VT_BSTR && Value.bstrVal ? Value.bstrVal : L"");
		VariantClear(&Value);
	}
	BOOL Control = FALSE, Content = FALSE;
	if (FAILED(Element.get_CurrentIsControlElement(&Control)) || FAILED(Element.get_CurrentIsContentElement(&Content)))
		throw std::runtime_error("Cannot read UIA view membership.");
	std::printf("Views=%d,%d\n", Control != FALSE, Content != FALSE);
	Microsoft::WRL::ComPtr<IUIAutomationTreeWalker> Walker;
	Microsoft::WRL::ComPtr<IUIAutomationElement> Parent;
	UIA_HWND ParentWindow{};
	if (SUCCEEDED(Automation.get_ControlViewWalker(&Walker)) && SUCCEEDED(Walker->GetParentElement(&Element, &Parent)) && Parent)
		Parent->get_CurrentNativeWindowHandle(&ParentWindow);
	std::printf("ControlParent=%llu\n", static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(ParentWindow)));
	Microsoft::WRL::ComPtr<IAccessible> Legacy;
	const auto Result = AccessibleObjectFromWindow(Window, static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&Legacy));
	if (FAILED(Result))
		throw std::system_error(Result, std::system_category(), "Read MSAA proxy");
	VARIANT Self{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	BSTR Value = nullptr;
	const auto NameResult = Legacy->get_accName(Self, &Value);
	if (FAILED(NameResult))
		throw std::system_error(NameResult, std::system_category(), "Read MSAA name");
	std::printf("MSAA Name=[%ls]\n", Value ? Value : L"");
	SysFreeString(Value);
}

void ReadRetiredReportPart(IUIAutomationElement& Part)
{
	BSTR Name{};
	const auto Result = Part.get_CurrentName(&Name);
	SysFreeString(Name);
	if (Result != UIA_E_ELEMENTNOTAVAILABLE)
		throw std::system_error(Result, std::system_category(), "Expected element not available for a retired report name");
}

void ReadVirtualReport(IUIAutomation& Automation, IUIAutomationElement& Root, HWND Window)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IUIAutomationGridPattern> Grid;
	ComPtr<IUIAutomationElement> Cell;
	int Rows = 0, Columns = 0;
	if (FAILED(Root.GetCurrentPatternAs(UIA_GridPatternId, IID_PPV_ARGS(&Grid))) || !Grid || FAILED(Grid->get_CurrentRowCount(&Rows)) ||
		Rows != 2000 || FAILED(Grid->get_CurrentColumnCount(&Columns)) || Columns != 10 || FAILED(Grid->GetItem(1999, 9, &Cell)) || !Cell)
		throw std::runtime_error("Virtual grid lookup failed.");
	const auto Text = [&](PROPERTYID Property, std::wstring_view Expected)
	{
		VARIANT V{};
		const bool Ok = SUCCEEDED(Cell->GetCurrentPropertyValue(Property, &V)) && V.vt == VT_BSTR && V.bstrVal && V.bstrVal == Expected;
		VariantClear(&V);
		if (!Ok)
			throw std::runtime_error("Virtual cell text differs.");
	};
	Text(UIA_NamePropertyId, L"Field 9");
	Text(UIA_ValueValuePropertyId, L"1999/9");
	BOOL Offscreen = FALSE;
	RECT Bounds{};
	if (FAILED(Cell->get_CurrentIsOffscreen(&Offscreen)) || !Offscreen || FAILED(Cell->get_CurrentBoundingRectangle(&Bounds)) ||
		!IsRectEmpty(&Bounds))
		throw std::runtime_error("Offscreen virtual cell has visible bounds.");
	ComPtr<IUIAutomationCondition> All;
	ComPtr<IUIAutomationElementArray> Descendants;
	int N = 0;
	if (FAILED(Automation.CreateTrueCondition(&All)) || FAILED(Root.FindAll(TreeScope_Descendants, All.Get(), &Descendants)) ||
		FAILED(Descendants->get_Length(&N)) || N <= Columns || N >= Rows)
		throw std::runtime_error("Virtualized traversal must expose the header and viewport only.");
	ComPtr<IUIAutomationItemContainerPattern> Items;
	if (FAILED(Root.GetCurrentPatternAs(UIA_ItemContainerPatternId, IID_PPV_ARGS(&Items))) || !Items)
		throw std::runtime_error("Missing virtual item container.");
	ComPtr<IUIAutomationElement> Row, Next;
	VARIANT Query{};
	Query.vt = VT_BSTR;
	Query.bstrVal = SysAllocString(L"31/0");
	const auto ByName = Items->FindItemByProperty(nullptr, UIA_NamePropertyId, Query, &Row);
	VariantClear(&Query);
	BSTR NamedId{};
	const bool FoundName =
		SUCCEEDED(ByName) && Row && SUCCEEDED(Row->get_CurrentAutomationId(&NamedId)) && NamedId && std::wstring_view(NamedId) == L"31";
	SysFreeString(NamedId);
	if (!FoundName)
		throw std::runtime_error("Virtual row name search differs.");
	Row.Reset();
	Query.vt = VT_BSTR;
	Query.bstrVal = SysAllocString(L"1998");
	const auto Find = Items->FindItemByProperty(nullptr, UIA_AutomationIdPropertyId, Query, &Row);
	VariantClear(&Query);
	if (FAILED(Find) || !Row || FAILED(Items->FindItemByProperty(Row.Get(), 0, Query, &Next)) || !Next)
		throw std::runtime_error("Virtual item lookup or continuation failed.");
	BSTR Id{};
	const bool Correct = SUCCEEDED(Next->get_CurrentAutomationId(&Id)) && Id && std::wstring_view(Id) == L"1999";
	SysFreeString(Id);
	ComPtr<IUIAutomationVirtualizedItemPattern> VirtualItem;
	if (!Correct || FAILED(Next->GetCurrentPatternAs(UIA_VirtualizedItemPatternId, IID_PPV_ARGS(&VirtualItem))) || !VirtualItem ||
		FAILED(VirtualItem->Realize()))
		throw std::runtime_error("Virtual item realization failed.");
	ComPtr<IUIAutomationSelectionItemPattern> Select;
	if (FAILED(Next->GetCurrentPatternAs(UIA_SelectionItemPatternId, IID_PPV_ARGS(&Select))) || FAILED(Select->Select()) || FAILED(Select->Select()))
		throw std::runtime_error("Could not select the realized row");
	const HRESULT Focus = Next->SetFocus();
	if (FAILED(Focus))
		throw std::system_error(Focus, std::system_category(), "SetFocus on realized row");
	ComPtr<IUIAutomationTableItemPattern> TableItem;
	ComPtr<IUIAutomationElementArray> Headers;
	if (FAILED(Cell->GetCurrentPatternAs(UIA_TableItemPatternId, IID_PPV_ARGS(&TableItem))) || !TableItem ||
		FAILED(TableItem->GetCurrentColumnHeaderItems(&Headers)) || !Headers || FAILED(Headers->get_Length(&N)) || N != 1)
		throw std::runtime_error("Virtual report cell header is missing.");
	ComPtr<IUIAutomationElement> Column;
	ComPtr<IUIAutomationInvokePattern> Click, Activate;
	if (FAILED(Headers->GetElement(0, &Column)) || !Column || FAILED(Column->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&Click))) ||
		!Click || FAILED(Click->Invoke()) || FAILED(Next->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&Activate))) || !Activate ||
		FAILED(Activate->Invoke()))
		throw std::runtime_error("Header or virtual row activation failed.");
	for (int Count : { Rows - 1, Rows })
	{
		PostMessageW(Window, WM_APP + 0x197, Count, 0);
		const auto Limit = GetTickCount64() + 5000;
		int Current = 0;
		do
		{
			if (FAILED(Grid->get_CurrentRowCount(&Current)) || GetTickCount64() > Limit)
				throw std::runtime_error("Test report count did not change");
		}
		while (Current != Count);
		ReadRetiredReportPart(*Next.Get());
		ReadRetiredReportPart(*Cell.Get());
	}
}

void CheckCustomReport(IUIAutomation& Automation, IUIAutomationElement& Root)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IUIAutomationCacheRequest> Cache;
	ComPtr<IUIAutomationCondition> All;
	ComPtr<IUIAutomationElementArray> Parts;
	int Count = 0;
	if (FAILED(Automation.CreateCacheRequest(&Cache)) || FAILED(Cache->AddProperty(UIA_NamePropertyId)) ||
		FAILED(Automation.CreateTrueCondition(&All)) || FAILED(Root.FindAllBuildCache(TreeScope_Descendants, All.Get(), Cache.Get(), &Parts)) ||
		FAILED(Parts->get_Length(&Count)) || Count != 3058)
		throw std::runtime_error("Incomplete custom report.");
	VARIANT Type{};
	Type.vt = VT_I4;
	Type.lVal = UIA_DataGridControlTypeId;
	ComPtr<IUIAutomationCondition> IsGrid;
	ComPtr<IUIAutomationElement> Grid;
	ComPtr<IUIAutomationScrollPattern> Scroll;
	if (FAILED(Automation.CreatePropertyCondition(UIA_ControlTypePropertyId, Type, &IsGrid)) ||
		FAILED(Root.FindFirst(TreeScope_Children, IsGrid.Get(), &Grid)) || !Grid ||
		FAILED(Grid->GetCurrentPatternAs(UIA_ScrollPatternId, IID_PPV_ARGS(&Scroll))) || !Scroll ||
		Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) != S_OK || Scroll->SetScrollPercent(-1, 97) != E_INVALIDARG ||
		Scroll->SetScrollPercent(-1, 98) != UIA_E_ELEMENTNOTAVAILABLE || Scroll->SetScrollPercent(-1, 99) != UIA_E_INVALIDOPERATION ||
		Scroll->SetScrollPercent(-1, 50) != S_OK)
		throw std::runtime_error("Custom scroll command result differs.");
	ComPtr<IUIAutomationLegacyIAccessiblePattern> Legacy;
	if (FAILED(Grid->GetCurrentPatternAs(UIA_LegacyIAccessiblePatternId, IID_PPV_ARGS(&Legacy))) || !Legacy ||
		Legacy->Select(SELFLAG_TAKEFOCUS) != S_OK)
		throw std::runtime_error("Forwarded report focus failed.");
}

void CheckRemoteItemInput(IUIAutomation& Automation, IUIAutomationElement& Root, HWND Window)
{
	using Microsoft::WRL::ComPtr;
	const auto Require = [](HRESULT Code, const char* What)
	{
		if (Code != S_OK)
			throw std::system_error(Code, std::system_category(), What);
	};
	VARIANT Name{};
	Name.vt = VT_BSTR;
	Name.bstrVal = SysAllocString(L"Second choice");
	ComPtr<IUIAutomationCondition> Match;
	const auto Result = Automation.CreatePropertyCondition(UIA_NamePropertyId, Name, &Match);
	VariantClear(&Name);
	Require(Result, "Create item condition");
	ComPtr<IUIAutomationElement> Item;
	Require(Root.FindFirst(TreeScope_Descendants, Match.Get(), &Item), "Find input item");
	if (!Item)
		throw std::runtime_error("Missing input item");
	CONTROLTYPEID Type;
	Require(Root.get_CurrentControlType(&Type), "Read host type");
	if (Type == UIA_ToolBarControlTypeId)
	{
		BOOL Focusable = FALSE;
		Require(Item->get_CurrentIsKeyboardFocusable(&Focusable), "Read button focusability");
		if (!!Focusable != !!(GetWindowLongPtrW(Window, GWL_STYLE) & WS_TABSTOP))
			throw std::runtime_error("Button focusability differs from its toolbar");
		if (!Focusable)
			return;
		ComPtr<IUIAutomationTreeWalker> Walker;
		ComPtr<IUIAutomationElement> First;
		Require(Automation.get_ControlViewWalker(&Walker), "Read toolbar walker");
		Require(Walker->GetPreviousSiblingElement(Item.Get(), &First), "Read first toolbar button");
		if (!First)
			throw std::runtime_error("Missing first toolbar button");
		Require(First->SetFocus(), "Focus toolbar button");
		BOOL Focused = FALSE;
		const auto Limit = GetTickCount64() + 2000;
		do
			Require(First->get_CurrentHasKeyboardFocus(&Focused), "Read focused toolbar button");
		while (!Focused && GetTickCount64() < Limit);
		if (!Focused || SendMessageW(Window, TB_GETHOTITEM, 0, 0) != 0)
			throw std::runtime_error("Toolbar button did not receive focus");
		ComPtr<IUIAutomationInvokePattern> Invoke;
		Require(Item->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&Invoke)), "Toolbar Invoke pattern");
		Require(Invoke->Invoke(), "Invoke toolbar confirmation");
		return;
	}
	ComPtr<IUIAutomationSelectionItemPattern> Selection;
	Require(Item->GetCurrentPatternAs(UIA_SelectionItemPatternId, IID_PPV_ARGS(&Selection)), "SelectionItem pattern");
	if (!Selection)
		throw std::runtime_error("Item has no SelectionItem pattern");
	Require(Selection->Select(), "Select item");
	BOOL Selected = FALSE;
	const auto Limit = GetTickCount64() + 2000;
	do
		Require(Selection->get_CurrentIsSelected(&Selected), "Read selected item");
	while (!Selected && GetTickCount64() < Limit);
	if (!Selected)
		throw std::runtime_error("Item was not selected");
	Require(Selection->Select(), "Repeat item selection");
}

void CheckRemoteGridSelection(IUIAutomationElement& Root)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IUIAutomationGridPattern> Grid;
	ComPtr<IUIAutomationElement> Cell;
	ComPtr<IUIAutomationSelectionItemPattern> Selection;
	if (FAILED(Root.GetCurrentPatternAs(UIA_GridPatternId, IID_PPV_ARGS(&Grid))) || !Grid || FAILED(Grid->GetItem(2, 1, &Cell)) || !Cell ||
		FAILED(Cell->GetCurrentPatternAs(UIA_SelectionItemPatternId, IID_PPV_ARGS(&Selection))) || !Selection || Selection->Select() != S_OK)
		throw std::runtime_error("Grid cell did not accept selection.");
	BOOL Selected = FALSE;
	const auto Until = GetTickCount64() + 2000;
	while (!Selected && GetTickCount64() < Until)
		if (FAILED(Selection->get_CurrentIsSelected(&Selected)))
			throw std::runtime_error("Cannot read selected grid cell.");
	if (!Selected || Selection->Select() != S_OK)
		throw std::runtime_error("Repeated grid selection failed.");
}

int ReadAccessibilityIdentity(HWND Window, std::wstring_view Mode)
{
	std::exception_ptr Failure;
	std::thread Worker(
		[&]
		{
			const auto Initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
			try
			{
				const auto CheckResult = [](HRESULT Code, const char* Operation)
				{
					if (FAILED(Code))
						throw std::system_error(static_cast<int>(Code), std::system_category(), Operation);
				};
				CheckResult(Initialized, "Identity client MTA initialization");
				{
					using Microsoft::WRL::ComPtr;
					ComPtr<IUIAutomation> Automation;
					CheckResult(
						CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Automation)), "Identity client creation");
					ComPtr<IUIAutomationElement> Root, Item;
					CheckResult(Automation->ElementFromHandle(Window, &Root), "Identity root acquisition");
					if (!Root)
						throw std::runtime_error("Identity root missing.");
					if (Mode == L"--accessibility-write-edit")
					{
						ComPtr<IUIAutomationValuePattern> Value;
						CheckResult(Root->GetCurrentPatternAs(UIA_ValuePatternId, IID_PPV_ARGS(&Value)), "Edit Value pattern");
						if (!Value)
							throw std::runtime_error("Missing edit Value pattern.");
						const auto Text = SysAllocString(L"42");
						if (!Text)
							throw std::bad_alloc();
						const auto Written = Value->SetValue(Text);
						SysFreeString(Text);
						CheckResult(Written, "Edit SetValue");
					}
					else if (Mode == L"--accessibility-grid-selection")
						CheckRemoteGridSelection(*Root.Get());
					else if (Mode == L"--accessibility-item-input")
						CheckRemoteItemInput(*Automation.Get(), *Root.Get(), Window);
					else if (Mode == L"--accessibility-virtual-report")
						ReadVirtualReport(*Automation.Get(), *Root.Get(), Window);
					else if (Mode == L"--accessibility-custom-report")
						CheckCustomReport(*Automation.Get(), *Root.Get());
					else if (Mode == L"--accessibility-proxy-text")
						ReadProxyText(Window, *Automation.Get(), *Root.Get());
					else
					{
						struct TValue
						{
							VARIANT Value{};
							~TValue()
							{
								VariantClear(&Value);
							}
						};
						const auto Read = [&](IUIAutomationElement& Element, const char* Part)
						{
							bool Framework = false;
							for (const auto Property : { UIA_NamePropertyId, UIA_FrameworkIdPropertyId, UIA_ControlTypePropertyId })
							{
								TValue Result;
								const auto Code = Element.GetCurrentPropertyValue(Property, &Result.Value);
								std::printf("ACCESSIBILITY_IDENTITY part=%s property=%d hr=%08lx type=%u text=[%ls] number=%ld\n", Part, Property,
									static_cast<unsigned long>(Code), static_cast<unsigned>(Result.Value.vt),
									Result.Value.vt == VT_BSTR && Result.Value.bstrVal ? Result.Value.bstrVal : L"",
									Result.Value.vt == VT_I4 ? Result.Value.lVal : 0);
								CheckResult(Code, "Identity property read");
								if (Property == UIA_FrameworkIdPropertyId)
									Framework = Result.Value.vt == VT_BSTR && Result.Value.bstrVal &&
										std::wstring_view(Result.Value.bstrVal, SysStringLen(Result.Value.bstrVal)) == L"DCL";
							}
							struct TArray
							{
								SAFEARRAY* Value = nullptr;
								~TArray()
								{
									if (Value)
										SafeArrayDestroy(Value);
								}
							} Runtime;
							CheckResult(Element.GetRuntimeId(&Runtime.Value), "Identity runtime ID");
							const auto Values = AccessibleClientRuntime(Runtime.Value);
							if (Values.empty())
								throw std::runtime_error("Identity runtime ID is empty.");
							std::printf("ACCESSIBILITY_IDENTITY part=%s runtime=", Part);
							for (const auto Value : Values)
								std::printf("%d,", Value);
							std::puts("");
							return Framework;
						};
						const auto RootIsDcl = Read(*Root.Get(), "root");
						TValue Name;
						Name.Value.vt = VT_BSTR;
						Name.Value.bstrVal = SysAllocString(L"runtime item");
						if (!Name.Value.bstrVal)
							throw std::bad_alloc();
						ComPtr<IUIAutomationCondition> Condition;
						CheckResult(Automation->CreatePropertyCondition(UIA_NamePropertyId, Name.Value, &Condition), "Identity item condition");
						CheckResult(Root->FindFirst(TreeScope_Children, Condition.Get(), &Item), "Identity named item acquisition");
						if (!Item)
							throw std::runtime_error("Identity named item missing.");
						const auto ItemIsDcl = Read(*Item.Get(), "item");
						if (!RootIsDcl || !ItemIsDcl)
							throw std::runtime_error("Identity root and named item must report DCL.");
					}
				}
			}
			catch (...)
			{
				Failure = std::current_exception();
			}
			if (SUCCEEDED(Initialized))
				CoUninitialize();
		});
	Worker.join();
	if (Failure)
		std::rethrow_exception(Failure);
	if (Mode == L"--accessibility-identity")
		std::puts("ACCESSIBILITY_IDENTITY_PASS root=DCL item=DCL lookup=Name");
	return 0;
}
