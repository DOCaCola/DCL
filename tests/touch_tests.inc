void TouchControls()
{
	TOwnedLease Lease;
	auto& F = *Lease.Host();
	F.Name = "TouchForm";
	auto& Panel = F.Create<TPanel>();
	Panel.Name = "Surface";
	Panel.Parent = &F;
	F.Realize();
	POINT Origin{};
	ClientToScreen(Panel.GetHandle(), &Origin);
	GESTURENOTIFYSTRUCT Initial{ sizeof(Initial) };
	Initial.hwndTarget = Panel.GetHandle();
	Initial.ptsLocation = { static_cast<short>(Origin.x), static_cast<short>(Origin.y) };
	SendMessageW(Panel.GetHandle(), WM_GESTURENOTIFY, 0, reinterpret_cast<LPARAM>(&Initial));
	GESTURECONFIG Tap{ GID_PRESSANDTAP };
	UINT Requested = 1;
	CHECK(GetGestureConfig(Panel.GetHandle(), 0, 0, &Requested, &Tap, sizeof(Tap)) && (Tap.dwWant & GC_PRESSANDTAP));
	auto TabletStatus = [&]
	{
		return SendMessageW(Panel.GetHandle(), WM_TABLET_QUERYSYSTEMGESTURESTATUS, 0, MAKELPARAM(Origin.x, Origin.y));
	};
	CHECK(!(TabletStatus() & TABLET_DISABLE_PRESSANDHOLD));
	F.Touch.TabletOptions = TTabletOptions::None;
	CHECK(TabletStatus() & TABLET_DISABLE_PRESSANDHOLD);
	F.Touch.TabletOptions = TTabletOptions::PressAndHold;
	auto& Manager = F.Create<TGestureManager>();
	Manager.Name = "Gestures";
	const std::array Definitions{ TGestureDefinition{ -1, L"Ramp", 14, 10, { { 0, 50 }, { 30, 15 }, { 75, 15 }, { 90, 0 } } } };
	Manager.CustomGestures = TGestureDefinitions(Definitions);
	auto& Actions = F.Create<TActionList>();
	Actions.Name = "Commands";
	F.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Back = Actions.Add();
	Back.Name = "Back";
	Manager.AssignGesture(Panel, -1).Name = "RampBinding";
	Manager.AssignGesture(Panel, static_cast<int>(TStandardGesture::Left), &Back).Name = "LeftBinding";
	Panel.Touch.InteractiveGestures = TInteractiveGestures::Pan | TInteractiveGestures::Rotate;
	Panel.Touch.InteractiveGestureOptions = TInteractiveGestureOptions::PanInertia;
	const auto Doc = CaptureForm(F).GetDocument();
	const auto Text = WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog());
	CHECK(Text.find("\"points\"") != Text.npos);
	auto Loaded = LoadForm(Lease.Ui(), Text);
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
	int Executed = 0;
	Back.GetOnExecute().BindRuntime(F,
		[&](TComponent&)
		{
			++Executed;
		});
	int Recognized = 0;
	Panel.GetOnGesture().BindRuntime(F,
		[&](TComponent&, const TGestureEventInfo& G, bool& Handled)
		{
			Recognized = G.GestureID;
			Handled = G.GestureID < 0;
		});
	const std::array Translated{ TGesturePoint{ 8, 107 }, TGesturePoint{ 67, 36 }, TGesturePoint{ 157, 37 }, TGesturePoint{ 188, 7 } };
	CHECK(Manager.ProcessStroke(Panel, Translated) && Recognized == -1);
	CHECK(Manager.ProcessStroke(Panel, std::array{ TGesturePoint{ 130, 5 }, TGesturePoint{ 42, 6 }, TGesturePoint{ 3, 5 } }) && Recognized == 1);
	CHECK(!Manager.ProcessStroke(F, Translated));
	CHECK(Executed == 1);
	const auto Stroke = [&](bool Cancel)
	{
		NativeSendMessage(Panel.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(130, 5));
		NativeSendMessage(Panel.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(42, 6));
		if (Cancel)
			NativeSendMessage(Panel.GetHandle(), WM_CANCELMODE, 0, 0);
		NativeSendMessage(Panel.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(3, 5));
	};
	Stroke(true);
	CHECK(Executed == 1);
	Stroke(false);
	CHECK(Executed == 2);

	POINT P{};
	ClientToScreen(Panel.GetHandle(), &P);
	GESTURENOTIFYSTRUCT Notify{ sizeof(Notify) };
	Notify.hwndTarget = Panel.GetHandle();
	Notify.ptsLocation = { static_cast<short>(P.x), static_cast<short>(P.y) };
	SendMessageW(Panel.GetHandle(), WM_GESTURENOTIFY, 0, reinterpret_cast<LPARAM>(&Notify));
	GESTURECONFIG Config{ GID_PAN };
	UINT Count = 1;
	CHECK(GetGestureConfig(Panel.GetHandle(), 0, 0, &Count, &Config, sizeof(Config)));
	CHECK((Config.dwWant & GC_PAN_WITH_INERTIA) && (Config.dwBlock & GC_PAN_WITH_GUTTER));
	GESTUREINFO Info{ sizeof(Info) };
	Info.dwID = GID_PRESSANDTAP;
	Info.dwFlags = GF_END;
	Info.ullArguments = MAKELONG(-4, 6);
	const auto Event = ::Dcl::Detail::DecodeGesture(Info, { 30, 40 });
	CHECK(Event.GestureID == 256 + GID_PRESSANDTAP && Event.Flags == TGestureFlags::End);
	CHECK(Event.TapLocation.X == 26 && Event.TapLocation.Y == 46);
}
