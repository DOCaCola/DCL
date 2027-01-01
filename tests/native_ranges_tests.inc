#define RANGE_CHECK(E)                                                                                                                               \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TNativeRangeKeys
{
	TScopedKeyboardState Keyboard;

	TNativeRangeKeys()
	{
		auto Keys = ReadKeyboardTable();
		for (const auto Key : ModifierKeys)
			Keys[Key] = 0;
		Keyboard.Set(Keys);
	}
};

struct TNativeRangeFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	TForm& Root = *Lease.Host();
	TTrackBar& Track = Root.Create<TTrackBar>();
	TProgressBar& Progress = Root.Create<TProgressBar>();
	TTextEdit& Buddy = Root.Create<TTextEdit>();
	TUpDown& Spin = Root.Create<TUpDown>();

	TNativeRangeFixture()
	{
		Track.Parent = &Root;
		Progress.Parent = &Root;
		Buddy.Parent = &Root;
		Spin.Parent = &Root;
		Track.Name = "Track";
		Progress.Name = "Progress";
		Buddy.Name = "Buddy";
		Spin.Name = "Spin";
		Track.SetGeometry(TChildGeometry{ { 5, 5 }, 180, 45 });
		Progress.SetGeometry(TChildGeometry{ { 5, 60 }, 180, 20 });
		Buddy.SetGeometry(TChildGeometry{ { 5, 90 }, 150, 25 });
		Spin.SetGeometry(TChildGeometry{ { 160, 90 }, 20, 25 });
		Buddy.Text = L"authored draft";
		Spin.SetThousands(false);
		Spin.SetAssociate(TComponentRef<TTextEdit>(Buddy));
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	LRESULT Step(int Delta)
	{
		NMUPDOWN N{};
		N.hdr = { Spin.GetHandle(), 0, UDN_DELTAPOS };
		N.iPos = Spin.GetPosition();
		N.iDelta = Delta;
		return NativeSendMessage(Root.GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&N));
	}

	void Draft(const wchar_t* Text)
	{
		NativeSendMessage(Buddy.GetHandle(), EM_SETSEL, 0, -1);
		NativeSendMessage(Buddy.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Text));
	}

	void Clean()
	{
		RANGE_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

void NativeRangeModel()
{
	TNativeRangeFixture F;
	RANGE_CHECK(F.Track.GetMin() == 0 && F.Track.GetMax() == 10 && F.Track.GetPosition() == 0 && F.Track.GetFrequency() == 1);
	RANGE_CHECK(F.Track.GetLineSize() == 1 && F.Track.GetPageSize() == 2 && F.Track.GetShowSelRange());
	RANGE_CHECK(F.Progress.GetMax() == 100 && F.Progress.GetStep() == 10 && !F.Progress.GetMarquee() && F.Progress.GetMarqueeInterval() == 10);
	RANGE_CHECK(F.Spin.GetIncrement() == 1 && F.Spin.GetArrowKeys() && !F.Spin.GetWrap() && F.Spin.GetOrientation() == TRangeOrientation::Vertical);
	unsigned Calls = 0;
	F.Track.GetOnChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Calls;
		});
	F.Spin.GetOnChanging().BindRuntime(F.Root,
		[&](TComponent&, TUpDownChangingArgs&)
		{
			++Calls;
		});
	F.Spin.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&, TUpDownDirection)
		{
			++Calls;
		});
	for (auto* C : std::array<TWinControl*, 3>{ &F.Track, &F.Progress, &F.Spin })
	{
		const auto& Type = GetBuiltinFormComponents()->Describe(*C);
		const auto Defaults = Type.PreparePersistentValues();
		RANGE_CHECK(Type.FindProperty("Position")->GetRole() == TPropertyRole::PersistentValue);
		RANGE_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Type.PreparePersistentPatch(Defaults.GetValues(),
					std::array{ TPropertyAssignment{ "Min", std::int64_t{ 9 } }, TPropertyAssignment{ "Max", std::int64_t{ 8 } } });
			}));
		RANGE_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Type.PreparePersistentPatch(Defaults.GetValues(), std::array{ TPropertyAssignment{ "Position", std::int64_t{ 101 } } });
			}));
		RANGE_CHECK(Throws<std::out_of_range>(
			[&]
			{
				Type.PrepareEdit(*C, std::array{ TPropertyAssignment{ "Min", std::int64_t{ INT64_MAX } } });
			}));
		RANGE_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Type.PrepareEdit(*C, std::array{ TPropertyAssignment{ "Orientation", std::int64_t{ 2 } } });
			}));
	}
	F.Track.SetMin(15);
	RANGE_CHECK(F.Track.GetMin() == 15 && F.Track.GetMax() == 15 && F.Track.GetPosition() == 15);
	F.Track.SetMax(-5);
	RANGE_CHECK(F.Track.GetMin() == -5 && F.Track.GetMax() == -5 && F.Track.GetPosition() == -5);
	F.Track.SetPosition(INT_MAX);
	RANGE_CHECK(F.Track.GetPosition() == -5);
	F.Track.SetRange(-10, 20, 5);
	auto& DefaultsTrack = F.Root.Create<TTrackBar>();
	auto& DefaultsProgress = F.Root.Create<TProgressBar>();
	auto& DefaultsSpin = F.Root.Create<TUpDown>();
	RANGE_CHECK(DefaultsTrack.GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 150, 45 }));
	RANGE_CHECK(DefaultsProgress.GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 150, 17 }));
	RANGE_CHECK(DefaultsSpin.GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 17, 25 }));
	const auto& T = TTrackBar::StaticClass();
	auto Selection = T.PrepareEdit(
		F.Track, std::array{ TPropertyAssignment{ "SelStart", std::int64_t{ -5 } }, TPropertyAssignment{ "SelEnd", std::int64_t{ 15 } } });
	Selection.Apply();
	F.Track.SetMin(0);
	RANGE_CHECK(F.Track.GetSelStart() == 0 && F.Track.GetSelEnd() == 15);
	F.Track.SetMax(10);
	RANGE_CHECK(F.Track.GetSelEnd() == 10);
	RANGE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Track.SetSelStart(11);
		}));
	for (const auto N : { 0, -1 })
	{
		RANGE_CHECK(Throws<std::out_of_range>(
			[&]
			{
				F.Track.SetFrequency(N);
			}));
		RANGE_CHECK(Throws<std::out_of_range>(
			[&]
			{
				F.Track.SetLineSize(N);
			}));
		RANGE_CHECK(Throws<std::out_of_range>(
			[&]
			{
				F.Track.SetPageSize(N);
			}));
		RANGE_CHECK(Throws<std::out_of_range>(
			[&]
			{
				F.Spin.SetIncrement(N);
			}));
		RANGE_CHECK(Throws<std::out_of_range>(
			[&]
			{
				F.Progress.SetMarqueeInterval(N);
			}));
	}
	F.Track.SetRange(0, 10001, 0);
	RANGE_CHECK(F.Track.GetMax() == 10001);
	auto Dense = T.PrepareEdit(
		F.Track, std::array{ TPropertyAssignment{ "Max", std::int64_t{ INT_MAX } }, TPropertyAssignment{ "Frequency", std::int64_t{ INT_MAX } } });
	Dense.Apply();
	RANGE_CHECK(F.Track.GetMax() == INT_MAX && F.Track.GetFrequency() == INT_MAX);
	F.Track.SetRange(INT_MIN, INT_MAX, 0);
	F.Track.SetPosition(INT_MAX);
	RANGE_CHECK(F.Track.GetPosition() == INT_MAX && F.Track.GetMin() == INT_MIN);
	auto Stale = T.PrepareEdit(F.Track, std::array{ TPropertyAssignment{ "Position", std::int64_t{ 0 } } });
	F.Track.SetLineSize(2);
	RANGE_CHECK(!Stale.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Stale.Apply();
			}));
	F.Progress.SetPosition(95);
	F.Progress.StepBy(10);
	RANGE_CHECK(F.Progress.GetConfiguredPosition() == 100);
	F.Progress.SetStep(-7);
	F.Progress.StepIt();
	RANGE_CHECK(F.Progress.GetPosition() == 93);
	F.Progress.SetStep(0);
	F.Progress.StepIt();
	RANGE_CHECK(F.Progress.GetPosition() == 93);
	F.Progress.SetRange(INT_MIN, INT_MAX, INT_MIN);
	F.Progress.StepBy(INT_MIN);
	RANGE_CHECK(F.Progress.GetPosition() == INT_MIN);
	F.Spin.SetRange(-10, -10, INT_MAX);
	RANGE_CHECK(F.Spin.GetPosition() == -10);
	RANGE_CHECK(Calls == 0);
	F.Clean();
	std::puts(
		"NATIVE_RANGES_MODEL defaults=3 tuple=strict partial_bounds=expand positions=clip selection=clip auto_ticks=bounded int32=exact prepared=atomic setters=quiet");
}

void NativeEditMaskAndPositionTip()
{
	TNativeRangeFixture F;
	auto& Field = F.Root.Create<TTextEdit>();
	Field.Parent = &F.Root;
	Field.Text = L"authored draft";
	RANGE_CHECK(Field.GetPasswordChar() == 0 && F.Track.GetPositionToolTip() == TTrackBarPositionToolTip::None);
	Field.SetPasswordChar(L'\u2022');
	F.Track.SetPositionToolTip(TTrackBarPositionToolTip::Top);
	F.Realize();
	const auto Edit = Field.GetHandle(), Track = F.Track.GetHandle();
	RANGE_CHECK(SendMessageW(Edit, EM_GETPASSWORDCHAR, 0, 0) == L'\u2022' && (GetWindowLongPtrW(Edit, GWL_STYLE) & ES_PASSWORD));
	auto Raw = NativeAccessibleRaw(Field);
	VARIANT Protected{};
	RANGE_CHECK(
		SUCCEEDED(Raw.Get()->GetPropertyValue(UIA_IsPasswordPropertyId, &Protected)) && Protected.vt == VT_BOOL && Protected.boolVal == VARIANT_TRUE);
	IUnknown* Value = nullptr;
	RANGE_CHECK(SUCCEEDED(Raw.Get()->GetPatternProvider(UIA_ValuePatternId, &Value)) && !Value);
	Field.SetSelection({ 1, 3 });
	Field.PasswordChar = L'*';
	RANGE_CHECK(Field.GetHandle() == Edit && SendMessageW(Edit, EM_GETPASSWORDCHAR, 0, 0) == L'*' && Field.GetEditText() == L"authored draft" &&
		(Field.GetSelection() == TTextSelection{ 1, 3 }));
	Field.PasswordChar = 0;
	RANGE_CHECK(!SendMessageW(Edit, EM_GETPASSWORDCHAR, 0, 0) && !(GetWindowLongPtrW(Edit, GWL_STYLE) & ES_PASSWORD));
	RANGE_CHECK((GetWindowLongPtrW(Track, GWL_STYLE) & TBS_TOOLTIPS) && SendMessageW(Track, TBM_GETTOOLTIPS, 0, 0));
	const auto PositionTip = reinterpret_cast<HWND>(SendMessageW(Track, TBM_GETTOOLTIPS, 0, 0));
	SendMessageW(PositionTip, WM_CLOSE, 0, 0);
	RANGE_CHECK(IsWindow(PositionTip) && reinterpret_cast<HWND>(SendMessageW(Track, TBM_GETTOOLTIPS, 0, 0)) == PositionTip);
	RANGE_CHECK(SendMessageW(Track, TBM_SETTIPSIDE, TBTS_TOP, 0) == TBTS_TOP);
	F.Track.PositionToolTip = TTrackBarPositionToolTip::Right;
	RANGE_CHECK(F.Track.GetHandle() == Track && SendMessageW(Track, TBM_SETTIPSIDE, TBTS_RIGHT, 0) == TBTS_RIGHT);
	F.Track.PositionToolTip = TTrackBarPositionToolTip::None;
	RANGE_CHECK(!(GetWindowLongPtrW(F.Track.GetHandle(), GWL_STYLE) & TBS_TOOLTIPS) && !SendMessageW(F.Track.GetHandle(), TBM_GETTOOLTIPS, 0, 0));
	Field.PasswordChar = L'*';
	Field.Multiline = true;
	RANGE_CHECK(Field.GetPasswordChar() == L'*' && !SendMessageW(Field.GetHandle(), EM_GETPASSWORDCHAR, 0, 0));
	Field.Multiline = false;
	RANGE_CHECK(SendMessageW(Field.GetHandle(), EM_GETPASSWORDCHAR, 0, 0) == L'*' && Field.GetEditText() == L"authored draft");
	F.Clean();
}

void NativeTrackInteraction()
{
	TNativeRangeKeys Keys;
	TNativeRangeFixture F;
	auto& Track = F.Track;
	RANGE_CHECK(Track.ThumbLength == 20 && Track.SliderVisible);
	RANGE_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Track.ThumbLength = 0;
		}));
	Track.PositionToolTip = TTrackBarPositionToolTip::Top;
	Track.SetRange(0, 100, 25);
	std::string Events;
	Track.GetOnChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Events += 'C';
		});
	Track.GetOnTracking().BindRuntime(F.Root,
		[&](TComponent& Sender)
		{
			RANGE_CHECK(&Sender == &Track && NativeSendMessage(Track.GetHandle(), TBM_GETPOS, 0, 0) == Track.GetPosition());
			Events += 'T';
		});
	F.Realize();
	const auto Window = Track.GetHandle();
	Track.ThumbLength = 24;
	const auto Length = MulDiv(24, static_cast<int>(Track.GetWindowDpi()->Value), 96);
	RANGE_CHECK(Track.GetHandle() == Window && NativeSendMessage(Window, TBM_GETTHUMBLENGTH, 0, 0) == Length);
	RANGE_CHECK(NativeSendMessage(Window, TBM_GETTOOLTIPS, 0, 0));
	RECT Thumb{};
	NativeSendMessage(Window, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&Thumb));
	const auto X = (Thumb.left + Thumb.right) / 2, Y = (Thumb.top + Thumb.bottom) / 2;
	NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(X, Y));
	Events.clear();
	NativeSendMessage(Window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(X + 20, Y));
	RANGE_CHECK(Track.GetPosition() > 25 && Events == "CT");
	Events.clear();
	NativeSendMessage(Window, WM_LBUTTONUP, 0, MAKELPARAM(X + 20, Y));
	RANGE_CHECK(!Events.empty() && Events.find_first_not_of('T') == Events.npos);
	Events.clear();
	NativeSendMessage(Window, WM_KEYDOWN, VK_RIGHT, 0);
	RANGE_CHECK(Events == "CT");
	NativeSendMessage(Window, WM_KEYUP, VK_RIGHT, 0);
	RANGE_CHECK(Events == "CTT");
	Events.clear();
	Track.Position = 5;
	Track.SliderVisible = false;
	RANGE_CHECK((GetWindowLongPtrW(Track.GetHandle(), GWL_STYLE) & TBS_NOTHUMB) && Track.ThumbLength == 24);
	Track.SliderVisible = true;
	RANGE_CHECK(
		!(GetWindowLongPtrW(Track.GetHandle(), GWL_STYLE) & TBS_NOTHUMB) && NativeSendMessage(Track.GetHandle(), TBM_GETTHUMBLENGTH, 0, 0) == Length);
	RANGE_CHECK(Events.empty() && Track.Position == 5);
	F.Clean();
}

void NativeRangeProjection()
{
	TNativeRangeKeys Keys;
	TNativeRangeFixture F;
	unsigned Changes = 0;
	const auto ProgressText = [&]
	{
		std::wstring Text(64, L'\0');
		Text.resize(static_cast<std::size_t>(GetWindowTextW(F.Progress.GetHandle(), Text.data(), 64)));
		return Text;
	};
	F.Progress.Caption = L"Transfer progress";
	F.Track.GetOnChange().BindRuntime(F.Root,
		[&](TComponent& Sender)
		{
			RANGE_CHECK(&Sender == &F.Track && NativeSendMessage(F.Track.GetHandle(), TBM_GETPOS, 0, 0) == F.Track.GetPosition());
			++Changes;
		});
	F.Track.SetFrequency(INT_MAX);
	F.Track.SetRange(INT_MIN, INT_MAX, 70000);
	F.Realize();
	RANGE_CHECK(NativeSendMessage(F.Track.GetHandle(), TBM_GETPOS, 0, 0) == 70000 && ProgressText() == L"Transfer progress");
	NativeSendMessage(F.Track.GetHandle(), TBM_SETPOS, TRUE, 90000);
	NativeSendMessage(
		F.Root.GetHandle(), WM_HSCROLL, MAKEWPARAM(TB_THUMBTRACK, static_cast<WORD>(90000)), reinterpret_cast<LPARAM>(F.Track.GetHandle()));
	RANGE_CHECK(F.Track.GetPosition() == 90000 && F.Track.GetConfiguredPosition() == 70000 && Changes == 1);
	NativeSendMessage(F.Root.GetHandle(), WM_HSCROLL, TB_ENDTRACK, reinterpret_cast<LPARAM>(F.Track.GetHandle()));
	RANGE_CHECK(Changes == 1);
	auto Noop = TTrackBar::StaticClass().PrepareEdit(F.Track, std::array{ TPropertyAssignment{ "Position", std::int64_t{ 70000 } } });
	RANGE_CHECK(!Noop.HasChanges());
	Noop.Apply();
	RANGE_CHECK(F.Track.GetPosition() == 90000);
	F.Track.SetPosition(70000);
	RANGE_CHECK(F.Track.GetPosition() == 70000 && Changes == 1);
	F.Track.SetRange(0, 1000000, 20);
	F.Track.SetFrequency(1);
	const auto Ticks = NativeSendMessage(F.Track.GetHandle(), TBM_GETNUMTICS, 0, 0);
	RECT Channel{};
	GetClientRect(F.Track.GetHandle(), &Channel);
	RANGE_CHECK(Ticks > 2 && Ticks <= Channel.right + 2 && F.Track.GetFrequency() == 1);
	F.Track.SetGeometry(TChildGeometry{ { 5, 5 }, 90, 45 });
	RANGE_CHECK(NativeSendMessage(F.Track.GetHandle(), TBM_GETNUMTICS, 0, 0) < Ticks);
	F.Track.SetGeometry(TChildGeometry{ { 5, 5 }, 180, 45 });
	F.Track.SetRange(0, 100, 20);
	F.Track.SetLineSize(3);
	F.Track.SetPageSize(11);
	NativeSendMessage(F.Track.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
	RANGE_CHECK(F.Track.GetPosition() == 23 && Changes == 2);
	NativeSendMessage(F.Track.GetHandle(), WM_KEYDOWN, VK_NEXT, 0);
	RANGE_CHECK(F.Track.GetPosition() == 34 && Changes == 3);
	NativeSendMessage(F.Track.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
	RANGE_CHECK(F.Track.GetPosition() == 0 && Changes == 4);
	NativeSendMessage(F.Track.GetHandle(), WM_KEYDOWN, VK_END, 0);
	RANGE_CHECK(F.Track.GetPosition() == 100 && Changes == 5);
	F.Track.SetPosition(50);
	const auto WheelBefore = F.Track.GetPosition();
	const auto WheelCalls = Changes;
	UINT Lines = 0;
	RANGE_CHECK(SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &Lines, 0));
	NativeSendMessage(F.Track.GetHandle(), WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
	RANGE_CHECK(F.Track.GetPosition() >= 0 && F.Track.GetPosition() <= 100 && Changes == WheelCalls + (F.Track.GetPosition() != WheelBefore));
	RANGE_CHECK(Lines == 0 ? F.Track.GetPosition() == WheelBefore : F.Track.GetPosition() != WheelBefore);
	F.Track.SetPosition(100);
	const auto QuietCalls = Changes;
	F.Track.SetOrientation(TRangeOrientation::Vertical);
	RANGE_CHECK(F.Track.GetPosition() == 100 && F.Track.GetConfiguredPosition() == 100 && Changes == QuietCalls);
	RANGE_CHECK((GetWindowLongPtrW(F.Track.GetHandle(), GWL_STYLE) & TBS_VERT) != 0);
	F.Track.SetTickStyle(TTrackBarTickStyle::Manual);
	F.Track.SetTick(42);
	RANGE_CHECK(NativeSendMessage(F.Track.GetHandle(), TBM_GETNUMTICS, 0, 0) >= 3);
	F.Track.RecreateHandle();
	RANGE_CHECK(F.Track.GetPosition() == 100 && NativeSendMessage(F.Track.GetHandle(), TBM_GETPOS, 0, 0) == 100);
	F.Progress.SetPosition(35);
	F.Progress.SetStep(-10);
	F.Progress.StepIt();
	RANGE_CHECK(NativeSendMessage(F.Progress.GetHandle(), PBM_GETPOS, 0, 0) == 25);
	F.Progress.SetState(TProgressBarState::Paused);
	F.Progress.SetMarquee(true);
	F.Progress.SetOrientation(TRangeOrientation::Vertical);
	RANGE_CHECK(F.Progress.GetPosition() == 25 && F.Progress.GetStep() == -10 && F.Progress.GetMarquee());
	RANGE_CHECK(NativeSendMessage(F.Progress.GetHandle(), PBM_GETSTATE, 0, 0) == PBST_PAUSED);
	F.Progress.SetMarquee(false);
	RANGE_CHECK(NativeSendMessage(F.Progress.GetHandle(), PBM_GETPOS, 0, 0) == 25 && Changes == QuietCalls && ProgressText() == L"Transfer progress");
	const auto TrackGeometry = F.Track.GetGeometry(), ProgressGeometry = F.Progress.GetGeometry(), SpinGeometry = F.Spin.GetGeometry();
	F.Root.SetFont(TExplicitFont{ L"Segoe UI", 672, 400, false, false, false });
	NativeSendMessage(F.Root.GetHandle(), WM_THEMECHANGED, 0, 0);
	CompleteThemeNotification(F.Root);
	Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(F.Root);
	CompleteThemeNotification(F.Root);
	RANGE_CHECK(F.Track.GetGeometry() == TrackGeometry && F.Progress.GetGeometry() == ProgressGeometry && F.Spin.GetGeometry() == SpinGeometry);
	RANGE_CHECK(F.Track.GetPosition() == 100 && F.Track.GetLineSize() == 3 && F.Track.GetPageSize() == 11 && F.Progress.GetPosition() == 25 &&
		Changes == QuietCalls);
	F.Clean();
	std::puts(
		"NATIVE_RANGES_PROJECTION scroll32=query keyboard=line,page,home,end same=quiet configured=retained recreation=exact progress=step,state,marquee");
}

void NativeSpinInput()
{
	TNativeRangeKeys Keys;
	TNativeRangeFixture F;
	F.Spin.SetRange(0, 10, 4);
	F.Spin.SetIncrement(3);
	F.Realize();
	std::vector<std::string> Order;
	bool Allow = true;
	TUpDownDirection Last = TUpDownDirection::None;
	F.Spin.GetOnChanging().BindRuntime(F.Root,
		[&](TComponent& Sender, TUpDownChangingArgs& A)
		{
			RANGE_CHECK(&Sender == &F.Spin && F.Spin.GetPosition() == A.Previous);
			Order.emplace_back("changing");
			A.Allow = Allow;
			Last = A.Direction;
		});
	F.Buddy.GetOnEditChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Order.emplace_back("buddy");
			RANGE_CHECK(F.Buddy.GetCaption() == L"authored draft");
		});
	F.Spin.GetOnClick().BindRuntime(F.Root,
		[&](TComponent& Sender, TUpDownDirection D)
		{
			RANGE_CHECK(&Sender == &F.Spin && D == Last && F.Spin.GetPosition() == NativeSendMessage(F.Spin.GetHandle(), UDM_GETPOS32, 0, 0));
			Order.emplace_back("click");
		});
	RANGE_CHECK(F.Step(1) == TRUE && F.Spin.GetPosition() == 7 && F.Spin.GetConfiguredPosition() == 4);
	RANGE_CHECK((Order == std::vector<std::string>{ "changing", "buddy", "click" }) && Last == TUpDownDirection::Up);
	Order.clear();
	F.Spin.SetPosition(10);
	RANGE_CHECK(Order.empty());
	F.Step(1);
	RANGE_CHECK((Order == std::vector<std::string>{ "changing" }) && Last == TUpDownDirection::None && F.Spin.GetPosition() == 10);
	Order.clear();
	F.Spin.SetWrap(true);
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == 0 && Last == TUpDownDirection::Up);
	Order.clear();
	F.Spin.SetOrientation(TRangeOrientation::Horizontal);
	F.Step(-1);
	RANGE_CHECK(F.Spin.GetPosition() == 10 && Last == TUpDownDirection::Down);
	Order.clear();
	F.Spin.SetWrap(false);
	F.Spin.SetPosition(4);
	Order.clear();
	NativeSendMessage(F.Buddy.GetHandle(), WM_KEYDOWN, VK_UP, 0);
	RANGE_CHECK(F.Spin.GetPosition() == 7 && Last == TUpDownDirection::Up);
	F.Spin.SetArrowKeys(false);
	const auto NoArrow = F.Spin.GetPosition();
	NativeSendMessage(F.Buddy.GetHandle(), WM_KEYDOWN, VK_UP, 0);
	RANGE_CHECK(F.Spin.GetPosition() == NoArrow);
	F.Spin.SetArrowKeys(true);
	F.Spin.SetPosition(10);
	F.Draft(L"not a number");
	Order.clear();
	Allow = false;
	F.Step(-1);
	RANGE_CHECK(F.Spin.GetPosition() == 10 && F.Buddy.GetEditText() == L"not a number" && (Order == std::vector<std::string>{ "changing" }));
	Allow = true;
	Order.clear();
	F.Step(-1);
	RANGE_CHECK(F.Spin.GetPosition() == 7 && F.Buddy.GetEditText() == L"7");
	F.Draft(L"2");
	Order.clear();
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == 5 && (Order == std::vector<std::string>{ "changing", "buddy", "click" }));
	F.Draft(L"0x8");
	Order.clear();
	F.Step(-1);
	RANGE_CHECK(F.Spin.GetPosition() == 2);
	F.Spin.SetThousands(true);
	F.Spin.SetRange(-5000, 5000, 1000);
	const auto Grouped = F.Buddy.GetEditText();
	F.Spin.SetPosition(0);
	F.Draft(Grouped.c_str());
	Order.clear();
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == 1003);
	F.Spin.SetThousands(false);
	F.Spin.SetPosition(0);
	F.Draft(Grouped.c_str());
	Order.clear();
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == (Grouped == L"1000" ? 1003 : 3));
	F.Spin.SetWrap(true);
	F.Spin.SetRange(INT_MIN, INT_MAX, INT_MAX);
	F.Spin.SetIncrement(INT_MAX);
	Order.clear();
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == INT_MIN && Last == TUpDownDirection::Up);
	F.Clean();
	std::puts("NATIVE_SPIN_INPUT order=changing,buddy,click veto=exact_draft direction=original wrap=wide endpoints=none configured=quiet");
}

void NativeSpinRetirement()
{
	TNativeRangeFixture F;
	F.Realize();
	for (unsigned Operation = 0; Operation < 7; ++Operation)
	{
		auto& Spin = F.Root.Create<TUpDown>();
		Spin.Parent = &F.Root;
		Spin.SetThousands(false);
		Spin.SetRange(0, 10, 0);
		Spin.Realize();
		unsigned Changing = 0, Clicks = 0;
		const auto Self = TComponentRef<TUpDown>(Spin);
		const auto Old = Spin.GetHandle();
		Spin.GetOnClick().BindRuntime(F.Root,
			[&](TComponent&, TUpDownDirection)
			{
				++Clicks;
			});
		Spin.GetOnChanging().BindRuntime(F.Root,
			[&](TComponent&, TUpDownChangingArgs&)
			{
				++Changing;
				if (Operation == 0)
					Spin.SetPosition(6);
				if (Operation == 1)
					Spin.SetMin(4);
				if (Operation == 2)
				{
					Spin.SetEnabled(false);
					Spin.SetEnabled(true);
				}
				if (Operation == 3)
					Spin.RecreateHandle();
				if (Operation == 4)
					F.Root.Erase(Spin);
				if (Operation == 5)
					throw std::runtime_error("spin changing callback");
				if (Operation == 6 && Changing == 1)
				{
					NMUPDOWN Nested{};
					Nested.hdr = { Spin.GetHandle(), 0, UDN_DELTAPOS };
					Nested.iDelta = 1;
					RANGE_CHECK(NativeSendMessage(F.Root.GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&Nested)) == TRUE);
				}
			});
		const auto Attempt = [&]
		{
			Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
			NMUPDOWN N{};
			N.hdr = { Old, 0, UDN_DELTAPOS };
			N.iDelta = 1;
			const auto Result = NativeSendMessage(F.Root.GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&N));
			Detail::TCallbackFailureScope::Check();
			RANGE_CHECK(Result == TRUE);
		};
		if (Operation == 5)
			RANGE_CHECK(Throws<std::runtime_error>(Attempt));
		else
			Attempt();
		RANGE_CHECK(Changing == (Operation == 6 ? 2U : 1U) && Clicks == (Operation == 6 ? 1U : 0U));
		if (Self)
		{
			RANGE_CHECK(Spin.GetPosition() == (Operation == 0 ? 6 : Operation == 1 ? 4 : Operation == 6 ? 1 : 0));
			F.Root.Erase(Spin);
		}
	}
	F.Spin.SetRange(0, 10, 0);
	unsigned Clicks = 0;
	F.Spin.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&, TUpDownDirection)
		{
			++Clicks;
		});
	F.Spin.GetOnChanging().BindRuntime(F.Root,
		[&](TComponent&, TUpDownChangingArgs&)
		{
			F.Spin.SetAssociate({});
		});
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == 0 && Clicks == 0 && !F.Spin.GetAssociate());
	F.Spin.GetOnChanging().Clear();
	F.Spin.SetAssociate(TComponentRef<TTextEdit>(F.Buddy));
	F.Buddy.GetOnEditChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			F.Spin.SetPosition(7);
		});
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == 7 && F.Buddy.GetEditText() == L"7" && Clicks == 0);
	F.Clean();
	std::puts("NATIVE_SPIN_RETIRE changing_cases=7 nested_latest=1 buddy_after_change=retired throw=veto native_generation=checked");
}

void NativeSpinAssociations()
{
	TNativeRangeFixture F;
	F.Realize();
	const auto Buddy = TComponentRef<TTextEdit>(F.Buddy);
	const auto AuthoredWidth = [&]
	{
		return F.Spin.GetNativeBounds()->Width == MulDiv(20, static_cast<int>(F.Spin.GetWindowDpi()->Value), 96);
	};
	RANGE_CHECK(AuthoredWidth());
	auto& Other = F.Root.Create<TUpDown>();
	Other.Parent = &F.Root;
	RANGE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Other.SetAssociate(Buddy);
		}));
	RANGE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Buddy.SetMultiline(true);
		}));
	RANGE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			TTextEdit::StaticClass().PrepareEdit(F.Buddy, std::array{ TPropertyAssignment{ "Multiline", true } });
		}));
	auto& Panel = F.Root.Create<TPanel>();
	Panel.Parent = &F.Root;
	auto& WrongParent = F.Root.Create<TTextEdit>();
	WrongParent.Parent = &Panel;
	RANGE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Spin.SetAssociate(TComponentRef<TTextEdit>(WrongParent));
		}));
	TUiContext OtherUi;
	auto Foreign = MakeComponent<TTextEdit>(TConstructionContext(OtherUi));
	RANGE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Spin.SetAssociate(TComponentRef<TTextEdit>(*Foreign));
		}));
	RANGE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			TUpDown::StaticClass().PrepareEdit(F.Spin, std::array{ TPropertyAssignment{ "Associate", TComponentRef<TComponent>(F.Track) } });
		}));
	const auto SpinGeometry = F.Spin.GetGeometry(), BuddyGeometry = F.Buddy.GetGeometry();
	F.Buddy.RecreateHandle();
	RANGE_CHECK(F.Spin.GetAssociate().Get() == &F.Buddy &&
		reinterpret_cast<HWND>(NativeSendMessage(F.Spin.GetHandle(), UDM_GETBUDDY, 0, 0)) == F.Buddy.GetHandle());
	RANGE_CHECK(F.Spin.GetGeometry() == SpinGeometry && F.Buddy.GetGeometry() == BuddyGeometry && AuthoredWidth());
	F.Buddy.SetReadOnly(true);
	RANGE_CHECK(!NativeSendMessage(F.Spin.GetHandle(), UDM_GETBUDDY, 0, 0));
	const auto Before = F.Spin.GetPosition();
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == Before);
	F.Buddy.SetReadOnly(false);
	F.Spin.SetAssociate({});
	F.Spin.SetAssociate(Buddy);
	RANGE_CHECK(AuthoredWidth());
	F.Buddy.Parent = &Panel;
	RANGE_CHECK(!F.Spin.GetAssociate() && !NativeSendMessage(F.Spin.GetHandle(), UDM_GETBUDDY, 0, 0));
	F.Buddy.Parent = &F.Root;
	F.Spin.SetAssociate(Buddy);
	F.Root.Erase(F.Buddy);
	RANGE_CHECK(!Buddy && !F.Spin.GetAssociate() && !NativeSendMessage(F.Spin.GetHandle(), UDM_GETBUDDY, 0, 0));
	F.Step(1);
	RANGE_CHECK(F.Spin.GetPosition() == Before + 1);
	F.Clean();
	std::puts(
		"NATIVE_SPIN_ASSOCIATE typed=1 unique=1 wrong_parent_context_multiline=refused recreate=retained reparent_delete=cleared geometry=authored standalone=works");
}

void NativeRangeAccessibility()
{
	TNativeRangeFixture F;
	F.Track.SetRange(-5, 20, 2);
	F.Spin.SetRange(-5, 20, 2);
	F.Realize();
	unsigned TrackCalls = 0, SpinCalls = 0, BuddyCalls = 0;
	F.Track.GetOnChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++TrackCalls;
		});
	F.Spin.GetOnChanging().BindRuntime(F.Root,
		[&](TComponent&, TUpDownChangingArgs&)
		{
			++SpinCalls;
		});
	F.Spin.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&, TUpDownDirection)
		{
			++SpinCalls;
		});
	F.Buddy.GetOnEditChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++BuddyCalls;
		});
	auto Track = NativeAccessibleRaw(F.Track), Progress = NativeAccessibleRaw(F.Progress), Spin = NativeAccessibleRaw(F.Spin);
	ToolbarInteger(*Track.Get(), UIA_ControlTypePropertyId, UIA_SliderControlTypeId);
	ToolbarInteger(*Progress.Get(), UIA_ControlTypePropertyId, UIA_ProgressBarControlTypeId);
	ToolbarInteger(*Spin.Get(), UIA_ControlTypePropertyId, UIA_SpinnerControlTypeId);
	auto T = NativeAccessiblePattern<IRangeValueProvider>(*Track.Get(), UIA_RangeValuePatternId);
	auto P = NativeAccessiblePattern<IRangeValueProvider>(*Progress.Get(), UIA_RangeValuePatternId);
	auto S = NativeAccessiblePattern<IRangeValueProvider>(*Spin.Get(), UIA_RangeValuePatternId);
	double Value = 0;
	BOOL ReadOnly = FALSE;
	RANGE_CHECK(T->get_Value(&Value) == S_OK && Value == 2 && T->get_Minimum(&Value) == S_OK && Value == -5);
	RANGE_CHECK(T->get_Maximum(&Value) == S_OK && Value == 20 && T->get_SmallChange(&Value) == S_OK && Value == 1);
	RANGE_CHECK(T->get_LargeChange(&Value) == S_OK && Value == 2 && S->get_LargeChange(&Value) == S_OK && Value == 0);
	RANGE_CHECK(P->get_IsReadOnly(&ReadOnly) == S_OK && ReadOnly && P->SetValue(12) == UIA_E_INVALIDOPERATION);
	RANGE_CHECK(
		T->SetValue(.5) == E_INVALIDARG && T->SetValue(21) == E_INVALIDARG && T->SetValue(std::numeric_limits<double>::infinity()) == E_INVALIDARG);
	RANGE_CHECK(T->SetValue(8) == S_OK && F.Track.GetPosition() == 2);
	DrainAccessibleSourceCommands();
	RANGE_CHECK(F.Track.GetPosition() == 8 && F.Track.GetConfiguredPosition() == 2 && TrackCalls == 1);
	RANGE_CHECK(S->SetValue(9) == S_OK);
	DrainAccessibleSourceCommands();
	RANGE_CHECK(
		F.Spin.GetPosition() == 9 && F.Spin.GetConfiguredPosition() == 2 && F.Buddy.GetEditText() == L"9" && SpinCalls == 0 && BuddyCalls == 0);
	RANGE_CHECK(S->SetValue(10) == S_OK);
	F.Spin.SetEnabled(false);
	F.Spin.SetEnabled(true);
	DrainAccessibleSourceCommands();
	RANGE_CHECK(F.Spin.GetPosition() == 9 && SpinCalls == 0);
	F.Track.SetEnabled(false);
	RANGE_CHECK(T->SetValue(10) == UIA_E_ELEMENTNOTENABLED);
	F.Track.SetEnabled(true);
	RANGE_CHECK(S->SetValue(11) == S_OK);
	F.Buddy.RecreateHandle();
	DrainAccessibleSourceCommands();
	RANGE_CHECK(F.Spin.GetPosition() == 9);
	RANGE_CHECK(S->SetValue(11) == S_OK);
	F.Draft(L"3");
	DrainAccessibleSourceCommands();
	RANGE_CHECK(F.Spin.GetPosition() == 9);
	F.Progress.SetMarquee(true);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	RANGE_CHECK(P->get_Value(&Value) == UIA_E_ELEMENTNOTAVAILABLE);
	auto Marquee = NativeAccessibleRaw(F.Progress);
	RANGE_CHECK(Marquee->GetPatternProvider(UIA_RangeValuePatternId, &Pattern) == S_OK && !Pattern);
	F.Progress.SetMarquee(false);
	auto Determinate = NativeAccessibleRaw(F.Progress);
	RANGE_CHECK(Determinate->GetPatternProvider(UIA_RangeValuePatternId, &Pattern) == S_OK && Pattern);
	auto Restored = NativeAccessiblePattern<IRangeValueProvider>(*Determinate.Get(), UIA_RangeValuePatternId);
	RANGE_CHECK(Restored->get_Value(&Value) == S_OK && Value == 0);
	F.Track.RecreateHandle();
	RANGE_CHECK(T->get_Value(&Value) == UIA_E_ELEMENTNOTAVAILABLE && T->SetValue(4) == UIA_E_ELEMENTNOTAVAILABLE);
	auto Replacement = NativeAccessibleRaw(F.Track);
	auto NewRange = NativeAccessiblePattern<IRangeValueProvider>(*Replacement.Get(), UIA_RangeValuePatternId);
	RANGE_CHECK(NewRange->get_Value(&Value) == S_OK && Value == 8);
	F.Clean();
	std::puts(
		"NATIVE_RANGES_UIA roles=slider,progress,spinner integers=checked queued=retired absolute_spin=quiet marquee=indeterminate replacement=distinct");
}

void NativeRangeDesign()
{
	struct TRangeDesignTag
	{
	};

	TNativeFixtureLease<TRangeDesignTag> F;
	auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui(), TConstructionMode::Design()));
	auto& Track = Root->Create<TTrackBar>();
	Track.Parent = Root.get();
	auto& Progress = Root->Create<TProgressBar>();
	Progress.Parent = Root.get();
	Progress.SetMarquee(true);
	auto& Buddy = Root->Create<TTextEdit>();
	Buddy.Parent = Root.get();
	Buddy.Text = L"design draft";
	auto& Spin = Root->Create<TUpDown>();
	Spin.Parent = Root.get();
	Spin.SetAssociate(TComponentRef<TTextEdit>(Buddy));
	unsigned Calls = 0;
	Track.GetOnChange().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Spin.GetOnChanging().BindRuntime(*Root,
		[&](TComponent&, TUpDownChangingArgs&)
		{
			++Calls;
		});
	Spin.GetOnClick().BindRuntime(*Root,
		[&](TComponent&, TUpDownDirection)
		{
			++Calls;
		});
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	RANGE_CHECK(NativeSendMessage(Track.GetHandle(), TBM_GETPOS, 0, 0) == 0 && !NativeSendMessage(Spin.GetHandle(), UDM_GETBUDDY, 0, 0));
	NativeSendMessage(Track.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
	NativeSendMessage(Track.GetHandle(), TBM_SETPOS, TRUE, 5);
	NMUPDOWN N{};
	N.hdr = { Spin.GetHandle(), 0, UDN_DELTAPOS };
	N.iDelta = 1;
	NativeSendMessage(Root->GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&N));
	RANGE_CHECK(Track.GetPosition() == 0 && NativeSendMessage(Track.GetHandle(), TBM_GETPOS, 0, 0) == 0 && Spin.GetPosition() == 0 &&
		Buddy.GetEditText() == L"design draft" && Calls == 0);
	auto Raw = NativeAccessibleRaw(Track);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	RANGE_CHECK(Raw->GetPatternProvider(UIA_RangeValuePatternId, &Pattern) == S_OK && !Pattern);
	Root->ReleaseHandle();
	RANGE_CHECK(!F.App().GetLastException());
	std::puts("NATIVE_RANGES_DESIGN real_controls=1 input=inert buddy_draft=exact marquee=static app_calls=0");
}

void NativeRanges()
{
	AccessibilityProtocolValues();
	AccessibleTextMetadataBinding();
	NativeRangeModel();
	NativeEditMaskAndPositionTip();
	NativeTrackInteraction();
	NativeRangeProjection();
	NativeSpinInput();
	NativeSpinRetirement();
	NativeSpinAssociations();
	NativeRangeAccessibility();
	NativeRangeDesign();
}

#undef RANGE_CHECK
