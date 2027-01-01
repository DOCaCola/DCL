TTrackBar::TTrackBar(TConstructionKey K)
	: TWinControl(K, TNativeKind::TrackBar, TConstructionModes::RuntimeAndDesign)
	, Range_(std::make_shared<Detail::TRangeState>(Detail::TRangeKind::Track))
	, OnChange_(*this)
	, OnTracking_(*this)
{
	Detail::TControlInputAccess::SetClickCapture(*this, Detail::TClickCapture::NativeGesture);
	Range_->Values.Max = 10;
	SetGeometry(TChildGeometry{ { 0, 0 }, 150, 45 });
	SetBackgroundColor(TParentColor{});
}

int TTrackBar::GetMin() const
{
	GetContext().CheckThread();
	return Range_->Values.Min;
}

void TTrackBar::SetMin(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Min", static_cast<std::int64_t>(V));
}

int TTrackBar::GetMax() const
{
	GetContext().CheckThread();
	return Range_->Values.Max;
}

void TTrackBar::SetMax(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Max", static_cast<std::int64_t>(V));
}

int TTrackBar::GetPosition() const
{
	GetContext().CheckThread();
	return Range_->Current;
}

void TTrackBar::SetPosition(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Position", static_cast<std::int64_t>(V), true);
}

int TTrackBar::GetFrequency() const
{
	GetContext().CheckThread();
	return Range_->Values.Frequency;
}

void TTrackBar::SetFrequency(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Frequency", static_cast<std::int64_t>(V));
}

TTrackBarTickStyle TTrackBar::GetTickStyle() const
{
	GetContext().CheckThread();
	return Range_->Values.TickStyle;
}

void TTrackBar::SetTickStyle(TTrackBarTickStyle V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "TickStyle", static_cast<std::int64_t>(V));
}

TTrackBarPositionToolTip TTrackBar::GetPositionToolTip() const
{
	GetContext().CheckThread();
	return Range_->Values.PositionToolTip;
}

void TTrackBar::SetPositionToolTip(TTrackBarPositionToolTip V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "PositionToolTip", static_cast<std::int64_t>(V));
}

TTrackBarTickMarks TTrackBar::GetTickMarks() const
{
	GetContext().CheckThread();
	return Range_->Values.TickMarks;
}

void TTrackBar::SetTickMarks(TTrackBarTickMarks V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "TickMarks", static_cast<std::int64_t>(V));
}

TRangeOrientation TTrackBar::GetOrientation() const
{
	GetContext().CheckThread();
	return Range_->Values.Orientation;
}

void TTrackBar::SetOrientation(TRangeOrientation V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Orientation", static_cast<std::int64_t>(V));
}

int TTrackBar::GetThumbLength() const
{
	GetContext().CheckThread();
	return Range_->Values.ThumbLength;
}

void TTrackBar::SetThumbLength(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "ThumbLength", static_cast<std::int64_t>(V));
}

bool TTrackBar::GetSliderVisible() const
{
	GetContext().CheckThread();
	return Range_->Values.SliderVisible;
}

void TTrackBar::SetSliderVisible(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "SliderVisible", V);
}

void TTrackBar::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	if (HandleAllocated() && (Change.Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
		SendMessageW(GetHandle(), TBM_SETTHUMBLENGTH, Detail::ThumbPixels(*this, GetThumbLength()), 0);
}

int TTrackBar::GetLineSize() const
{
	GetContext().CheckThread();
	return Range_->Values.LineSize;
}

void TTrackBar::SetLineSize(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "LineSize", static_cast<std::int64_t>(V));
}

int TTrackBar::GetPageSize() const
{
	GetContext().CheckThread();
	return Range_->Values.PageSize;
}

void TTrackBar::SetPageSize(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "PageSize", static_cast<std::int64_t>(V));
}

int TTrackBar::GetSelStart() const
{
	GetContext().CheckThread();
	return Range_->Values.SelStart;
}

void TTrackBar::SetSelStart(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "SelStart", static_cast<std::int64_t>(V));
}

int TTrackBar::GetSelEnd() const
{
	GetContext().CheckThread();
	return Range_->Values.SelEnd;
}

void TTrackBar::SetSelEnd(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "SelEnd", static_cast<std::int64_t>(V));
}

bool TTrackBar::GetShowSelRange() const
{
	GetContext().CheckThread();
	return Range_->Values.ShowSelRange;
}

void TTrackBar::SetShowSelRange(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "ShowSelRange", V);
}

int TTrackBar::GetConfiguredPosition() const
{
	GetContext().CheckThread();
	return Range_->Values.Position;
}

void TTrackBar::SetRange(int Min, int Max, int Position)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::SetRange(*this, Min, Max, Position);
}

std::optional<TContentColorDefaults> TTrackBar::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

void TTrackBar::ApplyNativeContentColors(const Detail::TNativeContentColors& View)
{
	const auto Style = GetWindowLongPtrW(View.Window, GWL_STYLE);
	const bool Inherit = std::holds_alternative<TParentColor>(GetBackgroundColor());
	const auto Desired = Inherit ? Style | TBS_TRANSPARENTBKGND : Style & ~TBS_TRANSPARENTBKGND;
	if (Desired != Style && !SetWindowLongPtrW(View.Window, GWL_STYLE, Desired))
		NativeError("Set track bar background style");
}

TProgressBar::TProgressBar(TConstructionKey K)
	: TWinControl(K, TNativeKind::ProgressBar, TConstructionModes::RuntimeAndDesign)
	, Range_(std::make_shared<Detail::TRangeState>(Detail::TRangeKind::Progress))
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 150, 17 });
}

int TProgressBar::GetMin() const
{
	GetContext().CheckThread();
	return Range_->Values.Min;
}

void TProgressBar::SetMin(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Min", static_cast<std::int64_t>(V));
}

int TProgressBar::GetMax() const
{
	GetContext().CheckThread();
	return Range_->Values.Max;
}

void TProgressBar::SetMax(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Max", static_cast<std::int64_t>(V));
}

int TProgressBar::GetPosition() const
{
	GetContext().CheckThread();
	return Range_->Current;
}

void TProgressBar::SetPosition(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Position", static_cast<std::int64_t>(V), true);
}

int TProgressBar::GetStep() const
{
	GetContext().CheckThread();
	return Range_->Values.Step;
}

void TProgressBar::SetStep(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Step", static_cast<std::int64_t>(V));
}

bool TProgressBar::GetSmooth() const
{
	GetContext().CheckThread();
	return Range_->Values.Smooth;
}

void TProgressBar::SetSmooth(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Smooth", V);
}

bool TProgressBar::GetMarquee() const
{
	GetContext().CheckThread();
	return Range_->Values.Marquee;
}

void TProgressBar::SetMarquee(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Marquee", V);
}

int TProgressBar::GetMarqueeInterval() const
{
	GetContext().CheckThread();
	return Range_->Values.MarqueeInterval;
}

void TProgressBar::SetMarqueeInterval(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "MarqueeInterval", static_cast<std::int64_t>(V));
}

TProgressBarState TProgressBar::GetState() const
{
	GetContext().CheckThread();
	return Range_->Values.State;
}

void TProgressBar::SetState(TProgressBarState V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "State", static_cast<std::int64_t>(V));
}

TRangeOrientation TProgressBar::GetOrientation() const
{
	GetContext().CheckThread();
	return Range_->Values.Orientation;
}

void TProgressBar::SetOrientation(TRangeOrientation V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Orientation", static_cast<std::int64_t>(V));
}

int TProgressBar::GetConfiguredPosition() const
{
	GetContext().CheckThread();
	return Range_->Values.Position;
}

void TProgressBar::SetRange(int Min, int Max, int Position)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::SetRange(*this, Min, Max, Position);
}

std::optional<TContentColorDefaults> TProgressBar::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

TUpDown::TUpDown(TConstructionKey K)
	: TWinControl(K, TNativeKind::UpDown, TConstructionModes::RuntimeAndDesign)
	, Range_(std::make_shared<Detail::TRangeState>(Detail::TRangeKind::Spin))
	, OnChanging_(*this)
	, OnClick_(*this)
{
	Range_->Values.Orientation = TRangeOrientation::Vertical;
	SetGeometry(TChildGeometry{ { 0, 0 }, 17, 25 });
}

int TUpDown::GetMin() const
{
	GetContext().CheckThread();
	return Range_->Values.Min;
}

void TUpDown::SetMin(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Min", static_cast<std::int64_t>(V));
}

int TUpDown::GetMax() const
{
	GetContext().CheckThread();
	return Range_->Values.Max;
}

void TUpDown::SetMax(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Max", static_cast<std::int64_t>(V));
}

int TUpDown::GetPosition() const
{
	GetContext().CheckThread();
	return Range_->Current;
}

void TUpDown::SetPosition(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Position", static_cast<std::int64_t>(V), true);
}

TComponentRef<TTextEdit> TUpDown::GetAssociate() const
{
	GetContext().CheckThread();
	return Range_->Values.Associate;
}

void TUpDown::SetAssociate(TComponentRef<TTextEdit> V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Associate", TComponentRef<TComponent>(V));
}

int TUpDown::GetIncrement() const
{
	GetContext().CheckThread();
	return Range_->Values.Increment;
}

void TUpDown::SetIncrement(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Increment", static_cast<std::int64_t>(V));
}

bool TUpDown::GetWrap() const
{
	GetContext().CheckThread();
	return Range_->Values.Wrap;
}

void TUpDown::SetWrap(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Wrap", V);
}

bool TUpDown::GetArrowKeys() const
{
	GetContext().CheckThread();
	return Range_->Values.ArrowKeys;
}

void TUpDown::SetArrowKeys(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "ArrowKeys", V);
}

bool TUpDown::GetThousands() const
{
	GetContext().CheckThread();
	return Range_->Values.Thousands;
}

void TUpDown::SetThousands(bool V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Thousands", V);
}

TRangeOrientation TUpDown::GetOrientation() const
{
	GetContext().CheckThread();
	return Range_->Values.Orientation;
}

void TUpDown::SetOrientation(TRangeOrientation V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Orientation", static_cast<std::int64_t>(V));
}

int TUpDown::GetConfiguredPosition() const
{
	GetContext().CheckThread();
	return Range_->Values.Position;
}

void TUpDown::SetRange(int Min, int Max, int Position)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::SetRange(*this, Min, Max, Position);
}

std::optional<TContentColorDefaults> TUpDown::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

void TTrackBar::SetTick(int P)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::SetTick(*this, P);
}

TEvent<>& TTrackBar::GetOnChange() noexcept
{
	return OnChange_;
}

TEvent<>& TTrackBar::GetOnTracking() noexcept
{
	return OnTracking_;
}

void TProgressBar::StepBy(int Delta)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto V = Range_->Values;
	SetPosition(Detail::ClipRange(static_cast<std::int64_t>(V.Position) + Delta, V, Detail::TRangeKind::Progress));
}

void TProgressBar::StepIt()
{
	StepBy(GetStep());
}

TEvent<TUpDownChangingArgs&>& TUpDown::GetOnChanging() noexcept
{
	return OnChanging_;
}

TEvent<TUpDownDirection>& TUpDown::GetOnClick() noexcept
{
	return OnClick_;
}

const TClassIdentity& TTrackBar::StaticIdentity()
{
	static const TClassIdentity I("TTrackBar", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 45 };
			Traits.InputEvents |=
				Dcl::Detail::InputEnter | Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TTrackBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TTrackBar>(C);
		};
		const std::array TRangeOrientationChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Horizontal" },
			TPropertyChoice{ std::int64_t{ 1 }, L"Vertical" } };
		const std::array TTrackBarPositionToolTipChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Top" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Left" }, TPropertyChoice{ std::int64_t{ 3 }, L"Bottom" },
			TPropertyChoice{ std::int64_t{ 4 }, L"Right" } };
		const std::array TTrackBarTickMarksChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"BottomRight" },
			TPropertyChoice{ std::int64_t{ 1 }, L"TopLeft" }, TPropertyChoice{ std::int64_t{ 2 }, L"Both" } };
		const std::array TTrackBarTickStyleChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Auto" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Manual" } };
		const std::array Own{ TPropertyDescriptor(
								  "Min", TValueKind::Integer,
								  +[](const TComponent& C) -> TPropertyValue
								  {
									  return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetMin());
								  },
								  +[](TComponent& C, const TPropertyValue& V)
								  {
									  Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "Min", V);
								  },
								  nullptr, TPropertyRole::PersistentValue,
								  +[](const TPropertyValue& V)
								  {
									  (void)Detail::RangeInt(V);
								  },
								  nullptr, Receiver, L"Inclusive lower bound.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References,
								  nullptr, nullptr)
								  .WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Max", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetMax());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "Max", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Inclusive upper bound.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Position", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetConfiguredPosition());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "Position", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Authored position; native input changes current position only.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCompiledRead("GetConfiguredPosition")
				.WithPresentation(Detail::IntegerRangePresentation("Min", "Max"))
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Frequency", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetFrequency());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "Frequency", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 1)
						throw std::out_of_range("Range interval must be positive.");
				},
				nullptr, Receiver, L"Positive auto tick interval.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"TickStyle", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetTickStyle());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "TickStyle", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 0 || N > 2)
						throw std::invalid_argument("Unknown range choice.");
				},
				nullptr, Receiver, L"Tick generation policy.", TTrackBarTickStyleChoices, TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"PositionToolTip", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetPositionToolTip());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "PositionToolTip", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 0 || N > 4)
						throw std::invalid_argument("Unknown range choice.");
				},
				nullptr, Receiver, L"Side of the thumb used for the native position tooltip.", TTrackBarPositionToolTipChoices,
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "PositionToolTip", V[0]);
				})
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"TickMarks", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetTickMarks());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "TickMarks", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 0 || N > 2)
						throw std::invalid_argument("Unknown range choice.");
				},
				nullptr, Receiver, L"Sides on which ticks are drawn.", TTrackBarTickMarksChoices, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "TickMarks", V[0]);
				})
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Orientation", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetOrientation());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "Orientation", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 0 || N > 1)
						throw std::invalid_argument("Unknown range choice.");
				},
				nullptr, Receiver, L"Native track orientation.", TRangeOrientationChoices, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Orientation", V[0]);
				})
				.WithCategory(TPropertyCategory::Layout),
			TPropertyDescriptor(
				"ThumbLength", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetThumbLength());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "ThumbLength", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 1)
						throw std::out_of_range("Thumb length must be positive.");
				},
				nullptr, Receiver, L"Length of the thumb in logical pixels.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References,
				nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "ThumbLength", V[0]);
				})
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"SliderVisible", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TTrackBar>(C).GetSliderVisible();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "SliderVisible", V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Show the slider thumb.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "SliderVisible", V[0]);
				})
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"LineSize", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetLineSize());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "LineSize", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 1)
						throw std::out_of_range("Range interval must be positive.");
				},
				nullptr, Receiver, L"Small user step.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "LineSize", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"PageSize", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetPageSize());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "PageSize", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 1)
						throw std::out_of_range("Range interval must be positive.");
				},
				nullptr, Receiver, L"Large user step.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "PageSize", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"SelStart", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetSelStart());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "SelStart", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Highlighted range start; zero pair means no highlight.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"SelEnd", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrackBar>(C).GetSelEnd());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "SelEnd", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Highlighted range end.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"ShowSelRange", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TTrackBar>(C).GetShowSelRange();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TTrackBar>(C), "ShowSelRange", V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Show the configured highlighted range.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "ShowSelRange", V[0]);
				})
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array<TPropertyAssignment, 17> OwnDefaults{ { { "TabStop", true }, { "Min", static_cast<std::int64_t>(0) },
			{ "Max", static_cast<std::int64_t>(10) }, { "Position", static_cast<std::int64_t>(0) }, { "Frequency", static_cast<std::int64_t>(1) },
			{ "TickStyle", static_cast<std::int64_t>(TTrackBarTickStyle::Auto) },
			{ "TickMarks", static_cast<std::int64_t>(TTrackBarTickMarks::BottomRight) }, { "PositionToolTip", std::int64_t{ 0 } },
			{ "Orientation", static_cast<std::int64_t>(TRangeOrientation::Horizontal) }, { "LineSize", static_cast<std::int64_t>(1) },
			{ "PageSize", static_cast<std::int64_t>(2) }, { "SelStart", static_cast<std::int64_t>(0) }, { "SelEnd", static_cast<std::int64_t>(0) },
			{ "ShowSelRange", true }, { "ThumbLength", std::int64_t{ 20 } }, { "SliderVisible", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 45 } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"RangeData", Detail::TrackRangeMembers, Detail::TRangeAccess::ValidateTrackGroup,
			+[](TComponent& C, std::span<const TPropertyValue> V)
			{
				auto Write = Detail::TRangeAccess::PrepareRange(C, {}, V);
				if (!Write->IsCurrent())
					throw std::logic_error("Range group preparation was superseded.");
				Detail::TAccessiblePublicationBatch Batch(C.GetContext());
				Write->Publish();
				Write->Complete();
			},
			Receiver, Detail::TRangeAccess::PatchTrackGroup, TPropertyGroupLoadPhase::Ordinary, Detail::TRangeAccess::PrepareRange) };
		const std::array Events{ MakeEvent<TTrackBar, &TTrackBar::GetOnTracking>(
									 "OnTracking", L"After each native slider input notification, including release.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTrackBar, &TTrackBar::GetOnChange>(
				"OnChange", L"After a user or accessibility current-position change; configured position stays unchanged.")
				.WithCategory(TPropertyCategory::Behavior) };
		auto Colors = Detail::ParentBackgroundMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		for (const auto& Group : Groups)
			Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TTrackBar,
				Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown | Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr,
			nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TTrackBar::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TProgressBar::StaticIdentity()
{
	static const TClassIdentity I("TProgressBar", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 17 };
			Traits.InputEvents |= Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp | Dcl::Detail::InputMouseMove |
				Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter | Dcl::Detail::InputExit;
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TProgressBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TProgressBar>(C);
		};
		const std::array TProgressBarStateChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Normal" }, TPropertyChoice{ std::int64_t{ 1 }, L"Error" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Paused" } };
		const std::array TRangeOrientationChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Horizontal" },
			TPropertyChoice{ std::int64_t{ 1 }, L"Vertical" } };
		const std::array Own{ TPropertyDescriptor(
								  "Min", TValueKind::Integer,
								  +[](const TComponent& C) -> TPropertyValue
								  {
									  return static_cast<std::int64_t>(Detail::DescriptorReceiver<TProgressBar>(C).GetMin());
								  },
								  +[](TComponent& C, const TPropertyValue& V)
								  {
									  Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "Min", V);
								  },
								  nullptr, TPropertyRole::PersistentValue,
								  +[](const TPropertyValue& V)
								  {
									  (void)Detail::RangeInt(V);
								  },
								  nullptr, Receiver, L"Inclusive lower bound.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References,
								  nullptr, nullptr)
								  .WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Max", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TProgressBar>(C).GetMax());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "Max", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Inclusive upper bound.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Position", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TProgressBar>(C).GetConfiguredPosition());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "Position", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Authored position; native input changes current position only.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCompiledRead("GetConfiguredPosition")
				.WithPresentation(Detail::IntegerRangePresentation("Min", "Max"))
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Step", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TProgressBar>(C).GetStep());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "Step", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Quiet application step, including zero or negative values.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Step", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Smooth", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TProgressBar>(C).GetSmooth();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "Smooth", V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Use smooth native rendering.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Smooth", V[0]);
				})
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Marquee", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TProgressBar>(C).GetMarquee();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "Marquee", V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
				L"Indeterminate presentation; configured range remains retained.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Marquee", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"MarqueeInterval", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TProgressBar>(C).GetMarqueeInterval());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "MarqueeInterval", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 1)
						throw std::out_of_range("Range interval must be positive.");
				},
				nullptr, Receiver, L"Positive marquee interval in milliseconds.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References,
				nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "MarqueeInterval", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"State", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TProgressBar>(C).GetState());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "State", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 0 || N > 2)
						throw std::invalid_argument("Unknown range choice.");
				},
				nullptr, Receiver, L"Native progress state.", TProgressBarStateChoices, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "State", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Orientation", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TProgressBar>(C).GetOrientation());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TProgressBar>(C), "Orientation", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 0 || N > 1)
						throw std::invalid_argument("Unknown range choice.");
				},
				nullptr, Receiver, L"Native progress orientation.", TRangeOrientationChoices, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Orientation", V[0]);
				})
				.WithCategory(TPropertyCategory::Layout) };
		const std::array<TPropertyAssignment, 10> OwnDefaults{ { { "Min", static_cast<std::int64_t>(0) }, { "Max", static_cast<std::int64_t>(100) },
			{ "Position", static_cast<std::int64_t>(0) }, { "Step", static_cast<std::int64_t>(10) }, { "Smooth", false }, { "Marquee", false },
			{ "MarqueeInterval", static_cast<std::int64_t>(10) }, { "State", static_cast<std::int64_t>(TProgressBarState::Normal) },
			{ "Orientation", static_cast<std::int64_t>(TRangeOrientation::Horizontal) },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 17 } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"RangeData", Detail::RangeMembers, Detail::TRangeAccess::ValidateGroup,
			+[](TComponent& C, std::span<const TPropertyValue> V)
			{
				auto Write = Detail::TRangeAccess::PrepareRange(C, {}, V);
				if (!Write->IsCurrent())
					throw std::logic_error("Range group preparation was superseded.");
				Detail::TAccessiblePublicationBatch Batch(C.GetContext());
				Write->Publish();
				Write->Complete();
			},
			Receiver, Detail::TRangeAccess::PatchGroup, TPropertyGroupLoadPhase::Ordinary, Detail::TRangeAccess::PrepareRange) };
		auto Colors = MakeContentColorMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		for (const auto& Group : Groups)
			Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TProgressBar,
				Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove | Detail::InputMouseEnter | Detail::InputMouseLeave |
					Detail::InputEnter | Detail::InputExit>(),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr,
			nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TProgressBar::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TUpDown::StaticIdentity()
{
	static const TClassIdentity I("TUpDown", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 17, 25 };
			Traits.InputEvents |= Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp | Dcl::Detail::InputMouseMove |
				Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter | Dcl::Detail::InputExit;
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TUpDown::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TUpDown>(C);
		};
		const std::array TRangeOrientationChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Horizontal" },
			TPropertyChoice{ std::int64_t{ 1 }, L"Vertical" } };
		const std::array Own{ TPropertyDescriptor(
								  "Min", TValueKind::Integer,
								  +[](const TComponent& C) -> TPropertyValue
								  {
									  return static_cast<std::int64_t>(Detail::DescriptorReceiver<TUpDown>(C).GetMin());
								  },
								  +[](TComponent& C, const TPropertyValue& V)
								  {
									  Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Min", V);
								  },
								  nullptr, TPropertyRole::PersistentValue,
								  +[](const TPropertyValue& V)
								  {
									  (void)Detail::RangeInt(V);
								  },
								  nullptr, Receiver, L"Inclusive lower bound.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References,
								  nullptr, nullptr)
								  .WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Max", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TUpDown>(C).GetMax());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Max", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Inclusive upper bound.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Position", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TUpDown>(C).GetConfiguredPosition());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Position", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Authored position; native input changes current position only.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCompiledRead("GetConfiguredPosition")
				.WithPresentation(Detail::IntegerRangePresentation("Min", "Max"))
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Associate", TValueKind::ComponentReference,
				+[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TUpDown>(C).GetAssociate());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Associate", V);
				},
				&TTextEdit::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
				L"Explicit single-line TextEdit buddy in the same visual parent.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Associate", V[0]);
				},
				{}, TReferenceDeletion::Clear)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Increment", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TUpDown>(C).GetIncrement());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Increment", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 1)
						throw std::out_of_range("Range interval must be positive.");
				},
				nullptr, Receiver, L"Positive step for arrow input.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Increment", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Wrap", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TUpDown>(C).GetWrap();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Wrap", V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Wrap an arrow step to the opposite endpoint.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Wrap", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"ArrowKeys", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TUpDown>(C).GetArrowKeys();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "ArrowKeys", V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Route eligible buddy arrow keys to the spin owner.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "ArrowKeys", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Thousands", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TUpDown>(C).GetThousands();
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Thousands", V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Use locale thousands grouping in the current buddy draft.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Thousands", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Orientation", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TUpDown>(C).GetOrientation());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TUpDown>(C), "Orientation", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					const auto N = Detail::RangeInt(V);
					if (N < 0 || N > 1)
						throw std::invalid_argument("Unknown range choice.");
				},
				nullptr, Receiver, L"Native spin orientation.", TRangeOrientationChoices, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "Orientation", V[0]);
				})
				.WithCategory(TPropertyCategory::Layout) };
		const std::array<TPropertyAssignment, 10> OwnDefaults{ { { "Min", static_cast<std::int64_t>(0) }, { "Max", static_cast<std::int64_t>(100) },
			{ "Position", static_cast<std::int64_t>(0) }, { "Associate", TComponentRef<TComponent>{} }, { "Increment", static_cast<std::int64_t>(1) },
			{ "Wrap", false }, { "ArrowKeys", true }, { "Thousands", true },
			{ "Orientation", static_cast<std::int64_t>(TRangeOrientation::Vertical) },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 17, 25 } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"RangeData", Detail::RangeMembers, Detail::TRangeAccess::ValidateGroup,
			+[](TComponent& C, std::span<const TPropertyValue> V)
			{
				auto Write = Detail::TRangeAccess::PrepareRange(C, {}, V);
				if (!Write->IsCurrent())
					throw std::logic_error("Range group preparation was superseded.");
				Detail::TAccessiblePublicationBatch Batch(C.GetContext());
				Write->Publish();
				Write->Complete();
			},
			Receiver, Detail::TRangeAccess::PatchGroup, TPropertyGroupLoadPhase::Ordinary, Detail::TRangeAccess::PrepareRange) };
		const std::array Events{ MakeEvent<TUpDown, &TUpDown::GetOnChanging>(
									 "OnChanging", L"Before arrow input commits. Read Previous, Proposed and Direction; set Allow false to veto.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TUpDown, &TUpDown::GetOnClick>(
				"OnClick", L"After an accepted changed arrow position and buddy edit notification, with the original arrow direction.")
				.WithCategory(TPropertyCategory::Action) };
		auto Colors = MakeContentColorMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		for (const auto& Group : Groups)
			Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TUpDown,
				Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove | Detail::InputMouseEnter | Detail::InputMouseLeave |
					Detail::InputEnter | Detail::InputExit>(Events),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr,
			nullptr, Detail::TRangeAccess::ValidateGraph, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TUpDown::GetClassIdentity() const
{
	return StaticIdentity();
}

TScrollBar::TScrollBar(TConstructionKey K)
	: TWinControl(K, TNativeKind::ScrollBar, TConstructionModes::RuntimeAndDesign)
	, Range_(std::make_shared<Detail::TRangeState>(Detail::TRangeKind::Scroll))
	, OnChange_(*this)
	, OnScroll_(*this)
{
	Range_->Values.PageSize = 0;
	SetGeometry(TChildGeometry{ { 0, 0 }, 121, 17 });
}

TScrollBarKind TScrollBar::GetKind() const
{
	GetContext().CheckThread();
	return Range_->Values.Kind;
}

void TScrollBar::SetKind(TScrollBarKind V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Kind", static_cast<std::int64_t>(V));
}

int TScrollBar::GetMin() const
{
	GetContext().CheckThread();
	return Range_->Values.Min;
}

void TScrollBar::SetMin(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Min", static_cast<std::int64_t>(V));
}

int TScrollBar::GetMax() const
{
	GetContext().CheckThread();
	return Range_->Values.Max;
}

void TScrollBar::SetMax(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Max", static_cast<std::int64_t>(V));
}

int TScrollBar::GetPageSize() const
{
	GetContext().CheckThread();
	return Range_->Values.PageSize;
}

void TScrollBar::SetPageSize(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "PageSize", static_cast<std::int64_t>(V));
}

int TScrollBar::GetPosition() const
{
	GetContext().CheckThread();
	return Range_->Current;
}

void TScrollBar::SetPosition(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "Position", static_cast<std::int64_t>(V), true);
}

int TScrollBar::GetSmallChange() const
{
	GetContext().CheckThread();
	return Range_->Values.SmallChange;
}

void TScrollBar::SetSmallChange(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "SmallChange", static_cast<std::int64_t>(V));
}

int TScrollBar::GetLargeChange() const
{
	GetContext().CheckThread();
	return Range_->Values.LargeChange;
}

void TScrollBar::SetLargeChange(int V)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::Write(*this, "LargeChange", static_cast<std::int64_t>(V));
}

int TScrollBar::GetConfiguredPosition() const
{
	GetContext().CheckThread();
	return Range_->Values.Position;
}

int TScrollBar::GetPositionLimit() const
{
	GetContext().CheckThread();
	return static_cast<int>(Detail::PositionLimit(Range_->Values, Detail::TRangeKind::Scroll));
}

void TScrollBar::SetRange(int Min, int Max, int Position)
{
	TDispatchScope Scope(GetContext());
	Detail::TRangeAccess::SetRange(*this, Min, Max, Position);
}

TEvent<>& TScrollBar::GetOnChange() noexcept
{
	return OnChange_;
}

TEvent<TScrollBarScrollArgs&>& TScrollBar::GetOnScroll() noexcept
{
	return OnScroll_;
}

const TClassIdentity& TScrollBar::StaticIdentity()
{
	static const TClassIdentity I("TScrollBar", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 121, 17 };
			Traits.InputEvents |=
				Dcl::Detail::InputEnter | Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TScrollBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TScrollBar>(C);
		};
		const std::array TScrollBarKindChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Horizontal" },
			TPropertyChoice{ std::int64_t{ 1 }, L"Vertical" } };
		const auto Step = +[](const TPropertyValue& V)
		{
			const auto N = Detail::RangeInt(V);
			if (N < 1 || N > 32767)
				throw std::out_of_range("Scroll step must be within 1..32767.");
		};
		const std::array Own{ TPropertyDescriptor(
								  "Kind", TValueKind::Integer,
								  +[](const TComponent& C) -> TPropertyValue
								  {
									  return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBar>(C).GetKind());
								  },
								  +[](TComponent& C, const TPropertyValue& V)
								  {
									  Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TScrollBar>(C), "Kind", V);
								  },
								  nullptr, TPropertyRole::PersistentValue,
								  +[](const TPropertyValue& V)
								  {
									  const auto N = Detail::RangeInt(V);
									  if (N < 0 || N > 1)
										  throw std::invalid_argument("Unknown range choice.");
								  },
								  nullptr, Receiver, L"Native bar direction; changing it recreates the window and keeps the authored geometry.",
								  TScrollBarKindChoices, TReferenceLoadPhase::References, nullptr,
								  +[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
								  {
									  return Detail::TRangeAccess::PrepareOption(C, "Kind", V[0]);
								  })
								  .WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Min", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBar>(C).GetMin());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TScrollBar>(C), "Min", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Inclusive lower bound.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Max", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBar>(C).GetMax());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TScrollBar>(C), "Max", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Inclusive upper bound of the range.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References,
				nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"PageSize", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBar>(C).GetPageSize());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TScrollBar>(C), "PageSize", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					if (Detail::RangeInt(V) < 0)
						throw std::out_of_range("Scroll page must not be negative.");
				},
				nullptr, Receiver, L"Proportional thumb page; a page above one lowers the reachable position to Max-PageSize+1.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Position", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBar>(C).GetConfiguredPosition());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TScrollBar>(C), "Position", V);
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::RangeInt(V);
				},
				nullptr, Receiver, L"Authored position; native input changes current position only.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr, nullptr)
				.WithCompiledRead("GetConfiguredPosition")
				.WithPresentation(Detail::IntegerRangePresentation("Min", "Max"))
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"SmallChange", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBar>(C).GetSmallChange());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TScrollBar>(C), "SmallChange", V);
				},
				nullptr, TPropertyRole::PersistentValue, Step, nullptr, Receiver, L"Line step for arrow buttons and arrow keys.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "SmallChange", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"LargeChange", TValueKind::Integer,
				+[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBar>(C).GetLargeChange());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::TRangeAccess::Write(Detail::DescriptorReceiver<TScrollBar>(C), "LargeChange", V);
				},
				nullptr, TPropertyRole::PersistentValue, Step, nullptr, Receiver, L"Page step for track clicks and page keys.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
				{
					return Detail::TRangeAccess::PrepareOption(C, "LargeChange", V[0]);
				})
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 9> OwnDefaults{ { { "TabStop", true },
			{ "Kind", static_cast<std::int64_t>(TScrollBarKind::Horizontal) }, { "Min", static_cast<std::int64_t>(0) },
			{ "Max", static_cast<std::int64_t>(100) }, { "PageSize", static_cast<std::int64_t>(0) }, { "Position", static_cast<std::int64_t>(0) },
			{ "SmallChange", static_cast<std::int64_t>(1) }, { "LargeChange", static_cast<std::int64_t>(1) },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 121, 17 } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"RangeData", Detail::ScrollRangeMembers, Detail::TRangeAccess::ValidateScrollGroup,
			+[](TComponent& C, std::span<const TPropertyValue> V)
			{
				auto Write = Detail::TRangeAccess::PrepareRange(C, {}, V);
				if (!Write->IsCurrent())
					throw std::logic_error("Range group preparation was superseded.");
				Detail::TAccessiblePublicationBatch Batch(C.GetContext());
				Write->Publish();
				Write->Complete();
			},
			Receiver, Detail::TRangeAccess::PatchScrollGroup, TPropertyGroupLoadPhase::Ordinary, Detail::TRangeAccess::PrepareRange) };
		const std::array Events{ MakeEvent<TScrollBar, &TScrollBar::GetOnChange>(
									 "OnChange", L"After a user or accessibility current-position change; configured position stays unchanged.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TScrollBar, &TScrollBar::GetOnScroll>("OnScroll",
				L"For every native scroll notification before the position commits. Read Code and Previous; set Position to adjust it, or to Previous to veto.")
				.WithCategory(TPropertyCategory::Layout) };
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TScrollBar,
				Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown | Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()),
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TScrollBar::GetClassIdentity() const
{
	return StaticIdentity();
}

namespace Detail
{
	void TRangeAccess::ValidateGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto Ref = N.GetReference("Associate", "SpinAssociate");
		if (!Ref)
			return;
		const auto& Buddy = G.Find(*Ref);
		if (!Buddy.RequireClass("SpinAssociate").IsA(TTextEdit::StaticIdentity()) || std::get<bool>(Buddy.GetValue("Multiline", "SpinAssociate")) ||
			Buddy.Parent != N.Parent)
			throw TComponentGraphError(
				TComponentGraphErrorKind::Reference, N.Id, "Associate", "Associate requires a single-line TextEdit in the same visual parent.");
		for (const auto& Other : G.Nodes)
			if (Other.Id != N.Id)
				G.CheckRule(
					[&]
					{
						if (Other.RequireClass("SpinAssociate").IsA(TUpDown::StaticIdentity()) &&
							Other.GetReference("Associate", "SpinAssociate") == Ref)
							throw TComponentGraphError(
								TComponentGraphErrorKind::Reference, N.Id, "Associate", "A TextEdit can have only one UpDown owner.");
					});
	}

	void TRangeAccess::Disposing(TControl& C) noexcept
	{
		const auto Identity = C.GetIdentity();
		if (auto* Parent = C.GetParent())
		{
			const auto Session = Parent->Session_;
			try
			{
				for (const auto& Ref : SpinsIn(Parent))
					if (auto* Spin = Ref.Get(); Spin && Spin != &C && Spin->Range_->Values.Associate.GetIdentity() == Identity)
					{
						const auto SpinSession = Spin->Session_;
						try
						{
							Spin->Range_->Values.Associate = {};
							TWidgetAccess::Advance(*Spin->Widget_);
							Project(*Spin);
							RangeChanged(*Spin);
						}
						catch (...)
						{
							SpinSession->Report(std::current_exception());
						}
					}
			}
			catch (...)
			{
				Session->ReportFatal(std::current_exception());
			}
		}
		if (auto* Spin = TRangeAccess::Spin(C); Spin && Spin->HandleAllocated())
		{
			const auto Session = Spin->Session_;
			try
			{
				CallbackSendMessage(Spin->GetHandle(), UDM_SETBUDDY, 0, 0);
			}
			catch (...)
			{
				Session->ReportFatal(std::current_exception());
			}
		}
	}
}

void TCompiledFormWrites::RangeData(TTrackBar& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position, std::int64_t SelStart,
	std::int64_t SelEnd, std::int64_t Frequency, std::int64_t TickStyle)
{
	using namespace Detail;
	const std::array<TPropertyValue, 7> Values{ Min, Max, Position, SelStart, SelEnd, Frequency, TickStyle };
	auto Write = TRangeAccess::PrepareRange(Control, {}, Values);
	if (!Write->IsCurrent())
		throw std::logic_error("Compiled group was superseded.");
	TAccessiblePublicationBatch Batch(Control.GetContext());
	Write->Publish();
	Write->Complete();
}

void TCompiledFormWrites::RangeData(TProgressBar& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ Min, Max, Position };
	auto Write = TRangeAccess::PrepareRange(Control, {}, Values);
	if (!Write->IsCurrent())
		throw std::logic_error("Compiled group was superseded.");
	TAccessiblePublicationBatch Batch(Control.GetContext());
	Write->Publish();
	Write->Complete();
}

void TCompiledFormWrites::RangeData(TUpDown& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ Min, Max, Position };
	auto Write = TRangeAccess::PrepareRange(Control, {}, Values);
	if (!Write->IsCurrent())
		throw std::logic_error("Compiled group was superseded.");
	TAccessiblePublicationBatch Batch(Control.GetContext());
	Write->Publish();
	Write->Complete();
}

void TCompiledFormWrites::RangeData(TScrollBar& Control, std::int64_t Min, std::int64_t Max, std::int64_t Position, std::int64_t PageSize)
{
	using namespace Detail;
	const std::array<TPropertyValue, 4> Values{ Min, Max, Position, PageSize };
	auto Write = TRangeAccess::PrepareRange(Control, {}, Values);
	if (!Write->IsCurrent())
		throw std::logic_error("Compiled group was superseded.");
	TAccessiblePublicationBatch Batch(Control.GetContext());
	Write->Publish();
	Write->Complete();
}
