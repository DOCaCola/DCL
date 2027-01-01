void TouchKeyboardFocus()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			TOwnedLease Lease;
			auto& Form = *Lease.Host();
			auto& Edit = Form.Create<TTextEdit>();
			Edit.Parent = &Form;
			auto& Embedded = Form.Create<TTouchKeyboard>();
			Embedded.Parent = &Form;
			auto Tool = MakeComponent<TForm>(TConstructionContext(Lease.Ui()));
			auto& Detached = Tool->Create<TTouchKeyboard>();
			Detached.Parent = Tool.get();
			Tool->Show(SW_SHOWNOACTIVATE);
			Form.Show(SW_SHOWNORMAL);
			CHECK(GetFocus() == Edit.GetHandle());
			unsigned KeyDown = 0;
			Edit.GetOnKeyDown().BindRuntime(Form,
				[&](TComponent&, TKeyEventArgs& Args)
				{
					KeyDown = Args.Key;
				});
			for (auto* Keyboard : { &Embedded, &Detached })
			{
				const HWND Window = Keyboard->GetHandle();
				const auto Host = reinterpret_cast<WPARAM>(GetAncestor(Window, GA_ROOT));
				CHECK(NativeSendMessage(Window, WM_MOUSEACTIVATE, Host, MAKELPARAM(HTCLIENT, WM_LBUTTONDOWN)) == MA_NOACTIVATE);
				CHECK(NativeSendMessage(Window, WM_POINTERACTIVATE, MAKEWPARAM(1, HTCLIENT), static_cast<LPARAM>(Host)) == PA_NOACTIVATE);
				// Deliver the generated keys to this desktop's focused HWND without injecting into the user's session.
				::Dcl::Detail::TTouchKeyboardTestAccess::Capture(
					*Keyboard,
					[](std::span<const INPUT> Inputs, void*)
					{
						for (const auto& Input : Inputs)
							NativeSendMessage(GetFocus(), Input.ki.dwFlags & KEYEVENTF_KEYUP ? WM_KEYUP : WM_KEYDOWN, Input.ki.wVk, 1);
					},
					nullptr);
				RECT Client{};
				GetClientRect(Window, &Client);
				const auto W = MAKELPARAM(Client.right / 5, Client.bottom * 3 / 10);
				KeyDown = 0;
				NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, W);
				CHECK(GetCapture() == Window && GetFocus() == Edit.GetHandle());
				NativeSendMessage(Window, WM_LBUTTONUP, 0, W);
				CHECK(KeyDown == 'W');
				CHECK(GetActiveWindow() == Form.GetHandle() && GetFocus() == Edit.GetHandle());
				::Dcl::Detail::TTouchKeyboardTestAccess::Capture(*Keyboard, nullptr, nullptr);
			}
			return 0;
		});
}

int GestureVisibility()
{
	using Access = Detail::TWidgetTestAccess;
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Host = Form.Create<TPanel>();
	Host.Parent = &Form;
	Host.Align = TAlign::Client;
	auto& Preview = Form.Create<TGesturePreview>();
	Preview.Parent = &Host;
	Preview.GestureID = TGestureManager::StandardGestures().GetValues().front().GestureID;
	Form.Show(SW_SHOWNOACTIVATE);
	UpdateWindow(Preview.GetHandle());
	const auto Receivers = TimerReceivers();
	CHECK(Receivers.size() == 1);
	if (Receivers.size() != 1)
		throw TScenarioFailure{};
	auto Tick = [&]
	{
		NativeSendMessage(*Receivers.begin(), WM_TIMER, Access::AnimationTimer(Preview), 0);
	};
	const auto Initial = Access::AnimationTimer(Preview);
	CHECK(Initial);
	Tick();
	const auto Short = Access::AnimationTimer(Preview);
	CHECK(Short && Short != Initial && Preview.GetAnimationPosition() == 1);
	Tick();
	CHECK(Access::AnimationTimer(Preview) == Short && Preview.GetAnimationPosition() == 2);
	Host.Visible = false;
	CHECK(!Access::AnimationTimer(Preview));
	NativeSendMessage(*Receivers.begin(), WM_TIMER, Short, 0);
	Host.Visible = true;
	UpdateWindow(Preview.GetHandle());
	CHECK(Access::AnimationTimer(Preview) && Preview.GetAnimationPosition() == 0);
	Preview.RecreateHandle();
	UpdateWindow(Preview.GetHandle());
	CHECK(Access::AnimationTimer(Preview));
	Preview.AnimateShortDelay = Preview.GetAnimateLongDelay();
	const auto Same = Access::AnimationTimer(Preview);
	Tick();
	CHECK(Same && Access::AnimationTimer(Preview) == Same);
	Preview.Animate = false;
	CHECK(!Access::AnimationTimer(Preview));
	return 0;
}

void GestureLibrary()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Source = Form.Create<TGestureManager>();
	auto& Target = Form.Create<TGestureManager>();
	auto& List = Form.Create<TGestureListView>();
	List.Parent = &Form;
	List.GestureManager = TComponentRef<TGestureManager>(Target);
	const TGestureDefinition Hook{ -27, L"Haken Ω", 11, 42, { { -1, 2 }, { 10, 4 }, { 10, 30 } } };
	const TGestureDefinition Line{ -2, L"Line", 20, 20, { { 1, 1 }, { 16, 16 } } };
	Source.CustomGestures = TGestureDefinitions(std::array{ Hook });
	Source.Sensitivity = 35;
	Target.CustomGestures = TGestureDefinitions(std::array{ Line });
	auto& Commands = Form.Create<TActionList>();
	auto& Action = Commands.Add();
	Source.AssignGesture(Form, Hook.GestureID, &Action);
	auto& Binding = Target.AssignGesture(List, Line.GestureID, &Action);
	Form.Realize();
	List.SelectGesture(Line.GestureID);
	const auto Data = Source.ExportGestures();
	Target.ImportGestures(Data);
	const TGestureDefinitions Expected(std::array{ Line, Hook });
	CHECK(Target.CustomGestures == Expected && Target.Sensitivity == 80);
	CHECK(List.SelectedGestureID == Line.GestureID && List.FindItem("-27"));
	CHECK(
		Target.GetComponentCount() == 1 && Binding.Action.Get() == &Action && Binding.Control.Get() == &List && Binding.GestureID == Line.GestureID);
	List.SelectGesture(Hook.GestureID);
	Target.ImportGestures(Data);
	CHECK(Target.CustomGestures == Expected && List.SelectedGestureID == Hook.GestureID);
	const auto File = std::filesystem::temp_directory_path() / (L"DclGestures-" + std::to_wstring(GetCurrentProcessId()) + L".json");
	Target.ExportToFile(File);
	auto& Copy = Form.Create<TGestureManager>();
	Target.ImportGestures(Copy.ExportGestures());
	CHECK(Target.CustomGestures == Expected && List.SelectedGestureID == Hook.GestureID);
	Copy.ImportFromFile(File);
	std::filesystem::remove(File);
	CHECK(Copy.CustomGestures == Expected && Copy.GetComponentCount() == 0 && Copy.ExportGestures() == Target.ExportGestures());
	const TGestureDefinition Added{ -3, L"New", 20, 20, { { 0, 0 }, { 2, 1 } } };
	for (const bool SameID : { true, false })
	{
		auto Conflict = Hook;
		if (SameID)
			++Conflict.Points[0].Y;
		else
			Conflict.GestureID = -4;
		Copy.CustomGestures = TGestureDefinitions(std::array{ Added, Conflict });
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Target.ImportGestures(Copy.ExportGestures());
			}));
		CHECK(Target.CustomGestures == Expected && !List.FindItem("-3") && List.SelectedGestureID == Hook.GestureID);
	}
	CHECK(Throws<TFormError>(
		[&]
		{
			Target.ImportGestures(R"({"format":"DCL.Gestures","version":2,"gestures":[]})");
		}));
	CHECK(Throws<TFormError>(
		[&]
		{
			Target.ImportGestures(R"({"format":"DCL.Gestures","version":1,"gestures":[],"bindings":[]})");
		}));
	CHECK(Target.CustomGestures == Expected && List.SelectedGestureID == Hook.GestureID);
	CHECK(Binding.Control.Get() == &List && Binding.Action.Get() == &Action && Binding.GestureID == Line.GestureID);
}

void GestureGroupHeading(TApplication& App, TGestureListView& List)
{
	const auto Original = App.GetColorMode();
	App.SetColorMode(TColorMode::Dark);
	if (App.IsDarkModeEnabled())
	{
		const auto Window = List.GetHandle();
		RECT Client{}, Label{};
		GetClientRect(Window, &Client);
		CHECK(ListView_GetGroupRect(Window, 1, LVGGR_LABEL, &Label));
		TPaintedMemoryDc Memory(Client.right, Client.bottom);
		Memory.Fill(SystemColor(COLOR_WINDOW));
		NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Get()), PRF_CLIENT | PRF_ERASEBKGND);
		const auto Ink = SystemColor(COLOR_HOTLIGHT);
		bool Found = false;
		RECT Visible{};
		CHECK(IntersectRect(&Visible, &Client, &Label));
		for (int Y = Visible.top; Y < Visible.bottom && !Found; ++Y)
		{
			for (int X = Visible.left; X < Visible.right; ++X)
			{
				if (Memory.Pixel(X, Y) == Ink)
				{
					Found = true;
					break;
				}
			}
		}
		CHECK(Found);
	}
	App.SetColorMode(Original);
}

void GestureControls()
{
	GestureLibrary();
	OnPrivateDesktop(GestureVisibility);
	TouchKeyboardFocus();
	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "GesturesForm";
	auto& Manager = F.Create<TGestureManager>();
	Manager.Name = "Manager";
	auto& List = F.Create<TGestureListView>();
	List.Name = "GestureList";
	List.Parent = &F;
	List.GestureManager = TComponentRef<TGestureManager>(Manager);
	List.GroupView = true;
	auto& Recorder = F.Create<TGestureRecorder>();
	Recorder.Name = "Recorder";
	Recorder.Parent = &F;
	Recorder.GestureManager = TComponentRef<TGestureManager>(Manager);
	auto& Preview = F.Create<TGesturePreview>();
	Preview.Name = "Preview";
	Preview.Parent = &F;
	Preview.GestureProvider = TComponentRef<TGestureListView>(List);
	auto& Keyboard = F.Create<TTouchKeyboard>();
	Keyboard.Name = "Keys";
	Keyboard.Parent = &F;
	std::vector<INPUT> Batch;
	::Dcl::Detail::TTouchKeyboardTestAccess::Capture(
		Keyboard,
		[](std::span<const INPUT> Inputs, void* Out)
		{
			auto& Values = *static_cast<std::vector<INPUT>*>(Out);
			Values.insert(Values.end(), Inputs.begin(), Inputs.end());
		},
		&Batch);
	F.Realize();
	GestureGroupHeading(Lease.App(), List);
	int Recorded = 0;
	Recorder.GetOnGestureRecorded().BindRuntime(F,
		[&](TComponent&, const TGestureDefinition& G)
		{
			Recorded = G.GestureID;
		});
	NativeSendMessage(Recorder.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 20));
	NativeSendMessage(Recorder.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(80, 20));
	NativeSendMessage(Recorder.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(80, 80));
	CHECK(Recorded < 0 && Manager.CustomGestures.GetCount() == 1 && List.FindItem(std::to_string(Recorded)));
	List.SelectGesture(Recorded);
	CHECK(List.GetSelectedGestureID() == Recorded && Preview.GetGestureProvider().Get() == &List);
	Preview.AnimateLongDelay = 1;
	CHECK(!Detail::TWidgetTestAccess::AnimationTimer(Preview));
	Preview.Animate = false;
	auto Tap = [&](double X, double Y)
	{
		RECT R{};
		GetClientRect(Keyboard.GetHandle(), &R);
		LPARAM P = MAKELPARAM(static_cast<int>(R.right * X), static_cast<int>(R.bottom * Y));
		NativeSendMessage(Keyboard.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, P);
		NativeSendMessage(Keyboard.GetHandle(), WM_LBUTTONUP, 0, P);
	};
	Tap(.06, .70);
	CHECK(Keyboard.GetShift() && Batch.empty());
	Tap(.15, .50);
	CHECK(Batch.size() == 4 && Batch[0].ki.wVk == VK_SHIFT && Batch[1].ki.wVk == 'A' && Batch[2].ki.dwFlags == KEYEVENTF_KEYUP &&
		Batch[3].ki.wVk == VK_SHIFT && !Keyboard.GetShift());
	Batch.clear();
	Tap(.04, .50);
	CHECK(Keyboard.GetCapsLock() && Batch.size() == 2 && Batch.front().ki.wVk == VK_CAPITAL);
	Batch.clear();
	Keyboard.Layout = TTouchKeyboardLayout::NumPad;
	Tap(.10, .30);
	CHECK(Batch.size() == 2 && Batch[0].ki.wVk == VK_NUMPAD7 && Batch[1].ki.dwFlags == KEYEVENTF_KEYUP);
	Batch.clear();
	Keyboard.RepeatDelay = 1;
	NativeSendMessage(Keyboard.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Keyboard, { 10, 60 }));
	const auto Receivers = TimerReceivers();
	CHECK(Receivers.size() == 1);
	if (Receivers.size() != 1)
		throw TScenarioFailure{};
	auto Tick = NextTimerMessage(*Receivers.begin());
	DispatchMessageW(&Tick);
	NativeSendMessage(Keyboard.GetHandle(), WM_LBUTTONUP, 0, NativePointMessage(Keyboard, { 10, 60 }));
	CHECK(Batch.size() == 2 && Batch[0].ki.wVk == VK_NUMPAD7);
	Recorder.GetOnGestureRecorded().Clear();
	const auto Doc = CaptureForm(F).GetDocument();
	auto Loaded = LoadForm(Lease.Ui(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
}
