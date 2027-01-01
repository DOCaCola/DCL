namespace
{
	TStringList SwitchCaptions()
	{
		return TStringList(std::array<std::wstring_view, 2>{ L"Off", L"On" });
	}
} // namespace

TActivityIndicatorType TActivityIndicator::GetIndicatorType() const
{
	GetContext().CheckThread();
	return IndicatorType_;
}

void TActivityIndicator::SetIndicatorType(TActivityIndicatorType Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 3)
		throw std::invalid_argument("Invalid IndicatorType.");
	if (IndicatorType_ == Value)
		return;
	IndicatorType_ = Value;
	Refresh();
}

TActivityIndicatorSize TActivityIndicator::GetIndicatorSize() const
{
	GetContext().CheckThread();
	return IndicatorSize_;
}

void TActivityIndicator::SetIndicatorSize(TActivityIndicatorSize Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 4)
		throw std::invalid_argument("Invalid IndicatorSize.");
	if (IndicatorSize_ == Value)
		return;
	IndicatorSize_ = Value;
	Refresh();
}

TActivityIndicatorColor TActivityIndicator::GetIndicatorColor() const
{
	GetContext().CheckThread();
	return IndicatorColor_;
}

void TActivityIndicator::SetIndicatorColor(TActivityIndicatorColor Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 2)
		throw std::invalid_argument("Invalid IndicatorColor.");
	if (IndicatorColor_ == Value)
		return;
	IndicatorColor_ = Value;
	Refresh();
}

bool TActivityIndicator::GetAnimate() const
{
	GetContext().CheckThread();
	return Animate_;
}

void TActivityIndicator::SetAnimate(bool Value)
{
	CheckMutable();
	if (Animate_ == Value)
		return;
	Animate_ = Value;
	Refresh();
}

int TActivityIndicator::GetFrameDelay() const
{
	GetContext().CheckThread();
	return FrameDelay_;
}

void TActivityIndicator::SetFrameDelay(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 65535>(std::int64_t{ Value });
	if (FrameDelay_ == Value)
		return;
	FrameDelay_ = Value;
	Refresh();
}

TActivityIndicator::TActivityIndicator(TConstructionKey Key)
	: TCustomControl(Key)
	, IndicatorType_(TActivityIndicatorType::MomentumDots)
	, IndicatorSize_(TActivityIndicatorSize::Medium)
	, IndicatorColor_(TActivityIndicatorColor::Black)
	, Animate_(false)
	, FrameDelay_(50)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 32, 32 });
	SetBackgroundColor(TParentColor{});
}

std::optional<TContentColorDefaults> TActivityIndicator::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

TToggleSwitchState TToggleSwitch::GetState() const
{
	GetContext().CheckThread();
	return State_;
}

void TToggleSwitch::SetState(TToggleSwitchState Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 2)
		throw std::invalid_argument("Invalid State.");
	if (State_ == Value)
		return;
	State_ = Value;
	Refresh();
	if (IsApplicationReady() && GetMode() == TCreationMode::Runtime)
		Detail::ApplicationCallback(
			[&]
			{
				OnClick_.Invoke();
			});
}

const TStringList& TToggleSwitch::GetStateCaptions() const
{
	GetContext().CheckThread();
	return StateCaptions_;
}

void TToggleSwitch::SetStateCaptions(const TStringList& Value)
{
	CheckMutable();
	Detail::ValidateSwitchCaptions(Value);
	if (StateCaptions_ == Value)
		return;
	StateCaptions_ = Value;
	Refresh();
}

bool TToggleSwitch::GetShowStateCaption() const
{
	GetContext().CheckThread();
	return ShowStateCaption_;
}

void TToggleSwitch::SetShowStateCaption(bool Value)
{
	CheckMutable();
	if (ShowStateCaption_ == Value)
		return;
	ShowStateCaption_ = Value;
	Refresh();
}

TSwitchAlignment TToggleSwitch::GetAlignment() const
{
	GetContext().CheckThread();
	return Alignment_;
}

void TToggleSwitch::SetAlignment(TSwitchAlignment Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 2)
		throw std::invalid_argument("Invalid Alignment.");
	if (Alignment_ == Value)
		return;
	Alignment_ = Value;
	Refresh();
}

bool TToggleSwitch::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void TToggleSwitch::SetReadOnly(bool Value)
{
	CheckMutable();
	if (ReadOnly_ == Value)
		return;
	ReadOnly_ = Value;
	Refresh();
}

const TColorValue& TToggleSwitch::GetFrameColor() const
{
	GetContext().CheckThread();
	return FrameColor_;
}

void TToggleSwitch::SetFrameColor(const TColorValue& Value)
{
	CheckMutable();
	Detail::ValidateColorValue(Value);
	if (FrameColor_ == Value)
		return;
	FrameColor_ = Value;
	Refresh();
}

const TColorValue& TToggleSwitch::GetThumbColor() const
{
	GetContext().CheckThread();
	return ThumbColor_;
}

void TToggleSwitch::SetThumbColor(const TColorValue& Value)
{
	CheckMutable();
	Detail::ValidateColorValue(Value);
	if (ThumbColor_ == Value)
		return;
	ThumbColor_ = Value;
	Refresh();
}

const TColorValue& TToggleSwitch::GetDisabledColor() const
{
	GetContext().CheckThread();
	return DisabledColor_;
}

void TToggleSwitch::SetDisabledColor(const TColorValue& Value)
{
	CheckMutable();
	Detail::ValidateColorValue(Value);
	if (DisabledColor_ == Value)
		return;
	DisabledColor_ = Value;
	Refresh();
}

int TToggleSwitch::GetSwitchHeight() const
{
	GetContext().CheckThread();
	return SwitchHeight_;
}

void TToggleSwitch::SetSwitchHeight(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 32767>(std::int64_t{ Value });
	if (SwitchHeight_ == Value)
		return;
	SwitchHeight_ = Value;
	Refresh();
}

int TToggleSwitch::GetSwitchWidth() const
{
	GetContext().CheckThread();
	return SwitchWidth_;
}

void TToggleSwitch::SetSwitchWidth(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 32767>(std::int64_t{ Value });
	if (SwitchWidth_ == Value)
		return;
	SwitchWidth_ = Value;
	Refresh();
}

int TToggleSwitch::GetThumbWidth() const
{
	GetContext().CheckThread();
	return ThumbWidth_;
}

void TToggleSwitch::SetThumbWidth(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 32767>(std::int64_t{ Value });
	if (ThumbWidth_ == Value)
		return;
	ThumbWidth_ = Value;
	Refresh();
}

TToggleSwitch::TToggleSwitch(TConstructionKey Key)
	: TCustomControl(Key)
	, OnClick_(*this)
	, State_(TToggleSwitchState::Off)
	, StateCaptions_(SwitchCaptions())
	, ShowStateCaption_(true)
	, Alignment_(TSwitchAlignment::Right)
	, ReadOnly_(false)
	, FrameColor_(TSystemColor::WindowText)
	, ThumbColor_(TSystemColor::WindowText)
	, DisabledColor_(TSystemColor::Shadow)
	, SwitchHeight_(20)
	, SwitchWidth_(50)
	, ThumbWidth_(15)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 80, 50 });
}

TSearchBoxIndicator TSearchBox::GetSearchIndicator() const
{
	GetContext().CheckThread();
	return SearchIndicator_;
}

void TSearchBox::SetSearchIndicator(TSearchBoxIndicator Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 2)
		throw std::invalid_argument("Invalid SearchIndicator.");
	if (SearchIndicator_ == Value)
		return;
	SearchIndicator_ = Value;
	Refresh();
}

bool TSearchBox::GetClearButton() const
{
	GetContext().CheckThread();
	return ClearButton_;
}

void TSearchBox::SetClearButton(bool Value)
{
	CheckMutable();
	if (ClearButton_ == Value)
		return;
	ClearButton_ = Value;
	Detail::TEditAccess::UpdateSearchButton(*this);
}

int TSearchBox::GetButtonWidth() const
{
	GetContext().CheckThread();
	return ButtonWidth_;
}

void TSearchBox::SetButtonWidth(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 32767>(std::int64_t{ Value });
	if (ButtonWidth_ == Value)
		return;
	ButtonWidth_ = Value;
	Refresh();
}

TSearchBox::TSearchBox(TConstructionKey Key)
	: TCustomEditBox(Key)
	, SearchIndicator_(TSearchBoxIndicator::Text)
	, ButtonWidth_(24)
	, OnInvokeSearch_(*this)
{
}

bool TSplitView::GetOpened() const
{
	GetContext().CheckThread();
	return Opened_;
}

void TSplitView::SetOpened(bool Value)
{
	CheckMutable();
	if (Opened_ == Value)
		return;
	Opened_ = Value;
	Refresh();
}

TSplitViewDisplayMode TSplitView::GetDisplayMode() const
{
	GetContext().CheckThread();
	return DisplayMode_;
}

void TSplitView::SetDisplayMode(TSplitViewDisplayMode Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 2)
		throw std::invalid_argument("Invalid DisplayMode.");
	if (DisplayMode_ == Value)
		return;
	DisplayMode_ = Value;
	Refresh();
}

TSplitViewCloseStyle TSplitView::GetCloseStyle() const
{
	GetContext().CheckThread();
	return CloseStyle_;
}

void TSplitView::SetCloseStyle(TSplitViewCloseStyle Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 2)
		throw std::invalid_argument("Invalid CloseStyle.");
	if (CloseStyle_ == Value)
		return;
	CloseStyle_ = Value;
	Refresh();
}

TSplitViewPlacement TSplitView::GetPlacement() const
{
	GetContext().CheckThread();
	return Placement_;
}

void TSplitView::SetPlacement(TSplitViewPlacement Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) >= 2)
		throw std::invalid_argument("Invalid Placement.");
	if (Placement_ == Value)
		return;
	Placement_ = Value;
	Refresh();
}

int TSplitView::GetOpenedWidth() const
{
	GetContext().CheckThread();
	return OpenedWidth_;
}

void TSplitView::SetOpenedWidth(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 32767>(std::int64_t{ Value });
	if (OpenedWidth_ == Value)
		return;
	OpenedWidth_ = Value;
	Refresh();
}

int TSplitView::GetCompactWidth() const
{
	GetContext().CheckThread();
	return CompactWidth_;
}

void TSplitView::SetCompactWidth(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 32767>(std::int64_t{ Value });
	if (CompactWidth_ == Value)
		return;
	CompactWidth_ = Value;
	Refresh();
}

int TSplitView::GetAnimationDelay() const
{
	GetContext().CheckThread();
	return AnimationDelay_;
}

void TSplitView::SetAnimationDelay(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 65535>(std::int64_t{ Value });
	if (AnimationDelay_ == Value)
		return;
	AnimationDelay_ = Value;
	if (Timer_)
		Refresh();
}

int TSplitView::GetAnimationStep() const
{
	GetContext().CheckThread();
	return AnimationStep_;
}

void TSplitView::SetAnimationStep(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 65535>(std::int64_t{ Value });
	if (AnimationStep_ == Value)
		return;
	AnimationStep_ = Value;
	if (Timer_)
		Refresh();
}

bool TSplitView::GetUseAnimation() const
{
	GetContext().CheckThread();
	return UseAnimation_;
}

void TSplitView::SetUseAnimation(bool Value)
{
	CheckMutable();
	if (UseAnimation_ == Value)
		return;
	UseAnimation_ = Value;
	Refresh();
}

TSplitView::TSplitView(TConstructionKey Key)
	: TPanel(Key)
	, Opened_(true)
	, DisplayMode_(TSplitViewDisplayMode::Docked)
	, CloseStyle_(TSplitViewCloseStyle::Collapse)
	, Placement_(TSplitViewPlacement::Left)
	, OpenedWidth_(200)
	, CompactWidth_(50)
	, UseAnimation_(true)
	, OnOpening_(*this)
	, OnOpened_(*this)
	, OnClosing_(*this)
	, OnClosed_(*this)
{
	InitializeShowCaption(true);
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 160 });
	SetAlign(TAlign::Left);
}

const TClassIdentity& TActivityIndicator::StaticIdentity()
{
	static const TClassIdentity Id("TActivityIndicator", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 32, 32 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TActivityIndicator::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TActivityIndicator::StaticClass()
{
	using C = TActivityIndicator;
	static const TClassDescriptor Type = []
	{
		std::vector<TPropertyDescriptor> Props{ Detail::TModernControlAccess::Property<C, &C::IndicatorType_, &C::SetIndicatorType>("IndicatorType",
													L"Shape of the activity animation.", nullptr,
													std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"MomentumDots" },
														TPropertyChoice{ std::int64_t{ 1 }, L"RotatingSector" },
														TPropertyChoice{ std::int64_t{ 2 }, L"SectorRing" } }),
			Detail::TModernControlAccess::Property<C, &C::IndicatorSize_, &C::SetIndicatorSize>("IndicatorSize", L"Logical size of the indicator.",
				nullptr,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Small" }, TPropertyChoice{ std::int64_t{ 1 }, L"Medium" },
					TPropertyChoice{ std::int64_t{ 2 }, L"Large" }, TPropertyChoice{ std::int64_t{ 3 }, L"XLarge" } }),
			Detail::TModernControlAccess::Property<C, &C::IndicatorColor_, &C::SetIndicatorColor>("IndicatorColor",
				L"Foreground color of the indicator.", nullptr,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Black" }, TPropertyChoice{ std::int64_t{ 1 }, L"White" } }),
			Detail::TModernControlAccess::Property<C, &C::Animate_, &C::SetAnimate>("Animate", L"Run the activity animation.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::FrameDelay_, &C::SetFrameDelay>(
				"FrameDelay", L"Interval between animation frames in milliseconds.", Detail::ModernInteger<1, 65535>, {}) };
		std::vector<TPropertyAssignment> Defaults{ { "IndicatorType", static_cast<std::int64_t>(TActivityIndicatorType::MomentumDots) },
			{ "IndicatorSize", static_cast<std::int64_t>(TActivityIndicatorSize::Medium) },
			{ "IndicatorColor", static_cast<std::int64_t>(TActivityIndicatorColor::Black) }, { "Animate", false },
			{ "FrameDelay", static_cast<std::int64_t>(50) }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 32, 32 } } } };
		const auto& Layout = GetCustomControlLayoutMetadata();
		for (const auto& Property : Layout.Properties)
			Props.push_back(Property);
		Defaults.insert(Defaults.end(), Layout.Defaults.begin(), Layout.Defaults.end());
		// The indicator is drawn over its parent's background unless a color is set.
		auto Colors = Detail::ParentBackgroundMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		for (const auto& Property : Colors.Properties)
			Props.push_back(Property);
		Defaults.insert(Defaults.end(), Colors.Defaults.begin(), Colors.Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props), {}, TClassConstruction::Concrete,
			std::move(Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {},
			Layout.Capabilities);
	}();
	return Type;
}

const TClassIdentity& TToggleSwitch::StaticIdentity()
{
	static const TClassIdentity Id("TToggleSwitch", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 80, 50 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TToggleSwitch::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TToggleSwitch::StaticClass()
{
	using C = TToggleSwitch;
	static const TClassDescriptor Type = []
	{
		std::vector<TPropertyDescriptor> Props{
			Detail::TModernControlAccess::Property<C, &C::State_, &C::SetState>("State", L"Current switch position.", nullptr,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Off" }, TPropertyChoice{ std::int64_t{ 1 }, L"On" } }),
			Detail::TModernControlAccess::Property<C, &C::StateCaptions_, &C::SetStateCaptions>(
				"StateCaptions", L"Labels for the off and on states, in that order.", Detail::ValidateSwitchCaptions, {}),
			Detail::TModernControlAccess::Property<C, &C::ShowStateCaption_, &C::SetShowStateCaption>(
				"ShowStateCaption", L"Display the caption for the current state.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::Alignment_, &C::SetAlignment>("Alignment",
				L"Side of the switch used for the state caption.", nullptr,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Left" }, TPropertyChoice{ std::int64_t{ 1 }, L"Right" } }),
			Detail::TModernControlAccess::Property<C, &C::ReadOnly_, &C::SetReadOnly>(
				"ReadOnly", L"Prevent user changes to the switch state.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::FrameColor_, &C::SetFrameColor>(
				"FrameColor", L"Outline of the enabled switch.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::ThumbColor_, &C::SetThumbColor>(
				"ThumbColor", L"Fill color of the movable thumb.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::DisabledColor_, &C::SetDisabledColor>(
				"DisabledColor", L"Outline and thumb color when disabled.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::SwitchHeight_, &C::SetSwitchHeight>(
				"SwitchHeight", L"Switch height at 96 DPI.", Detail::ModernInteger<1, 32767>, {}),
			Detail::TModernControlAccess::Property<C, &C::SwitchWidth_, &C::SetSwitchWidth>(
				"SwitchWidth", L"Switch width at 96 DPI.", Detail::ModernInteger<1, 32767>, {}),
			Detail::TModernControlAccess::Property<C, &C::ThumbWidth_, &C::SetThumbWidth>(
				"ThumbWidth", L"Thumb diameter at 96 DPI.", Detail::ModernInteger<1, 32767>, {})
		};
		std::vector<TPropertyAssignment> Defaults{ { "TabStop", true }, { "State", static_cast<std::int64_t>(TToggleSwitchState::Off) },
			{ "StateCaptions", SwitchCaptions() }, { "ShowStateCaption", true }, { "Alignment", static_cast<std::int64_t>(TSwitchAlignment::Right) },
			{ "ReadOnly", false }, { "FrameColor", TColorValue{ TSystemColor::WindowText } },
			{ "ThumbColor", TColorValue{ TSystemColor::WindowText } }, { "DisabledColor", TColorValue{ TSystemColor::Shadow } },
			{ "SwitchHeight", static_cast<std::int64_t>(20) }, { "SwitchWidth", static_cast<std::int64_t>(50) },
			{ "ThumbWidth", static_cast<std::int64_t>(15) }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 80, 50 } } } };
		const auto& Layout = GetCustomControlLayoutMetadata();
		for (const auto& Property : Layout.Properties)
			Props.push_back(Property);
		Defaults.insert(Defaults.end(), Layout.Defaults.begin(), Layout.Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnClick>("OnClick", L"Click notification.").WithCategory(TPropertyCategory::Action) }, TClassConstruction::Concrete,
			std::move(Defaults), {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {}, Layout.Capabilities);
	}();
	return Type;
}

const TClassIdentity& TSearchBox::StaticIdentity()
{
	static const TClassIdentity Id("TSearchBox", &TCustomEditBox::StaticIdentity(),
		[]
		{
			auto Traits = TCustomEditBox::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TSearchBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TSearchBox::StaticClass()
{
	using C = TSearchBox;
	static const TClassDescriptor Type = []
	{
		std::vector<TPropertyDescriptor> Props{ Detail::TModernControlAccess::Property<C, &C::ClearButton_, &C::SetClearButton>(
													"ClearButton", L"Clear nonempty editable text with the search button.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::SearchIndicator_, &C::SetSearchIndicator>("SearchIndicator",
				L"Show a text search or voice search button.", nullptr,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Text" }, TPropertyChoice{ std::int64_t{ 1 }, L"Audio" } }),
			Detail::TModernControlAccess::Property<C, &C::ButtonWidth_, &C::SetButtonWidth>(
				"ButtonWidth", L"Width of the search button at 96 DPI.", Detail::ModernInteger<0, 32767>, {}) };
		std::vector<TPropertyAssignment> Defaults{ { "ClearButton", false },
			{ "SearchIndicator", static_cast<std::int64_t>(TSearchBoxIndicator::Text) }, { "ButtonWidth", static_cast<std::int64_t>(24) } };
		return TClassDescriptor(StaticIdentity(), &TCustomEditBox::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnInvokeSearch>("OnInvokeSearch", L"InvokeSearch notification.").WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete, std::move(Defaults), {}, {}, nullptr, nullptr, nullptr, {}, {});
	}();
	return Type;
}

const TClassIdentity& TSplitView::StaticIdentity()
{
	static const TClassIdentity Id("TSplitView", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 160 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TSplitView::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TSplitView::StaticClass()
{
	using C = TSplitView;
	static const TClassDescriptor Type = []
	{
		std::vector<TPropertyDescriptor> Props{ Detail::TModernControlAccess::Property<C, &C::Opened_, &C::SetOpened>(
													"Opened", L"Expand the navigation pane.", nullptr, {}),
			Detail::TModernControlAccess::Property<C, &C::DisplayMode_, &C::SetDisplayMode>("DisplayMode",
				L"Reserve layout space or overlay adjacent content.", nullptr,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Docked" }, TPropertyChoice{ std::int64_t{ 1 }, L"Overlay" } }),
			Detail::TModernControlAccess::Property<C, &C::CloseStyle_, &C::SetCloseStyle>("CloseStyle",
				L"Collapse completely or leave a compact strip.", nullptr,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Collapse" }, TPropertyChoice{ std::int64_t{ 1 }, L"Compact" } }),
			Detail::TModernControlAccess::Property<C, &C::Placement_, &C::SetPlacement>("Placement", L"Parent edge to which the pane is attached.",
				nullptr, std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Left" }, TPropertyChoice{ std::int64_t{ 1 }, L"Right" } }),
			Detail::TModernControlAccess::Property<C, &C::OpenedWidth_, &C::SetOpenedWidth>(
				"OpenedWidth", L"Width of the open pane at 96 DPI.", Detail::ModernInteger<1, 32767>, {}),
			Detail::TModernControlAccess::Property<C, &C::CompactWidth_, &C::SetCompactWidth>(
				"CompactWidth", L"Width of the compact strip at 96 DPI.", Detail::ModernInteger<0, 32767>, {}),
			Detail::TModernControlAccess::Property<C, &C::AnimationDelay_, &C::SetAnimationDelay>(
				"AnimationDelay", L"Milliseconds per animation step. Zero skips the animation.", Detail::ModernInteger<0, 65535>, {}),
			Detail::TModernControlAccess::Property<C, &C::AnimationStep_, &C::SetAnimationStep>(
				"AnimationStep", L"Logical width change per animation step.", Detail::ModernInteger<1, 65535>, {}),
			Detail::TModernControlAccess::Property<C, &C::UseAnimation_, &C::SetUseAnimation>(
				"UseAnimation", L"Animate runtime opening and closing.", nullptr, {}) };
		std::vector<TPropertyAssignment> Defaults{ { "Opened", true }, { "DisplayMode", static_cast<std::int64_t>(TSplitViewDisplayMode::Docked) },
			{ "CloseStyle", static_cast<std::int64_t>(TSplitViewCloseStyle::Collapse) },
			{ "Placement", static_cast<std::int64_t>(TSplitViewPlacement::Left) }, { "OpenedWidth", static_cast<std::int64_t>(200) },
			{ "CompactWidth", static_cast<std::int64_t>(50) }, { "AnimationDelay", static_cast<std::int64_t>(15) },
			{ "AnimationStep", static_cast<std::int64_t>(20) }, { "UseAnimation", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 160 } } }, { "Align", static_cast<std::int64_t>(TAlign::Left) } };
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnOpening>("OnOpening", L"Opening notification.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnOpened>("OnOpened", L"Opened notification.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnClosing>("OnClosing", L"Closing notification.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnClosed>("OnClosed", L"Closed notification.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, std::move(Defaults), {}, {}, nullptr, nullptr, nullptr, {}, {});
	}();
	return Type;
}
