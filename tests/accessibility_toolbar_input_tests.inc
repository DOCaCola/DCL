void AccessibilityToolbarInput(TForm& Form, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;

	const auto Active = GetActiveWindow(), Capture = GetCapture();
	const auto Count = Form.GetControlCount();
	CHECK(GetFocus() == Other.GetHandle());
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	Bar.Align = TAlign::None;
	Bar.SetGeometry(TChildGeometry{ { 10, 60 }, 300, 32 });
	Bar.SetShowCaptions(true);
	Bar.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"First focus");
	Bar.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Second focus");
	Bar.Realize();
	auto Raw = NativeAccessibleRaw(Bar);
	auto First = ToolbarChild(*Raw.Get(), 0), Second = ToolbarChild(*Raw.Get(), 1);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Root) == S_OK && Raw.As(&Legacy) == S_OK);
	const auto State = [](IRawElementProviderSimple& P, bool Focused)
	{
		VARIANT V{};
		CHECK(P.GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &V) == S_OK && V.vt == VT_BOOL && (V.boolVal != VARIANT_FALSE) == Focused);
		VariantClear(&V);
		ComPtr<IAccessible> L;
		CHECK(P.QueryInterface(IID_PPV_ARGS(&L)) == S_OK);
		VARIANT Self{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		CHECK(L->get_accState(Self, &V) == S_OK && V.vt == VT_I4 && ((V.lVal & STATE_SYSTEM_FOCUSED) != 0) == Focused);
		VariantClear(&V);
	};
	{
		TAccessibilityEventClient Events(Bar.GetHandle(), true);
		CHECK(Events.Code == S_OK);
		const auto FirstId = Events.FirstChildRuntime(), SecondId = Events.ChildRuntime(1);
		const auto OtherId = Events.WindowRuntime(Other.GetHandle());
		CHECK(Events.Code == S_OK && !OtherId.empty());
		CHECK(!FirstId.empty() && !SecondId.empty() && FirstId != SecondId);
		TAccessibleInputEvents Emitted(Bar.GetHandle());
		const auto Delivered = [&](std::size_t Begin, const std::vector<int>& Runtime, const char* Phase)
		{
			Events.Wait(
				[&](const auto& V)
				{
					return std::any_of(V.begin() + Begin, V.end(),
						[&](const auto& E)
						{
							return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId &&
								E.Code == S_OK && E.Runtime == Runtime;
						});
				});
			CHECK(AccessibleFocusBoundary(Events, Begin, Runtime, Phase) >= 1);
		};
		const auto Check =
			[&](IRawElementProviderSimple& Expected, const std::vector<int>& Runtime, unsigned Raises, std::size_t Begin, const char* Phase)
		{
			ComPtr<IRawElementProviderFragment> Focus;
			ComPtr<IUnknown> Actual, Identity;
			CHECK(Root->GetFocus(&Focus) == S_OK && Focus && Focus.As(&Actual) == S_OK && Expected.QueryInterface(IID_PPV_ARGS(&Identity)) == S_OK &&
				Actual == Identity);
			VARIANT V{};
			CHECK(Legacy->get_accFocus(&V) == S_OK && V.vt == VT_DISPATCH && V.pdispVal);
			Actual.Reset();
			if (V.vt == VT_DISPATCH && V.pdispVal)
				CHECK(V.pdispVal->QueryInterface(IID_PPV_ARGS(&Actual)) == S_OK && Actual == Identity);
			VariantClear(&V);
			State(*First.Get(), &Expected == First.Get());
			State(*Second.Get(), &Expected == Second.Get());
			State(*Raw.Get(), false);
			CHECK(Emitted.Focus == Raises && Emitted.FocusPart == AccessibleClientPart(Runtime));
			Delivered(Begin, Runtime, Phase);
			CHECK(Emitted.Focus == Raises && GetFocus() == Bar.GetHandle());
		};
		NativeSendMessage(Bar.GetHandle(), TB_SETHOTITEM, 0, 0);
		CHECK(!Emitted.Focus);
		State(*First.Get(), false);
		auto Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Bar, Bar.GetHandle());
		Check(*First.Get(), FirstId, 1, Begin, "toolbar-gain");
		Begin = Events.Events().size();
		NativeSendMessage(Bar.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		Check(*Second.Get(), SecondId, 2, Begin, "toolbar-keyboard-hot");
		NativeSendMessage(Bar.GetHandle(), TB_SETHOTITEM, 1, 0);
		CHECK(Emitted.Focus == 2);
		Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Other, Other.GetHandle());
		Delivered(Begin, OtherId, "toolbar-loss");
		ComPtr<IRawElementProviderFragment> None;
		CHECK(Root->GetFocus(&None) == S_OK && !None);
		VARIANT V{};
		CHECK(Legacy->get_accFocus(&V) == S_OK && V.vt == VT_EMPTY);
		VariantClear(&V);
		const auto R = Bar.GetItemRect(0).value();
		NativeSendMessage(Bar.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(R.Left + R.Width / 2, R.Top + R.Height / 2));
		CHECK(GetFocus() == Other.GetHandle() && Emitted.Focus == 2);
		State(*First.Get(), false);
		State(*Second.Get(), false);
		State(*Raw.Get(), false);
		CHECK(Root->GetFocus(&None) == S_OK && !None);
		Events.Close();
	}
	const auto Window = Bar.GetHandle();
	const TComponentRef<TToolBar> Weak(Bar);
	Form.Erase(Bar);
	CHECK(!Weak && !IsWindow(Window) && Form.GetControlCount() == Count && A::PendingCommands(Form) == 0);
	CHECK(GetFocus() == Other.GetHandle() && GetActiveWindow() == Active && GetCapture() == Capture);
	std::puts(
		"ACCESSIBILITY_TOOLBAR_INPUT native_gain=1 keyboard_hot=1 loss=1 mouse_without_focus=1 explicit_raises=2 exact_parts=1 fresh_uia_msaa=1 client_current_previous=1");
}
