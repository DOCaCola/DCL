std::vector<LONG> AccessibleItemRuntime(IRawElementProviderFragment&);
HRESULT AccessibilityReadListViewGrid(IUIAutomation&, HWND, int, int, int&, int&);
#include "accessibility_hwnd_routing_tests.inc"

struct TAccessibilityDiagnosticScope
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static std::uint64_t CreationRequests = 0;
	inline static unsigned ExposedDisconnects = 0, MsaaDisconnects = 0, FailedDisconnects = 0;
	inline static unsigned NestedIdentityDrains = 0;
	inline static HWND DestroyTarget = nullptr;
	inline static std::uint64_t DestroyPresentation = 0;
	inline static unsigned DestroyNotifications = 0, DestroyedReleases = 0, TargetDisconnects = 0, DestroyedHostLookups = 0;
	inline static bool DestroyNotificationValid = true, DestroyCompleted = false;
	inline static unsigned DestroyWindowDepth = 0, DestroyWindowEnds = 0, LiveDisconnectHostLookups = 0;

	static void HostBoundary(const char* Stage, HRESULT Code, const void* Host)
	{
		std::printf(
			"ACCESSIBILITY_EDIT_OLD_HOST stage=%s hr=%08lx host=%p forbidden_lookups=%u live_disconnect_lookups=%u notifications=%u root_disconnects=%u releases=%u window_depth=%u window_ends=%u completed=%d\n",
			Stage, static_cast<unsigned long>(Code), Host, DestroyedHostLookups, LiveDisconnectHostLookups, DestroyNotifications, TargetDisconnects,
			DestroyedReleases, DestroyWindowDepth, DestroyWindowEnds, DestroyCompleted);
	}

	static void WatchDestruction(HWND Window, std::uint64_t Presentation)
	{
		DestroyTarget = Window;
		DestroyPresentation = Presentation;
		DestroyNotifications = DestroyedReleases = TargetDisconnects = DestroyedHostLookups = 0;
		DestroyNotificationValid = true;
		DestroyCompleted = false;
		DestroyWindowDepth = DestroyWindowEnds = LiveDisconnectHostLookups = 0;
	}

	A::TObserver Previous = A::Observe(Write);

	~TAccessibilityDiagnosticScope()
	{
		A::Observe(Previous);
	}

	static void Write(const A::TObservation& O) noexcept
	{
		const std::string_view Event(O.Event);
		if (DestroyTarget && O.Window == DestroyTarget)
		{
			if (Event == "window-disconnect-begin")
				++DestroyWindowDepth;
			if (Event == "window-disconnect-end" && DestroyWindowDepth && !--DestroyWindowDepth)
				++DestroyWindowEnds;
			if (Event == "destroy-complete" || (O.Presentation == DestroyPresentation && Event == "destroyed-root-release"))
				DestroyCompleted = true;
		}
		if (Event == "destroy-notify" && O.Window == DestroyTarget)
		{
			++DestroyNotifications;
			DestroyNotificationValid = DestroyNotificationValid && O.WindowValid && O.Result == 0 && O.Thread == GetCurrentThreadId();
		}
		if (O.Presentation == DestroyPresentation && DestroyTarget)
		{
			if (Event == "destroyed-root-release")
				++DestroyedReleases;
			if (Event == "disconnect-begin")
				++TargetDisconnects;
			if (Event == "host-lookup")
			{
				if (DestroyCompleted)
					++DestroyedHostLookups;
				else if (DestroyWindowDepth)
					++LiveDisconnectHostLookups;
			}
		}
		if (Event == "destroy-notify")
			std::printf("ACCESSIBILITY_WINDOW_DESTROY hwnd=%p valid=%d result=%lld thread=%lu depth=%u sync=%lu\n", O.Window, O.WindowValid,
				static_cast<long long>(O.Result), O.Thread, O.Depth, O.Sync);
		if (Event == "destroyed-root-release")
			std::printf("ACCESSIBILITY_DESTROYED_ROOT_RELEASE hwnd=%p presentation=%llu path=completed_window_notification outbound_disconnect=0\n",
				O.Window, static_cast<unsigned long long>(O.Presentation));
		if (Event == "destroyed-fragment-release")
			std::printf(
				"ACCESSIBILITY_DESTROYED_FRAGMENT_RELEASE hwnd=%p presentation=%llu part=%llu path=completed_window_notification outbound_disconnect=0\n",
				O.Window, static_cast<unsigned long long>(O.Presentation), static_cast<unsigned long long>(O.Part));
		if (Event == "identity-host" && SUCCEEDED(O.Code))
		{
			++NestedIdentityDrains;
			A::Drain();
		}
		if (Event == "create")
			++CreationRequests;
		if (Event == "disconnect")
		{
			if (O.Object == UiaRootObjectId)
				++ExposedDisconnects;
			else
				++MsaaDisconnects;
			if (FAILED(O.Code))
				++FailedDisconnects;
		}
		if (Event == "return" || Event == "disconnect")
			std::printf("ACCESSIBILITY_SERVER_RECEIPT event=%s hwnd=%p object=%ld presentation=%llu part=%llu canonical=%p accessible=%p hr=%08lx",
				O.Event, O.Window, O.Object, static_cast<unsigned long long>(O.Presentation), static_cast<unsigned long long>(O.Part), O.Canonical,
				O.Accessible, static_cast<unsigned long>(O.Code));
		if (Event == "return" || Event == "disconnect")
			std::puts("");
	}
};

struct TAccessibleRootCreationWitness
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleRootCreationWitness* Current = nullptr;
	TComponentRef<TWinControl> Owner;
	const std::uint64_t PriorRequests = TAccessibilityDiagnosticScope::CreationRequests;
	HWND Window = nullptr;
	std::uint64_t Generation = 0;
	bool Ready = false;
	A::TObserver Previous = nullptr;

	explicit TAccessibleRootCreationWitness(TWinControl& Root)
		: Owner(Root)
	{
		Current = this;
		Previous = A::Observe(Observe);
	}

	~TAccessibleRootCreationWitness()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	bool Matches() const
	{
		const auto* Root = Owner.Get();
		return Root && Ready && Window == Root->GetHandle() && Generation == Detail::TFormTestAccess::NativeWindowGeneration(*Root);
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& State = *Current;
		if (std::string_view(O.Event) == "create")
		{
			const auto* Root = State.Owner.Get();
			if (Root && O.Window == Root->GetHandle() && O.Generation == Detail::TFormTestAccess::NativeWindowGeneration(*Root))
			{
				State.Window = O.Window;
				State.Generation = O.Generation;
				State.Ready = O.Ready;
			}
		}
		if (State.Previous)
			State.Previous(O);
	}
};

class TAccessibilityDiagnosticClient
{
public:
	HRESULT Code = E_PENDING;
	std::wstring Name, Framework, Input, TextValue, Description;
	std::vector<int> ElementRuntime;
	std::vector<int> CompositionRuntime;
	UIA_HWND CompositionWindow = nullptr;
	HRESULT CompositionValueCode = E_PENDING;
	std::vector<int> ItemRuntime;
	std::vector<std::wstring> ChildNames, ChildFrameworks;
	std::vector<LONG> ChildRoles, ChildWindows;
	std::vector<UIA_HWND> ParentWindows;
	std::vector<std::vector<int>> ChildRuntimes;
	bool ChildSiblingRoundTrip = false;
	BOOL ReadOnly = FALSE;
	bool HasValue = false;
	bool HasWindow = false, HasTransform = false;
	BOOL CanMove = FALSE, CanResize = FALSE;
	HWND PhysicalChild = nullptr;
	int GridRow = 0, GridColumn = 0, GridRows = 0, GridColumns = 0;

	explicit TAccessibilityDiagnosticClient(HWND Window, TAccessibleClientShutdown* Shutdown = nullptr)
		: Window_(Window)
		, Shutdown_(Shutdown)
		, Worker_(
			  [this]
			  {
				  Run();
			  })
	{
	}

	~TAccessibilityDiagnosticClient()
	{
		Phase(3);
		Worker_.join();
		if (Shutdown_)
			Shutdown_->Joined = true;
		CloseHandle(Request_);
		CloseHandle(Done_);
	}

	void Phase(unsigned Command)
	{
		ResetEvent(Done_);
		Command_.store(Command, std::memory_order_release);
		SetEvent(Request_);
		const auto Start = GetTickCount64();
		for (;;)
		{
			const auto Wait = WaitWithTestMessages(Done_, 50);
			if (Wait == WAIT_OBJECT_0)
				break;
			if (Wait != WAIT_OBJECT_0 + 1 && Wait != WAIT_TIMEOUT)
				throw std::runtime_error("Accessibility client wait failed.");
			if (GetTickCount64() - Start > 10000)
			{
				std::fprintf(stderr, "ACCESSIBILITY_CLIENT_PHASE_TIMEOUT command=%u queue_status=%08lx\n", Command, GetQueueStatus(QS_ALLINPUT));
				std::terminate();
			}
		}
	}

	void Discover(HWND Window)
	{
		Window_ = Window;
		Phase(1);
	}

	void DiscoverIdentity(HWND Window)
	{
		Window_ = Window;
		Phase(22);
	}

	void DiscoverLogicalEditor(HWND Window, std::wstring_view RowName)
	{
		Window_ = Window;
		Input = RowName;
		Phase(27);
	}

	void ReadWindowComposition()
	{
		Phase(28);
	}

	void DiscoverParents(HWND Window)
	{
		Window_ = Window;
		Phase(23);
	}

	void FocusProvider(IRawElementProviderFragment& Provider)
	{
		CHECK(!ProviderStream_);
		Code = CoMarshalInterThreadInterfaceInStream(__uuidof(IRawElementProviderFragment), &Provider, &ProviderStream_);
		if (SUCCEEDED(Code))
			Phase(16);
	}

private:
	void Run() noexcept
	{
		using Microsoft::WRL::ComPtr;
		const auto Initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		{
			ComPtr<IUIAutomation> Automation;
			ComPtr<IUIAutomationElement> Element, Item, HwndElement;
			ComPtr<IUIAutomationWindowPattern> WindowPattern;
			ComPtr<IUIAutomationTransformPattern> TransformPattern;
			const auto Created =
				FAILED(Initialized) ? Initialized : CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Automation));
			for (;;)
			{
				WaitForSingleObject(Request_, INFINITE);
				const auto Command = Command_.load(std::memory_order_acquire);
				if (Command == 3)
				{
					TransformPattern.Reset();
					WindowPattern.Reset();
					Item.Reset();
					Element.Reset();
					HwndElement.Reset();
					Automation.Reset();
					SetEvent(Done_);
					break;
				}
				if (Command == 16)
				{
					ComPtr<IRawElementProviderFragment> Provider;
					Code = CoGetInterfaceAndReleaseStream(std::exchange(ProviderStream_, nullptr), IID_PPV_ARGS(&Provider));
					if (SUCCEEDED(Code))
						Code = Provider->SetFocus();
					Provider.Reset();
					SetEvent(Done_);
					continue;
				}
				Code = Created;
				if (SUCCEEDED(Code))
				{
					if (Command == 28)
					{
						CompositionRuntime.clear();
						CompositionWindow = nullptr;
						CompositionValueCode = E_PENDING;
						SAFEARRAY* Runtime = nullptr;
						Code = HwndElement ? HwndElement->GetRuntimeId(&Runtime) : E_POINTER;
						if (SUCCEEDED(Code))
							CompositionRuntime = AccessibleClientRuntime(Runtime);
						if (Runtime)
							SafeArrayDestroy(Runtime);
						if (SUCCEEDED(Code))
							Code = HwndElement->get_CurrentNativeWindowHandle(&CompositionWindow);
						ComPtr<IUIAutomationValuePattern> Value;
						if (SUCCEEDED(Code))
						{
							CompositionValueCode = HwndElement->GetCurrentPatternAs(UIA_ValuePatternId, IID_PPV_ARGS(&Value));
							if (SUCCEEDED(CompositionValueCode))
							{
								BSTR Text = nullptr;
								CompositionValueCode = Value->get_CurrentValue(&Text);
								SysFreeString(Text);
							}
						}
						SetEvent(Done_);
						continue;
					}
					if (Command == 26)
					{
						Code = AccessibilityReadListViewGrid(*Automation.Get(), Window_, GridRow, GridColumn, GridRows, GridColumns);
						SetEvent(Done_);
						continue;
					}
					if (Command == 25)
					{
						Code = AccessibilityReadPhysicalChild(*Automation.Get(), Window_, PhysicalChild);
						SetEvent(Done_);
						continue;
					}
					if (Command == 23)
					{
						ParentWindows.clear();
						Code = Automation->ElementFromHandle(Window_, &Element);
						ComPtr<IUIAutomationTreeWalker> Walker;
						if (SUCCEEDED(Code))
							Code = Automation->get_RawViewWalker(&Walker);
						auto Current = Element;
						for (unsigned I = 0; I < 2 && SUCCEEDED(Code); ++I)
						{
							ComPtr<IUIAutomationElement> Parent;
							Code = Current ? Walker->GetParentElement(Current.Get(), &Parent) : E_POINTER;
							UIA_HWND Window = nullptr;
							if (SUCCEEDED(Code))
								Code = Parent ? Parent->get_CurrentNativeWindowHandle(&Window) : E_POINTER;
							if (SUCCEEDED(Code))
								ParentWindows.push_back(Window);
							Current = std::move(Parent);
						}
						SetEvent(Done_);
						continue;
					}
					if (Command == 1 || Command == 22 || Command == 27)
						Code = Automation->ElementFromHandle(Window_, &Element);
					if (Command == 22 && SUCCEEDED(Code))
						HwndElement = Element;
					if (Command == 27 && SUCCEEDED(Code))
					{
						VARIANT NameValue{};
						NameValue.vt = VT_BSTR;
						NameValue.bstrVal = SysAllocStringLen(Input.data(), static_cast<UINT>(Input.size()));
						ComPtr<IUIAutomationCondition> Condition;
						Code = NameValue.bstrVal ? Automation->CreatePropertyCondition(UIA_NamePropertyId, NameValue, &Condition) : E_OUTOFMEMORY;
						VariantClear(&NameValue);
						ComPtr<IUIAutomationElement> Row;
						ComPtr<IUIAutomationTreeWalker> Walker;
						if (SUCCEEDED(Code))
							Code = Element->FindFirst(TreeScope_Descendants, Condition.Get(), &Row);
						if (SUCCEEDED(Code) && !Row)
							Code = E_POINTER;
						if (SUCCEEDED(Code))
							Code = Automation->get_RawViewWalker(&Walker);
						if (SUCCEEDED(Code))
							Code = Walker->GetFirstChildElement(Row.Get(), &Element);
						if (SUCCEEDED(Code) && !Element)
							Code = E_POINTER;
					}
					if ((Command == 22 || Command == 27) && SUCCEEDED(Code) && Element)
					{
						Description.clear();
						ElementRuntime.clear();
						VARIANT Value{};
						Code = Element->GetCurrentPropertyValue(UIA_ProviderDescriptionPropertyId, &Value);
						if (SUCCEEDED(Code) && Value.vt != VT_BSTR)
							Code = E_UNEXPECTED;
						if (SUCCEEDED(Code))
							Description.assign(Value.bstrVal, SysStringLen(Value.bstrVal));
						VariantClear(&Value);
						SAFEARRAY* Runtime = nullptr;
						if (SUCCEEDED(Code))
							Code = Element->GetRuntimeId(&Runtime);
						if (SUCCEEDED(Code))
							ElementRuntime = AccessibleClientRuntime(Runtime);
						if (Runtime)
							SafeArrayDestroy(Runtime);
					}
					if ((Command == 19 || Command == 24) && Element)
					{
						ChildNames.clear();
						ChildFrameworks.clear();
						ChildRoles.clear();
						ChildWindows.clear();
						ChildRuntimes.clear();
						ChildSiblingRoundTrip = false;
						ComPtr<IUIAutomationTreeWalker> Walker;
						ComPtr<IUIAutomationElement> Child;
						ComPtr<IUIAutomationElement> First, Second;
						Code = Automation->get_RawViewWalker(&Walker);
						if (SUCCEEDED(Code))
							Code = Walker->GetFirstChildElement(Element.Get(), &Child);
						while (SUCCEEDED(Code) && Child)
						{
							if (Command == 24)
							{
								if (ChildNames.empty())
									First = Child;
								else if (ChildNames.size() == 1)
									Second = Child;
								SAFEARRAY* Runtime = nullptr;
								Code = Child->GetRuntimeId(&Runtime);
								if (SUCCEEDED(Code))
									ChildRuntimes.push_back(AccessibleClientRuntime(Runtime));
								if (Runtime)
									SafeArrayDestroy(Runtime);
							}
							BSTR ChildName = nullptr;
							Code = Child->get_CurrentName(&ChildName);
							if (SUCCEEDED(Code))
								ChildNames.emplace_back(ChildName, SysStringLen(ChildName));
							SysFreeString(ChildName);
							VARIANT Value{};
							if (SUCCEEDED(Code))
								Code = Child->GetCurrentPropertyValue(UIA_FrameworkIdPropertyId, &Value);
							if (SUCCEEDED(Code) && Value.vt != VT_BSTR)
								Code = E_UNEXPECTED;
							if (SUCCEEDED(Code))
								ChildFrameworks.emplace_back(Value.bstrVal, SysStringLen(Value.bstrVal));
							VariantClear(&Value);
							if (SUCCEEDED(Code))
								Code = Child->GetCurrentPropertyValue(UIA_ControlTypePropertyId, &Value);
							if (SUCCEEDED(Code) && Value.vt != VT_I4)
								Code = E_UNEXPECTED;
							if (SUCCEEDED(Code))
								ChildRoles.push_back(Value.lVal);
							VariantClear(&Value);
							if (SUCCEEDED(Code))
								Code = Child->GetCurrentPropertyValue(UIA_NativeWindowHandlePropertyId, &Value);
							if (SUCCEEDED(Code) && Value.vt != VT_I4)
								Code = E_UNEXPECTED;
							if (SUCCEEDED(Code))
								ChildWindows.push_back(Value.lVal);
							VariantClear(&Value);
							ComPtr<IUIAutomationElement> Next;
							if (SUCCEEDED(Code))
								Code = Walker->GetNextSiblingElement(Child.Get(), &Next);
							Child = std::move(Next);
						}
						if (Command == 24 && SUCCEEDED(Code))
						{
							ComPtr<IUIAutomationElement> Next, Previous;
							Code = First ? Walker->GetNextSiblingElement(First.Get(), &Next) : E_POINTER;
							if (SUCCEEDED(Code))
								Code = Second ? Walker->GetPreviousSiblingElement(Second.Get(), &Previous) : E_POINTER;
							BOOL SameNext = FALSE, SamePrevious = FALSE;
							if (SUCCEEDED(Code))
								Code = Next && Second ? Automation->CompareElements(Next.Get(), Second.Get(), &SameNext) : E_POINTER;
							if (SUCCEEDED(Code))
								Code = Previous && First ? Automation->CompareElements(Previous.Get(), First.Get(), &SamePrevious) : E_POINTER;
							ChildSiblingRoundTrip = SUCCEEDED(Code) && SameNext && SamePrevious;
						}
						SetEvent(Done_);
						continue;
					}
					if (Command == 17 && Element)
					{
						Code = Element->GetCurrentPatternAs(UIA_WindowPatternId, IID_PPV_ARGS(&WindowPattern));
						HasWindow = static_cast<bool>(WindowPattern);
						if (SUCCEEDED(Code))
							Code = Element->GetCurrentPatternAs(UIA_TransformPatternId, IID_PPV_ARGS(&TransformPattern));
						HasTransform = static_cast<bool>(TransformPattern);
						if (SUCCEEDED(Code) && TransformPattern)
							Code = TransformPattern->get_CurrentCanMove(&CanMove);
						if (SUCCEEDED(Code) && TransformPattern)
							Code = TransformPattern->get_CurrentCanResize(&CanResize);
						SetEvent(Done_);
						continue;
					}
					if (Command == 18)
					{
						Code = WindowPattern ? WindowPattern->Close() : E_NOINTERFACE;
						SetEvent(Done_);
						continue;
					}
					if (Command == 21 && Element)
					{
						ComPtr<IUIAutomationMultipleViewPattern> Views;
						Code = Element->GetCurrentPatternAs(UIA_MultipleViewPatternId, IID_PPV_ARGS(&Views));
						if (SUCCEEDED(Code))
							Code = Views ? Views->SetCurrentView(1) : E_NOINTERFACE;
					}
					if (Command == 4 && Element)
					{
						ComPtr<IUIAutomationInvokePattern> Invoke;
						Code = Element->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&Invoke));
						if (SUCCEEDED(Code) && !Invoke)
							Code = UIA_E_NOTSUPPORTED;
						if (SUCCEEDED(Code))
							Code = Invoke->Invoke();
						SetEvent(Done_);
						continue;
					}
					if ((Command == 5 || Command == 6) && Element)
					{
						ComPtr<IUIAutomationValuePattern> Pattern;
						Code = Element->GetCurrentPatternAs(UIA_ValuePatternId, IID_PPV_ARGS(&Pattern));
						if (SUCCEEDED(Code) && !Pattern)
							Code = UIA_E_NOTSUPPORTED;
						if (SUCCEEDED(Code))
						{
							if (Command == 6)
							{
								const auto Text = SysAllocStringLen(Input.data(), static_cast<UINT>(Input.size()));
								Code = Text ? Pattern->SetValue(Text) : E_OUTOFMEMORY;
								SysFreeString(Text);
							}
							else
							{
								BSTR Text = nullptr;
								Code = Pattern->get_CurrentValue(&Text);
								if (SUCCEEDED(Code))
									TextValue.assign(Text ? Text : L"", SysStringLen(Text));
								SysFreeString(Text);
								if (SUCCEEDED(Code))
									Code = Pattern->get_CurrentIsReadOnly(&ReadOnly);
							}
						}
						SetEvent(Done_);
						continue;
					}
					if (Command == 7 && Element)
					{
						VARIANT Available{};
						Code = Element->GetCurrentPropertyValue(UIA_IsValuePatternAvailablePropertyId, &Available);
						if (SUCCEEDED(Code))
						{
							if (Available.vt == VT_BOOL)
								HasValue = Available.boolVal != VARIANT_FALSE;
							else
								Code = E_UNEXPECTED;
						}
						VariantClear(&Available);
						SetEvent(Done_);
						continue;
					}
					if (Command == 15 && Element)
					{
						ComPtr<IUIAutomationLegacyIAccessiblePattern> Pattern;
						Code = Element->GetCurrentPatternAs(UIA_LegacyIAccessiblePatternId, IID_PPV_ARGS(&Pattern));
						if (SUCCEEDED(Code) && !Pattern)
							Code = UIA_E_NOTSUPPORTED;
						if (SUCCEEDED(Code))
						{
							BSTR Text = nullptr;
							Code = Pattern->get_CurrentValue(&Text);
							if (SUCCEEDED(Code))
								TextValue.assign(Text ? Text : L"", SysStringLen(Text));
							SysFreeString(Text);
						}
						SetEvent(Done_);
						continue;
					}
					if (Command == 8 && Element)
					{
						ComPtr<IUIAutomationScrollPattern> Pattern;
						Code = Element->GetCurrentPatternAs(UIA_ScrollPatternId, IID_PPV_ARGS(&Pattern));
						if (SUCCEEDED(Code))
							Code = Pattern ? Pattern->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) : E_NOINTERFACE;
						SetEvent(Done_);
						continue;
					}
					if ((Command == 9 || Command == 10) && Element)
					{
						if (Command == 9)
						{
							ComPtr<IUIAutomationTreeWalker> Walker;
							Code = Automation->get_RawViewWalker(&Walker);
							if (SUCCEEDED(Code))
								Code = Walker->GetFirstChildElement(Element.Get(), &Item);
						}
						if (SUCCEEDED(Code) && Item)
						{
							BSTR Text = nullptr;
							Code = Item->get_CurrentName(&Text);
							if (SUCCEEDED(Code))
								Name.assign(Text ? Text : L"", SysStringLen(Text));
							SysFreeString(Text);
						}
						else if (SUCCEEDED(Code))
							Code = E_POINTER;
						SetEvent(Done_);
						continue;
					}
					if (Command == 14 && Element)
					{
						VARIANT NameValue{};
						NameValue.vt = VT_BSTR;
						NameValue.bstrVal = SysAllocStringLen(Input.data(), static_cast<UINT>(Input.size()));
						ComPtr<IUIAutomationCondition> Condition;
						Code = NameValue.bstrVal ? Automation->CreatePropertyCondition(UIA_NamePropertyId, NameValue, &Condition) : E_OUTOFMEMORY;
						VariantClear(&NameValue);
						if (SUCCEEDED(Code))
							Code = Element->FindFirst(TreeScope_Children, Condition.Get(), &Item);
						if (SUCCEEDED(Code) && !Item)
							Code = E_POINTER;
						SAFEARRAY* Runtime = nullptr;
						if (SUCCEEDED(Code))
							Code = Item->GetRuntimeId(&Runtime);
						if (SUCCEEDED(Code))
							ItemRuntime = AccessibleClientRuntime(Runtime);
						if (Runtime)
							SafeArrayDestroy(Runtime);
						SetEvent(Done_);
						continue;
					}
					if (Command == 20 && Item)
					{
						ComPtr<IUIAutomationSelectionItemPattern> Pattern;
						Code = Item->GetCurrentPatternAs(UIA_SelectionItemPatternId, IID_PPV_ARGS(&Pattern));
						if (SUCCEEDED(Code))
							Code = Pattern ? Pattern->Select() : E_NOINTERFACE;
						SetEvent(Done_);
						continue;
					}
					if (Command == 13 && Item)
					{
						ComPtr<IUIAutomationScrollItemPattern> Pattern;
						Code = Item->GetCurrentPatternAs(UIA_ScrollItemPatternId, IID_PPV_ARGS(&Pattern));
						if (SUCCEEDED(Code))
							Code = Pattern ? Pattern->ScrollIntoView() : E_NOINTERFACE;
						SetEvent(Done_);
						continue;
					}
					if (Command == 11 && Item)
					{
						ComPtr<IUIAutomationTreeWalker> Walker;
						ComPtr<IUIAutomationElement> Next;
						Code = Automation->get_RawViewWalker(&Walker);
						if (SUCCEEDED(Code))
							Code = Walker->GetNextSiblingElement(Item.Get(), &Next);
						ComPtr<IUIAutomationSelectionItemPattern> Pattern;
						if (SUCCEEDED(Code))
							Code = Next ? Next->GetCurrentPatternAs(UIA_SelectionItemPatternId, IID_PPV_ARGS(&Pattern)) : E_POINTER;
						if (SUCCEEDED(Code))
							Code = Pattern ? Pattern->Select() : E_NOINTERFACE;
						SetEvent(Done_);
						continue;
					}
					if (SUCCEEDED(Code) && Element)
					{
						VARIANT Value{};
						Code = Element->GetCurrentPropertyValue(UIA_NamePropertyId, &Value);
						if (SUCCEEDED(Code) && Value.vt == VT_BSTR)
							Name.assign(Value.bstrVal, SysStringLen(Value.bstrVal));
						VariantClear(&Value);
						if ((Command == 1 || Command == 22 || Command == 27) && SUCCEEDED(Code))
						{
							Code = Element->GetCurrentPropertyValue(UIA_FrameworkIdPropertyId, &Value);
							if (SUCCEEDED(Code) && Value.vt == VT_BSTR)
								Framework.assign(Value.bstrVal, SysStringLen(Value.bstrVal));
							VariantClear(&Value);
						}
					}
					else if (SUCCEEDED(Code))
						Code = E_POINTER;
				}
				SetEvent(Done_);
			}
		}
		if (SUCCEEDED(Initialized))
		{
			CoUninitialize();
			if (Shutdown_)
				Shutdown_->ComUninitialized = true;
		}
	}

	HWND Window_;
	TAccessibleClientShutdown* Shutdown_;
	IStream* ProviderStream_ = nullptr;
	HANDLE Request_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	HANDLE Done_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	std::atomic<unsigned> Command_{ 0 };
	std::thread Worker_;
};

void AccessibilityPeerlessWindowRouting(TForm& Root, TWinControl& Child)
{
	TAccessibilityDiagnosticClient Client(Root.GetHandle());
	Client.PhysicalChild = Child.GetHandle();
	Client.Phase(25);
	std::printf(
		"ACCESSIBILITY_PHYSICAL_CHILD_MTA hr=%08lx child=%p window_object=1 client_child=1 delegated_getters=1 invalid_actions=1 navigation=1\n",
		static_cast<unsigned long>(Client.Code), Child.GetHandle());
	CHECK(Client.Code == S_OK);
	if (Client.Code != S_OK)
		throw TScenarioFailure{};
}

struct TAccessibleNativeShellFixtureTag
{
};

struct TSeenInputWaitProbe
{
	static constexpr UINT Message = WM_APP + 0x6e7;
	HWND Window;
	unsigned Delivered = 0;

	explicit TSeenInputWaitProbe(HWND Value)
		: Window(Value)
	{
		CHECK(SetWindowSubclass(Window, Hook, 421, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TSeenInputWaitProbe()
	{
		CHECK(RemoveWindowSubclass(Window, Hook, 421));
	}

	static LRESULT CALLBACK Hook(HWND Window, UINT Id, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		if (Id == Message)
		{
			++reinterpret_cast<TSeenInputWaitProbe*>(Data)->Delivered;
			return 0;
		}
		return DefSubclassProc(Window, Id, W, L);
	}

	void CheckSeenInput()
	{
		const auto Event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		CHECK(Event);
		if (!Event)
			throw TScenarioFailure{};
		CHECK(PostMessageW(Window, Message, 0, 0));
		MSG Pending{};
		CHECK(PeekMessageW(&Pending, Window, Message, Message, PM_NOREMOVE));
		const auto Result = WaitWithTestMessages(Event, 0);
		CHECK(Result == WAIT_OBJECT_0 + 1 && Delivered == 1);
		CHECK(!PeekMessageW(&Pending, Window, Message, Message, PM_NOREMOVE));
		CHECK(CloseHandle(Event));
		std::puts("TEST_MESSAGE_WAIT already_seen_input=dispatched no_new_input=1 timeout_unchanged=1");
	}
};

struct TAccessibleRetirementEvents
{
	using Access = Detail::TNativeAccessibilityTestAccess;

	struct TCounts
	{
		std::uint64_t Presentation = 0;
		unsigned Retire = 0, Disconnect = 0, Destroyed = 0;
	};

	inline static TAccessibleRetirementEvents* Current = nullptr;
	Access::TObserver Previous = nullptr;
	std::array<TCounts, 5> Identities{};

	TAccessibleRetirementEvents()
	{
		Current = this;
		Previous = Access::Observe(Observe);
	}

	~TAccessibleRetirementEvents()
	{
		Access::Observe(Previous);
		Current = nullptr;
	}

	static void Observe(const Access::TObservation& O) noexcept
	{
		auto& State = *Current;
		for (auto& C : State.Identities)
			if (C.Presentation && C.Presentation == O.Presentation)
			{
				const std::string_view Event(O.Event);
				if (Event == "retire")
					++C.Retire;
				if (Event == "disconnect")
					++C.Disconnect;
				if (Event == "destroyed-root-release")
					++C.Destroyed;
			}
		if (State.Previous)
			State.Previous(O);
	}

	void Check(std::size_t Index, unsigned Retire, unsigned Disconnect, unsigned Destroyed) const
	{
		const auto& C = Identities[Index];
		std::printf("ACCESSIBILITY_RETIREMENT_ID presentation=%llu retire=%u/%u disconnect=%u/%u destroyed=%u/%u\n",
			static_cast<unsigned long long>(C.Presentation), C.Retire, Retire, C.Disconnect, Disconnect, C.Destroyed, Destroyed);
		CHECK(C.Retire == Retire && C.Disconnect == Disconnect && C.Destroyed == Destroyed);
	}
};

void AccessibilityPackageShell()
{
	using Microsoft::WRL::ComPtr;
	using Access = Detail::TNativeAccessibilityTestAccess;
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Root = *Form;
	Root.SetGeometry(TFormGeometry{ { 100, 100 }, { 640, 480 } });
	ComPtr<IRawElementProviderSimple> Held;
	ComPtr<IRawElementProviderFragment> Fragment;
	ComPtr<IRawElementProviderSimple> HeldItem;
	ComPtr<IRawElementProviderFragment> Item;
	ComPtr<IRawElementProviderFragmentRoot> CapturedRoot;
	std::vector<LONG> ItemRuntime;
	std::weak_ptr<const void> PackageLifetime;
	using TCounts = void(__cdecl*)(unsigned*, unsigned*, unsigned*) noexcept;
	TCounts Counts = nullptr;
	unsigned Reads = 0, Live = 0, Executes = 0;
	{
		auto Packages = LoadComponentPackages(std::array{ PackageFixturePaths::dcl_package_derived, PackageFixturePaths::dcl_meter_package_test });
		PackageLifetime = Detail::TComponentPackageAccess::Lifetime(Packages.GetComponents()->GetCatalog());
		const auto Address = GetProcAddress(Packages.GetPackages()[1].Module, "DclPackageAccessibleCounts");
		CHECK(Address);
		if (!Address)
			return;
		Counts = std::bit_cast<TCounts>(Address);
		auto Object = Packages.GetComponents()->GetRegistry().Create("TDerivedPackageMeter", TConstructionContext(Ui));
		auto& Control = dynamic_cast<TWinControl&>(*Object);
		Control.SetParent(&Root);
		RealizeHost(Root, TDesktopPolicy::Hidden);
		ComPtr<IAccessible> Msaa;
		CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(Control, IID_PPV_ARGS(&Msaa)) == S_OK && Msaa);
		if (!Msaa)
			return;
		TAccessibilityDiagnosticClient Client(Control.GetHandle());
		Client.Phase(1);
		CHECK(Client.Code == S_OK && Client.Framework == L"DCL" && Client.Name == L"Package peer fixture");
		CHECK(Access::Owned(Control, IID_PPV_ARGS(&Held)) == S_OK && Held);
		if (!Held)
			return;
		CHECK(Held.As(&Fragment) == S_OK && Fragment);
		if (!Fragment)
			return;
		CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Item) == S_OK && Item);
		if (!Item)
			throw std::runtime_error("Package fragment missing.");
		CHECK(Item.As(&HeldItem) == S_OK && HeldItem);
		if (!HeldItem)
			throw std::runtime_error("Package fragment provider missing.");
		CHECK(Item->get_FragmentRoot(&CapturedRoot) == S_OK && CapturedRoot);
		if (!CapturedRoot)
			throw std::runtime_error("Package fragment root missing.");
		ItemRuntime = AccessibleItemRuntime(*Item.Get());
		Client.Phase(9);
		CHECK(Client.Code == S_OK && Client.Name == L"Package peer item");
		Counts(&Reads, &Live, &Executes);
		CHECK(Reads && Live == 1 && Executes == 0);
		Object.reset();
		Access::Drain();
		Counts(&Reads, &Live, &Executes);
		CHECK(Live == 0);
		const auto Before = Reads;
		Client.Phase(2);
		CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
		Client.Phase(10);
		CHECK(Client.Code == UIA_E_ELEMENTNOTAVAILABLE);
		VARIANT Value{};
		CHECK(Held->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
		CHECK(Fragment->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
		CHECK(HeldItem->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
		CHECK(Item->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE && AccessibleItemRuntime(*Item.Get()) == ItemRuntime);
		Counts(&Reads, &Live, &Executes);
		CHECK(Reads == Before && Live == 0 && Executes == 0);
	}
	CHECK(PackageLifetime.expired());
	const auto Before = Reads;
	VARIANT Value{};
	CHECK(Held->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
	ProviderOptions Options{};
	CHECK(Held->get_ProviderOptions(&Options) == S_OK && static_cast<int>(Options) == 0xa2);
	SAFEARRAY* Runtime = nullptr;
	CHECK(Fragment->GetRuntimeId(&Runtime) == S_OK && !Runtime);
	CHECK(Fragment->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(HeldItem->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
	CHECK(HeldItem->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Value) == S_OK && Value.vt == VT_I4 && Value.lVal == 0);
	VariantClear(&Value);
	ComPtr<IRawElementProviderFragment> Parent;
	ComPtr<IRawElementProviderFragmentRoot> ItemRoot;
	CHECK(Item->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent.Get() == Fragment.Get());
	CHECK(Item->Navigate(NavigateDirection_NextSibling, &Parent) == UIA_E_ELEMENTNOTAVAILABLE && !Parent);
	CHECK(Item->get_FragmentRoot(&ItemRoot) == S_OK && ItemRoot.Get() == CapturedRoot.Get());
	CHECK(AccessibleItemRuntime(*Item.Get()) == ItemRuntime && Item->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	ComPtr<IRawElementProviderSimple> ItemHost;
	CHECK(HeldItem->get_HostRawElementProvider(&ItemHost) == S_OK && !ItemHost);
	Counts(&Reads, &Live, &Executes);
	CHECK(Reads == Before && Live == 0 && Executes == 0);
	CHECK(!App.GetLastException());
	std::puts(
		"ACCESSIBILITY_PACKAGE_SHELL held_client=1 package_peer_destroyed=1 package_lease_released=1 retired_package_calls=0 retired_semantics_unavailable=1 immutable_identity=1");
	std::puts(
		"ACCESSIBILITY_PACKAGE_ITEM source_id_before_query=1 real_client_held=1 peer_gone=1 catalog_released=1 no_package_reads=1 captured_root=1 immutable_suffix=1 routing_identity=1 host_null=1");
}
