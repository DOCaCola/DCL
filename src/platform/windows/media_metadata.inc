HWND TAnimate::CreateWindowHandle(CREATESTRUCTW Params)
{
	Params.style |= Detail::TMediaAccess::Style(*this);
	return TWinControl::CreateWindowHandle(Params);
}

void TAnimate::NativeHandleCreated()
{
	if (GetMode() == TCreationMode::Runtime && (Settings_.Active || !Settings_.FileName.empty() || !Settings_.ResName.empty() || Settings_.ResID))
	{
		const TComponentRef<TAnimate> Self(*this);
		OpenClip();
		if (Self && Opened_ && Settings_.Active)
			Play();
	}
}

void TAnimate::NativeHandleDestroyed()
{
	ReleaseClip(false);
}

TAnimate::TAnimate(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::Animate, TConstructionModes::RuntimeAndDesign)
	, OnOpen_(*this)
	, OnClose_(*this)
	, OnStart_(*this)
	, OnStop_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 100, 80 });
	SetBackgroundColor(TParentColor{});
}

const TClassIdentity& TAnimate::StaticIdentity()
{
	static const TClassIdentity Id("TAnimate", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 100, 80 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TAnimate::GetClassIdentity() const
{
	return StaticIdentity();
}

void TAnimate::Change(TSettings Next)
{
	TDispatchScope Scope(GetContext());
	Detail::TMediaAccess::Validate(Next);
	if (Settings_ == Next)
		return;
	if (Opened_ && Next.FileName == Settings_.FileName && Next.ResID == Settings_.ResID && Next.ResName == Settings_.ResName &&
		Next.ResourceModule == Settings_.ResourceModule && (Next.StartFrame > Count_ || Next.StopFrame > Count_))
		throw std::out_of_range("Animation frame exceeds the clip length.");
	const TComponentRef<TAnimate> Self(*this);
	const bool WasOpen = Opened_;
	std::swap(Settings_, Next);
	try
	{
		Project(Next);
	}
	catch (...)
	{
		if (Self)
		{
			std::swap(Settings_, Next);
			if (WasOpen && !Opened_ && GetHandle())
			{
				OpenClip();
				if (Self && Opened_ && Settings_.Active)
					Play();
			}
		}
		throw;
	}
}

std::wstring_view TAnimate::GetFileName() const
{
	GetContext().CheckThread();
	return Settings_.FileName;
}

void TAnimate::SetFileName(std::wstring_view Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.FileName = Value;
	if (!Value.empty())
	{
		Next.ResID = 0;
		Next.ResName.clear();
	}
	Change(std::move(Next));
}

std::wstring_view TAnimate::GetResName() const
{
	GetContext().CheckThread();
	return Settings_.ResName;
}

void TAnimate::SetResName(std::wstring_view Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.ResName = Value;
	if (!Value.empty())
	{
		Next.FileName.clear();
		Next.ResID = 0;
	}
	Change(std::move(Next));
}

int TAnimate::GetResID() const
{
	GetContext().CheckThread();
	return Settings_.ResID;
}

void TAnimate::SetResID(int Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.ResID = Value;
	if (Value)
	{
		Next.FileName.clear();
		Next.ResName.clear();
	}
	Change(std::move(Next));
}

std::wstring_view TAnimate::GetResourceModule() const
{
	GetContext().CheckThread();
	return Settings_.ResourceModule;
}

void TAnimate::SetResourceModule(std::wstring_view Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.ResourceModule = Value;
	Change(std::move(Next));
}

bool TAnimate::GetActive() const
{
	GetContext().CheckThread();
	return Settings_.Active;
}

void TAnimate::SetActive(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.Active = Value;
	Change(std::move(Next));
}

bool TAnimate::GetCenter() const
{
	GetContext().CheckThread();
	return Settings_.Center;
}

void TAnimate::SetCenter(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.Center = Value;
	Change(std::move(Next));
}

bool TAnimate::GetTransparent() const
{
	GetContext().CheckThread();
	return Settings_.Transparent;
}

void TAnimate::SetTransparent(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.Transparent = Value;
	Change(std::move(Next));
}

int TAnimate::GetRepetitions() const
{
	GetContext().CheckThread();
	return Settings_.Repetitions;
}

void TAnimate::SetRepetitions(int Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.Repetitions = Value;
	Change(std::move(Next));
}

int TAnimate::GetStartFrame() const
{
	GetContext().CheckThread();
	return Settings_.StartFrame;
}

void TAnimate::SetStartFrame(int Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.StartFrame = Value;
	Change(std::move(Next));
}

int TAnimate::GetStopFrame() const
{
	GetContext().CheckThread();
	return Settings_.StopFrame;
}

void TAnimate::SetStopFrame(int Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.StopFrame = Value;
	Change(std::move(Next));
}

bool TAnimate::GetTimers() const
{
	GetContext().CheckThread();
	return Settings_.Timers;
}

void TAnimate::SetTimers(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.Timers = Value;
	Change(std::move(Next));
}

TEvent<>& TAnimate::GetOnOpen()
{
	return OnOpen_;
}

TEvent<>& TAnimate::GetOnClose()
{
	return OnClose_;
}

TEvent<>& TAnimate::GetOnStart()
{
	return OnStart_;
}

TEvent<>& TAnimate::GetOnStop()
{
	return OnStop_;
}

TAnimate::TSettings Detail::TMediaAccess::Read(TAnimate*, std::span<const TPropertyValue> V)
{
	return { std::get<std::wstring>(V[0]), std::get<std::wstring>(V[1]), CheckedIntegerCast<int>(std::get<std::int64_t>(V[2])),
		std::get<std::wstring>(V[3]), std::get<bool>(V[4]), std::get<bool>(V[5]), std::get<bool>(V[6]),
		CheckedIntegerCast<int>(std::get<std::int64_t>(V[7])), CheckedIntegerCast<int>(std::get<std::int64_t>(V[8])),
		CheckedIntegerCast<int>(std::get<std::int64_t>(V[9])), std::get<bool>(V[10]) };
}

void TMediaPlayer::NativeHandleCreated()
{
	if (GetMode() == TCreationMode::Runtime && Settings_.AutoOpen)
		Open();
}

void TMediaPlayer::NativeHandleDestroyed()
{
	ReleaseDevice();
}

TMediaPlayer::TMediaPlayer(TConstructionKey Key)
	: TCustomControl(Key)
	, OnNotify_(*this)
	, OnClick_(*this)
	, OnPostClick_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 240, 30 });
}

const TClassIdentity& TMediaPlayer::StaticIdentity()
{
	static const TClassIdentity Id("TMediaPlayer", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 240, 30 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TMediaPlayer::GetClassIdentity() const
{
	return StaticIdentity();
}

void TMediaPlayer::Change(TSettings Next)
{
	TDispatchScope Scope(GetContext());
	Detail::TMediaAccess::Validate(Next);
	if (Settings_ == Next)
		return;
	std::swap(Settings_, Next);
	Project(Next);
}

TMediaDeviceType TMediaPlayer::GetDeviceType() const
{
	GetContext().CheckThread();
	return Settings_.DeviceType;
}

void TMediaPlayer::SetDeviceType(TMediaDeviceType Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.DeviceType = Value;
	Change(std::move(Next));
}

std::wstring_view TMediaPlayer::GetFileName() const
{
	GetContext().CheckThread();
	return Settings_.FileName;
}

void TMediaPlayer::SetFileName(std::wstring_view Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.FileName = Value;
	Change(std::move(Next));
}

bool TMediaPlayer::GetAutoOpen() const
{
	GetContext().CheckThread();
	return Settings_.AutoOpen;
}

void TMediaPlayer::SetAutoOpen(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.AutoOpen = Value;
	Change(std::move(Next));
}

bool TMediaPlayer::GetAutoEnable() const
{
	GetContext().CheckThread();
	return Settings_.AutoEnable;
}

void TMediaPlayer::SetAutoEnable(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.AutoEnable = Value;
	Change(std::move(Next));
}

bool TMediaPlayer::GetAutoRewind() const
{
	GetContext().CheckThread();
	return Settings_.AutoRewind;
}

void TMediaPlayer::SetAutoRewind(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.AutoRewind = Value;
	Change(std::move(Next));
}

bool TMediaPlayer::GetShareable() const
{
	GetContext().CheckThread();
	return Settings_.Shareable;
}

void TMediaPlayer::SetShareable(bool Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.Shareable = Value;
	Change(std::move(Next));
}

TMediaButtons TMediaPlayer::GetVisibleButtons() const
{
	GetContext().CheckThread();
	return Settings_.VisibleButtons;
}

void TMediaPlayer::SetVisibleButtons(TMediaButtons Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.VisibleButtons = Value;
	Change(std::move(Next));
}

TMediaButtons TMediaPlayer::GetEnabledButtons() const
{
	GetContext().CheckThread();
	return Settings_.EnabledButtons;
}

void TMediaPlayer::SetEnabledButtons(TMediaButtons Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.EnabledButtons = Value;
	Change(std::move(Next));
}

TMediaButtons TMediaPlayer::GetColoredButtons() const
{
	GetContext().CheckThread();
	return Settings_.ColoredButtons;
}

void TMediaPlayer::SetColoredButtons(TMediaButtons Value)
{
	CheckMutable();
	auto Next = Settings_;
	Next.ColoredButtons = Value;
	Change(std::move(Next));
}

TEvent<TMediaNotify>& TMediaPlayer::GetOnNotify()
{
	return OnNotify_;
}

TEvent<TMediaButton, bool&>& TMediaPlayer::GetOnClick()
{
	return OnClick_;
}

TEvent<TMediaButton>& TMediaPlayer::GetOnPostClick()
{
	return OnPostClick_;
}

TMediaPlayer::TSettings Detail::TMediaAccess::Read(TMediaPlayer*, std::span<const TPropertyValue> V)
{
	return { static_cast<TMediaDeviceType>(std::get<std::int64_t>(V[0])), std::get<std::wstring>(V[1]), std::get<bool>(V[2]), std::get<bool>(V[3]),
		std::get<bool>(V[4]), std::get<bool>(V[5]), CheckedIntegerCast<TMediaButtons>(std::get<std::int64_t>(V[6])),
		CheckedIntegerCast<TMediaButtons>(std::get<std::int64_t>(V[7])), CheckedIntegerCast<TMediaButtons>(std::get<std::int64_t>(V[8])) };
}

int TAnimate::GetFrameCount() const
{
	GetContext().CheckThread();
	return Count_;
}

int TAnimate::GetFrameWidth() const
{
	GetContext().CheckThread();
	return Width_;
}

int TAnimate::GetFrameHeight() const
{
	GetContext().CheckThread();
	return Height_;
}

unsigned TMediaPlayer::GetError() const
{
	GetContext().CheckThread();
	return Error_;
}

unsigned TMediaPlayer::GetDeviceID() const
{
	GetContext().CheckThread();
	return Device_;
}

TMediaNotify TMediaPlayer::GetNotifyValue() const
{
	GetContext().CheckThread();
	return LastNotify_;
}

bool TMediaPlayer::GetWait() const
{
	GetContext().CheckThread();
	return Wait_.value_or(false);
}

bool TMediaPlayer::GetNotify() const
{
	GetContext().CheckThread();
	return Notify_.value_or(false);
}

void TMediaPlayer::SetWait(bool Value)
{
	CheckMutable();
	Wait_ = Value;
}

void TMediaPlayer::SetNotify(bool Value)
{
	CheckMutable();
	Notify_ = Value;
}

const TClassDescriptor& TAnimate::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TAnimate;
		using A = Detail::TMediaAccess;
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{
			MakeProperty<C, std::wstring, &C::GetFileName, &C::SetFileName>("FileName", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::wstring, &C::GetResName, &C::SetResName>("ResName", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::int64_t, &C::GetResID, &C::SetResID>("ResID", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::wstring, &C::GetResourceModule, &C::SetResourceModule>("ResourceModule", nullptr, P)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetActive, &C::SetActive>("Active", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetCenter, &C::SetCenter>("Center", nullptr, P).WithCategory(TPropertyCategory::Appearance),
			MakeProperty<C, bool, &C::GetTransparent, &C::SetTransparent>("Transparent", nullptr, P).WithCategory(TPropertyCategory::Appearance),
			MakeProperty<C, std::int64_t, &C::GetRepetitions, &C::SetRepetitions>("Repetitions", nullptr, P)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::int64_t, &C::GetStartFrame, &C::SetStartFrame>("StartFrame", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::int64_t, &C::GetStopFrame, &C::SetStopFrame>("StopFrame", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetTimers, &C::SetTimers>("Timers", nullptr, P).WithCategory(TPropertyCategory::Behavior)
		};
		const std::array<std::string_view, 11> Members{ "FileName", "ResName", "ResID", "ResourceModule", "Active", "Center", "Transparent",
			"Repetitions", "StartFrame", "StopFrame", "Timers" };
		const auto Group = Detail::PreparedControlGroup<A::TWrite<C>, C>(
			"AnimationSettings", Members,
			[](std::span<const TPropertyValue> V)
			{
				A::Validate(A::Read(static_cast<C*>(nullptr), V));
			},
			A::SelectSource);
		const std::array<TPropertyAssignment, 12> Initial{ { { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 100, 80 } } },
			{ "FileName", std::wstring{} }, { "ResName", std::wstring{} }, { "ResID", std::int64_t{ 0 } }, { "ResourceModule", std::wstring{} },
			{ "Active", false }, { "Center", true }, { "Transparent", true }, { "Repetitions", std::int64_t{ 0 } },
			{ "StartFrame", std::int64_t{ 1 } }, { "StopFrame", std::int64_t{ 0 } }, { "Timers", false } } };
		auto Colors = Detail::ParentBackgroundMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		const auto Props = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(Initial);
		for (const auto& Property : Props)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			{ MakeEvent<C, &C::GetOnOpen>("OnOpen", L"After an AVI clip opens and its frame dimensions are available.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnClose>("OnClose", L"After the open animation is closed and its frame information is cleared.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnStart>("OnStart", L"When the animation starts playing.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnStop>("OnStop", L"When animation playback stops or reaches the end of its range.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr,
			nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassDescriptor& TMediaPlayer::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TMediaPlayer;
		using A = Detail::TMediaAccess;
		constexpr auto P = TPropertyRole::PersistentValue;
		std::vector<TPropertyChoice> Devices;
		for (unsigned I = 0; I < std::size(A::DeviceNames); ++I)
			Devices.push_back({ std::int64_t{ I }, I ? A::DeviceNames[I] : L"AutoSelect", I ? A::DeviceNames[I] : L"Auto select" });
		const std::array Own{ TPropertyDescriptor(
								  "DeviceType", TValueKind::Integer,
								  [](const TComponent& O) -> TPropertyValue
								  {
									  return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetDeviceType());
								  },
								  [](TComponent& O, const TPropertyValue& V)
								  {
									  Detail::DescriptorReceiver<C>(O).SetDeviceType(static_cast<TMediaDeviceType>(std::get<std::int64_t>(V)));
								  },
								  nullptr, P, nullptr, nullptr,
								  [](TComponent& O)
								  {
									  (void)Detail::DescriptorReceiver<C>(O);
								  },
								  L"MCI device class.", Devices)
								  .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::wstring, &C::GetFileName, &C::SetFileName>("FileName", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetAutoOpen, &C::SetAutoOpen>("AutoOpen", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetAutoEnable, &C::SetAutoEnable>("AutoEnable", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetAutoRewind, &C::SetAutoRewind>("AutoRewind", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetShareable, &C::SetShareable>("Shareable", nullptr, P).WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::int64_t, &C::GetVisibleButtons, &C::SetVisibleButtons>("VisibleButtons", nullptr, P, nullptr,
				L"Button mask: Play 1, Pause 2, Stop 4, Next 8, Prev 16, Step 32, Back 64, Record 128, Eject 256.")
				.WithCategory(TPropertyCategory::Behavior)
				.WithSetMembers({ "Play", "Pause", "Stop", "Next", "Prev", "Step", "Back", "Record", "Eject" }),
			MakeProperty<C, std::int64_t, &C::GetEnabledButtons, &C::SetEnabledButtons>("EnabledButtons", nullptr, P, nullptr,
				L"Button mask: Play 1, Pause 2, Stop 4, Next 8, Prev 16, Step 32, Back 64, Record 128, Eject 256.")
				.WithCategory(TPropertyCategory::Behavior)
				.WithSetMembers({ "Play", "Pause", "Stop", "Next", "Prev", "Step", "Back", "Record", "Eject" }),
			MakeProperty<C, std::int64_t, &C::GetColoredButtons, &C::SetColoredButtons>("ColoredButtons", nullptr, P, nullptr,
				L"Button mask: Play 1, Pause 2, Stop 4, Next 8, Prev 16, Step 32, Back 64, Record 128, Eject 256.")
				.WithCategory(TPropertyCategory::Appearance)
				.WithSetMembers({ "Play", "Pause", "Stop", "Next", "Prev", "Step", "Back", "Record", "Eject" }),
			TPropertyDescriptor(
				"Display", TValueKind::ComponentReference,
				[](const TComponent& O) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetDisplay());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<C>(O).SetDisplay(Detail::StoredReferenceValue<TWinControl>(V));
				},
				&TWinControl::StaticIdentity(), P, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<C>(O);
				},
				L"Video destination window.", {}, TReferenceLoadPhase::References, nullptr,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<A::TDisplayWrite>(Detail::DescriptorReceiver<C>(O), Detail::StoredReferenceValue<TWinControl>(V.front()));
				},
				{}, TReferenceDeletion::Clear)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<std::string_view, 9> Members{ "DeviceType", "FileName", "AutoOpen", "AutoEnable", "AutoRewind", "Shareable",
			"VisibleButtons", "EnabledButtons", "ColoredButtons" };
		const auto Group = Detail::PreparedControlGroup<A::TWrite<C>, C>("PlayerSettings", Members,
			[](std::span<const TPropertyValue> V)
			{
				A::Validate(A::Read(static_cast<C*>(nullptr), V));
			});
		const std::array<TPropertyAssignment, 12> Initial{ { { "TabStop", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 240, 30 } } }, { "DeviceType", std::int64_t{ 0 } },
			{ "FileName", std::wstring{} }, { "AutoOpen", false }, { "AutoEnable", true }, { "AutoRewind", true }, { "Shareable", false },
			{ "VisibleButtons", std::int64_t{ 511 } }, { "EnabledButtons", std::int64_t{ 511 } }, { "ColoredButtons", std::int64_t{ 511 } },
			{ "Display", TComponentRef<TComponent>{} } } };
		const auto Props = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(Initial);
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), { Props.begin(), Props.end() },
			{ MakeEvent<C, &C::GetOnNotify>("OnNotify",
				  L"When MCI reports completion, cancellation, supersession or "
				  L"failure of a command requesting notification.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnClick>("OnClick", L"Before a transport button runs its command. Clear DoDefault to cancel the command.")
					.WithCategory(TPropertyCategory::Action),
				MakeEvent<C, &C::GetOnPostClick>(
					"OnPostClick", L"After the selected transport button runs its default command. Inspect Error for the result.")
					.WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete, { Defaults.begin(), Defaults.end() }, { Group }, TVisualCapabilities{ true, false, false }, nullptr,
			nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, Detail::OrdinaryLayout);
	}();
	return Type;
}

void TCompiledFormWrites::AnimationSettings(TAnimate& Control, const std::wstring& FileName, const std::wstring& ResName, std::int64_t ResID,
	const std::wstring& ResourceModule, bool Active, bool Center, bool Transparent, std::int64_t Repetitions, std::int64_t StartFrame,
	std::int64_t StopFrame, bool Timers)
{
	using namespace Detail;
	const std::array<TPropertyValue, 11> Values{ FileName, ResName, ResID, ResourceModule, Active, Center, Transparent, Repetitions, StartFrame,
		StopFrame, Timers };
	TMediaAccess::TWrite<TAnimate> Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::PlayerSettings(TMediaPlayer& Control, std::int64_t DeviceType, const std::wstring& FileName, bool AutoOpen, bool AutoEnable,
	bool AutoRewind, bool Shareable, std::int64_t VisibleButtons, std::int64_t EnabledButtons, std::int64_t ColoredButtons)
{
	using namespace Detail;
	const std::array<TPropertyValue, 9> Values{ DeviceType, FileName, AutoOpen, AutoEnable, AutoRewind, Shareable, VisibleButtons, EnabledButtons,
		ColoredButtons };
	TMediaAccess::TWrite<TMediaPlayer> Write(Control, Values);
	Write.Publish();
	Write.Complete();
}
