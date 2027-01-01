// Count C++ exceptions raised on the fixture thread, including ones caught by a provider.
class TProviderExceptionCounter
{
public:
	TProviderExceptionCounter()
	{
		Handle_ = AddVectoredExceptionHandler(1, Observe);
		CHECK(Handle_);
		Active_ = this;
	}

	~TProviderExceptionCounter()
	{
		Active_ = nullptr;
		if (Handle_)
			RemoveVectoredExceptionHandler(Handle_);
	}

	unsigned Count = 0;

private:
	static LONG CALLBACK Observe(EXCEPTION_POINTERS* Info)
	{
		if (Active_ && Info->ExceptionRecord->ExceptionCode == 0xE06D7363u)
			++Active_->Count;
		return EXCEPTION_CONTINUE_SEARCH;
	}

	inline static thread_local TProviderExceptionCounter* Active_ = nullptr;
	void* Handle_;
};

void AccessibilityErasedToolbarButtons()
{
	struct TErasedToolbarTag
	{
	};

	TNativeFixtureLease<TErasedToolbarTag> F;
	auto& Form = *F.Host();
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	auto& First = Bar.AddItem(TToolBarButtonStyle::Push);
	auto& Second = Bar.AddItem(TToolBarButtonStyle::Check);
	RealizeHost(Form, TDesktopPolicy::Hidden);
	TAccessibilityEventClient Listener(Bar.GetHandle());
	CHECK(Listener.Code == S_OK && UiaClientsAreListening());
	auto Root = NativeAccessibleRaw(Bar);
	std::array Buttons{ ToolbarChild(*Root.Get(), 0), ToolbarChild(*Root.Get(), 1) };
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment;
	CHECK(Buttons[0].As(&Fragment) == S_OK);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Buttons[0].Get(), UIA_InvokePatternId);
	{
		TProviderExceptionCounter Counter;
		Bar.Erase(First);
		Bar.Erase(Second);
		Detail::TNativeAccessibilityTestAccess::Drain();
		Microsoft::WRL::ComPtr<IRawElementProviderFragment> Child;
		CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Child) == UIA_E_ELEMENTNOTAVAILABLE && !Child);
		for (const auto& Button : Buttons)
		{
			VARIANT Value{};
			CHECK(Button->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
			VariantClear(&Value);
		}
		CHECK(Invoke && Invoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE);
		std::printf("ACCESSIBILITY_ERASED_TOOLBAR first_chance=%u\n", Counter.Count);
		CHECK(Counter.Count == 0);
	}
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
}

struct TToolbarAccessibleReadChange
{
	TComponentRef<TToolBar> Bar;
	TComponentRef<TToolBarButton> Item;
	TComponentRef<TForm> Form;
	unsigned Operation;
	bool Armed = true, Called = false;
};

LRESULT CALLBACK ToolbarAccessibleReadChange(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
{
	const auto Result = DefSubclassProc(Window, Message, W, L);
	auto& Change = *reinterpret_cast<TToolbarAccessibleReadChange*>(Data);
	if (Message == TB_GETITEMRECT && Change.Armed)
	{
		Change.Armed = false;
		Change.Called = true;
		switch (Change.Operation)
		{
			case 0:
				Change.Item.Get()->SetLocalCaption(L"replacement");
				break;
			case 1:
				Change.Bar.Get()->SetGeometry(TChildGeometry{ { 0, 0 }, 300, 36 });
				break;
			case 2:
				Change.Item.Get()->SetStyle(TToolBarButtonStyle::Check);
				break;
			case 3:
				Change.Bar.Get()->Erase(*Change.Item.Get());
				break;
			case 4:
				Change.Bar.Get()->ReleaseHandle();
				break;
			case 5:
				Change.Form.Get()->Erase(*Change.Bar.Get());
				break;
		}
	}
	if (Message == WM_NCDESTROY)
		RemoveWindowSubclass(Window, ToolbarAccessibleReadChange, Id);
	return Result;
}

void AccessibilityToolbarCurrentness()
{
	AccessibilityErasedToolbarButtons();
	using Microsoft::WRL::ComPtr;
	for (unsigned Operation = 0; Operation < 6; ++Operation)
	{
		struct TToolbarCurrentTag
		{
		};

		TNativeFixtureLease<TToolbarCurrentTag> F;
		auto& Form = *F.Host();
		auto& Bar = Form.Create<TToolBar>();
		Bar.Parent = &Form;
		Bar.Align = TAlign::None;
		Bar.SetGeometry(TChildGeometry{ { 0, 0 }, 420, 40 });
		Bar.SetShowCaptions(true);
		auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
		Item.SetLocalCaption(L"original");
		{
			TToolbarAccessibleBoundary Boundary("currentness-native-creation");
			Form.Realize();
		}
		ApplyDesktop(Form.GetHandle(), TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(Bar), Held = ToolbarChild(*Raw.Get(), 0);
		TToolbarAccessibleReadChange Change{ TComponentRef<TToolBar>(Bar), TComponentRef<TToolBarButton>(Item), TComponentRef<TForm>(Form),
			Operation };
		const auto Window = Bar.GetHandle();
		CHECK(SetWindowSubclass(Window, ToolbarAccessibleReadChange, 9143, reinterpret_cast<DWORD_PTR>(&Change)));
		HRESULT Code;
		{
			TToolbarAccessibleBoundary Boundary("reentrant-item-read");
			VARIANT Value{};
			Code = Held->GetPropertyValue(UIA_NamePropertyId, &Value);
			VariantClear(&Value);
		}
		if (IsWindow(Window))
			CHECK(RemoveWindowSubclass(Window, ToolbarAccessibleReadChange, 9143));
		std::printf("ACCESSIBILITY_TOOLBAR_CURRENTNESS operation=%u fired=%d hr=%08lx expected=%08lx dpi=%u\n", Operation, Change.Called,
			static_cast<unsigned long>(Code), static_cast<unsigned long>(UIA_E_ELEMENTNOTAVAILABLE), GetDpiForWindow(Form.GetHandle()));
		CHECK(Change.Called && Code == UIA_E_ELEMENTNOTAVAILABLE);
		if (Operation < 2)
			ToolbarText(*Held.Get(), UIA_NamePropertyId, Operation ? L"original" : L"replacement");
		else
		{
			VARIANT Value{};
			CHECK(Held->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
			VariantClear(&Value);
		}
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		if (Failures)
			throw TScenarioFailure{};
	}
	std::puts("ACCESSIBILITY_TOOLBAR_CURRENTNESS_COMPLETE caption=1 geometry=1 kind=1 remove=1 release=1 dispose=1 no_superseded_answer=1");
}
