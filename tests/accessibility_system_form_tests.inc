struct TAccessibleSystemCloseObservation
{
	HWND Window;
	HANDLE Completed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	unsigned Closes = 0;

	explicit TAccessibleSystemCloseObservation(HWND W)
		: Window(W)
	{
		CHECK(Completed && SetWindowSubclass(Window, Hook, 421, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TAccessibleSystemCloseObservation()
	{
		if (IsWindow(Window))
			RemoveWindowSubclass(Window, Hook, 421);
		CloseHandle(Completed);
	}

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& State = *reinterpret_cast<TAccessibleSystemCloseObservation*>(Data);
		if (Message == WM_CLOSE)
			++State.Closes;
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_CLOSE)
			SetEvent(State.Completed);
		return Result;
	}

	void Wait()
	{
		const auto Start = GetTickCount64();
		while (WaitWithTestMessages(Completed, 50) != WAIT_OBJECT_0)
		{
			TNativeCallbackScope::Check("system accessible Close");
			if (GetTickCount64() - Start > 10000)
				throw std::runtime_error("System accessible Close message deadline.");
		}
	}
};

void TestAccessibleSystemClose(TForm& Root, const std::function<void()>& Settle, bool Closes)
{
	const auto InitialFailures = Failures;
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Window = Root.GetHandle(), Capture = GetCapture(), Active = GetActiveWindow();
	CHECK(Window && !IsWindowVisible(Window));
	auto Raw = NativeAccessibleRaw(Root);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	CHECK(Raw->GetPatternProvider(UIA_WindowPatternId, &Pattern) == S_OK && !Pattern);
	CHECK(Raw->GetPatternProvider(UIA_TransformPatternId, &Pattern) == S_OK && !Pattern);
	TAccessibleSystemCloseObservation Observation(Window);
	TAccessibleClientShutdown Shutdown;
	{
		TAccessibilityDiagnosticClient Client(Window, &Shutdown);
		Client.Phase(1);
		CHECK(Client.Code == S_OK);
		Client.Phase(17);
		std::printf("ACCESSIBILITY_SYSTEM_PATTERNS close=%d hr=%08lx window=%d transform=%d move=%d resize=%d\n", Closes,
			static_cast<unsigned long>(Client.Code), Client.HasWindow, Client.HasTransform, Client.CanMove, Client.CanResize);
		CHECK(Client.Code == S_OK && Client.HasWindow && Client.HasTransform);
		if (FAILED(Client.Code) || !Client.HasWindow)
			throw TScenarioFailure{};
		Client.Phase(18);
		CHECK(Client.Code == S_OK);
		if (FAILED(Client.Code))
			throw TScenarioFailure{};
		Observation.Wait();
		Settle();
		CHECK(!IsWindowVisible(Window) && GetCapture() == Capture);
		if (!Closes)
			CHECK(GetActiveWindow() == Active);
		else
			CHECK(GetActiveWindow() != Window);
		CHECK(Observation.Closes == 1 && Root.HandleAllocated() != Closes);
		VARIANT Value{};
		const auto RawCode = Raw->GetPropertyValue(UIA_NamePropertyId, &Value);
		VariantClear(&Value);
		Client.Phase(2);
		const HRESULT Expected = Closes ? static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE) : S_OK;
		CHECK(RawCode == Expected);
		CHECK(Client.Code == Expected);
		if (!Closes)
			CHECK(Root.GetHandle() == Window && IsWindow(Window));
		else
			CHECK(!IsWindow(Window));
	}
	CHECK(Shutdown.Joined && Shutdown.ComUninitialized);
	CHECK(GetCapture() == Capture);
	if (Failures == InitialFailures)
		std::printf(
			"ACCESSIBILITY_SYSTEM_CLOSE accepted=%d native_message_once=1 owned_patterns_absent=1 system_patterns_present=1 retained_lifetime=1 client_joined=1\n",
			Closes);
}

struct TAccessibleSystemFormTag
{
};

struct TExternalGeometryCallback
{
	std::function<void()> Move;
	unsigned Calls = 0;

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& State = *reinterpret_cast<TExternalGeometryCallback*>(Data);
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_MOVE && State.Move)
		{
			++State.Calls;
			auto Call = std::move(State.Move);
			State.Move = {};
			Call();
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		return Result;
	}
};
