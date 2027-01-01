template<class T>
T& RangeNamed(TLoadedForm& Loaded, std::string_view Name)
{
	return *GetFormComponent<T>(Loaded.GetRoot(), Name).Get();
}

void VerifyRanges(TWorkbenchForm& Root, TLoadedForm& Loaded, const std::shared_ptr<const TFormComponentSet>& Components)
{
	auto& Track = RangeNamed<TTrackBar>(Loaded, "RangeTrack");
	auto& Progress = RangeNamed<TProgressBar>(Loaded, "RangeProgress");
	auto& Spin = RangeNamed<TUpDown>(Loaded, "RangeSpin");
	auto& Buddy = RangeNamed<TTextEdit>(Loaded, "SpinBuddy");
	Require(Track.GetConfiguredPosition() == 25 && Progress.GetConfiguredPosition() == 40 && Spin.GetConfiguredPosition() == 12,
		"Authored range position differs");
	Require(
		Spin.GetAssociate().Get() == &Buddy && Spin.GetParent() == Buddy.GetParent() && Spin.GetOwner() == &Root, "Authored buddy relation differs");
	Require(reinterpret_cast<HWND>(SendMessageW(Spin.GetHandle(), UDM_GETBUDDY, 0, 0)) == Buddy.GetHandle(), "Explicit native buddy missing");
	Require((GetWindowLongPtrW(Spin.GetHandle(), GWL_STYLE) & (UDS_AUTOBUDDY | UDS_ALIGNLEFT | UDS_ALIGNRIGHT | UDS_SETBUDDYINT)) == 0,
		"Spin uses an implicit buddy or native text owner");
	const auto TrackCalls = Root.Calls("RangeTrack_OnChange");
	SendMessageW(Track.GetHandle(), TBM_SETPOS, TRUE, 31);
	SendMessageW(Track.GetParent()->GetHandle(), WM_HSCROLL, TB_THUMBTRACK, reinterpret_cast<LPARAM>(Track.GetHandle()));
	Require(Track.GetPosition() == 31 && Track.GetConfiguredPosition() == 25 && Root.Calls("RangeTrack_OnChange") == TrackCalls + 1,
		"Track input/current callback differs");
	SendMessageW(Track.GetParent()->GetHandle(), WM_HSCROLL, TB_ENDTRACK, reinterpret_cast<LPARAM>(Track.GetHandle()));
	Require(Root.Calls("RangeTrack_OnChange") == TrackCalls + 1, "Unchanged Track input emitted a callback");
	const auto BuddyCaption = std::wstring(Buddy.GetCaption());
	const auto SpinGeometry = Spin.GetGeometry(), BuddyGeometry = Buddy.GetGeometry();
	const auto Step = [&](int Delta)
	{
		NMUPDOWN N{};
		N.hdr = { Spin.GetHandle(), 0, UDN_DELTAPOS };
		N.iPos = Spin.GetPosition();
		N.iDelta = Delta;
		Require(SendMessageW(Track.GetParent()->GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&N)) == TRUE, "Spin native delta was not owned");
	};
	Root.RangeTrace.clear();
	Root.VetoSpin = true;
	Step(1);
	Require(Spin.GetPosition() == 12 && (Root.RangeTrace == std::vector<std::string>{ "changing" }), "Spin veto wrote state or clicked");
	Root.VetoSpin = false;
	Root.RangeTrace.clear();
	Step(1);
	Require(Spin.GetPosition() == 15 && Spin.GetConfiguredPosition() == 12 && Buddy.GetEditText() == L"15" && Buddy.GetCaption() == BuddyCaption,
		"Spin accepted snapshot/buddy draft differs");
	Require((Root.RangeTrace == std::vector<std::string>{ "changing", "buddy", "click" }) && Root.LastDirection == TUpDownDirection::Up,
		"Typed spin callback order or direction differs");
	Root.RangeTrace.clear();
	Spin.SetPosition(150);
	Step(1);
	Require(Spin.GetPosition() == -50 && Root.LastDirection == TUpDownDirection::Up, "Wrapped spin direction differs");
	Spin.SetPosition(12);
	Root.RangeTrace.clear();
	Progress.StepIt();
	Require(Progress.GetConfiguredPosition() == 33 && Progress.GetPosition() == 33 && Root.RangeTrace.empty(), "Quiet progress step differs");
	Progress.SetPosition(40);
	Track.SetPosition(25);
	Track.SetOrientation(TRangeOrientation::Vertical);
	Track.SetOrientation(TRangeOrientation::Horizontal);
	Require(Track.GetConfiguredPosition() == 25 && Track.GetPosition() == 25 && Spin.GetPosition() == 12 && Root.RangeTrace.empty(),
		"Programmatic range projection called handlers");
	Require(Spin.GetGeometry() == SpinGeometry && Buddy.GetGeometry() == BuddyGeometry, "Native buddy changed authored geometry");
	const auto Captured = CaptureForm(Loaded).GetDocument();
	const auto& Catalog = Components->GetCatalog();
	const auto Json = WriteForm(Captured, Catalog);
	Require(ReadForm(Json, Catalog) == Captured, "Range capture JSON differs");
	TFormLoadOptions O;
	O.Components = Components;
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Root.GetContext(), Json, O);
	auto& DS = RangeNamed<TUpDown>(Design, "RangeSpin");
	auto& DB = RangeNamed<TTextEdit>(Design, "SpinBuddy");
	Require(DS.GetAssociate().Get() == &DB && DS.GetConfiguredPosition() == 12 && DS.GetPosition() == 12 && DB.GetCaption() == BuddyCaption,
		"Design range/buddy source differs");
	Require(Design.GetSource() == Captured && DS.GetOnChanging().GetBindingKind() == TEventBindingKind::Empty &&
			DS.GetOnClick().GetBindingKind() == TEventBindingKind::Empty,
		"Design typed event binding is not inert");
	std::puts(
		"WORKBENCH_RANGES classes=3 typed=changing,direction track=current input_order=changing,buddy,click veto=exact wrap=original configured=capture buddy=typed design=inert");
}
