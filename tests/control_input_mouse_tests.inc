#define INPUT_CHECK(E)                                                                                                                               \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TControlInputFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	TForm& Root = *Lease.Host();
	TPanel& Panel = Root.Create<TPanel>();

	explicit TControlInputFixture(std::string_view Failure = {})
		: Lease(Failure)
	{
		Panel.Parent = &Root;
		Panel.SetGeometry(TChildGeometry{ { 10, 10 }, 150, 90 });
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	static void Send(TWinControl& C, UINT M, WPARAM W = 0, int X = 5, int Y = 6)
	{
		NativeSendMessage(C.GetHandle(), M, W, MAKELPARAM(X, Y));
	}

	void Clean()
	{
		INPUT_CHECK(!GetCapture() && !Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

void ControlInputWheelAndContext()
{
	TControlInputFixture F;
	auto& View = F.Root.Create<TScrollBox>();
	View.Parent = &F.Root;
	View.SetGeometry(TChildGeometry{ { 10, 10 }, 200, 125 });
	F.Panel.Parent = &View;
	auto& Far = F.Root.Create<TPanel>();
	Far.Parent = &View;
	Far.SetGeometry(TChildGeometry{ { 0, 900 }, 50, 25 });
	auto& Graphic = F.Root.Create<TPaintBox>();
	Graphic.Parent = &F.Panel;
	Graphic.SetGeometry(TChildGeometry{ { 30, 30 }, 50, 30 });
	F.Realize();
	unsigned ChildCalls = 0, ParentCalls = 0, Contexts = 0;
	bool Consume = true;
	F.Panel.GetOnMouseWheel().BindRuntime(F.Root,
		[&](TComponent& Sender, const TMouseWheelArgs& Args, bool& Handled)
		{
			INPUT_CHECK(&Sender == &F.Panel && !Handled && Args.ClientPosition == (TPixelPoint{ 4, 9 }));
			INPUT_CHECK(Args.Delta == -WHEEL_DELTA / 2 && HasShiftState(Args.Shift, TShiftState::Control));
			INPUT_CHECK(Args.Horizontal == (ChildCalls == 0));
			++ChildCalls;
			Handled = Consume;
		});
	View.GetOnMouseWheel().BindRuntime(F.Root,
		[&](TComponent&, const TMouseWheelArgs&, bool&)
		{
			++ParentCalls;
		});
	POINT Screen{ 4, 9 };
	INPUT_CHECK(ClientToScreen(F.Panel.GetHandle(), &Screen));
	const auto Wheel = [&](UINT Message)
	{
		F.Send(F.Panel, Message, MAKEWPARAM(MK_CONTROL, static_cast<WORD>(-WHEEL_DELTA / 2)), Screen.x, Screen.y);
	};
	Wheel(WM_MOUSEHWHEEL);
	Wheel(WM_MOUSEWHEEL);
	INPUT_CHECK(ChildCalls == 2 && !ParentCalls && !View.GetScrollOffset().Y);
	Consume = false;
	Wheel(WM_MOUSEWHEEL);
	INPUT_CHECK(ChildCalls == 3 && ParentCalls == 1 && !View.GetScrollOffset().Y);
	Wheel(WM_MOUSEWHEEL);
	UINT Lines = 0;
	INPUT_CHECK(SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &Lines, 0));
	INPUT_CHECK(ChildCalls == 4 && ParentCalls == 2 && (View.GetScrollOffset().Y > 0) == (Lines != 0));
	View.SetScrollOffset({ 0, 0 });
	F.Panel.GetOnContextPopup().BindRuntime(F.Root,
		[&](TComponent& Sender, const TContextPopupArgs& Args, bool& Handled)
		{
			INPUT_CHECK(&Sender == &F.Panel && !Handled && Args.Keyboard == (Contexts == 2));
			INPUT_CHECK(Args.ClientPosition == (Args.Keyboard ? TPixelPoint{ -1, -1 } : TPixelPoint{ 4, 9 }));
			Handled = ++Contexts > 1;
		});
	const auto Source = reinterpret_cast<WPARAM>(F.Panel.GetHandle());
	F.Send(F.Panel, WM_CONTEXTMENU, Source, Screen.x, Screen.y);
	INPUT_CHECK(Contexts == 1);
	F.Send(F.Root, WM_CONTEXTMENU, Source, Screen.x, Screen.y);
	INPUT_CHECK(Contexts == 2);
	SetFocus(F.Panel.GetHandle());
	INPUT_CHECK(GetFocus() == F.Panel.GetHandle());
	F.Send(F.Root, WM_CONTEXTMENU, Source, -1, -1);
	INPUT_CHECK(Contexts == 3);
	unsigned GraphicCalls = 0;
	Graphic.GetOnMouseWheel().BindRuntime(F.Root,
		[&](TComponent& Sender, const TMouseWheelArgs& Args, bool& Handled)
		{
			INPUT_CHECK(&Sender == &Graphic && Args.ClientPosition == (TPixelPoint{ 3, 5 }));
			Handled = true;
			++GraphicCalls;
		});
	Graphic.GetOnContextPopup().BindRuntime(F.Root,
		[&](TComponent& Sender, const TContextPopupArgs& Args, bool& Handled)
		{
			INPUT_CHECK(&Sender == &Graphic && Args.ClientPosition == (TPixelPoint{ 3, 5 }));
			Handled = true;
			++GraphicCalls;
		});
	const auto Bounds = Graphic.GetNativeBounds().value();
	Screen = { Bounds.Left + 3, Bounds.Top + 5 };
	INPUT_CHECK(ClientToScreen(F.Panel.GetHandle(), &Screen));
	Wheel(WM_MOUSEWHEEL);
	F.Send(F.Panel, WM_CONTEXTMENU, Source, Screen.x, Screen.y);
	INPUT_CHECK(GraphicCalls == 2 && ChildCalls == 4 && Contexts == 3);

	F.Clean();
}

void ControlInputMouseTrace()
{
	TControlInputFixture F;
	auto& P = F.Panel;
	std::vector<std::string> Trace;
	std::optional<TMouseButton> Button;
	std::optional<TShiftState> Shift;
	TPixelPoint Position{};
	P.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("Click");
		});
	P.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("Double");
		});
	P.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			Trace.emplace_back(HasShiftState(A.Shift, TShiftState::Double) ? "DownDouble" : "Down");
			Button = A.Button;
			Shift = A.Shift;
			Position = A.ClientPosition;
		});
	P.GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			Trace.emplace_back("Up");
			Button = A.Button;
			Shift = A.Shift;
			Position = A.ClientPosition;
		});
	P.GetOnMouseEnter().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("Enter");
		});
	P.GetOnMouseLeave().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("Leave");
		});
	P.GetOnMouseMove().BindRuntime(F.Root,
		[&](TComponent&, const TMouseMoveArgs& A)
		{
			Trace.emplace_back("Move");
			Shift = A.Shift;
			Position = A.ClientPosition;
		});
	F.Realize();
	const auto Send = [&](UINT M, WPARAM W = 0, int X = 5, int Y = 6)
	{
		F.Send(P, M, W, X, Y);
	};
	INPUT_CHECK((GetClassLongPtrW(P.GetHandle(), GCL_STYLE) & CS_DBLCLKS) != 0);
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	INPUT_CHECK(GetCapture() == P.GetHandle());
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Click", "Up" }));
	INPUT_CHECK(!GetCapture());
	Send(WM_LBUTTONDBLCLK, MK_LBUTTON);
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Click", "Up", "Double", "DownDouble", "Up" }));
	Trace.clear();
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Up" }));
	Trace.clear();
	Send(WM_LBUTTONDBLCLK, MK_LBUTTON);
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Double", "DownDouble", "Up" }));
	Trace.clear();
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	Send(WM_MOUSEMOVE, MK_LBUTTON, -19, -27);
	Send(WM_LBUTTONUP, 0, -19, -27);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Move", "Up" }));
	INPUT_CHECK((Position == TPixelPoint{ -19, -27 } && !GetCapture()));
	for (const auto M : { WM_RBUTTONDOWN, WM_MBUTTONDOWN, WM_XBUTTONDOWN })
	{
		Trace.clear();
		const WPARAM W = M == WM_XBUTTONDOWN ? MAKEWPARAM(MK_XBUTTON1 | MK_CONTROL | MK_SHIFT, XBUTTON1) : 0;
		Send(M, W);
		INPUT_CHECK(!GetCapture());
		Send(M + 1, W);
		INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Up" }));
		INPUT_CHECK(Button == (M == WM_RBUTTONDOWN ? TMouseButton::Right : M == WM_MBUTTONDOWN ? TMouseButton::Middle : TMouseButton::X1));
		if (M == WM_XBUTTONDOWN)
			INPUT_CHECK(Shift && HasShiftState(*Shift, TShiftState::Control | TShiftState::Shift | TShiftState::X1Button));
	}
	Trace.clear();
	Send(WM_XBUTTONDOWN, MAKEWPARAM(MK_XBUTTON2, XBUTTON2));
	Send(WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON2));
	INPUT_CHECK(Button == TMouseButton::X2);
	Trace.clear();
	Send(WM_MOUSEMOVE);
	Send(WM_MOUSEMOVE);
	Send(WM_MOUSELEAVE);
	Send(WM_MOUSELEAVE);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Enter", "Move", "Move", "Leave" }));
	for (const auto Cancel : { WM_CANCELMODE, WM_CAPTURECHANGED })
	{
		Trace.clear();
		Send(WM_LBUTTONDOWN, MK_LBUTTON);
		if (Cancel == WM_CAPTURECHANGED)
		{
			SetCapture(F.Root.GetHandle());
			INPUT_CHECK(GetCapture() == F.Root.GetHandle());
		}
		else
			Send(Cancel);
		Send(WM_LBUTTONUP);
		INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Up" }));
		if (GetCapture() == F.Root.GetHandle())
			INPUT_CHECK(ReleaseCapture());
	}
	Trace.clear();
	P.Enabled = false;
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	Send(WM_LBUTTONUP);
	INPUT_CHECK(Trace.empty() && !GetCapture());
	P.Enabled = true;
	P.Visible = false;
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Click", "Up" }) && !GetCapture());
	P.Visible = true;
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	Send(WM_RBUTTONUP);
	INPUT_CHECK(GetCapture() == P.GetHandle());
	Send(WM_LBUTTONUP);
	INPUT_CHECK(!GetCapture());
	F.Clean();
	std::puts(
		"CONTROL_INPUT_TRACE click_before_up=1 double_before_down=1 double_second_click=0 buttons=5 capture=owned leave=once coordinates=signed");
}

void ControlInputMouseRetirement()
{
	for (unsigned Mutation = 0; Mutation < 8; ++Mutation)
	{
		TControlInputFixture F;
		auto* P = &F.Panel;
		const TComponentRef<TPanel> Source(*P);
		auto& Other = F.Root.Create<TPanel>();
		Other.Parent = &F.Root;
		Other.SetGeometry(TChildGeometry{ { 180, 10 }, 150, 90 });
		unsigned Down = 0, Click = 0, Up = 0;
		bool Nested = false;
		P->GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Click;
			});
		P->GetOnMouseUp().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Up;
			});
		P->GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Down;
				if (Nested)
					return;
				Nested = true;
				switch (Mutation)
				{
					case 0:
						F.Root.Erase(*P);
						break;
					case 1:
						P->ReleaseHandle();
						P->Realize();
						break;
					case 2:
						P->Parent = &Other;
						break;
					case 3:
						P->Enabled = false;
						break;
					case 4:
						P->Visible = false;
						break;
					case 5:
						P->Parent = nullptr;
						break;
					case 6:
						F.Root.Enabled = false;
						break;
					case 7:
						F.Send(*P, WM_LBUTTONDOWN, MK_LBUTTON);
						F.Send(*P, WM_LBUTTONUP);
						break;
				}
			});
		F.Realize();
		F.Send(*P, WM_LBUTTONDOWN, MK_LBUTTON);
		INPUT_CHECK(Down == (Mutation == 7 ? 2u : 1u) && Click == (Mutation == 7 ? 1u : 0u) && Up == (Mutation == 7 ? 1u : 0u));
		INPUT_CHECK(!GetCapture());
		if (Source && Source.Get()->HandleAllocated())
			F.Send(*Source.Get(), WM_LBUTTONUP);
		INPUT_CHECK(Click == (Mutation == 7 ? 1u : 0u));
		F.Root.Enabled = true;
		if (Source)
		{
			Source.Get()->Enabled = true;
			Source.Get()->Visible = true;
			Source.Get()->GetOnMouseDown().Clear();
		}
		F.Clean();
	}
	TControlInputFixture F;
	unsigned Click = 0, Up = 0;
	F.Panel.GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Up;
		});
	F.Panel.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Click;
			F.Panel.GetOnMouseUp().BindRuntime(F.Root,
				[&](TComponent&, const TMouseEventArgs&)
				{
					Up += 10;
				});
		});
	F.Realize();
	F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
	F.Send(F.Panel, WM_LBUTTONUP);
	INPUT_CHECK(Click == 1 && Up == 10);
	F.Clean();
	std::puts(
		"CONTROL_INPUT_RETIREMENT source_destroy=1 recreate=1 reparent=1 disable=1 hide=1 detach=1 parent_disable=1 nested=1 binding_snapshot=1");
}

void ControlInputRetirementChain()
{
	TControlInputFixture F;
	auto* P = &F.Panel;
	const TComponentRef<TPanel> Source(*P);
	auto& Survivor = F.Root.Create<TPanel>();
	Survivor.Parent = &F.Root;
	Survivor.SetGeometry(TChildGeometry{ { 180, 10 }, 150, 90 });
	unsigned Depth = 0, Down = 0, Click = 0, Up = 0, SurvivorClick = 0;
	P->GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Click;
		});
	P->GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Up;
		});
	P->GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Depth;
			++Down;
			if (Depth < 3)
				F.Send(*P, WM_LBUTTONDOWN, MK_LBUTTON);
			else
				F.Root.Erase(*P);
			--Depth;
		});
	Survivor.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++SurvivorClick;
		});
	F.Realize();
	F.Send(*P, WM_LBUTTONDOWN, MK_LBUTTON);
	INPUT_CHECK(!Source && Depth == 0 && Down == 3 && Click == 0 && Up == 0 && !GetCapture());
	F.Send(Survivor, WM_LBUTTONDOWN, MK_LBUTTON);
	F.Send(Survivor, WM_LBUTTONUP);
	INPUT_CHECK(SurvivorClick == 1 && !GetCapture());
	F.Clean();
	std::puts("CONTROL_INPUT_RETIREMENT_CHAIN depth=3 source=expired stale_tail=0 survivor_click=1");
}

void ControlInputNativeFamilies()
{
	TControlInputFixture F;
	WNDCLASSEXW ButtonBefore{ sizeof(ButtonBefore) }, StaticBefore{ sizeof(StaticBefore) };
	INPUT_CHECK(GetClassInfoExW(nullptr, L"BUTTON", &ButtonBefore) && GetClassInfoExW(nullptr, L"STATIC", &StaticBefore));
	auto& Button = F.Root.Create<TButton>();
	auto& Check = F.Root.Create<TCheckBox>();
	auto& Radio = F.Root.Create<TRadioButton>();
	auto& Group = F.Root.Create<TGroupBox>();
	auto& Radios = F.Root.Create<TRadioGroup>();
	auto& Text = F.Root.Create<TLabel>();
	auto& Edit = F.Root.Create<TTextEdit>();
	auto& Combo = F.Root.Create<TComboBox>();
	auto& List = F.Root.Create<TListBox>();
	for (auto* C : std::array<TWinControl*, 9>{ &Button, &Check, &Radio, &Group, &Radios, &Text, &Edit, &Combo, &List })
		C->Parent = &F.Root;
	Group.SetGeometry(TChildGeometry{ { 180, 10 }, 140, 90 });
	Radios.SetGeometry(TChildGeometry{ { 330, 10 }, 140, 90 });
	Text.SetGeometry(TChildGeometry{ { 180, 110 }, 140, 25 });
	Edit.SetGeometry(TChildGeometry{ { 180, 145 }, 140, 25 });
	const std::array<std::wstring_view, 2> Labels{ L"first", L"second" };
	Combo.SetStyle(TComboBoxStyle::DropDown);
	Combo.SetItems(Labels, 0);
	List.SetItems(Labels, 0);
	Radios.SetItems(Labels);
	unsigned ButtonCalls = 0, CheckCalls = 0, RadioClicks = 0, RadioDoubles = 0, GroupCalls = 0, GroupDoubles = 0, GroupSelections = 0, TextCalls = 0,
			 TextDoubles = 0;
	Button.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++ButtonCalls;
		});
	Check.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++CheckCalls;
		});
	Radio.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++RadioClicks;
		});
	Radio.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++RadioDoubles;
		});
	Group.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++GroupCalls;
		});
	Group.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++GroupDoubles;
		});
	Radios.GetOnSelectionChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++GroupSelections;
		});
	Text.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++TextCalls;
		});
	Text.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++TextDoubles;
		});
	std::vector<std::string> Selection;
	Combo.GetOnSelectionChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Selection.emplace_back("ComboSelection");
		});
	Combo.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Selection.emplace_back("ComboClick");
		});
	List.GetOnSelectionChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Selection.emplace_back("ListSelection");
		});
	List.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Selection.emplace_back("ListClick");
		});
	F.Realize();
	const auto Click = [](TWinControl& C)
	{
		TControlInputFixture::Send(C, WM_LBUTTONDOWN, MK_LBUTTON);
		TControlInputFixture::Send(C, WM_LBUTTONUP);
	};
	const auto Double = [](TWinControl& C)
	{
		TControlInputFixture::Send(C, WM_LBUTTONDBLCLK, MK_LBUTTON);
		TControlInputFixture::Send(C, WM_LBUTTONUP);
	};
	for (auto* C : std::array<TWinControl*, 5>{ &Button, &Check, &Radio, &Group, &Text })
	{
		Click(*C);
		Double(*C);
	}
	INPUT_CHECK(ButtonCalls == 2 && CheckCalls == 2 && RadioClicks == 1 && RadioDoubles == 1);
	INPUT_CHECK(GroupCalls == 1 && GroupDoubles == 1 && TextCalls == 1 && TextDoubles == 1);
	INPUT_CHECK((GetWindowLongPtrW(Text.GetHandle(), GWL_STYLE) & SS_NOTIFY) != 0);
	WNDCLASSEXW ButtonAfter{ sizeof(ButtonAfter) }, StaticAfter{ sizeof(StaticAfter) };
	INPUT_CHECK(GetClassInfoExW(nullptr, L"BUTTON", &ButtonAfter) && GetClassInfoExW(nullptr, L"STATIC", &StaticAfter));
	INPUT_CHECK(ButtonBefore.style == ButtonAfter.style && StaticBefore.style == StaticAfter.style);
	POINT Hit{ 10, 35 };
	INPUT_CHECK(ClientToScreen(Group.GetHandle(), &Hit));
	INPUT_CHECK(NativeSendMessage(Group.GetHandle(), WM_NCHITTEST, 0, MAKELPARAM(Hit.x, Hit.y)) == HTCLIENT);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	INPUT_CHECK(ButtonCalls == 4);
	const auto Notify = [&](TWinControl& C, WORD Code)
	{
		NativeSendMessage(F.Root.GetHandle(), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(C.GetHandle()), Code), reinterpret_cast<LPARAM>(C.GetHandle()));
	};
	NativeSendMessage(Combo.GetHandle(), CB_SETCURSEL, 1, 0);
	Notify(Combo, CBN_SELCHANGE);
	NativeSendMessage(List.GetHandle(), LB_SETCURSEL, 1, 0);
	Notify(List, LBN_SELCHANGE);
	INPUT_CHECK((Selection == std::vector<std::string>{ "ComboSelection", "ComboClick", "ListSelection", "ListClick" }));
	Combo.SetSelectedIndex(0);
	List.SetSelectedIndex(0);
	INPUT_CHECK(Selection.size() == 4);
	unsigned GroupClicks = 0;
	Radios.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++GroupClicks;
		});
	Click(Radios);
	INPUT_CHECK(GroupClicks == 1 && GroupSelections == 0);
	const auto Item = GetWindow(Radios.GetHandle(), GW_CHILD);
	INPUT_CHECK(Item);
	NativeSendMessage(Item, BM_CLICK, 0, 0);
	INPUT_CHECK(GroupClicks == 2 && GroupSelections == 1);
	COMBOBOXINFO Info{ sizeof(Info) };
	INPUT_CHECK(GetComboBoxInfo(Combo.GetHandle(), &Info) && Info.hwndItem);
	unsigned Enters = 0, Leaves = 0;
	Combo.GetOnMouseEnter().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Enters;
		});
	Combo.GetOnMouseLeave().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Leaves;
		});
	NativeSendMessage(Info.hwndItem, WM_MOUSEMOVE, 0, MAKELPARAM(2, 2));
	TControlInputFixture::Send(Combo, WM_MOUSEMOVE);
	INPUT_CHECK(Enters == 1 && Leaves == 0);
	auto& Actions = F.Root.Create<TActionList>();
	auto& Action = Actions.Add();
	unsigned ActionCalls = 0, MouseDown = 0;
	F.Root.SetActionList(TComponentRef<TActionList>(Actions));
	Action.GetOnExecute().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++ActionCalls;
		});
	Button.SetAction(TComponentRef<TAction>(Action));
	Button.SetLocalEnabled(false);
	Button.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++MouseDown;
		});
	INPUT_CHECK(Button.GetEnabled() && IsWindowEnabled(Button.GetHandle()));
	Click(Button);
	INPUT_CHECK(ActionCalls == 1 && MouseDown == 1 && ButtonCalls == 4);
	F.Clean();
	std::puts(
		"CONTROL_INPUT_NATIVE button_second_click=1 radio_double=once static_notify=1 group_client_hit=1 selection_then_click=1 radio_item=once compound_enter=once");
}

#include "control_input_inventory.inc"

void ControlInputMetadata()
{
	const auto Components = DclExample::MeterComponents();
	const auto& Registry = Components->GetRegistry();
	const auto Names = [](auto Events)
	{
		std::set<std::string> Sorted;
		for (const auto& E : Events)
			INPUT_CHECK(Sorted.emplace(E.GetName()).second);
		std::string Result;
		for (const auto& Name : Sorted)
		{
			if (!Result.empty())
				Result += ',';
			Result += Name;
		}
		return Result;
	};
	for (const auto& Row : InputEventInventory)
	{
		const auto* Type = Registry.Find(Row.Class);
		INPUT_CHECK(Type);
		INPUT_CHECK(Names(Type->GetDeclaredEvents()) == Row.Own);
		std::set<std::string> Seen;
		std::string Effective;
		for (auto* Base = Type; Base; Base = Base->GetBase())
			for (const auto& E : Base->GetDeclaredEvents())
			{
				INPUT_CHECK(Seen.emplace(E.GetName()).second);
				INPUT_CHECK(!E.GetDescription().empty());
				if (Type == &TTrayIcon::StaticClass() && (E.GetName() == "OnMouseDown" || E.GetName() == "OnMouseUp" || E.GetName() == "OnMouseMove"))
					INPUT_CHECK(E.GetSignature() == TEvent<const TTrayMouseArgs&>::Signature());
				else if (E.GetName() == "OnButtonClick")
					INPUT_CHECK(E.GetSignature() == TEvent<const TPropertyGridButtonClick&>::Signature());
				else if (E.GetName() == "OnMouseWheel")
					INPUT_CHECK((E.GetSignature() == TEvent<const TMouseWheelArgs&, bool&>::Signature()));
				else if (E.GetName() == "OnContextPopup")
					INPUT_CHECK((E.GetSignature() == TEvent<const TContextPopupArgs&, bool&>::Signature()));
				else if (E.GetName() == "OnDpiChanged" || E.GetName() == "OnBeforeDpiChange")
					INPUT_CHECK((E.GetSignature() == TEvent<TDpi, TDpi>::Signature()));
				else if (E.GetName() == "OnResize")
					INPUT_CHECK(E.GetSignature() == TEvent<>::Signature());
				else if (E.GetName() == "OnGesture")
					INPUT_CHECK((E.GetSignature() == TEvent<const TGestureEventInfo&, bool&>::Signature()));
				else if (E.GetName() == "OnUserInput")
					INPUT_CHECK(E.GetSignature() == TEvent<TDateUserInput&>::Signature());
				else if (E.GetName() == "OnShapePoints")
					INPUT_CHECK(E.GetSignature() == TEvent<TShapePoints&>::Signature());
				else if (E.GetName() == "OnMouseDown" || E.GetName() == "OnMouseUp")
					INPUT_CHECK(E.GetSignature() == TEvent<const TMouseEventArgs&>::Signature());
				else if (E.GetName() == "OnMouseMove")
					INPUT_CHECK(E.GetSignature() == TEvent<const TMouseMoveArgs&>::Signature());
				else if (E.GetName() == "OnKeyDown" || E.GetName() == "OnKeyUp")
					INPUT_CHECK(E.GetSignature() == TEvent<TKeyEventArgs&>::Signature());
				else if (E.GetName() == "OnClickCheck" || E.GetName() == "OnItemClick")
					INPUT_CHECK(E.GetSignature() == TEvent<int>::Signature());
				else if (E.GetName() == "OnPaint")
					INPUT_CHECK(E.GetSignature() == TEvent<TPaintEventArgs&>::Signature());
				else if (E.GetName() == "OnKeyPress")
					INPUT_CHECK(E.GetSignature() == TEvent<TKeyPressArgs&>::Signature());
				else if (E.GetName() == "OnIdle")
					INPUT_CHECK(E.GetSignature() == TEvent<bool&>::Signature());
				else if (E.GetName() == "OnMessage")
					INPUT_CHECK((E.GetSignature() == TEvent<const MSG&, bool&>::Signature()));
				else if (E.GetName() == "OnSettingChange")
					INPUT_CHECK((E.GetSignature() == TEvent<UINT, const std::wstring&>::Signature()));
				else if (E.GetName() == "OnShortCut")
					INPUT_CHECK((E.GetSignature() == TEvent<const TShortcut&, bool&>::Signature()));
				else if (E.GetName() == "OnActionUpdate")
					INPUT_CHECK((E.GetSignature() == TEvent<TAction&, bool&>::Signature()));
				else if (E.GetName() == "OnActionExecute")
					INPUT_CHECK((E.GetSignature() == TEvent<TAction&, bool&>::Signature()));
				else if (E.GetName() == "OnGetMonthBoldInfo")
					INPUT_CHECK((E.GetSignature() == TEvent<unsigned, unsigned, std::uint32_t&>::Signature()));
				else if (E.GetName() == "OnShowHint")
					INPUT_CHECK((E.GetSignature() == TEvent<std::wstring&, bool&>::Signature()));
				else if (E.GetName() == "OnHelp")
					INPUT_CHECK((E.GetSignature() == TEvent<const std::wstring&, bool&>::Signature()));
				else if (E.GetName() == "OnException")
					INPUT_CHECK((E.GetSignature() == TEvent<const std::exception_ptr&>::Signature()));
				else if (std::string_view(Row.Class) == "TApplicationEvents")
					INPUT_CHECK(E.GetSignature() == TEvent<>::Signature());
				else if (Type->GetName() == "TTaskDialog" && E.GetName() == "OnTimer")
					INPUT_CHECK((E.GetSignature() == TEvent<unsigned int, bool&>::Signature()));
				else if (E.GetName() == "OnEnter" || E.GetName() == "OnExit" || E.GetName() == "OnReadData" || E.GetName() == "OnTerminate" ||
					E.GetName() == "OnTimer" || E.GetName() == "OnAnimate" || E.GetName() == "OnBalloonClick")
					INPUT_CHECK(E.GetSignature() == TEvent<>::Signature());
				else if (E.GetName() == "OnClick" && std::string_view(Row.Class) == "TUpDown")
					INPUT_CHECK(E.GetSignature() == TEvent<TUpDownDirection>::Signature());
				else if (E.GetName() == "OnClick" || E.GetName() == "OnDblClick" || E.GetName() == "OnMouseEnter" || E.GetName() == "OnMouseLeave")
					INPUT_CHECK(E.GetSignature() == TEvent<>::Signature());
			}
		for (const auto* Shared : { &TControl::StaticClass(), &TWinControl::StaticClass(), &TCustomControl::StaticClass() })
		{
			if (Type->IsA(Shared->GetIdentity()))
			{
				for (const auto& Event : Shared->GetDeclaredEvents())
					INPUT_CHECK(Seen.erase(std::string(Event.GetName())) == 1);
			}
		}
		for (const auto& Name : Seen)
		{
			if (!Effective.empty())
				Effective += ',';
			Effective += Name;
		}
		INPUT_CHECK(Effective == Row.Effective);
	}
	INPUT_CHECK(TEventCppType<TMouseEventArgs>::Name == "Dcl::TMouseEventArgs" && TEventCppType<TMouseMoveArgs>::Name == "Dcl::TMouseMoveArgs");
	INPUT_CHECK(
		TEventCppType<TMouseEventArgs>::Header == "dcl/windows_input.hpp" && TEventCppType<TMouseMoveArgs>::Header == "dcl/windows_input.hpp");
	INPUT_CHECK(TEventCppType<TMouseButton>::Name == "Dcl::TMouseButton" && TEventCppType<TShiftState>::Name == "Dcl::TShiftState");
	INPUT_CHECK(TEventCppType<TKeyEventArgs>::Name == "Dcl::TKeyEventArgs" && TEventCppType<TKeyPressArgs>::Name == "Dcl::TKeyPressArgs");
	INPUT_CHECK(DCL_PACKAGE_ABI_REVISION == 188u);
	const auto* Inherited = TRadioGroup::StaticClass().FindEvent("OnClick");
	INPUT_CHECK(Inherited == TGroupBox::StaticClass().FindEvent("OnClick"));
	INPUT_CHECK(!TControl::StaticClass().FindEvent("OnClick") && !TWinControl::StaticClass().FindEvent("OnClick") &&
		!TCustomControl::StaticClass().FindEvent("OnClick"));
	INPUT_CHECK(TAction::StaticClass().FindEvent("OnExecute")->GetSignature() == TEvent<>::Signature());
}

void ControlInputMouseExceptions()
{
	for (unsigned Phase = 0; Phase < 7; ++Phase)
	{
		TControlInputFixture F("input callback failure");
		unsigned Tail = 0;
		const auto Fail = []()
		{
			throw std::runtime_error("input callback failure");
		};
		F.Panel.GetOnMouseUp().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Tail;
			});
		switch (Phase)
		{
			case 0:
				F.Panel.GetOnMouseDown().BindRuntime(F.Root,
					[&](TComponent&, const TMouseEventArgs&)
					{
						Fail();
					});
				break;
			case 1:
				F.Panel.GetOnClick().BindRuntime(F.Root,
					[&](TComponent&)
					{
						Fail();
					});
				break;
			case 2:
				F.Panel.GetOnDblClick().BindRuntime(F.Root,
					[&](TComponent&)
					{
						Fail();
					});
				break;
			case 3:
				F.Panel.GetOnMouseUp().BindRuntime(F.Root,
					[&](TComponent&, const TMouseEventArgs&)
					{
						Fail();
					});
				break;
			case 4:
				F.Panel.GetOnMouseEnter().BindRuntime(F.Root,
					[&](TComponent&)
					{
						Fail();
					});
				break;
			case 5:
				F.Panel.GetOnMouseMove().BindRuntime(F.Root,
					[&](TComponent&, const TMouseMoveArgs&)
					{
						Fail();
					});
				break;
			case 6:
				F.Panel.GetOnMouseLeave().BindRuntime(F.Root,
					[&](TComponent&)
					{
						Fail();
					});
				break;
		}
		F.Realize();
		if (Phase <= 3)
		{
			if (Phase == 2)
				F.Send(F.Panel, WM_LBUTTONDBLCLK, MK_LBUTTON);
			else
			{
				F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
				if (Phase != 0)
					F.Send(F.Panel, WM_LBUTTONUP);
			}
		}
		else
		{
			F.Send(F.Panel, WM_MOUSEMOVE);
			if (Phase == 6)
				F.Send(F.Panel, WM_MOUSELEAVE);
		}
		INPUT_CHECK(F.Lease.App().GetLastException() && !GetCapture() && Tail == 0);
	}
	std::puts("CONTROL_INPUT_FAILURE callback_phases=7 report=existing_session capture_leaks=0 stale_tail=0");
}

std::function<void()> InputQueuedAction;

void ControlInputQueuedIdentity()
{
	for (unsigned Mutation = 0; Mutation < 2; ++Mutation)
	{
		TControlInputFixture F;
		auto* P = &F.Panel;
		unsigned Down = 0;
		bool Retrieved = false;
		const auto Bind = [&](TPanel& C)
		{
			C.GetOnMouseDown().BindRuntime(F.Root,
				[&](TComponent&, const TMouseEventArgs&)
				{
					++Down;
				});
		};
		Bind(*P);
		F.Realize();
		const auto Original = P->GetHandle();
		InputQueuedAction = [&]
		{
			Retrieved = true;
			if (Mutation == 0)
			{
				F.Root.Erase(*P);
				P = &F.Root.Create<TPanel>();
				P->Parent = &F.Root;
				P->Realize();
				Bind(*P);
			}
			else
			{
				P->ReleaseHandle();
				P->Realize();
			}
			F.Send(*P, WM_LBUTTONDOWN, MK_LBUTTON, 33, 34);
			F.Send(*P, WM_LBUTTONUP, 0, 33, 34);
		};
		Detail::TWidgetTestAccess::AfterRetrieve(+[]
			{
				auto Call = std::move(InputQueuedAction);
				if (Call)
					Call();
			});

		struct TRestore
		{
			~TRestore()
			{
				Detail::TWidgetTestAccess::AfterRetrieve(nullptr);
				InputQueuedAction = {};
			}
		} Restore;

		INPUT_CHECK(PostMessageW(Original, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(11, 12)));
		for (unsigned Attempts = 0; !Retrieved && Attempts < 256; ++Attempts)
		{
			MSG Pending{};
			INPUT_CHECK(PeekMessageW(&Pending, nullptr, 0, 0, PM_NOREMOVE));
			int Quit = 0;
			INPUT_CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(F.Root, Quit));
		}
		INPUT_CHECK(Retrieved && Down == 1 && !GetCapture() && !Detail::TWidgetTestAccess::TakeRetrievedFailure());
		F.Clean();
	}
	std::puts("CONTROL_INPUT_QUEUED generic_owner=Panel weak_source=1 native_generation=1 retired_retrieved=0 independent_sent=1");
}

class TInputCustomProbe : public TCustomControl
{
public:
	using TControl::GetOnMouseDown;
	using TControl::GetOnMouseUp;
	using TControl::GetOnClick;
	using TWinControl::GetOnKeyDown;
	using TWinControl::GetOnKeyUp;
	using TWinControl::GetOnKeyPress;
	std::vector<std::pair<TCustomInputKind, unsigned>> NativeKeys;

	explicit TInputCustomProbe(TConstructionKey K)
		: TCustomControl(K)
	{
	}

	std::vector<TPointerButton> NativeButtons;
	HWND NativeCapture = nullptr;
	bool ChangeNativeMeaning = false, NativeSelfRelease = false, NativePassive = false;
	unsigned NativePassivePairs = 0;
	std::uint64_t Meaning = 0;

	using TIdentityClass = TInputCustomProbe;

	static const TClassIdentity& StaticIdentity()
	{
		static const TClassIdentity I("TInputCustomProbe", &TCustomControl::StaticIdentity(),
			[]
			{
				auto Traits = TCustomControl::StaticIdentity().GetTraits();
				Traits.Construction = TClassConstruction::Concrete;
				Traits.InputEvents |= Detail::InputClick;
				return Traits;
			}());
		return I;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), {},
				Detail::ControlInputEvents<TInputCustomProbe, Detail::InputClick>(), TClassConstruction::Concrete);
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}

protected:
	UINT GetDialogCode() const override
	{
		return DLGC_WANTALLKEYS | DLGC_WANTCHARS;
	}

	bool Input(const TCustomInput& A) override
	{
		if (A.Kind == TCustomInputKind::KeyDown || A.Kind == TCustomInputKind::KeyUp || A.Kind == TCustomInputKind::Character)
			NativeKeys.emplace_back(A.Kind, A.Key);
		if (NativeSelfRelease && (A.Kind == TCustomInputKind::PointerDown || A.Kind == TCustomInputKind::PointerUp))
		{
			SetCapture(GetHandle());
			INPUT_CHECK(GetCapture() == GetHandle());
			INPUT_CHECK(ReleaseCapture());
		}
		if (A.Kind == TCustomInputKind::PointerDown || A.Kind == TCustomInputKind::PointerUp)
			NativeButtons.push_back(A.Button);
		if (A.Kind == TCustomInputKind::PointerDown)
		{
			if (NativePassive)
			{
				SetFocus(GetHandle());
				INPUT_CHECK(GetFocus() == GetHandle());
				NativeSendMessage(GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(5, 6));
				NativeSendMessage(GetHandle(), WM_MOUSELEAVE, 0, 0);
				++NativePassivePairs;
			}
			if (ChangeNativeMeaning)
				++Meaning;
			if (NativeCapture)
				SetCapture(NativeCapture);
		}
		return true;
	}

	std::uint64_t NativePopupGeneration() const override
	{
		return Meaning;
	}
};

void ControlInputNativeImplementation()
{
	TControlInputFixture F;
	auto& Custom = F.Root.Create<TInputCustomProbe>();
	Custom.Parent = &F.Root;
	auto& Other = F.Root.Create<TPanel>();
	Other.Parent = &F.Root;
	unsigned Down = 0, Click = 0, Up = 0;
	Custom.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Down;
		});
	Custom.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Click;
		});
	Custom.GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Up;
		});
	F.Realize();
	Custom.Visible = false;
	Custom.ChangeNativeMeaning = true;
	F.Send(Custom, WM_LBUTTONDOWN, MK_LBUTTON);
	F.Send(Custom, WM_LBUTTONUP);
	INPUT_CHECK(Down == 1 && Click == 1 && Up == 1 && !GetCapture());
	Custom.NativeCapture = Other.GetHandle();
	F.Send(Custom, WM_LBUTTONDOWN, MK_LBUTTON);
	INPUT_CHECK(GetCapture() == Other.GetHandle());
	F.Send(Custom, WM_LBUTTONUP);
	INPUT_CHECK(Down == 2 && Click == 1 && Up == 2 && GetCapture() == Other.GetHandle());
	INPUT_CHECK(ReleaseCapture());
	Custom.NativeCapture = nullptr;
	Custom.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Down;
			++Custom.Meaning;
		});
	F.Send(Custom, WM_LBUTTONDOWN, MK_LBUTTON);
	INPUT_CHECK(!GetCapture());
	F.Send(Custom, WM_LBUTTONUP);
	INPUT_CHECK(Down == 3 && Click == 1 && Up == 3);
	auto& Grid = F.Root.Create<TPropertyGrid>();
	Grid.Parent = &F.Root;
	Grid.SetGeometry(TChildGeometry{ { 200, 10 }, 250, 100 });
	Grid.SetDivider(90);
	Grid.SetPropertySort(TPropertySort::Unsorted);
	TPropertyGridRow Row;
	Row.Key = "input";
	Row.Name = L"Input";
	Row.Value = L"Value";
	Grid.SetRows(std::array{ Row });
	Grid.Realize();
	unsigned GridDown = 0;
	Grid.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++GridDown;
		});
	const auto Bounds = Grid.GetRowRect("input");
	INPUT_CHECK(Bounds);
	F.Send(Grid, WM_LBUTTONDOWN, MK_LBUTTON, Bounds->Width - 10, Bounds->Top + 2);
	INPUT_CHECK(GridDown == 1 && Grid.HasPendingEdit());
	Grid.CancelEdit();
	if (GetCapture() == Grid.GetHandle())
		INPUT_CHECK(ReleaseCapture());
	F.Clean();
	std::puts(
		"CONTROL_INPUT_NATIVE_IMPLEMENTATION hidden_delivery=live native_meaning=acknowledged event_mutation=retired foreign_capture=preserved grid_editor_mouse_down=1");
}

void ControlInputNativePassiveContinuation()
{
	TControlInputFixture F;
	auto& Probe = F.Root.Create<TInputCustomProbe>();
	Probe.Parent = &F.Root;
	Probe.NativePassive = true;
	unsigned Down = 0, Click = 0, Up = 0;
	Probe.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Down;
		});
	Probe.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Click;
		});
	Probe.GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Up;
		});
	F.Realize();
	for (unsigned Press = 1; Press <= 2; ++Press)
	{
		const bool RootFocused = GetFocus() == F.Root.GetHandle();
		F.Send(Probe, WM_LBUTTONDOWN, MK_LBUTTON);
		F.Send(Probe, WM_LBUTTONUP);
		std::printf("CONTROL_INPUT_PASSIVE_OPERANDS press=%u root_focused_before=%d down=%u click=%u up=%u pairs=%u capture=%d\n", Press, RootFocused,
			Down, Click, Up, Probe.NativePassivePairs, GetCapture() != nullptr);
		INPUT_CHECK(Down == Press && Click == Press && Up == Press && Probe.NativePassivePairs == Press && !GetCapture());
	}
	Probe.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Down;
			F.Send(Probe, WM_MOUSEMOVE, MK_LBUTTON);
		});
	F.Send(Probe, WM_LBUTTONDOWN, MK_LBUTTON);
	INPUT_CHECK(!GetCapture());
	F.Send(Probe, WM_LBUTTONUP);
	INPUT_CHECK(Down == 3 && Click == 2 && Up == 3 && Probe.NativePassivePairs == 3 && !GetCapture());
	F.Clean();
	std::puts("CONTROL_INPUT_NATIVE_PASSIVE move_leave=native_continuation focus=acknowledged presses=2 application_reentry=retired capture=0");
}

void ControlInputNativeSelfRelease()
{
	TControlInputFixture F;
	auto& Probe = F.Root.Create<TInputCustomProbe>();
	Probe.Parent = &F.Root;
	Probe.NativeSelfRelease = true;
	unsigned Down = 0, Up = 0, Click = 0;
	Probe.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Down;
			INPUT_CHECK(!GetCapture());
		});
	Probe.GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Up;
			INPUT_CHECK(!GetCapture());
		});
	Probe.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Click;
		});
	F.Realize();
	for (const auto& [Message, Keys] : std::array{ std::pair{ WM_LBUTTONDOWN, WPARAM{ MK_LBUTTON } },
			 std::pair{ WM_RBUTTONDOWN, WPARAM{ MK_RBUTTON } }, std::pair{ WM_MBUTTONDOWN, WPARAM{ MK_MBUTTON } },
			 std::pair{ WM_XBUTTONDOWN, MAKEWPARAM(MK_XBUTTON1, XBUTTON1) }, std::pair{ WM_XBUTTONDOWN, MAKEWPARAM(MK_XBUTTON2, XBUTTON2) } })
	{
		F.Send(Probe, Message, Keys);
		F.Send(Probe, Message + 1, Message == WM_XBUTTONDOWN ? MAKEWPARAM(0, HIWORD(Keys)) : 0);
	}
	INPUT_CHECK(Down == 5 && Up == 5 && Click == 1 && !GetCapture());
	Probe.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++Down;
			SetCapture(Probe.GetHandle());
			INPUT_CHECK(ReleaseCapture());
		});
	F.Send(Probe, WM_LBUTTONDOWN, MK_LBUTTON);
	F.Send(Probe, WM_LBUTTONUP);
	INPUT_CHECK(Down == 6 && Up == 6 && Click == 1 && !GetCapture());
	F.Clean();
	std::puts("CONTROL_INPUT_SELF_RELEASE buttons=5 native_down_up=preserved capture=0 application_retirement=unchanged");
}

struct TInputListNotificationProbe
{
	HWND Root, View;
	bool WrongRead = false, PendingRead = false;
	unsigned Notifications = 0, WrongReads = 0;

	TInputListNotificationProbe(HWND Parent, HWND Child)
		: Root(Parent)
		, View(Child)
	{
		INPUT_CHECK(SetWindowSubclass(Root, Procedure, 0x71F1, reinterpret_cast<DWORD_PTR>(this)));
		INPUT_CHECK(SetWindowSubclass(View, Procedure, 0x71F2, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TInputListNotificationProbe()
	{
		RemoveWindowSubclass(View, Procedure, 0x71F2);
		RemoveWindowSubclass(Root, Procedure, 0x71F1);
	}

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& P = *reinterpret_cast<TInputListNotificationProbe*>(Data);
		if (Window == P.Root && Message == WM_NOTIFY && L)
		{
			auto* N = reinterpret_cast<NMITEMACTIVATE*>(L);
			if (N->hdr.hwndFrom == P.View && N->hdr.code == NM_DBLCLK)
			{
				N->lParam = 0;
				++P.Notifications;
				P.PendingRead = std::exchange(P.WrongRead, false);
			}
		}
		const bool Bad = Window == P.View && Message == LVM_GETITEMW && P.PendingRead && (reinterpret_cast<LVITEMW*>(L)->mask & LVIF_PARAM);
		if (Bad)
			P.PendingRead = false;
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Bad && Result)
		{
			reinterpret_cast<LVITEMW*>(L)->lParam = -1;
			++P.WrongReads;
		}
		return Result;
	}
};

void ControlInputNativeLoopCompletion()
{
	TControlInputFixture F;
	auto& List = F.Root.Create<TListView>();
	List.Parent = &F.Root;
	List.SetGeometry(TChildGeometry{ { 200, 10 }, 250, 120 });
	List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Input", 150 } }));
	List.SetItems(TListItemCollection(std::array{ TListViewItem{ "input", L"Input row", "", {} } }));
	List.SetSelectedKey("input");
	std::vector<std::string> Trace;
	unsigned Activations = 0;
	TPixelPoint Release{};
	bool DuplicateInDown = false;
	List.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			Trace.emplace_back(HasShiftState(A.Shift, TShiftState::Double) ? "DownDouble" : "Down");
			if (DuplicateInDown)
				F.Send(List, WM_LBUTTONUP, 0, A.ClientPosition.X, A.ClientPosition.Y);
		});
	List.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("Click");
		});
	List.GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			Trace.emplace_back("Up");
			Release = A.ClientPosition;
			INPUT_CHECK((A.Shift & (TShiftState::LeftButton | TShiftState::Double)) == TShiftState::None);
		});
	List.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("Double");
		});
	List.GetOnActivate().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("Activate");
			++Activations;
		});
	F.Realize();
	RECT Label{ LVIR_LABEL };
	INPUT_CHECK(NativeSendMessage(List.GetHandle(), LVM_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&Label)));
	const TPixelPoint Point{ Label.left + 2, Label.top + 2 };
	INPUT_CHECK(List.HitTest(Point) == "input");
	TInputListNotificationProbe Probe(F.Root.GetHandle(), List.GetHandle());
	const auto Send = [&](UINT M, WPARAM W = 0)
	{
		if (M == WM_LBUTTONDOWN)
			INPUT_CHECK(PostMessageW(List.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Point.X, Point.Y)));
		F.Send(List, M, W, Point.X, Point.Y);
		if (M == WM_LBUTTONDOWN)
		{
			MSG Queued{};
			INPUT_CHECK(!PeekMessageW(&Queued, List.GetHandle(), WM_LBUTTONUP, WM_LBUTTONUP, PM_NOREMOVE));
		}
	};
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Click", "Up" }) && Release == Point && !GetCapture());
	Send(WM_LBUTTONUP);
	INPUT_CHECK(Trace.size() == 3);
	Trace.clear();
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Click", "Up", "Down", "Click", "Up" }));
	Trace.clear();
	DuplicateInDown = true;
	Send(WM_LBUTTONDOWN, MK_LBUTTON);
	DuplicateInDown = false;
	INPUT_CHECK((Trace == std::vector<std::string>{ "Down", "Click", "Up" }));
	Trace.clear();
	Send(WM_LBUTTONDBLCLK, MK_LBUTTON);
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Double", "Activate", "DownDouble", "Up" }) && Activations == 1 && Probe.Notifications == 1);
	Trace.clear();
	Probe.WrongRead = true;
	Send(WM_LBUTTONDBLCLK, MK_LBUTTON);
	Send(WM_LBUTTONUP);
	INPUT_CHECK((Trace == std::vector<std::string>{ "Double", "DownDouble", "Up" }) && Activations == 1 && Probe.WrongReads == 1);
	F.Clean();
	std::puts(
		"CONTROL_INPUT_NATIVE_LOOP down_click_up=once duplicate_up=consumed next_down=new_claim double_activate_before_down=1 notification_lparam=ignored native_cookie=checked");
}

void ControlInputOtherFamilies()
{
	TControlInputFixture F;
	auto& Tree = F.Root.Create<TTreeView>();
	auto& List = F.Root.Create<TListView>();
	auto& Bar = F.Root.Create<TToolBar>();
	auto& Status = F.Root.Create<TStatusBar>();
	auto& Meter = F.Root.Create<DclExample::TMeter>();
	auto& Custom = F.Root.Create<TInputCustomProbe>();
	for (auto* C : std::array<TWinControl*, 6>{ &Tree, &List, &Bar, &Status, &Meter, &Custom })
		C->Parent = &F.Root;
	Tree.SetGeometry(TChildGeometry{ { 0, 110 }, 180, 100 });
	List.SetGeometry(TChildGeometry{ { 190, 110 }, 180, 100 });
	auto& Node = Tree.AddNode({}, L"Input node");
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(Node));
	List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Input", 150 } }));
	List.SetItems(TListItemCollection(std::array{ TListViewItem{ "input", L"Input row", "", {} } }));
	List.SetSelectedKey("input");
	Bar.SetShowCaptions(true);
	auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
	Item.SetLocalCaption(L"Input");
	Status.SetPanels(std::array{ TStatusBarPanel{ L"Input", -1 } });
	std::vector<std::string> Trace;
	unsigned ItemCalls = 0, BarClicks = 0, MeterDown = 0, CustomDown = 0;
	Tree.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("TreeDouble");
		});
	Tree.GetOnActivate().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("TreeActivate");
		});
	Tree.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			if (HasShiftState(A.Shift, TShiftState::Double))
				Trace.emplace_back("TreeDownDouble");
		});
	List.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("ListDouble");
		});
	List.GetOnActivate().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("ListActivate");
		});
	List.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			if (HasShiftState(A.Shift, TShiftState::Double))
				Trace.emplace_back("ListDownDouble");
		});
	Item.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++ItemCalls;
		});
	Bar.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++BarClicks;
		});
	Status.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			INPUT_CHECK(Status.GetClickedPanel() == 0);
			Trace.emplace_back("StatusDouble");
		});
	Status.GetOnPanelDoubleClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("StatusBarPanel");
		});
	Meter.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++MeterDown;
		});
	Custom.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs&)
		{
			++CustomDown;
		});
	F.Realize();
	RECT Label{};
	*reinterpret_cast<HTREEITEM*>(&Label) = TreeView_GetRoot(Tree.GetHandle());
	INPUT_CHECK(NativeSendMessage(Tree.GetHandle(), TVM_GETITEMRECT, TRUE, reinterpret_cast<LPARAM>(&Label)));
	F.Send(Tree, WM_LBUTTONDBLCLK, MK_LBUTTON, Label.left + 2, Label.top + 2);
	F.Send(Tree, WM_LBUTTONUP, 0, Label.left + 2, Label.top + 2);
	INPUT_CHECK((Trace == std::vector<std::string>{ "TreeDouble", "TreeActivate", "TreeDownDouble" }));
	Trace.clear();
	const auto Bounds = List.GetItemRect("input");
	INPUT_CHECK(Bounds);
	F.Send(List, WM_LBUTTONDBLCLK, MK_LBUTTON, Bounds->Left + 3, Bounds->Top + 3);
	F.Send(List, WM_LBUTTONUP, 0, Bounds->Left + 3, Bounds->Top + 3);
	INPUT_CHECK((Trace == std::vector<std::string>{ "ListDouble", "ListActivate", "ListDownDouble" }));
	Trace.clear();
	const auto Tool = Bar.GetItemRect(0);
	INPUT_CHECK(Tool);
	F.Send(Bar, WM_LBUTTONDOWN, MK_LBUTTON, Tool->Left + 3, Tool->Top + 3);
	F.Send(Bar, WM_LBUTTONUP, 0, Tool->Left + 3, Tool->Top + 3);
	INPUT_CHECK(ItemCalls == 1 && BarClicks == 1);
	NMMOUSE Notification{};
	Notification.hdr = { Status.GetHandle(), static_cast<UINT_PTR>(GetDlgCtrlID(Status.GetHandle())), NM_DBLCLK };
	Notification.dwItemSpec = 0;
	NativeSendMessage(F.Root.GetHandle(), WM_NOTIFY, Notification.hdr.idFrom, reinterpret_cast<LPARAM>(&Notification));
	INPUT_CHECK((Trace == std::vector<std::string>{ "StatusDouble", "StatusBarPanel" }));
	F.Send(Meter, WM_MBUTTONDOWN, MK_MBUTTON);
	F.Send(Meter, WM_MBUTTONUP);
	INPUT_CHECK(MeterDown == 1);
	INPUT_CHECK(NativeSendMessage(Custom.GetHandle(), WM_XBUTTONDOWN, MAKEWPARAM(MK_XBUTTON1, XBUTTON1), MAKELPARAM(5, 6)) == TRUE);
	INPUT_CHECK(NativeSendMessage(Custom.GetHandle(), WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON1), MAKELPARAM(5, 6)) == TRUE);
	INPUT_CHECK(NativeSendMessage(Custom.GetHandle(), WM_XBUTTONDOWN, MAKEWPARAM(MK_XBUTTON2, XBUTTON2), MAKELPARAM(5, 6)) == TRUE);
	INPUT_CHECK(NativeSendMessage(Custom.GetHandle(), WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON2), MAKELPARAM(5, 6)) == TRUE);
	INPUT_CHECK(
		(Custom.NativeButtons == std::vector<TPointerButton>{ TPointerButton::X1, TPointerButton::X1, TPointerButton::X2, TPointerButton::X2 }) &&
		CustomDown == 2);
	Trace.clear();
	Status.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("StatusRetire");
			Status.Visible = false;
		});
	NativeSendMessage(F.Root.GetHandle(), WM_NOTIFY, Notification.hdr.idFrom, reinterpret_cast<LPARAM>(&Notification));
	INPUT_CHECK((Trace == std::vector<std::string>{ "StatusRetire" }));
	Trace.clear();
	Tree.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("TreeRetire");
			Tree.Visible = false;
		});
	F.Send(Tree, WM_LBUTTONDBLCLK, MK_LBUTTON, Label.left + 2, Label.top + 2);
	INPUT_CHECK((Trace == std::vector<std::string>{ "TreeRetire" }) && !GetCapture());
	Trace.clear();
	List.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("ListRetire");
			List.Visible = false;
		});
	F.Send(List, WM_LBUTTONDBLCLK, MK_LBUTTON, Bounds->Left + 3, Bounds->Top + 3);
	INPUT_CHECK((Trace == std::vector<std::string>{ "ListRetire" }) && !GetCapture());
	F.Clean();
	std::puts(
		"CONTROL_INPUT_FAMILIES tree_list_double_before_activate=1 toolbar_item_once_host_observational=1 status_double_before_panel=1 meter=1 custom_consumed_mouse=observed x_mapping=explicit");
}

void ControlInputDestroyPhases()
{
	for (unsigned Phase = 0; Phase < 7; ++Phase)
	{
		TControlInputFixture F;
		auto* P = &F.Panel;
		const TComponentRef<TPanel> Source(*P);
		std::vector<unsigned> Calls;
		const auto Call = [&](unsigned At)
		{
			Calls.push_back(At);
			if (At == Phase)
				F.Root.Erase(*P);
		};
		P->GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				Call(0);
			});
		P->GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Call(1);
			});
		P->GetOnDblClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Call(2);
			});
		P->GetOnMouseUp().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				Call(3);
			});
		P->GetOnMouseEnter().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Call(4);
			});
		P->GetOnMouseMove().BindRuntime(F.Root,
			[&](TComponent&, const TMouseMoveArgs&)
			{
				Call(5);
			});
		P->GetOnMouseLeave().BindRuntime(F.Root,
			[&](TComponent&)
			{
				Call(6);
			});
		F.Realize();
		if (Phase == 2)
			F.Send(*P, WM_LBUTTONDBLCLK, MK_LBUTTON);
		else if (Phase <= 3)
		{
			F.Send(*P, WM_LBUTTONDOWN, MK_LBUTTON);
			if (Phase != 0)
				F.Send(*P, WM_LBUTTONUP);
		}
		else
		{
			F.Send(*P, WM_MOUSEMOVE);
			if (Phase == 6)
				F.Send(*P, WM_MOUSELEAVE);
		}
		const std::array<std::vector<unsigned>, 7> Expected{ { { 0 }, { 0, 1 }, { 2 }, { 0, 1, 3 }, { 4 }, { 4, 5 }, { 4, 5, 6 } } };
		INPUT_CHECK(!Source && Calls == Expected[Phase] && !GetCapture());
		F.Clean();
	}
	{
		TControlInputFixture F;
		auto& Receiver = F.Root.Create<TComponent>();
		const TComponentRef<TComponent> Weak(Receiver);
		unsigned Click = 0, Up = 0;
		F.Panel.GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				F.Root.Erase(Receiver);
			});
		F.Panel.GetOnClick().BindRuntime(Receiver,
			[&](TComponent&)
			{
				++Click;
			});
		F.Panel.GetOnMouseUp().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Up;
			});
		F.Realize();
		F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
		F.Send(F.Panel, WM_LBUTTONUP);
		INPUT_CHECK(!Weak && Click == 0 && Up == 1);
		F.Clean();
	}
	{
		TControlInputFixture F;
		auto& Parent = F.Root.Create<TPanel>();
		Parent.Parent = &F.Root;
		F.Panel.Parent = &Parent;
		unsigned Click = 0;
		F.Panel.GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Click;
			});
		F.Panel.GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				F.Root.Erase(Parent);
			});
		F.Realize();
		F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
		INPUT_CHECK(!F.Panel.GetParent() && !F.Panel.HandleAllocated() && Click == 0 && !GetCapture());
		F.Clean();
	}
	std::puts("CONTROL_INPUT_DESTROY source_callback_phases=7 receiver=weak parent=retired stale_tail=0 state_pin=0");
}

void ControlInputVisibilityTransitions()
{
	for (unsigned Target = 0; Target < 3; ++Target)
		for (bool DuringClick : { false, true })
		{
			TControlInputFixture F;
			auto& Parent = F.Root.Create<TPanel>();
			Parent.Parent = &F.Root;
			F.Panel.Parent = &Parent;
			unsigned Down = 0, Click = 0, Up = 0;
			const auto Change = [&]
			{
				if (Target == 0)
					F.Panel.Visible = false;
				else if (Target == 1)
					Parent.Visible = false;
				else
					NativeSendMessage(F.Root.GetHandle(), WM_SHOWWINDOW, FALSE, 0);
			};
			F.Panel.GetOnMouseDown().BindRuntime(F.Root,
				[&](TComponent&, const TMouseEventArgs&)
				{
					++Down;
					if (!DuringClick)
						Change();
				});
			F.Panel.GetOnClick().BindRuntime(F.Root,
				[&](TComponent&)
				{
					++Click;
					if (DuringClick)
						Change();
				});
			F.Panel.GetOnMouseUp().BindRuntime(F.Root,
				[&](TComponent&, const TMouseEventArgs&)
				{
					++Up;
				});
			F.Realize();
			F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
			if (DuringClick)
				F.Send(F.Panel, WM_LBUTTONUP);
			INPUT_CHECK(Down == 1 && Click == (DuringClick ? 1u : 0u) && Up == 0 && !GetCapture());
			F.Clean();
		}
	std::puts(
		"CONTROL_INPUT_VISIBILITY delivered_hidden=live source_parent_property_transition=retired root_native_transition_notification=retired stale_tail=0 capture=0 real_root_property_toggle=deferred_visible");
}

void ControlInputCaptureReplacement()
{
	{
		TControlInputFixture F;
		unsigned Down = 0, Click = 0;
		bool Nested = false;
		F.Panel.GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Down;
				if (!std::exchange(Nested, true))
					F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
			});
		F.Panel.GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Click;
			});
		F.Realize();
		F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
		INPUT_CHECK(Down == 2 && Click == 0 && GetCapture() == F.Panel.GetHandle());
		F.Send(F.Panel, WM_LBUTTONUP);
		INPUT_CHECK(Click == 1 && !GetCapture());
		F.Clean();
	}
	{
		TControlInputFixture F;
		auto& Other = F.Root.Create<TPanel>();
		Other.Parent = &F.Root;
		unsigned Click = 0;
		F.Panel.GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				SetCapture(Other.GetHandle());
			});
		F.Panel.GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Click;
			});
		F.Realize();
		F.Send(F.Panel, WM_LBUTTONDOWN, MK_LBUTTON);
		INPUT_CHECK(GetCapture() == Other.GetHandle() && Click == 0);
		F.Send(F.Panel, WM_LBUTTONUP);
		INPUT_CHECK(GetCapture() == Other.GetHandle() && Click == 0);
		INPUT_CHECK(ReleaseCapture());
		F.Clean();
	}
	std::puts("CONTROL_INPUT_CAPTURE nested_new_press=preserved foreign_capture=preserved old_claim_click=0 release_owner=exact");
}

void ControlInputMouse()
{
	ControlInputMetadata();
	ControlInputWheelAndContext();
	ControlInputMouseTrace();
	ControlInputMouseRetirement();
	ControlInputRetirementChain();
	ControlInputCaptureReplacement();
	ControlInputNativeImplementation();
	ControlInputNativePassiveContinuation();
	ControlInputNativeSelfRelease();
	ControlInputNativeLoopCompletion();
	ControlInputNativeFamilies();
	ControlInputOtherFamilies();
	ControlInputQueuedIdentity();
	ControlInputDestroyPhases();
	ControlInputVisibilityTransitions();
	ControlInputMouseExceptions();
}

#undef INPUT_CHECK
